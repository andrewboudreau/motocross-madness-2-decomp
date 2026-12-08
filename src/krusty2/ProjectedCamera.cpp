// ProjectedCamera.cpp
//
// The camera a projected shadow renders through, placed at its light.

#include "ShadowCamera.h"

ShadowCamera::ShadowCamera(int flags) : PCCamera(flags) {}

// Skips Camera's per-frame update.
int ShadowCamera::Tick(float)
{
    return 1;
}

// The shadow camera takes no input and passes none on to its children.
int ShadowCamera::OnInputEvent(int)
{
    return 0;
}

int ShadowCamera::OnControlRelease(ControlEvent*, InputButtonState*)
{
    return 0;
}
