#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "PCGame.h"

#include "Camera.h"
#include "D3DConstants.h"
#include "DebugAlloc.h"
#include "ControlInterface.h"
#include "TrackGame.h"
#include "InputModifier.h"
#include "DIKeyCodes.h"

// USER32, KERNEL32, OLE32 and WINMM imports.
extern "C" __declspec(dllimport) long __stdcall CoInitialize(void* reserved);
extern "C" __declspec(dllimport) void __stdcall CoUninitialize();
extern "C" __declspec(dllimport) int __stdcall GetVersionExA(OSVersionInfo* info);
extern "C" __declspec(dllimport) unsigned int __stdcall timeBeginPeriod(unsigned int period);
extern "C" __declspec(dllimport) unsigned int __stdcall timeEndPeriod(unsigned int period);
extern "C" __declspec(dllimport) unsigned long __stdcall timeGetTime();
extern "C" __declspec(dllimport) unsigned long __stdcall GetCurrentDirectoryA(unsigned long size,
                                                                            char* buffer);
extern "C" __declspec(dllimport) void* __stdcall LoadLibraryA(const char* name);
extern "C" __declspec(dllimport) int __stdcall ShowCursor(int show);
extern "C" __declspec(dllimport) void* __stdcall GetActiveWindow();
extern "C" __declspec(dllimport) int __stdcall GetWindowRect(void* window, Win32Rect* rect);
extern "C" __declspec(dllimport) int __stdcall LoadStringA(void* instance, unsigned int id,
                                                          char* buffer, int size);
extern "C" __declspec(dllimport) int __stdcall MessageBoxA(void* window, const char* text,
                                                          const char* caption, unsigned int type);

extern "C" __declspec(dllimport) long __stdcall RegOpenKeyExA(void* key, const char* subKey,
                                                             unsigned long options,
                                                             unsigned long access, void** result);
extern "C" __declspec(dllimport) long __stdcall RegQueryValueExA(void* key, const char* name,
                                                                unsigned long* reserved,
                                                                unsigned long* type,
                                                                unsigned char* data,
                                                                unsigned long* size);
extern "C" __declspec(dllimport) long __stdcall RegCloseKey(void* key);
extern "C" __declspec(dllimport) long __stdcall RegDeleteKeyA(void* key, const char* subKey);
extern "C" __declspec(dllimport) long __stdcall RegEnumKeyA(void* key, unsigned long index,
                                                           char* name, unsigned long size);
extern "C" __declspec(dllimport) long __stdcall RegQueryInfoKeyA(
    void* key, char* className, unsigned long* classSize, unsigned long* reserved,
    unsigned long* subKeys, unsigned long* maxSubKeyLength, unsigned long* maxClassLength,
    unsigned long* values, unsigned long* maxValueNameLength, unsigned long* maxValueLength,
    unsigned long* securityDescriptorSize, void* lastWriteTime);
extern "C" __declspec(dllimport) long __stdcall RegCreateKeyExA(void* key, const char* subKey,
                                                               unsigned long reserved,
                                                               const char* className,
                                                               unsigned long options,
                                                               unsigned long access,
                                                               void* security, void** result,
                                                               unsigned long* disposition);
extern "C" __declspec(dllimport) long __stdcall RegSetValueExA(void* key, const char* name,
                                                              unsigned long reserved,
                                                              unsigned long type,
                                                              const unsigned char* data,
                                                              unsigned long size);

// The SDK's values (winreg.h, winnt.h, winuser.h); this unit declares its
// imports itself.
#define HKEY_LOCAL_MACHINE ((void*)0x80000002)
#define KEY_READ 0x20019
#define KEY_ALL_ACCESS 0xf003f
#define REG_SZ 1
#define REG_BINARY 3
#define REG_DWORD 4
#define MB_OKCANCEL 0x00000001L
#define MB_ICONASTERISK 0x00000040L
#define MB_SYSTEMMODAL 0x00001000L
#define IDCANCEL 2
#define VER_PLATFORM_WIN32_NT 2

// IMM32, called through the linker's import thunks.
extern "C" void* __stdcall ImmCreateContext();
extern "C" void* __stdcall ImmAssociateContext(void* window, void* context);

// Direct3D device GUIDs (their values are the DirectX IIDs of the same
// names); 0x00556040 is the "Blade" renderer's, which is not a DirectX one.
extern "C" const Guid IID_IDirect3DRampDevice;   // 0x00556190
extern "C" const Guid IID_IDirect3DRGBDevice;    // 0x005561a0
extern "C" const Guid IID_IDirect3DHALDevice;    // 0x005561b0
extern "C" const Guid IID_IDirect3DMMXDevice;    // 0x005561c0
extern "C" const Guid IID_IDirect3DRefDevice;    // 0x005561d0
extern "C" const Guid IID_IDirect3DNullDevice;   // 0x005561e0
extern const Guid g_BladeDeviceGuid;   // 0x00556040: storage in GraphicsState.cpp

// Display set-up outside PCGame (cdecl; names provisional).
int EnumerateDisplays(void* window);                // 0x004c9600: enumerates the displays
// 0x004ccd60: chooses the display (and whether the Blade renderer is used).
PCVideoCard* ChooseDisplay(int flag, int useLast, int* blade);
int ChooseJoystick(int useLast);                 // 0x004cd610: chooses the joystick
// 0x005119c0: fills a pixel format for texture format `format`.
void FillPixelFormat(int format, void* pixelFormat);

// 0x00689940: a FILTERKEYS-sized structure (24 bytes) cleared by the
// constructor. Name kept: no SystemParametersInfoA call uses it, and
// SERIALKEYS is 24 bytes too, so FILTERKEYS is only a size match.
struct UnknownFilterKeys {
    unsigned int size;
    unsigned int flags;
    unsigned int waitMSec;
    unsigned int delayMSec;
    unsigned int repeatMSec;
    unsigned int bounceMSec;
};
UnknownFilterKeys g_FilterKeys;

// 0x004bfa80: the current time in milliseconds, read at 1 ms timer
// resolution. It sits just before PCGame's constructor; its TU is inferred
// from that position only.
unsigned int ReadClock() {
    timeBeginPeriod(1);
    unsigned int time = timeGetTime();
    timeEndPeriod(1);
    return time;
}

// 0x004bfaa0
PCGame::PCGame() {
    instanceHandle = 0;
    windowHandle = 0;
    CoInitialize(0);
    displayProfilesStale = 0;
    osVersion.size = sizeof(osVersion);
    GetVersionExA(&osVersion);
    timeBeginPeriod(1);
    timeEndPeriod(1);
    strcpy(companyName, "Rainbow Studios");
    strcpy(applicationName, "Rainbow Demo");
    strcpy(registryKey, "SOFTWARE\\Rainbow Studios\\Demo");
    GetCurrentDirectoryA(0x104, workingDirectory);
    resourceInstance = 0;
    imeLibrary = LoadLibraryA("IMM32.DLL");
    inputContext = ImmCreateContext();
    if (inputContext) {
        previousInputContext = ImmAssociateContext(windowHandle, inputContext);
    } else {
        previousInputContext = 0;
        inputContext = 0;
        imeLibrary = 0;
    }
    memset(&g_FilterKeys, 0, sizeof(g_FilterKeys));
    g_FilterKeys.size = sizeof(g_FilterKeys);
}

// 0x004bfc20
PCGame::~PCGame() {
    CoUninitialize();
}

// 0x004bfc40
int PCGame::Initialize() {
    return Game::Initialize();
}

// 0x004bfc50: PCGame's start-up. Chooses the Direct3D device from the
// "Renderer" setting, enumerates and (re)profiles the displays, picks the
// display and its feature flags and the joystick, then runs Game's
// initialiser.
int PCGame::StartUp(char* message) {
    char name[256];
    char renderer[260];
    char text[512];
    unsigned long size;
    if (!resourceInstance)
        resourceInstance = instanceHandle;
    size = sizeof(renderer);
    GetRegistryString("Renderer", "HAL", renderer, &size);
    bladeRenderer = 0;
    if (!_stricmp(renderer, "RGB")) {
        deviceGuid = IID_IDirect3DRGBDevice;
    } else if (!_stricmp(renderer, "MMX")) {
        deviceGuid = IID_IDirect3DMMXDevice;
    } else if (!_stricmp(renderer, "Ramp")) {
        deviceGuid = IID_IDirect3DRampDevice;
    } else if (!_stricmp(renderer, "Null")) {
        deviceGuid = IID_IDirect3DNullDevice;
    } else if (!_stricmp(renderer, "Ref")) {
        deviceGuid = IID_IDirect3DRefDevice;
    } else if (!_stricmp(renderer, "Blade")) {
        deviceGuid = g_BladeDeviceGuid;
        bladeRenderer = 1;
    } else {
        deviceGuid = IID_IDirect3DHALDevice;
    }
    fullScreen = GetRegistryFlag("FullScreen", fullScreen);
    if (!CheckLobbyLaunch()) {
        if (message)
            LoadStringA(resourceInstance, 0x13d6, message, 0x100);
        return 0;
    }
    if (!EnumerateDisplays(windowHandle))
        return 0;
    for (int i = 0; i < g_DisplayCount; i++)
        g_Displays[i]->SetWindowedCooperativeLevel(0, 0, 0, 0);
    displayProfilesStale = IsAnyProfileStale();
    if (displayProfilesStale) {
        if (LoadStringA(resourceInstance, 0x13d8, text, sizeof(text))) {
            ShowCursor(1);
            if (MessageBoxA(windowHandle, text, applicationName, MB_OKCANCEL | MB_ICONASTERISK | MB_SYSTEMMODAL) == IDCANCEL)
                return 0;
            ShowCursor(0);
        }
        DeleteDisplayProfiles();
        SetRegistryFlag("UseLastVideoCard", 0);
        ProfileEveryDisplay();
    }
    ProfileDisplays();
    display = g_Displays[0];
    int flag = useZBuffer && !bladeLoaded;
    int useLast = GetRegistryFlag("UseLastVideoCard", 0);
    display = ChooseDisplay(flag, useLast, &bladeRenderer);
    if (!display) {
        *message = 0;
        return 0;
    }
    if (bladeRenderer)
        deviceGuid = g_BladeDeviceGuid;
    sprintf(name, "DriverInfo\\%s\\AllowDither", display->driverGuidText);
    allowDither = GetRegistryFlag(name, allowDither);
    sprintf(name, "DriverInfo\\%s\\AllowMipMapping", display->driverGuidText);
    allowMipMapping = GetRegistryFlag(name, allowMipMapping);
    sprintf(name, "DriverInfo\\%s\\AllowBiLinear", display->driverGuidText);
    allowBilinear = GetRegistryFlag(name, allowBilinear);
    sprintf(name, "DriverInfo\\%s\\AllowSortIndependantAntiAliasing", display->driverGuidText);
    allowSortIndependentAntialiasing = GetRegistryFlag(name, allowSortIndependentAntialiasing);
    sprintf(name, "DriverInfo\\%s\\AllowTriLinear", display->driverGuidText);
    allowTrilinear = GetRegistryFlag(name, allowTrilinear);
    int joystick = ChooseJoystick(GetRegistryFlag("UseLastController", 0));
    if (joystick >= 0) {
        controlInterface->activeJoystickIndex = joystick;
        controlInterface->activeJoystick = controlInterface->joysticks[joystick];
    } else if (joystick == -2) {
        *message = 0;
        return 0;
    }
    return Game::CreateObjects(message);
}

// 0x004c0230
int PCGame::Shutdown() {
    int result = Game::Shutdown();
    ShowCursor(1);
    return result;
}

// 0x004c0250: while the window is active, hides the cursor (full screen),
// restores lost surfaces and runs the root object's slot 18.
int PCGame::OnActivate() {
    if (display && GetActiveWindow() == windowHandle) {
        if (fullScreen)
            while (ShowCursor(0) >= 0)
                ;
        if ((display && display->primarySurface &&
             display->primarySurface->IsLost() &&
             display->primarySurface->Restore()) ||
            (useZBuffer && renderTarget && PCTarget()->zbuffer &&
             PCTarget()->zbuffer->IsLost() &&
             PCTarget()->zbuffer->Restore()))
            return 0;
        if (rootObject)
            rootObject->OnActivate();
    }
    return 1;
}

// 0x004c0310
int PCGame::OnDeactivate() {
    if (rootObject)
        rootObject->OnDeactivate();
    if (fullScreen)
        ShowCursor(1);
    return 1;
}

// 0x004c0340
int PCGame::OnChar(int character) {
    if (inputSuspended)
        return 1;
    return rootObject->OnChar(character);
}

// 0x004c0370
int PCGame::OnKeyDown(int key) {
    if (inputSuspended)
        return 1;
    return rootObject->OnKeyDown(key);
}

// 0x004c03a0: control 0xb7 released (kind 0) triggers the +0x10 object.
int PCGame::OnControlRelease(ControlEvent* event, InputButtonState* entry) {
    if (Game::OnControlRelease(event, entry))
        return 1;
    if (event->kind == 0 && event->control == 0xb7) {
        if (renderTarget && !renderTarget->currentCamera)
            PCTarget()->SaveScreenshot();
        return 1;
    }
    return 0;
}

// 0x004c0400: with the debug bit, control 0x41 toggles the render target's
// fill mode between solid and wireframe.
int PCGame::OnControlPress(ControlEvent* event, InputButtonState* entry) {
    if (Game::OnControlPress(event, entry))
        return 1;
    if (testKey && TestInputEvent(DIK_F7, 0, event, kModifierShift)) {
        PCTarget()->fillMode = PCTarget()->fillMode == D3DFILL_SOLID ? D3DFILL_WIREFRAME : D3DFILL_SOLID;
        return 1;
    }
    return 0;
}

// 0x004c0470
void PCGame::SetWindowRect(const Win32Rect* rect) {
    windowRect = *rect;
}

// 0x004c04a0: switches to display mode `mode` (full screen) or back to
// 640x480 (windowed), recreating the render target through slot 33, then
// reattaches the camera.
int PCGame::SwitchDisplayMode(int mode) {
    Camera* camera = 0;
    if (renderTarget)
        camera = renderTarget->currentCamera;
    if (fullScreen) {
        if (mode != display->currentDisplayMode) {
            if (renderTarget) {
                delete renderTarget;
                renderTarget = 0;
            }
            display->SetFullscreenDisplayMode(mode, bladeRenderer == 0);
            if (!AttachRenderTarget())
                return 0;
        }
    } else if (windowRect.bottom - windowRect.top != 480) {
        if (renderTarget) {
            delete renderTarget;
            renderTarget = 0;
        }
        display->CreateWindowedSurfaces(640, 480, bladeRenderer == 0);
        if (!AttachRenderTarget())
            return 0;
    }
    if (renderTarget && camera) {
        camera->renderContext = renderTarget;
        renderTarget->SetCamera(camera);
        renderTarget->SetViewport(camera->viewport);
    }
    return 1;
}

// 0x004c05a0: in full screen, drops duplicate modes ("HighestRefreshOnly"
// keeps the last of each), modes other than 16-bit, and modes the video
// memory cannot hold with "MinimumTextureMB" left over.
int PCGame::FilterDisplayModes(PCVideoCard* display) {
    int reserve = g_TrackGame->GetRegistryInt("MinimumTextureMB", 2) << 20;
    if (fullScreen && !display->keepAllDisplayModes) {
        int i;
        if (GetRegistryFlag("HighestRefreshOnly", 1)) {
            for (i = 0; i < display->displayModeCount; i++) {
                if (i > 0 && display->displayModes[i].width == display->displayModes[i - 1].width &&
                    display->displayModes[i].height == display->displayModes[i - 1].height &&
                    display->displayModes[i].bitDepth == display->displayModes[i - 1].bitDepth &&
                    display->displayModes[i].bufferCount == display->displayModes[i - 1].bufferCount) {
                    display->displayModes[i - 1].hardwareUsable = 0;
                    display->displayModes[i - 1].bladeUsable = 0;
                }
            }
        } else {
            for (i = 0; i < display->displayModeCount; i++) {
                if (i > 0 && display->displayModes[i].width == display->displayModes[i - 1].width &&
                    display->displayModes[i].height == display->displayModes[i - 1].height &&
                    display->displayModes[i].bitDepth == display->displayModes[i - 1].bitDepth &&
                    display->displayModes[i].bufferCount == display->displayModes[i - 1].bufferCount) {
                    display->displayModes[i].hardwareUsable = 0;
                    display->displayModes[i].bladeUsable = 0;
                }
            }
        }
        for (i = 0; i < display->displayModeCount; i++) {
            if (display->displayModes[i].bitDepth != 16) {
                display->displayModes[i].hardwareUsable = 0;
                display->displayModes[i].bladeUsable = 0;
            }
            if (display->displayModes[i].hardwareUsable &&
                display->totalVideoMemory - display->displayModes[i].bitDepth / 8 *
                    display->displayModes[i].height * display->displayModes[i].width * 3 < reserve &&
                display->displayModes[i].width > 640)
                display->displayModes[i].hardwareUsable = 0;
            if (display->displayModes[i].bladeUsable &&
                display->totalVideoMemory < display->displayModes[i].bitDepth / 8 *
                    display->displayModes[i].height * display->displayModes[i].width * 2)
                display->displayModes[i].bladeUsable = 0;
        }
    }
    return 1;
}

// 0x004c0760
int PCGame::LimitDisplayModes(PCVideoCard* display, int width, int height) {
    if (fullScreen && !display->keepAllDisplayModes) {
        for (int i = 0; i < display->displayModeCount; i++) {
            DisplayMode* mode = &display->displayModes[i];
            if (mode->width > width || mode->height > height)
                mode->hardwareUsable = 0;
        }
    }
    return 1;
}

// 0x004c07d0: sets the render target's default render states and the
// device's texture stage 0 states, choosing dithering, antialiasing and the
// filters from the "DriverInfo\<driver>\Allow..." bits (+0x2d4) and the
// device capabilities.
int PCGame::SetRenderStates() {
    renderTarget->SetRenderState(D3DRENDERSTATE_DITHERENABLE,
                                    allowDither && (PCTarget()->triRasterCaps & D3DPRASTERCAPS_DITHER), 1);
    renderTarget->SetRenderState(D3DRENDERSTATE_EDGEANTIALIAS, 0, 1);
    renderTarget->SetRenderState(D3DRENDERSTATE_ANTIALIAS, 0, 1);
    if (allowSortIndependentAntialiasing && (PCTarget()->triRasterCaps & D3DPRASTERCAPS_ANTIALIASSORTINDEPENDENT))
        renderTarget->SetRenderState(D3DRENDERSTATE_ANTIALIAS, 2, 1);      // D3DANTIALIAS_SORTINDEPENDENT
    renderTarget->SetRenderState(D3DRENDERSTATE_FOGENABLE, 0, 1);
    renderTarget->SetRenderState(D3DRENDERSTATE_RANGEFOGENABLE, 0, 1);
    renderTarget->SetRenderState(D3DRENDERSTATE_FILLMODE, PCTarget()->fillMode, 1);
    renderTarget->SetRenderState(D3DRENDERSTATE_ZENABLE, useZBuffer, 1);
    renderTarget->SetRenderState(D3DRENDERSTATE_ZWRITEENABLE, useZBuffer, 1);
    renderTarget->SetRenderState(D3DRENDERSTATE_ALPHABLENDENABLE, 0, 1);
    renderTarget->SetTextureBlend(D3DTBLEND_COPY, 0);
    if (bladeRenderer) {
        renderTarget->SetRenderState(D3DRENDERSTATE_SHADEMODE, D3DSHADE_FLAT, 1);
        renderTarget->SetRenderState(D3DRENDERSTATE_TEXTUREPERSPECTIVE, 0, 1);
    } else {
        renderTarget->SetRenderState(D3DRENDERSTATE_SHADEMODE, D3DSHADE_GOURAUD, 1);
        renderTarget->SetRenderState(D3DRENDERSTATE_TEXTUREPERSPECTIVE, 1, 1);
    }
    PCTarget()->device->SetTextureStageState(0, D3DTSS_ADDRESS, D3DTADDRESS_WRAP);
    renderTarget->SetRenderState(D3DRENDERSTATE_ZFUNC, D3DCMP_LESSEQUAL, 1);
    renderTarget->SetRenderState(D3DRENDERSTATE_SPECULARENABLE, 0, 1);
    renderTarget->SetRenderState(D3DRENDERSTATE_ZVISIBLE, 0, 1);
    renderTarget->SetRenderState(D3DRENDERSTATE_LASTPIXEL, 0, 1);
    renderTarget->SetRenderState(D3DRENDERSTATE_STIPPLEDALPHA, 0, 1);
    renderTarget->SetRenderState(D3DRENDERSTATE_ALPHATESTENABLE, 1, 1);
    renderTarget->SetRenderState(D3DRENDERSTATE_ALPHAREF, 0, 1);
    renderTarget->SetRenderState(D3DRENDERSTATE_ALPHAFUNC, D3DCMP_GREATER, 1);
    magFilter = allowBilinear && (PCTarget()->triTextureFilterCaps & D3DPTFILTERCAPS_LINEAR) ? D3DTFG_LINEAR
                                                                                               : D3DTFG_POINT;
    minFilter = allowBilinear && (PCTarget()->triTextureFilterCaps & D3DPTFILTERCAPS_LINEAR) ? D3DTFN_LINEAR
                                                                                               : D3DTFN_POINT;
    mipFilter = D3DTFP_NONE;
    if (allowMipMapping) {
        if (allowTrilinear && (PCTarget()->triTextureFilterCaps & D3DPTFILTERCAPS_LINEARMIPLINEAR))
            mipFilter = D3DTFP_LINEAR;
        else
            mipFilter = D3DTFP_POINT;
    }
    PCTarget()->device->SetTextureStageState(0, D3DTSS_MAGFILTER, magFilter);
    PCTarget()->device->SetTextureStageState(0, D3DTSS_MINFILTER, minFilter);
    PCTarget()->device->SetTextureStageState(0, D3DTSS_MIPFILTER, mipFilter);
    PCTarget()->device->SetTextureStageState(0, D3DTSS_COLOROP, D3DTOP_DISABLE);
    PCTarget()->device->SetTextureStageState(0, D3DTSS_ALPHAOP, D3DTOP_DISABLE);
    renderTarget->SetRenderState(D3DRENDERSTATE_LIGHTING, 0, 1);
    renderTarget->SetRenderState(D3DRENDERSTATE_ZFUNC, D3DCMP_LESSEQUAL, 1);
    return 1;
}

// 0x004c0a90: creates the PCRenderTarget on the display's surface and
// records the display's two mode values (+0x58, +0x5c).
RenderTarget* PCGame::CreateRenderTarget() {
    int frames = display->renderSurface ? 1 : display->frameBufferCount;
    DirectDrawSurface* surface =
        display->renderSurface ? display->renderSurface : display->backBuffer;
    RenderTarget* target = (new(__FILE__, 984) PCRenderTarget)
        ->InitializeRenderTarget(display, &deviceGuid, surface, useZBuffer, frames);
    if (!target)
        return 0;
    if (fullScreen) {
        display->textureMemory = display->displayModes[display->currentDisplayMode].textureMemory;
        display->nonLocalTextureMemory = display->displayModes[display->currentDisplayMode].nonLocalTextureMemory;
    } else {
        int value;
        if (display->ProbeNonLocalTextureMemory(&value, renderTarget)) {
            display->nonLocalTextureMemory = value;
            PCTarget()->MeasureTextureMemory(&value);
            display->textureMemory = value;
        } else {
            display->nonLocalTextureMemory = 0;
            PCTarget()->MeasureTextureMemory(&value);
            display->textureMemory = value;
        }
    }
    return target;
}

// 0x004c0c10: "lobby" on the command line (last match wins) starts the
// network object in mode 4.
int PCGame::CheckLobbyLaunch() {
    if (__argc >= 2) {
        int i = __argc;
        while (i > 0) {
            i--;
            if (!_stricmp(__argv[i], "lobby")) {
                if (!CreateNetworkInterface(4))
                    return 0;
                break;
            }
        }
    }
    return 1;
}

// 0x004c0c60: records the window rectangle, then sets 640x480x16 (hiding
// the cursor in full screen) and runs slot 33.
int PCGame::InitializeDisplay() {
    GetWindowRect(windowHandle, &windowRect);
    if (fullScreen) {
        if (!display->SetFullscreenCooperativeLevel())
            return 0;
        while (ShowCursor(0) >= 0)
            ;
    } else {
        if (!display->SetWindowedCooperativeLevel(0, 0, 640, 480))
            return 0;
    }
    if (!display->SetDisplayMode(640, 480, 16, 2, 0, bladeRenderer == 0, 1))
        return 0;
    return AttachRenderTarget() != 0;
}

// Builds the registry key path for a setting: the game's key, plus the
// subkey part of a "Sub\\Value" name, which is then reduced to Value.
#define UNKNOWN_SETTING_PATH(path, name)          \
    const char* slash = strrchr(name, '\\');      \
    strcpy(path, registryKey);                     \
    if (slash) {                                   \
        strcat(path, "\\");                         \
        strcat(path, name);                        \
        *strrchr(path, '\\') = 0;                   \
        name = slash + 1;                          \
    }

// 0x004c0d10: unless all cached profiles load, profiles every display: its mode
// list, whether windowed, full-screen, software and hardware rendering work,
// its video memory, AGP, whether ten 256x256 textures fit and the partial
// texture blit timing.
// Not exact (1776 of 1790 bytes: retail stores the surface description's size
// right after the memset, VC6 after pushing the 0x005119c0 arguments;
// docs/PCGAME.md lists the forms tried).
int PCGame::ProfileDisplays() {
    int loaded = 0;
    int i;
    for (i = 0; i < g_DisplayCount; i++)
        if (LoadDisplayProfile(g_Displays[i]))
            loaded++;
    if (loaded == g_DisplayCount)
        return 1;
    for (i = 0; i < g_DisplayCount; i++) {
        char name[128];
        sprintf(name, "DriverInfo\\%s\\ProfiledCard", g_Displays[i]->driverGuidText);
        SetRegistryFlag(name, 1);
        sprintf(name, "DriverInfo\\%s\\TextureCacheLimit", g_Displays[i]->driverGuidText);
        SetRegistryInt(name, 0);
        sprintf(name, "DriverInfo\\%s\\NumberOfModes", g_Displays[i]->driverGuidText);
        SetRegistryInt(name, g_Displays[i]->displayModeCount);
        sprintf(name, "DriverInfo\\%s\\Modes", g_Displays[i]->driverGuidText);
        SetRegistryBinary(name, g_Displays[i]->displayModes,
                             g_Displays[i]->displayModeCount * sizeof(DisplayMode));
        sprintf(name, "DriverInfo\\%s\\IsAGP", g_Displays[i]->driverGuidText);
        SetRegistryFlag(name, 0);
        sprintf(name, "DriverInfo\\%s\\DisabledWindowed", g_Displays[i]->driverGuidText);
        if (!GetRegistryFlag(name, 0)) {
            SetRegistryFlag(name, 1);
            if (g_Displays[i]->SetWindowedCooperativeLevel(0, 0, 640, 480))
                SetRegistryFlag(name, 0);
        }
        sprintf(name, "DriverInfo\\%s\\DisabledFullScreen", g_Displays[i]->driverGuidText);
        if (GetRegistryFlag(name, 0))
            continue;
        SetRegistryFlag(name, 1);
        if (g_Displays[i]->SetFullscreenCooperativeLevel() &&
            g_Displays[i]->directDraw->SetDisplayMode(640, 480, 16, 0, 0) == 0) {
            DDSCaps2 caps;
            unsigned long total;
            unsigned long free;
            memset(&caps, 0, sizeof(caps));
            caps.caps = DDSCAPS_LOCALVIDMEM;
            g_Displays[i]->directDraw->GetAvailableVidMem(&caps, &total, &free);
            g_Displays[i]->totalVideoMemory = total;
            sprintf(name, "DriverInfo\\%s\\TotalVideoMemory", g_Displays[i]->driverGuidText);
            SetRegistryInt(name, total);
            sprintf(name, "DriverInfo\\%s\\DisabledFullScreen", g_Displays[i]->driverGuidText);
            SetRegistryFlag(name, 0);
            FilterDisplayModes(g_Displays[i]);
            sprintf(name, "DriverInfo\\%s\\Modes", g_Displays[i]->driverGuidText);
            SetRegistryBinary(name, g_Displays[i]->displayModes,
                                 g_Displays[i]->displayModeCount * sizeof(DisplayMode));
            sprintf(name, "DriverInfo\\%s\\DisabledSoftware", g_Displays[i]->driverGuidText);
            if (!GetRegistryFlag(name, 0)) {
                SetRegistryFlag(name, 1);
                if (g_Displays[i]->SetDisplayMode(640, 480, 16, 2, 0, 0, 0))
                    SetRegistryFlag(name, 0);
            }
            sprintf(name, "DriverInfo\\%s\\DisabledHardware", g_Displays[i]->driverGuidText);
            if (!GetRegistryFlag(name, 0)) {
                SetRegistryFlag(name, 1);
                if (g_Displays[i]->SetDisplayMode(640, 480, 16, 2, 0, 1, 0)) {
                    g_Displays[i]->RefreshDriverCaps();
                    if (g_Displays[i]->driverCaps & DDCAPS_3D) {
                        RenderTarget* target = (new(__FILE__, 1423) PCRenderTarget)
                            ->InitializeRenderTarget(g_Displays[i], &IID_IDirect3DHALDevice,
                                                    g_Displays[i]->backBuffer, 1,
                                                    g_Displays[i]->frameBufferCount);
                        if (target) {
                            if (osVersion.platformId != VER_PLATFORM_WIN32_NT &&
                                !(g_Displays[i]->driverCaps & DDCAPS_GDI)) {
                                if (((PCRenderTarget*)target)->deviceCaps & D3DDEVCAPS_SEPARATETEXTUREMEMORIES)
                                    LimitDisplayModes(g_Displays[i], 800, 600);
                                else
                                    LimitDisplayModes(g_Displays[i], 640, 480);
                                sprintf(name, "DriverInfo\\%s\\Modes",
                                        g_Displays[i]->driverGuidText);
                                SetRegistryBinary(name, g_Displays[i]->displayModes,
                                                     g_Displays[i]->displayModeCount *
                                                         sizeof(DisplayMode));
                            }
                            int value;
                            g_Displays[i]->isAGP =
                                g_Displays[i]->ProbeNonLocalTextureMemory(&value, target);
                            sprintf(name, "DriverInfo\\%s\\IsAGP", g_Displays[i]->driverGuidText);
                            SetRegistryFlag(name, g_Displays[i]->isAGP);
                            DirectDrawSurface* surfaces[10];
                            int count;
                            for (count = 0; count < 10; count++) {
                                DDSurfaceDesc2 desc;
                                memset(&desc, 0, sizeof(desc));
                                desc.size = sizeof(desc);
                                FillPixelFormat(target->surfacePixelFormat, &desc.pixelFormat);
                                desc.height = desc.width = 256;
                                desc.flags = DDSD_CAPS | DDSD_HEIGHT | DDSD_WIDTH | DDSD_PIXELFORMAT;
                                desc.caps[0] = DDSCAPS_LOCALVIDMEM | DDSCAPS_VIDEOMEMORY | DDSCAPS_TEXTURE;
                                if (g_Displays[i]->directDraw->CreateSurface(
                                        &desc, &surfaces[count], 0) != 0)
                                    break;
                            }
                            for (int j = 0; j < count; j++)
                                surfaces[j]->Release();
                            if (count == 10) {
                                sprintf(name, "DriverInfo\\%s\\DisabledHardware",
                                        g_Displays[i]->driverGuidText);
                                SetRegistryFlag(name, 0);
                                sprintf(name, "DriverInfo\\%s\\PartialTextureBlt",
                                        g_Displays[i]->driverGuidText);
                                if (GetRegistryInt(name, 1) > 0) {
                                    g_Displays[i]->partialTextureUploadResult = 0;
                                    SetRegistryInt(name, g_Displays[i]->partialTextureUploadResult);
                                    display = g_Displays[i];
                                    renderTarget = target;
                                    g_Displays[i]->ProbePartialTextureUploads(target);
                                    display = 0;
                                    renderTarget = 0;
                                    SetRegistryInt(name, g_Displays[i]->partialTextureUploadResult);
                                }
                                delete target;
                            } else {
                                delete target;
                            }
                        }
                    }
                }
            }
        }
        g_Displays[i]->SetWindowedCooperativeLevel(0, 0, 0, 0);
    }
    return 1;
}

// 0x004c1410: whether any display lacks a current profile (version 7 with
// an identical saved identifier).
int PCGame::IsAnyProfileStale() {
    for (int i = 0; i < g_DisplayCount; i++) {
        char name[256];
        DDDeviceIdentifier2 saved;
        unsigned long size = sizeof(saved);
        sprintf(name, "DriverInfo\\%s\\ProfileVersion", g_Displays[i]->driverGuidText);
        if (GetRegistryInt(name, 0) != 7)
            return 1;
        sprintf(name, "DriverInfo\\%s\\DeviceIdentifier", g_Displays[i]->driverGuidText);
        if (!GetRegistryBinary(name, &saved, &size) || size != sizeof(saved) ||
            strcmp(g_Displays[i]->deviceIdentifier.driver, saved.driver) ||
            strcmp(g_Displays[i]->deviceIdentifier.description, saved.description) ||
            memcmp(g_Displays[i]->deviceIdentifier.driverVersion, saved.driverVersion,
                   sizeof(saved.driverVersion)) ||
            g_Displays[i]->deviceIdentifier.vendorId != saved.vendorId ||
            g_Displays[i]->deviceIdentifier.deviceId != saved.deviceId ||
            g_Displays[i]->deviceIdentifier.subSysId != saved.subSysId ||
            g_Displays[i]->deviceIdentifier.revision != saved.revision ||
            memcmp(g_Displays[i]->deviceIdentifier.deviceGuid, saved.deviceGuid,
                   sizeof(saved.deviceGuid)) ||
            g_Displays[i]->deviceIdentifier.whqlLevel != saved.whqlLevel)
            return 1;
    }
    return 0;
}

// 0x004c1610: records the display's identifier under "DriverInfo\\<name>"
// and marks it profiled (version 7).
int PCGame::SaveDisplayProfile(PCVideoCard* display) {
    char name[256];
    sprintf(name, "DriverInfo\\%s\\DeviceIdentifier", display->driverGuidText);
    SetRegistryBinary(name, &display->deviceIdentifier, sizeof(display->deviceIdentifier));
    sprintf(name, "DriverInfo\\%s\\ProfiledCard", display->driverGuidText);
    SetRegistryFlag(name, 0);
    sprintf(name, "DriverInfo\\%s\\ProfileVersion", display->driverGuidText);
    SetRegistryInt(name, 7);
    return 1;
}

// 0x004c16b0
int PCGame::ProfileEveryDisplay() {
    for (int i = 0; i < g_DisplayCount; i++)
        SaveDisplayProfile(g_Displays[i]);
    return 1;
}

// 0x004c16f0: loads the display's saved profile. Fails (0) unless the saved
// mode list matches the display's; marks the display disabled (+0xb74 bit 1)
// when the profile says so. The retail function returns without freeing the
// saved modes on the two disabled paths.
int PCGame::LoadDisplayProfile(PCVideoCard* display) {
    char name[256];
    sprintf(name, "DriverInfo\\%s\\TextureCacheLimit", display->driverGuidText);
    display->textureCacheLimit = GetRegistryInt(name, 0);
    if (display->textureCacheLimit <= 0)
        display->textureCacheLimit = 0x7fffffff;
    sprintf(name, "DriverInfo\\%s\\TotalVideoMemory", display->driverGuidText);
    display->totalVideoMemory = GetRegistryInt(name, 0);
    sprintf(name, "DriverInfo\\%s\\NumberOfModes", display->driverGuidText);
    int count = GetRegistryInt(name, 0);
    if (count != display->displayModeCount)
        return 0;
    unsigned long size = count * sizeof(DisplayMode);
    sprintf(name, "DriverInfo\\%s\\Modes", display->driverGuidText);
    DisplayMode* saved = (DisplayMode*)DebugMalloc(size, __FILE__, 1726);
    if (!saved)
        return 0;
    GetRegistryBinary(name, saved, &size);
    int i;
    for (i = 0; i < count; i++) {
        if (display->displayModes[i].width != saved[i].width ||
            display->displayModes[i].height != saved[i].height ||
            display->displayModes[i].bitDepth != saved[i].bitDepth ||
            display->displayModes[i].refreshRate != saved[i].refreshRate)
            break;
    }
    if (i != count) {
        DebugFree(saved, __FILE__, 1844);
        return 0;
    }
    // The copy loop counts the remaining modes down: an ascending index
    // swaps the base and index registers of its four stores.
    int remaining;
    for (remaining = count; remaining > 0; remaining--) {
        int index = count - remaining;
        display->displayModes[index].hardwareUsable = saved[index].hardwareUsable;
        display->displayModes[index].bladeUsable = saved[index].bladeUsable;
        display->displayModes[index].textureMemory = saved[index].textureMemory;
        display->displayModes[index].nonLocalTextureMemory = saved[index].nonLocalTextureMemory;
    }
    sprintf(name, "DriverInfo\\%s\\PartialTextureBlt", display->driverGuidText);
    display->partialTextureUploadResult = GetRegistryInt(name, 0);
    sprintf(name, "DriverInfo\\%s\\Use8BitTextures", display->driverGuidText);
    display->use8BitTextures = GetRegistryFlag(name, 1);
    sprintf(name, "DriverInfo\\%s\\IsAGP", display->driverGuidText);
    display->isAGP = GetRegistryFlag(name, 0);
    if (fullScreen)
        sprintf(name, "DriverInfo\\%s\\DisabledFullScreen", display->driverGuidText);
    else
        sprintf(name, "DriverInfo\\%s\\DisabledWindowed", display->driverGuidText);
    if (GetRegistryFlag(name, 0)) {
        display->keepAllDisplayModes = 1;
        return 1;
    }
    sprintf(name, "DriverInfo\\%s\\DisabledHardware", display->driverGuidText);
    if (GetRegistryFlag(name, 0)) {
        display->keepAllDisplayModes = 1;
        return 1;
    }
    DebugFree(saved, __FILE__, 1841);
    return 1;
}

// 0x004c1a00: deletes every display's cached data under DriverInfo (the
// mode lists, "PartialTextureBlt" and the 32 "BltSpeed" entries), then the
// display keys themselves.
int PCGame::DeleteDisplayProfiles() {
    char path[256];
    char display[256];
    char name[16];
    void* driverInfo;
    void* key;
    unsigned long count = 0;
    strcpy(path, registryKey);
    strcat(path, "\\DriverInfo");
    if (RegOpenKeyExA(HKEY_LOCAL_MACHINE, path, 0, KEY_ALL_ACCESS, &driverInfo) != 0)
        return 1;
    if (RegQueryInfoKeyA(driverInfo, 0, 0, 0, &count, 0, 0, 0, 0, 0, 0, 0) != 0)
        return 1;
    while (count) {
        if (RegEnumKeyA(driverInfo, count - 1, display, sizeof(display)) != 0)
            break;
        count--;
        strcpy(path, registryKey);
        strcat(path, "\\DriverInfo\\");
        strcat(path, display);
        if (RegOpenKeyExA(HKEY_LOCAL_MACHINE, path, 0, KEY_ALL_ACCESS, &key) == 0) {
            RegDeleteKeyA(key, "NumberOfModes");
            RegDeleteKeyA(key, "Modes");
            RegDeleteKeyA(key, "PartialTextureBlt");
            for (int i = 0; i < 32; i++) {
                sprintf(name, "BltSpeed%d", i);
                RegDeleteKeyA(key, name);
            }
            RegCloseKey(key);
        }
        RegDeleteKeyA(driverInfo, display);
    }
    RegCloseKey(driverInfo);
    return 1;
}

// 0x004c1c20: a DWORD setting.
int PCGame::GetRegistryInt(const char* name, int defaultValue) {
    unsigned long size = sizeof(int);
    char path[256];
    UNKNOWN_SETTING_PATH(path, name)
    void* key;
    unsigned long type;
    int value;
    if (RegOpenKeyExA(HKEY_LOCAL_MACHINE, path, 0, KEY_READ, &key) != 0 ||
        RegQueryValueExA(key, name, 0, &type, (unsigned char*)&value, &size) != 0 ||
        type != REG_DWORD)
        value = defaultValue;
    RegCloseKey(key);
    return value;
}

// 0x004c1d50: a float setting, stored as a DWORD.
float PCGame::GetRegistryFloat(const char* name, float defaultValue) {
    unsigned long size = sizeof(float);
    char path[256];
    UNKNOWN_SETTING_PATH(path, name)
    void* key;
    unsigned long type;
    float value;
    if (RegOpenKeyExA(HKEY_LOCAL_MACHINE, path, 0, KEY_READ, &key) != 0 ||
        RegQueryValueExA(key, name, 0, &type, (unsigned char*)&value, &size) != 0 ||
        type != REG_DWORD)
        value = defaultValue;
    RegCloseKey(key);
    return value;
}

// 0x004c1e80: a boolean setting.
int PCGame::GetRegistryFlag(const char* name, int defaultValue) {
    unsigned long size = sizeof(int);
    char path[256];
    UNKNOWN_SETTING_PATH(path, name)
    void* key;
    unsigned long type;
    int value;
    if (RegOpenKeyExA(HKEY_LOCAL_MACHINE, path, 0, KEY_READ, &key) == 0 &&
        RegQueryValueExA(key, name, 0, &type, (unsigned char*)&value, &size) == 0 &&
        type == REG_DWORD)
        value = value != 0;
    else
        value = defaultValue;
    RegCloseKey(key);
    return value;
}

// 0x004c1fc0: a string setting; copies the default when it is missing.
int PCGame::GetRegistryString(const char* name, const char* defaultValue, char* buffer,
                              unsigned long* size) {
    char path[256];
    UNKNOWN_SETTING_PATH(path, name)
    void* key;
    unsigned long type;
    int result;
    if (RegOpenKeyExA(HKEY_LOCAL_MACHINE, path, 0, KEY_READ, &key) == 0 &&
        RegQueryValueExA(key, name, 0, &type, (unsigned char*)buffer, size) == 0 &&
        type == REG_SZ) {
        result = 1;
    } else {
        strcpy(buffer, defaultValue);
        result = 0;
    }
    RegCloseKey(key);
    return result;
}

// 0x004c2110: a binary setting.
int PCGame::GetRegistryBinary(const char* name, void* data, unsigned long* size) {
    char path[256];
    UNKNOWN_SETTING_PATH(path, name)
    void* key;
    unsigned long type;
    int result;
    if (RegOpenKeyExA(HKEY_LOCAL_MACHINE, path, 0, KEY_READ, &key) == 0 &&
        RegQueryValueExA(key, name, 0, &type, (unsigned char*)data, size) == 0 &&
        type == REG_BINARY)
        result = 1;
    else
        result = 0;
    RegCloseKey(key);
    return result;
}

// 0x004c2240 (slots 25-27 fold to this body): writes a DWORD setting.
int PCGame::SetRegistryInt(const char* name, int value) {
    int result = 1;
    char path[256];
    UNKNOWN_SETTING_PATH(path, name)
    void* key;
    unsigned long disposition;
    if (RegCreateKeyExA(HKEY_LOCAL_MACHINE, path, 0, "", 0, KEY_ALL_ACCESS, 0,
                        &key, &disposition) != 0 ||
        RegSetValueExA(key, name, 0, REG_DWORD, (const unsigned char*)&value,
                       sizeof(value)) != 0)
        result = 0;
    RegCloseKey(key);
    return result;
}

int PCGame::SetRegistryFloat(const char* name, int value) {
    int result = 1;
    char path[256];
    UNKNOWN_SETTING_PATH(path, name)
    void* key;
    unsigned long disposition;
    if (RegCreateKeyExA(HKEY_LOCAL_MACHINE, path, 0, "", 0, KEY_ALL_ACCESS, 0,
                        &key, &disposition) != 0 ||
        RegSetValueExA(key, name, 0, REG_DWORD, (const unsigned char*)&value,
                       sizeof(value)) != 0)
        result = 0;
    RegCloseKey(key);
    return result;
}

int PCGame::SetRegistryFlag(const char* name, int value) {
    int result = 1;
    char path[256];
    UNKNOWN_SETTING_PATH(path, name)
    void* key;
    unsigned long disposition;
    if (RegCreateKeyExA(HKEY_LOCAL_MACHINE, path, 0, "", 0, KEY_ALL_ACCESS, 0,
                        &key, &disposition) != 0 ||
        RegSetValueExA(key, name, 0, REG_DWORD, (const unsigned char*)&value,
                       sizeof(value)) != 0)
        result = 0;
    RegCloseKey(key);
    return result;
}

// 0x004c2370: writes a string setting.
int PCGame::SetRegistryString(const char* name, const char* value) {
    int result = 1;
    char path[256];
    UNKNOWN_SETTING_PATH(path, name)
    void* key;
    unsigned long disposition;
    if (RegCreateKeyExA(HKEY_LOCAL_MACHINE, path, 0, "", 0, KEY_ALL_ACCESS, 0,
                        &key, &disposition) != 0 ||
        RegSetValueExA(key, name, 0, REG_SZ, (const unsigned char*)value,
                       strlen(value) + 1) != 0)
        result = 0;
    RegCloseKey(key);
    return result;
}

// 0x004c24b0: writes a binary setting.
int PCGame::SetRegistryBinary(const char* name, const void* data, unsigned long size) {
    int result = 1;
    char path[256];
    UNKNOWN_SETTING_PATH(path, name)
    void* key;
    unsigned long disposition;
    if (RegCreateKeyExA(HKEY_LOCAL_MACHINE, path, 0, "", 0, KEY_ALL_ACCESS, 0,
                        &key, &disposition) != 0 ||
        RegSetValueExA(key, name, 0, REG_BINARY, (const unsigned char*)data, size) != 0)
        result = 0;
    RegCloseKey(key);
    return result;
}
