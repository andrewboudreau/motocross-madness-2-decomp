/*
 * Drives runtime/d3drm/present.c and vtrace.c against fake DirectDraw objects
 * (tests/test_runtime_display.py links them with this file): the emulated
 * mode table, the emulated primary's release of its chain, and the Z-buffer
 * replacement on a second render target. Prints one line per check and exits
 * nonzero if any failed. With the argument "native" (run with
 * MCM2_NATIVE_FULLSCREEN=1) it checks that the system's modes pass through.
 */
#include <windows.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "runtime.h"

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

void FixedClockFrame(void) {}
void PortedAutoRaceTick(void) {}
void LogFrameState(void) {}
void WatchFrame(void) {}
void CountRaceFrame(void) {}
int ScriptedKeysEnabled(void) { return 0; }
DWORD ScriptedKeyEvents(DWORD size, BYTE* data, DWORD room) { return 0; }

static int s_failures;

static void Check(int ok, const char* what)
{
    printf("%s %s\n", ok ? "ok" : "FAIL", what);
    if (!ok)
        s_failures++;
}

#define SLOT(object, slot) ((*(void***)(object))[slot])
typedef ULONG(__stdcall* RefCall)(void*);
typedef HRESULT(__stdcall* Call1)(void*, DWORD);
typedef HRESULT(__stdcall* Call2)(void*, DWORD, DWORD);
typedef HRESULT(__stdcall* Call3)(void*, DWORD, DWORD, DWORD);
typedef HRESULT(__stdcall* Call4)(void*, DWORD, DWORD, DWORD, DWORD);
typedef HRESULT(__stdcall* Call5)(void*, DWORD, DWORD, DWORD, DWORD, DWORD);
typedef HRESULT(__stdcall* EnumCallback)(void*, DWORD*, void*);

/* ---- fake IDirectDrawSurface7 ---- */

typedef struct FakeSurface {
    void** vtable;
    LONG references;
    DWORD caps, width, height;
    struct FakeSurface* zbuffer; /* the one attached surface a fake takes */
    int destroyed;
} FakeSurface;

static FakeSurface s_surfaces[128];
static int s_surfaceCount;

static ULONG __stdcall SurfaceAddRef(FakeSurface* self) { return ++self->references; }

static ULONG __stdcall SurfaceRelease(FakeSurface* self)
{
    if (--self->references == 0) {
        self->destroyed = 1;
        if (self->zbuffer) {
            SurfaceRelease(self->zbuffer);
            self->zbuffer = NULL;
        }
    }
    return self->references;
}

static HRESULT __stdcall SurfaceAddAttached(FakeSurface* self, FakeSurface* attached)
{
    if (self->zbuffer)
        return (HRESULT)0x8876000aL; /* DDERR_CANNOTATTACHSURFACE, as ddraw answers */
    self->zbuffer = attached;
    attached->references++;
    return 0;
}

static HRESULT __stdcall SurfaceDeleteAttached(FakeSurface* self, DWORD flags, FakeSurface* attached)
{
    (void)flags;
    if (!attached || self->zbuffer != attached)
        return (HRESULT)0x887600ffL;
    self->zbuffer = NULL;
    SurfaceRelease(attached);
    return 0;
}

static HRESULT __stdcall SurfaceGetDesc(FakeSurface* self, DWORD* desc)
{
    DWORD size = desc[0];
    memset(desc, 0, size);
    desc[0] = size;
    desc[2] = self->height;
    desc[3] = self->width;
    desc[26] = self->caps;
    return 0;
}

static HRESULT __stdcall SurfaceEnumAttached(FakeSurface* self, void* context, EnumCallback callback)
{
    DWORD desc[31];
    if (!self->zbuffer)
        return 0;
    desc[0] = sizeof(desc);
    SurfaceGetDesc(self->zbuffer, desc);
    self->zbuffer->references++;
    callback(self->zbuffer, desc, context);
    return 0;
}

static HRESULT __stdcall SurfaceOk(void* self) { (void)self; return 0; }

static void* s_surfaceVtable[49];

static FakeSurface* NewSurface(const DWORD* desc)
{
    FakeSurface* surface = &s_surfaces[s_surfaceCount++];
    memset(surface, 0, sizeof(*surface));
    surface->vtable = s_surfaceVtable;
    surface->references = 1;
    surface->caps = desc[26];
    surface->height = desc[2];
    surface->width = desc[3];
    return surface;
}

/* ---- fake IDirectDraw7 ---- */

/* The fake system's display modes: width, height, depth, refresh rate. Each
   list stands for one desktop; the emulated table must not depend on it. */
typedef struct SystemMode {
    DWORD width, height, depth, refresh;
} SystemMode;

static const SystemMode kDesktop4k[] = {
    {640, 480, 32, 60},    {800, 600, 32, 60},    {1024, 768, 32, 60},  {1920, 1080, 32, 60},
    {2048, 1536, 32, 60},  {2048, 2048, 32, 60},  {2049, 1536, 32, 60}, {2560, 1440, 32, 144},
    {1024, 4096, 32, 60},  {3840, 2160, 32, 60},
};
static const SystemMode kRemoteSession[] = {{1024, 768, 32, 0}};
static const SystemMode kOldCard[] = {
    {320, 200, 8, 70},   {640, 480, 8, 60},   {640, 480, 16, 60}, {800, 600, 16, 75},
    {1600, 1200, 16, 60}, {1280, 1024, 24, 60}, {1280, 1024, 32, 85},
};
static const SystemMode kNoThirtyTwo[] = {{640, 480, 16, 60}, {1024, 768, 16, 60}};

static const SystemMode* s_systemModes = kDesktop4k;
static int s_systemModeCount = sizeof(kDesktop4k) / sizeof(kDesktop4k[0]);

static void UseSystem(const SystemMode* modes, int count)
{
    s_systemModes = modes;
    s_systemModeCount = count;
}

static HRESULT __stdcall DrawCreateSurface(void* self, DWORD* desc, FakeSurface** out, void* outer)
{
    (void)self;
    (void)outer;
    *out = NewSurface(desc);
    return 0;
}

typedef HRESULT(__stdcall* ModeCallback)(DWORD*, void*);

static void SystemModeDesc(const SystemMode* mode, DWORD* desc)
{
    memset(desc, 0, 31 * sizeof(DWORD));
    desc[0] = 31 * sizeof(DWORD);
    desc[1] = 0x100e | (mode->refresh ? 0x40000 : 0); /* size, pitch, pixel format, refresh */
    desc[2] = mode->height;
    desc[3] = mode->width;
    desc[4] = mode->width * mode->depth / 8;
    desc[6] = mode->refresh;
    desc[18] = 32;
    desc[19] = 0x40 | (mode->depth == 8 ? 0x20 : 0);
    desc[21] = mode->depth;
    if (mode->depth == 16) {
        desc[22] = 0xf800;
        desc[23] = 0x07e0;
        desc[24] = 0x001f;
    } else if (mode->depth > 16) {
        desc[22] = 0xff0000;
        desc[23] = 0xff00;
        desc[24] = 0xff;
    }
}

static HRESULT __stdcall DrawEnumModes(void* self, DWORD flags, void* filter, void* context,
                                       ModeCallback callback)
{
    int i;
    (void)self;
    (void)flags;
    (void)filter;
    for (i = 0; i < s_systemModeCount; i++) {
        DWORD desc[31];
        SystemModeDesc(&s_systemModes[i], desc);
        if (callback(desc, context) == 0)
            break;
    }
    return 0;
}

static DWORD s_setWidth, s_setHeight, s_setDepth;

static HRESULT __stdcall DrawSetDisplayMode(void* self, DWORD width, DWORD height, DWORD depth,
                                            DWORD refresh, DWORD flags)
{
    (void)self;
    (void)refresh;
    (void)flags;
    s_setWidth = width;
    s_setHeight = height;
    s_setDepth = depth;
    return 0;
}

static HRESULT __stdcall DrawOk(void* self) { (void)self; return 0; }

static void* s_drawVtable[32];
static struct { void** vtable; } s_draw = {s_drawVtable};

/* ---- checks ---- */

#define MAX_LISTED 64

typedef struct Listed {
    int count, cancelAfter;
    DWORD modes[MAX_LISTED][31];
} Listed;

static HRESULT __stdcall CollectMode(DWORD* desc, void* context)
{
    Listed* listed = (Listed*)context;
    if (listed->count < MAX_LISTED)
        memcpy(listed->modes[listed->count], desc, sizeof(listed->modes[0]));
    listed->count++;
    return listed->cancelAfter && listed->count >= listed->cancelAfter ? 0 : 1;
}

static HRESULT Enumerate(Listed* listed, const DWORD* filter)
{
    memset(listed, 0, sizeof(*listed));
    return ((Call4)SLOT(&s_draw, 8))(&s_draw, 0, (DWORD)filter, (DWORD)listed,
                                     (DWORD)CollectMode);
}

/* The game's DisplayMode record as EnumDisplayModeCallback (0x4c9660) fills
   it, and its CompareDisplayModes (0x52d120): depth, height, width, buffer
   count, refresh rate. */
typedef struct GameMode {
    int width, height, bitDepth, refreshRate, bufferCount;
} GameMode;

static int CompareGameModes(const void* first, const void* second)
{
    const GameMode* a = (const GameMode*)first;
    const GameMode* b = (const GameMode*)second;
    if (a->bitDepth != b->bitDepth)
        return a->bitDepth - b->bitDepth;
    if (a->height != b->height)
        return a->height - b->height;
    if (a->width != b->width)
        return a->width - b->width;
    if (a->bufferCount != b->bufferCount)
        return a->bufferCount - b->bufferCount;
    return a->refreshRate - b->refreshRate;
}

static void ToGameModes(const Listed* listed, GameMode* modes)
{
    int i;
    for (i = 0; i < listed->count && i < MAX_LISTED; i++) {
        modes[i].width = (int)listed->modes[i][3];
        modes[i].height = (int)listed->modes[i][2];
        modes[i].bitDepth = (int)listed->modes[i][21];
        modes[i].refreshRate = (int)listed->modes[i][6];
        modes[i].bufferCount = 2;
    }
}

/* VideoCard::FindDisplayMode (0x52d250) over the sorted table. */
static int FindGameMode(const GameMode* modes, int count, int width, int height, int depth)
{
    int i;
    for (i = 0; i < count; i++)
        if (modes[i].width == width && modes[i].height == height && modes[i].bitDepth == depth)
            return i;
    return -1;
}

static void CheckModeList(void)
{
    static const struct {
        const SystemMode* modes;
        int count;
        const char* name;
    } systems[] = {
        {kRemoteSession, 1, "a remote session with one mode"},
        {kOldCard, sizeof(kOldCard) / sizeof(kOldCard[0]), "a card with native 8/16/24-bit modes"},
        {kNoThirtyTwo, 2, "a system without 32-bit modes"},
        {kOldCard, 0, "a system that lists no mode"},
    };
    static Listed reference, other;
    GameMode sorted[MAX_LISTED], unsorted[MAX_LISTED];
    DWORD filter[31];
    int i, ok, fits = 1, depths = 1, refresh = 1, aspect = 1, hasLargest = 0, bigEnough = 1;

    UseSystem(kDesktop4k, sizeof(kDesktop4k) / sizeof(kDesktop4k[0]));
    Check(Enumerate(&reference, NULL) == 0, "EnumDisplayModes succeeds");
    Check(reference.count == 24 && reference.count == EmulatedModeCount(),
          "the emulated table lists 24 modes (12 sizes at 8 and 16 bits)");
    for (i = 0; i < reference.count; i++) {
        DWORD* mode = reference.modes[i];
        fits &= ModeFitsDevice(mode[3], mode[2]);
        depths &= mode[21] == 8 || mode[21] == 16;
        refresh &= mode[6] == 0 && !(mode[1] & 0x40000);
        aspect &= mode[3] * 3 == mode[2] * 4 || mode[3] * 9 == mode[2] * 16;
        bigEnough &= mode[3] >= 640 && mode[2] >= 480;
        if (mode[4] != mode[3] * mode[21] / 8 || mode[0] != sizeof(reference.modes[0]))
            depths = 0;
    }
    Check(fits, "no listed mode is wider or taller than 2048");
    Check(depths, "every mode is 8 or 16 bits with a matching pitch");
    Check(refresh, "no mode carries a refresh rate");
    Check(aspect, "every size is 4:3 or 16:9");
    Check(bigEnough, "no size is below 640x480");
    for (i = 0; i < reference.count; i++)
        if (reference.modes[i][3] == 2048 && reference.modes[i][2] == 1536 &&
            reference.modes[i][21] == 16)
            hasLargest = 1;
    Check(hasLargest, "2048x1536x16 is listed");

    /* The game sorts what it is given; the table comes in that order, so
       the enumeration index is the game's mode index. */
    ToGameModes(&reference, unsorted);
    memcpy(sorted, unsorted, sizeof(sorted));
    qsort(sorted, reference.count, sizeof(GameMode), CompareGameModes);
    Check(!memcmp(sorted, unsorted, reference.count * sizeof(GameMode)),
          "the table is already in the game's CompareDisplayModes order");
    Check(FindGameMode(sorted, reference.count, 640, 480, 16) == 12 &&
              EmulatedModeIndex(640, 480, 16) == 12,
          "640x480x16 is mode 12");
    Check(!(sorted[0].width == 640 && sorted[0].height == 480 && sorted[0].bitDepth == 16),
          "mode 0 is not 640x480x16 (ChooseDisplayMode reads index 0 as none)");
    Check(sorted[0].bitDepth == 8 && sorted[12 - 1].bitDepth == 8 && sorted[23].width == 2048 &&
              sorted[23].height == 1536 && sorted[23].bitDepth == 16,
          "modes 0-11 are 8-bit, mode 23 is 2048x1536x16");

    for (i = 0; i < (int)(sizeof(systems) / sizeof(systems[0])); i++) {
        char what[160];
        UseSystem(systems[i].modes, systems[i].count);
        Enumerate(&other, NULL);
        ok = other.count == reference.count &&
             !memcmp(other.modes, reference.modes, reference.count * sizeof(reference.modes[0]));
        sprintf(what, "the same table, byte for byte, on %s", systems[i].name);
        Check(ok, what);
    }
    UseSystem(kDesktop4k, sizeof(kDesktop4k) / sizeof(kDesktop4k[0]));

    /* The caller's filter: DDSD_WIDTH 0x4, DDSD_HEIGHT 0x2, DDSD_PIXELFORMAT 0x1000. */
    memset(filter, 0, sizeof(filter));
    filter[0] = sizeof(filter);
    filter[1] = 0x6;
    filter[2] = 768;
    filter[3] = 1024;
    Enumerate(&other, filter);
    Check(other.count == 2 && other.modes[0][21] == 8 && other.modes[1][21] == 16 &&
              other.modes[1][3] == 1024 && other.modes[1][2] == 768,
          "a 1024x768 filter lists 1024x768 at 8 and 16 bits");
    filter[1] = 0x1000;
    filter[21] = 16;
    Enumerate(&other, filter);
    ok = other.count == 12;
    for (i = 0; i < other.count && i < MAX_LISTED; i++)
        ok &= other.modes[i][21] == 16 && !memcmp(other.modes[i], reference.modes[12 + i],
                                                    sizeof(other.modes[0]));
    Check(ok, "a 16-bit filter lists the twelve 16-bit modes");
    filter[1] = 0x1006;
    filter[2] = 480;
    filter[3] = 640;
    filter[21] = 32;
    Enumerate(&other, filter);
    Check(other.count == 0, "a 640x480x32 filter lists nothing");
    filter[1] = 0x40000;
    filter[6] = 60;
    Enumerate(&other, filter);
    Check(other.count == 0, "a 60 Hz filter lists nothing (the table has no refresh rate)");

    memset(&other, 0, sizeof(other));
    other.cancelAfter = 3;
    ((Call4)SLOT(&s_draw, 8))(&s_draw, 0, 0, (DWORD)&other, (DWORD)CollectMode);
    Check(other.count == 3, "DDENUMRET_CANCEL ends the enumeration");

    Check(ModeFitsDevice(2048, 2048) && !ModeFitsDevice(2049, 480) && !ModeFitsDevice(640, 2049),
          "ModeFitsDevice allows up to 2048 on each side");
}

/* SetFullscreenDisplayMode (0x4ca900) for every listed mode: SetDisplayMode,
   GetDisplayMode, then CreateFlipChain's primary with one back buffer. */
static void CheckEveryModeSets(void)
{
    static Listed listed;
    int i, set = 1, reported = 1, created = 1, indexed = 1;
    Enumerate(&listed, NULL);
    for (i = 0; i < listed.count && i < MAX_LISTED; i++) {
        DWORD* mode = listed.modes[i];
        DWORD desc[31], caps[4];
        void* primary = NULL;
        FakeSurface* back = NULL;
        s_surfaceCount = 0;
        set &= ((Call5)SLOT(&s_draw, 21))(&s_draw, mode[3], mode[2], mode[21], mode[6], 0) == 0;
        indexed &= EmulatedModeIndex(mode[3], mode[2], mode[21]) == i;
        memset(desc, 0, sizeof(desc));
        desc[0] = sizeof(desc);
        ((Call1)SLOT(&s_draw, 12))(&s_draw, (DWORD)desc);
        reported &= desc[3] == mode[3] && desc[2] == mode[2] && desc[21] == 16;
        desc[1] = 0x21; /* DDSD_CAPS | DDSD_BACKBUFFERCOUNT */
        desc[5] = 1;
        desc[26] = 0x200 | 0x10 | 0x8 | 0x2000 | 0x4000;
        if (((Call3)SLOT(&s_draw, 6))(&s_draw, (DWORD)desc, (DWORD)&primary, 0) || !primary) {
            created = 0;
            continue;
        }
        memset(caps, 0, sizeof(caps));
        caps[0] = 0x4; /* DDSCAPS_BACKBUFFER */
        ((Call2)SLOT(primary, 12))(primary, (DWORD)caps, (DWORD)&back);
        created &= back && back->width == mode[3] && back->height == mode[2];
        ((RefCall)SLOT(primary, 2))(primary);
    }
    s_surfaceCount = 0;
    Check(set && s_setWidth == 0, "SetDisplayMode accepts every listed mode (emulated, not passed on)");
    Check(indexed, "EmulatedModeIndex names each mode's table index");
    Check(reported, "GetDisplayMode reports each mode's size in RGB 565");
    Check(created, "the emulated primary and its back buffer take each mode's size");
    Check(EmulatedModeIndex(2560, 1440, 16) == -1 && EmulatedModeIndex(640, 480, 32) == -1,
          "modes outside the table have no index");
}

/* MCM2_NATIVE_FULLSCREEN=1: the system's modes pass through unchanged. */
static void CheckNativeModeList(void)
{
    static Listed listed;
    int i, ok;
    Check(!EmulatesFullscreen(), "the emulation is off");
    Enumerate(&listed, NULL);
    ok = listed.count == (int)(sizeof(kDesktop4k) / sizeof(kDesktop4k[0]));
    for (i = 0; ok && i < listed.count; i++) {
        DWORD desc[31];
        SystemModeDesc(&kDesktop4k[i], desc);
        ok = !memcmp(desc, listed.modes[i], sizeof(desc));
    }
    Check(ok, "EnumDisplayModes passes the system's modes through, larger than 2048 included");
    ((Call5)SLOT(&s_draw, 21))(&s_draw, 1024, 768, 16, 0, 0);
    Check(s_setWidth == 1024 && s_setHeight == 768 && s_setDepth == 16,
          "SetDisplayMode reaches the system");
}

/* The game's CreateFlipChain and InitializeRenderTarget, then a mode switch. */
static void CheckChainRelease(void)
{
    DWORD desc[31], caps[4];
    void* primary = NULL;
    FakeSurface *back = NULL, *back2 = NULL, *z = NULL, *z2 = NULL;
    HRESULT result;

    ((Call5)SLOT(&s_draw, 21))(&s_draw, 1024, 768, 16, 0, 0); /* SetDisplayMode (emulated) */
    memset(desc, 0, sizeof(desc));
    desc[0] = sizeof(desc);
    desc[1] = 0x21; /* DDSD_CAPS | DDSD_BACKBUFFERCOUNT */
    desc[5] = 1;
    desc[26] = 0x200 | 0x10 | 0x8 | 0x2000 | 0x4000;
    result = ((Call3)SLOT(&s_draw, 6))(&s_draw, (DWORD)desc, (DWORD)&primary, 0);
    Check(result == 0 && primary != NULL, "the flip chain's primary is created");
    if (!primary)
        return;
    memset(caps, 0, sizeof(caps));
    caps[0] = 0x4; /* DDSCAPS_BACKBUFFER */
    ((Call2)SLOT(primary, 12))(primary, (DWORD)caps, (DWORD)&back);
    Check(back != NULL && back->width == 1024 && back->height == 768 && (back->caps & 0x4000),
          "GetAttachedSurface returns the video-memory back buffer");
    if (!back)
        return;

    /* InitializeRenderTarget: a Z-buffer attached to the back buffer, then
       the render target's delete releases its own reference only. */
    memset(desc, 0, sizeof(desc));
    desc[0] = sizeof(desc);
    desc[1] = 0x1007;
    desc[2] = 768;
    desc[3] = 1024;
    desc[26] = 0x4000 | 0x20000;
    ((Call3)SLOT(&s_draw, 6))(&s_draw, (DWORD)desc, (DWORD)&z, 0);
    result = ((Call1)SLOT(back, 3))(back, (DWORD)z);
    Check(result == 0, "the first Z-buffer attaches");

    /* A second render target on the same back buffer (the saved mode index
       past the end of the list): the old Z-buffer is replaced. */
    SurfaceRelease(z);
    ((Call3)SLOT(&s_draw, 6))(&s_draw, (DWORD)desc, (DWORD)&z2, 0);
    result = ((Call1)SLOT(back, 3))(back, (DWORD)z2);
    Check(result == 0 && back->zbuffer == z2, "a second Z-buffer replaces the first");
    Check(z->destroyed, "the replaced Z-buffer is destroyed");
    SurfaceRelease(z2);

    /* SetFullscreenDisplayMode -> ReleasePrimarySurface */
    Check(((RefCall)SLOT(primary, 2))(primary) == 0, "the primary's last reference is released");
    Check(back->destroyed, "the back buffer is destroyed with the primary");
    Check(z2->destroyed, "the back buffer's Z-buffer is destroyed with it");

    /* A Direct3D device that still holds the back buffer keeps it. */
    memset(desc, 0, sizeof(desc));
    desc[0] = sizeof(desc);
    desc[1] = 0x21;
    desc[5] = 1;
    desc[26] = 0x200 | 0x10 | 0x8 | 0x2000 | 0x4000;
    primary = NULL;
    ((Call3)SLOT(&s_draw, 6))(&s_draw, (DWORD)desc, (DWORD)&primary, 0);
    ((Call2)SLOT(primary, 12))(primary, (DWORD)caps, (DWORD)&back2);
    SurfaceAddRef(back2); /* the device's reference */
    ((RefCall)SLOT(primary, 2))(primary);
    Check(!back2->destroyed && back2->references == 1,
          "a reference held elsewhere keeps the back buffer alive");
    SurfaceRelease(back2);
    Check(back2->destroyed, "and it goes when that reference is released");
}

/* ---- a fake DirectInput mouse: the activity log ---- */

static void* s_inputVtable[32];
static void* s_mouseVtable[32];
static void** s_input = s_inputVtable;
static void** s_mouse = s_mouseVtable;
static LONG s_mouseState[4];
static HRESULT s_mouseResult;

static HRESULT __stdcall InputOk(void* self) { return 0; }

static HRESULT __stdcall InputCreateDevice(void* self, const GUID* guid, const GUID* iid,
                                           void** out, void* outer)
{
    *out = &s_mouse;
    return 0;
}

static HRESULT __stdcall MouseGetState(void* self, DWORD size, void* data)
{
    if (s_mouseResult >= 0)
        memcpy(data, s_mouseState, size);
    return s_mouseResult;
}

static void PollMouse(void* mouse, LONG dx, LONG dy, BYTE button, HRESULT result)
{
    LONG state[4];
    s_mouseState[0] = dx;
    s_mouseState[1] = dy;
    ((BYTE*)s_mouseState)[12] = button;
    s_mouseResult = result;
    ((HRESULT(__stdcall*)(void*, DWORD, void*))SLOT(mouse, 9))(mouse, 16, state);
}

static void CheckMouseLog(void)
{
    void* mouse = NULL;
    GUID guid;
    int i;
    memset(&guid, 0, sizeof(guid));
    for (i = 0; i < 32; i++)
        s_inputVtable[i] = s_mouseVtable[i] = InputOk;
    s_inputVtable[9] = InputCreateDevice;
    s_mouseVtable[9] = MouseGetState;
    TraceDirectInputObject(&s_input);
    ((HRESULT(__stdcall*)(void*, const GUID*, const GUID*, void**, void*))SLOT(&s_input, 9))(
        &s_input, &guid, &guid, &mouse, NULL);
    Check(mouse == &s_mouse, "the mouse is created");
    ((RefCall)SLOT(mouse, 7))(mouse);
    PollMouse(mouse, 600, 160, 0, 0);
    PollMouse(mouse, -20, 5, 0x80, 0);
    PollMouse(mouse, 0, -7, 0x80, 0);
    PollMouse(mouse, 0, 0, 0, 0);
    PollMouse(mouse, 9, 9, 0, (HRESULT)0x8007000cL);
    ((RefCall)SLOT(mouse, 8))(mouse);
    ((RefCall)SLOT(mouse, 7))(mouse);
}

int main(int argc, char** argv)
{
    int i;
    int native = argc > 1 && !strcmp(argv[1], "native");
    for (i = 0; i < 49; i++)
        s_surfaceVtable[i] = SurfaceOk;
    s_surfaceVtable[1] = SurfaceAddRef;
    s_surfaceVtable[2] = SurfaceRelease;
    s_surfaceVtable[3] = SurfaceAddAttached;
    s_surfaceVtable[8] = SurfaceDeleteAttached;
    s_surfaceVtable[9] = SurfaceEnumAttached;
    s_surfaceVtable[22] = SurfaceGetDesc;
    for (i = 0; i < 32; i++)
        s_drawVtable[i] = DrawOk;
    s_drawVtable[6] = DrawCreateSurface;
    s_drawVtable[8] = DrawEnumModes;
    s_drawVtable[21] = DrawSetDisplayMode;
    TraceDirectDrawObject(&s_draw);

    if (native) {
        CheckNativeModeList();
    } else {
        CheckModeList();
        CheckEveryModeSets();
        CheckChainRelease();
        CheckMouseLog();
    }
    printf("%s: %d failure(s)\n", s_failures ? "FAILED" : "passed", s_failures);
    return s_failures != 0;
}
