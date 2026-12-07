// PCVideoCard.cpp (literal __FILE__ "D:\\aardvark\\VC\\krusty2\\PCVideoCard.cpp",
// 0x005714f4). Retail code 0x004c94a0..0x004cb667. Names other than the
// RTTI classes are provisional.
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

// 0x430-byte device identifier, saved whole as "DriverInfo\\<name>\\
// DeviceIdentifier" (the DDDEVICEIDENTIFIER2 size; inference).
struct DDDeviceIdentifier2 {
    char driver[0x200];
    char description[0x200];                      // Game slot 8 prints it
    unsigned long driverVersion[2];
    unsigned long vendorId;
    unsigned long deviceId;
    unsigned long subSysId;
    unsigned long revision;
    unsigned char deviceGuid[16];
    unsigned long whqlLevel;
    unsigned long pad_0x42c;                      // tail padding to the 8-aligned 0x430 size; never accessed
};

// RTTI PCVideoCard : VideoCard (COL 0x0055e4a8, vtable 0x00556df4, 0xb78
// bytes). The constructor 0x004c9760 writes that vtable (0x004c9771), and
// both DirectDraw enumeration callbacks construct it: it is the display
// object. Game+0x0c, also kept at RenderTarget+0x04 (PCGame
// slot 31 hands it to PCRenderTarget 0x004c4f80, which stores it through
// 0x004e8ca0). Game::PresentFrame calls Present; RenderTarget 0x004e8cc0 reads
// +0x6c; Camera 0x0042e550 reads the current mode's size; Game slot 8
// prints its mode and memory members.
class PCVideoCard : public VideoCard {
public:
    PCVideoCard();
    // Implicit destructor 0x004c9820 (jumps to VideoCard's; deleting wrapper 0x004c9800).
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
    int ProbePartialTextureUploads(RenderTarget* target);  // also stores +0x5bc
    int SetGDISurfaceVisible(int enable);               // 0x004cb5b0 (GUIManager.cpp 0x004868b0)

    DirectDraw* directDraw;    // IDirectDraw7 (DirectDrawCreateEx)
    Direct3D* direct3D;        // IDirect3D7 (QueryInterface)
    void* surfacePalette;
    DirectDrawSurface* primarySurface;   // primary; PCGame slot 5: IsLost/Restore
    DirectDrawSurface* backBuffer;       // back buffer; PCGame slot 31's surface without +0x1a8
    DirectDrawGammaControl* gammaControl;
    DirectDrawSurface* renderSurface;    // windowed render surface
    DirectDrawClipper* clipper;
    void* windowHandle;                        // window handle
    // Hardware caps (0x17c bytes, the DDCAPS layout; GetCaps).
    unsigned int driverCapsSize;               // size
    unsigned int driverCaps;                   // capability bits (PCGame 0x004c0d10: 0x1, 0x400)
    unsigned int driverCaps2;                  // caps2
    unsigned int driverColorKeyCaps;           // colour-key caps (DDCAPS dwCKeyCaps)
    unsigned char field_0x1c4[0x1f0 - 0x1c4];
    unsigned int driverVideoMemory;            // total video memory
    unsigned char field_0x1f4[0x330 - 0x1f4];
    unsigned int emulationCapsSize;            // emulation caps (DDCAPS) from here
    unsigned char field_0x334[0x4ac - 0x334];
    Guid driverGuid;                    // DirectDraw driver GUID (0: primary)
    char driverGuidText[0x100];                // driver name: the GUID text (PCGame 0x004c1610)
    int partialTextureUploadResult;            // "PartialTexBlt"
    DDDeviceIdentifier2 deviceIdentifier;
    int isAGP;                                 // "IsAGP"
    unsigned char field_0x9f4[0xa70 - 0x9f4];
    unsigned int cooperativeLevel;             // cooperative level flags (8: normal)
    char driverDescription[0x80];              // enumeration description
    char driverName[0x80];                     // enumeration name
    unsigned char waitForFlip : 1;             // bit 0: "DriverInfo\<name>\WaitForFlip"
    unsigned char keepAllDisplayModes : 1;     // bit 1: disabled in this mode; keeps all modes
    unsigned char isPowerVR : 1;               // bit 2: "IsPowerVR"
    unsigned char useGammaRamp : 1;            // bit 3: gamma ramp (cleared by caps2 0x100000)
    unsigned char field_0xb74_bits : 4;
};

// 0x0068a754 / 0x0068a764: the displays EnumerateDisplays (0x004c9600)
// collects, at most 4 (PCGame 0x004c16b0 profiles each one; DeleteDisplays
// 0x0052d0d0 frees them). Storage is supplied by GraphicsState.cpp.
extern PCVideoCard* g_Displays[4];
extern int g_DisplayCount;

// DirectX GUIDs (dxguid; the retail bytes are these interface IDs).
extern "C" const Guid IID_IDirectDraw7;
extern "C" const Guid IID_IDirect3D7;
extern "C" const Guid IID_IDirectDrawGammaControl;
extern "C" const Guid IID_IDirect3DHALDevice;

typedef int(__stdcall* DDEnumCallback)(Guid* guid, char* description, char* name,
                                            void* context);

// ddraw.dll entry points, called through the import thunks 0x00533040 and
// 0x00533046 (DirectDrawEnumerateExA is looked up with GetProcAddress).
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

// Initialized, channel-specific gamma ramp. GraphicsState.cpp
// preserves the retail values passed by CreateFlipChain (0x004c9f30).
extern unsigned short g_GammaRamp[3][256];

// cdecl helpers after wrecker.cpp's code, called around cooperative level
// changes when PCGame+0x538 (IMM32.DLL) is loaded.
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
