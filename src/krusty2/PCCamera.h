// PCCamera.h
//
// The camera on the PC. It hands Camera's world, view and projection
// matrices to the owner's Direct3D device as the device's transforms, and
// saves a screenshot when asked.
#ifndef PC_CAMERA_H
#define PC_CAMERA_H

#include "Camera.h"
#include "PCRenderTarget.h"
#include "TrackGame.h"

class PCCamera : public Camera {
public:
    explicit PCCamera(int flags);

    virtual int RenderPre3D();
    virtual void TakeScreenshot();
    virtual int SetWorldMatrix(const Matrix4* world);       // world matrix
    virtual int SetViewMatrix(const Matrix4* view);        // view matrix
    virtual int SetProjectionMatrix(const Matrix4* projection);  // projection matrix

    // The owner of a PCCamera is a PCRenderTarget.
    PCRenderTarget* PCOwner() const { return static_cast<PCRenderTarget*>(Owner()); }
};

#endif
