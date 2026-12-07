#pragma once

// RTTI: RenderTarget (root). Its vtable holds the destructor, _purecall in
// slots 1-17, and shared empty bodies in slots 18 and 19; PCRenderTarget
// implements it. This is the object Camera keeps at +0x18. The code sits just
// before ResourceManager.cpp references; RenderTarget.cpp is not attested.

#include "CameraRect.h"
#include "PCVideoCard.h"

class Camera;

class RenderTarget {
public:
    RenderTarget();
    virtual ~RenderTarget();             // 0x004e8cb0 (deleting wrapper 0x004e8c80)

    // Slots 1-19 are named after PCRenderTarget's strict-exact overrides, each of
    // which forwards to the IDirect3DDevice3/IDirectDrawSurface4 method of the same
    // name (slots 18/19 program ALPHAREF/ALPHATESTENABLE/ALPHAFUNC).
    virtual int BeginScene() = 0;
    virtual int EndScene() = 0;
    virtual int Blit(void* destination, void* source, void* sourceRect, int flags) = 0;
    virtual void* LockSurface(void* rect, long* pitch, int flags) = 0; // locks the surface
    virtual int UnlockSurface(void* rect) = 0;
    virtual long GetTextureStageState(int stage, int type, int* value) = 0;
    virtual long SetTextureStageState(int stage, int type, int value) = 0;
    virtual void SetRenderState(int state, int value, int force) = 0;
    virtual long GetRenderState(int state, int* value) = 0;
    virtual void SetTextureBlend(int mode, int flag) = 0;
    virtual long ClearTexture(int stage) = 0;
    virtual int Clear(const CameraRect* rect, int flags) = 0;
    virtual int SupportsTextureFormat(int format) = 0;
    virtual int SetViewport(void* viewport) = 0;
    virtual int DrawIndexedPrimitive(int type, int vertexFormat, int vertices, int vertexCount,
                                     int indices, int indexCount, int flags) = 0;
    virtual int DrawPrimitive(int type, int vertexFormat, int vertices, int count, int flags) = 0;
    virtual int DrawIndexedPrimitiveVB(int type, int vertexBuffer, int start, int vertexCount,
                                       int indices, int indexCount, int flags) = 0;
    virtual void SetAlphaTest(int value); // 0x004806f0 (shared empty body)
    virtual void DisableAlphaTest();      // 0x0044d710 (shared empty body)

    void SetDisplay(PCVideoCard* display); // sets +0x04
    void AdvanceFrame();                        // advances the frame counters
    void SetCamera(Camera* camera);          // sets the current camera

    PCVideoCard* targetDisplay;
    Camera* currentCamera;                    // current camera
    int targetWidth;                          // width
    int targetHeight;                         // height
    int frameModulus;                         // frame modulus (Camera slots 5/18 read it)
    int frameIndex;                           // frame index, wraps at frameModulus
    int frameCount;                           // frame count
    int zDepth;                               // Z depth (PCRenderTarget: 16 or 32)
    int surfaceCaps;                          // surface memory caps (0x4000 video, 0x800 system)
    int surfacePixelFormat;                   // pixel format of the surface
    float zClearValue;                        // Z clear value (1.0f)
    int clearColor;                           // clear colour
    int clearTarget;                          // nonzero: slot 12 also clears the target (D3DCLEAR_TARGET, 0x004c5549)
    int verticesDrawn;                        // vertices drawn in formats 0x112/0x1e2 (reset by slot 12)
    int pointsDrawn;                          // points drawn
    int linesDrawn;                           // lines drawn
    int trianglesDrawn;                       // triangles drawn
};
