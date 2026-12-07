// CameraState.h
//
// The follow camera's views: FollowCamera's cameraState and the saved and
// resume copies and the state list beside it. The fields stay int; like
// DialogEventKind.h, only the units that spell the values include this file.
//
// Chase to Bird's-Eye are the views the player picks, each named on screen
// (the rider view hides the rider). Look back and look at target last only
// while their keys are held; the saved view comes back on release.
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
