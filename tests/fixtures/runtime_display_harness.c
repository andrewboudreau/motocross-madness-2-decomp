/*
 * Drives runtime/d3drm/present.c and vtrace.c against fake DirectDraw objects
 * (tests/test_runtime_display.py links them with this file): the emulated
 * mode list, the emulated primary's release of its chain, and the Z-buffer
 * replacement on a second render target. Prints one line per check and exits
 * nonzero on the first failure.
 */
#include <windows.h>
#include <stdarg.h>
#include <stdio.h>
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

static FakeSurface s_surfaces[16];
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
    surface->vtable = s_surfaceVtable;
    surface->references = 1;
    surface->caps = desc[26];
    surface->height = desc[2];
    surface->width = desc[3];
    return surface;
}

/* ---- fake IDirectDraw7 ---- */

static const DWORD kSystemModes[][2] = {
    {640, 480}, {800, 600}, {1024, 768}, {1920, 1080}, {2048, 1536}, {2048, 2048},
    {2049, 1536}, {2560, 1440}, {1024, 4096}, {3840, 2160},
};
#define SYSTEM_MODES (sizeof(kSystemModes) / sizeof(kSystemModes[0]))

static HRESULT __stdcall DrawCreateSurface(void* self, DWORD* desc, FakeSurface** out, void* outer)
{
    (void)self;
    (void)outer;
    *out = NewSurface(desc);
    return 0;
}

typedef HRESULT(__stdcall* ModeCallback)(DWORD*, void*);

static HRESULT __stdcall DrawEnumModes(void* self, DWORD flags, void* filter, void* context,
                                       ModeCallback callback)
{
    int i;
    (void)self;
    (void)flags;
    (void)filter;
    for (i = 0; i < (int)SYSTEM_MODES; i++) {
        DWORD desc[31];
        memset(desc, 0, sizeof(desc));
        desc[0] = sizeof(desc);
        desc[1] = 0x100e; /* height, width, pitch, pixel format */
        desc[2] = kSystemModes[i][1];
        desc[3] = kSystemModes[i][0];
        desc[4] = kSystemModes[i][0] * 4;
        desc[18] = 32;
        desc[19] = 0x40;
        desc[21] = 32;
        desc[22] = 0xff0000;
        desc[23] = 0xff00;
        desc[24] = 0xff;
        if (callback(desc, context) == 0)
            break;
    }
    return 0;
}

static HRESULT __stdcall DrawOk(void* self) { (void)self; return 0; }

static void* s_drawVtable[32];
static struct { void** vtable; } s_draw = {s_drawVtable};

/* ---- checks ---- */

typedef struct Listed {
    int count, tooLarge, has2048x2048[33], has640x480x16;
} Listed;

static HRESULT __stdcall CollectMode(DWORD* desc, void* context)
{
    Listed* listed = (Listed*)context;
    DWORD width = desc[3], height = desc[2], depth = desc[21];
    listed->count++;
    if (width > 2048 || height > 2048)
        listed->tooLarge++;
    if (width == 2048 && height == 2048 && depth <= 32)
        listed->has2048x2048[depth] = 1;
    if (width == 640 && height == 480 && depth == 16)
        listed->has640x480x16 = 1;
    return 1;
}

static void CheckModeList(void)
{
    Listed listed;
    memset(&listed, 0, sizeof(listed));
    ((Call4)SLOT(&s_draw, 8))(&s_draw, 0, 0, (DWORD)&listed, (DWORD)CollectMode);
    Check(listed.tooLarge == 0, "no listed mode is wider or taller than 2048");
    Check(listed.count == 6 * 3, "the six system sizes up to 2048 are listed at 8, 16 and 32 bits");
    Check(listed.has2048x2048[8] && listed.has2048x2048[16] && listed.has2048x2048[32],
          "2048x2048 is listed at every depth");
    Check(listed.has640x480x16, "640x480x16 is listed");
    Check(ModeFitsDevice(2048, 2048) && !ModeFitsDevice(2049, 480) && !ModeFitsDevice(640, 2049),
          "ModeFitsDevice allows up to 2048 on each side");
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

int main(void)
{
    int i;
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
    TraceDirectDrawObject(&s_draw);

    CheckModeList();
    CheckChainRelease();
    printf("%s: %d failure(s)\n", s_failures ? "FAILED" : "passed", s_failures);
    return s_failures != 0;
}
