// SkyCube.cpp
//
// The sky box that follows the camera.
#include "SkyCube.h"

#include "Camera.h"
#include "Cube.h"
#include "RenderTarget.h"

// The render target's current camera.
#define CAMERA() (((RenderTarget*)renderContext)->currentCamera)

SkyCube::SkyCube(int flags) : DrawableCube(flags)
{
}

SkyCube* SkyCube::Create(RenderTarget* value, FileStream* stream, TextureContext* context,
                                        float height)
{
    if (DrawableCube::Load(value, stream, context)) {
        centerHeight = height;
        return this;
    }
    return 0;
}

// Centres the cube on the current camera, raised by centerHeight.
int SkyCube::Tick(float frameTime)
{
    Vector3 center;
    center.x = CAMERA()->eyePosition.x;
    center.y = CAMERA()->eyePosition.y + centerHeight;
    center.z = CAMERA()->eyePosition.z;
    cubeObject->SetVectors(&center, 0, 0);
    return 1;
}
