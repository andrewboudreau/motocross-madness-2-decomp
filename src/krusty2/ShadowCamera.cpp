#include "ShadowCamera.h"

// PCCamera(flags), then the ShadowCamera vptr.
ShadowCamera::ShadowCamera(int flags) : PCCamera(flags) {}

// 0x004da540 (folded with GameObject::Step): skips Camera::Tick entirely.
int ShadowCamera::Tick(float) {
    return 1;
}

// No child search.
int ShadowCamera::OnInputEvent(int) {
    return 0;
}

int ShadowCamera::OnControlRelease(ControlEvent*, InputButtonState*) {
    return 0;
}
