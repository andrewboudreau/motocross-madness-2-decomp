// RenderInterfaces.h
//
// The DirectX 7 interfaces the game calls, all __stdcall: the Direct3D device
// and the DirectDraw surfaces of the render target, and the DirectDraw,
// Direct3D, palette, clipper and gamma control objects of the display. The
// methods follow the SDK's declaration order, IUnknown's three first.
#ifndef RENDER_INTERFACES_H
#define RENDER_INTERFACES_H

struct Matrix4;
struct SurfaceMaterial;
struct Guid;
struct DirectDrawClipper;
struct DDSurfaceDesc2;
struct DDSCaps2;
struct DDPixelFormat;

// The render target's device (IDirect3DDevice7, from IDirect3D7's
// CreateDevice).
struct Direct3DDevice {
    virtual long __stdcall QueryInterface();
    virtual long __stdcall AddRef();
    virtual long __stdcall Release();
    virtual long __stdcall GetCaps(void* caps);
    virtual long __stdcall EnumTextureFormats(long(__stdcall* callback)(DDPixelFormat*, void*),
                                              void* context);
    virtual long __stdcall BeginScene();
    virtual long __stdcall EndScene();
    virtual long __stdcall GetDirect3D();
    virtual long __stdcall SetRenderTarget();
    virtual long __stdcall GetRenderTarget();
    virtual long __stdcall Clear(unsigned long count, void* rects, unsigned long flags,
                                 unsigned long color, float z, unsigned long stencil);
    virtual long __stdcall SetTransform(int kind, const Matrix4* value);
    virtual long __stdcall GetTransform();
    virtual long __stdcall SetViewport(void* viewport);
    virtual long __stdcall MultiplyTransform();
    virtual long __stdcall GetViewport();
    virtual long __stdcall SetMaterial(const SurfaceMaterial* material);
    virtual long __stdcall GetMaterial();
    virtual long __stdcall SetLight();
    virtual long __stdcall GetLight();
    virtual long __stdcall SetRenderState(int state, int value);
    virtual long __stdcall GetRenderState(int state, int* value);
    virtual long __stdcall BeginStateBlock();
    virtual long __stdcall EndStateBlock();
    virtual long __stdcall PreLoad();
    virtual long __stdcall DrawPrimitive(int type, int vertexFormat, void* vertices, int count,
                                         int flags);
    virtual long __stdcall DrawIndexedPrimitive(int type, int vertexFormat, void* vertices,
                                                int vertexCount, void* indices, int indexCount,
                                                int flags);
    virtual long __stdcall SetClipStatus();
    virtual long __stdcall GetClipStatus();
    virtual long __stdcall DrawPrimitiveStrided();
    virtual long __stdcall DrawIndexedPrimitiveStrided();
    virtual long __stdcall DrawPrimitiveVB();
    virtual long __stdcall DrawIndexedPrimitiveVB(int type, void* vertexBuffer, int start,
                                                  int vertexCount, void* indices, int indexCount,
                                                  int flags);
    virtual long __stdcall ComputeSphereVisibility();
    virtual long __stdcall GetTexture();
    virtual long __stdcall SetTexture(int stage, void* texture);
    virtual long __stdcall GetTextureStageState(int stage, int type, int* value);
    virtual long __stdcall SetTextureStageState(int stage, int type, int value);
    virtual long __stdcall ValidateDevice();
    virtual long __stdcall ApplyStateBlock();
    virtual long __stdcall CaptureStateBlock();
    virtual long __stdcall DeleteStateBlock();
    virtual long __stdcall CreateStateBlock();
    virtual long __stdcall Load(struct DirectDrawSurface* destination, void* point,
                                struct DirectDrawSurface* source, void* rect,
                                int flags);
};

// A DirectDraw surface (IDirectDrawSurface7); the render target draws to one.
struct DirectDrawSurface {
    virtual long __stdcall QueryInterface(const Guid* iid, void** object);
    virtual long __stdcall AddRef();
    virtual long __stdcall Release();
    virtual long __stdcall AddAttachedSurface(DirectDrawSurface* surface);
    virtual long __stdcall AddOverlayDirtyRect();
    virtual long __stdcall Blt(void* destination, DirectDrawSurface* source,
                               void* sourceRect, int flags, void* effects);
    virtual long __stdcall BltBatch();
    virtual long __stdcall BltFast(long x, long y, DirectDrawSurface* source, void* rect,
                                   int flags);
    virtual long __stdcall DeleteAttachedSurface();
    virtual long __stdcall EnumAttachedSurfaces();
    virtual long __stdcall EnumOverlayZOrders();
    virtual long __stdcall Flip(DirectDrawSurface* target, unsigned long flags);
    virtual long __stdcall GetAttachedSurface(DDSCaps2* caps,
                                              DirectDrawSurface** surface);
    virtual long __stdcall GetBltStatus(unsigned long flags);
    virtual long __stdcall GetCaps(DDSCaps2* caps);
    virtual long __stdcall GetClipper();
    virtual long __stdcall GetColorKey();
    virtual long __stdcall GetDC(void** dc);
    virtual long __stdcall GetFlipStatus();
    virtual long __stdcall GetOverlayPosition();
    virtual long __stdcall GetPalette();
    virtual long __stdcall GetPixelFormat(DDPixelFormat* format);
    virtual long __stdcall GetSurfaceDesc(DDSurfaceDesc2* desc);
    virtual long __stdcall Initialize();
    virtual long __stdcall IsLost();
    virtual long __stdcall Lock(void* rect, DDSurfaceDesc2* desc, int flags, void* event);
    virtual long __stdcall ReleaseDC(void* dc);
    virtual long __stdcall Restore();
    virtual long __stdcall SetClipper(DirectDrawClipper* clipper);
    virtual long __stdcall SetColorKey(int flags, void* key);
    virtual long __stdcall SetOverlayPosition();
    virtual long __stdcall SetPalette(void* palette);
    virtual long __stdcall Unlock(void* rect);
    virtual long __stdcall UpdateOverlay();
    virtual long __stdcall UpdateOverlayDisplay();
    virtual long __stdcall UpdateOverlayZOrder();
    virtual long __stdcall GetDDInterface();
    virtual long __stdcall PageLock(unsigned long flags);
    virtual long __stdcall PageUnlock(unsigned long flags);
};

// 16-byte surface capabilities (the DDSCAPS2 layout).
struct DDSCaps2 {
    unsigned long caps;
    unsigned long caps2;
    unsigned long caps3;
    unsigned long caps4;
};

// Pixel format (the DDPIXELFORMAT layout).
struct DDPixelFormat {
    unsigned long size;
    unsigned long flags;
    unsigned long fourCC;
    unsigned long bitCount;
    unsigned long masks[4];
};

// 32-bit RGBA (format 0x22b8) and 24-bit RGB (0x378) pixels, red first in
// memory (Pixtrans.cpp takes them by value; Tgafile.cpp swaps red and blue).
struct RgbaPixel {
    unsigned char red;
    unsigned char green;
    unsigned char blue;
    unsigned char alpha;
};

struct RgbPixel {
    unsigned char red;
    unsigned char green;
    unsigned char blue;
};

// Surface description (the DDSURFACEDESC2 layout).
struct DDSurfaceDesc2 {
    unsigned long size;
    unsigned long flags;
    unsigned long height;
    unsigned long width;
    long pitch;
    union {
        unsigned long depth;
        unsigned long backBufferCount;
    };
    union {
        unsigned long mipMapCount;
        unsigned long refreshRate;
    };
    unsigned char field_0x1c[0x24 - 0x1c];
    void* surface;                                // the locked bits
    unsigned char field_0x28[0x40 - 0x28];
    unsigned long srcBltColorKey[2];              // ddckCKSrcBlt
    DDPixelFormat pixelFormat;
    unsigned long caps[4];
    unsigned long textureStage;
};

// A palette from DirectDraw's CreatePalette (IDirectDrawPalette-shaped);
// Palette8 releases it.
struct DirectDrawPalette {
    virtual long __stdcall QueryInterface();
    virtual long __stdcall AddRef();
    virtual long __stdcall Release();
};

// The display's DirectDraw object (IDirectDraw7-shaped).
struct DirectDraw {
    virtual long __stdcall QueryInterface(const Guid* iid, void** object);
    virtual long __stdcall AddRef();
    virtual long __stdcall Release();
    virtual long __stdcall Compact();
    virtual long __stdcall CreateClipper(unsigned long flags, DirectDrawClipper** clipper,
                                          void* outer);
    virtual long __stdcall CreatePalette(unsigned long flags, void* entries, DirectDrawPalette** palette,
                                          void* outer);
    virtual long __stdcall CreateSurface(DDSurfaceDesc2* desc, DirectDrawSurface** surface,
                                          void* outer);
    virtual long __stdcall DuplicateSurface();
    virtual long __stdcall EnumDisplayModes(unsigned long flags, DDSurfaceDesc2* desc, void* context,
                                          long(__stdcall* callback)(DDSurfaceDesc2*, void*));
    virtual long __stdcall EnumSurfaces();
    virtual long __stdcall FlipToGDISurface();
    virtual long __stdcall GetCaps(void* driverCaps, void* emulationCaps);
    virtual long __stdcall GetDisplayMode(DDSurfaceDesc2* desc);
    virtual long __stdcall GetFourCCCodes();
    virtual long __stdcall GetGDISurface(DirectDrawSurface** surface);
    virtual long __stdcall GetMonitorFrequency();
    virtual long __stdcall GetScanLine();
    virtual long __stdcall GetVerticalBlankStatus();
    virtual long __stdcall Initialize();
    virtual long __stdcall RestoreDisplayMode();
    virtual long __stdcall SetCooperativeLevel(void* window, unsigned long flags);
    virtual long __stdcall SetDisplayMode(unsigned long width, unsigned long height,
                                           unsigned long bitDepth, unsigned long refreshRate,
                                           unsigned long flags);
    virtual long __stdcall WaitForVerticalBlank(unsigned long flags, void* event);
    virtual long __stdcall GetAvailableVidMem(DDSCaps2* caps, unsigned long* total,
                                           unsigned long* free);
    virtual long __stdcall GetSurfaceFromDC();
    virtual long __stdcall RestoreAllSurfaces();
    virtual long __stdcall TestCooperativeLevel();
    virtual long __stdcall GetDeviceIdentifier(void* identifier, unsigned long flags);
};

// The display's Direct3D object (IDirect3D7, from QueryInterface).
struct Direct3D {
    virtual long __stdcall QueryInterface();
    virtual long __stdcall AddRef();
    virtual long __stdcall Release();
    virtual long __stdcall EnumDevices();
    virtual long __stdcall CreateDevice(const Guid* device, DirectDrawSurface* surface,
                                          Direct3DDevice** result);
    virtual long __stdcall CreateVertexBuffer();
    virtual long __stdcall EnumZBufferFormats(const Guid* device,
                                          long(__stdcall* callback)(DDPixelFormat*, void*),
                                          void* context);
};

// The display's clipper (IDirectDrawClipper-shaped).
struct DirectDrawClipper {
    virtual long __stdcall QueryInterface();
    virtual long __stdcall AddRef();
    virtual long __stdcall Release();
    virtual long __stdcall GetClipList();
    virtual long __stdcall GetHWnd();
    virtual long __stdcall Initialize();
    virtual long __stdcall IsClipListChanged();
    virtual long __stdcall SetClipList();
    virtual long __stdcall SetHWnd(unsigned long flags, void* window);
};

// The display's gamma control (IDirectDrawGammaControl-shaped, queried from
// the primary surface).
struct DirectDrawGammaControl {
    virtual long __stdcall QueryInterface();
    virtual long __stdcall AddRef();
    virtual long __stdcall Release();
    virtual long __stdcall GetGammaRamp();
    virtual long __stdcall SetGammaRamp(unsigned long flags, void* ramp);
};

#endif
