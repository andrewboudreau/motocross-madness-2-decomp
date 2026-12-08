// PCCamera.cpp
//
// The camera on the PC: it hands Camera's world, view and projection
// matrices to the owner's Direct3D device and saves screenshots.

#include "PCCamera.h"

#include "D3DConstants.h"

PCCamera::PCCamera(int flags) : Camera(flags) {}


// Stores the world transform and hands it to the device.
int PCCamera::SetWorldMatrix(const Matrix4* world)
{
    Camera::SetWorldMatrix(world);
    IDirect3DDevice7* device = PCOwner()->device;
    if (device && device->SetTransform(D3DTRANSFORMSTATE_WORLD, world))
        return 0;
    return 1;
}

// Stores the view transform and hands it to the device.
int PCCamera::SetViewMatrix(const Matrix4* view)
{
    Camera::SetViewMatrix(view);
    IDirect3DDevice7* device = PCOwner()->device;
    if (device && device->SetTransform(D3DTRANSFORMSTATE_VIEW, view))
        return 0;
    return 1;
}

// Stores the projection transform and hands it to the device.
int PCCamera::SetProjectionMatrix(const Matrix4* projection)
{
    Camera::SetProjectionMatrix(projection);
    IDirect3DDevice7* device = PCOwner()->device;
    if (device && device->SetTransform(D3DTRANSFORMSTATE_PROJECTION, projection))
        return 0;
    return 1;
}

// After the Camera version succeeds, re-sends the view and projection
// matrices when this is the owner's current camera. Unlike the setters, it
// does not check for a device.
int PCCamera::RenderPre3D()
{
    if (!Camera::RenderPre3D())
        return 0;
    if (Owner()->currentCamera == this) {
        PCOwner()->device->SetTransform(D3DTRANSFORMSTATE_VIEW, &viewMatrix);
        PCOwner()->device->SetTransform(D3DTRANSFORMSTATE_PROJECTION, &projectionMatrix);
    }
    return 1;
}

// Saves a screenshot of the owner's surface (a TGA file), then restarts the
// frame clock.
void PCCamera::TakeScreenshot()
{
    PCOwner()->SaveScreenshot();
    LpGame->ResetClock();
}
