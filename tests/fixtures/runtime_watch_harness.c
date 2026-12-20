/*
 * Drives runtime/d3drm/watch.c without the game (tests/test_runtime_watch.py):
 * the watch-list and poke parsers, change logging through pointer hops and
 * vtable guards, busy summaries, pokes at a frame, and the hardware write
 * and execute breakpoints on this thread. watch.c is included, so its
 * statics are visible; the rest of the runtime is stubbed. Prints one line
 * per check and exits nonzero if any failed.
 *
 *   harness.exe          parser checks, then a watched run (needs a writable cwd)
 *   harness.exe unset    MCM2_WATCH unset: WatchFrame must do nothing
 *   harness.exe parse F  load watch list F as the runtime would, count errors
 */
#include "watch.c"

/* ---- stubs for the rest of the runtime ---- */

void LogLine(const char* format, ...)
{
    va_list args;
    va_start(args, format);
    printf("  log: ");
    vprintf(format, args);
    printf("\n");
    va_end(args);
}

/* The time column then reads 0 on every line. */
int FixedClockEnabled(void) { return 1; }
DWORD FixedClockTime(void) { return 0; }

static int s_phase;

void DescribeGameState(char* out, int size)
{
    _snprintf(out, size, "M%d", 100 + s_phase);
    out[size - 1] = 0;
}

typedef struct Fake {
    DWORD vtable;
    int count;
    float speed;
    short level;
    BYTE tag[6];
} Fake;

static Fake s_object = {0x00551234, 5, 1.5f, -2, {1, 2, 3, 4, 5, 6}};
static Fake* g_object = &s_object;
static Fake* g_null;
static int g_ticker;
static volatile int s_targetCalls;

DWORD GameSymbol(const char* name)
{
    if (!strcmp(name, "?g_object@@3PAUFake@@A"))
        return (DWORD)&g_object;
    return 0;
}

static int s_failures;

static void Check(int ok, const char* what)
{
    printf("%s %s\n", ok ? "ok" : "FAIL", what);
    if (!ok)
        s_failures++;
}

/* A write the breakpoint sees; volatile so the compiler keeps the store. */
static void SetCount(int value)
{
    *(volatile int*)&s_object.count = value;
}

static void Target(void)
{
    s_targetCalls++;
}

/* ---- parser ---- */

static void ParserChecks(void)
{
    WatchEntry e;
    Poke p;
    char error[128];
    int r;

    r = ParseWatchLine("game.field_0x4c  ?LpGame@@3PAVTrackGame@@A -> +0x4c : i32  # note", &e,
                       error, sizeof(error));
    Check(r == 1 && !strcmp(e.name, "game.field_0x4c") && !strcmp(e.symbol, "?LpGame@@3PAVTrackGame@@A")
          && e.base == 0 && e.opCount == 2 && e.ops[0].kind == OP_DEREF && e.ops[1].kind == OP_ADD
          && e.ops[1].offset == 0x4c && e.type == T_I32 && e.size == 4 && !e.breakKind,
          "the README example parses: symbol, deref, offset, i32");
    r = ParseWatchLine("g 0x0059af14:f32 break", &e, error, sizeof(error));
    Check(r == 1 && e.base == 0x0059af14 && !e.symbol[0] && e.opCount == 0 && e.type == T_F32
          && e.breakKind == BREAK_WRITE, "a VA with a glued type and break");
    r = ParseWatchLine("b 0x400000 -> -0x8 +16 vt=0x552a9c|0x552b00 :bytes:12 breakrw", &e, error,
                       sizeof(error));
    Check(r == 1 && e.opCount == 4 && e.ops[1].offset == -8 && e.ops[2].offset == 16
          && e.ops[3].kind == OP_GUARD && e.ops[3].guardCount == 2 && e.ops[3].guards[1] == 0x552b00
          && e.type == T_BYTES && e.size == 12 && e.breakKind == BREAK_READWRITE,
          "negative and decimal offsets, a vtable guard, bytes:N, breakrw");
    r = ParseWatchLine("TrackGameMode::field_0x6e0#2  0x006851a0 +0x2b60:u16", &e, error, sizeof(error));
    Check(r == 1 && !strcmp(e.name, "TrackGameMode::field_0x6e0#2") && e.type == T_U16 &&
          e.ops[0].offset == 0x2b60, "a Class::member name keeps its scope colons");
    r = ParseWatchLine("x 0x401000 : u8 breakx", &e, error, sizeof(error));
    Check(r == 1 && e.type == T_U8 && e.size == 1 && e.breakKind == BREAK_EXECUTE, "u8 and breakx");
    Check(ParseWatchLine("   # only a comment", &e, error, sizeof(error)) == 0, "a comment line is skipped");
    Check(ParseWatchLine("", &e, error, sizeof(error)) == 0, "a blank line is skipped");
    Check(ParseWatchLine("lonely", &e, error, sizeof(error)) == -1, "a name alone is an error");
    Check(ParseWatchLine("n 0x10 : q32", &e, error, sizeof(error)) == -1, "an unknown type is an error");
    Check(ParseWatchLine("n 0x10 : bytes:65", &e, error, sizeof(error)) == -1, "bytes over 64 is an error");
    Check(ParseWatchLine("n 0x10 +zz", &e, error, sizeof(error)) == -1, "a bad offset is an error");
    Check(ParseWatchLine("n 0x10 vt=", &e, error, sizeof(error)) == -1, "an empty guard is an error");
    Check(ParseWatchLine("n 0x10 frob", &e, error, sizeof(error)) == -1, "an unknown token is an error");
    Check(ParseWatchLine("n 0x1g", &e, error, sizeof(error)) == -1, "a bad VA is an error");

    s_entryCount = 0;
    ParseWatchLine("count 0x10 : i32", &s_entries[s_entryCount++], error, sizeof(error));
    ParseWatchLine("speed 0x10 : f32", &s_entries[s_entryCount++], error, sizeof(error));
    ParseWatchLine("tag 0x10 : bytes:2", &s_entries[s_entryCount++], error, sizeof(error));
    r = ParsePokeLine("120 count -3", &p, error, sizeof(error));
    Check(r == 1 && p.frame == 120 && !p.key && p.entry == 0 && !strcmp(p.value, "-3"), "a frame poke");
    r = ParsePokeLine("key F9 speed 2.25", &p, error, sizeof(error));
    Check(r == 1 && p.key == VK_F9 && p.entry == 1, "a key poke");
    Check(ParsePokeLine("key F13 speed 1", &p, error, sizeof(error)) == -1, "F13 is an error");
    Check(ParsePokeLine("5 nobody 1", &p, error, sizeof(error)) == -1, "an unknown name is an error");
    Check(ParsePokeLine("5 speed fast", &p, error, sizeof(error)) == -1, "a non-float for f32 is an error");
    Check(ParsePokeLine("5 tag 0a0", &p, error, sizeof(error)) == -1, "odd hex for bytes:2 is an error");
    Check(ParsePokeLine("5 tag 0aff", &p, error, sizeof(error)) == 1, "hex for bytes:2");
    s_entryCount = 0;
}

/* ---- a watched run ---- */

static int FileContains(const char* path, const char* text)
{
    char line[512];
    int found = 0;
    FILE* f = fopen(path, "r");
    if (!f)
        return 0;
    while (!found && fgets(line, sizeof(line), f))
        found = strstr(line, text) != NULL;
    fclose(f);
    return found;
}

static void Frames(int n)
{
    while (n-- > 0)
        WatchFrame();
}

static void WatchedRun(void)
{
    char text[64];
    FILE* f = fopen("watch.txt", "w");
    void (*volatile target)(void) = Target;
    int i;

    fprintf(f, "# fake game memory\n");
    fprintf(f, "obj.count ?g_object@@3PAUFake@@A -> +0x4 : i32 break\n");
    fprintf(f, "obj.speed 0x%08lx -> +8 : f32\n", (DWORD)&g_object);
    fprintf(f, "obj.level 0x%08lx -> +0xc : i16\n", (DWORD)&g_object);
    fprintf(f, "obj.tag 0x%08lx -> +0xe : bytes:6\n", (DWORD)&g_object);
    fprintf(f, "obj.guarded 0x%08lx -> vt=0x1|0x00551234 +4 : i32\n", (DWORD)&g_object);
    fprintf(f, "obj.wrong 0x%08lx -> vt=0x1 +4 : i32\n", (DWORD)&g_object);
    fprintf(f, "null.count 0x%08lx -> +4 : i32\n", (DWORD)&g_null);
    fprintf(f, "ticker 0x%08lx : u32\n", (DWORD)&g_ticker);
    fprintf(f, "target 0x%08lx : u8 breakx\n", (DWORD)Target);
    fclose(f);
    f = fopen("poke.txt", "w");
    fprintf(f, "3 obj.count 77\nkey F9 obj.speed 9.5\n");
    fclose(f);
    SetEnvironmentVariableA("MCM2_WATCH", "watch.txt");
    SetEnvironmentVariableA("MCM2_POKE", "poke.txt");
    DeleteFileA("watchlog.txt");

    Frames(1);                                   /* frame 1: init lines */
    Check(s_entryCount == 9 && s_pokeCount == 2, "nine entries and two pokes loaded");
    Check(s_breakCount == 2, "two breakpoints taken");
    s_phase = 1;
    s_object.level = 40;
    Frames(2);                                   /* frames 2-3: poke at 3 */
    Check(s_object.count == 77, "the frame-3 poke wrote obj.count");
    SetCount(78);                                /* the breakpoint sees this write */
    for (i = 0; i < 2; i++)                      /* one call site, two hits */
        target();
    Frames(1);
    g_null = &s_object;                          /* the null hop resolves */
    s_phase = 2;
    Frames(1);
    g_object = NULL;                             /* every obj.* entry reads '-' */
    Frames(1);
    g_object = &s_object;
    for (i = 0; i < 200; i++) {                  /* a busy entry */
        g_ticker = i;
        Frames(1);
    }
    LogMark();                                   /* what Scroll Lock does */
    WatchShutdown();                             /* flushes the last busy window */
    Check(s_targetCalls == 2, "the execute breakpoint let both calls run");

    Check(FileContains("watchlog.txt", "\tinit\tobj.count\t?\t5\ti32"), "init line with the first value and the type");
    Check(FileContains("watchlog.txt", "\tinit\tobj.speed\t?\t1.5\t"), "f32 formatted");
    Check(FileContains("watchlog.txt", "\tinit\tobj.tag\t?\t010203040506\tbytes:6"), "bytes formatted as hex");
    Check(FileContains("watchlog.txt", "\tinit\tobj.guarded\t?\t5\t"), "a matching vtable guard reads");
    Check(FileContains("watchlog.txt", "\tinit\tobj.wrong\t?\t-\t"), "a failing vtable guard reads -");
    Check(FileContains("watchlog.txt", "\tinit\tnull.count\t?\t-\t"), "a null hop reads -");
    Check(FileContains("watchlog.txt", "2\t0\tM101\tchange\tobj.level\t-2\t40\t"),
          "a change line with frame, state, old and new");
    Check(FileContains("watchlog.txt", "3\t0\tM101\tpoke\tobj.count\t\t77\tat 0x"), "the poke is logged");
    Check(FileContains("watchlog.txt", "\tchange\tobj.count\t5\t77\t"), "the poked value is seen");
    Check(FileContains("watchlog.txt", "\tchange\tobj.count\t77\t78\t"), "the breakpoint's write is seen");
    Check(FileContains("watchlog.txt", "\tchange\tnull.count\t-\t78\t"), "the resolved null hop is seen");
    Check(FileContains("watchlog.txt", "\tchange\tobj.count\t78\t-\t"), "a lost pointer reads -");
    Check(FileContains("watchlog.txt", "\tbusy\tticker\t"), "a busy entry is summarised");
    Check(FileContains("watchlog.txt", "min="), "the summary gives the range");
    Check(FileContains("watchlog.txt", "\tarm\tobj.count\t\ton\tdr0 write 0x"), "the write breakpoint is armed");
    Check(FileContains("watchlog.txt", "\tarm\ttarget\t\ton\tdr1 execute"), "the execute breakpoint is armed");
    sprintf(text, "\texec\ttarget\t0x%08lx\t", (DWORD)Target);
    Check(FileContains("watchlog.txt", text), "the execute hit names the function");
    Check(FileContains("watchlog.txt", "\twrite\tobj.count\t0x"), "the write hit is logged");
    Check(FileContains("watchlog.txt", "hits=2"), "the execute hit counts both calls");
    Check(FileContains("watchlog.txt", "\tmark\t-\t\t1\tScroll Lock"), "a numbered mark line");
    Check(FileContains("watchlog.txt", "# end at frame 206"), "the unload line closes the log");
    {
        /* The write's EIP is just after the store inside SetCount. */
        LONG k;
        int inside = 0;
        for (k = 0; k < s_hitCount; k++)
            if (s_hits[k].slot == 0 && s_hits[k].eip > (DWORD)SetCount &&
                s_hits[k].eip < (DWORD)SetCount + 32)
                inside = 1;
        Check(inside, "the write hit's EIP lies in the writing function");
    }
}

int main(int argc, char** argv)
{
    if (argc > 2 && !strcmp(argv[1], "parse")) {
        /* harness.exe parse FILE: load a watch list as the runtime would */
        int errors = LoadLists(argv[2], NULL), i, breaks = 0;
        for (i = 0; i < s_entryCount; i++)
            breaks += s_entries[i].breakKind != BREAK_NONE;
        printf("parsed %d entries, %d break, %d error(s)\n", s_entryCount, breaks, errors);
        return errors != 0;
    }
    if (argc > 1 && !strcmp(argv[1], "unset")) {
        DeleteFileA("watchlog.txt");
        SetEnvironmentVariableA("MCM2_WATCH", NULL);
        Frames(3);
        Check(GetFileAttributesA("watchlog.txt") == (DWORD)-1, "unset: no watchlog.txt");
        Check(s_entryCount == 0, "unset: nothing loaded");
    } else {
        ParserChecks();
        WatchedRun();
    }
    printf("passed: %d failure(s)\n", s_failures);
    return s_failures != 0;
}
