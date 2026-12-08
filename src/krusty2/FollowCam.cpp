// FollowCam.cpp
//
// The follow camera (FollowCamera.h): its setup, the on-screen point table,
// the keyboard and joystick controls, the views and the per-frame update.
#include "VisibilityClipper.h"
#include "Terrain.h"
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

// The axes. Not const: D3DRMVectorRotate takes them as LPD3DVECTOR.
static Vector3 kVec3Zero = Vector3(0.0f, 0.0f, 0.0f);
static Vector3 kVec3XAxis = Vector3(1.0f, 0.0f, 0.0f);
static Vector3 kVec3YAxis = Vector3(0.0f, 1.0f, 0.0f);
static Vector3 kVec3ZAxis = Vector3(0.0f, 0.0f, 1.0f);

// D3D_OVERLOADS-style operators that Vector3 lacks; bikerace.cpp and
// RaceStatus.cpp define their own too.
//! codegen: scales in place -> FOLLOW_CAMERA.md#followcameracomputecameraposition
static inline Vector3& operator*=(Vector3& v, float scale)
{
    v.x *= scale;
    v.y *= scale;
    v.z *= scale;
    return v;
}

//! codegen: the sum through the constructor -> FOLLOW_CAMERA.md#followcameracomputecameraposition
static inline Vector3 operator+(const Vector3& a, const Vector3& b)
{
    return Vector3(a.x + b.x, a.y + b.y, a.z + b.z);
}

static inline Vector3& operator-=(Vector3& v, const Vector3& other)
{
    v.x -= other.x;
    v.y -= other.y;
    v.z -= other.z;
    return v;
}

static inline Vector3 operator-(const Vector3& a, const Vector3& b)
{
    return Vector3(a.x - b.x, a.y - b.y, a.z - b.z);
}

// Defaults for every member; SetupFollowCamera finishes the setup.
//! nonmatching -> FOLLOW_CAMERA.md#followcamera-constructor
FollowCamera::FollowCamera(int flags) : PCCamera(flags)
{
    isPlaced = 0;
    targetPoint = kVec3Zero;
    cachedTarget = kVec3Zero;
    worldYaw = 0;
    targetDistance = 0;
    volatile FollowCamera* ordered = this;
    ordered->followHeading.x = kVec3ZAxis.x;
    ordered->followHeading.y = kVec3ZAxis.y;
    float headingZ = kVec3ZAxis.z;
    ordered->points = NULL;
    ordered->isCrashView = 0;
    ordered->followHeading.z = headingZ;
    lift = 0;
    lookAheadDistance = 27.0f;
    targetFieldOfView = fieldOfView;
    state4FieldOfView = fieldOfView;
    fieldOfViewEase = NULL;
    subject = NULL;
    targetEaseX = NULL;
    targetEaseY = NULL;
    targetEaseZ = NULL;
    positionEaseX = NULL;
    positionEaseY = NULL;
    positionEaseZ = NULL;
    distanceEase = NULL;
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

// The render context, then the eases, the presets, the point table and the
// state list.
FollowCamera* FollowCamera::SetupFollowCamera(void* context, float fieldOfViewEaseRate, float distanceEaseRate,
                                                  float initialLookAhead, float initialFollowHeight, float initialYawOffset,
                                                  int capacity, int count, const int* list)
{
    if (!Camera::SetRenderContext(context))
        return NULL;
    fieldOfViewEase = new(__FILE__, 120) FollowCameraEase(fieldOfView, fieldOfViewEaseRate);
    distanceEase = new(__FILE__, 121) FollowCameraEase(followDistance, distanceEaseRate);
    lookAheadDistance = initialLookAhead;
    defaultFollowHeight = initialFollowHeight;
    followHeight = initialFollowHeight;
    pointCapacity = capacity;
    if (capacity > 0) {
        points = new(__FILE__, 136) FollowCameraPoint[capacity];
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
        return NULL;
    }
    return this;
}

// Frees the owned eases and points; PCCamera's destructor is implicit.
FollowCamera::~FollowCamera()
{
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

bool FollowCamera::SetTableEntry(int index, const Vector3* position, const float* distanceRate,
                                 const float* raiseRate, const float* lowerRate, const float* tiltRate,
                                 const float* yawRate)
{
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

bool FollowCamera::AppendTableEntry(const Vector3& position, float distanceRate, float raiseRate,
                                    float lowerRate, float tiltRate, float yawRate)
{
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

void FollowCamera::SetSubject(Terrain* newSubject)
{
    subject = newSubject;
    subjectCellSize = newSubject->gridCellSize;
}

// Only while the two points are within a tenth of targetWidth and
// targetHeight in x and y, eases followDistance toward a target that shrinks
// with `from`'s height (capped at 335), keeping it at 20 or more.
void FollowCamera::UpdateFollowDistance(const Vector3& from, const Vector3& to, float dt)
{
    if (to.x - from.x < targetWidth * 0.1f && to.y - from.y < targetHeight * 0.1f) {
        float height = FollowCameraMin(from.z, 335.0f);
        float target = followDistance - (height - 15.0f) * dt * 0.028f;
        followDistance = distanceEase->Update(target, dt);
        if (followDistance < 20.0f)
            followDistance = 20.0f;
    }
}

// The yaw turns and wraps to [-pi, pi]; the pitch tilts and is clamped to
// +-1.55.
//! codegen: these two add a step the caller negates -> FOLLOW_CAMERA.md#followcameraturn-and-followcameratilt
inline void FollowCameraTurn(float& angle, float step)
{
    angle += step;
    if (angle > 3.1415927f)
        angle -= 6.2831855f;
    else if (angle < -3.1415927f)
        angle += 6.2831855f;
}

inline void FollowCameraTilt(float& angle, float step)
{
    angle += step;
    if (angle > 1.55f)
        angle = 1.55f;
    else if (angle < -1.55f)
        angle = -1.55f;
}

// Projects every point. The first one off screen steers the camera:
// followDistance grows by its distance rate and eases through distanceEase,
// then the clip code turns followYaw (codes 1 and 2, wrapped to [-pi, pi]),
// moves followHeight (codes 4 and 8) and, when `pitch` is set, tilts
// followPitch (code 4, clamped to +-1.55). With every point on screen, the
// two nearest (by depth) go to UpdateFollowDistance.
void FollowCamera::SteerToKeepPointsOnScreen(float dt, bool blend, bool pitch)
{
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

// With a non-empty table, entry 0 takes the target point before
// SteerToKeepPointsOnScreen runs.
void FollowCamera::SteerToKeepTargetOnScreen(float dt)
{
    if (pointCount > 0) {
        SetTableEntry(0, &targetPoint, NULL, NULL, NULL, NULL, NULL);
        SteerToKeepPointsOnScreen(dt, 0, 0);
    }
}

// ProcessCameraInput asks the game's ControlInterface afresh for each key.
//! codegen: macros, not inline functions -> FOLLOW_CAMERA.md#followcameraprocesscamerainput
#define FOLLOWCAMERA_CONTROLS() (g_TrackGame->controlInterface)
static inline FollowCameraJoystickDeviceView* FollowCameraJoystick(ControlInterface* controls)
{
    return (FollowCameraJoystickDeviceView*)controls->activeJoystick;
}
#define FOLLOWCAMERA_KEY(control) (FOLLOWCAMERA_CONTROLS()->IsDeviceButtonDown((control), 0, kModifierAny, 0))

// The reverse keys subtract the step instead.
//! codegen: these two subtract, for the reverse keys -> FOLLOW_CAMERA.md#followcameraturn-and-followcameratilt
inline void FollowCameraTurnBack(float& angle, float step)
{
    angle -= step;
    if (angle > 3.1415927f)
        angle -= 6.2831855f;
    else if (angle < -3.1415927f)
        angle += 6.2831855f;
}

inline void FollowCameraTiltBack(float& angle, float step)
{
    angle -= step;
    if (angle > 1.55f)
        angle = 1.55f;
    else if (angle < -1.55f)
        angle = -1.55f;
}

// Inactive, it clears isSettled. In the free camera with isMovingTarget set,
// the keys and the joystick move cachedTarget (moving the target is not a
// camera move). Otherwise the rider and held views only set isSettled; the
// bird's-eye view moves the eye, and the other views turn followPitch
// (+-1.55), followYaw (wrapped to +-pi) and followDistance (at least 7).
// Steps are 300 or 30 units per second; below distance 50 the turn rate
// grows by 3 - 0.04 * distance. Returns whether the camera moved.
//! codegen: one return, hat values per block, moved restated -> FOLLOW_CAMERA.md#followcameraprocesscamerainput
bool FollowCamera::ProcessCameraInput(bool active, float dt)
{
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
                        FollowCameraTilt(followPitch, (3.0f - followDistance / 25.0f) * turn * 0.01745329f);
                    else
                        FollowCameraTilt(followPitch, turn * 0.01745329f);
                    moved = true;
                }
                if (FOLLOWCAMERA_KEY(0x50)) {
                    if (followDistance < 50.0)
                        FollowCameraTilt(followPitch, (3.0f - followDistance / 25.0f) * turn * -0.01745329f);
                    else
                        FollowCameraTiltBack(followPitch, turn * 0.01745329f);
                    moved = true;
                }
                if (FOLLOWCAMERA_KEY(0x4b)) {
                    if (followDistance < 50.0)
                        FollowCameraTurn(followYaw, (3.0f - followDistance / 25.0f) * turn * 0.01745329f);
                    else
                        FollowCameraTurn(followYaw, turn * 0.01745329f);
                    moved = true;
                }
                if (FOLLOWCAMERA_KEY(0x4d)) {
                    if (followDistance < 50.0)
                        FollowCameraTurn(followYaw, (3.0f - followDistance / 25.0f) * turn * -0.01745329f);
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
                            FollowCameraTilt(followPitch, (3.0f - followDistance / 25.0f) * y * turn * 0.01745329f);
                        else
                            FollowCameraTilt(followPitch, y * turn * 0.01745329f);
                        if (followDistance < 50.0)
                            FollowCameraTurn(followYaw, (3.0f - followDistance / 25.0f) * x * turn * -0.01745329f);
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

// On (outside the bird's-eye view) it saves the view and switches to the
// bird's-eye view; off, it restores the view.
void FollowCamera::SetOverrideActive(unsigned char value)
{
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

// The target point.
Vector3 FollowCamera::GetTargetPoint()
{
    Vector3 result = targetPoint;
    return result;
}

// The target point raised by 3 (as LookAtTargetPoint uses it).
Vector3 FollowCamera::GetStateFiveFollowPoint(float)
{
    Vector3 result = targetPoint;
    result.y += 3.0f;
    return result;
}

// The point the camera follows, by state.
Vector3 FollowCamera::SelectFollowPoint(int a, bool flag, float dt)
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
    } else if (flag) {
        result = ComputeLookAheadPoint(a, dt);
    } else {
        result = GetTargetPoint();
    }
    return result;
}

// In the bird's-eye and target views the camera keeps its position.
// Orbiting, followHeading is pitched about its horizontal normal (by
// followPitch, scaled by its y and at least 0.8) and turned about y by
// followYaw + turnYaw, then pushed followDistance back from the target point
// (the rider view takes GetOnboardEyePosition instead); outside look-back and
// the crash view that also snapshots the presets and worldYaw. Otherwise
// worldYaw is rebased when it dropped below -8, then SteerToKeepTargetOnScreen
// runs and the camera sits followDistance behind `base` at yaw followYaw +
// worldYaw, raised by followHeight.
Vector3 FollowCamera::ComputeCameraPosition(bool orbit, const Vector3& base, float dt)
{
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

// Hooks for the derived cameras; empty here.
void FollowCamera::ClampPositionAboveGround(Vector3*) {}

void FollowCamera::HideSubject() {}
void FollowCamera::ShowSubject() {}
void FollowCamera::ShowCameraStateName() {}
void FollowCamera::SaveCameraPreset() {}
void FollowCamera::RestoreCameraPreset() {}
void FollowCamera::SaveCameraState() {}
void FollowCamera::RestoreCameraState() {}

// The held views: left Alt looks back, left Shift looks at the target.
unsigned char FollowCamera::IsLookBackHeld()
{
    return g_TrackGame->controlInterface->keyboard->IsButtonDown(DIK_LMENU, kModifierAny, NULL);
}

unsigned char FollowCamera::IsTargetViewHeld()
{
    return g_TrackGame->controlInterface->keyboard->IsButtonDown(DIK_LSHIFT, kModifierAny, NULL);
}

// Feed a vector into the target or the position eases, at rate 0.25 when the
// terrain's header flag is 1 and 0.3 otherwise.
void FollowCamera::EaseTargetToward(const Vector3& value)
{
    float rate = (subject->field_0xbe8 == 1) ? 0.25f : 0.3f;
    targetEaseX->Set(value.x, rate);
    targetEaseY->Set(value.y, rate);
    targetEaseZ->Set(value.z, rate);
}

void FollowCamera::EasePositionToward(const Vector3& value)
{
    float rate = (subject->field_0xbe8 == 1) ? 0.25f : 0.3f;
    positionEaseX->Set(value.x, rate);
    positionEaseY->Set(value.y, rate);
    positionEaseZ->Set(value.z, rate);
}

// When enabled and not forced, a point the position eases already sit on
// (within 0.01) goes through EasePositionToward and counts as settled;
// settleChecked records that the check ran.
//! codegen: one result, joined at a single return -> FOLLOW_CAMERA.md#followcameratrysettleonpoint
bool FollowCamera::TrySettleOnPoint(const Vector3& point, bool enable, bool force)
{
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

// The out-of-line vector helpers (Math3D.h declares them too) that
// BuildOrientationBasis's normalisation calls.
float FastInvSqrt(float value);                          // 1/sqrt approximation
struct Vec3;
float Vec3DotCall(const Vec3* a, const Vec3* b);   // dot product
Vec3* Vec3ScaleCall(Vec3* out, const Vec3* v, float scale);      // v * scale
#include "Vec3.h"
Vec3 CrossProductCall(const Vec3& a, const Vec3& b); // shared cross product

// Cross product, for BuildOrientationBasis.
//! codegen: written inline, first products bracketed -> FOLLOW_CAMERA.md#followcamerabuildorientationbasis
inline Vector3 FollowCameraCross(const Vector3& a, const Vector3& b)
{
    return Vector3((a.y * b.z) - a.z * b.y, (a.z * b.x) - a.x * b.z, (a.x * b.y) - a.y * b.x);
}

// Inline normalisation: unit-length vectors are returned unchanged.
inline Vector3 FollowCameraNormalize(const Vector3& v)
{
    float lengthSquared = Vec3DotCall(reinterpret_cast<const Vec3*>(&v), reinterpret_cast<const Vec3*>(&v));
    if (lengthSquared == 1.0f)
        return v;
    float scale = FastInvSqrt(lengthSquared);
    Vector3 result;
    return *reinterpret_cast<Vector3*>(Vec3ScaleCall(reinterpret_cast<Vec3*>(&result),
        reinterpret_cast<const Vec3*>(&v), scale));
}

// LoadCameraFile's vector helpers: Vec3Normalize normalises a copy out of
// line, and one cross product is written inline.
Vec3 Vec3Normalize(const Vec3&);
//! codegen: written inline, first products bracketed -> FOLLOW_CAMERA.md#followcameraloadcamerafile
inline Vec3 FollowCameraCross(const Vec3& a, const Vec3& b)
{
    return Vec3((a.y * b.z) - a.z * b.y, (a.z * b.x) - a.x * b.z, (a.x * b.y) - a.y * b.x);
}

// Each "CAMERA" line holds two skipped words, three skipped numbers, a
// direction, an up hint and a position (each stored x, z, y) and one more
// value. The frame matrix gets the side, the corrected up and the direction
// as rows 0-2 and the position as row 3.
//! nonmatching -> FOLLOW_CAMERA.md#followcameraloadcamerafile
void FollowCamera::LoadCameraFile(const char* path)
{
    FileStream* stream =
        new(__FILE__, 967) FileStream(g_ResourceManager);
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
    frames = new(__FILE__, 993) Matrix4[frameCount];
    field_0x33c = new(__FILE__, 994) float[frameCount];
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
            Vec3 up = FollowCameraCross(direction, side);
            up = Vec3Normalize(up);
            forward = Vec3Normalize(forward);
            side = CrossProductCall(up, forward);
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

// An orthonormal basis from `forward` and `up` (up is made perpendicular to
// forward, both are normalised), stored with the side vector as rows 0-2 of
// orientation.
void FollowCamera::BuildOrientationBasis(Vector3* forward, Vector3* up)
{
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

// While this is the owner's active camera, advances the clock, wraps it to
// the loaded records and takes the record's matrix times orientation as the
// view; the position (row 3, moved by `offset`) is kept 3.5 above the
// ground. Otherwise ShowSubject runs. Always returns true.
//! codegen: the products written b * a, the rows read through m[][] -> FOLLOW_CAMERA.md#followcameraplayrecordedframe
bool FollowCamera::PlayRecordedFrame(float dt, const Vector3* offset)
{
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
        subject->QueryGround(reinterpret_cast<Vec3*>(&ground), NULL, 0, NULL);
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

void FollowCamera::ApplyReverseViewPreset()
{
    followPitch = 0.7f;
    followYaw = 3.1415927f;
    followDistance = 15.0f;
    targetFieldOfView = 85.0f;
}

// Looks at the target point raised by 3, with targetFieldOfView from the
// horizontal distance between the eye and that point, clamped to [10, 70].
//! codegen: the division bracketed -> FOLLOW_CAMERA.md#followcameralookattargetpoint
void FollowCamera::LookAtTargetPoint()
{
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

// The per-frame update: places the camera on its first frame, follows and
// eases toward the target, and handles the held views and the zoom keys.
//! nonmatching -> FOLLOW_CAMERA.md#followcameratick
int FollowCamera::Tick(float dt)
{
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
        subject->QueryGround(reinterpret_cast<Vec3*>(&position), NULL, 0, NULL);
        Vector3 direction = position - targetPoint;
        D3DRMVectorRotate(&position, &direction, &kVec3XAxis, followPitch);
        D3DRMVectorRotate(&direction, &position, &kVec3YAxis, followYaw);
        direction *= followDistance;
        position = direction + targetPoint;
        SetFrame(&position, NULL, NULL, NULL, NULL);
        target = followHeading * lookAheadDistance;
        target += targetPoint;
        subject->QueryGround(reinterpret_cast<Vec3*>(&target), NULL, 0, NULL);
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
        targetEaseZ = new(__FILE__, 1200) FollowCameraEase(target.z, 0.3f);
        targetEaseX = new(__FILE__, 1201) FollowCameraEase(target.x, 0.3f);
        targetEaseY = new(__FILE__, 1202) FollowCameraEase(target.y, 0.3f);
        EaseTargetToward(target);
        positionEaseX = new(__FILE__, 1204) FollowCameraEase(position.x, 0.3f);
        positionEaseY = new(__FILE__, 1205) FollowCameraEase(position.y, 0.3f);
        positionEaseZ = new(__FILE__, 1206) FollowCameraEase(position.z, 0.3f);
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
        SetFrame(&smoothed, NULL, NULL, &roll, NULL);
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

// Takes a fresh lead target and eases toward it.
//! codegen: the call's result assigned straight to cachedTarget -> FOLLOW_CAMERA.md#followcamerarefreshcachedtarget
void FollowCamera::RefreshCachedTarget()
{
    cachedTarget = GetLeadTargetPoint(0);
    EaseTargetToward(cachedTarget);
}

// Camera's controls first; then, with allowFreezeCamera, Ctrl+F (not in
// look-back) turns the free camera on while the game is paused and off
// otherwise, and while it is on Ctrl+Q flips isMovingTarget (refreshing
// cachedTarget when it turns on). Outside the held views numpad 0 enters or
// leaves the bird's-eye view, numpad 5 leaves it or moves to the next view,
// and numpad * saves the preset in views 0-4.
int FollowCamera::OnControlPress(ControlEvent* event, InputButtonState* entry)
{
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

// The rider view: no pitch, yaw or distance.
void FollowCamera::ApplyState3Preset()
{
    followPitch = 0.0f;
    followYaw = 0.0f;
    followDistance = 0.0f;
}

// Fixed presets for the sky, slot and chase views.
void FollowCamera::ApplyState2Preset()
{
    followPitch = 0.9648179f;
    followYaw = -0.25621432f;
    followDistance = 75.98f;
}

void FollowCamera::ApplyState1Preset()
{
    followPitch = 0.6832963f;
    followYaw = -0.6098179f;
    followDistance = 22.68f;
}

void FollowCamera::ApplyState0Preset()
{
    followPitch = 1.0471975f;
    followYaw = 0.0f;
    followDistance = 11.72f;
    targetFieldOfView = 85.0f;
}

// Shows the view's name and applies its preset (the user view restores the
// saved one), then snapshots the preset and saves the state.
void FollowCamera::SetCameraState(int value)
{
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

// Moves to the next view in the state list, wrapping round.
void FollowCamera::SelectNextCameraState()
{
    stateIndex = stateIndex + 1;
    if (stateIndex >= stateCount)
        stateIndex = 0;

    int value = states[stateIndex];
    cameraState = value;
    SetCameraState(value);
}
