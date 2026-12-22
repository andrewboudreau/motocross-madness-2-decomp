/*
 * Emulated 16-bit full screen.
 *
 * MCM2 only runs in 16-bit display modes, which current Windows emulates
 * through the DWM8And16BitMitigation shim. Under that shim the flip chain is
 * lost right after creation and never restored (the shim keeps calling
 * Restore on the implicit back buffer, which fails with
 * DDERR_IMPLICITLYCREATED), so nothing is ever presented.
 *
 * Instead, the game's DirectDraw stays in normal (windowed) cooperative level
 * on the 32-bit desktop:
 *   - SetDisplayMode and GetDisplayMode only record and report the mode;
 *   - EnumDisplayModes reports a fixed mode table (EmulatedMode), the same
 *     on every desktop, so the mode index the game saves stays valid;
 *   - surfaces created without a pixel format get RGB 565 instead of the
 *     desktop format;
 *   - the primary surface is an EmulatedPrimary: a small IDirectDrawSurface7
 *     over two RGB 565 surfaces: a system-memory front buffer and a back
 *     buffer in video memory for hardware Direct3D (the HAL device renders
 *     into it), system memory otherwise. Flip copies
 *     the back buffer into the game's window with StretchDIBits, scaled to
 *     fit with black bars, and into the front surface.
 * The game window is made a borderless popup covering the primary monitor
 * (CoverScreen), so this looks like full screen. Flip is paced to MCM2_FPS.
 * MCM2_NATIVE_FULLSCREEN=1 turns the emulation off.
 */
#include <windows.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "runtime.h"

#define DDSD_CAPS 0x1
#define DDSD_HEIGHT 0x2
#define DDSD_WIDTH 0x4
#define DDSD_PITCH 0x8
#define DDSD_BACKBUFFERCOUNT 0x20
#define DDSD_REFRESHRATE 0x40000
#define DDSD_PIXELFORMAT 0x1000
#define DDSCAPS_BACKBUFFER 0x4
#define DDSCAPS_COMPLEX 0x8
#define DDSCAPS_FLIP 0x10
#define DDSCAPS_FRONTBUFFER 0x20
#define DDSCAPS_OFFSCREENPLAIN 0x40
#define DDSCAPS_OVERLAY 0x80
#define DDSCAPS_PRIMARYSURFACE 0x200
#define DDSCAPS_SYSTEMMEMORY 0x800
#define DDSCAPS_TEXTURE 0x1000
#define DDSCAPS_3DDEVICE 0x2000
#define DDSCAPS_VIDEOMEMORY 0x4000
#define DDSCAPS_VISIBLE 0x8000
#define DDSCAPS_ZBUFFER 0x20000
#define DDSCAPS_LOCALVIDMEM 0x10000000
#define DDSCL_NORMAL 0x8
#define DDSCL_FULLSCREEN 0x1
#define DDSCL_ALLOWREBOOT 0x2
#define DDSCL_EXCLUSIVE 0x10
#define DDPF_RGB 0x40
#define DDLOCK_WAIT 0x1
#define DDLOCK_READONLY 0x10
#define DDBLTFAST_WAIT 0x10
#define E_NOINTERFACE_ ((HRESULT)0x80004002L)
#define DDERR_NOTFOUND_ ((HRESULT)0x887600ffL)
#define DDERR_CANNOTATTACHSURFACE_ ((HRESULT)0x8876000aL)

/* DDSURFACEDESC2 as DWORDs: see vtrace.c. */
enum {
    SD_SIZE = 0, SD_FLAGS = 1, SD_HEIGHT = 2, SD_WIDTH = 3, SD_PITCH = 4, SD_BACKBUFFERS = 5,
    SD_REFRESH = 6, SD_SURFACE = 9, SD_PF_SIZE = 18, SD_PF_FLAGS = 19, SD_PF_BITS = 21, SD_PF_RMASK = 22,
    SD_PF_GMASK = 23, SD_PF_BMASK = 24, SD_PF_AMASK = 25, SD_CAPS = 26, SD_DWORDS = 31
};

#define SLOT(object, slot) ((*(void***)(object))[slot])

typedef HRESULT(__stdcall* Call0)(void*);
typedef HRESULT(__stdcall* Call1)(void*, DWORD);
typedef HRESULT(__stdcall* Call2)(void*, DWORD, DWORD);
typedef HRESULT(__stdcall* Call3)(void*, DWORD, DWORD, DWORD);
typedef HRESULT(__stdcall* Call4)(void*, DWORD, DWORD, DWORD, DWORD);
typedef HRESULT(__stdcall* Call5)(void*, DWORD, DWORD, DWORD, DWORD, DWORD);
typedef ULONG(__stdcall* RefProc)(void*);

typedef struct EmulatedPrimary {
    void** vtable;
    LONG references;
    void* front;
    void* back; /* NULL without back buffers */
    DWORD caps;
    /* References to `back` handed out by GetAttachedSurface. The game never
       releases them (CreateFlipChain, CreateSystemRenderSurface): real
       DirectDraw destroys the whole chain with the primary. */
    LONG backHandouts;
} EmulatedPrimary;

static int s_enabled = -1;
static HWND s_window;
static DWORD s_width = 640, s_height = 480, s_depth = 16;
static EmulatedPrimary* s_primary;
static LONG s_primaryGeneration; /* counts primaries created, see Present */
static LONG s_presents;
/* Where the last frame was drawn in the window's client area. */
static RECT s_drawn;

int EmulatesFullscreen(void)
{
    char value[8];
    if (s_enabled < 0) {
        s_enabled = !(GetEnvironmentVariableA("MCM2_NATIVE_FULLSCREEN", value, sizeof(value)) &&
                      value[0] == '1');
        LogLine("present: %s", s_enabled ? "emulating 16-bit full screen in the game window"
                                         : "native full screen (MCM2_NATIVE_FULLSCREEN=1)");
    }
    return s_enabled;
}

/*
 * Exclusive DirectDraw stretched the game window over the screen; the game
 * itself leaves it at the small size it chose for windowed mode. Make it a
 * borderless window covering the primary monitor instead.
 */
static void CoverScreen(HWND window)
{
    int width = GetSystemMetrics(SM_CXSCREEN);
    int height = GetSystemMetrics(SM_CYSCREEN);
    SetWindowLongA(window, GWL_STYLE, WS_POPUP | WS_VISIBLE);
    SetWindowPos(window, HWND_TOP, 0, 0, width, height, SWP_FRAMECHANGED | SWP_SHOWWINDOW);
    LogLine("present: game window %p now covers the %dx%d screen", window, width, height);
}

DWORD EmulatedCooperativeLevel(HWND window, DWORD flags)
{
    if (!(flags & DDSCL_EXCLUSIVE))
        return flags;
    s_window = window;
    CoverScreen(window);
    return (flags & ~(DDSCL_FULLSCREEN | DDSCL_EXCLUSIVE | DDSCL_ALLOWREBOOT)) | DDSCL_NORMAL;
}

void SetEmulatedDisplayMode(DWORD width, DWORD height, DWORD depth)
{
    s_width = width;
    s_height = height;
    s_depth = depth;
}

static void SetRgb565(DWORD* desc)
{
    memset(desc + SD_PF_SIZE, 0, 8 * sizeof(DWORD));
    desc[SD_PF_SIZE] = 32;
    desc[SD_PF_FLAGS] = DDPF_RGB;
    desc[SD_PF_BITS] = 16;
    desc[SD_PF_RMASK] = 0xf800;
    desc[SD_PF_GMASK] = 0x07e0;
    desc[SD_PF_BMASK] = 0x001f;
}

void GetEmulatedDisplayMode(DWORD* desc)
{
    DWORD size = desc[SD_SIZE];
    memset(desc, 0, size < SD_DWORDS * 4 ? size : SD_DWORDS * 4);
    desc[SD_SIZE] = size;
    desc[SD_FLAGS] = DDSD_WIDTH | DDSD_HEIGHT | DDSD_PITCH | DDSD_PIXELFORMAT;
    desc[SD_WIDTH] = s_width;
    desc[SD_HEIGHT] = s_height;
    desc[SD_PITCH] = s_width * 2;
    SetRgb565(desc);
}

/* Turns a display mode description into a 16-bit RGB 565 mode. */
static void MakeSixteenBitMode(DWORD* desc)
{
    desc[SD_PITCH] = desc[SD_WIDTH] * 2;
    SetRgb565(desc);
}

/* Turns a display mode description into a palettized 8-bit mode. */
static void MakeEightBitMode(DWORD* desc)
{
    memset(desc + SD_PF_SIZE, 0, 8 * sizeof(DWORD));
    desc[SD_PF_SIZE] = 32;
    desc[SD_PF_FLAGS] = DDPF_RGB | 0x20; /* DDPF_PALETTEINDEXED8 */
    desc[SD_PF_BITS] = 8;
    desc[SD_PITCH] = desc[SD_WIDTH];
}

/* Surfaces without an explicit format would get the 32-bit desktop format;
   the game expects the 16-bit display format. */
void InjectDisplayFormat(DWORD* desc)
{
    if (desc[SD_FLAGS] & DDSD_PIXELFORMAT)
        return;
    if (desc[SD_CAPS] & (DDSCAPS_ZBUFFER | DDSCAPS_PRIMARYSURFACE))
        return;
    desc[SD_FLAGS] |= DDSD_PIXELFORMAT;
    SetRgb565(desc);
}

/* On a 32-bit desktop, Windows' ddraw rejects the game's 16-bit system-memory
   surfaces that name no surface type (its render target and 2D images) with
   DDERR_INVALIDPIXELFORMAT, and accepts them as offscreen plain surfaces. */
void NameSurfaceType(DWORD* desc)
{
    if ((desc[SD_FLAGS] & DDSD_PIXELFORMAT) &&
        !(desc[SD_CAPS] & (DDSCAPS_OFFSCREENPLAIN | DDSCAPS_TEXTURE | DDSCAPS_ZBUFFER |
                           DDSCAPS_PRIMARYSURFACE | DDSCAPS_OVERLAY)))
        desc[SD_CAPS] |= DDSCAPS_OFFSCREENPLAIN;
}

/*
 * Neither Direct3D device the game uses renders to a surface wider or taller
 * than 2048 pixels: on Windows 11 both the HAL device (d3dim700.dll) and
 * blade.dll's software device fail CreateDevice with DDERR_INVALIDOBJECT
 * (0x88760082) on a 2049x480 or 640x2049 surface and succeed at 2048x2048,
 * whatever the memory type. PCRenderTarget::InitializeRenderTarget (0x4c4f80)
 * then deletes itself and the game is left without a render target. The
 * emulated full screen therefore lists no mode larger than that; the window
 * still covers the screen, since Present scales the picture to fit.
 */
#define MAX_DEVICE_SIDE 2048

int ModeFitsDevice(DWORD width, DWORD height)
{
    return width <= MAX_DEVICE_SIDE && height <= MAX_DEVICE_SIDE;
}

/*
 * The emulated full screen's display modes. The game keeps the chosen mode
 * as an index into its mode table, in the player's profile
 * (TrackGameMode::SaveProfile 0x523580), and the table is what
 * EnumDisplayModes reported, sorted by CompareDisplayModes (0x52d120: depth,
 * then height, then width). A list taken from the desktop changes with the
 * monitor, a remote session or the driver, and the saved index then names
 * another mode or lies past the end (ChooseDisplayMode 0x522e20 reads it
 * unchecked). The picture is scaled to the screen anyway, so the table is
 * fixed: 4:3 and 16:9 sizes from 640x480 up to the 2048 the devices take
 * (ModeFitsDevice), in the game's own order, so that the enumeration index is
 * the game's index.
 *
 * 16 bits is the only depth the game renders at (FilterDisplayModes 0x4c05a0
 * takes every other depth out of Options). Each size is also listed at 8
 * bits, as on the cards the game was written for, because those sort first:
 * ChooseDisplayMode treats index 0 as "none found", so a 640x480x16 at index
 * 0 would not be chosen. 640x480x16, the menus' mode, is index
 * EMULATED_SIZES (12). No 32-bit mode is listed; the game would only drop it.
 */
static const WORD kEmulatedSizes[][2] = {
    {640, 480},   {800, 600},   {1280, 720},  {1024, 768},  {1152, 864},  {1600, 900},
    {1280, 960},  {1400, 1050}, {1920, 1080}, {2048, 1152}, {1600, 1200}, {2048, 1536},
};
static const DWORD kEmulatedDepths[] = {8, 16};
#define EMULATED_SIZES (sizeof(kEmulatedSizes) / sizeof(kEmulatedSizes[0]))
#define EMULATED_DEPTHS (sizeof(kEmulatedDepths) / sizeof(kEmulatedDepths[0]))

int EmulatedModeCount(void)
{
    return (int)(EMULATED_SIZES * EMULATED_DEPTHS);
}

/*
 * Mode `index` of the table as a DDSURFACEDESC2. The other descriptor fields
 * come from `system`, a 32-bit mode the system listed (NULL if it listed
 * none). Everything the game reads (size, bit count, refresh rate) and the
 * pitch and pixel format are the table's own, so the list does not depend on
 * the desktop. The refresh rate is 0: LoadDisplayProfile (0x4c16f0) compares
 * it with the saved mode list, and SetDisplayMode takes 0 as "default".
 */
void GetEmulatedMode(int index, const DWORD* system, DWORD* desc)
{
    int size = index % (int)EMULATED_SIZES;
    if (system)
        memcpy(desc, system, SD_DWORDS * sizeof(DWORD));
    else
        memset(desc, 0, SD_DWORDS * sizeof(DWORD));
    desc[SD_SIZE] = SD_DWORDS * sizeof(DWORD);
    desc[SD_FLAGS] = (desc[SD_FLAGS] & ~DDSD_REFRESHRATE) | DDSD_WIDTH | DDSD_HEIGHT | DDSD_PITCH |
                     DDSD_PIXELFORMAT;
    desc[SD_REFRESH] = 0;
    desc[SD_SURFACE] = 0;
    desc[SD_WIDTH] = kEmulatedSizes[size][0];
    desc[SD_HEIGHT] = kEmulatedSizes[size][1];
    if (kEmulatedDepths[index / (int)EMULATED_SIZES] == 8)
        MakeEightBitMode(desc);
    else
        MakeSixteenBitMode(desc);
}

/* The table index of a mode, or -1 if the table does not list it. */
int EmulatedModeIndex(DWORD width, DWORD height, DWORD depth)
{
    int i, j;
    for (j = 0; j < (int)EMULATED_DEPTHS; j++)
        for (i = 0; i < (int)EMULATED_SIZES; i++)
            if (kEmulatedSizes[i][0] == width && kEmulatedSizes[i][1] == height &&
                kEmulatedDepths[j] == depth)
                return j * (int)EMULATED_SIZES + i;
    return -1;
}

/* Finds the first attached Z-buffer, keeping the reference the enumeration
   gave it; releases the others. */
static HRESULT __stdcall FindAttachedZBuffer(void* surface, DWORD* desc, void* context)
{
    DWORD own[SD_DWORDS];
    void** found = (void**)context;
    if (!desc) {
        memset(own, 0, sizeof(own));
        own[SD_SIZE] = sizeof(own);
        desc = ((Call1)SLOT(surface, 22))(surface, (DWORD)own) == 0 ? own : NULL;
    }
    if (!*found && desc && (desc[SD_CAPS] & DDSCAPS_ZBUFFER)) {
        *found = surface;
        return 0; /* DDENUMRET_CANCEL */
    }
    ((RefProc)SLOT(surface, 2))(surface);
    return 1;
}

/*
 * AddAttachedSurface on a real surface. A surface takes one Z-buffer; the game
 * attaches a new one whenever it builds a render target, and releases only
 * its own reference to the old one, which stays attached. A second render
 * target on the same surface (SetFullscreenDisplayMode 0x4ca900 returns
 * before releasing the old chain when the saved mode index is past the end of
 * the mode list) then fails with DDERR_CANNOTATTACHSURFACE and leaves the game
 * without a render target. Detach the old Z-buffer and attach the new one.
 */
HRESULT AttachSurface(void* surface, void* attached,
                      HRESULT(__stdcall* attach)(void*, void*))
{
    HRESULT result = attach(surface, attached);
    DWORD desc[SD_DWORDS];
    void* old = NULL;
    HRESULT detached;

    if (result != DDERR_CANNOTATTACHSURFACE_ || !EmulatesFullscreen())
        return result;
    memset(desc, 0, sizeof(desc));
    desc[SD_SIZE] = sizeof(desc);
    if (((Call1)SLOT(attached, 22))(attached, (DWORD)desc) || !(desc[SD_CAPS] & DDSCAPS_ZBUFFER))
        return result;
    ((Call2)SLOT(surface, 9))(surface, (DWORD)&old, (DWORD)FindAttachedZBuffer);
    if (!old)
        return result;
    detached = ((Call2)SLOT(surface, 8))(surface, 0, (DWORD)old);
    ((RefProc)SLOT(old, 2))(old);
    if (detached == 0)
        result = attach(surface, attached);
    LogLine("present: surface %p already had Z-buffer %p attached; detach -> 0x%08lx, attach %p "
            "-> 0x%08lx", surface, old, detached, attached, result);
    return result;
}

void* RealSurface(void* surface)
{
    if (surface && s_primary && surface == (void*)s_primary)
        return s_primary->front;
    return surface;
}

void* CurrentEmulatedPrimary(void)
{
    return s_primary;
}

/* ---- presentation ---- */

/*
 * Game-thread hook for unattended test runs. With MCM2_AUTORACE set,
 * PortedAutoRaceTick (replay.c) runs once per presented frame, on the game
 * thread, so it can open dialogs and touch UI state safely. A thread cannot:
 * dialogs opened from a second thread left the UI with no live dialog. The
 * game has no such function; retail and source builds run the same port,
 * which finds the game's functions and globals through GameSymbol.
 */
static void RunAutoRaceTick(void)
{
    static int s_state; /* 0 untried, 1 active, 2 off, 3 in the tick */
    if (s_state == 0) {
        s_state = 2;
        if (!GetEnvironmentVariableA("MCM2_AUTORACE", NULL, 0))
            return;
        s_state = 1;
        LogLine("autorace: using the runtime's port of AutoRaceTick");
    }
    /* Opening a dialog presents frames, which must not run a nested tick. */
    if (s_state == 1) {
        s_state = 3;
        PortedAutoRaceTick();
        s_state = 1;
    }
}

static void PresentFrame(EmulatedPrimary* self)
{
    struct {
        BITMAPINFOHEADER header;
        DWORD masks[3];
    } info;
    DWORD desc[SD_DWORDS];
    RECT client;
    HDC dc;
    int width, height, drawWidth, drawHeight, x, y;

    memset(desc, 0, sizeof(desc));
    desc[SD_SIZE] = sizeof(desc);
    if (((Call4)SLOT(self->back, 25))(self->back, 0, (DWORD)desc, DDLOCK_WAIT | DDLOCK_READONLY,
                                      0))
        return;
    width = desc[SD_WIDTH];
    height = desc[SD_HEIGHT];
    memset(&info, 0, sizeof(info));
    info.header.biSize = sizeof(info.header);
    info.header.biWidth = desc[SD_PITCH] / 2;
    info.header.biHeight = -height;
    info.header.biPlanes = 1;
    info.header.biBitCount = 16;
    info.header.biCompression = BI_BITFIELDS;
    info.masks[0] = desc[SD_PF_RMASK];
    info.masks[1] = desc[SD_PF_GMASK];
    info.masks[2] = desc[SD_PF_BMASK];

    GetClientRect(s_window, &client);
    if (client.right * height <= client.bottom * width) {
        drawWidth = client.right;
        drawHeight = client.right * height / width;
    } else {
        drawHeight = client.bottom;
        drawWidth = client.bottom * width / height;
    }
    x = (client.right - drawWidth) / 2;
    y = (client.bottom - drawHeight) / 2;
    dc = GetDC(s_window);
    if (dc) {
        SetStretchBltMode(dc, COLORONCOLOR);
        StretchDIBits(dc, x, y, drawWidth, drawHeight, 0, 0, width, height,
                      (void*)desc[SD_SURFACE], (BITMAPINFO*)&info, DIB_RGB_COLORS, SRCCOPY);
        if (x > 0) {
            PatBlt(dc, 0, 0, x, client.bottom, BLACKNESS);
            PatBlt(dc, x + drawWidth, 0, client.right - x - drawWidth, client.bottom, BLACKNESS);
        }
        if (y > 0) {
            PatBlt(dc, 0, 0, client.right, y, BLACKNESS);
            PatBlt(dc, 0, y + drawHeight, client.right, client.bottom - y - drawHeight, BLACKNESS);
        }
        ReleaseDC(s_window, dc);
    }
    ((Call1)SLOT(self->back, 32))(self->back, 0);
    /* Keep front-buffer reads (and frame dumps) consistent with the screen. */
    ((Call5)SLOT(self->front, 7))(self->front, 0, 0, (DWORD)self->back, 0, DDBLTFAST_WAIT);
    SetRect(&s_drawn, x, y, x + drawWidth, y + drawHeight);
    if (InterlockedIncrement(&s_presents) == 1)
        LogLine("present: first frame %dx%d shown at %d,%d %dx%d in a %ldx%ld window", width,
                height, x, y, drawWidth, drawHeight, client.right, client.bottom);
}

static void Present(EmulatedPrimary* self)
{
    LONG generation = s_primaryGeneration;
    FixedClockFrame();
    RunAutoRaceTick();
    /* Starting or leaving a race can switch modes, which frees this primary. */
    if (generation != s_primaryGeneration || !s_primary)
        return;
    LogFrameState();
    CountRaceFrame();
    WatchFrame();
    PresentFrame(self);
}

/* ---- EmulatedPrimary: IDirectDrawSurface7 ---- */

#define FRONT(self) (((EmulatedPrimary*)(self))->front)
#define FORWARD0(name, slot) \
    static HRESULT __stdcall name(void* self) { return ((Call0)SLOT(FRONT(self), slot))(FRONT(self)); }
#define FORWARD1(name, slot) \
    static HRESULT __stdcall name(void* self, DWORD a) \
    { return ((Call1)SLOT(FRONT(self), slot))(FRONT(self), a); }
#define FORWARD2(name, slot) \
    static HRESULT __stdcall name(void* self, DWORD a, DWORD b) \
    { return ((Call2)SLOT(FRONT(self), slot))(FRONT(self), a, b); }
#define FORWARD3(name, slot) \
    static HRESULT __stdcall name(void* self, DWORD a, DWORD b, DWORD c) \
    { return ((Call3)SLOT(FRONT(self), slot))(FRONT(self), a, b, c); }
#define FORWARD4(name, slot) \
    static HRESULT __stdcall name(void* self, DWORD a, DWORD b, DWORD c, DWORD d) \
    { return ((Call4)SLOT(FRONT(self), slot))(FRONT(self), a, b, c, d); }
#define FORWARD5(name, slot) \
    static HRESULT __stdcall name(void* self, DWORD a, DWORD b, DWORD c, DWORD d, DWORD e) \
    { return ((Call5)SLOT(FRONT(self), slot))(FRONT(self), a, b, c, d, e); }

static HRESULT __stdcall PrimaryQueryInterface(void* self, const GUID* iid, void** out)
{
    static const GUID kSurface7 = {0x06675a80, 0x3b9b, 0x11d2,
                                   {0xb9, 0x2f, 0x00, 0x60, 0x97, 0x97, 0xea, 0x5b}};
    if (!memcmp(iid, &kSurface7, sizeof(GUID))) {
        InterlockedIncrement(&((EmulatedPrimary*)self)->references);
        *out = self;
        return 0;
    }
    /* No gamma control or older interfaces; the game handles their absence. */
    *out = NULL;
    return E_NOINTERFACE_;
}

static ULONG __stdcall PrimaryAddRef(void* self)
{
    return InterlockedIncrement(&((EmulatedPrimary*)self)->references);
}

/*
 * Releasing a real flip chain's primary destroys its back buffer, and with it
 * the Z-buffer the game attached there (PCRenderTarget releases only its own
 * reference). Drop our reference and every one GetAttachedSurface handed out,
 * so the back buffer and its Z-buffer go with the primary instead of leaking
 * at every mode switch. A reference someone else still holds (a Direct3D
 * device) keeps the surface alive until it is released.
 */
static ULONG __stdcall PrimaryRelease(void* self)
{
    EmulatedPrimary* primary = (EmulatedPrimary*)self;
    LONG left = InterlockedDecrement(&primary->references);
    if (left == 0) {
        ULONG backLeft = 0;
        if (primary->back) {
            LONG owned = 1 + primary->backHandouts;
            do
                backLeft = ((RefProc)SLOT(primary->back, 2))(primary->back);
            while (--owned > 0 && backLeft != 0);
        }
        ((RefProc)SLOT(primary->front, 2))(primary->front);
        if (s_primary == primary)
            s_primary = NULL;
        LogLine("present: released the emulated primary (back buffer %p: %lu references left)",
                primary->back, backLeft);
        HeapFree(GetProcessHeap(), 0, primary);
    }
    return left;
}

static HRESULT __stdcall PrimaryBlt(void* self, DWORD rect, DWORD source, DWORD sourceRect,
                                    DWORD flags, DWORD fx)
{
    HRESULT result = ((Call5)SLOT(FRONT(self), 5))(FRONT(self), rect,
                                                   (DWORD)RealSurface((void*)source), sourceRect,
                                                   flags, fx);
    /* A blit to the primary is a present in the game's windowed path. */
    if (result == 0 && ((EmulatedPrimary*)self)->back == NULL) {
        EmulatedPrimary view = *(EmulatedPrimary*)self;
        view.back = view.front;
        Present(&view);
    }
    return result;
}

static HRESULT __stdcall PrimaryBltFast(void* self, DWORD x, DWORD y, DWORD source, DWORD rect,
                                        DWORD flags)
{
    return ((Call5)SLOT(FRONT(self), 7))(FRONT(self), x, y, (DWORD)RealSurface((void*)source),
                                         rect, flags);
}

/*
 * Exclusive-mode Flip waited for vertical blank; the emulated one returns at
 * once, so the game would present over a thousand frames a second. Pace it
 * to MCM2_FPS frames a second (default 60, 0 for no limit). Sleep is precise
 * to about a millisecond because the timer resolution stays at 1 ms (see
 * GameTimeBeginPeriod in trace.c); the last stretch is spun.
 */
static void WaitForFrameSlot(void)
{
    static int s_fps = -1;
    static LARGE_INTEGER s_frequency, s_next;
    LARGE_INTEGER now;
    LONGLONG period, remaining;
    char value[16];

    if (s_fps < 0) {
        s_fps = 60;
        if (GetEnvironmentVariableA("MCM2_FPS", value, sizeof(value)))
            s_fps = atoi(value);
        if (s_fps < 0)
            s_fps = 0;
        QueryPerformanceFrequency(&s_frequency);
        LogLine("present: %s", s_fps ? "frame rate limited (MCM2_FPS)" : "frame rate unlimited");
        if (s_fps)
            LogLine("present: %d frames a second", s_fps);
    }
    if (!s_fps)
        return;
    period = s_frequency.QuadPart / s_fps;
    QueryPerformanceCounter(&now);
    if (s_next.QuadPart == 0 || now.QuadPart - s_next.QuadPart > period) {
        /* First frame, or too far behind to catch up: start over from now. */
        s_next.QuadPart = now.QuadPart + period;
        return;
    }
    for (;;) {
        remaining = s_next.QuadPart - now.QuadPart;
        if (remaining <= 0)
            break;
        if (remaining * 1000 > s_frequency.QuadPart * 2)
            Sleep(1);
        else
            Sleep(0);
        QueryPerformanceCounter(&now);
    }
    s_next.QuadPart += period;
}

static HRESULT __stdcall PrimaryFlip(void* self, DWORD target, DWORD flags)
{
    EmulatedPrimary* primary = (EmulatedPrimary*)self;
    (void)target;
    (void)flags;
    if (primary->back) {
        WaitForFrameSlot();
        Present(primary);
    }
    return 0;
}

static HRESULT __stdcall PrimaryGetAttachedSurface(void* self, DWORD* caps, void** out)
{
    EmulatedPrimary* primary = (EmulatedPrimary*)self;
    if (primary->back && (caps[0] & DDSCAPS_BACKBUFFER)) {
        ((RefProc)SLOT(primary->back, 1))(primary->back);
        InterlockedIncrement(&primary->backHandouts);
        *out = primary->back;
        return 0;
    }
    *out = NULL;
    return DDERR_NOTFOUND_;
}

static HRESULT __stdcall PrimaryGetCaps(void* self, DWORD* caps)
{
    caps[0] = ((EmulatedPrimary*)self)->caps;
    caps[1] = caps[2] = caps[3] = 0;
    return 0;
}

static HRESULT __stdcall PrimaryGetSurfaceDesc(void* self, DWORD* desc)
{
    HRESULT result = ((Call1)SLOT(FRONT(self), 22))(FRONT(self), (DWORD)desc);
    if (result == 0) {
        desc[SD_CAPS] = ((EmulatedPrimary*)self)->caps;
        if (((EmulatedPrimary*)self)->back) {
            desc[SD_FLAGS] |= DDSD_BACKBUFFERCOUNT;
            desc[SD_BACKBUFFERS] = 1;
        }
    }
    return result;
}

static HRESULT __stdcall PrimaryOk0(void* self)
{
    (void)self;
    return 0;
}

static HRESULT __stdcall PrimaryOk1(void* self, DWORD a)
{
    (void)self;
    (void)a;
    return 0;
}

FORWARD1(PrimaryAddAttachedSurface, 3)
FORWARD1(PrimaryAddOverlayDirtyRect, 4)
FORWARD3(PrimaryBltBatch, 6)
FORWARD2(PrimaryDeleteAttachedSurface, 8)
FORWARD2(PrimaryEnumAttachedSurfaces, 9)
FORWARD3(PrimaryEnumOverlayZOrders, 10)
FORWARD1(PrimaryGetBltStatus, 13)
FORWARD1(PrimaryGetClipper, 15)
FORWARD2(PrimaryGetColorKey, 16)
FORWARD1(PrimaryGetDC, 17)
FORWARD2(PrimaryGetOverlayPosition, 19)
FORWARD1(PrimaryGetPalette, 20)
FORWARD1(PrimaryGetPixelFormat, 21)
FORWARD2(PrimaryInitialize, 23)
FORWARD4(PrimaryLock, 25)
FORWARD1(PrimaryReleaseDC, 26)
FORWARD1(PrimarySetClipper, 28)
FORWARD2(PrimarySetColorKey, 29)
FORWARD2(PrimarySetOverlayPosition, 30)
FORWARD1(PrimarySetPalette, 31)
FORWARD1(PrimaryUnlock, 32)
FORWARD5(PrimaryUpdateOverlay, 33)
FORWARD1(PrimaryUpdateOverlayDisplay, 34)
FORWARD2(PrimaryUpdateOverlayZOrder, 35)
FORWARD1(PrimaryGetDDInterface, 36)
FORWARD1(PrimaryPageLock, 37)
FORWARD1(PrimaryPageUnlock, 38)
FORWARD2(PrimarySetSurfaceDesc, 39)
FORWARD4(PrimarySetPrivateData, 40)
FORWARD3(PrimaryGetPrivateData, 41)
FORWARD1(PrimaryFreePrivateData, 42)
FORWARD1(PrimaryGetUniquenessValue, 43)
FORWARD0(PrimaryChangeUniquenessValue, 44)
FORWARD1(PrimarySetPriority, 45)
FORWARD1(PrimaryGetPriority, 46)
FORWARD1(PrimarySetLOD, 47)
FORWARD1(PrimaryGetLOD, 48)

static void* s_primaryVtable[49] = {
    PrimaryQueryInterface,       PrimaryAddRef,
    PrimaryRelease,              PrimaryAddAttachedSurface,
    PrimaryAddOverlayDirtyRect,  PrimaryBlt,
    PrimaryBltBatch,             PrimaryBltFast,
    PrimaryDeleteAttachedSurface, PrimaryEnumAttachedSurfaces,
    PrimaryEnumOverlayZOrders,   PrimaryFlip,
    PrimaryGetAttachedSurface,   PrimaryGetBltStatus,
    PrimaryGetCaps,              PrimaryGetClipper,
    PrimaryGetColorKey,          PrimaryGetDC,
    PrimaryOk1, /* GetFlipStatus */ PrimaryGetOverlayPosition,
    PrimaryGetPalette,           PrimaryGetPixelFormat,
    PrimaryGetSurfaceDesc,       PrimaryInitialize,
    PrimaryOk0, /* IsLost */     PrimaryLock,
    PrimaryReleaseDC,            PrimaryOk0, /* Restore */
    PrimarySetClipper,           PrimarySetColorKey,
    PrimarySetOverlayPosition,   PrimarySetPalette,
    PrimaryUnlock,               PrimaryUpdateOverlay,
    PrimaryUpdateOverlayDisplay, PrimaryUpdateOverlayZOrder,
    PrimaryGetDDInterface,       PrimaryPageLock,
    PrimaryPageUnlock,           PrimarySetSurfaceDesc,
    PrimarySetPrivateData,       PrimaryGetPrivateData,
    PrimaryFreePrivateData,      PrimaryGetUniquenessValue,
    PrimaryChangeUniquenessValue, PrimarySetPriority,
    PrimaryGetPriority,          PrimarySetLOD,
    PrimaryGetLOD,
};

typedef HRESULT(__stdcall* CreateSurfaceCall)(void*, void*, void**, void*);

static HRESULT CreatePlain(void* directDraw, CreateSurfaceCall create, DWORD memory,
                           DWORD extraCaps, void** out)
{
    DWORD desc[SD_DWORDS];
    memset(desc, 0, sizeof(desc));
    desc[SD_SIZE] = sizeof(desc);
    desc[SD_FLAGS] = DDSD_CAPS | DDSD_WIDTH | DDSD_HEIGHT | DDSD_PIXELFORMAT;
    desc[SD_WIDTH] = s_width;
    desc[SD_HEIGHT] = s_height;
    desc[SD_CAPS] = DDSCAPS_OFFSCREENPLAIN | memory | extraCaps;
    SetRgb565(desc);
    return create(directDraw, desc, out, NULL);
}

HRESULT CreateEmulatedPrimary(void* directDraw, const DWORD* desc, void** out,
                              CreateSurfaceCall create)
{
    EmulatedPrimary* primary;
    DWORD backBuffers = (desc[SD_FLAGS] & DDSD_BACKBUFFERCOUNT) ? desc[SD_BACKBUFFERS] : 0;
    HRESULT result;

    primary = (EmulatedPrimary*)HeapAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY, sizeof(*primary));
    if (!primary)
        return E_OUTOFMEMORY;
    primary->vtable = s_primaryVtable;
    primary->references = 1;
    primary->caps = (desc[SD_CAPS] & ~DDSCAPS_SYSTEMMEMORY) | DDSCAPS_FRONTBUFFER |
                    DDSCAPS_VISIBLE | DDSCAPS_VIDEOMEMORY | DDSCAPS_LOCALVIDMEM;
    result = CreatePlain(directDraw, create, DDSCAPS_SYSTEMMEMORY, 0, &primary->front);
    /* A hardware Direct3D device renders into the back buffer, so that one
       must be in video memory when the game asks for a 3D flip chain there. */
    if (result == 0 && backBuffers && (desc[SD_CAPS] & DDSCAPS_3DDEVICE) &&
        (desc[SD_CAPS] & DDSCAPS_VIDEOMEMORY)) {
        result = CreatePlain(directDraw, create, DDSCAPS_VIDEOMEMORY, DDSCAPS_3DDEVICE,
                             &primary->back);
        LogLine("present: video-memory 3D back buffer -> 0x%08lx", result);
    } else if (result == 0 && backBuffers) {
        result = CreatePlain(directDraw, create, DDSCAPS_SYSTEMMEMORY,
                             desc[SD_CAPS] & DDSCAPS_3DDEVICE, &primary->back);
    }
    if (result) {
        if (primary->front)
            ((RefProc)SLOT(primary->front, 2))(primary->front);
        HeapFree(GetProcessHeap(), 0, primary);
        LogLine("present: could not create the %lux%lu emulated primary (0x%08lx)", s_width,
                s_height, result);
        return result;
    }
    s_primary = primary;
    ++s_primaryGeneration;
    *out = primary;
    LogLine("present: emulated primary %lux%lu RGB565 with %lu back buffer(s), front %p back %p",
            s_width, s_height, backBuffers, primary->front, primary->back);
    return 0;
}

/*
 * The game reads the mouse with GetCursorPos and subtracts its window's
 * client origin, expecting a client area the size of the display mode. Map
 * the real cursor from the scaled picture back into display-mode pixels.
 */
void MapCursorToGame(POINT* point)
{
    POINT client;
    int width = s_drawn.right - s_drawn.left, height = s_drawn.bottom - s_drawn.top;
    if (!s_window || width <= 0 || height <= 0)
        return;
    client = *point;
    ScreenToClient(s_window, &client);
    client.x = (client.x - s_drawn.left) * (LONG)s_width / width;
    client.y = (client.y - s_drawn.top) * (LONG)s_height / height;
    client.x = client.x < 0 ? 0 : client.x >= (LONG)s_width ? (LONG)s_width - 1 : client.x;
    client.y = client.y < 0 ? 0 : client.y >= (LONG)s_height ? (LONG)s_height - 1 : client.y;
    ClientToScreen(s_window, &client);
    *point = client;
}

LONG PresentedFrames(void)
{
    return s_presents;
}
