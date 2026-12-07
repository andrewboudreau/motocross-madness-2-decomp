// KrustyBikeCamera.cpp
//
// The camera that follows a racer through a race: it finds the race's view,
// plays the flyby over the network start, keeps the views and presets between
// cameras and takes the target point as it is while a replay is paused.

#include "Terrain.h"
#include "KrustyBikeCamera.h"
#include "D3DIMSoulTree.h"

#include "EventManager.h"
#include "BikeRaceCore.h"
#include "Wrecker.h"
#include "KrustyBikeCore.h"
#include "Tire.h"
#include "InputModifier.h"
#include "RaceMode.h"
#include "CameraState.h"

// The zero vector and the three unit axes; Tick passes the y axis to
// BuildOrientationBasis.
static Vector3 kVec3Zero = Vector3(0.0f, 0.0f, 0.0f);
static Vector3 kVec3XAxis = Vector3(1.0f, 0.0f, 0.0f);
static Vector3 kVec3YAxis = Vector3(0.0f, 1.0f, 0.0f);
static Vector3 kVec3ZAxis = Vector3(0.0f, 0.0f, 1.0f);

// A vector's x, read by value.
//! codegen: these two give retail's load order -> FOLLOW_CAMERA.md#vectorx-bikecameradot-and-krustycameradot
static inline float VectorX(const Vector3& v) { return v.x; }

// The dot product GetStateFiveFollowPoint uses.
static inline float KrustyCameraDot(const Vector3& a, const Vector3& b)
{
    return a.z * b.z + (VectorX(a) * b.x + a.y * b.y);
}

// Starts in the saved view; the eye position, view and field of view it
// starts with are the ones to resume.
KrustyBikeCamera::KrustyBikeCamera(int flags) : BikeCamera(flags)
{
    RestoreCameraState();
    SetCameraState(cameraState);
    krustyBike = NULL;
    raceView = NULL;
    widthKeysEnabled = 0;
    resumeEyePosition = eyePosition;
    savedCameraState = cameraState;
    resumeState = cameraState;
    savedFieldOfView = fieldOfView;
}

KrustyBikeCamera::~KrustyBikeCamera() {}

KrustyBikeCamera* KrustyBikeCamera::SetupFlyby(void* context, float fieldOfViewEaseRate, float distanceEaseRate,
                                                          float initialLookAhead, float initialFollowHeight, float initialYawOffset,
                                                          int capacity, int count, const int* list)
{
    if (!SetupBikeCamera(context, fieldOfViewEaseRate, distanceEaseRate, initialLookAhead, initialFollowHeight, initialYawOffset, capacity, count, list))
        return NULL;
    LoadCameraFile("FlybyCam.vue");
    return this;
}

// Ignores the controls while the game blocks the interface.
int KrustyBikeCamera::OnControlPress(ControlEvent* event, InputButtonState* entry)
{
    if (g_TrackGame->uiInteractionBlocked)
        return 0;
    return BikeCamera::OnControlPress(event, entry);
}

// Set while the network start view is showing.
static bool s_networkStartViewActive;

// Finds the race's view, by the event type, on first use. While the network
// start is pending it plays the flyby frames over the start grid (their basis
// set from the grid the first time), 2 above the local racer; once the start
// is over it returns to the saved view. Otherwise the follow camera runs.
//! nonmatching -> FOLLOW_CAMERA.md#krustybikecameratick
int KrustyBikeCamera::Tick(float frameTime)
{
    if (!raceView) {
        switch (g_TrackGame->mode.raceSettings.eventType) {
            case kEventNationals:
                raceView = g_TrackGame->nationalEvent->raceView;
                break;
            case kEventSupercross:
                raceView = g_TrackGame->supercrossEvent->raceView;
                break;
            case kEventStunt:
                raceView = g_TrackGame->quarryEvent->raceView;
                break;
            case kEventBaja:
            case kEventEnduro:
                raceView = g_TrackGame->bajaEnduroEvent->raceView;
                break;
            case kEventTag:
                raceView = g_TrackGame->tagEvent->raceView;
                break;
        }
    }
    if (raceView->networkStartPending) {
        Vector3 first;
        Vector3 second;
        if (!s_networkStartViewActive) {
            s_networkStartViewActive = true;
            raceView->WriteRelativePositions(&second, &first, g_TrackGame->bajaEnduroEvent, 0);
            FollowCamera::BuildOrientationBasis(&first, &kVec3YAxis);
        }
        raceView->WriteRelativePositions(&first, &second, g_TrackGame->bajaEnduroEvent, 0);
        first.y = raceView->localRacer->position.y + 2.0f;
        FollowCamera::PlayRecordedFrame(frameTime, &first);
        return 1;
    }
    if (s_networkStartViewActive) {
        s_networkStartViewActive = false;
        RestoreCameraState();
        SetCameraState(cameraState);
    }
    FollowCamera::Tick(frameTime);
    return 1;
}

// Keeps the point at least 3.5 above the ground, raising a downward follow
// pitch by the lift, and in series 3 and 4 no higher than 400.
void KrustyBikeCamera::ClampPositionAboveGround(Vector3* point)
{
    bool capped = g_TrackGame->mode.GetSelectedSeries() == 3 ||
                  g_TrackGame->mode.GetSelectedSeries() == 4;
    Vector3 ground = *point;
    subject->QueryGround(reinterpret_cast<Vec3*>(&ground), NULL, 0, NULL);
    float minimum = ground.y + 3.5f;
    if (minimum > point->y) {
        if (followPitch < 0.0f)
            followPitch = (minimum - point->y) / followDistance + followPitch;
        point->y = minimum;
    } else if (capped && point->y > 400.0f) {
        point->y = 400.0f;
    }
}

unsigned char KrustyBikeCamera::IsLookBackHeld()
{
    return g_TrackGame->controlInterface->IsControlDown(0x0B, kModifierAny);
}

// The target-view control, unless a shadow caster is the target; when the
// control is up the cached target point and heading are dropped. To enter
// the view, a followed racer must also be airborne, its rear wheel more than
// 2 above the ground, and not a remote racer.
unsigned char KrustyBikeCamera::IsTargetViewHeld()
{
    bool pressed;
    if (!targetCaster && g_TrackGame->controlInterface->IsControlDown(0x0A, kModifierAny)) {
        pressed = true;
    } else {
        pressed = false;
        targetPointCached = pressed;
        targetHeadingCached = pressed;
    }
    if (cameraState == kCameraLookAtTarget)
        return pressed;
    if (pressed && (!vehicleMode || (krustyBike->airborne &&
                                     krustyBike->rearWheel->penetration < -2.0f &&
                                     !krustyBike->isRemote)))
        return true;
    return false;
}

// The turn yaw from the zoom and the racer's turn rate: 0.42 of it outside
// the rider view, none when `flag` is set, no racer is followed or it has
// finished a single-player race; 0.55 of it in the rider view.
void KrustyBikeCamera::UpdateTurnYaw(bool flag)
{
    float ratio = fieldOfView / maxFieldOfView;
    if (cameraState != kCameraRider) {
        if (vehicleMode && !flag &&
            (!krustyBike->hasFinished || g_TrackGame->playerCount > 1))
            turnYaw = ratio * krustyBike->turnRate * 0.42f;
        else
            turnYaw = 0.0f;
    } else {
        turnYaw = ratio * krustyBike->turnRate * 0.55f;
    }
}

// Saves the presets while following a racer that has not crashed.
void KrustyBikeCamera::SaveCameraPreset()
{
    if (vehicleMode && !bike->crashState) {
        g_TrackGame->mode.savedCameraPitch = followPitch;
        g_TrackGame->mode.savedCameraYaw = followYaw;
        g_TrackGame->mode.savedCameraDistance = followDistance;
        g_TrackGame->mode.savedCameraFieldOfView = targetFieldOfView;
    }
}

// Restores the saved presets.
void KrustyBikeCamera::RestoreCameraPreset()
{
    followPitch = g_TrackGame->mode.savedCameraPitch;
    followYaw = g_TrackGame->mode.savedCameraYaw;
    followDistance = g_TrackGame->mode.savedCameraDistance;
    targetFieldOfView = g_TrackGame->mode.savedCameraFieldOfView;
}

// Restores the saved state.
void KrustyBikeCamera::RestoreCameraState()
{
    cameraState = g_TrackGame->mode.savedCameraState;
}

// Saves the state.
void KrustyBikeCamera::SaveCameraState()
{
    g_TrackGame->mode.savedCameraState = cameraState;
}

// Shows the view's name for 1.5 s; the look-back view has none.
void KrustyBikeCamera::ShowCameraStateName()
{
    TextQueueOverlay* target = g_TrackGame->eventManager->FindTextQueue();
    if (target && cameraState != kCameraLookBack) {
        char text[260];
        g_TrackGame->LoadResourceString(cameraState + 0x13B9, text, 0x80);
        TextQueueMessage message(text, 1.5f);
        target->ReplaceHeadMessage(&message);
    }
}

// As BikeCamera's, except that a paused replay takes the target point as it
// is.
Vector3 KrustyBikeCamera::GetStateFiveFollowPoint(float dt)
{
    Vector3 result;
    if (isCrashView) {
        bike->riderCharacter->modelNode->GetPositionIn(NULL, reinterpret_cast<Vec3*>(&result));
        if (targetDistance < 500.0f) {
            Vector3 lead = *reinterpret_cast<const Vector3*>(&bike->wrecker->rigidBody->velocity) * dt;
            lead = lead * (4.0f - targetDistance * 0.006f);
            result += lead;
        } else {
            result += *reinterpret_cast<const Vector3*>(&bike->wrecker->rigidBody->velocity) * dt;
        }
    } else if (raceView->replayPaused) {
        result = targetPoint;
    } else {
        float dot = KrustyCameraDot(GetTargetVelocity(), followHeading);
        float height = targetDistance * 0.009f + 1.0f;
        float ratio = fieldOfView / maxFieldOfView;
        float speed = vehicleMode ? vehicle->referenceSpeed : 180.0f;
        float lag = (1.0f - targetDistance * 0.00052631577f) * ratio;
        float distance = lag * (height * height * dot / speed) * 35.0f;
        Vector3 offset = followHeading * distance;
        result = Vector3(offset.x + targetPoint.x, offset.y + targetPoint.y, offset.z + targetPoint.z);
    }
    result.y += 3.0f;
    return result;
}

// As FollowCamera's, except that a paused or single-stepped replay takes the
// target point as it is.
Vector3 KrustyBikeCamera::SelectFollowPoint(int a, bool flag, float dt)
{
    Vector3 result;
    if (cameraState == kCameraBirdsEye) {
        if (overrideActive)
            result = cachedTarget;
        else
            result = GetStateFiveFollowPoint(dt);
    } else if (cameraState == kCameraLookAtTarget) {
        result = targetPoint;
        result.y += 3.0f;
    } else if (raceView->replayPaused || raceView->replayStepFrame) {
        result = targetPoint;
    } else if (flag) {
        result = ComputeLookAheadPoint(a, dt);
    } else {
        result = GetTargetPoint();
    }
    return result;
}
