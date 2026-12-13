// BikeCamera.cpp
//
// The follow camera for a bike and its rider.

#include "BikeCamera.h"
#include "D3DIMSoulTree.h"
#include "Wrecker.h"
#include "BikeCore.h"

// The zero vector and the three unit axes; nothing in this file reads them.
static const Vector3 kVec3Zero = Vector3(0.0f, 0.0f, 0.0f);
static const Vector3 kVec3XAxis = Vector3(1.0f, 0.0f, 0.0f);
static const Vector3 kVec3YAxis = Vector3(0.0f, 1.0f, 0.0f);
static const Vector3 kVec3ZAxis = Vector3(0.0f, 0.0f, 1.0f);

// A vector's x, read by value.
//! codegen: these two give retail's load order -> FOLLOW_CAMERA.md#vectorx-bikecameradot-and-krustycameradot
static inline float VectorX(const Vector3& v) { return v.x; }

// The dot product GetStateFiveFollowPoint uses.
static inline float BikeCameraDot(const Vector3& a, const Vector3& b)
{
    return a.z * b.z + (VectorX(a) * b.x + a.y * b.y);
}

BikeCamera::BikeCamera(int flags) : VehicleCamera(flags)
{
    bike = NULL;
}

BikeCamera::~BikeCamera() {}

BikeCamera* BikeCamera::SetupBikeCamera(RenderTarget* context, float fieldOfViewEaseRate, float distanceEaseRate, float initialLookAhead,
                                              float initialFollowHeight, float initialYawOffset, int capacity, int count,
                                              const int* list)
{
    if (!SetupVehicleCamera(context, fieldOfViewEaseRate, distanceEaseRate, initialLookAhead, initialFollowHeight, initialYawOffset, capacity, count, list))
        return NULL;
    return this;
}

// Keeps the rider's head and the target point on screen, at lower rates when
// the crash reason is 6.
void BikeCamera::SteerToKeepTargetOnScreen(float dt)
{
    bool special = bike->crashReason == 6;
    float raiseRate;
    float lowerRate;
    if (special) {
        raiseRate = 2.5f;
        lowerRate = 4.0f;
    } else {
        raiseRate = 5.0f;
        lowerRate = 5.0f;
    }
    SoultreeObject* headPart = bike->riderCharacter->modelNode->FindByName("Head");
    Vector3 head;
    headPart->GetPositionIn(NULL, reinterpret_cast<Vec3*>(&head));
    SetTableEntry(0, &head, NULL, &raiseRate, &lowerRate, NULL, NULL);
    SetTableEntry(1, &targetPoint, NULL, &raiseRate, &lowerRate, NULL, NULL);
    SteerToKeepPointsOnScreen(dt, bike->wrecker->wreckState != 1, special);
}

// 38% of the way from the rider's head to the target point.
Vector3 BikeCamera::GetTargetPoint()
{
    SoultreeObject* headPart = bike->riderCharacter->modelNode->FindByName("Head");
    Vector3 head;
    headPart->GetPositionIn(NULL, reinterpret_cast<Vec3*>(&head));
    Vector3 result;
    result.x = (targetPoint.x - head.x) * 0.38f + head.x;
    result.y = (targetPoint.y - head.y) * 0.38f + head.y;
    result.z = (targetPoint.z - head.z) * 0.38f + head.z;
    return result;
}

// In the crash view, the rider's position led by the wreck's velocity times
// dt (and by 4 - 0.006 * the target distance below a distance of 500);
// otherwise the target point moved along the followed heading by a distance
// from the speed along it, the zoom and the vehicle's reference speed. Raised
// by 3.
Vector3 BikeCamera::GetStateFiveFollowPoint(float dt)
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
    } else {
        float dot = BikeCameraDot(GetTargetVelocity(), followHeading);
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

// The rider's head position.
Vector3 BikeCamera::GetOnboardEyePosition()
{
    SoultreeObject* headPart = bike->riderCharacter->modelNode->FindByName("Head");
    Vector3 head;
    headPart->GetPositionIn(NULL, reinterpret_cast<Vec3*>(&head));
    return head;
}

void BikeCamera::HideSubject()
{
    static_cast<D3DIMSoultreeObject*>(bike->modelNode)->ClearScreenRects();
    static_cast<D3DIMSoultreeObject*>(bike->riderCharacter->modelNode)->ClearScreenRects();
}

void BikeCamera::ShowSubject()
{
    bike->modelNode->ClearFlag14c();
    bike->riderCharacter->modelNode->ClearFlag14c();
}

float BikeCamera::GetRoll()
{
    return bike->savedCosRoll * bike->savedRoll;
}

bool BikeCamera::ShouldFollowSubject()
{
    return FollowCamera::ShouldFollowSubject() || !vehicleMode || !bike->crashState ||
           (bike->crashReason == 6 && bike->wrecker->wreckState != 3);
}
