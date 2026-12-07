// FollowCamera::cameraState (+0x244) and the saved/resume copies and state
// list beside it. The fields stay int; like DialogEventKind.h, only the units
// that spell the values include this file. The names are the
// reconstruction's (docs/NAMING.md).
//
// Tier 1 for 0..5: KrustyBikeCamera::ShowCameraStateName (0x004982c0) shows
// LANG.DLL string 0x13b9 + cameraState: 0x13b9 "Chase Cam", 0x13ba "Slot
// Cam", 0x13bb "Sky Cam", 0x13bc "Rider Cam", 0x13bd "User Cam", 0x13be
// "Bird's-Eye Cam". Behaviour agrees: FollowCamera::Tick hides the rider
// for 3 (the head view); SetCameraState (0x00466e50) applies presets 0..3
// for 0..3 and RestoreCameraPreset for 4; VCRDlg's "ButCamera" and
// OnControlPress (0x00466ad0) control 0x4c leave 5 before cycling the list.
// Tier 2, names provisional, for 6 and 7 (no string; ShowCameraStateName
// skips 6): FollowCamera::Tick enters 6 while IsLookBackHeld (slot 55, key
// 0x38) and calls ApplyReverseViewPreset, and enters 7 while
// IsTargetViewHeld (slot 56, key 0x2a) and calls LookAtTargetPoint; both
// restore the saved state on release.
#ifndef CAMERA_STATE_H
#define CAMERA_STATE_H

enum CameraState {
    kCameraChase = 0,
    kCameraSlot = 1,
    kCameraSky = 2,
    kCameraRider = 3,
    kCameraUser = 4,
    kCameraBirdsEye = 5,
    kCameraLookBack = 6,
    kCameraLookAtTarget = 7
};

#endif
