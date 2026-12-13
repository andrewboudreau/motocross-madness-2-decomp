// RenderTarget.h
//
// A surface the game draws into, and the drawing calls the renderer makes on
// it. PCRenderTarget implements it with Direct3D.
#ifndef RENDER_TARGET_H
#define RENDER_TARGET_H

#include "CameraRect.h"
#include "PCVideoCard.h"

class Camera;

// The target a camera renders into: its display and size, the frame
// counters, how it is cleared and what was drawn in the frame.
class RenderTarget {
public:
    RenderTarget();
    virtual ~RenderTarget();

    // The drawing calls, which PCRenderTarget makes on the Direct3D device
    // and the surface.
    virtual int BeginScene() = 0;
    virtual int EndScene() = 0;
    virtual int Blit(void* destination, void* source, void* sourceRect, int flags) = 0;
    virtual void* LockSurface(void* rect, long* pitch, int flags) = 0;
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
    virtual int DrawIndexedPrimitive(int type, int vertexFormat, void* vertices, int vertexCount,
                                     unsigned short* indices, int indexCount, int flags) = 0;
    virtual int DrawPrimitive(int type, int vertexFormat, void* vertices, int count, int flags) = 0;
    virtual int DrawIndexedPrimitiveVB(int type, void* vertexBuffer, int start, int vertexCount,
                                       unsigned short* indices, int indexCount, int flags) = 0;
    // The alpha test, which PCRenderTarget sets through the render states.
    virtual void SetAlphaTest(int value);
    virtual void DisableAlphaTest();

    void SetDisplay(PCVideoCard* display); // sets targetDisplay
    void AdvanceFrame();                        // advances the frame counters
    void SetCamera(Camera* camera);          // sets the current camera

    PCVideoCard* targetDisplay;
    Camera* currentCamera;                    // current camera
    int targetWidth;                          // width
    int targetHeight;                         // height
    int frameModulus;                         // frame modulus: the display's frame buffer count
    int frameIndex;                           // frame index, wraps at frameModulus
    int frameCount;                           // frame count
    int zDepth;                               // Z depth (PCRenderTarget: 16 or 32)
    int surfaceCaps;                          // surface memory (DDSCAPS_VIDEOMEMORY or DDSCAPS_SYSTEMMEMORY)
    int surfacePixelFormat;                   // pixel format of the surface
    float zClearValue;                        // Z clear value (1.0f)
    int clearColor;                           // clear colour
    int clearTarget;                          // nonzero: Clear also clears the target (D3DCLEAR_TARGET)
    int verticesDrawn;                        // vertices drawn as D3DFVF_VERTEX or D3DFVF_LVERTEX; Clear resets the counts
    int pointsDrawn;                          // points drawn
    int linesDrawn;                           // lines drawn
    int trianglesDrawn;                       // triangles drawn
};

#endif
