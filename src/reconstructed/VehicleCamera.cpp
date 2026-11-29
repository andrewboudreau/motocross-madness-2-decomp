#include "../krusty2/broadphase/Terrain.h"
#include "VehicleCamera.h"
#include "D3DIMSoulTree.h"
#include "CarProcedural.h"
#include "../krusty2/motion/CollisionCharacter.h"
#include "TrackGame.h"
#include "../krusty2/tire/Tire.h"
#include "CameraState.h"

// The four Math3D vector constants (.CRT$XCU 336-339, initialisers
// 0x0052ced0..0x0052d00b): 0x0068a728, 0x0068a738, 0x0068a748 and
// 0x0068a718. The constructor and 0x0052bb60 read the zero vector.
static const Vector3 kVec3Zero = Vector3(0.0f, 0.0f, 0.0f);
static const Vector3 kVec3XAxis = Vector3(1.0f, 0.0f, 0.0f);
static const Vector3 kVec3YAxis = Vector3(0.0f, 1.0f, 0.0f);
static const Vector3 kVec3ZAxis = Vector3(0.0f, 0.0f, 1.0f);

// 0x0052b920
VehicleCamera::VehicleCamera(int flags) : FollowCamera(flags) {
    vehicle = 0;
    vehicleMode = true;
    targetPointCached = 0;
    targetHeadingCached = 0;
    targetCar = 0;
    targetCaster = 0;
    targetCharacter = 0;
    cachedTargetPoint = kVec3Zero;
    cachedTargetHeading = kVec3Zero;
}

// 0x0052b9d0: an explicit empty destructor (vptr store, then FollowCamera's).
VehicleCamera::~VehicleCamera() {}

// 0x0052b9e0
VehicleCamera* VehicleCamera::SetupVehicleCamera(void* context, float fieldOfViewEaseRate, float distanceEaseRate, float initialLookAhead,
                                                    float initialFollowHeight, float initialYawOffset, int capacity, int count,
                                                    const int* list) {
    if (!SetupFollowCamera(context, fieldOfViewEaseRate, distanceEaseRate, initialLookAhead, initialFollowHeight, initialYawOffset, capacity, count, list))
        return 0;
    return this;
}

// 0x0052ba30: the tracked point: the vehicle's in vehicle mode, else the
// first set target, else the global default.
Vector3 VehicleCamera::GetTargetVelocity() {
    if (vehicleMode)
        return *reinterpret_cast<const Vector3*>(&vehicle->velocity);
    if (targetCharacter)
        return *reinterpret_cast<const Vector3*>(&targetCharacter->nodeVelocity);
    if (targetCar)
        return targetCar->pathVelocity;
    return kVec3Zero;
}

// 0x0052bac0
Vector3 VehicleCamera::CachedTargetHeading() {
    if (vehicleMode) {
        targetHeadingCached = 0;
        return *reinterpret_cast<const Vector3*>(&vehicle->takeoffVelocity);
    }
    if (!targetHeadingCached) {
        cachedTargetHeading = GetTargetVelocity();
        targetHeadingCached = 1;
    }
    return cachedTargetHeading;
}

// 0x0052bb60: part 0 of the vehicle's +0x3bc in vehicle mode; else the first
// target's model (its +0x140 child when set), the second target's +0x34
// translation, the +0x38c translation, or the global default.
Vector3 VehicleCamera::TargetPoint() {
    Vector3 position;
    if (vehicleMode) {
        vehicle->modelNode->GetPositionIn(0, reinterpret_cast<Vec3*>(&position));
        return position;
    }
    if (targetCharacter) {
        SoultreeObject* model = targetCharacter->modelNode;
        if (model->firstChild)
            model->firstChild->GetPositionIn(0, reinterpret_cast<Vec3*>(&position));
        else
            model->GetPositionIn(0, reinterpret_cast<Vec3*>(&position));
        return position;
    }
    if (targetCar) {
        targetCar->carModel->GetPosition(reinterpret_cast<Vec3*>(&position));
        return position;
    }
    if (targetCaster) {
        targetCaster->GetPosition(reinterpret_cast<Vec3*>(&position));
        return position;
    }
    return kVec3Zero;
}

static inline Vector3 Add(const Vector3& a, const Vector3& b) {
    return Vector3(a.x + b.x, a.y + b.y, a.z + b.z);
}

// 0x0052bc50
Vector3 VehicleCamera::CachedTargetPoint() {
    if (vehicleMode) {
        targetPointCached = 0;
        return *reinterpret_cast<const Vector3*>(&vehicle->takeoffPosition);
    }
    if (!targetPointCached) {
        cachedTargetPoint = TargetPoint();
        targetPointCached = 1;
    }
    return cachedTargetPoint;
}

// 0x0052bcf0: places the camera beside and behind the heading, leads it by
// the heading's climb (y / 32.2 * 1.5), keeps it above the base point and
// derives the field of view (+0x258, 10..70) from the horizontal distance to
// the raised target point, then aims at that point (Camera slot 29). Retail
// multiplies by 1/32.2 and 1.5 separately (VC6 folds the two constants of a
// plain product, hence the float cast), and the 0.19 lift reuses the y of
// heading * lead.
void VehicleCamera::LookAtTargetPoint() {
    Vector3 heading = CachedTargetHeading();
    Vector3 base = CachedTargetPoint();
    float lead = (float)(heading.y * 0.0310559f) * 1.5f;
    Vector3 side(heading.z, 0.0f, -heading.x);
    eyePosition = Add(Add(Add(base, heading * lead), heading * -0.2f), side * 0.45f);
    subject->QueryGround(reinterpret_cast<TerrainVec3*>(&eyePosition), 0, 0, 0);
    if (heading.y > 10.0f)
        base.y += (heading * lead).y * 0.19f;
    if (vehicleMode) {
        float low = eyePosition.y + 7.0f;
        float high = base.y - 1.0f;
        eyePosition.y = high > low ? high : low;
    } else {
        float low = eyePosition.y + 21.0f;
        float high = base.y - 1.0f;
        eyePosition.y = high > low ? high : low;
    }
    Vector3 target = targetPoint;
    target.y += 3.0f;
    float dx = FollowCameraAbs(eyePosition.x - target.x);
    float dz = FollowCameraAbs(eyePosition.z - target.z);
    float closeness = (200.0f - FastSqrt(dx * dx + dz * dz)) * 0.0055555557f;
    targetFieldOfView = closeness * 60.0f + 10.0f;
    if (targetFieldOfView < 10.0f)
        targetFieldOfView = 10.0f;
    if (targetFieldOfView > 70.0f)
        targetFieldOfView = 70.0f;
    LookAt(target);
}

// 0x0052bfa0: preset; distance 17 in vehicle mode, else 60.
void VehicleCamera::ApplyReverseViewPreset() {
    followPitch = 0.75f;
    followYaw = 3.1415927f;
    followDistance = vehicleMode ? 17.0f : 60.0f;
    targetFieldOfView = 85.0f;
}

// 0x0052bff0: holds while the vehicle reports +0x444; otherwise cycles the
// state list in vehicle mode or resets to state 0.
void VehicleCamera::SelectNextCameraState() {
    if (vehicleMode && vehicle && vehicle->crashState)
        return;
    if (!vehicleMode) {
        cameraState = kCameraChase;
        SetCameraState(kCameraChase);
    } else {
        FollowCamera::SelectNextCameraState();
    }
}

float FastInvSqrt(float value); // 0x00460c00

static inline Vector3 Sub(const Vector3& a, const Vector3& b) {
    return Vector3(a.x - b.x, a.y - b.y, a.z - b.z);
}

static inline float LengthSquared(const Vector3& v) {
    return v.z * v.z + ((v.x * v.x) + (v.y * v.y));
}

// 0x0052c030: the heading the camera follows (slot 10 stores it at +0x29c),
// flattened to the ground plane and normalised. The three normalisations are
// written out with the squared length through LengthSquared: retail's slow
// branch scales x as `fld x; fmul st(1)`, which an inline normalising helper
// (or a squared length written in the body) turns into `fld st(0); fmul x`.
// The lead weight is `/ 10.0f` (the reciprocal constant 0x005511cc, not the
// literal 0.1f at 0x005507d0).
Vector3 VehicleCamera::ComputeFollowHeading() {
    Vector3 heading;
    if (vehicleMode) {
        if (FollowCameraAbs(vehicle->forwardSpeed) < 10.0f) {
            Vector3 velocity = GetTargetVelocity();
            if (!vehicle->movingForward)
                velocity = Vector3(-velocity.x, -velocity.y, -velocity.z);
            velocity.y = 0.0f;
            if (velocity.x == 0.0f && velocity.z == 0.0f)
                velocity = *reinterpret_cast<const Vector3*>(&vehicle->bodyForward);
            float scale = vehicle->linearSpeed;
            if (scale <= 0.01f)
                scale = 0.01f;
            Vector3 facing = *reinterpret_cast<const Vector3*>(&vehicle->bodyForward) * scale;
            facing.y = 0.0f;
            if (facing.x == 0.0f && facing.z == 0.0f)
                facing = velocity;
            heading = Add(Sub(velocity, facing) * (FollowCameraAbs(vehicle->forwardSpeed) / 10.0f), facing);
            if (!vehicle->movingForward)
                heading.y = heading.y * 0.5f;
            else
                heading.y = 0.0f;
            float lengthSquared = LengthSquared(heading);
            if (lengthSquared == 0.0f) {
                heading = kVec3Zero;
            } else {
                float inverseLength = FastInvSqrt(lengthSquared);
                heading.x *= inverseLength;
                heading.y *= inverseLength;
                heading.z *= inverseLength;
            }
            heading.x = followHeading.x * 0.82f + heading.x * 0.18f;
            heading.y = followHeading.y * 0.82f + heading.y * 0.18f;
            heading.z = followHeading.z * 0.82f + heading.z * 0.18f;
        } else {
            heading = GetTargetVelocity();
            if (!vehicle->movingForward) {
                heading = Vector3(-heading.x, -heading.y, -heading.z);
                heading.y = (float)(heading.y * 0.5f) * 0.18f + followHeading.y * 0.82f;
            } else {
                heading.y = 0.0f;
            }
            float lengthSquared = LengthSquared(heading);
            if (lengthSquared == 0.0f) {
                heading = kVec3Zero;
            } else {
                float inverseLength = FastInvSqrt(lengthSquared);
                heading.x *= inverseLength;
                heading.y *= inverseLength;
                heading.z *= inverseLength;
            }
        }
    } else {
        Vector3 other;
        if (targetCharacter) {
            SoultreeObject* model = targetCharacter->modelNode;
            if (model->firstChild)
                model->firstChild->GetAxes(reinterpret_cast<Vec3*>(&heading), reinterpret_cast<Vec3*>(&other));
            else
                model->GetAxes(reinterpret_cast<Vec3*>(&heading), reinterpret_cast<Vec3*>(&other));
        } else if (targetCar) {
            targetCar->carModel->GetAxes(reinterpret_cast<Vec3*>(&heading), reinterpret_cast<Vec3*>(&other));
        } else {
            heading = kVec3ZAxis;
        }
        heading.y = 0.0f;
        float lengthSquared = LengthSquared(heading);
        if (lengthSquared == 0.0f) {
            heading = kVec3Zero;
        } else {
            float inverseLength = FastInvSqrt(lengthSquared);
            heading.x *= inverseLength;
            heading.y *= inverseLength;
            heading.z *= inverseLength;
        }
    }
    return heading;
}

// 1 - |angle| / (pi / 2), at least 0.
static inline float AngleWeight(float angle) {
    float weight = 1.0f - FollowCameraAbs(angle) * 0.63661975f;
    if (0.0f > weight)
        weight = 0.0f;
    return weight;
}

// |v|, exact when it is 1.
static inline float Length(const Vector3& v) {
    float squared = (v.x * v.x) + v.y * v.y + v.z * v.z;
    if (squared == 1.0f)
        return 1.0f;
    return FastSqrt(squared);
}

// `value` scaled down while climbing or diving faster than 5.
static inline float ClimbScale(float y, float length, float value) {
    if (length != 0.0f) {
        if (y < -5.0f)
            return (y / length + 1.0f) * value;
        if (y > 5.0f)
            return (1.0f - y / length) * value;
    }
    return value;
}

// Inlined by slot 35: the first wheel with an engine attached when the
// vehicle has any (+0x56c), else the first wheel. The wheels are Tires
// (Bike's loader reads them as `(Tire*)wheelList[i]`).
static inline Tire* PickCameraWheel(Vehicle* vehicle) {
    if (vehicle->auxWheelCount) {
        for (int i = 0; i < vehicle->wheelCount; i++) {
            if (((Tire*)vehicle->wheelList[i])->engine)
                return (Tire*)vehicle->wheelList[i];
        }
    }
    return (Tire*)vehicle->wheelList[0];
}

// 0x0052c510: the chase position: behind the vehicle along the heading
// (+0x29c) turned by +0x308 (and, in state 3, pitched by the vehicle's
// +0x4c), at a distance scaled by the preset angles, zoom and speed, raised
// by a share of the climb and eased up over the rider when the subject
// lifts the point. Both range arms scale through one pointer, and the
// short range applies its 0.25 inside the first product: retail never
// stores `direction` directly before the reach product, and its short
// range takes x with `fld st(0)` (docs/VC6_PATTERN_CORPUS.md section 6,
// rules 5 and 6). The squared length is written `(x*x) + y*y + z*z` and
// `a` is tested as a byte, as retail does.
Vector3 VehicleCamera::ComputeLookAheadPoint(unsigned char a, float dt) {
    float distance;
    float offset;
    if (cameraState != kCameraRider) {
        Vector3 velocity = GetTargetVelocity();
        float along = velocity.z * followHeading.z + (velocity.x * followHeading.x + velocity.y * followHeading.y);
        distance = AngleWeight(followYaw) * AngleWeight(followPitch);
        float zoom = fieldOfView / maxFieldOfView;
        float scale = (float)(followDistance * 0.0111f) * zoom + 1.0f;
        if (a) {
            offset = 0.0f;
        } else {
            float speed = vehicleMode ? vehicle->referenceSpeed : 180.0f;
            offset = (float)((1.0f - followDistance * 0.0016666667f) * 1.8f) * (scale * scale * along / speed);
        }
        float length = vehicleMode ? vehicle->linearSpeed : Length(velocity);
        distance = zoom * distance + ClimbScale(velocity.y, length, offset);
        offset = (1.0f - zoom) * (velocity.y * 0.25f);
    } else {
        distance = 1.0f;
        offset = 0.0f;
    }
    if (isCrashView)
        distance *= 0.8f;
    Vector3 direction;
    if (cameraState == kCameraRider) {
        Vector3 side;
        side.x = followHeading.z;
        side.y = 0.0f;
        side.z = -followHeading.x;
        Vector3 pitched;
        D3DRMVectorRotate(&pitched, &followHeading, &side, -vehicle->savedPitch);
        D3DRMVectorRotate(&direction, &pitched, (Vector3*)&kVec3YAxis, turnYaw * 0.7f);
    } else {
        D3DRMVectorRotate(&direction, &followHeading, (Vector3*)&kVec3YAxis, turnYaw * 0.7f);
    }
    Vector3* scaled = &direction;
    if (cameraState != kCameraLookBack) {
        float scale = distance * lookAheadDistance;
        scaled->x *= scale;
        scaled->y *= scale;
        scaled->z *= scale;
    } else {
        float range = -lookAheadDistance;
        scaled->x *= (range *= 0.25f);
        scaled->y *= range;
        scaled->z *= range;
    }
    Vector3 position = Add(direction, targetPoint);
    Vector3 result = position;
    result.y = position.y + offset;
    if (vehicle->wheelCount > 0) {
        if (PickCameraWheel(vehicle)->penetration > -0.5f) {
            float reach = (float)(FollowCameraAbs(followPitch) * 0.63661975f) * 1.2f + 0.3f;
            Vector3 ahead = Add(direction * reach, targetPoint);
            Vector3 ground = ahead;
            subject->QueryGround(reinterpret_cast<TerrainVec3*>(&ground), 0, 0, 0);
            if (ground.y > ahead.y)
                lift = (ground.y - ahead.y) * 0.6f;
            else
                lift *= 0.01f;
        } else {
            lift *= 0.01f;
        }
        result.y += lift;
    }
    result.y += 3.0f;
    return result;
}

// 0x0052ca10: 0x0052bb60's position, led by the tracked point (slot 33)
// scaled by dt (at most 0.2) while the camera is free to follow.
Vector3 VehicleCamera::GetLeadTargetPoint(float dt) {
    Vector3 result = TargetPoint();
    if (cameraState != kCameraLookAtTarget && !g_TrackGame->paused) {
        if (vehicleMode) {
            if (!vehicle->crashState) {
                float lead = 0.2f < dt ? 0.2f : dt;
                result += GetTargetVelocity() * lead;
            }
        } else {
            float lead = 0.2f < dt ? 0.2f : dt;
            result += GetTargetVelocity() * lead;
        }
    }
    return result;
}

// 0x0052cb80: the vehicle's position 0, raised by 5.
Vector3 VehicleCamera::GetOnboardEyePosition() {
    Vector3 position;
    vehicle->modelNode->GetPositionIn(0, reinterpret_cast<Vec3*>(&position));
    position.y += 5.0f;
    return position;
}

// 0x0052cbd0: the vehicle's +0x45c; also turns +0x23c by pi when the vehicle
// flags +0x464.
float VehicleCamera::GetCrashYaw() {
    float value = vehicle->crashYaw;
    if (vehicle->crashedUpsideDown)
        worldYaw += 3.1415927f;
    return value;
}

// 0x0052cc00: +0x308 from the fov/zoom ratio and the vehicle's +0x43c.
void VehicleCamera::UpdateTurnYaw(bool flag) {
    float ratio = fieldOfView / maxFieldOfView;
    if (cameraState != kCameraRider) {
        if (!flag && vehicleMode)
            turnYaw = ratio * vehicle->turnRate * 0.3f;
        else
            turnYaw = 0.0f;
    } else {
        turnYaw = ratio * vehicle->turnRate * 0.4f;
    }
}

// 0x0052cc80: FollowCamera slot 36 with vehicle tolerances: while the
// vehicle's +0x434 is above 0.1 a point within 10 of the current values is
// accepted, otherwise within 0.01. The two `result` joins are retail's
// shapes: a constant `return` gets an immediate +0x277 store and shares the
// final `return false` tail, where retail materialises the 0 in al
// (`xor al, al; mov [esi+0x277], al`) and keeps a separate final tail.
bool VehicleCamera::TrySettleOnPoint(const Vector3& point, bool enable, bool force) {
    if (cameraState == kCameraLookBack)
        return true;
    if (enable) {
        if (vehicleMode) {
            if (vehicle->forwardSpeed > 0.1f) {
                if (!force && isSettled &&
                    FollowCameraAbs(positionEaseX->value - point.x) < 10.0f &&
                    FollowCameraAbs(positionEaseZ->value - point.z) < 10.0f &&
                    FollowCameraAbs(positionEaseY->value - point.y) < 10.0f) {
                    EasePositionToward(point);
                    EaseTargetToward(cachedTarget);
                }
            } else {
                bool result;
                if (force)
                    result = false;
                else {
                    if (!isSettled &&
                        FollowCameraAbs(positionEaseX->value - point.x) < 0.01f &&
                        FollowCameraAbs(positionEaseZ->value - point.z) < 0.01f &&
                        FollowCameraAbs(positionEaseY->value - point.y) < 0.01f) {
                        EasePositionToward(point);
                        EaseTargetToward(cachedTarget);
                        settleChecked = true;
                        return true;
                    }
                    result = isSettled;
                }
                settleChecked = true;
                return result;
            }
        } else {
            EasePositionToward(point);
        }
        settleChecked = true;
        return true;
    }
    if (vehicleMode && vehicle->forwardSpeed > 0.1f && settleChecked) {
        bool result;
        if (force)
            result = true;
        else {
            result = false;
            settleChecked = result;
        }
        return result;
    }
    return false;
}

// 0x0052cec0
float VehicleCamera::GetRoll() {
    return vehicle->savedRoll;
}

// 0x0052d010
bool VehicleCamera::ShouldFollowSubject() {
    return FollowCamera::ShouldFollowSubject() || IsSubjectUncrashed();
}
