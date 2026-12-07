// Game.cpp
//
// The game's frame loop: it creates the root objects and the interfaces,
// ticks and renders each frame (with the debug overlay's profile and memory
// pages), and passes input and network messages down the object tree.
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "DebugAlloc.h"
#include "Game.h"

#include "ControlInterface.h"
#include "DebugOverlay.h"
#include "GameObject.h"
#include "HiResMeter.h"
#include "FontTexture.h"
#include "MemTag.h"
#include "PCControl.h"
#include "PeakHold.h"
#include "SoundInterface.h"
#include "TextureMapManager.h"
#include "TrackGame.h"
#include "InputModifier.h"
#include "DIKeyCodes.h"

// A file the constructor clears and the destructor closes.
static FILE* s_UnknownFile65b4ac;

// "SOFTWARE\\Rainbow Studios\\" and "TestKey", stored XOR 0x5b; the
// constructor decodes them. CreateObjects opens the first under
// HKEY_LOCAL_MACHINE and reads the second as a REG_DWORD.
static char s_rainbowStudiosKey[] =
    "\x08\x14\x1d\x0f\x0c\x1a\x09\x1e\x07\x09\x3a\x32\x35\x39\x34\x2c\x7b\x08\x2f\x2e\x3f\x32\x34\x28\x07";
static char s_testKeyValueName[] = "\x0f\x3e\x28\x2f\x10\x3e\x22";

// ADVAPI32 imports (called through the import table).
extern "C" __declspec(dllimport) long __stdcall RegOpenKeyExA(void* key, const char* subKey,
                                                             unsigned long options,
                                                             unsigned long access, void** result);
extern "C" __declspec(dllimport) long __stdcall RegQueryValueExA(void* key, const char* name,
                                                                unsigned long* reserved,
                                                                unsigned long* type,
                                                                unsigned char* data,
                                                                unsigned long* size);
extern "C" __declspec(dllimport) long __stdcall RegCloseKey(void* key);

// winreg.h and winnt.h values.
#define HKEY_LOCAL_MACHINE ((void*)0x80000002)
#define KEY_READ 0x20019
#define REG_DWORD 4

// KERNEL32 MEMORYSTATUS and its import (RenderFrame's memory page).
struct MemoryStatus {
    unsigned long length;
    unsigned long memoryLoad;
    unsigned long totalPhys;
    unsigned long availPhys;
    unsigned long totalPageFile;
    unsigned long availPageFile;
    unsigned long totalVirtual;
    unsigned long availVirtual;
};
extern "C" __declspec(dllimport) void __stdcall GlobalMemoryStatus(MemoryStatus* status);

// Peak-held frame timings for RenderFrame's profile page.
static PeakHold s_NetPeak(5000);
static PeakHold s_TickPeak(5000);
static PeakHold s_PrepFramePeak(5000);
static PeakHold s_UpdateScreenPeak(5000);
static PeakHold s_PrepareGeometryPeak(5000);
static PeakHold s_WaitForFlipPeak(5000);
static PeakHold s_RenderPre3DPeak(5000);
static PeakHold s_Render3DPeak(5000);
static PeakHold s_RenderPost3DPeak(5000);
static PeakHold s_ElapsedPeak(5000);

// Phase times measured by Tick, printed on the profile page as "Tick",
// "PrepFrameTime:", "UpdateScrnTime:" and "Net" (GUIManager's timer page
// prints the first as "Previous Game Tick").
int g_TickTime;
int g_PrepFrameTime;
int g_UpdateScreenTime;
int g_NetTime;
static unsigned int s_LastFrameTime;  // the time of the previous frame

static inline void DecodeString(char* text)
{
    for (; *text; text++)
        *text ^= 0x5b;
}

Game::Game()
{
    InitFastMath();
    useZBuffer = 1;
    testKey = 0;
    fullScreen = 1;
    soundInterface = NULL;
    network = NULL;
    display = NULL;
    renderTarget = NULL;
    controlInterface = NULL;
    childRoot = NULL;
    rootObject = NULL;
    textureManager = NULL;
    playerCount = 1;
    bladeRenderer = 0;
    debugOverlay = NULL;
    s_UnknownFile65b4ac = NULL;
    strcpy(field_0x40, "");
    previousFrameClock = 0;
    frameClock = 0;
    replaySpeed = 1.0f;
    allowDither = 1;
    allowMipMapping = 1;
    allowBilinear = 1;
    allowSortIndependentAntialiasing = 0;
    allowTrilinear = 0;
    paused = 0;
    stepOneFrame = 0;
    inputSuspended = 0;
    shuttingDown = 0;
    texturesCached = 1;
    field_0x2e4 = 1.0f;
    field_0x2e8 = 0;
    field_0x2ec = 0.05f;
    frameTime = 0;
    DecodeString(s_rainbowStudiosKey);
    DecodeString(s_testKeyValueName);
}

int Game::Startup()
{
    return 1;
}

int Game::OnActivate()
{
    return 1;
}

int Game::OnDeactivate()
{
    return 1;
}

// Creates the PC control interface and its devices.
int Game::Initialize()
{
    controlInterface = new(__FILE__, 187) PCControlInterface;
    return controlInterface->CreateDevices() != 0;
}

// Builds the two root objects (the second a child of the first), the sound
// interface and the random seed, and reads the "TestKey" value under
// HKEY_LOCAL_MACHINE\SOFTWARE\Rainbow Studios into testKey. Once the display
// is up it adds the texture manager, the debug overlay (only with testKey)
// and the "AllowFreezeCamera" setting, then opens the resources and creates
// the game objects.
int Game::CreateObjects(char*)
{
    rootObject = new(__FILE__, 222) GameObject(1);
    childRoot = new(__FILE__, 227) GameObject(1);
    rootObject->AppendChild(childRoot, -1);
    soundInterface = new(__FILE__, 235) PCSoundInterface;
    srand(ReadClock());
    int count = ReadClock() & 0xff;
    do
        rand();
    while (count--);
    testKey = 0;
    void* key;
    unsigned long type;
    unsigned long value;
    unsigned long size = sizeof(value);
    if (RegOpenKeyExA(HKEY_LOCAL_MACHINE, s_rainbowStudiosKey, 0, KEY_READ, &key) == 0 &&
        RegQueryValueExA(key, s_testKeyValueName, NULL, &type, (unsigned char*)&value, &size) == 0 &&
        type == REG_DWORD)
        testKey = value;
    RegCloseKey(key);
    if (!InitializeDisplay())
        return 0;
    textureManager = new(__FILE__, 282) TextureMapManager;
    childRoot->AppendChild(textureManager->SetRenderContext(renderTarget), -1);
    textureContext = textureManager;
    textureOpaqueGroup = 0;
    textureAlphaGroup = 0;
    textureOpaqueFormat = renderTarget->surfacePixelFormat;
    textureAlphaFormat = 0x115c;
    textureHalvings = 0;
    if (testKey) {
        int category = g_MemTagStack->Push("DebugOverlay");
        debugOverlay = (new(__FILE__, 305) DebugOverlay(0))->Setup(renderTarget, textureManager, 8, 3, 3);
        if (debugOverlay) {
            rootObject->AppendChild(debugOverlay, -1);
            if (g_HiResMeter->counterUsable) {
                rootObject->AppendChild(g_HiResMeter, -1);
                g_HiResMeter->Enable();
            }
        }
        g_MemTagStack->Pop(category);
    }
    allowFreezeCamera = GetRegistryFlag("AllowFreezeCamera", 0);
    if (!OpenResources())
        return 0;
    return CreateGameObjects() != 0;
}

// Creates the render target and attaches the object tree to it.
int Game::AttachRenderTarget()
{
    renderTarget = CreateRenderTarget();
    if (!renderTarget)
        return 0;
    if (rootObject)
        rootObject->AttachRenderContext(renderTarget);
    return 1;
}

// Renders a frame, timing each phase, and with testKey fills the debug
// overlay's profile and memory pages.
int Game::RenderFrame()
{
    if (display->lastFlipFailed)
        display->RetryFlip(0);
    unsigned int last = ReadClock();
    rootObject->PrepareGeometry();
    unsigned int now = ReadClock();
    int prepareGeometry = now - last;
    last = now;
    if (display->lastFlipFailed)
        display->RetryFlip(1);
    now = ReadClock();
    int waitForFlip = now - last;
    last = now;
    rootObject->RenderPre3D();
    now = ReadClock();
    int renderPre3D = now - last;
    int render3D = 0;
    if (useZBuffer) {
        if (!renderTarget->BeginScene())
            goto failed;
        renderTarget->Clear(NULL, 0);
        SetRenderStates();
        last = ReadClock();
        rootObject->Render3D();
        render3D = ReadClock() - last;
        if (!renderTarget->EndScene()) {
        failed:
            return 0;
        }
    }
    last = ReadClock();
    rootObject->RenderPost3D();
    now = ReadClock();
    int renderPost3D = now - last;
    int elapsed = now - s_LastFrameTime;
    if (testKey) {
        if (debugOverlay) {
            static int profilePage = -1;
            if (profilePage < 0)
                profilePage = debugOverlay->NewPage();
            s_NetPeak.Record(g_NetTime);
            s_TickPeak.Record(g_TickTime);
            s_PrepFramePeak.Record(g_PrepFrameTime);
            s_UpdateScreenPeak.Record(g_UpdateScreenTime);
            s_PrepareGeometryPeak.Record(prepareGeometry);
            s_WaitForFlipPeak.Record(waitForFlip);
            s_RenderPre3DPeak.Record(renderPre3D);
            s_Render3DPeak.Record(render3D);
            s_RenderPost3DPeak.Record(renderPost3D);
            s_ElapsedPeak.Record(elapsed);
            if (debugOverlay->isEnabled && debugOverlay->shownPage == profilePage) {
                DisplayMode* mode = &display->displayModes[display->currentDisplayMode];
                debugOverlay->Title(profilePage, "%c %d x %d %d bit(x%d)", 'R',
                                                  mode->width, mode->height, mode->bitDepth,
                                                  display->frameBufferCount);
                debugOverlay->Print(profilePage, "%s", display->deviceIdentifier.description);
                debugOverlay->Print(profilePage, "ElapsedTime:   % 3d (%d)",
                                                  elapsed, s_ElapsedPeak.Peak());
                debugOverlay->Print(profilePage, "PrepFrameTime: % 3d (%d)",
                                                  g_PrepFrameTime,
                                                  s_PrepFramePeak.Peak());
                debugOverlay->Print(profilePage, "UpdateScrnTime:% 3d (%d)",
                                                  g_UpdateScreenTime,
                                                  s_UpdateScreenPeak.Peak());
                debugOverlay->Print(profilePage, "Net            % 3d (%d)",
                                                  g_NetTime, s_NetPeak.Peak());
                debugOverlay->Print(profilePage, "Tick           % 3d (%d)",
                                                  g_TickTime, s_TickPeak.Peak());
                debugOverlay->Print(profilePage, "PrepareGeometry% 3d (%d)",
                                                  prepareGeometry,
                                                  s_PrepareGeometryPeak.Peak());
                debugOverlay->Print(profilePage, "WaitForFlip    % 3d (%d)",
                                                  waitForFlip, s_WaitForFlipPeak.Peak());
                debugOverlay->Print(profilePage, "RenderPre3D    % 3d (%d)",
                                                  renderPre3D, s_RenderPre3DPeak.Peak());
                debugOverlay->Print(profilePage, "Render3D       % 3d (%d)",
                                                  render3D, s_Render3DPeak.Peak());
                debugOverlay->Print(profilePage, "   [this overlay %d]",
                                                  debugOverlay->drawTime);
                debugOverlay->Print(profilePage, "RenderPost3D   % 3d (%d)",
                                                  renderPost3D, s_RenderPost3DPeak.Peak());
                debugOverlay->Print(profilePage, "TotalTransforms% 5d", renderTarget->verticesDrawn);
                debugOverlay->Print(profilePage, "TotalPoints    % 5d", renderTarget->pointsDrawn);
                debugOverlay->Print(profilePage, "TotalLines     % 5d", renderTarget->linesDrawn);
                debugOverlay->Print(profilePage, "TotalTriangles % 5d", renderTarget->trianglesDrawn);
            }
            static int memoryPage = -1;
            if (memoryPage < 0)
                memoryPage = debugOverlay->NewPage();
            if (debugOverlay->isEnabled && debugOverlay->shownPage == memoryPage) {
                MemoryStatus status;
                GlobalMemoryStatus(&status);
                debugOverlay->Title(memoryPage, "Memory");
                debugOverlay->Print(memoryPage, "  Ours   in DirectX       Area");
                int count = g_MemTagStack->count;
                int ours = 0;
                int directx = 0;
                for (int i = 0; i < count; i++) {
                    debugOverlay->Print(memoryPage, "%8d %8d %12s",
                                                      g_MemTagStack->ours[i],
                                                      g_MemTagStack->directx[i],
                                                      g_MemTagStack->names[i]);
                    ours += g_MemTagStack->ours[i];
                    directx += g_MemTagStack->directx[i];
                }
                debugOverlay->Print(memoryPage, "%8d %8d %12s", ours, directx, "Totals");
                debugOverlay->Print(memoryPage, "Grand Total    %10d", ours + directx);
                debugOverlay->Print(memoryPage, "TotalPhys       %10d", status.totalPhys);
                debugOverlay->Print(memoryPage, "AvailPhys       %10d", status.availPhys);
                debugOverlay->Print(memoryPage, "TotalVirtual    %10d", status.totalVirtual);
                debugOverlay->Print(memoryPage, "AvailVirtual    %10d", status.availVirtual);
                debugOverlay->Print(memoryPage, "Memory Load     %8d %%", status.memoryLoad);
                debugOverlay->Print(memoryPage, "%s", display->deviceIdentifier.description);
                debugOverlay->Print(memoryPage, "Total VidMem    %10d", display->totalVideoMemory);
                debugOverlay->Print(memoryPage, "IsAGP           %s",
                                                  display->isAGP ? "TRUE" : "FALSE");
                debugOverlay->Print(memoryPage, "VideoMemoryMB   %d",
                                                  GetRegistryInt("VideoMemoryMB", -1));
                debugOverlay->Print(memoryPage, "PartialTexBlt   %s",
                                                  g_TrackGame->display->partialTextureUploadResult ? "Yes" : "No");
                debugOverlay->Print(memoryPage, "TexturesCached  %s",
                                                  g_TrackGame->texturesCached ? "Yes" : "No");
            }
        }
        s_LastFrameTime = now;
    }
    return 1;
}

int Game::PresentFrame()
{
    display->Present();
    return 1;
}

// Tick's profiling timer and the guard that registers it once: a
// function-local static, written out so the tick test can reset it.
static unsigned char gameTickTimerRegistered;
static int gameTickTimer;

// The meter's timer called `name`, added if it is new, or 49 once all 50
// are taken. A found or added timer becomes the meter's selected one.
static inline int RegisterHiResTimer(HiResMeter* meter, const char* name)
{
    int i;
    for (i = 0; i < meter->timerCount; ++i)
        if (!strcmp(meter->timers[i].name, name)) {
            meter->field_0x38 = i;
            return i;
        }
    if (meter->timerCount >= 50)
        return 49;
    strncat(meter->timers[meter->timerCount].name, name, 31);
    meter->field_0x38 = meter->timerCount;
    meter->timerCount++;
    return meter->timerCount - 1;
}

// Stop and start a profiling timer. The stamps are the processor's raw
// 64-bit time-stamp counter.
//! asm: these two read the time-stamp counter -> INLINE_ASM.md#gametick-0x004685d0-and-hiresmetersetrendercontext-0x00488440
static inline void StopHiResTimer(HiResMeter* meter, int timer)
{
    __int64 stamp;
    __asm {
        rdtsc
        mov dword ptr stamp, eax
        mov dword ptr stamp+4, edx
    }
    HiResMeterTimer* entry = &meter->timers[timer];
    float elapsed = (stamp - *(__int64*)&entry->startStampLow) * meter->millisecondsPerCounterTick;
    entry->calls += 1.0f;
    entry->totalMs = (float)(elapsed + entry->totalMs);
    entry->callsThisTick += 1.0f;
    entry->msThisTick = (float)(elapsed + entry->msThisTick);
    if (elapsed > entry->peakMs)
        entry->peakMs = (float)elapsed;
}

static inline void StartHiResTimer(HiResMeter* meter, int timer)
{
    __int64 stamp;
    __asm {
        rdtsc
        mov dword ptr stamp, eax
        mov dword ptr stamp+4, edx
    }
    *(__int64*)&meter->timers[timer].startStampLow = stamp;
}

// One frame: profiles itself, dispatches input and, unless input is
// suspended, runs the network, the object tree's tick, the render and the
// present, timing each. The frame time comes from ReadClock (it may wrap)
// and is clamped to 0.2 seconds for the tick; the time-stamp counter feeds
// only the profiling meter.
//! retail-quirk: the frame time overwrites the profiling peak -> GAME_TICK.md#evidence-and-behavior
int Game::Tick()
{
    if (!(gameTickTimerRegistered & 1)) {
        gameTickTimerRegistered |= 1;
        gameTickTimer = RegisterHiResTimer((HiResMeter*)g_HiResMeter, "Game::Tick");
    }

    StopHiResTimer((HiResMeter*)g_HiResMeter, gameTickTimer);
    StartHiResTimer((HiResMeter*)g_HiResMeter, gameTickTimer);

    if (!previousFrameClock)
        ResetClock();
    else
        frameClock = ReadClock();
    float delta = (frameClock - previousFrameClock) * 0.001f;
    // The unclamped frame time replaces the peak.
    ((HiResMeter*)g_HiResMeter)->timers[gameTickTimer].peakMs = delta * 1000.0f;
    frameTime = delta;
    if (delta > 0.2f)
        delta = 0.2f;

    // DispatchInput's argument is a DWORD: it gets the float's bits, not a
    // conversion.
    if (controlInterface)
        controlInterface->DispatchInput(*(int*)&delta);
    if (!inputSuspended) {
        unsigned int start = ReadClock();
        if (network)
            network->Update(delta);
        unsigned int now = ReadClock();
        g_NetTime = now - start;
        start = now;
        rootObject->Tick(delta);
        now = ReadClock();
        g_TickTime = now - start;
        ((HiResMeter*)g_HiResMeter)->ClearTickTimes();
        start = now;
        RenderFrame();
        now = ReadClock();
        g_PrepFrameTime = now - start;
        start = now;
        PresentFrame();
        now = ReadClock();
        g_UpdateScreenTime = now - start;
        rootObject->ReleaseDetached();
        renderTarget->AdvanceFrame();
    }
    previousFrameClock = frameClock;
    if (stepOneFrame) {
        paused = 1;
        stepOneFrame = 0;
    }
    return 1;
}

void Game::ResetClock()
{
    frameClock = previousFrameClock = ReadClock();
}

int Game::SetInputSuspended(int value)
{
    if (network)
        return 0;
    inputSuspended = value;
    rootObject->SetPaused(value);
    return 1;
}

int Game::OnInputEvent(int value)
{
    return rootObject->OnInputEvent(value) != 0;
}

// Releases go down the object tree unless input is suspended.
int Game::OnControlRelease(ControlEvent* event, InputButtonState* entry)
{
    if (inputSuspended)
        return 1;
    return rootObject->OnControlRelease(event, entry) != 0;
}

// Presses go down the object tree unless input is suspended. With testKey,
// grave+D shows the debug overlay and steps through its pages; with
// allowFreezeCamera, Ctrl+F pauses or resumes and E, while paused, runs one
// frame.
int Game::OnControlPress(ControlEvent* event, InputButtonState* entry)
{
    if (inputSuspended)
        return 1;
    if (testKey && debugOverlay && TestInputEvent(DIK_D, 0, event, kModifierDebug)) {
        if (debugOverlay->isEnabled) {
            if (debugOverlay->ShowNextPage())
                debugOverlay->Disable();
        } else {
            debugOverlay->Enable();
        }
    }
    if (allowFreezeCamera) {
        if (controlInterface->IsDeviceButtonDown(DIK_F, 0, kModifierCtrl, 0)) {
            paused = 1 - paused;
        } else if (controlInterface->IsDeviceButtonDown(DIK_E, 0, kModifierAny, 0) && paused) {
            stepOneFrame = 1;
            paused = 0;
        }
    }
    return rootObject->OnControlPress(event, entry) != 0;
}

Game::~Game()
{
    if (s_UnknownFile65b4ac)
        fclose(s_UnknownFile65b4ac);
}

// Releases the object tree and deletes the network, sound and control
// interfaces, the render target and the displays.
int Game::Shutdown()
{
    shuttingDown = 1;
    if (g_HiResMeter && debugOverlay && g_HiResMeter->counterUsable)
        g_HiResMeter->Unlink();
    FontTexture::s_loadedFonts.DeleteFonts();
    if (rootObject) {
        rootObject->Release();
        rootObject = NULL;
    }
    if (network) {
        delete network;
        network = NULL;
    }
    if (soundInterface) {
        delete soundInterface;
        soundInterface = NULL;
    }
    if (controlInterface) {
        delete controlInterface;
        controlInterface = NULL;
    }
    if (renderTarget) {
        delete renderTarget;
        renderTarget = NULL;
    }
    display = NULL;
    DeleteDisplays();
    return 1;
}

int Game::CreateNetworkInterface(int value)
{
    network = new(__FILE__, 979) NetworkInterface;
    if (network && network->Initialize(value) < 0) {
        delete network;
        network = NULL;
        return 0;
    }
    return network != NULL;
}

// Hands a network message down the object tree.
int Game::OnNetworkMessage(int type, void* data, int from, int to, int flags)
{
    return rootObject->OnNetworkMessage(type, data, from, to, flags) != 0;
}

// `path` = workingDirectory, "\\" and `name`.
int Game::FindDataFile(const char* name, char* path)
{
    strcpy(path, workingDirectory);
    strcat(path, "\\");
    strcat(path, name);
    return 1;
}

int Game::GetStringResource(int, char* text)
{
    strcpy(text, "No Strings Available");
    return 0;
}

int Game::OpenResources()
{
    return 1;
}

int Game::CreateGameObjects()
{
    return 1;
}
