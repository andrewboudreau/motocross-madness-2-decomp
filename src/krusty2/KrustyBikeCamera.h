// KrustyBikeCamera.h
//
// The camera that follows a racer through a race. It keeps its view and
// presets in the game's mode settings, so that they carry over from one
// camera to the next.
#ifndef KRUSTY_BIKE_CAMERA_H
#define KRUSTY_BIKE_CAMERA_H

#include "GameObject.h"

#include "BikeCamera.h"
#include "RaceView.h"

class KrustyBike;

class KrustyBikeCamera : public BikeCamera {
public:
    explicit KrustyBikeCamera(int flags);
    virtual ~KrustyBikeCamera();

    // BikeCamera's setup, then the "FlybyCam.vue" frames; returns this, or 0
    // when the setup failed.
    KrustyBikeCamera* SetupFlyby(RenderTarget* context, float fieldOfViewEaseRate, float distanceEaseRate, float initialLookAhead,
                                            float initialFollowHeight, float initialYawOffset, int capacity, int count,
                                            const int* list);

    virtual int Tick(float frameTime);

    virtual int OnControlPress(ControlEvent* event, InputButtonState* entry);
    virtual Vector3 GetStateFiveFollowPoint(float dt);
    virtual void UpdateTurnYaw(bool flag);
    virtual Vector3 SelectFollowPoint(int a, bool flag, float dt);
    virtual void ClampPositionAboveGround(Vector3* point);
    virtual unsigned char IsLookBackHeld();
    virtual unsigned char IsTargetViewHeld();
    virtual void ShowCameraStateName();
    virtual void SaveCameraPreset();
    virtual void RestoreCameraPreset();
    virtual void SaveCameraState();
    virtual void RestoreCameraState();

    // Follows `racer` (KrustyBikeCameraFollow.h, which BikeRace::AimCamera and
    // the quarry loader include).
    void StartFollowing(KrustyBike* racer);

    KrustyBike* krustyBike;          // the followed racer
    BikeRace* raceView;
};

#endif
