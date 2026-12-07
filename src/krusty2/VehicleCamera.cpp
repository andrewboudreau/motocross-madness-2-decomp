// VehicleCamera.cpp
//
// The follow camera for a vehicle: it chases the vehicle along its heading,
// or follows the scene character, car or shadow caster the race points it at.

#include "Terrain.h"
#include "VehicleCamera.h"
#include "D3DIMSoulTree.h"
#include "CarProcedural.h"
#include "CollisionCharacter.h"
#include "TrackGame.h"
#include "Tire.h"
#include "CameraState.h"

// The zero vector and the three unit axes.
static const Vector3 kVec3Zero = Vector3(0.0f, 0.0f, 0.0f);
static const Vector3 kVec3XAxis = Vector3(1.0f, 0.0f, 0.0f);
static const Vector3 kVec3YAxis = Vector3(0.0f, 1.0f, 0.0f);
static const Vector3 kVec3ZAxis = Vector3(0.0f, 0.0f, 1.0f);

VehicleCamera::VehicleCamera(int flags) : FollowCamera(flags)
{
    vehicle = NULL;
    vehicleMode = true;
    targetPointCached = 0;
    targetHeadingCached = 0;
    targetCar = NULL;
    targetCaster = NULL;
    targetCharacter = NULL;
    cachedTargetPoint = kVec3Zero;
    cachedTargetHeading = kVec3Zero;
}

VehicleCamera::~VehicleCamera() {}

VehicleCamera* VehicleCamera::SetupVehicleCamera(void* context, float fieldOfViewEaseRate, float distanceEaseRate, float initialLookAhead,
                                                    float initialFollowHeight, float initialYawOffset, int capacity, int count,
                                                    const int* list)
{
    if (!SetupFollowCamera(context, fieldOfViewEaseRate, distanceEaseRate, initialLookAhead, initialFollowHeight, initialYawOffset, capacity, count, list))
        return NULL;
    return this;
}

// The velocity of what the camera follows: the vehicle's, the scene
// character's node velocity or the car's path velocity; zero when there is
// no target.
Vector3 VehicleCamera::GetTargetVelocity()
{
    if (vehicleMode)
        return *reinterpret_cast<const Vector3*>(&vehicle->velocity);
    if (targetCharacter)
        return *reinterpret_cast<const Vector3*>(&targetCharacter->nodeVelocity);
    if (targetCar)
        return targetCar->pathVelocity;
    return kVec3Zero;
}

Vector3 VehicleCamera::CachedTargetHeading()
{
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

// The position of what the camera follows: the vehicle model's, the scene
// character model's (its first child's when it has one), the car model's or
// the shadow caster's; zero when there is no target.
Vector3 VehicleCamera::TargetPoint()
{
    Vector3 position;
    if (vehicleMode) {
        vehicle->modelNode->GetPositionIn(NULL, reinterpret_cast<Vec3*>(&position));
        return position;
    }
    if (targetCharacter) {
        SoultreeObject* model = targetCharacter->modelNode;
        if (model->firstChild)
            model->firstChild->GetPositionIn(NULL, reinterpret_cast<Vec3*>(&position));
        else
            model->GetPositionIn(NULL, reinterpret_cast<Vec3*>(&position));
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

static inline Vector3 Add(const Vector3& a, const Vector3& b)
{
    return Vector3(a.x + b.x, a.y + b.y, a.z + b.z);
}

Vector3 VehicleCamera::CachedTargetPoint()
{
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

// A fixed view: places the eye beside and behind the target along its
// heading, leads it by the heading's climb (y / 32.2 * 1.5) and raises it 7
// above the ground (21 for a scene target), or to 1 below the target when
// that is higher. The field of view, 10 to 70, widens as the horizontal
// distance to the raised target point shrinks; the camera then looks at that
// point.
//! codegen: the climb's two products and the lift's y of heading * lead -> FOLLOW_CAMERA.md#vehiclecameralookattargetpoint
void VehicleCamera::LookAtTargetPoint()
{
    Vector3 heading = CachedTargetHeading();
    Vector3 base = CachedTargetPoint();
    float lead = (float)(heading.y * 0.0310559f) * 1.5f;
    Vector3 side(heading.z, 0.0f, -heading.x);
    eyePosition = Add(Add(Add(base, heading * lead), heading * -0.2f), side * 0.45f);
    subject->QueryGround(reinterpret_cast<Vec3*>(&eyePosition), NULL, 0, NULL);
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

// The look-back view: 17 from a vehicle, 60 from a scene target.
void VehicleCamera::ApplyReverseViewPreset()
{
    followPitch = 0.75f;
    followYaw = 3.1415927f;
    followDistance = vehicleMode ? 17.0f : 60.0f;
    targetFieldOfView = 85.0f;
}

// Keeps the view while the followed vehicle is crashed; otherwise cycles the
// views when following a vehicle, or returns to the chase view.
void VehicleCamera::SelectNextCameraState()
{
    if (vehicleMode && vehicle && vehicle->crashState)
        return;
    if (!vehicleMode) {
        cameraState = kCameraChase;
        SetCameraState(kCameraChase);
    } else {
        FollowCamera::SelectNextCameraState();
    }
}

float FastInvSqrt(float value);

static inline Vector3 Sub(const Vector3& a, const Vector3& b)
{
    return Vector3(a.x - b.x, a.y - b.y, a.z - b.z);
}

static inline float LengthSquared(const Vector3& v)
{
    return v.z * v.z + ((v.x * v.x) + (v.y * v.y));
}

// The heading the camera follows, flattened to the ground plane and
// normalised. Below speed 10 the vehicle's facing turns towards its direction
// of travel by speed / 10 and the result eases from the last heading; faster,
// the heading is the velocity. A scene target gives its model's first axis.
//! codegen: the normalisations written out, the lead weight divided by 10 -> FOLLOW_CAMERA.md#vehiclecameracomputefollowheading
Vector3 VehicleCamera::ComputeFollowHeading()
{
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
static inline float AngleWeight(float angle)
{
    float weight = 1.0f - FollowCameraAbs(angle) * 0.63661975f;
    if (0.0f > weight)
        weight = 0.0f;
    return weight;
}

// |v|, exact when it is 1.
//! codegen: the squares summed as (x*x) + y*y + z*z -> FOLLOW_CAMERA.md#vehiclecameracomputelookaheadpoint
static inline float Length(const Vector3& v)
{
    float squared = (v.x * v.x) + v.y * v.y + v.z * v.z;
    if (squared == 1.0f)
        return 1.0f;
    return FastSqrt(squared);
}

// `value` scaled down while climbing or diving faster than 5.
static inline float ClimbScale(float y, float length, float value)
{
    if (length != 0.0f) {
        if (y < -5.0f)
            return (y / length + 1.0f) * value;
        if (y > 5.0f)
            return (1.0f - y / length) * value;
    }
    return value;
}

// The wheel the chase position watches: the first driven wheel when the
// vehicle has any, else the first wheel. The wheels are Tires, as Bike's
// loader reads them.
static inline Tire* PickCameraWheel(Vehicle* vehicle)
{
    if (vehicle->drivenWheelCount) {
        for (int i = 0; i < vehicle->wheelCount; i++) {
            if (((Tire*)vehicle->wheelList[i])->engine)
                return (Tire*)vehicle->wheelList[i];
        }
    }
    return (Tire*)vehicle->wheelList[0];
}

// The chase position: behind the target along the followed heading turned
// by the turn yaw (and, in the rider view, pitched by the vehicle's saved
// pitch), at a distance scaled by the view angles, the zoom and the speed,
// raised by a share of the climb and lifted where the ground ahead rises.
//! codegen: one pointer scales both ranges; the short range's 0.25 in its first product -> FOLLOW_CAMERA.md#vehiclecameracomputelookaheadpoint
Vector3 VehicleCamera::ComputeLookAheadPoint(unsigned char a, float dt)
{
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
            subject->QueryGround(reinterpret_cast<Vec3*>(&ground), NULL, 0, NULL);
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

// TargetPoint led by the target's velocity times the frame time (at most
// 0.2), unless the camera looks at the target, the game is paused or the
// vehicle has crashed.
Vector3 VehicleCamera::GetLeadTargetPoint(float dt)
{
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

// The vehicle model's position, raised by 5.
Vector3 VehicleCamera::GetOnboardEyePosition()
{
    Vector3 position;
    vehicle->modelNode->GetPositionIn(NULL, reinterpret_cast<Vec3*>(&position));
    position.y += 5.0f;
    return position;
}

// The vehicle's crash yaw; when it crashed upside down the world yaw also
// turns by pi.
float VehicleCamera::GetCrashYaw()
{
    float value = vehicle->crashYaw;
    if (vehicle->crashedUpsideDown)
        worldYaw += 3.1415927f;
    return value;
}

// The turn yaw from the zoom and the vehicle's turn rate: 0.3 of it outside
// the rider view, none when `flag` is set or no vehicle is followed; 0.4 of
// it in the rider view.
void VehicleCamera::UpdateTurnYaw(bool flag)
{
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

// FollowCamera's settle test with the vehicle's tolerances: while the vehicle
// moves faster than 0.1 a point within 10 of the eased position is accepted,
// otherwise within 0.01.
//! codegen: the two bool result joins -> FOLLOW_CAMERA.md#vehiclecameratrysettleonpoint
bool VehicleCamera::TrySettleOnPoint(const Vector3& point, bool enable, bool force)
{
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

float VehicleCamera::GetRoll()
{
    return vehicle->savedRoll;
}

bool VehicleCamera::ShouldFollowSubject()
{
    return FollowCamera::ShouldFollowSubject() || IsSubjectUncrashed();
}
