// ShadowCamera.h
//
// The camera a projected shadow renders through, placed at its light: a
// PCCamera that skips Camera's per-frame update and takes no input.
#ifndef SHADOW_CAMERA_H
#define SHADOW_CAMERA_H

#include "PCCamera.h"

class ShadowCamera : public PCCamera {
public:
    explicit ShadowCamera(int flags);

    // Skips Camera's per-frame update.
    virtual int Tick(float frameTime) { return 1; }

    // The shadow camera takes no input and passes none on to its children.
    virtual int OnInputEvent(int value) { return 0; }
    virtual int OnControlRelease(ControlEvent* event, InputButtonState* entry) { return 0; }
};

#endif
