#include "../krusty2/broadphase/Terrain.h"
#include "KrustyBikeCamera.h"
#include "D3DIMSoulTree.h"

#include "EventManager.h"
#include "BikeRaceCore.h"
#include "Wrecker.h"
#include "../krusty2/vehicle/KrustyBikeCore.h"
#include "../krusty2/tire/Tire.h"
#include "InputModifier.h"
#include "RaceMode.h"
#include "CameraState.h"

// The four Math3D vector constants (.CRT$XCU 159-162, initialisers
// 0x004986b0..0x004987eb, after the last method): 0x0067c3c8, 0x0067c3d8,
// 0x0067c3e8 and 0x0067c3b8. Slot 10 passes the y axis to FollowCamera
// slot 46.
static Vector3 kVec3Zero = Vector3(0.0f, 0.0f, 0.0f);
static Vector3 kVec3XAxis = Vector3(1.0f, 0.0f, 0.0f);
static Vector3 kVec3YAxis = Vector3(0.0f, 1.0f, 0.0f);
static Vector3 kVec3ZAxis = Vector3(0.0f, 0.0f, 1.0f);

// By-value read of a vector's x; slot 34's dot product needs it for retail's
// load order, as in BikeCamera.cpp.
static inline float VectorX(const Vector3& v) { return v.x; }

// The inline dot product slot 34 uses; the grouping gives retail's y, x, z order.
static inline float KrustyCameraDot(const Vector3& a, const Vector3& b) {
    return a.z * b.z + (VectorX(a) * b.x + a.y * b.y);
}

// 0x00497cb0: restores the saved state (slot 62) and applies it; virtual
// calls in a constructor bind statically.
KrustyBikeCamera::KrustyBikeCamera(int flags) : BikeCamera(flags) {
    RestoreCameraState();
    SetCameraState(cameraState);
    krustyBike = 0;
    raceView = 0;
    widthKeysEnabled = 0;
    resumeEyePosition = eyePosition;
    savedCameraState = cameraState;
    resumeState = cameraState;
    savedFieldOfView = fieldOfView;
}

// 0x00497d80: an explicit empty destructor.
KrustyBikeCamera::~KrustyBikeCamera() {}

// 0x00497d90
KrustyBikeCamera* KrustyBikeCamera::SetupFlyby(void* context, float fieldOfViewEaseRate, float distanceEaseRate,
                                                          float initialLookAhead, float initialFollowHeight, float initialYawOffset,
                                                          int capacity, int count, const int* list) {
    if (!SetupBikeCamera(context, fieldOfViewEaseRate, distanceEaseRate, initialLookAhead, initialFollowHeight, initialYawOffset, capacity, count, list))
        return 0;
    LoadCameraFile("FlybyCam.vue");
    return this;
}

// 0x00497df0: the FollowCamera search, unless the global +0x3430 blocks it.
int KrustyBikeCamera::OnControlPress(ControlEvent* event, InputButtonState* entry) {
    if (g_TrackGame->uiInteractionBlocked)
        return 0;
    return BikeCamera::OnControlPress(event, entry);
}

// 0x0067c3f4 (.bss byte): set while the network start view is active.
static bool s_networkStartViewActive;

// 0x00497e20: picks the view by the global event type on first use. While the view has its
// network start pending it drives FollowCamera slots 46 (once, with the y axis) and 47 from
// it; otherwise it leaves that mode, restoring the state, and runs FollowCamera slot 10.
// Not exact (register rotation from the second 0x004210f0 call on; docs/FOLLOW_CAMERA.md).
// Everything up to that call matches. From there to the end VC6 rotates the scratch
// registers: retail builds the arguments in ecx/eax/edx exactly like the first call
// (and uses edx, ecx, eax in the tail); VC6 uses ecx/eax/edx/ecx (eax, eax, edx in the
// tail). A virtual view of the first call fixes every later register, so retail has
// exactly one more live temporary at that direct call. The forms tried are listed in
// docs/FOLLOW_CAMERA.md.
int KrustyBikeCamera::Tick(float frameTime) {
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

// 0x00497fa0: keeps the point at least 3.5 above the subject's ground height
// (easing +0x22c when it lifts it), and in modes 3 and 4 no higher than 400.
void KrustyBikeCamera::ClampPositionAboveGround(Vector3* point) {
    bool capped = g_TrackGame->mode.GetSelectedSeries() == 3 ||
                  g_TrackGame->mode.GetSelectedSeries() == 4;
    Vector3 ground = *point;
    subject->QueryGround(reinterpret_cast<TerrainVec3*>(&ground), 0, 0, 0);
    float minimum = ground.y + 3.5f;
    if (minimum > point->y) {
        if (followPitch < 0.0f)
            followPitch = (minimum - point->y) / followDistance + followPitch;
        point->y = minimum;
    } else if (capped && point->y > 400.0f) {
        point->y = 400.0f;
    }
}

// 0x00498080
unsigned char KrustyBikeCamera::IsLookBackHeld() {
    return g_TrackGame->controlInterface->IsControlDown(0x0B, kModifierAny);
}

// 0x004980a0: input 0x0a (unless +0x38c) clears +0x391/+0x392 when absent;
// outside state 7 it also needs the bike's +0x108, its axis below -2 and no
// +0x735 in vehicle mode.
unsigned char KrustyBikeCamera::IsTargetViewHeld() {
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

// 0x00498130: +0x308 from the fov/zoom ratio and the bike's +0x43c.
void KrustyBikeCamera::UpdateTurnYaw(bool flag) {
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

// 0x004981d0: saves the presets while in vehicle mode with the bike idle.
void KrustyBikeCamera::SaveCameraPreset() {
    if (vehicleMode && !bike->crashState) {
        g_TrackGame->mode.savedCameraPitch = followPitch;
        g_TrackGame->mode.savedCameraYaw = followYaw;
        g_TrackGame->mode.savedCameraDistance = followDistance;
        g_TrackGame->mode.savedCameraFieldOfView = targetFieldOfView;
    }
}

// 0x00498230: restores the saved presets.
void KrustyBikeCamera::RestoreCameraPreset() {
    followPitch = g_TrackGame->mode.savedCameraPitch;
    followYaw = g_TrackGame->mode.savedCameraYaw;
    followDistance = g_TrackGame->mode.savedCameraDistance;
    targetFieldOfView = g_TrackGame->mode.savedCameraFieldOfView;
}

// 0x00498280: restores the saved state.
void KrustyBikeCamera::RestoreCameraState() {
    cameraState = g_TrackGame->mode.savedCameraState;
}

// 0x004982a0: saves the state.
void KrustyBikeCamera::SaveCameraState() {
    g_TrackGame->mode.savedCameraState = cameraState;
}

// 0x004982c0: shows the state's name (string 0x13b9 + state) for 1.5 s,
// except in state 6.
void KrustyBikeCamera::ShowCameraStateName() {
    TextQueueOverlay* target = g_TrackGame->eventManager->FindTextQueue();
    if (target && cameraState != kCameraLookBack) {
        char text[260];
        g_TrackGame->LoadResourceString(cameraState + 0x13B9, text, 0x80);
        TextQueueMessage message(text, 1.5f);
        target->ReplaceHeadMessage(&message);
    }
}

// 0x00498340: BikeCamera slot 34 (0x00417050) with a raw-target case while
// the +0x3b8 view's +0x3f8 flag is set.
Vector3 KrustyBikeCamera::GetStateFiveFollowPoint(float dt) {
    Vector3 result;
    if (isCrashView) {
        bike->riderCharacter->modelNode->GetPositionIn(0, reinterpret_cast<Vec3*>(&result));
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

// 0x004985b0: FollowCamera slot 48 plus a raw-target case while the +0x3b8
// view flags are set.
Vector3 KrustyBikeCamera::SelectFollowPoint(int a, bool flag, float dt) {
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
