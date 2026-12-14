// PCVideoCard.cpp
//
// The DirectDraw display: enumerating the devices and their modes, setting the
// cooperative level and the display mode, building the surfaces, presenting
// frames and probing what the driver really supports.
#include <windows.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "PCVideoCard.h"

#include "DebugAlloc.h"
#include "D3DConstants.h"
#include "PCRenderTarget.h"
#include "PCTextureMap.h"
#include "TextureMap.h"
#include "Tgafile.h"
#include "TrackGame.h"

// The unit defines the GUIDs: the blade renderer's device, every GUID the
// SDK headers name (SdkGuids.h), then the Zone score object's and the
// network tags.
#define INITGUID

// The blade renderer's device.
extern const Guid g_BladeDeviceGuid = {
    0x706e9520, 0x6db1, 0x11d2, {0xb9, 0x01, 0x00, 0x10, 0x4b, 0x36, 0xae, 0x4b}
};

#include "SdkGuids.h"

// Interface requested when creating the Zone score object.
extern const GUID g_ZoneScoreInterfaceGuid = {
    0x3faf0afd, 0xb48b, 0x11d2, {0x8a, 0x51, 0x00, 0xc0, 0x4f, 0x8e, 0xf4, 0xe9}
};
// The Zone score header's GUID between the two; nothing names it.
extern const GUID UnknownZoneScoreGuid = {
    0x3faf0af1, 0xb48b, 0x11d2, {0x8a, 0x51, 0x00, 0xc0, 0x4f, 0x8e, 0xf4, 0xe9}
};
// Class requested by the same CoCreateInstance call.
extern const GUID g_ZoneScoreClassGuid = {
    0x3faf0afe, 0xb48b, 0x11d2, {0x8a, 0x51, 0x00, 0xc0, 0x4f, 0x8e, 0xf4, 0xe9}
};
// Player tag sent with both lobby property queries.
extern const GUID g_LobbyQueryPlayerGuid = {
    0x184dbbc1, 0xff39, 0x11cf, {0xb1, 0x12, 0x00, 0xa0, 0xc9, 0x0a, 0xea, 0xb6}
};
// Application tag used by DirectPlay and Zone score reporting.
extern const GUID g_NetApplicationGuid = {
    0x184dbbc2, 0xff39, 0x11cf, {0xb1, 0x12, 0x00, 0xa0, 0xc9, 0x0a, 0xea, 0xb6}
};
// Property tag requested by GetLobbyPreset.
extern const GUID g_LobbyPresetPropertyGuid = {
    0xb31465e4, 0xaa74, 0x4c4e, {0xae, 0xba, 0x42, 0x1b, 0xc8, 0x38, 0xfb, 0x06}
};
// Property tag requested by GetLobbyRank.
extern const GUID g_LobbyRankPropertyGuid = {
    0xdf629fe8, 0x5a83, 0x455b, {0x81, 0x2d, 0x0d, 0xbb, 0xfa, 0xf1, 0xad, 0x11}
};

// The gamma ramp CreateFlipChain sets when useGammaRamp is on: 16-bit values
// per channel, not a linear ramp.
unsigned short g_GammaRamp[3][256] = {
    { // Red
        0x0000, 0x0000, 0x0000, 0x0000, 0x0000, 0x0000, 0x0000, 0x0000, 0x0000, 0x0000, 0x0000, 0x0000, 0x0000, 0x0000, 0x0000, 0x0000,
        0x0000, 0x0000, 0x0000, 0x0000, 0x0000, 0x0000, 0x0000, 0x0000, 0x0000, 0x0000, 0x0000, 0x0000, 0x0000, 0x0000, 0x0000, 0x0000,
        0x0000, 0x0000, 0x0000, 0x0000, 0x0000, 0x0000, 0x0000, 0x0000, 0x0000, 0x0000, 0x0000, 0x0000, 0x0000, 0x0000, 0x0000, 0x0100,
        0x0100, 0x0100, 0x0100, 0x0100, 0x0100, 0x0100, 0x0100, 0x0100, 0x0200, 0x0200, 0x0200, 0x0200, 0x0200, 0x0200, 0x0300, 0x0300,
        0x0300, 0x0300, 0x0400, 0x0400, 0x0400, 0x0400, 0x0500, 0x0500, 0x0500, 0x0500, 0x0600, 0x0600, 0x0600, 0x0700, 0x0700, 0x0700,
        0x0800, 0x0800, 0x0900, 0x0900, 0x0900, 0x0a00, 0x0a00, 0x0b00, 0x0b00, 0x0c00, 0x0c00, 0x0d00, 0x0d00, 0x0e00, 0x0e00, 0x0f00,
        0x0f00, 0x1000, 0x1000, 0x1100, 0x1100, 0x1200, 0x1200, 0x1300, 0x1400, 0x1400, 0x1500, 0x1600, 0x1600, 0x1700, 0x1800, 0x1800,
        0x1900, 0x1a00, 0x1a00, 0x1b00, 0x1c00, 0x1d00, 0x1d00, 0x1e00, 0x1f00, 0x2000, 0x2100, 0x2100, 0x2200, 0x2300, 0x2400, 0x2500,
        0x2600, 0x2700, 0x2800, 0x2900, 0x2900, 0x2a00, 0x2b00, 0x2c00, 0x2d00, 0x2e00, 0x2f00, 0x3000, 0x3100, 0x3200, 0x3300, 0x3500,
        0x3600, 0x3700, 0x3800, 0x3900, 0x3a00, 0x3b00, 0x3c00, 0x3e00, 0x3f00, 0x4000, 0x4100, 0x4200, 0x4400, 0x4500, 0x4600, 0x4700,
        0x4900, 0x4a00, 0x4b00, 0x4c00, 0x4e00, 0x4f00, 0x5000, 0x5200, 0x5300, 0x5500, 0x5600, 0x5700, 0x5900, 0x5a00, 0x5c00, 0x5d00,
        0x5f00, 0x6000, 0x6200, 0x6300, 0x6500, 0x6600, 0x6800, 0x6900, 0x6b00, 0x6d00, 0x6e00, 0x7000, 0x7200, 0x7300, 0x7500, 0x7700,
        0x7800, 0x7a00, 0x7c00, 0x7d00, 0x7f00, 0x8100, 0x8300, 0x8500, 0x8600, 0x8800, 0x8a00, 0x8c00, 0x8e00, 0x9000, 0x9100, 0x9300,
        0x9500, 0x9700, 0x9900, 0x9b00, 0x9d00, 0x9f00, 0xa100, 0xa300, 0xa500, 0xa700, 0xa900, 0xab00, 0xad00, 0xaf00, 0xb100, 0xb400,
        0xb600, 0xb800, 0xba00, 0xbc00, 0xbe00, 0xc100, 0xc300, 0xc500, 0xc700, 0xca00, 0xcc00, 0xce00, 0xd000, 0xd300, 0xd500, 0xd700,
        0xda00, 0xdc00, 0xdf00, 0xe100, 0xe300, 0xe600, 0xe800, 0xeb00, 0xed00, 0xf000, 0xf200, 0xf500, 0xf700, 0xfa00, 0xfc00, 0xff00,
    },
    { // Green
        0x0000, 0x0000, 0x0000, 0x0000, 0x0000, 0x0000, 0x0000, 0x0000, 0x0000, 0x0000, 0x0000, 0x0000, 0x0000, 0x0000, 0x0000, 0x0000,
        0x0000, 0x0000, 0x0000, 0x0000, 0x0000, 0x0000, 0x0000, 0x0000, 0x0000, 0x0000, 0x0000, 0x0000, 0x0000, 0x0000, 0x0000, 0x0000,
        0x0000, 0x0000, 0x0000, 0x0000, 0x0000, 0x0000, 0x0100, 0x0100, 0x0100, 0x0100, 0x0100, 0x0100, 0x0100, 0x0100, 0x0100, 0x0200,
        0x0200, 0x0200, 0x0200, 0x0200, 0x0300, 0x0300, 0x0300, 0x0300, 0x0300, 0x0400, 0x0400, 0x0400, 0x0400, 0x0500, 0x0500, 0x0500,
        0x0500, 0x0600, 0x0600, 0x0600, 0x0700, 0x0700, 0x0700, 0x0800, 0x0800, 0x0900, 0x0900, 0x0900, 0x0a00, 0x0a00, 0x0b00, 0x0b00,
        0x0b00, 0x0c00, 0x0c00, 0x0d00, 0x0d00, 0x0e00, 0x0e00, 0x0f00, 0x0f00, 0x1000, 0x1000, 0x1100, 0x1100, 0x1200, 0x1300, 0x1300,
        0x1400, 0x1400, 0x1500, 0x1600, 0x1600, 0x1700, 0x1800, 0x1800, 0x1900, 0x1a00, 0x1a00, 0x1b00, 0x1c00, 0x1c00, 0x1d00, 0x1e00,
        0x1f00, 0x1f00, 0x2000, 0x2100, 0x2200, 0x2300, 0x2300, 0x2400, 0x2500, 0x2600, 0x2700, 0x2800, 0x2900, 0x2a00, 0x2a00, 0x2b00,
        0x2c00, 0x2d00, 0x2e00, 0x2f00, 0x3000, 0x3100, 0x3200, 0x3300, 0x3400, 0x3500, 0x3600, 0x3700, 0x3800, 0x3900, 0x3a00, 0x3b00,
        0x3d00, 0x3e00, 0x3f00, 0x4000, 0x4100, 0x4200, 0x4300, 0x4500, 0x4600, 0x4700, 0x4800, 0x4900, 0x4b00, 0x4c00, 0x4d00, 0x4e00,
        0x5000, 0x5100, 0x5200, 0x5400, 0x5500, 0x5600, 0x5800, 0x5900, 0x5a00, 0x5c00, 0x5d00, 0x5f00, 0x6000, 0x6100, 0x6300, 0x6400,
        0x6600, 0x6700, 0x6900, 0x6a00, 0x6c00, 0x6d00, 0x6f00, 0x7000, 0x7200, 0x7300, 0x7500, 0x7700, 0x7800, 0x7a00, 0x7b00, 0x7d00,
        0x7f00, 0x8000, 0x8200, 0x8400, 0x8500, 0x8700, 0x8900, 0x8b00, 0x8c00, 0x8e00, 0x9000, 0x9200, 0x9300, 0x9500, 0x9700, 0x9900,
        0x9b00, 0x9d00, 0x9e00, 0xa000, 0xa200, 0xa400, 0xa600, 0xa800, 0xaa00, 0xac00, 0xae00, 0xb000, 0xb200, 0xb400, 0xb600, 0xb800,
        0xba00, 0xbc00, 0xbe00, 0xc000, 0xc200, 0xc400, 0xc600, 0xc800, 0xcb00, 0xcd00, 0xcf00, 0xd100, 0xd300, 0xd500, 0xd800, 0xda00,
        0xdc00, 0xde00, 0xe100, 0xe300, 0xe500, 0xe700, 0xea00, 0xec00, 0xee00, 0xf100, 0xf300, 0xf500, 0xf800, 0xfa00, 0xfd00, 0xff00,
    },
    { // Blue
        0x0000, 0x0000, 0x0000, 0x0000, 0x0000, 0x0000, 0x0000, 0x0000, 0x0000, 0x0000, 0x0000, 0x0000, 0x0000, 0x0000, 0x0000, 0x0000,
        0x0000, 0x0000, 0x0000, 0x0000, 0x0000, 0x0000, 0x0000, 0x0000, 0x0000, 0x0000, 0x0000, 0x0000, 0x0000, 0x0000, 0x0000, 0x0000,
        0x0000, 0x0000, 0x0000, 0x0000, 0x0000, 0x0000, 0x0000, 0x0000, 0x0000, 0x0000, 0x0000, 0x0000, 0x0100, 0x0100, 0x0100, 0x0100,
        0x0100, 0x0100, 0x0100, 0x0100, 0x0200, 0x0200, 0x0200, 0x0200, 0x0200, 0x0300, 0x0300, 0x0300, 0x0300, 0x0300, 0x0400, 0x0400,
        0x0400, 0x0500, 0x0500, 0x0500, 0x0500, 0x0600, 0x0600, 0x0600, 0x0700, 0x0700, 0x0800, 0x0800, 0x0800, 0x0900, 0x0900, 0x0a00,
        0x0a00, 0x0a00, 0x0b00, 0x0b00, 0x0c00, 0x0c00, 0x0d00, 0x0d00, 0x0e00, 0x0e00, 0x0f00, 0x1000, 0x1000, 0x1100, 0x1100, 0x1200,
        0x1200, 0x1300, 0x1400, 0x1400, 0x1500, 0x1600, 0x1600, 0x1700, 0x1800, 0x1800, 0x1900, 0x1a00, 0x1a00, 0x1b00, 0x1c00, 0x1d00,
        0x1d00, 0x1e00, 0x1f00, 0x2000, 0x2100, 0x2100, 0x2200, 0x2300, 0x2400, 0x2500, 0x2600, 0x2700, 0x2800, 0x2800, 0x2900, 0x2a00,
        0x2b00, 0x2c00, 0x2d00, 0x2e00, 0x2f00, 0x3000, 0x3100, 0x3200, 0x3300, 0x3400, 0x3500, 0x3600, 0x3700, 0x3900, 0x3a00, 0x3b00,
        0x3c00, 0x3d00, 0x3e00, 0x3f00, 0x4000, 0x4200, 0x4300, 0x4400, 0x4500, 0x4600, 0x4800, 0x4900, 0x4a00, 0x4b00, 0x4d00, 0x4e00,
        0x4f00, 0x5100, 0x5200, 0x5300, 0x5500, 0x5600, 0x5700, 0x5900, 0x5a00, 0x5c00, 0x5d00, 0x5e00, 0x6000, 0x6100, 0x6300, 0x6400,
        0x6600, 0x6700, 0x6900, 0x6a00, 0x6c00, 0x6d00, 0x6f00, 0x7000, 0x7200, 0x7300, 0x7500, 0x7700, 0x7800, 0x7a00, 0x7c00, 0x7d00,
        0x7f00, 0x8100, 0x8200, 0x8400, 0x8600, 0x8700, 0x8900, 0x8b00, 0x8d00, 0x8e00, 0x9000, 0x9200, 0x9400, 0x9600, 0x9700, 0x9900,
        0x9b00, 0x9d00, 0x9f00, 0xa100, 0xa300, 0xa400, 0xa600, 0xa800, 0xaa00, 0xac00, 0xae00, 0xb000, 0xb200, 0xb400, 0xb600, 0xb800,
        0xba00, 0xbc00, 0xbe00, 0xc000, 0xc200, 0xc400, 0xc700, 0xc900, 0xcb00, 0xcd00, 0xcf00, 0xd100, 0xd300, 0xd600, 0xd800, 0xda00,
        0xdc00, 0xde00, 0xe100, 0xe300, 0xe500, 0xe800, 0xea00, 0xec00, 0xee00, 0xf100, 0xf300, 0xf500, 0xf800, 0xfa00, 0xfd00, 0xff00,
    },
};

// DirectDrawEnumerateA callback; `context` points at the window.
static int __stdcall EnumDisplayCallback(Guid* guid, char* description, char* name,
    void* context)
{
    if (g_DisplayCount < 4) {
        PCVideoCard* display = new (__FILE__, 280) PCVideoCard;
        display = display->InitializeDisplay(guid, description, name, *(void**)context);
        g_Displays[g_DisplayCount] = display;
        if (display)
            g_DisplayCount++;
    }
    return 1;
}

// DirectDrawEnumerateExA callback (the monitor is not used).
static int __stdcall EnumDisplayExCallback(Guid* guid, char* description, char* name,
    void* context, void* monitor)
{
    if (g_DisplayCount < 4) {
        PCVideoCard* display = new (__FILE__, 307) PCVideoCard;
        display = display->InitializeDisplay(guid, description, name, *(void**)context);
        g_Displays[g_DisplayCount] = display;
        if (display)
            g_DisplayCount++;
    }
    return 1;
}

typedef long(__stdcall* DirectDrawEnumerateExFunction)(
    int(__stdcall* callback)(Guid*, char*, char*, void*, void*), void* context,
    unsigned long flags);

int EnumerateDisplays(void* window)
{
    HMODULE library = LoadLibraryA("ddraw.dll");
    if (!library)
        return 0;
    DirectDrawEnumerateExFunction enumerate = (DirectDrawEnumerateExFunction)GetProcAddress(library, "DirectDrawEnumerateExA");
    if (enumerate) {
        enumerate(EnumDisplayExCallback, &window,
                  DDENUM_ATTACHEDSECONDARYDEVICES | DDENUM_NONDISPLAYDEVICES);
        FreeLibrary(library);
        return g_DisplayCount;
    }
    DirectDrawEnumerateA(EnumDisplayCallback, &window);
    FreeLibrary(library);
    return g_DisplayCount;
}

// EnumDisplayModes callback; appends the mode, growing the
// table by 20 entries.
static long __stdcall EnumDisplayModeCallback(DDSurfaceDesc2* desc, void* context)
{
    PCVideoCard* display = (PCVideoCard*)context;
    if (display->displayModeCount >= display->displayModeCapacity - 1) {
        display->displayModeCapacity += 20;
        display->displayModes = (DisplayMode*)DebugRealloc(
            display->displayModes, display->displayModeCapacity * sizeof(DisplayMode), __FILE__, 381);
        if (!display->displayModes) {
            display->displayModeCount = 0;
            display->displayModeCapacity = 0;
        }
    }
    if (display->displayModeCount < display->displayModeCapacity) {
        display->displayModes[display->displayModeCount].width = desc->width;
        display->displayModes[display->displayModeCount].height = desc->height;
        display->displayModes[display->displayModeCount].bitDepth = desc->pixelFormat.bitCount;
        display->displayModes[display->displayModeCount].refreshRate = desc->refreshRate;
        display->displayModes[display->displayModeCount].hardwareUsable = 1;
        display->displayModes[display->displayModeCount].bladeUsable = 1;
        display->displayModes[display->displayModeCount].textureMemory = 0;
        display->displayModes[display->displayModeCount].nonLocalTextureMemory = 0;
        display->displayModes[display->displayModeCount].bufferCount = 2;
        display->displayModeCount++;
    }
    return 1;
}

PCVideoCard::PCVideoCard()
{
    memset(&driverGuid, 0, sizeof(driverGuid));
    memset(driverGuidText, 0, sizeof(driverGuidText));
    directDraw = NULL;
    direct3D = NULL;
    primarySurface = NULL;
    backBuffer = NULL;
    gammaControl = NULL;
    renderSurface = NULL;
    clipper = NULL;
    surfacePalette = NULL;
    partialTextureUploadResult = 0;
    cooperativeLevel = DDSCL_NORMAL;
    waitForFlip = 0;
    keepAllDisplayModes = 0;
    isPowerVR = 0;
    useGammaRamp = 0;
    useFlipChain = 0;
    isAGP = -1;
}

PCVideoCard* PCVideoCard::InitializeDisplay(Guid* guid, char* description, char* name,
    void* window)
{
    DDSCaps2 caps;
    unsigned long total;
    unsigned long free;
    DDSurfaceDesc2 desc;
    DDSurfaceDesc2 mode;
    char key[256];

    windowHandle = window;
    isPowerVR = LpGame->GetRegistryFlag("IsPowerVR", 0);
    if (DirectDrawCreateEx(guid, (void**)&directDraw, IID_IDirectDraw7, NULL))
        goto failed;
    if (directDraw->GetDeviceIdentifier(&deviceIdentifier, 0))
        goto failed;
    memset(&driverCapsSize, 0, 0x17c);
    driverCapsSize = 0x17c;
    memset(&emulationCapsSize, 0, 0x17c);
    emulationCapsSize = 0x17c;
    if (directDraw->GetCaps(&driverCapsSize, &emulationCapsSize))
        goto failed;
    if (driverCaps2 & 0x100000)
        useGammaRamp = 0;
    memset(&caps, 0, sizeof(caps));
    caps.caps = DDSCAPS_VIDEOMEMORY;
    directDraw->GetAvailableVidMem(&caps, &total, &free);
    displayModeCount = 0;
    if (directDraw->EnumDisplayModes(0, NULL, this, EnumDisplayModeCallback))
        goto failed;
    qsort(displayModes, displayModeCount, sizeof(DisplayMode), CompareDisplayModes);
    if (guid)
        driverGuid = *guid;
    sprintf(driverGuidText, "{%08lX-%04X-%04X-%02X%02X-%02X%02X%02X%02X%02X%02X}", driverGuid.data1,
            driverGuid.data2, driverGuid.data3, driverGuid.data4[0], driverGuid.data4[1],
            driverGuid.data4[2], driverGuid.data4[3], driverGuid.data4[4], driverGuid.data4[5],
            driverGuid.data4[6], driverGuid.data4[7]);
    sprintf(key, "DriverInfo\\%s\\WaitForFlip", driverGuidText);
    waitForFlip = LpGame->GetRegistryFlag(key, 0);
    strncpy(driverDescription, description, sizeof(driverDescription));
    strncpy(driverName, name, sizeof(driverName));
    videoMemoryBudget = driverVideoMemory;
    driverDescription[sizeof(driverDescription) - 1] = 0;
    driverName[sizeof(driverName) - 1] = 0;
    memset(&desc, 0, sizeof(desc));
    desc.size = sizeof(desc);
    if (directDraw->GetDisplayMode(&desc))
        goto failed;
    // The desktop's own surface comes off the video memory.
    videoMemoryBudget += desc.height * desc.width * desc.pixelFormat.bitCount >> 3;
    memset(&mode, 0, sizeof(mode));
    mode.size = sizeof(mode);
    if (directDraw->GetDisplayMode(&mode))
        goto failed;
    if (directDraw->QueryInterface(&IID_IDirect3D7, (void**)&direct3D))
        goto failed;
    return this;
failed:
    delete this;
    return NULL;
}

// Re-reads the driver and emulation caps.
void PCVideoCard::RefreshDriverCaps()
{
    memset(&driverCapsSize, 0, 0x17c);
    driverCapsSize = 0x17c;
    memset(&emulationCapsSize, 0, 0x17c);
    emulationCapsSize = 0x17c;
    directDraw->GetCaps(&driverCapsSize, &emulationCapsSize);
}

void PCVideoCard::ReleaseResources()
{
    ReleasePrimarySurface();
    if (renderSurface != backBuffer && renderSurface) {
        renderSurface->Release();
        renderSurface = NULL;
    }
    backBuffer = NULL;
    if (direct3D) {
        direct3D->Release();
        direct3D = NULL;
    }
    if (directDraw) {
        directDraw->Release();
        directDraw = NULL;
    }
    VideoCard::ReleaseResources();
}

// Waits for the primary's blits, then releases it and the
// gamma control.
void PCVideoCard::ReleasePrimarySurface()
{
    if (gammaControl) {
        gammaControl->Release();
        gammaControl = NULL;
    }
    if (primarySurface) {
        while (primarySurface->GetBltStatus(DDGBS_ISBLTDONE) == ((long)DDERR_WASSTILLDRAWING))
            Sleep(1);
        primarySurface->Release();
        primarySurface = NULL;
    }
    renderSurface = NULL;
    backBuffer = NULL;
}

int PCVideoCard::SetFullscreenCooperativeLevel()
{
    SetWindowLongA((HWND)windowHandle, GWL_STYLE,
                   GetWindowLongA((HWND)windowHandle, GWL_STYLE) & (WS_POPUP | WS_SYSMENU));
    ShowWindow((HWND)windowHandle, SW_SHOW);
    if (LpGame->imeLibrary)
        SaveImeStatus();
    if (directDraw->SetCooperativeLevel(windowHandle,
                                      DDSCL_FULLSCREEN | DDSCL_ALLOWREBOOT | DDSCL_EXCLUSIVE |
                                          DDSCL_FPUSETUP))
        return 0;
    cooperativeLevel = DDSCL_FULLSCREEN | DDSCL_ALLOWREBOOT | DDSCL_EXCLUSIVE | DDSCL_FPUSETUP;
    if (LpGame->imeLibrary)
        RestoreImeStatus();
    return 1;
}

// A window of the client size `width` x `height` at (x, y),
// kept inside the work area; hidden when the size is 0 x 0.
int PCVideoCard::SetWindowedCooperativeLevel(int x, int y, int width, int height)
{
    RECT rect;
    RECT workArea;

    if (LpGame->imeLibrary)
        SaveImeStatus();
    if (directDraw->SetCooperativeLevel(windowHandle, DDSCL_NORMAL | DDSCL_FPUSETUP))
        return 0;
    cooperativeLevel = DDSCL_NORMAL | DDSCL_FPUSETUP;
    SetWindowLongA((HWND)windowHandle, GWL_STYLE, GetWindowLongA((HWND)windowHandle, GWL_STYLE) &
                   ~(WS_POPUP | WS_CAPTION | WS_THICKFRAME | WS_MINIMIZEBOX) | WS_CAPTION | WS_THICKFRAME | WS_MINIMIZEBOX);
    SetRect(&rect, x, y, width, height);
    AdjustWindowRectEx(&rect, GetWindowLongA((HWND)windowHandle, GWL_STYLE), GetMenu((HWND)windowHandle) != NULL,
                       GetWindowLongA((HWND)windowHandle, GWL_EXSTYLE));
    OffsetRect(&rect, rect.left < 0 ? -rect.left : 0, rect.top < 0 ? -rect.top : 0);
    SystemParametersInfoA(SPI_GETWORKAREA, 0, &workArea, 0);
    OffsetRect(&rect, rect.left < workArea.left ? workArea.left - rect.left : 0,
               rect.top < workArea.top ? workArea.top - rect.top : 0);
    SetWindowPos((HWND)windowHandle, HWND_TOP, rect.left, rect.top, rect.right - rect.left,
                 rect.bottom - rect.top, SWP_NOZORDER);
    if (!width && !height)
        ShowWindow((HWND)windowHandle, SW_HIDE);
    if (LpGame->imeLibrary)
        RestoreImeStatus();
    return 1;
}

int PCVideoCard::SetDisplayMode(int width, int height, int bitDepth, int bufferCount, int refreshRate, int hardware,
                                   int c)
{
    if (cooperativeLevel & DDSCL_NORMAL)
        return CreateWindowedSurfaces(width, height, hardware);
    int mode = FindDisplayMode(width, height, bitDepth, bufferCount, refreshRate);
    if (mode == -1)
        return 0;
    return SetFullscreenDisplayMode(mode, hardware);
}

// Creates the full-screen flipping chain with `backBuffers`
// back buffers, clears and flips every buffer, then times ten flips.
int PCVideoCard::CreateFlipChain(int backBuffers)
{
    DDSCaps2 caps;
    RECT rect;
    DDSurfaceDesc2 desc;
    DDBltFx fx;

    memset(&desc, 0, sizeof(desc));
    desc.size = sizeof(desc);
    desc.flags = DDSD_CAPS | DDSD_BACKBUFFERCOUNT;
    desc.caps[0] = DDSCAPS_PRIMARYSURFACE | DDSCAPS_FLIP | DDSCAPS_COMPLEX |
                   DDSCAPS_3DDEVICE | DDSCAPS_VIDEOMEMORY;
    desc.backBufferCount = backBuffers;
    long result = directDraw->CreateSurface(&desc, &primarySurface, NULL);
    if (result == ((long)DDERR_OUTOFVIDEOMEMORY))
        goto failed;
    if (result)
        goto failed;
    memset(&caps, 0, sizeof(caps));
    caps.caps = DDSCAPS_BACKBUFFER;
    if (primarySurface->GetAttachedSurface(&caps, &backBuffer))
        goto failed;
    frameBufferCount = backBuffers + 1;
    primarySurface->QueryInterface(&IID_IDirectDrawGammaControl, (void**)&gammaControl);
    if (gammaControl && useGammaRamp) {
        if (gammaControl->SetGammaRamp(DDSGR_CALIBRATE, g_GammaRamp))
            goto failed;
    }
    memset(&fx, 0, sizeof(fx));
    fx.size = sizeof(fx);
    fx.fillColor = 0;
    rect.left = 0;
    rect.top = 0;
    rect.right = displayModes[currentDisplayMode].width;
    rect.bottom = displayModes[currentDisplayMode].height;
    int i;
    for (i = 0; i <= backBuffers; i++) {
        if (backBuffer->Blt(&rect, NULL, NULL, DDBLT_COLORFILL | DDBLT_WAIT, &fx))
            goto failed;
        if (primarySurface->Flip(NULL, DDFLIP_WAIT))
            goto failed;
    }
    lastFrameTime = 0x7fffffff;
    shortestFrameTime = 0x7fffffff;
    lastPresentTime = ReadClock();
    if (primarySurface->Flip(NULL, DDFLIP_WAIT))
        goto failed;
    for (i = 0; i < 10; i++) {
        if (primarySurface->Flip(NULL, DDFLIP_WAIT))
            goto failed;
        RecordFrameTime();
    }
    return 1;
failed:
    ReleasePrimarySurface();
    return 0;
}

// The primary surface (with `backBuffers` back buffers, if any)
// and a system-memory render surface of the current mode's size.
int PCVideoCard::CreateSystemRenderSurface(int backBuffers)
{
    DDSCaps2 caps;
    DDSurfaceDesc2 desc;

    memset(&desc, 0, sizeof(desc));
    desc.size = sizeof(desc);
    desc.flags = (backBuffers ? DDSD_BACKBUFFERCOUNT : 0) | DDSD_CAPS;
    desc.backBufferCount = backBuffers;
    desc.caps[0] = (backBuffers ? DDSCAPS_FLIP | DDSCAPS_COMPLEX : 0) |
                   DDSCAPS_PRIMARYSURFACE | DDSCAPS_VIDEOMEMORY;
    long result = directDraw->CreateSurface(&desc, &primarySurface, NULL);
    if (result == ((long)DDERR_OUTOFVIDEOMEMORY))
        goto failed;
    if (result)
        goto failed;
    if (!backBuffers) {
        backBuffer = NULL;
    } else {
        memset(&caps, 0, sizeof(caps));
        caps.caps = DDSCAPS_BACKBUFFER;
        if (primarySurface->GetAttachedSurface(&caps, &backBuffer))
            goto failed;
    }
    memset(&desc, 0, sizeof(desc));
    desc.size = sizeof(desc);
    desc.flags = DDSD_CAPS | DDSD_HEIGHT | DDSD_WIDTH;
    desc.width = displayModes[currentDisplayMode].width;
    desc.height = displayModes[currentDisplayMode].height;
    desc.caps[0] = DDSCAPS_3DDEVICE | DDSCAPS_SYSTEMMEMORY;
    if (directDraw->CreateSurface(&desc, &renderSurface, NULL) == 0) {
        frameBufferCount = 1;
        return 1;
    }
failed:
    return 0;
}

// Flips (full screen) or blits the render surface to the
// primary, and records the frame time.
int PCVideoCard::Present()
{
    RECT rect;
    IDirectDrawSurface7* source;
    unsigned int now;

    if (useFlipChain && !freezeFrameIndex) {
        ReadClock();
        lastFlipFailed = primarySurface->Flip(NULL, waitForFlip ? DDFLIP_WAIT : DDFLIP_DONOTWAIT) != 0;
        ReadClock();
        if (lastFlipFailed)
            return 1;
        RecordFrameTime();
        return 1;
    }
    if (cooperativeLevel & DDSCL_FULLSCREEN) {
        rect.left = 0;
        rect.top = 0;
        rect.right = displayModes[currentDisplayMode].width;
        rect.bottom = displayModes[currentDisplayMode].height;
        if (backBuffer && !freezeFrameIndex) {
            if (backBuffer->BltFast(0, 0, renderSurface, &rect, DDBLTFAST_WAIT))
                goto failed;
            lastFlipFailed = primarySurface->Flip(NULL, waitForFlip) != 0;
            RecordFrameTime();
            return 1;
        }
        source = renderSurface ? renderSurface : backBuffer;
        while (source->GetBltStatus(DDGBS_CANBLT) == ((long)DDERR_WASSTILLDRAWING))
            ;
        if (directDraw->WaitForVerticalBlank(DDWAITVB_BLOCKBEGIN, NULL))
            goto failed;
        RecordFrameTime();
        if (primarySurface->Blt(NULL, source, &rect, DDBLT_WAIT, NULL))
            goto failed;
        return 1;
    }
    source = renderSurface ? renderSurface : backBuffer;
    if (primarySurface->Blt(&LpGame->windowRect, source, NULL, DDBLT_WAIT, NULL))
        goto failed;
    now = ReadClock();
    lastFrameTime = now - lastPresentTime;
    lastPresentTime = now;
    return 1;
failed:
    return 0;
}

void PCVideoCard::RetryFlip(int value)
{
    if (value)
        primarySurface->Flip(NULL, DDFLIP_WAIT);
    else
        lastFlipFailed = primarySurface->Flip(NULL, waitForFlip ? DDFLIP_WAIT : DDFLIP_DONOTWAIT) != 0;
    if (!lastFlipFailed)
        RecordFrameTime();
}

// The surfaces for the current mode: a flip chain for hardware
// rendering, which needs the whole chain plus two 16-bit frames' worth of
// video memory, else the system-memory render surface.
//! nonmatching -> PCVIDEOCARD.md#pcvideocardcreatemodesurfaces
int PCVideoCard::CreateModeSurfaces(int hardware)
{
    int width = displayModes[currentDisplayMode].width;
    int height = displayModes[currentDisplayMode].height;
    int bitDepth = displayModes[currentDisplayMode].bitDepth;
    int buffers = displayModes[currentDisplayMode].bufferCount;
    if (hardware) {
        if (width * height * bitDepth / 8 * buffers > videoMemoryBudget - width * height * 2)
            return 0;
        if (CreateFlipChain(buffers - 1))
            return 1;
    } else if (CreateSystemRenderSurface(buffers - 1)) {
        return 1;
    }
    return 0;
}

// Whether a 128 x 128 texture of the target's format can be
// created (with a temporary 640 x 480 x 16 target when `target` is 0).
//! nonmatching -> PCVIDEOCARD.md#pcvideocardprobenonlocaltexturememory
int PCVideoCard::ProbeNonLocalTextureMemory(int* value, RenderTarget* target)
{
    RenderTarget* render = NULL;
    IDirectDrawSurface7* surface;
    DDSCaps2 caps;
    DDSurfaceDesc2 desc;
    int result;

    *value = 0;
    if (target) {
        render = target;
    } else {
        int i = 0;
        if (displayModeCount > 0) {
            do {
                if (displayModes[i].width == 640 && displayModes[i].height == 480 && displayModes[i].bitDepth == 16) {
                    if (SetFullscreenDisplayMode(i, 1)) {
                        render = (new (__FILE__, 1185) PCRenderTarget)
                                     ->InitializeRenderTarget(this, &IID_IDirect3DHALDevice, backBuffer, 1,
                                                             frameBufferCount);
                        if (!render)
                            goto failed;
                    }
                    break;
                }
                i++;
            } while (i < displayModeCount);
        }
    }
    memset(&desc, 0, sizeof(desc));
    desc.size = sizeof(desc);
    FillPixelFormat(render->surfacePixelFormat, &desc.pixelFormat);
    desc.width = 128;
    desc.height = 128;
    desc.flags = DDSD_CAPS | DDSD_HEIGHT | DDSD_WIDTH | DDSD_PIXELFORMAT;
    desc.caps[0] = DDSCAPS_NONLOCALVIDMEM | DDSCAPS_VIDEOMEMORY | DDSCAPS_TEXTURE;
    if (directDraw->CreateSurface(&desc, &surface, NULL) == 0) {
        if (surface->GetCaps(&caps)) {
            *value = 0;
            result = 0;
        } else if (caps.caps & DDSCAPS_NONLOCALVIDMEM) {
            result = 1;
        } else {
            *value = 0;
            result = 0;
        }
        surface->Release();
        if (!target && render)
            delete render;
        return result;
    }
    if (!target && render)
        delete render;
failed:
    *value = 0;
    return 0;
}

// Windowed surfaces: a primary clipped to the window and a
// `width` x `height` render surface, in video memory for `hardware`
// rendering and in system memory for the software renderer.
int PCVideoCard::CreateWindowedSurfaces(int width, int height, int hardware)
{
    DDSurfaceDesc2 desc;

    ReleasePrimarySurface();
    if (renderSurface) {
        renderSurface->Release();
        renderSurface = NULL;
    }
    if (clipper) {
        clipper->Release();
        clipper = NULL;
    }
    memset(&desc, 0, sizeof(desc));
    unsigned long memory = hardware ? DDSCAPS_VIDEOMEMORY : DDSCAPS_SYSTEMMEMORY;
    desc.size = sizeof(desc);
    desc.flags = DDSD_CAPS;
    desc.caps[0] = memory | DDSCAPS_PRIMARYSURFACE | DDSCAPS_3DDEVICE;               // primary, 3D device
    if (directDraw->CreateSurface(&desc, &primarySurface, NULL))
        goto failed;
    memset(&desc, 0, sizeof(desc));
    desc.size = sizeof(desc);
    desc.flags = DDSD_CAPS | DDSD_HEIGHT | DDSD_WIDTH;
    desc.width = width;
    desc.height = height;
    desc.caps[0] = memory | DDSCAPS_3DDEVICE;               // 3D device
    if (directDraw->CreateSurface(&desc, &backBuffer, NULL))
        goto failed;
    if (directDraw->CreateClipper(0, &clipper, NULL))
        goto failed;
    if (clipper->SetHWnd(0, windowHandle))
        goto failed;
    if (primarySurface->SetClipper(clipper))
        goto failed;
    currentDisplayMode = -1;
    useFlipChain = 0;
    return 1;
failed:
    return 0;
}

// Switches to display mode `mode` (retrying without the
// refresh rate) and creates its surfaces.
int PCVideoCard::SetFullscreenDisplayMode(int mode, int hardware)
{
    DDSurfaceDesc2 desc;

    if (mode < 0 || mode >= displayModeCount)
        return 0;
    int refreshRate = displayModes[mode].refreshRate;
    int bitDepth = displayModes[mode].bitDepth;
    int height = displayModes[mode].height;
    int width = displayModes[mode].width;
    ReleasePrimarySurface();
    if (directDraw->SetDisplayMode(width, height, bitDepth, refreshRate, 0) &&
        directDraw->SetDisplayMode(width, height, bitDepth, 0, 0))
        return 0;
    currentDisplayMode = mode;
    memset(&desc, 0, sizeof(desc));
    desc.size = sizeof(desc);
    if (directDraw->GetDisplayMode(&desc))
        return 0;
    if (!CreateModeSurfaces(hardware))
        return 0;
    useFlipChain = hardware;
    return 1;
}

int CopyRenderSurfaceToTexture(PCRenderTarget* target, TextureMap* texture)
{
    DDSurfaceDesc2 desc;
    long pitch;

    memset(&desc, 0, sizeof(desc));
    desc.size = sizeof(desc);
    if (target->renderSurface->Lock(NULL, &desc, DDLOCK_WAIT | DDLOCK_READONLY | DDLOCK_NOSYSLOCK, NULL))
        return 0;
    char* bits = (char*)texture->LockSurface(NULL, &pitch, DDLOCK_WAIT | DDLOCK_NOSYSLOCK);
    if (!bits) {
        target->renderSurface->Unlock(NULL);
        return 0;
    }
    int rows = texture->textureHeight;
    int rowSize = PixelFormatBytesPerPixel(texture->mapFormat) * texture->textureWidth;
    char* source = (char*)desc.surface;
    while (rows--) {
        memcpy(bits, source, rowSize);
        source += desc.pitch;
        bits += pitch;
    }
    target->renderSurface->Unlock(NULL);
    texture->UnlockSurface(NULL);
    return 1;
}

// Pre-transformed, lit vertex (the D3DTLVERTEX layout, FVF 0x1c4).
struct D3DTLVertex {
    float x;
    float y;
    float z;
    float rhw;
    unsigned long color;
    unsigned long specular;
    float u;
    float v;
};

// Viewport (the D3DVIEWPORT7 layout).
struct D3DViewport7 {
    unsigned long x;
    unsigned long y;
    unsigned long width;
    unsigned long height;
    float minZ;
    float maxZ;
};

// The "PartialTexBlt" test, kept in partialTextureUploadResult: uploads 64 x 64
// tiles of partblt.tga through a texture and compares the drawn result.
// 1: works; 0: wrong; -1: the full upload failed; -2: no image or texture;
// -3: no 640 x 480 x 16 target; -4: no texture surface.
//! nonmatching -> PCVIDEOCARD.md#pcvideocardprobepartialtextureuploads
int PCVideoCard::ProbePartialTextureUploads(RenderTarget* target)
{
    int result = 1;
    Win32Rect area;
    Win32Rect tile;
    PCTextureMap* image;
    PCTextureMap* expected;
    PCTextureMap* rendered;

    area.left = 0;
    area.top = 0;
    area.right = 256;
    area.bottom = 256;
    expected = NULL;
    rendered = NULL;
    TgaFile* file = LoadFile("partblt.tga", NULL, 0);
    RenderTarget* render = NULL;
    if (target)
        render = target;
    else {
        for (int i = 0; i < displayModeCount; i++) {
            if (displayModes[i].width == 640 && displayModes[i].height == 480 && displayModes[i].bitDepth == 16) {
                if (!SetFullscreenDisplayMode(i, 1)) {
                    result = -3;
                } else {
                    render = (new (__FILE__, 2053) PCRenderTarget)
                                 ->InitializeRenderTarget(this, &IID_IDirect3DHALDevice, backBuffer, 1, frameBufferCount);
                    if (render) {
                        result = 1;
                        LpGame->renderTarget = render;
                        LpGame->display = this;
                        break;
                    }
                    result = -3;
                }
            }
        }
    }
    if (render) {
        if (file) {
            image = new (__FILE__, 2078) PCTextureMap(NULL, 0);
            if (!image->CreateSurface(file->bits, file->width, file->height, file->width, file->width,
                                      file->bitsPerPixel == 16 ? 555 : 888, render->surfacePixelFormat, NULL, 0,
                                      render->targetDisplay->surfacePalette, 0, 0, 2, 1, NULL, 0x80, 0xff00ff)) {
                FreeFile(file);
                result = -2;
            } else {
                expected = new (__FILE__, 2097) PCTextureMap(NULL, 0);
                expected->CreateSurface(NULL, file->width, file->height, file->width, file->width,
                                        render->surfacePixelFormat, render->surfacePixelFormat, NULL, 0,
                                        render->targetDisplay->surfacePalette, 0, 0, 2, 1, NULL, 0x80, 0xff00ff);
                rendered = new (__FILE__, 2110) PCTextureMap(NULL, 0);
                rendered->CreateSurface(NULL, file->width, file->height, file->width, file->width,
                                        render->surfacePixelFormat, render->surfacePixelFormat, NULL, 0,
                                        render->targetDisplay->surfacePalette, 0, 0, 2, 1, NULL, 0x80, 0xff00ff);
                if (!rendered->CreateTextureSurface(1, 0, 1)) {
                    FreeFile(file);
                    result = -4;
                } else {
                    FreeFile(file);
                    if (TestPartialTextureUpload((PCRenderTarget*)render, &area, image, expected, rendered, this, 1) != 1) {
                        result = -1;
                    } else {
                        for (int y = 0; result == 1 && y < 256; y += 64) {
                            tile.top = y;
                            tile.bottom = y + 64;
                            for (int x = 0; result == 1 && x < 256; x += 64) {
                                tile.left = x;
                                tile.right = x + 64;
                                if (!TestPartialTextureUpload((PCRenderTarget*)render, &tile, image, expected, rendered,
                                                           this, 1))
                                    result = 0;
                            }
                        }
                    }
                }
            }
            if (image)
                image->Release();
            if (rendered)
                rendered->Release();
            if (expected)
                expected->Release();
        } else
            result = -2;
    }
    if (!target && render) {
        delete render;
        LpGame->renderTarget = NULL;
        LpGame->display = NULL;
    }
    partialTextureUploadResult = result;
    return result;
}

// One partial-upload test: clears `rendered` and `expected`,
// uploads `area` of `image` into `rendered`'s texture and blits
// the same area into `expected`, draws `rendered` full screen and reads
// the frame back into it, then compares. 0: different, 1: same, 2: a
// device call failed, 3: a lock failed.
int TestPartialTextureUpload(PCRenderTarget* target, Win32Rect* area, PCTextureMap* image,
    PCTextureMap* expected, PCTextureMap* rendered, PCVideoCard* display,
    int present)
{
    D3DViewport7 viewport;
    Win32Rect clear;
    D3DTLVertex vertices[4];
    DDBltFx fx;

    memset(&fx, 0, sizeof(fx));
    fx.size = sizeof(fx);
    fx.fillColor = 0;
    rendered->systemSurface->Blt(NULL, NULL, NULL, DDBLT_COLORFILL, &fx);
    rendered->Upload(NULL, 1);
    expected->systemSurface->Blt(NULL, NULL, NULL, DDBLT_COLORFILL, &fx);
    rendered->systemSurface->Blt(NULL, image->systemSurface, NULL, DDBLT_WAIT, NULL);
    rendered->Upload(area, 1);
    expected->systemSurface->Blt(area, image->systemSurface, area, DDBLT_WAIT, NULL);
    rendered->systemSurface->Blt(NULL, NULL, NULL, DDBLT_COLORFILL, &fx);
    target->renderSurface->Blt(NULL, NULL, NULL, DDBLT_COLORFILL, &fx);

    memset(vertices, 0, sizeof(vertices));
    vertices[0].x = 0.0f;
    vertices[0].y = 0.0f;
    vertices[0].u = 0.0f;
    vertices[0].v = 0.0f;
    vertices[0].z = 0.1f;
    vertices[0].rhw = 1.0f;
    vertices[0].color = 0xffffffff;
    vertices[1].x = (float)rendered->textureWidth;
    vertices[1].y = 0.0f;
    vertices[1].z = 0.1f;
    vertices[1].rhw = 1.0f;
    vertices[1].color = 0xffffffff;
    vertices[1].u = 1.0f;
    vertices[1].v = 0.0f;
    vertices[2].x = (float)rendered->textureWidth;
    vertices[2].y = (float)rendered->textureWidth;
    vertices[2].z = 0.1f;
    vertices[2].rhw = 1.0f;
    vertices[2].color = 0xffffffff;
    vertices[2].u = 1.0f;
    vertices[2].v = 1.0f;
    vertices[3].x = 0.0f;
    vertices[3].y = (float)rendered->textureWidth;
    vertices[3].z = 0.1f;
    vertices[3].rhw = 1.0f;
    vertices[3].color = 0xffffffff;
    vertices[3].u = 0.0f;
    vertices[3].v = 1.0f;
    viewport.x = 0;
    viewport.y = 0;
    viewport.width = target->targetWidth;
    viewport.height = target->targetHeight;
    viewport.minZ = 0.0f;
    viewport.maxZ = 1.0f;
    int failed = target->SetViewport(&viewport) != 1;
    if (!failed) {
        failed = target->BeginScene() != 1;
        clear.left = 0;
        clear.right = viewport.x + viewport.width;
        clear.top = 0;
        clear.bottom = viewport.y + viewport.height;
        failed |= target->device->Clear(1, &clear, D3DCLEAR_ZBUFFER, 0, target->zClearValue, 0) != 0; // Clear z
        LpGame->SetRenderStates();
        rendered->Bind();
        target->SetRenderState(D3DRENDERSTATE_ALPHABLENDENABLE, 0, 0);
        target->SetRenderState(D3DRENDERSTATE_COLORKEYENABLE, 0, 0);
        target->SetRenderState(D3DRENDERSTATE_ALPHATESTENABLE, 0, 0);
        target->SetRenderState(D3DRENDERSTATE_ZWRITEENABLE, 0, 0);
        target->SetRenderState(D3DRENDERSTATE_ZENABLE, 0, 0);
        target->SetTextureStageState(0, D3DTSS_MIPFILTER, D3DTFP_NONE);
        target->SetTextureStageState(0, D3DTSS_MAGFILTER, D3DTFG_POINT);
        target->SetTextureStageState(0, D3DTSS_MINFILTER, D3DTFN_POINT);
        target->SetTextureStageState(0, D3DTSS_COLOROP, D3DTOP_SELECTARG1);
        target->SetTextureStageState(0, D3DTSS_COLORARG1, D3DTA_TEXTURE);
        target->SetTextureStageState(0, D3DTSS_ALPHAOP, D3DTOP_DISABLE);
        failed |= target->DrawPrimitive(D3DPT_TRIANGLEFAN, D3DFVF_TLVERTEX,
                                              vertices, 4, 0) != 1;
        target->EndScene();
    }
    failed |= CopyRenderSurfaceToTexture(target, rendered) != 1;
    if (present)
        display->RetryFlip(1);
    if (failed)
        return 2;
    float difference = MeanTextureChannelDifference(rendered, expected);
    if (difference < 0.0f)
        return 3;
    if (difference > 0.05f)
        return 0;
    return 1;
}

// Expands 16-bit 5:5:5 and 5:6:5 pixels to 0xRRGGBB (low bits zero).
#define EXPAND_555(c) (((((c) & 0x7c00) << 3 | ((c) & 0x3e0)) << 3 | ((c) & 0x1f)) << 3)
#define EXPAND_565(c) (((((c) & 0xf800) << 3 | ((c) & 0x7e0)) << 2 | ((c) & 0x1f)) << 3)

// The mean absolute channel difference (1/256 units) of two
// 16-bit textures of `first`'s size, or -1 when one cannot be locked.
//! nonmatching -> PCVIDEOCARD.md#meantexturechanneldifference
float MeanTextureChannelDifference(TextureMap* first, TextureMap* second)
{
    long firstPitch;
    long secondPitch;
    void* firstBits = first->LockSurface(NULL, &firstPitch, DDLOCK_WAIT | DDLOCK_READONLY | DDLOCK_NOSYSLOCK);
    if (!firstBits)
        return -1.0f;
    void* secondBits = second->LockSurface(NULL, &secondPitch, DDLOCK_WAIT | DDLOCK_READONLY | DDLOCK_NOSYSLOCK);
    if (!secondBits) {
        second->UnlockSurface(NULL);
        return -1.0f;
    }
    unsigned short* a = (unsigned short*)firstBits;
    int firstSkip = firstPitch / sizeof(unsigned short) - first->textureWidth;
    int is555 = first->mapFormat == 555;
    unsigned short* b = (unsigned short*)secondBits;
    int secondSkip = secondPitch / sizeof(unsigned short) - first->textureWidth;
    float total = 0.0f;
    int count = 0;
    for (int rows = first->textureHeight; rows--;) {
        for (int columns = first->textureWidth; columns--;) {
            int pixelA;
            int pixelB;
            count++;
            if (is555) {
                pixelA = EXPAND_555(*a);
                pixelB = EXPAND_555(*b);
            } else {
                pixelA = EXPAND_565(*a);
                pixelB = EXPAND_565(*b);
            }
            a++;
            b++;
            total += (float)fabs((((pixelB >> 16) & 0xff) * 0.00390625f) - (((pixelA >> 16) & 0xff) * 0.00390625f));
            total += (float)fabs((((pixelB >> 8) & 0xff) * 0.00390625f) - (((pixelA >> 8) & 0xff) * 0.00390625f));
            total += (float)fabs(((pixelB & 0xff) * 0.00390625f) - ((pixelA & 0xff) * 0.00390625f));
        }
        a += firstSkip;
        b += secondSkip;
    }
    first->UnlockSurface(NULL);
    second->UnlockSurface(NULL);
    return total / (count * 3);
}

// With `enable`, flips until the GDI surface is the primary (at
// most back buffers + 1 times), then sets freezeFrameIndex; 0 when a flip, the GDI
// surface query or the flip budget fails.
int PCVideoCard::SetGDISurfaceVisible(int enable)
{
    if (enable) {
        IDirectDrawSurface7* gdi = NULL;
        directDraw->GetGDISurface(&gdi);
        int i = 0;
        if (primarySurface != gdi) do {
            if (gdi)
                gdi->Release();
            gdi = NULL;
            if (primarySurface->Flip(NULL, DDFLIP_WAIT))
                return 0;
            if (directDraw->GetGDISurface(&gdi))
                return 0;
            LpGame->renderTarget->AdvanceFrame();
            if (++i > frameBufferCount)
                return 0;
        } while (primarySurface != gdi);
        if (gdi)
            gdi->Release();
    }
    freezeFrameIndex = enable;
    return 1;
}
