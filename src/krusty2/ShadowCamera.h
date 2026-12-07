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

    virtual int Tick(float frameTime);

    virtual int OnInputEvent(int value);
    virtual int OnControlRelease(ControlEvent* event, InputButtonState* entry);
};

#endif
