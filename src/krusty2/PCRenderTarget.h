// PCRenderTarget.h
//
// The PC render target: a Direct3D 7 device and the surface it draws to,
// with the device's caps, its texture and Z-buffer formats and a cache of
// render states.
#ifndef PC_RENDER_TARGET_H
#define PC_RENDER_TARGET_H

#include "Guid.h"
#include "RenderInterfaces.h"
#include "RenderTarget.h"

// One cached render state; the target keeps 300.
struct CachedRenderState {
    int state;
    int value;
};

// Most methods forward to the device or the surface and report success as
// `result == 0`.
class PCRenderTarget : public RenderTarget {
public:
    PCRenderTarget();
    virtual ~PCRenderTarget();

    virtual int BeginScene();
    virtual int EndScene();
    virtual int Blit(void* destination, void* source, void* sourceRect, int flags);
    virtual void* LockSurface(void* rect, long* pitch, int flags);
    virtual int UnlockSurface(void* rect);
    virtual long GetTextureStageState(int stage, int type, int* value);
    virtual long SetTextureStageState(int stage, int type, int value);
    virtual void SetRenderState(int state, int value, int force);
    virtual long GetRenderState(int state, int* value);
    virtual void SetTextureBlend(int mode, int textureAlpha);
    virtual long ClearTexture(int stage);
    virtual int Clear(const CameraRect* rect, int flags);
    virtual int SupportsTextureFormat(int format);
    virtual int SetViewport(void* viewport);
    virtual int DrawIndexedPrimitive(int type, int vertexFormat, void* vertices, int vertexCount,
                                      unsigned short* indices, int indexCount, int flags);
    virtual int DrawPrimitive(int type, int vertexFormat, void* vertices, int count, int flags);
    virtual int DrawIndexedPrimitiveVB(int type, void* vertexBuffer, int start, int vertexCount,
                                       unsigned short* indices, int indexCount, int flags);
    virtual void SetAlphaTest(int reference);         // enables the alpha test
    virtual void DisableAlphaTest();

    // Saves the surface as the next free "<computer name><5 digits>.TGA" (the
    // camera's screenshot).
    void SaveScreenshot();
    // Attaches the display, the device GUID, the surface and the frame
    // modulus; returns the target or 0.
    RenderTarget* InitializeRenderTarget(PCVideoCard* display, const Guid* deviceId,
        IDirectDrawSurface7* surface, int wantZBuffer, int frames);
    // Measures texture memory by creating 256x256, then 32x32 surfaces until
    // creation fails; *value gets the bytes (PCGame's CreateRenderTarget).
    int MeasureTextureMemory(int* value);
    // The device's texture-format and Z-buffer-format enumeration callbacks;
    // each appends the format to its list.
    static long __stdcall EnumTextureFormatCallback(DDPixelFormat* format, void* context);
    static long __stdcall EnumZBufferFormatCallback(DDPixelFormat* format, void* context);

    // The surface: Blt, Lock, GetSurfaceDesc and GetDC go to it.
    IDirectDrawSurface7* renderSurface;
    IDirectDrawSurface7* zbuffer;  // created with DDSCAPS_ZBUFFER and attached to the surface
    IDirect3DDevice7* device;    // created by IDirect3D7's CreateDevice
    Guid deviceGuid;             // Direct3D device GUID (PCGame's); cleared by the constructor
    unsigned char field_0x64[0x164 - 0x64];
    // The device description GetCaps fills (the D3DDEVICEDESC7 layout:
    // dwDevCaps, then dpcLineCaps and dpcTriCaps).
    // dwDevCaps: 0x4000 SEPARATETEXTUREMEMORIES; KrustyUI and PCGame read it.
    unsigned int deviceCaps;
    unsigned char field_0x168[0x1a8 - 0x168];
    unsigned int triRasterCaps;          // dpcTriCaps.dwRasterCaps: dither, fog vertex/table/range, antialias
    unsigned int triZCmpCaps;            // dpcTriCaps.dwZCmpCaps
    unsigned int triSrcBlendCaps;        // dpcTriCaps.dwSrcBlendCaps (ProjectedShadow::Init: 0x100 DESTCOLOR, 0x10 SRCALPHA, 1 ZERO, 0x800 BOTHSRCALPHA)
    unsigned int triDestBlendCaps;       // dpcTriCaps.dwDestBlendCaps (ProjectedShadow::Init: 1 ZERO, 0x20 INVSRCALPHA, 0x10 SRCALPHA)
    unsigned int triAlphaCmpCaps;        // dpcTriCaps.dwAlphaCmpCaps: GREATER, NOTEQUAL (SetAlphaTest)
    unsigned int triShadeCaps;           // dpcTriCaps.dwShadeCaps (ProjectedShadow::Init tests 0x2000 ALPHAFLATSTIPPLED)
    unsigned int triTextureCaps;         // dpcTriCaps.dwTextureCaps (0x8 TRANSPARENCY: EcoSystem colour-keys its trees with it)
    unsigned int triTextureFilterCaps;   // dpcTriCaps.dwTextureFilterCaps (LINEAR, LINEARMIPLINEAR)
    unsigned int triTextureBlendCaps;    // dpcTriCaps.dwTextureBlendCaps (the shadow draws test 4 MODULATE)
    unsigned char field_0x1cc[0x250 - 0x1cc];
    int fillMode;                        // D3DRENDERSTATE_FILLMODE value: 3 solid, 2 wireframe (PCGame key toggles)
    int textureFormatCount;
    DDPixelFormat* textureFormats;  // EnumTextureFormats results (DebugRealloc'd; freed by the destructor)
    int zbufferFormatCount;
    DDPixelFormat* zbufferFormats;  // EnumZBufferFormats results (DebugRealloc'd; freed by the destructor)
    CachedRenderState renderStates[300]; // SetRenderState's cache
};

#endif
