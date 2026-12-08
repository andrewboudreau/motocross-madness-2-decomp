// PCVideoCard.h
//
// The PC display: one DirectDraw device with its display modes. It sets the
// cooperative level and the display mode (full screen, or windowed with a
// clipper), builds the flip chain and render surfaces with a gamma ramp,
// presents frames, and probes how much texture memory and which texture
// uploads the driver really supports.
#ifndef PC_VIDEO_CARD_H
#define PC_VIDEO_CARD_H

#include "DisplayMode.h"
#include "Guid.h"
#include "RenderInterfaces.h"
#include "VideoCard.h"

class PCRenderTarget;
class PCTextureMap;
class RenderTarget;
class TextureMap;
struct Win32Rect;

// The driver's device identifier (the DDDEVICEIDENTIFIER2 layout), saved whole
// in the registry as "DriverInfo\<name>\DeviceIdentifier".
struct DDDeviceIdentifier2 {
    char driver[0x200];
    char description[0x200];                      // the debug overlay shows it
    unsigned long driverVersion[2];
    unsigned long vendorId;
    unsigned long deviceId;
    unsigned long subSysId;
    unsigned long revision;
    unsigned char deviceGuid[16];
    unsigned long whqlLevel;
    unsigned long pad_0x42c;                      // tail padding to an 8-byte multiple; never accessed
};

// The display object: the game's display, also kept by the render target.
// Both DirectDraw enumeration callbacks construct one. Game::PresentFrame
// calls Present, and the debug overlay shows its mode and memory.
class PCVideoCard : public VideoCard {
public:
    PCVideoCard();
    virtual void ReleaseResources();              // releases everything
    virtual int SetDisplayMode(int width, int height, int bitDepth, int bufferCount, int refreshRate,
                               int hardware, int c);
    virtual int Present();                        // presents a frame
    virtual void RetryFlip(int value);
    // Creates the DirectDraw object for `guid` (0: the primary
    // display) and reads its identity, caps and modes; deletes itself and
    // returns 0 on failure.
    PCVideoCard* InitializeDisplay(Guid* guid, char* description, char* name,
        void* window);
    int SetFullscreenCooperativeLevel();                // full-screen setup
    int SetWindowedCooperativeLevel(int x, int y, int width, int height); // windowed
    int CreateWindowedSurfaces(int width, int height, int hardware);
    int SetFullscreenDisplayMode(int mode, int hardware);
    int ProbeNonLocalTextureMemory(int* value, RenderTarget* target);
    void RefreshDriverCaps();                           // re-reads the caps
    void ReleasePrimarySurface();                       // releases the surfaces
    int CreateFlipChain(int backBuffers);               // flipping chain
    int CreateSystemRenderSurface(int backBuffers);
    int CreateModeSurfaces(int hardware);
    int ProbePartialTextureUploads(RenderTarget* target);  // also stores partialTextureUploadResult
    int SetGDISurfaceVisible(int enable);               // GUIManager.cpp calls it

    DirectDraw* directDraw;    // IDirectDraw7 (DirectDrawCreateEx)
    Direct3D* direct3D;        // IDirect3D7 (QueryInterface)
    void* surfacePalette;
    IDirectDrawSurface7* primarySurface;   // primary; PCGame's OnActivate restores it when lost
    IDirectDrawSurface7* backBuffer;       // back buffer; the render target draws to it when there is no renderSurface
    DirectDrawGammaControl* gammaControl;
    IDirectDrawSurface7* renderSurface;    // windowed render surface
    DirectDrawClipper* clipper;
    void* windowHandle;                        // window handle
    // Hardware caps (the DDCAPS layout; GetCaps).
    unsigned int driverCapsSize;               // size
    unsigned int driverCaps;                   // capability bits (PCGame tests 0x1 and 0x400)
    unsigned int driverCaps2;                  // caps2
    unsigned int driverColorKeyCaps;           // colour-key caps (DDCAPS dwCKeyCaps)
    unsigned char field_0x1c4[0x1f0 - 0x1c4];
    unsigned int driverVideoMemory;            // total video memory
    unsigned char field_0x1f4[0x330 - 0x1f4];
    unsigned int emulationCapsSize;            // emulation caps (DDCAPS) from here
    unsigned char field_0x334[0x4ac - 0x334];
    Guid driverGuid;                    // DirectDraw driver GUID (0: primary)
    char driverGuidText[0x100];                // driver name: the GUID text (PCGame's registry keys)
    int partialTextureUploadResult;            // "PartialTexBlt"
    DDDeviceIdentifier2 deviceIdentifier;
    int isAGP;                                 // "IsAGP"
    unsigned char field_0x9f4[0xa70 - 0x9f4];
    unsigned int cooperativeLevel;             // cooperative level flags (8: normal)
    char driverDescription[0x80];              // enumeration description
    char driverName[0x80];                     // enumeration name
    unsigned char waitForFlip : 1;             // "DriverInfo\<name>\WaitForFlip"
    unsigned char keepAllDisplayModes : 1;     // disabled in this mode; keeps all modes
    unsigned char isPowerVR : 1;               // "IsPowerVR"
    unsigned char useGammaRamp : 1;            // gamma ramp (cleared by caps2 0x100000)
    unsigned char field_0xb74_bits : 4;
};

// The displays EnumerateDisplays collects, at most 4; PCGame profiles each one
// and DeleteDisplays frees them. GraphicsState.cpp defines them.
extern PCVideoCard* g_Displays[4];
extern int g_DisplayCount;

// The DirectX interface and device IDs the display uses (from dxguid).
extern "C" const Guid IID_IDirectDraw7;
extern "C" const Guid IID_IDirect3D7;
extern "C" const Guid IID_IDirectDrawGammaControl;
extern "C" const Guid IID_IDirect3DHALDevice;

typedef int(__stdcall* DDEnumCallback)(Guid* guid, char* description, char* name,
                                            void* context);

// ddraw.dll entry points (DirectDrawEnumerateExA is looked up with
// GetProcAddress).
extern "C" long __stdcall DirectDrawEnumerateA(DDEnumCallback callback, void* context);
extern "C" long __stdcall DirectDrawCreateEx(Guid* guid, void** object, const Guid& iid,
                                             void* outer);

// Blit effects (the DDBLTFX layout).
struct DDBltFx {
    unsigned long size;
    unsigned char field_0x04[0x50 - 0x04];
    unsigned long fillColor;
    unsigned char field_0x54[0x64 - 0x54];
};

// The gamma ramp CreateFlipChain sets, per channel. GraphicsState.cpp defines
// it with its values.
extern unsigned short g_GammaRamp[3][256];

// Save and restore the IME status around cooperative level changes, when
// PCGame has loaded IMM32.DLL.
void SaveImeStatus();
void RestoreImeStatus();

// Enumerates the DirectDraw devices for `window` into
// g_Displays; returns their count.
int EnumerateDisplays(void* window);

// Copies the target's surface into the texture; 0 on failure.
int CopyRenderSurfaceToTexture(PCRenderTarget* target, TextureMap* texture);

// The mean absolute channel difference (1/256 units) of two
// 16-bit textures, or -1 when one cannot be locked.
float MeanTextureChannelDifference(TextureMap* first, TextureMap* second);

// One PartialTexBlt pass over `area` (see PCVideoCard.cpp).
int TestPartialTextureUpload(PCRenderTarget* target, Win32Rect* area, PCTextureMap* image,
    PCTextureMap* expected, PCTextureMap* rendered, PCVideoCard* display,
    int present);

#endif
