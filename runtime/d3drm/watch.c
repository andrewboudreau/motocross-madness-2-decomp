/*
 * Memory watch, poke and data breakpoints, for naming the members and
 * globals static evidence could not name (config/placeholders.json): the
 * player plays, and the runtime records what changes and who writes it.
 *
 * MCM2_WATCH=<file>   a watch list, one entry per line:
 *       name  base  [op ...]  [: type]  [break|breakrw|breakx]   # comment
 *     base   a retail VA (0x0059af14) or a decorated symbol GameSymbol finds
 *     op     ->         read the pointer at the current address and go there
 *            +0x4c, -8  add a byte offset
 *            vt=0xA|0xB the current address holds an object whose vtable
 *                       pointer is one of these; otherwise the entry reads `-`
 *     type   i8 u8 i16 u16 i32 u32 f32 ptr bytes:N (N up to 64; default i32)
 *   Example:  game.field_0x4c  ?LpGame@@3PAVTrackGame@@A -> +0x4c : i32
 *   Every presented frame each entry is read (a fault or a null hop reads
 *   `-`), and watchlog.txt beside the executable gets a line when its value
 *   changes (tab-separated: frame, time, state, event, name, old, new, note;
 *   the first line of an entry is `init`, its note the type). An entry that changes more than BURST_LINES times in
 *   BURST_FRAMES frames is summarised once a window instead ("busy").
 *
 * MCM2_POKE=<file>    writes, logged in watchlog.txt:
 *       <frame> <name> <value>       once, at that watch frame
 *       key F<n> <name> <value>      each time function key n goes down
 *   The name is a watch entry; the value is decimal, 0x hex, a float for f32
 *   or hex bytes for bytes:N.
 *
 * Pressing Scroll Lock logs a numbered `mark` line, for tying what the
 * player did to the frames around it.
 *
 * break / breakrw / breakx (at most 4 entries): a hardware breakpoint on the
 * entry's address in the game thread's debug registers (write, read or
 * write, execute; logged as write, access, exec). A hit does not stop the
 * game: the vectored handler records the instruction pointer after the
 * access (for breakx, the address executed) and the nearest return address
 * into the executable on the stack, and the next frame logs each distinct
 * pair once, then its count every HIT_REPORT_FRAMES frames; WatchShutdown
 * writes the last counts when the DLL unloads. The address is re-armed when
 * the pointer chain moves. Other threads do not get the breakpoints.
 *
 * With neither variable set WatchFrame returns at once and nothing else
 * runs. tests/test_runtime_watch.py drives this file without the game.
 */
#include <windows.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "runtime.h"

#define WATCH_MAX 1024
#define WATCH_NAME 64
#define WATCH_SYMBOL 160
#define WATCH_OPS 24
#define WATCH_GUARDS 16
#define WATCH_BYTES 64
#define POKE_MAX 128
#define BREAK_SLOTS 4
#define HIT_MAX 256
#define BURST_FRAMES 60
#define BURST_LINES 10
#define HIT_REPORT_FRAMES 600

enum { OP_DEREF = 1, OP_ADD = 2, OP_GUARD = 3 };
enum { T_I8 = 1, T_U8, T_I16, T_U16, T_I32, T_U32, T_F32, T_PTR, T_BYTES };
enum { BREAK_NONE = 0, BREAK_WRITE = 1, BREAK_READWRITE = 3, BREAK_EXECUTE = 4 };
enum { READ_NONE = 0, READ_VALUE = 1, READ_MISSING = 2 };

typedef struct WatchOp {
    int kind;
    long offset;     /* OP_ADD */
    int guardCount;  /* OP_GUARD */
    DWORD guards[WATCH_GUARDS];
} WatchOp;

typedef struct WatchEntry {
    char name[WATCH_NAME];
    char symbol[WATCH_SYMBOL]; /* empty when the base is a VA */
    DWORD base;
    int opCount;
    WatchOp ops[WATCH_OPS];
    int type;
    int size;
    int breakKind;
    /* state */
    int lastState;
    BYTE last[WATCH_BYTES];
    DWORD burstStart;
    int burstLines;
    int suppressed;
    double low, high;
    BYTE logged[WATCH_BYTES]; /* value of the last line written */
    int loggedState;
} WatchEntry;

typedef struct Poke {
    DWORD frame;  /* 0 for a key poke */
    int key;      /* virtual key, 0 for a frame poke */
    int entry;
    char value[WATCH_BYTES * 2 + 8];
    int done, down;
} Poke;

typedef struct Hit {
    int slot;
    DWORD eip, caller;
    LONG count;
    LONG reported;
    DWORD reportedFrame;
} Hit;

static WatchEntry s_entries[WATCH_MAX];
static int s_entryCount;
static Poke s_pokes[POKE_MAX];
static int s_pokeCount;
static FILE* s_log;
static DWORD s_frame;
static DWORD s_startTicks;

/* ---- parsing ---- */

static int TypeSize(int type)
{
    switch (type) {
    case T_I8: case T_U8: return 1;
    case T_I16: case T_U16: return 2;
    default: return 4;
    }
}

static int ParseType(const char* text, int* type, int* size)
{
    static const char* kNames[] = {"i8", "u8", "i16", "u16", "i32", "u32", "f32", "ptr"};
    int i;
    for (i = 0; i < 8; i++)
        if (!strcmp(text, kNames[i])) {
            *type = i + 1;
            *size = TypeSize(*type);
            return 1;
        }
    if (!strncmp(text, "bytes:", 6)) {
        char* end;
        long n = strtol(text + 6, &end, 0);
        if (*end || n < 1 || n > WATCH_BYTES)
            return 0;
        *type = T_BYTES;
        *size = (int)n;
        return 1;
    }
    return 0;
}

static int ParseNumber(const char* text, DWORD* value)
{
    char* end;
    if (!*text)
        return 0;
    *value = strtoul(text, &end, 0);
    return *end == 0;
}

/* Splits `line` into whitespace-separated tokens in `buffer`, dropping a
   comment (a # at the start of a token). A colon is a token of its own ("x:i32" is "x", ":", "i32"),
   except in "bytes:N" and in a scope "::" ("Class::member"). */
static int Tokenize(const char* line, char* buffer, int bufferSize, char** tokens, int capacity)
{
    int count = 0, n = 0;
    const char* p;
    for (p = line; *p && n < bufferSize - 4; p++) {
        if (*p == '#' && (p == line || p[-1] == ' ' || p[-1] == 9))
            break; /* a comment; a # inside a name ("Key#2") stays */
        if (*p == ':' && p[1] != ':' && !(p > line && p[-1] == ':') &&
            !(p - line >= 5 && !strncmp(p - 5, "bytes", 5))) {
            buffer[n++] = ' ';
            buffer[n++] = ':';
            buffer[n++] = ' ';
        } else {
            buffer[n++] = *p;
        }
    }
    buffer[n] = 0;
    for (p = strtok(buffer, " \t\r\n"); p && count < capacity; p = strtok(NULL, " \t\r\n"))
        tokens[count++] = (char*)p;
    return count;
}

/* Parses one watch-list line into *out. Returns 1 for an entry, 0 for a blank
   or comment line, -1 with a reason in `error` for a malformed one. */
static int ParseWatchLine(const char* text, WatchEntry* out, char* error, int errorSize)
{
    char line[2048];
    char* tokens[64];
    int count, i;

    memset(out, 0, sizeof(*out));
    out->type = T_I32;
    out->size = 4;
    count = Tokenize(text, line, sizeof(line), tokens, 64);
    if (count == 0)
        return 0;
    if (count < 2) {
        _snprintf(error, errorSize, "a name and a base are needed");
        return -1;
    }
    if (strlen(tokens[0]) >= WATCH_NAME) {
        _snprintf(error, errorSize, "name longer than %d characters", WATCH_NAME - 1);
        return -1;
    }
    lstrcpyA(out->name, tokens[0]);
    if (tokens[1][0] >= '0' && tokens[1][0] <= '9') {
        if (!ParseNumber(tokens[1], &out->base)) {
            _snprintf(error, errorSize, "bad base address %s", tokens[1]);
            return -1;
        }
    } else {
        if (strlen(tokens[1]) >= WATCH_SYMBOL) {
            _snprintf(error, errorSize, "symbol too long");
            return -1;
        }
        lstrcpyA(out->symbol, tokens[1]);
    }
    for (i = 2; i < count; i++) {
        const char* t = tokens[i];
        WatchOp* op;
        if (!strcmp(t, ":")) {
            if (i + 1 >= count || !ParseType(tokens[i + 1], &out->type, &out->size)) {
                _snprintf(error, errorSize, "bad type after ':'");
                return -1;
            }
            i++;
            continue;
        }
        if (!strcmp(t, "break") || !strcmp(t, "breakrw") || !strcmp(t, "breakx")) {
            out->breakKind = t[5] == 0 ? BREAK_WRITE : t[5] == 'r' ? BREAK_READWRITE : BREAK_EXECUTE;
            continue;
        }
        if (out->opCount >= WATCH_OPS) {
            _snprintf(error, errorSize, "more than %d hops", WATCH_OPS);
            return -1;
        }
        op = &out->ops[out->opCount];
        if (!strcmp(t, "->")) {
            op->kind = OP_DEREF;
        } else if (t[0] == '+' || t[0] == '-') {
            DWORD magnitude;
            if (!ParseNumber(t + 1, &magnitude)) {
                _snprintf(error, errorSize, "bad offset %s", t);
                return -1;
            }
            op->kind = OP_ADD;
            op->offset = t[0] == '-' ? -(long)magnitude : (long)magnitude;
        } else if (!strncmp(t, "vt=", 3)) {
            const char* item = t + 3;
            op->kind = OP_GUARD;
            while (*item) {
                char* end;
                if (op->guardCount >= WATCH_GUARDS) {
                    _snprintf(error, errorSize, "more than %d vtables", WATCH_GUARDS);
                    return -1;
                }
                op->guards[op->guardCount++] = strtoul(item, &end, 0);
                if (end == item || (*end && *end != '|')) {
                    _snprintf(error, errorSize, "bad vtable list %s", t);
                    return -1;
                }
                item = *end ? end + 1 : end;
            }
            if (!op->guardCount) {
                _snprintf(error, errorSize, "empty vtable list");
                return -1;
            }
        } else {
            _snprintf(error, errorSize, "unknown token %s", t);
            return -1;
        }
        out->opCount++;
    }
    return 1;
}

/* ---- reading ---- */

static int Resolve(WatchEntry* e, DWORD* address)
{
    DWORD a;
    int i, j, ok = 0;
    if (!e->base && e->symbol[0]) {
        e->base = GameSymbol(e->symbol);
        if (!e->base)
            return 0;
    }
    a = e->base;
    __try {
        for (i = 0; i < e->opCount; i++) {
            WatchOp* op = &e->ops[i];
            if (op->kind == OP_DEREF) {
                a = *(DWORD*)a;
                if (!a)
                    return 0;
            } else if (op->kind == OP_ADD) {
                a += op->offset;
            } else {
                DWORD vtable = *(DWORD*)a;
                for (j = 0; j < op->guardCount && op->guards[j] != vtable; j++)
                    ;
                if (j == op->guardCount)
                    return 0;
            }
        }
        ok = 1;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        ok = 0;
    }
    *address = a;
    return ok;
}

static int ReadEntry(WatchEntry* e, BYTE* value, DWORD* where)
{
    DWORD a;
    int ok = 0;
    if (!Resolve(e, &a))
        return READ_MISSING;
    __try {
        memcpy(value, (void*)a, e->size);
        ok = 1;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        ok = 0;
    }
    if (where)
        *where = a;
    return ok ? READ_VALUE : READ_MISSING;
}

static double Numeric(const WatchEntry* e, const BYTE* v)
{
    switch (e->type) {
    case T_I8: return *(const signed char*)v;
    case T_U8: return *v;
    case T_I16: return *(const short*)v;
    case T_U16: return *(const unsigned short*)v;
    case T_I32: return *(const long*)v;
    case T_F32: return *(const float*)v;
    case T_U32: case T_PTR: return (double)*(const DWORD*)v;
    default: return 0;
    }
}

static void FormatValue(const WatchEntry* e, int state, const BYTE* v, char* out, int size)
{
    int i;
    if (state == READ_NONE) {
        lstrcpynA(out, "?", size);
        return;
    }
    if (state == READ_MISSING) {
        lstrcpynA(out, "-", size);
        return;
    }
    switch (e->type) {
    case T_I8: case T_U8: case T_I16: case T_U16: case T_I32:
        _snprintf(out, size, "%.0f", Numeric(e, v));
        break;
    case T_U32:
        _snprintf(out, size, "%lu", *(const DWORD*)v);
        break;
    case T_F32:
        _snprintf(out, size, "%.7g", (double)*(const float*)v);
        break;
    case T_PTR:
        _snprintf(out, size, "0x%08lx", *(const DWORD*)v);
        break;
    default:
        out[0] = 0;
        for (i = 0; i < e->size && i * 2 + 3 < size; i++)
            sprintf(out + i * 2, "%02x", v[i]);
    }
    out[size - 1] = 0;
}

/* ---- logging ---- */

static DWORD Now(void)
{
    return FixedClockEnabled() ? FixedClockTime() : GetTickCount() - s_startTicks;
}

static void LogEvent(const char* event, const char* name, const char* before, const char* after,
                     const char* note)
{
    char state[64];
    if (!s_log)
        return;
    DescribeGameState(state, sizeof(state));
    fprintf(s_log, "%lu\t%lu\t%s\t%s\t%s\t%s\t%s\t%s\n", s_frame, Now(), state, event, name,
            before, after, note ? note : "");
}

static void LogEntry(WatchEntry* e, const char* event, int state, const BYTE* value,
                     const char* note)
{
    char before[WATCH_BYTES * 2 + 8], after[WATCH_BYTES * 2 + 8];
    FormatValue(e, e->loggedState, e->logged, before, sizeof(before));
    FormatValue(e, state, value, after, sizeof(after));
    LogEvent(event, e->name, before, after, note);
    e->loggedState = state;
    memcpy(e->logged, value, e->size);
}

static int IsNumeric(const WatchEntry* e)
{
    return e->type != T_BYTES && e->type != T_PTR;
}

static void FlushBusy(WatchEntry* e)
{
    char note[96];
    if (!e->suppressed)
        return;
    if (IsNumeric(e))
        _snprintf(note, sizeof(note), "changes=%d min=%.7g max=%.7g", e->suppressed, e->low,
                  e->high);
    else
        _snprintf(note, sizeof(note), "changes=%d", e->suppressed);
    note[sizeof(note) - 1] = 0;
    LogEntry(e, "busy", e->lastState, e->last, note);
    e->suppressed = 0;
}

static void WatchEntryFrame(WatchEntry* e)
{
    BYTE value[WATCH_BYTES];
    int state;

    memset(value, 0, sizeof(value));
    state = ReadEntry(e, value, NULL);
    if (s_frame - e->burstStart >= BURST_FRAMES) {
        FlushBusy(e);
        e->burstStart = s_frame;
        e->burstLines = 0;
    }
    if (state == e->lastState && (state != READ_VALUE || !memcmp(value, e->last, e->size)))
        return;
    if (e->lastState == READ_NONE) {
        char type[16];
        static const char* kTypes[] = {"", "i8", "u8", "i16", "u16", "i32", "u32", "f32", "ptr"};
        if (e->type == T_BYTES)
            sprintf(type, "bytes:%d", e->size);
        else
            lstrcpyA(type, kTypes[e->type]);
        LogEntry(e, "init", state, value, type); /* the note names the type */
    } else if (e->burstLines >= BURST_LINES && state == READ_VALUE && e->lastState == READ_VALUE) {
        double n = Numeric(e, value);
        if (!e->suppressed) {
            e->low = e->high = n;
        }
        if (n < e->low)
            e->low = n;
        if (n > e->high)
            e->high = n;
        e->suppressed++;
    } else {
        LogEntry(e, "change", state, value, NULL);
        e->burstLines++;
    }
    e->lastState = state;
    memcpy(e->last, value, e->size);
}

/* ---- poke ---- */

static int FindEntry(const char* name)
{
    int i;
    for (i = 0; i < s_entryCount; i++)
        if (!strcmp(s_entries[i].name, name))
            return i;
    return -1;
}

static int HexDigit(int c)
{
    if (c >= '0' && c <= '9')
        return c - '0';
    if (c >= 'a' && c <= 'f')
        return c - 'a' + 10;
    if (c >= 'A' && c <= 'F')
        return c - 'A' + 10;
    return -1;
}

/* Encodes `text` as a value of the entry's type. */
static int EncodeValue(const WatchEntry* e, const char* text, BYTE* out)
{
    char* end;
    int i;
    memset(out, 0, WATCH_BYTES);
    if (e->type == T_F32) {
        float f = (float)strtod(text, &end);
        memcpy(out, &f, 4);
        return *end == 0 && end != text;
    }
    if (e->type == T_BYTES) {
        if ((int)strlen(text) != e->size * 2)
            return 0;
        for (i = 0; i < e->size; i++) {
            int hi = HexDigit(text[2 * i]), lo = HexDigit(text[2 * i + 1]);
            if (hi < 0 || lo < 0)
                return 0;
            out[i] = (BYTE)(hi * 16 + lo);
        }
        return 1;
    }
    {
        long v = text[0] == '-' ? strtol(text, &end, 0) : (long)strtoul(text, &end, 0);
        memcpy(out, &v, 4); /* little endian: the low bytes come first */
        return *end == 0 && end != text;
    }
}

static int ParsePokeLine(const char* text, Poke* out, char* error, int errorSize)
{
    char line[1024];
    char* tokens[8];
    int count, at = 1;
    DWORD number;

    memset(out, 0, sizeof(*out));
    count = Tokenize(text, line, sizeof(line), tokens, 8);
    if (count == 0)
        return 0;
    if (!strcmp(tokens[0], "key")) {
        if (count != 4 || (tokens[1][0] != 'F' && tokens[1][0] != 'f') ||
            !ParseNumber(tokens[1] + 1, &number) || number < 1 || number > 12) {
            _snprintf(error, errorSize, "expected: key F<1-12> <name> <value>");
            return -1;
        }
        out->key = VK_F1 + (int)number - 1;
        at = 2;
    } else {
        if (count != 3 || !ParseNumber(tokens[0], &out->frame)) {
            _snprintf(error, errorSize, "expected: <frame> <name> <value>");
            return -1;
        }
    }
    out->entry = FindEntry(tokens[at]);
    if (out->entry < 0) {
        _snprintf(error, errorSize, "%s is not in the watch list", tokens[at]);
        return -1;
    }
    if (strlen(tokens[at + 1]) >= sizeof(out->value)) {
        _snprintf(error, errorSize, "value too long");
        return -1;
    }
    lstrcpyA(out->value, tokens[at + 1]);
    {
        BYTE bytes[WATCH_BYTES];
        if (!EncodeValue(&s_entries[out->entry], out->value, bytes)) {
            _snprintf(error, errorSize, "%s does not fit %s", out->value, tokens[at]);
            return -1;
        }
    }
    return 1;
}

static void ApplyPoke(Poke* p)
{
    WatchEntry* e = &s_entries[p->entry];
    BYTE bytes[WATCH_BYTES];
    char note[64];
    DWORD a;
    int ok = 0;

    EncodeValue(e, p->value, bytes);
    if (Resolve(e, &a)) {
        __try {
            memcpy((void*)a, bytes, e->size);
            ok = 1;
        } __except (EXCEPTION_EXECUTE_HANDLER) {
            ok = 0;
        }
    }
    if (ok)
        _snprintf(note, sizeof(note), "at 0x%08lx", a);
    else
        _snprintf(note, sizeof(note), "failed: address not readable");
    note[sizeof(note) - 1] = 0;
    LogEvent("poke", e->name, "", p->value, note);
}

static void PokeFrame(void)
{
    int i;
    for (i = 0; i < s_pokeCount; i++) {
        Poke* p = &s_pokes[i];
        if (p->key) {
            int down = (GetAsyncKeyState(p->key) & 0x8000) != 0;
            if (down && !p->down)
                ApplyPoke(p);
            p->down = down;
        } else if (!p->done && s_frame >= p->frame) {
            p->done = 1;
            ApplyPoke(p);
        }
    }
}

/* ---- hardware breakpoints ---- */

typedef LONG(WINAPI* VectoredHandler)(EXCEPTION_POINTERS*);
typedef PVOID(WINAPI* AddVectoredHandler)(ULONG first, VectoredHandler handler);

static int s_breakEntry[BREAK_SLOTS];  /* watch entry per debug register, -1 if none */
static DWORD s_breakAddress[BREAK_SLOTS];
static int s_breakCount;
static DWORD s_wanted[BREAK_SLOTS + 1]; /* addresses, then DR7 */
static HANDLE s_gameThread, s_armRequest, s_armDone;
static volatile LONG s_armResult;
static Hit s_hits[HIT_MAX];
static volatile LONG s_hitCount;
static LONG s_hitsLost;
static BYTE* s_codeStart;
static BYTE* s_codeEnd;

static int InCode(DWORD address)
{
    return (BYTE*)address >= s_codeStart + 6 && (BYTE*)address < s_codeEnd;
}

static int FollowsCall(DWORD address)
{
    const BYTE* p = (const BYTE*)address;
    return p[-5] == 0xe8 || (p[-2] == 0xff && (p[-1] & 0x38) == 0x10) ||
           (p[-3] == 0xff && (p[-2] & 0x38) == 0x10) || (p[-6] == 0xff && (p[-5] & 0x38) == 0x10);
}

/* The nearest return address into the executable on the stack. */
static DWORD NearestCaller(DWORD esp)
{
    const DWORD* stack = (const DWORD*)esp;
    int depth;
    __try {
        for (depth = 0; depth < 512; depth++) {
            DWORD value = stack[depth];
            if (InCode(value) && FollowsCall(value))
                return value;
        }
    } __except (EXCEPTION_EXECUTE_HANDLER) {
    }
    return 0;
}

static void RecordHit(int slot, DWORD eip, DWORD caller)
{
    LONG i, count = s_hitCount;
    for (i = 0; i < count; i++)
        if (s_hits[i].slot == slot && s_hits[i].eip == eip && s_hits[i].caller == caller) {
            InterlockedIncrement(&s_hits[i].count);
            return;
        }
    if (count >= HIT_MAX) {
        InterlockedIncrement(&s_hitsLost);
        return;
    }
    s_hits[count].slot = slot;
    s_hits[count].eip = eip;
    s_hits[count].caller = caller;
    s_hits[count].count = 1;
    s_hitCount = count + 1;
}

static LONG WINAPI BreakHandler(EXCEPTION_POINTERS* info)
{
    CONTEXT* c = info->ContextRecord;
    DWORD status = c->Dr6;
    int slot, hit = 0;
    if (info->ExceptionRecord->ExceptionCode != EXCEPTION_SINGLE_STEP || !s_breakCount)
        return EXCEPTION_CONTINUE_SEARCH;
    if (!(c->ContextFlags & CONTEXT_DEBUG_REGISTERS & ~CONTEXT_i386) || !(status & 0xf)) {
        /* No debug status: an execute breakpoint is told by its address, a
           data hit goes to the only data slot if there is one. */
        int data = -1, datas = 0;
        status = 0;
        for (slot = 0; slot < s_breakCount; slot++) {
            if (s_entries[s_breakEntry[slot]].breakKind == BREAK_EXECUTE) {
                if (c->Eip == s_breakAddress[slot])
                    status |= 1u << slot;
            } else {
                data = slot;
                datas++;
            }
        }
        if (!status && datas == 1)
            status = 1u << data;
    }
    for (slot = 0; slot < s_breakCount; slot++) {
        if (!(status & (1u << slot)) || s_breakEntry[slot] < 0)
            continue;
        hit = 1;
        if (s_entries[s_breakEntry[slot]].breakKind == BREAK_EXECUTE) {
            RecordHit(slot, c->Eip, *(DWORD*)c->Esp);
            c->EFlags |= 0x10000; /* RF: run the instruction without breaking again */
        } else {
            RecordHit(slot, c->Eip, NearestCaller(c->Esp));
        }
    }
    if (!hit)
        return EXCEPTION_CONTINUE_SEARCH;
    c->Dr6 = 0;
    return EXCEPTION_CONTINUE_EXECUTION;
}

/* Sets the game thread's debug registers from a second thread: a thread's
   own debug registers cannot be loaded with SetThreadContext. */
static DWORD WINAPI ArmThread(void* unused)
{
    CONTEXT context;
    (void)unused;
    for (;;) {
        LONG ok = 0;
        WaitForSingleObject(s_armRequest, INFINITE);
        if (SuspendThread(s_gameThread) != (DWORD)-1) {
            memset(&context, 0, sizeof(context));
            context.ContextFlags = CONTEXT_DEBUG_REGISTERS;
            if (GetThreadContext(s_gameThread, &context)) {
                context.Dr0 = s_wanted[0];
                context.Dr1 = s_wanted[1];
                context.Dr2 = s_wanted[2];
                context.Dr3 = s_wanted[3];
                context.Dr6 = 0;
                context.Dr7 = s_wanted[4];
                ok = SetThreadContext(s_gameThread, &context) != 0;
            }
            ResumeThread(s_gameThread);
        }
        s_armResult = ok;
        SetEvent(s_armDone);
    }
}

static int BreakLength(DWORD address, int size, int kind)
{
    if (kind == BREAK_EXECUTE)
        return 1;
    if (size >= 4 && !(address & 3))
        return 4;
    if (size >= 2 && !(address & 1))
        return 2;
    return 1;
}

static void Arm(void)
{
    static const DWORD kLengthBits[5] = {0, 0, 1, 0, 3};
    DWORD dr7 = 0;
    int slot;
    char note[96];
    for (slot = 0; slot < s_breakCount; slot++) {
        WatchEntry* e = &s_entries[s_breakEntry[slot]];
        DWORD a = s_breakAddress[slot];
        DWORD rw = e->breakKind == BREAK_EXECUTE ? 0 : e->breakKind == BREAK_WRITE ? 1 : 3;
        DWORD len = kLengthBits[BreakLength(a, e->size, e->breakKind)];
        s_wanted[slot] = a;
        if (a)
            dr7 |= (1u << (slot * 2)) | (rw << (16 + slot * 4)) | (len << (18 + slot * 4));
    }
    s_wanted[4] = dr7;
    ResetEvent(s_armDone);
    SetEvent(s_armRequest);
    if (WaitForSingleObject(s_armDone, 2000) != WAIT_OBJECT_0)
        s_armResult = 0;
    for (slot = 0; slot < s_breakCount; slot++) {
        WatchEntry* e = &s_entries[s_breakEntry[slot]];
        _snprintf(note, sizeof(note), "dr%d %s 0x%08lx len %d%s", slot,
                  e->breakKind == BREAK_EXECUTE ? "execute"
                  : e->breakKind == BREAK_WRITE ? "write" : "read/write",
                  s_breakAddress[slot], BreakLength(s_breakAddress[slot], e->size, e->breakKind),
                  s_armResult ? "" : " (SetThreadContext failed)");
        note[sizeof(note) - 1] = 0;
        LogEvent("arm", e->name, "", s_breakAddress[slot] ? "on" : "off", note);
    }
}

static void InstallBreakpoints(void)
{
    AddVectoredHandler add = (AddVectoredHandler)GetProcAddress(GetModuleHandleA("kernel32.dll"),
                                                                "AddVectoredExceptionHandler");
    BYTE* base = (BYTE*)GetModuleHandleA(NULL);
    IMAGE_NT_HEADERS* nt = (IMAGE_NT_HEADERS*)(base + ((IMAGE_DOS_HEADER*)base)->e_lfanew);
    int i;

    for (i = 0; i < BREAK_SLOTS; i++)
        s_breakEntry[i] = -1;
    for (i = 0; i < s_entryCount; i++) {
        if (!s_entries[i].breakKind)
            continue;
        if (s_breakCount == BREAK_SLOTS) {
            LogLine("watch: %s: only %d break entries; the rest are watched only",
                    s_entries[i].name, BREAK_SLOTS);
            s_entries[i].breakKind = BREAK_NONE;
            continue;
        }
        s_breakEntry[s_breakCount++] = i;
    }
    if (!s_breakCount)
        return;
    s_codeStart = base + nt->OptionalHeader.BaseOfCode;
    s_codeEnd = s_codeStart + nt->OptionalHeader.SizeOfCode;
    if (!add || !DuplicateHandle(GetCurrentProcess(), GetCurrentThread(), GetCurrentProcess(),
                                 &s_gameThread, THREAD_SUSPEND_RESUME | THREAD_GET_CONTEXT |
                                 THREAD_SET_CONTEXT, FALSE, 0)) {
        LogLine("watch: breakpoints unavailable (no vectored handlers or thread handle)");
        s_breakCount = 0;
        return;
    }
    add(1, BreakHandler);
    s_armRequest = CreateEventA(NULL, FALSE, FALSE, NULL);
    s_armDone = CreateEventA(NULL, TRUE, FALSE, NULL);
    CloseHandle(CreateThread(NULL, 0, ArmThread, NULL, 0, NULL));
    LogLine("watch: %d hardware breakpoint(s) on the game thread", s_breakCount);
}

/* Logs each distinct hit once, then its count every HIT_REPORT_FRAMES. */
static void ReportHits(void)
{
    static const char* kEvents[] = {"", "write", "", "access", "exec"};
    LONG i, count = s_hitCount;
    char eip[16], caller[16], note[64];

    for (i = 0; i < count; i++) {
        Hit* h = &s_hits[i];
        LONG n = h->count;
        WatchEntry* e = &s_entries[s_breakEntry[h->slot]];
        if (n == h->reported)
            continue;
        if (h->reported && s_frame - h->reportedFrame < HIT_REPORT_FRAMES)
            continue;
        sprintf(eip, "0x%08lx", h->eip);
        sprintf(caller, "0x%08lx", h->caller);
        _snprintf(note, sizeof(note), "hits=%ld", n);
        note[sizeof(note) - 1] = 0;
        LogEvent(kEvents[e->breakKind], e->name, eip, caller, note);
        h->reported = n;
        h->reportedFrame = s_frame;
    }
}

/* Re-arms the debug registers when an entry's pointer chain moved. */
static void BreakFrame(void)
{
    int slot, moved = 0;

    for (slot = 0; slot < s_breakCount; slot++) {
        DWORD a = 0;
        if (!Resolve(&s_entries[s_breakEntry[slot]], &a))
            a = 0;
        if (a != s_breakAddress[slot]) {
            s_breakAddress[slot] = a;
            moved = 1;
        }
    }
    if (moved)
        Arm();
    ReportHits();
}

/* ---- set-up ---- */

static FILE* OpenBeside(const char* name, const char* mode)
{
    char path[MAX_PATH], *slash;
    GetModuleFileNameA(NULL, path, sizeof(path));
    slash = strrchr(path, 0x5c);
    lstrcpyA(slash ? slash + 1 : path, name);
    return fopen(path, mode);
}

/* Reads a watch list (and a poke list, if `pokes` is given). Returns the
   number of malformed lines, each logged. */
static int LoadLists(const char* watches, const char* pokes)
{
    char line[1024], error[128];
    int errors = 0, number = 0, result;
    FILE* f = fopen(watches, "r");

    if (!f) {
        LogLine("watch: cannot open %s", watches);
        return 1;
    }
    while (fgets(line, sizeof(line), f)) {
        number++;
        if (s_entryCount == WATCH_MAX) {
            LogLine("watch: %s: more than %d entries; the rest are ignored", watches, WATCH_MAX);
            break;
        }
        result = ParseWatchLine(line, &s_entries[s_entryCount], error, sizeof(error));
        if (result < 0) {
            LogLine("watch: %s:%d: %s", watches, number, error);
            errors++;
        } else if (result > 0) {
            if (FindEntry(s_entries[s_entryCount].name) >= 0) {
                LogLine("watch: %s:%d: %s is listed twice", watches, number,
                        s_entries[s_entryCount].name);
                errors++;
            } else {
                s_entryCount++;
            }
        }
    }
    fclose(f);
    if (!pokes)
        return errors;
    f = fopen(pokes, "r");
    if (!f) {
        LogLine("watch: cannot open %s", pokes);
        return errors + 1;
    }
    number = 0;
    while (fgets(line, sizeof(line), f) && s_pokeCount < POKE_MAX) {
        number++;
        result = ParsePokeLine(line, &s_pokes[s_pokeCount], error, sizeof(error));
        if (result < 0) {
            LogLine("watch: %s:%d: %s", pokes, number, error);
            errors++;
        } else if (result > 0) {
            s_pokeCount++;
        }
    }
    fclose(f);
    return errors;
}

static int StartWatch(void)
{
    char watches[MAX_PATH], pokes[MAX_PATH];
    int havePokes;
    if (!GetEnvironmentVariableA("MCM2_WATCH", watches, sizeof(watches)))
        return 0;
    havePokes = GetEnvironmentVariableA("MCM2_POKE", pokes, sizeof(pokes)) != 0;
    LoadLists(watches, havePokes ? pokes : NULL);
    if (!s_entryCount) {
        LogLine("watch: no entries in %s; watch off", watches);
        return 0;
    }
    s_log = OpenBeside("watchlog.txt", "w");
    if (!s_log) {
        LogLine("watch: cannot write watchlog.txt; watch off");
        return 0;
    }
    s_startTicks = GetTickCount();
    fprintf(s_log, "# mcm2 watchlog 1: %d entries from %s, %d pokes, time is %s ms\n",
            s_entryCount, watches, s_pokeCount, FixedClockEnabled() ? "fixed-clock" : "wall");
    fprintf(s_log, "# frame\ttime\tstate\tevent\tname\told\tnew\tnote\n");
    LogLine("watch: %d entries, %d pokes; writing watchlog.txt", s_entryCount, s_pokeCount);
    InstallBreakpoints();
    return 1;
}

/* Scroll Lock writes a numbered `mark` line, so the player can note what they
   did at that moment (a key players rarely bind). Untested in the game: if
   its DirectInput keyboard hides the key from GetAsyncKeyState, no marks
   appear. */
static void LogMark(void)
{
    static int s_marks;
    char number[16];
    sprintf(number, "%d", ++s_marks);
    LogEvent("mark", "-", "", number, "Scroll Lock");
}

static void MarkFrame(void)
{
    static int s_down;
    int down = (GetAsyncKeyState(VK_SCROLL) & 0x8000) != 0;
    if (down && !s_down)
        LogMark();
    s_down = down;
}

void WatchFrame(void)
{
    static int s_state; /* 0 untried, 1 on, 2 off */
    int i;
    if (s_state == 0) {
        s_state = 2;
        if (StartWatch())
            s_state = 1;
    }
    if (s_state != 1)
        return;
    s_frame++;
    MarkFrame();
    PokeFrame();
    for (i = 0; i < s_entryCount; i++)
        WatchEntryFrame(&s_entries[i]);
    if (s_breakCount)
        BreakFrame();
    fflush(s_log); /* a crash keeps every frame before it */
}

/* Writes what the last frames held back (busy summaries, hit counts); called
   when the DLL unloads. */
void WatchShutdown(void)
{
    int i;
    LONG k;
    if (!s_log)
        return;
    for (i = 0; i < s_entryCount; i++)
        FlushBusy(&s_entries[i]);
    if (s_breakCount) {
        for (k = 0; k < s_hitCount; k++)
            s_hits[k].reportedFrame = s_frame - HIT_REPORT_FRAMES; /* report every count now */
        ReportHits(); /* no re-arming: the arming thread is gone at unload */
    }
    if (s_hitsLost)
        LogEvent("lost", "-", "", "", "more than HIT_MAX distinct breakpoint hits");
    fprintf(s_log, "# end at frame %lu\n", s_frame);
    fclose(s_log);
    s_log = NULL;
}
