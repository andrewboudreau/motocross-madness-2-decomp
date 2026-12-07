// VehicleReset.cpp
//
// Sets a vehicle's body upright, facing the way it faced, and resets its
// steering.

#include <math.h>
#include <float.h>
#include "Vehicle.h"
#include "CollisionObject.h"
#include "SoultreePhysicsCallees.h"

// When the facing vector has no horizontal part it is rebuilt from the
// previous up vector, with the sign of its y. Then the body is set upright
// with no roll or pitch, that orientation is saved, and the steering node is
// reset.
void Vehicle::ResetBodyOrientation()
{
    if (bodyForward.x == 0.0f && bodyForward.z == 0.0f) {
        float s = bodyForward.y >= 0.0f ? -1.0f : 1.0f;
        bodyForward = s * bodyUp;
    }
    bodyUp = kVec3YAxis;
    bodyForward.y = 0.0f;
    StoreBodyAxes(1, 0);
    LoadBodyAxes();
    bodyCosRoll = 1.0f;
    bodyCosPitch = 1.0f;
    bodyRoll = 0.0f;
    bodyPitch = 0.0f;
    bodySinRoll = 0.0f;
    bodySinPitch = 0.0f;
    savedForward = bodyForward;
    savedUp = bodyUp;
    savedYaw = bodyYaw;
    savedPitch = bodyPitch;
    savedRoll = bodyRoll;
    savedSinRoll = bodySinRoll;
    savedCosRoll = bodyCosRoll;
    savedCosPitch = bodyCosPitch;
    savedSinPitch = bodySinPitch;
    steerState->node->SetPosition(kVec3Zero);
    steerState->node->SetAxesPtr(&bodyForward, &bodyUp, 0, 1);
    steerState->SetAngle(0, poseNode);
}
