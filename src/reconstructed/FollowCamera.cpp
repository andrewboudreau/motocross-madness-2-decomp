#include "../krusty2/visibility/VisibilityClipper.h"
#include "../krusty2/broadphase/Terrain.h"
#include "FollowCamera.h"

#include "DebugAlloc.h"
#include "KeyboardDevice.h"
#include "TextureMap.h"
#include "ResourceEntry.h"
#include "InputModifier.h"

#include <stdio.h>
#include <string.h>
#include "CameraState.h"
#include "DIKeyCodes.h"

// FollowCam.cpp's per-file vector constants: 0x0065b448, 0x0065b458,
// 0x0065b468 and 0x0065b438, initialised by 0x00466f10..0x004670fb
// (.CRT$XCU entries 113-116). Only FollowCam.cpp code reads them. Not const:
// slot 49 passes them to D3DRMVectorRotate, which takes LPD3DVECTOR.
static Vector3 kVec3Zero = Vector3(0.0f, 0.0f, 0.0f);
static Vector3 kVec3XAxis = Vector3(1.0f, 0.0f, 0.0f);
static Vector3 kVec3YAxis = Vector3(0.0f, 1.0f, 0.0f);
static Vector3 kVec3ZAxis = Vector3(0.0f, 0.0f, 1.0f);

// D3D_OVERLOADS-style D3DVECTOR operators that MatrixUtil.h's Vector3 lacks
// (file-local, as in BikeRace.cpp and RaceStatus.cpp).
// Slot 49 needs both: scaling in place (fmul into the same vector) and a sum
// built through the constructor.
static inline Vector3& operator*=(Vector3& v, float scale) {
    v.x *= scale;
    v.y *= scale;
    v.z *= scale;
    return v;
}

static inline Vector3 operator+(const Vector3& a, const Vector3& b) {
    return Vector3(a.x + b.x, a.y + b.y, a.z + b.z);
}

// Slots 45 and 50 also subtract.
static inline Vector3& operator-=(Vector3& v, const Vector3& other) {
    v.x -= other.x;
    v.y -= other.y;
    v.z -= other.z;
    return v;
}

static inline Vector3 operator-(const Vector3& a, const Vector3& b) {
    return Vector3(a.x - b.x, a.y - b.y, a.z - b.z);
}

// 0x00462ee0. Not exact (100 of 564 bytes, 569 compiled: the volatile accesses
// model retail's decoded write order before a guarded destination faults;
// the plain store list reaches 511/564 but writes later fields first.
// docs/FOLLOW_CAMERA_CONSTRUCTOR.md, docs/FOLLOW_CAMERA.md forms tried)
// Virtual calls in a constructor bind statically, so slot 71 is a direct call.
FollowCamera::FollowCamera(int flags) : PCCamera(flags) {
    isPlaced = 0;
    targetPoint = kVec3Zero;
    cachedTarget = kVec3Zero;
    worldYaw = 0;
    targetDistance = 0;
    // These explicit accesses preserve the observed writes before a guarded
    // destination faults. They do not establish original volatile member types.
    volatile FollowCamera* ordered = this;
    ordered->followHeading.x = kVec3ZAxis.x;
    ordered->followHeading.y = kVec3ZAxis.y;
    float headingZ = kVec3ZAxis.z;
    ordered->points = 0;
    ordered->isCrashView = 0;
    ordered->followHeading.z = headingZ;
    lift = 0;
    lookAheadDistance = 27.0f;
    targetFieldOfView = fieldOfView;
    state4FieldOfView = fieldOfView;
    fieldOfViewEase = 0;
    subject = 0;
    targetEaseX = 0;
    targetEaseY = 0;
    targetEaseZ = 0;
    positionEaseX = 0;
    positionEaseY = 0;
    positionEaseZ = 0;
    distanceEase = 0;
    fovKeysEnabled = 0;
    overrideActive = 0;
    isMovingTarget = 0;
    ordered->isSettled = 0;
    ordered->pointCapacity = 0;
    pointCount = 0;
    followHeight = 7.0f;
    subjectCellSize = 3.0f;
    cameraState = kCameraChase;
    SetCameraState(kCameraChase);
    resumeEyePosition = eyePosition;
    savedCameraState = cameraState;
    resumeState = cameraState;
    savedFieldOfView = fieldOfView;
    initialDistance = followDistance;
    initialPitch = followPitch;
    initialYaw = followYaw;
    resumeFieldOfView = fieldOfView;
    settleChecked = 0;
    wasWide = 0;
    stateCount = 0;
    stateIndex = 0;
    blendClock = 0;
    turnYaw = 0;
    isBlending = 0;
    recordsPerSecond = 15.0f;
    frameTime = 0;
    distanceFovMinimum = 10.0f;
    distanceForMinimumFov = 280.0f;
    distanceFovMaximum = 70.0f;
    distanceForMaximumFov = 20.0f;
}

// 0x00463140: Camera slot 8, then the +0x294/+0x298 values, presets, the
// point table and the state list (states 5-7 and values outside 0..7 are
// dropped); releases itself when no state is left.
FollowCamera* FollowCamera::SetupFollowCamera(void* context, float fieldOfViewEaseRate, float distanceEaseRate,
                                                  float initialLookAhead, float initialFollowHeight, float initialYawOffset,
                                                  int capacity, int count, const int* list) {
    if (!Camera::SetRenderContext(context))
        return 0;
    fieldOfViewEase = new(__FILE__, 0x78) FollowCameraEase(fieldOfView, fieldOfViewEaseRate);
    distanceEase = new(__FILE__, 0x79) FollowCameraEase(followDistance, distanceEaseRate);
    lookAheadDistance = initialLookAhead;
    defaultFollowHeight = initialFollowHeight;
    followHeight = initialFollowHeight;
    pointCapacity = capacity;
    if (capacity > 0) {
        points = new(__FILE__, 0x88) FollowCameraPoint[capacity];
        for (int i = 0; i < pointCapacity; i++) {
            points[i].position = kVec3Zero;
            points[i].distanceRate = 0.0f;
            points[i].raiseRate = 0.0f;
            points[i].lowerRate = 0.0f;
            points[i].tiltRate = 0.0f;
            points[i].yawRate = 0.0f;
            points[i].screenPoint = kVec3Zero;
        }
    }
    yawOffset = initialYawOffset;
    stateCount = count;
    int kept = 0;
    for (int j = 0; j < count; j++) {
        int entry = list[j];
        if (entry < 0 || entry >= 8 || entry == 6 || entry == 7 || entry == 5)
            stateCount--;
        else
            states[kept++] = entry;
    }
    if (stateCount <= 0) {
        Release();
        return 0;
    }
    return this;
}

// 0x00463350 (scalar deleting wrapper 0x00463120): frees the owned values,
// then the Camera destructor (PCCamera's is implicit).
FollowCamera::~FollowCamera() {
    if (points)
        delete[] points;
    if (targetEaseX)
        delete targetEaseX;
    if (targetEaseY)
        delete targetEaseY;
    if (targetEaseZ)
        delete targetEaseZ;
    if (positionEaseX)
        delete positionEaseX;
    if (positionEaseY)
        delete positionEaseY;
    if (positionEaseZ)
        delete positionEaseZ;
    if (fieldOfViewEase)
        delete fieldOfViewEase;
    if (distanceEase)
        delete distanceEase;
}

// 0x00463450
bool FollowCamera::SetTableEntry(int index, const Vector3* position, const float* distanceRate,
                                 const float* raiseRate, const float* lowerRate, const float* tiltRate,
                                 const float* yawRate) {
    if (index < pointCount) {
        if (position)
            points[index].position = *position;
        if (distanceRate)
            points[index].distanceRate = *distanceRate;
        if (raiseRate)
            points[index].raiseRate = *raiseRate;
        if (lowerRate)
            points[index].lowerRate = *lowerRate;
        if (tiltRate)
            points[index].tiltRate = *tiltRate;
        if (yawRate)
            points[index].yawRate = *yawRate;
        return true;
    }
    return false;
}

// 0x00463520
bool FollowCamera::AppendTableEntry(const Vector3& position, float distanceRate, float raiseRate,
                                    float lowerRate, float tiltRate, float yawRate) {
    if (pointCount < pointCapacity) {
        points[pointCount].position = position;
        points[pointCount].distanceRate = distanceRate;
        points[pointCount].raiseRate = raiseRate;
        points[pointCount].lowerRate = lowerRate;
        points[pointCount].tiltRate = tiltRate;
        points[pointCount].yawRate = yawRate;
        pointCount++;
        return true;
    }
    return false;
}

// 0x00463600
void FollowCamera::SetSubject(Terrain* newSubject) {
    subject = newSubject;
    subjectCellSize = newSubject->gridCellSize;
}

// 0x00463620: only while the two points are within a tenth of Camera's
// +0x1c4/+0x1c8 in x and y, eases +0x220 toward a target that shrinks with
// the source height (capped at 335), keeping it at 20 or more.
void FollowCamera::UpdateFollowDistance(const Vector3& from, const Vector3& to, float dt) {
    if (to.x - from.x < targetWidth * 0.1f && to.y - from.y < targetHeight * 0.1f) {
        float height = FollowCameraMin(from.z, 335.0f);
        float target = followDistance - (height - 15.0f) * dt * 0.028f;
        followDistance = distanceEase->Update(target, dt);
        if (followDistance < 20.0f)
            followDistance = 20.0f;
    }
}

// Inlined by slot 38: the yaw turns and wraps to [-pi, pi]; the pitch tilts
// and is clamped to +-1.55. Retail negates the step before adding it, which
// an argument expression reproduces and `-=` does not.
inline void FollowCameraTurn(float& angle, float step) {
    angle += step;
    if (angle > 3.1415927f)
        angle -= 6.2831855f;
    else if (angle < -3.1415927f)
        angle += 6.2831855f;
}

inline void FollowCameraTilt(float& angle, float step) {
    angle += step;
    if (angle > 1.55f)
        angle = 1.55f;
    else if (angle < -1.55f)
        angle = -1.55f;
}

// 0x004636e0: projects every table entry. The first one off screen (0x0052f340
// returns 0) steers the camera: +0x220 grows by its +0x0c rate and eases
// through the +0x298 value, then the returned code turns the yaw at +0x234
// (codes 1/2, wrapped to [-pi, pi]), changes +0x2d4 (codes 4/8) and, when
// `pitch` is set, the pitch at +0x22c (code 4, clamped to +-1.55). With every
// entry on screen, the two nearest screen points (by depth) go to slot 73.
void FollowCamera::SteerToKeepPointsOnScreen(float dt, bool blend, bool pitch) {
    if (pointCount == 0)
        return;
    Vector3 nearest = Vector3(0.0f, 0.0f, FLT_MAX);
    Vector3 second;
    for (int i = 0; i < pointCount; i++) {
        unsigned int code;
        if (!g_visibilityClipper->ProjectPoint(
                this,
                reinterpret_cast<const VisibilityMatrix*>(screenMatrix),
                reinterpret_cast<const VisibilityBoxVec*>(&points[i].position),
                reinterpret_cast<VisibilityBoxVec*>(&points[i].screenPoint),
                &code)) {
            followDistance += dt * points[i].distanceRate;
            followDistance = distanceEase->Update(followDistance, dt);
            switch (code) {
                case 1:
                    FollowCameraTurn(followYaw, -(dt * points[i].yawRate));
                    break;
                case 2:
                    FollowCameraTurn(followYaw, dt * points[i].yawRate);
                    break;
                case 4:
                    followHeight += dt * points[i].raiseRate;
                    if (pitch) {
                        FollowCameraTilt(followPitch, -(dt * points[i].tiltRate));
                    }
                    break;
                case 8:
                    followHeight -= dt * points[i].lowerRate;
                    break;
            }
            return;
        }
        if (points[i].screenPoint.z <= nearest.z) {
            second = nearest;
            nearest = points[i].screenPoint;
        } else if (points[i].screenPoint.z < second.z) {
            second = points[i].screenPoint;
        }
    }
    if (pointCount > 1 && blend)
        UpdateFollowDistance(nearest, second, dt);
}

// 0x004639f0: with a non-empty table, entry 0 takes the target point before
// slot 38 runs.
void FollowCamera::SteerToKeepTargetOnScreen(float dt) {
    if (pointCount > 0) {
        SetTableEntry(0, &targetPoint, 0, 0, 0, 0, 0);
        SteerToKeepPointsOnScreen(dt, 0, 0);
    }
}

// Slot 45's input queries go through the game's ControlInterface each time.
// Macros, not inline functions: with inline helpers VC6 runs out of inline
// budget in slot 45 and calls the Vector3 constructor out of line.
#define FOLLOWCAMERA_CONTROLS() (g_TrackGame->controlInterface)
static inline FollowCameraJoystickDeviceView* FollowCameraJoystick(ControlInterface* controls) {
    return (FollowCameraJoystickDeviceView*)controls->activeJoystick;
}
#define FOLLOWCAMERA_KEY(control) (FOLLOWCAMERA_CONTROLS()->IsDeviceButtonDown((control), 0, kModifierAny, 0))

// Slot 45's reverse keys subtract the step instead (fsubr).
inline void FollowCameraTurnBack(float& angle, float step) {
    angle -= step;
    if (angle > 3.1415927f)
        angle -= 6.2831855f;
    else if (angle < -3.1415927f)
        angle += 6.2831855f;
}

inline void FollowCameraTiltBack(float& angle, float step) {
    angle -= step;
    if (angle > 1.55f)
        angle = 1.55f;
    else if (angle < -1.55f)
        angle = -1.55f;
}

// 0x00463a30. Inactive: clears +0x274. With the override on and +0x26c set
// (slot 23), the keys and the joystick move the cached target (+0x2a8);
// otherwise, outside states 3, 6 and 7, state 5 moves the camera position
// (+0x170) and the other states turn the pitch (+0x22c, +-1.55), the yaw
// (+0x234, wrapped to +-pi) and the distance (+0x220, at least 7). Steps are
// 300 or 30 units per second; below distance 50 the turn rate grows by
// 3 - 0.04 * distance. Returns whether the camera moved.
// Confirmed: every exit, the override arm's included, returns `moved` from
// bl (`mov al, bl`), and the early exits jump to the shared exit 0x004649fe;
// after testing the joystick retail reloads it for the call (mov edx, ecx;
// mov ecx, [edx+0xc]). Inferred from VC6 SP3: the arms fall through to one
// `return moved` and a nonzero joystick axis leaves through `done` (a
// `return` in the override arm folds to xor al, al); the pov values are
// declared inside each joystick block (wider scope reuses the tested
// register); and the override arm restates `moved = false` (moving the
// target is not a camera move): without that second definition `moved`
// loses ebx to the 1.55 clamp constant and goes to a frame slot.
bool FollowCamera::ProcessCameraInput(bool active, float dt) {
    bool moved = false;
    if (active) {
        if (overrideActive && isMovingTarget) {
            moved = false;
            float speed = dt * 300.0f;
            isSettled = 0;
            if (FOLLOWCAMERA_KEY(0x48))
                cachedTarget.y += speed;
            if (FOLLOWCAMERA_KEY(0x50) && targetDistance > 0.0f)
                cachedTarget.y -= speed;
            if (FOLLOWCAMERA_KEY(0x4b))
                cachedTarget -= Vector3(viewMatrix(0, 0), viewMatrix(1, 0), viewMatrix(2, 0)) * speed;
            if (FOLLOWCAMERA_KEY(0x4d))
                cachedTarget += Vector3(viewMatrix(0, 0), viewMatrix(1, 0), viewMatrix(2, 0)) * speed;
            if (FOLLOWCAMERA_KEY(0x4a) || FOLLOWCAMERA_KEY(0x0c))
                cachedTarget += speed * viewDirection;
            if ((FOLLOWCAMERA_KEY(0x4e) || FOLLOWCAMERA_KEY(0x0d)) && targetDistance > 0.0)
                cachedTarget -= speed * viewDirection;
            if (FOLLOWCAMERA_CONTROLS()->activeJoystick) {
                float x;
                float y;
                if (FollowCameraJoystick(FOLLOWCAMERA_CONTROLS())
                        ->GetPovDirection(0, &x, &y)) {
                    if (targetDistance > 0.0f)
                        cachedTarget.y += y * speed;
                    Vector3 side(viewMatrix(0, 0), viewMatrix(1, 0), viewMatrix(2, 0));
                    float xs = x * speed;
                    cachedTarget += side * xs;
                    if (x != 0.0f || y != 0.0f)
                        goto done;
                }
                if (FOLLOWCAMERA_CONTROLS()->IsDeviceButtonDown(2, 2, kModifierCtrl, 0))
                    cachedTarget += speed * viewDirection;
                if (FOLLOWCAMERA_CONTROLS()->IsDeviceButtonDown(3, 2, kModifierCtrl, 0) && targetDistance > 0.0)
                    cachedTarget -= speed * viewDirection;
            }
        } else if (cameraState != kCameraRider && cameraState != kCameraLookBack && cameraState != kCameraLookAtTarget) {
            float turn = dt * 30.0f;
            float speed = dt * 300.0f;
            if (cameraState == kCameraBirdsEye) {
                if (FOLLOWCAMERA_KEY(0x48)) {
                    eyePosition.y += speed;
                    moved = true;
                }
                if (FOLLOWCAMERA_KEY(0x50) && targetDistance > 6.5f) {
                    eyePosition.y -= speed;
                    moved = true;
                }
                if (FOLLOWCAMERA_KEY(0x4b)) {
                    eyePosition -= Vector3(viewMatrix(0, 0), viewMatrix(1, 0), viewMatrix(2, 0)) * speed;
                    moved = true;
                }
                if (FOLLOWCAMERA_KEY(0x4d)) {
                    eyePosition += Vector3(viewMatrix(0, 0), viewMatrix(1, 0), viewMatrix(2, 0)) * speed;
                    moved = true;
                }
                if (FOLLOWCAMERA_KEY(0x4a) || FOLLOWCAMERA_KEY(0x0c)) {
                    eyePosition -= speed * viewDirection;
                    moved = true;
                }
                if ((FOLLOWCAMERA_KEY(0x4e) || FOLLOWCAMERA_KEY(0x0d)) && targetDistance > 6.5f) {
                    eyePosition += speed * viewDirection;
                    moved = true;
                }
                if (FOLLOWCAMERA_CONTROLS()->activeJoystick) {
                    float x;
                    float y;
                    if (FollowCameraJoystick(FOLLOWCAMERA_CONTROLS())
                            ->GetPovDirection(0, &x, &y)) {
                        if (targetDistance > 6.5f)
                            eyePosition.y += y * speed;
                        Vector3 side(viewMatrix(0, 0), viewMatrix(1, 0), viewMatrix(2, 0));
                        float xs = x * speed;
                        eyePosition += side * xs;
                        if (x != 0.0 || y != 0.0f)
                            moved = true;
                        if (x != 0.0f || y != 0.0f)
                            goto done;
                    }
                    if (FOLLOWCAMERA_CONTROLS()->IsDeviceButtonDown(2, 2, kModifierCtrl, 0)) {
                        eyePosition -= speed * viewDirection;
                        moved = true;
                    }
                    if (FOLLOWCAMERA_CONTROLS()->IsDeviceButtonDown(3, 2, kModifierCtrl, 0) && targetDistance > 6.5f) {
                        eyePosition += speed * viewDirection;
                        moved = true;
                    }
                }
            } else {
                if (FOLLOWCAMERA_KEY(0x48)) {
                    if (followDistance < 50.0)
                        FollowCameraTilt(followPitch, (3.0f - followDistance * 0.04f) * turn * 0.01745329f);
                    else
                        FollowCameraTilt(followPitch, turn * 0.01745329f);
                    moved = true;
                }
                if (FOLLOWCAMERA_KEY(0x50)) {
                    if (followDistance < 50.0)
                        FollowCameraTilt(followPitch, (3.0f - followDistance * 0.04f) * turn * -0.01745329f);
                    else
                        FollowCameraTiltBack(followPitch, turn * 0.01745329f);
                    moved = true;
                }
                if (FOLLOWCAMERA_KEY(0x4b)) {
                    if (followDistance < 50.0)
                        FollowCameraTurn(followYaw, (3.0f - followDistance * 0.04f) * turn * 0.01745329f);
                    else
                        FollowCameraTurn(followYaw, turn * 0.01745329f);
                    moved = true;
                }
                if (FOLLOWCAMERA_KEY(0x4d)) {
                    if (followDistance < 50.0)
                        FollowCameraTurn(followYaw, (3.0f - followDistance * 0.04f) * turn * -0.01745329f);
                    else
                        FollowCameraTurnBack(followYaw, turn * 0.01745329f);
                    moved = true;
                }
                if (FOLLOWCAMERA_KEY(0x4a) || FOLLOWCAMERA_KEY(0x0c)) {
                    followDistance += turn;
                    if (followDistance < 7.0f)
                        followDistance = 7.0f;
                    moved = true;
                }
                if (FOLLOWCAMERA_KEY(0x4e) || FOLLOWCAMERA_KEY(0x0d)) {
                    followDistance -= turn;
                    if (followDistance < 7.0f)
                        followDistance = 7.0f;
                    moved = true;
                }
                if (FOLLOWCAMERA_CONTROLS()->activeJoystick) {
                    float x;
                    float y;
                    if (FollowCameraJoystick(FOLLOWCAMERA_CONTROLS())
                            ->GetPovDirection(0, &x, &y)) {
                        if (followDistance < 50.0)
                            FollowCameraTilt(followPitch, (3.0f - followDistance * 0.04f) * y * turn * 0.01745329f);
                        else
                            FollowCameraTilt(followPitch, y * turn * 0.01745329f);
                        if (followDistance < 50.0)
                            FollowCameraTurn(followYaw, (3.0f - followDistance * 0.04f) * x * turn * -0.01745329f);
                        else
                            FollowCameraTurn(followYaw, x * turn * -0.01745329f);
                        if (x != 0.0 || y != 0.0f)
                            moved = true;
                        if (x != 0.0f || y != 0.0f)
                            goto done;
                    }
                    if (FOLLOWCAMERA_CONTROLS()->IsDeviceButtonDown(2, 2, kModifierCtrl, 0)) {
                        followDistance += turn;
                        if (followDistance < 7.0f)
                            followDistance = 7.0f;
                        moved = true;
                    }
                    if (FOLLOWCAMERA_CONTROLS()->IsDeviceButtonDown(3, 2, kModifierCtrl, 0)) {
                        followDistance -= turn;
                        if (followDistance < 7.0f)
                            followDistance = 7.0f;
                        moved = true;
                    }
                }
            }
        } else {
            isSettled = 1;
        }
    } else {
        isSettled = 0;
    }
done:
    return moved;
}

// Strong semantic reconstruction, but not a clang smoke target.
void FollowCamera::SetOverrideActive(unsigned char value) {
    overrideActive = value;

    if (value) {
        int current = cameraState;

        if (current != 5) {
            savedCameraState = current;
            savedFieldOfView = targetFieldOfView;
            cameraState = kCameraBirdsEye;
        }

        isMovingTarget = 0;
    } else {
        cameraState = savedCameraState;
        targetFieldOfView = savedFieldOfView;
    }
}

// 0x00464a10: the target point.
Vector3 FollowCamera::GetTargetPoint() {
    Vector3 result = targetPoint;
    return result;
}

// 0x00464a40: the target point raised by 3 (as slot 68 uses it).
Vector3 FollowCamera::GetStateFiveFollowPoint(float) {
    Vector3 result = targetPoint;
    result.y += 3.0f;
    return result;
}

// 0x00464a80: the point the camera follows, by state.
Vector3 FollowCamera::SelectFollowPoint(int a, bool flag, float dt) {
    Vector3 result;
    if (cameraState == kCameraBirdsEye) {
        if (overrideActive)
            result = cachedTarget;
        else
            result = GetStateFiveFollowPoint(dt);
    } else if (cameraState == kCameraLookAtTarget) {
        result = targetPoint;
        result.y += 3.0f;
    } else if (flag) {
        result = ComputeLookAheadPoint(a, dt);
    } else {
        result = GetTargetPoint();
    }
    return result;
}

// 0x00464b30: in states 5 and 7 the camera keeps its position. Orbiting, the
// +0x29c direction is pitched about its horizontal normal (by +0x22c, scaled
// by its y and at least 0.8) and turned about y by +0x234 + +0x308, then
// pushed +0x220 back from the target point (state 3 takes slot 50 instead);
// outside state 6 that also snapshots the presets and +0x23c. Otherwise
// +0x23c is re-based when it dropped below -8, then slot 40 runs and the camera
// sits +0x220 behind `base` at yaw +0x234 + +0x23c, raised by +0x2d4.
Vector3 FollowCamera::ComputeCameraPosition(bool orbit, const Vector3& base, float dt) {
    Vector3 result;
    if (cameraState == kCameraBirdsEye || cameraState == kCameraLookAtTarget) {
        result = eyePosition;
    } else if (orbit) {
        float yaw = turnYaw + followYaw;
        if (cameraState != kCameraRider) {
            Vector3 axis;
            axis.x = followHeading.z;
            axis.y = 0.0f;
            axis.z = -followHeading.x;
            float pitch;
            if (followHeading.y == 0.0f) {
                pitch = followPitch;
            } else {
                float scaled = followPitch * followHeading.y;
                if (scaled > 0.8f)
                    pitch = scaled;
                else
                    pitch = 0.8f;
            }
            D3DRMVectorRotate(&result, &followHeading, &axis, pitch);
            Vector3 turned;
            D3DRMVectorRotate(&turned, &result, &kVec3YAxis, yaw);
            turned *= -followDistance;
            result = turned + targetPoint;
        } else {
            result = GetOnboardEyePosition();
        }
        if (!isCrashView && cameraState != kCameraLookBack) {
            savedDistance = followDistance;
            savedPitch = followPitch;
            savedYaw = followYaw;
            worldYaw = yaw - 16.0f;
        }
    } else {
        if (worldYaw < -8.0f) {
            followHeight = defaultFollowHeight;
            worldYaw = worldYaw + 16.0f;
            if (worldYaw < 0.0f) {
                followPitch = 0.0f;
                followYaw = 0.0f;
                if (worldYaw < -1.5707964f)
                    worldYaw = yawOffset - 3.1415927f;
                else
                    worldYaw = -yawOffset;
            } else if (worldYaw > 1.5707964f) {
                worldYaw = 3.1415927f - yawOffset;
            } else {
                worldYaw = yawOffset;
            }
            worldYaw += GetCrashYaw();
            if (worldYaw >= 6.2831855f)
                worldYaw -= 6.2831855f;
            distanceEase->Set(followDistance, FLT_MAX);
        }
        SteerToKeepTargetOnScreen(dt);
        Vector3 direction;
        D3DRMVectorRotate(&direction, &kVec3ZAxis, &kVec3YAxis,
                          followYaw + worldYaw);
        direction *= -followDistance;
        Vector3 position = direction + base;
        result = position;
        result.y = position.y + followHeight;
    }
    return result;
}

// 0x00464e80 and 0x00464e90 (slots 53, 54 and 58-62 share the empty body).
void FollowCamera::ClampPositionAboveGround(Vector3*) {}

void FollowCamera::HideSubject() {}
void FollowCamera::ShowSubject() {}
void FollowCamera::ShowCameraStateName() {}
void FollowCamera::SaveCameraPreset() {}
void FollowCamera::RestoreCameraPreset() {}
void FollowCamera::SaveCameraState() {}
void FollowCamera::RestoreCameraState() {}

// 0x00464ea0 and 0x00464ec0: slot 5 of the interface behind the 0x0056e26c
// object, with codes 0x38 and 0x2a.
unsigned char FollowCamera::IsLookBackHeld() {
    return g_TrackGame->controlInterface->keyboard->IsButtonDown(DIK_LMENU, kModifierAny, 0);
}

unsigned char FollowCamera::IsTargetViewHeld() {
    return g_TrackGame->controlInterface->keyboard->IsButtonDown(DIK_LSHIFT, kModifierAny, 0);
}

// 0x00464ee0 and 0x00464f70: feed a vector into the +0x27c..+0x284 and
// +0x288..+0x290 values with a rate chosen by the subject's +0xbe8.
void FollowCamera::EaseTargetToward(const Vector3& value) {
    float rate = (subject->field_0xbe8 == 1) ? 0.25f : 0.3f;
    targetEaseX->Set(value.x, rate);
    targetEaseY->Set(value.y, rate);
    targetEaseZ->Set(value.z, rate);
}

void FollowCamera::EasePositionToward(const Vector3& value) {
    float rate = (subject->field_0xbe8 == 1) ? 0.25f : 0.3f;
    positionEaseX->Set(value.x, rate);
    positionEaseY->Set(value.y, rate);
    positionEaseZ->Set(value.z, rate);
}

// 0x00465000: when enabled and not forced, a point the +0x288..+0x290 values
// already sit on (within 0.01) is fed through slot 44 and reported as
// settled; +0x277 records that the check ran. The result is one variable
// joined at a single return: retail's disabled exit stores the zero from al
// (`xor al, al; mov [esi+0x277], al`), which `settleChecked = false;
// return false;` does not give (VC6 stores the immediate).
bool FollowCamera::TrySettleOnPoint(const Vector3& point, bool enable, bool force) {
    bool result;
    if (enable) {
        if (!force && !isSettled &&
            FollowCameraAbs(positionEaseX->value - point.x) < 0.01f &&
            FollowCameraAbs(positionEaseZ->value - point.z) < 0.01f &&
            FollowCameraAbs(positionEaseY->value - point.y) < 0.01f) {
            EasePositionToward(point);
            result = true;
            settleChecked = result;
        } else {
            settleChecked = true;
            result = false;
        }
    } else {
        result = false;
        settleChecked = result;
    }
    return result;
}

// Out-of-line vector helpers that slot 46's inline normalisation calls (VC6
// did not expand them there). See src/krusty2/math/Math3D.h, whose call views
// describe the same addresses; names here are provisional.
float FastInvSqrt(float value);                          // 0x00460c00: 1/sqrt approximation
struct Vec3;
float Vec3DotCall(const Vec3* a, const Vec3* b);   // 0x0040ae30: dot product
Vec3* Vec3ScaleCall(Vec3* out, const Vec3* v, float scale);      // 0x005015b0: v * scale
#include "../krusty2/math/Vec3.h"
Vec3 CrossProductCall(const Vec3& a, const Vec3& b); // 0x00515600: shared cross product

// Inline cross product (expanded by slot 46). The parenthesised first
// products put each fsubp between the load and the store of the previous component's copy,
// as retail does (docs/VC6_OPERAND_ORDER.md section 3).
inline Vector3 FollowCameraCross(const Vector3& a, const Vector3& b) {
    return Vector3((a.y * b.z) - a.z * b.y, (a.z * b.x) - a.x * b.z, (a.x * b.y) - a.y * b.x);
}

// Inline normalisation: unit-length vectors are returned unchanged.
inline Vector3 FollowCameraNormalize(const Vector3& v) {
    float lengthSquared = Vec3DotCall(reinterpret_cast<const Vec3*>(&v), reinterpret_cast<const Vec3*>(&v));
    if (lengthSquared == 1.0f)
        return v;
    float scale = FastInvSqrt(lengthSquared);
    Vector3 result;
    return *reinterpret_cast<Vector3*>(Vec3ScaleCall(reinterpret_cast<Vec3*>(&result),
        reinterpret_cast<const Vec3*>(&v), scale));
}

// LoadCameraFile's vector helpers: 0x005087b0 normalises a copy; the cross
// product of the first frame is expanded inline.
Vec3 Vec3Normalize(const Vec3&);
inline Vec3 FollowCameraCross(const Vec3& a, const Vec3& b) {
    return Vec3((a.y * b.z) - a.z * b.y, (a.z * b.x) - a.x * b.z, (a.x * b.y) - a.y * b.x);
}

// 0x004650e0. Not exact (429 of 1014 bytes, 980 compiled: the matrix
// stores model retail's interleaved order; docs/FOLLOW_CAMERA_LOAD_FILE.md)
// Each "CAMERA" line holds two skipped words, three skipped numbers, a
// direction, an up hint and a position (each stored x, z, y) and one more
// value. The frame matrix gets the side, the corrected up and the direction
// as rows 0-2 and the position as row 3.
void FollowCamera::LoadCameraFile(const char* path) {
    FileStream* stream =
        new(__FILE__, 0x3c7) FileStream(g_ResourceManager);
    if (!stream->Open(path, "rt", 0)) {
        delete stream;
        return;
    }
    char line[256];
    frameCount = 0;
    while (stream->ReadLine(line, 0xff)) {
        if (!_strnicmp(line, "CAMERA", 6))
            frameCount++;
    }
    frames = new(__FILE__, 0x3e1) Matrix4[frameCount];
    field_0x33c = new(__FILE__, 0x3e2) float[frameCount];
    stream->Seek(stream->sliceOffset, 0, 1);
    int k = 0;
    while (stream->ReadLine(line, 0xff)) {
        if (!_strnicmp(line, "CAMERA", 6)) {
            Vec3 direction;
            Vec3 upHint;
            Vec3 position;
            sscanf(line, "%*s%*s%*f%*f%*f%f%f%f%f%f%f%f%f%f%f", &direction.x, &direction.z,
                   &direction.y, &upHint.x, &upHint.z, &upHint.y, &position.x, &position.z,
                   &position.y, &field_0x33c[k]);
            Matrix4* frame = &frames[k];
            Vec3 forward = direction;
            Vec3 side = CrossProductCall(upHint, direction);
            Vec3 up = Vec3Normalize(FollowCameraCross(direction, side));
            forward = Vec3Normalize(forward);
            side = CrossProductCall(up, forward);
            // Reconstructed access-order model: retail interleaves these stores.
            // Preserve progressive access faults; this does not assert that the
            // original matrix type was volatile.
            volatile Matrix4* output = frame;
            output->m[0][0] = side.x;
            output->m[0][1] = side.y;
            output->m[1][0] = up.x;
            output->m[1][1] = up.y;
            output->m[0][2] = side.z;
            output->m[1][2] = up.z;
            output->m[2][0] = forward.x;
            output->m[0][3] = 0.0f;
            output->m[1][3] = 0.0f;
            output->m[2][1] = forward.y;
            output->m[2][2] = forward.z;
            output->m[2][3] = 0.0f;
            output->m[3][0] = position.x;
            output->m[3][1] = position.y;
            output->m[3][2] = position.z;
            output->m[3][3] = 1.0f;
            k++;
        }
    }
    delete stream;
}

// 0x004654e0: an orthonormal basis from `forward` and `up` (up is made
// perpendicular to forward, both are normalised) stored with the side vector
// as rows 0-2 of the +0x344 matrix.
void FollowCamera::BuildOrientationBasis(Vector3* forward, Vector3* up) {
    Vector3 z = *forward;
    Vector3 y = *up;
    y = FollowCameraCross(z, FollowCameraCross(y, z));
    y = FollowCameraNormalize(y);
    z = FollowCameraNormalize(z);
    Vec3 x = CrossProductCall(reinterpret_cast<const Vec3&>(y), reinterpret_cast<const Vec3&>(z));
    orientation.m[0][0] = x.x;
    orientation.m[0][1] = x.y;
    orientation.m[0][2] = x.z;
    orientation.m[0][3] = 0.0f;
    orientation.m[1][0] = y.x;
    orientation.m[1][1] = y.y;
    orientation.m[1][2] = y.z;
    orientation.m[1][3] = 0.0f;
    orientation.m[2][0] = z.x;
    orientation.m[2][1] = z.y;
    orientation.m[2][2] = z.z;
    orientation.m[2][3] = 0.0f;
    orientation.m[3][0] = 0.0f;
    orientation.m[3][1] = 0.0f;
    orientation.m[3][2] = 0.0f;
    orientation.m[3][3] = 1.0f;
}

// 0x00465720: while this is the owner's active camera, advances the clock,
// wraps it to the loaded records and takes the record's matrix times +0x344 as
// the view; the position (row 3, moved by `offset`) is kept 3.5 above the
// subject's ground. Otherwise slot 54 runs. Always returns true. The products
// are written b * a and the rows read through m[][]: with a * b VC6 loads
// orientation's element first in the (0, 0) sum (retail hoists a(0, 3) above
// the second copy), and operator() or other copy orders lose the interleaved
// row copies.
bool FollowCamera::PlayRecordedFrame(float dt, const Vector3* offset) {
    if (Owner()->currentCamera == this) {
        frameTime += dt;
        unsigned int count = frameCount;
        float period = count * recordsPerSecond;
        while (frameTime > period)
            frameTime -= period;
        unsigned int index = (unsigned int)(frameTime * recordsPerSecond);
        while (index >= count)
            index -= count;
        Matrix4 a = frames[index];
        Matrix4 b = orientation;
        viewMatrix(0, 0) = b.m[0][0] * a.m[0][0] + b.m[1][0] * a.m[0][1] +
                           b.m[2][0] * a.m[0][2] + b.m[3][0] * a.m[0][3];
        viewMatrix(0, 1) = b.m[0][1] * a.m[0][0] + b.m[1][1] * a.m[0][1] +
                           b.m[2][1] * a.m[0][2] + b.m[3][1] * a.m[0][3];
        viewMatrix(0, 2) = b.m[0][2] * a.m[0][0] + b.m[1][2] * a.m[0][1] +
                           b.m[2][2] * a.m[0][2] + b.m[3][2] * a.m[0][3];
        viewMatrix(0, 3) = b.m[0][3] * a.m[0][0] + b.m[1][3] * a.m[0][1] +
                           b.m[2][3] * a.m[0][2] + b.m[3][3] * a.m[0][3];
        viewMatrix(1, 0) = b.m[0][0] * a.m[1][0] + b.m[1][0] * a.m[1][1] +
                           b.m[2][0] * a.m[1][2] + b.m[3][0] * a.m[1][3];
        viewMatrix(1, 1) = b.m[0][1] * a.m[1][0] + b.m[1][1] * a.m[1][1] +
                           b.m[2][1] * a.m[1][2] + b.m[3][1] * a.m[1][3];
        viewMatrix(1, 2) = b.m[0][2] * a.m[1][0] + b.m[1][2] * a.m[1][1] +
                           b.m[2][2] * a.m[1][2] + b.m[3][2] * a.m[1][3];
        viewMatrix(1, 3) = b.m[0][3] * a.m[1][0] + b.m[1][3] * a.m[1][1] +
                           b.m[2][3] * a.m[1][2] + b.m[3][3] * a.m[1][3];
        viewMatrix(2, 0) = b.m[0][0] * a.m[2][0] + b.m[1][0] * a.m[2][1] +
                           b.m[2][0] * a.m[2][2] + b.m[3][0] * a.m[2][3];
        viewMatrix(2, 1) = b.m[0][1] * a.m[2][0] + b.m[1][1] * a.m[2][1] +
                           b.m[2][1] * a.m[2][2] + b.m[3][1] * a.m[2][3];
        viewMatrix(2, 2) = b.m[0][2] * a.m[2][0] + b.m[1][2] * a.m[2][1] +
                           b.m[2][2] * a.m[2][2] + b.m[3][2] * a.m[2][3];
        viewMatrix(2, 3) = b.m[0][3] * a.m[2][0] + b.m[1][3] * a.m[2][1] +
                           b.m[2][3] * a.m[2][2] + b.m[3][3] * a.m[2][3];
        viewMatrix(3, 0) = b.m[0][0] * a.m[3][0] + b.m[1][0] * a.m[3][1] +
                           b.m[2][0] * a.m[3][2] + b.m[3][0] * a.m[3][3];
        viewMatrix(3, 1) = b.m[0][1] * a.m[3][0] + b.m[1][1] * a.m[3][1] +
                           b.m[2][1] * a.m[3][2] + b.m[3][1] * a.m[3][3];
        viewMatrix(3, 2) = b.m[0][2] * a.m[3][0] + b.m[1][2] * a.m[3][1] +
                           b.m[2][2] * a.m[3][2] + b.m[3][2] * a.m[3][3];
        viewMatrix(3, 3) = b.m[0][3] * a.m[3][0] + b.m[1][3] * a.m[3][1] +
                           b.m[2][3] * a.m[3][2] + b.m[3][3] * a.m[3][3];
        viewDirection.x = viewMatrix.m[2][0];
        viewDirection.y = viewMatrix.m[2][1];
        viewDirection.z = viewMatrix.m[2][2];
        upDirection.x = viewMatrix.m[1][0];
        upDirection.y = viewMatrix.m[1][1];
        upDirection.z = viewMatrix.m[1][2];
        eyePosition.x = viewMatrix.m[3][0];
        eyePosition.y = viewMatrix.m[3][1];
        eyePosition.z = viewMatrix.m[3][2];
        eyePosition += *offset;
        Vector3 ground = eyePosition;
        subject->QueryGround(reinterpret_cast<Vec3*>(&ground), 0, 0, 0);
        float height = ground.y + 3.5f;
        if (height > eyePosition.y)
            eyePosition.y = height;
        SetFieldOfView(66.0f);
        Camera::Tick(dt);
        return true;
    }
    ShowSubject();
    return true;
}

void FollowCamera::ApplyReverseViewPreset() {
    followPitch = 0.7f;
    followYaw = 3.1415927f;
    followDistance = 15.0f;
    targetFieldOfView = 85.0f;
}

// Copies the +0x2B4 triple, raises its second component by 3, derives +0x258
// from the horizontal (x/z) distance between Camera's +0x170 and that triple,
// clamps it to [10, 70] and passes the triple by value to slot 29. The
// parenthesized division matters: VC6 folds `/ 180.0f * 60.0f` into one
// multiply, while retail multiplies by 1/180 and then by 60.
void FollowCamera::LookAtTargetPoint() {
    Vector3 target = targetPoint;
    target.y += 3.0f;
    float dx = eyePosition.x - target.x;
    if (dx < 0.0f) dx = -dx;
    float dz = eyePosition.z - target.z;
    if (dz < 0.0f) dz = -dz;
    targetFieldOfView = ((200.0f - FastSqrt(dx * dx + dz * dz)) / 180.0f) * 60.0f + 10.0f;
    if (targetFieldOfView < 10.0f) targetFieldOfView = 10.0f;
    if (targetFieldOfView > 70.0f) targetFieldOfView = 70.0f;
    LookAt(target);
}

// 0x00465c20. Not exact (3659 of 3672 bytes: retail computes the second
// rotation's &direction before pushing &position, and places state 5's
// argument slot after the two squares; docs/FOLLOW_CAMERA_TICK.md,
// docs/FOLLOW_CAMERA.md forms tried)
int FollowCamera::Tick(float dt) {
    Vector3 position;
    Vector3 target;
    Vector3 smoothed;
    bool current = ((RenderTarget*)renderContext)->currentCamera == this;
    followHeading = ComputeFollowHeading();
    if (!isPlaced) {
        isPlaced = 1;
        targetPoint = GetLeadTargetPoint(0);
        position = followHeading * -followDistance;
        position += targetPoint;
        subject->QueryGround(reinterpret_cast<Vec3*>(&position), 0, 0, 0);
        Vector3 direction = position - targetPoint;
        D3DRMVectorRotate(&position, &direction, &kVec3XAxis, followPitch);
        D3DRMVectorRotate(&direction, &position, &kVec3YAxis, followYaw);
        direction *= followDistance;
        position = direction + targetPoint;
        SetFrame(&position, 0, 0, 0, 0);
        target = followHeading * lookAheadDistance;
        target += targetPoint;
        subject->QueryGround(reinterpret_cast<Vec3*>(&target), 0, 0, 0);
        LookAt(target);
        wasWide = FollowCameraAbs(followYaw) > 2.0f;
    }
    if (cameraState != kCameraLookBack && isCrashView && !IsSubjectCrashed()) {
        isCrashView = 0;
        followDistance = savedDistance;
        followPitch = savedPitch;
        followYaw = savedYaw;
    }
    bool wide = FollowCameraAbs(followYaw) > 2.0f;
    if (cameraState != kCameraLookBack && !wasWide && wide)
        isBlending = 1;
    if (overrideActive)
        targetPoint = cachedTarget;
    else
        targetPoint = GetLeadTargetPoint(dt);
    if (cameraState == kCameraBirdsEye) {
        float dx = eyePosition.x - targetPoint.x;
        float dy = eyePosition.y - targetPoint.y;
        float dz = eyePosition.z - targetPoint.z;
        targetDistance = FastSqrt(dz * dz + dx * dx + dy);
    }
    bool moved = ProcessCameraInput(current, dt);
    UpdateTurnYaw(wide);
    bool following = ShouldFollowSubject();
    target = SelectFollowPoint(wide || isSettled, following, dt);
    position = ComputeCameraPosition(following, target, dt);
    if (!positionEaseX) {
        targetEaseZ = new(__FILE__, 0x4b0) FollowCameraEase(target.z, 0.3f);
        targetEaseX = new(__FILE__, 0x4b1) FollowCameraEase(target.x, 0.3f);
        targetEaseY = new(__FILE__, 0x4b2) FollowCameraEase(target.y, 0.3f);
        EaseTargetToward(target);
        positionEaseX = new(__FILE__, 0x4b4) FollowCameraEase(position.x, 0.3f);
        positionEaseY = new(__FILE__, 0x4b5) FollowCameraEase(position.y, 0.3f);
        positionEaseZ = new(__FILE__, 0x4b6) FollowCameraEase(position.z, 0.3f);
        EasePositionToward(position);
    }
    if (cameraState == kCameraBirdsEye) {
        if (!overrideActive) {
            targetFieldOfView = (distanceForMinimumFov - targetDistance) / (distanceForMinimumFov - distanceForMaximumFov) *
                              (distanceFovMaximum - distanceFovMinimum) + distanceFovMinimum;
            if (targetFieldOfView < distanceFovMinimum)
                targetFieldOfView = distanceFovMinimum;
            if (targetFieldOfView > distanceFovMaximum)
                targetFieldOfView = distanceFovMaximum;
            if (moved)
                targetFieldOfView = (targetFieldOfView - fieldOfView) * 0.75f + fieldOfView;
        }
    } else if (cameraState == kCameraLookAtTarget) {
        float dx = eyePosition.x - target.x;
        if (dx < 0.0f) dx = -dx;
        float dz = eyePosition.z - target.z;
        if (dz < 0.0f) dz = -dz;
        targetFieldOfView = ((200.0f - FastSqrt(dz * dz + dx * dx)) / 180.0f) * 60.0f + 10.0f;
        if (targetFieldOfView < 10.0f) targetFieldOfView = 10.0f;
        if (targetFieldOfView > 70.0f) targetFieldOfView = 70.0f;
        fieldOfViewEase->Set(targetFieldOfView, FLT_MAX);
    } else if (following) {
        if (cameraState != kCameraRider) {
            if (cameraState == kCameraUser)
                SaveCameraPreset();
            isSettled = TrySettleOnPoint(position, wide, moved);
        }
    } else if (IsSubjectCrashed()) {
        isCrashView = 1;
    }
    cachedTarget.x = targetEaseX->Update(target.x, dt);
    cachedTarget.y = targetEaseY->Update(target.y, dt);
    cachedTarget.z = targetEaseZ->Update(target.z, dt);
    smoothed.x = positionEaseX->Update(position.x, dt);
    smoothed.y = positionEaseY->Update(position.y, dt);
    smoothed.z = positionEaseZ->Update(position.z, dt);
    if (isBlending) {
        GetTargetVelocity();
        blendClock += dt;
        blendClock = FollowCameraMin(blendClock, 1.0f);
        float blend = blendClock;
        isSettled = 0;
        smoothed.x = (position.x - smoothed.x) * blend + smoothed.x;
        smoothed.y = (position.y - smoothed.y) * blend + smoothed.y;
        smoothed.z = (position.z - smoothed.z) * blend + smoothed.z;
        if (!moved && blend >= 1.0f) {
            EasePositionToward(position);
            EaseTargetToward(cachedTarget);
            blendClock = 0.0f;
            isBlending = moved;
        }
    }
    if (savedCameraState == kCameraLookBack || resumeState == kCameraLookAtTarget) {
        isSettled = 1;
        if (resumeState == kCameraLookAtTarget)
            resumeState = cameraState;
        else
            savedCameraState = cameraState;
        EasePositionToward(position);
        EaseTargetToward(target);
        smoothed = position;
        cachedTarget = target;
    } else if (isSettled) {
        smoothed = position;
        if (!overrideActive)
            cachedTarget = target;
    }
    ClampPositionAboveGround(&smoothed);
    if (current) {
        float roll;
        if (cameraState == kCameraRider && following) {
            roll = GetRoll();
            HideSubject();
        } else {
            roll = 0.0f;
            ShowSubject();
        }
        SetFrame(&smoothed, 0, 0, &roll, 0);
        LookAt(cachedTarget);
        if (IsTargetViewHeld()) {
            if (cameraState != kCameraLookAtTarget && !isCrashView) {
                resumeState = cameraState;
                resumeFieldOfView = targetFieldOfView;
                initialPitch = followPitch;
                initialYaw = followYaw;
                initialDistance = followDistance;
                cameraState = kCameraLookAtTarget;
                resumeEyePosition = eyePosition;
                LookAtTargetPoint();
                fieldOfViewEase->Set(targetFieldOfView, FLT_MAX);
            }
        } else if (cameraState == kCameraLookAtTarget) {
            cameraState = resumeState;
            followPitch = initialPitch;
            followYaw = initialYaw;
            followDistance = initialDistance;
            targetFieldOfView = resumeFieldOfView;
            eyePosition = resumeEyePosition;
            resumeState = kCameraLookAtTarget;
            fieldOfViewEase->Set(targetFieldOfView, FLT_MAX);
        }
        if (cameraState != kCameraBirdsEye && cameraState != kCameraLookAtTarget) {
            if (IsLookBackHeld()) {
                if (cameraState != kCameraLookBack && !isCrashView) {
                    savedCameraState = cameraState;
                    initialPitch = followPitch;
                    initialYaw = followYaw;
                    initialDistance = followDistance;
                    cameraState = kCameraLookBack;
                    savedFieldOfView = targetFieldOfView;
                    ApplyReverseViewPreset();
                    fieldOfViewEase->Set(targetFieldOfView, FLT_MAX);
                }
            } else if (cameraState == kCameraLookBack) {
                cameraState = savedCameraState;
                targetFieldOfView = savedFieldOfView;
                savedCameraState = kCameraLookBack;
                followPitch = initialPitch;
                followYaw = initialYaw;
                followDistance = initialDistance;
                fieldOfViewEase->Set(targetFieldOfView = savedFieldOfView, FLT_MAX);

            }
        }
        if (g_TrackGame->paused || (cameraState != kCameraBirdsEye && cameraState != kCameraLookAtTarget)) {
            if (g_TrackGame->controlInterface->IsDeviceButtonDown(DIK_HOME, 0, kModifierNone, 0)) {
                targetFieldOfView -= 3.0f;
                if (targetFieldOfView < minFieldOfView)
                    targetFieldOfView = minFieldOfView;
            }
            if (g_TrackGame->controlInterface->IsDeviceButtonDown(DIK_END, 0, kModifierNone, 0)) {
                targetFieldOfView += 3.0f;
                if (targetFieldOfView > maxFieldOfView)
                    targetFieldOfView = maxFieldOfView;
            }
        }
        SetFieldOfView(fieldOfViewEase->Update(targetFieldOfView, dt));
        Camera::Tick(dt);
        wasWide = wide;
        return 1;
    }
    ShowSubject();
    wasWide = wide;
    return 1;
}

// Strong ABI reconstruction: slot 57 returns a 12-byte aggregate by value.
// MSVC uses a hidden return buffer and returns that buffer in EAX; retail then
// copies three dwords into this+0x2A8 and passes the cache to virtual slot 43.
// Retail forms the cache address before the call and copies straight from the
// returned buffer, i.e. the call result is assigned directly to the cache.
void FollowCamera::RefreshCachedTarget() {
    cachedTarget = GetLeadTargetPoint(0);
    EaseTargetToward(cachedTarget);
}

// 0x00466ad0: Camera's controls first; then, with the game's +0x2d4 bit 0,
// Ctrl+F toggles the override (slot 70) and, while it is on, Ctrl+Q flips
// +0x26c and calls slot 69. Outside states 6 and 7 the raw keys numpad 0 and
// numpad 5 leave or enter state 5 (numpad 5 otherwise advances, slot 72) and
// numpad * calls slot 59 below state 5.
int FollowCamera::OnControlPress(ControlEvent* event, InputButtonState* entry) {
    if (Camera::OnControlPress(event, entry) || event->kind)
        return 0;
    if (g_TrackGame->allowFreezeCamera) {
        if (TestInputEvent(DIK_F, 0, event, kModifierCtrl) && cameraState != kCameraLookBack) {
            SetOverrideActive(g_TrackGame->paused);
            return 1;
        }
        if (overrideActive) {
            if (!TestInputEvent(DIK_Q, 0, event, kModifierCtrl))
                return 0;
            isMovingTarget = 1 - isMovingTarget;
            if (!isMovingTarget)
                return 0;
            RefreshCachedTarget();
            return 1;
        }
    }
    if (cameraState == kCameraLookBack || cameraState == kCameraLookAtTarget)
        return 0;
    int control = event->control;
    if (control == DIK_NUMPAD0) {
        if (cameraState == kCameraBirdsEye) {
            cameraState = savedCameraState;
            targetFieldOfView = savedFieldOfView;
        } else {
            savedCameraState = cameraState;
            cameraState = kCameraBirdsEye;
            savedFieldOfView = targetFieldOfView;
        }
        ShowCameraStateName();
        return 1;
    }
    if (control == DIK_NUMPAD5) {
        if (cameraState == kCameraBirdsEye) {
            cameraState = savedCameraState;
            targetFieldOfView = savedFieldOfView;
            ShowCameraStateName();
            return 1;
        }
        SelectNextCameraState();
        return 1;
    }
    if (control == DIK_MULTIPLY && cameraState < 5) {
        SaveCameraPreset();
        return 1;
    }
    return 0;
}

// Semantically strong but compiler-sensitive: retail VC6 zeros EAX once and
// reuses it. Modern clang emits immediate-zero stores instead.
void FollowCamera::ApplyState3Preset() {
    followPitch = 0.0f;
    followYaw = 0.0f;
    followDistance = 0.0f;
}

// Slots 64-67 load fixed presets (retail stores the float bit patterns as
// immediates).
void FollowCamera::ApplyState2Preset() {
    followPitch = 0.9648179f;
    followYaw = -0.25621432f;
    followDistance = 75.98f;
}

void FollowCamera::ApplyState1Preset() {
    followPitch = 0.6832963f;
    followYaw = -0.6098179f;
    followDistance = 22.68f;
}

void FollowCamera::ApplyState0Preset() {
    followPitch = 1.0471975f;
    followYaw = 0.0f;
    followDistance = 11.72f;
    targetFieldOfView = 85.0f;
}

// State dispatcher reconstructed from retail 0x00466E50.
// States 0-4 dispatch through FollowCamera virtuals, then snapshot the exact
// preset triplet before a final update virtual.
void FollowCamera::SetCameraState(int value) {
    cameraState = value;
    ShowCameraStateName();

    switch (static_cast<unsigned int>(cameraState)) {
        case kCameraChase:
            ApplyState0Preset();
            break;
        case kCameraSlot:
            ApplyState1Preset();
            break;
        case kCameraSky:
            ApplyState2Preset();
            break;
        case kCameraRider:
            targetFieldOfView = state4FieldOfView;
            ApplyState3Preset();
            break;
        case kCameraUser:
            state4FieldOfView = targetFieldOfView;
            RestoreCameraPreset();
            break;
    }

    savedDistance = followDistance;
    savedPitch = followPitch;
    savedYaw = followYaw;

    SaveCameraState();
}

// Retail behavior strongly matches a simple cyclic state-list advance.
// VC6 keeps the increment/store/compare/wrap sequence explicit; modern clang
// folds the wrap through CMOV on P6+ CPU targets, making this another useful
// historical compiler/profile calibration target.
void FollowCamera::SelectNextCameraState() {
    stateIndex = stateIndex + 1;
    if (stateIndex >= stateCount)
        stateIndex = 0;

    int value = states[stateIndex];
    cameraState = value;
    SetCameraState(value);
}
