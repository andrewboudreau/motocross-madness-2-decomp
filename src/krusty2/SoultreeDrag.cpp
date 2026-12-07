// SoultreeDrag.cpp
//
// The air drag on a physics body.
#include <math.h>
#include <string.h>
#include "SoultreePhysicsBaseObject.h"
#include "SoultreePhysicsCallees.h"
#include "SoultreePhysicsContact.h"

// Adds the drag, against the velocity and growing with the square of the speed,
// to *force. Within one step it may take away at most the speed left in
// *speedBudget, which is charged with the speed it takes.
//! codegen: the magnitude through s, den before num, the scaled product in a temporary -> SOULTREE_DRAG.md#applydrag
void SoultreePhysicsBaseObject::ApplyDrag(Vec3* force, float* speedBudget)
{
    if (prevSpeed <= 0.001f)
        return;
    float dragScale = -(dragCoefficient * linearSpeed);
    scratchVector = velocity * dragScale;
    const Vec3& s = scratchVector;
    float length = s.z * s.z + (s.x * s.x + s.y * s.y);
    if (length == 1.0f) {
        length = 1.0f;
    } else {
        length = FastSqrt(length);
        if (length <= 0.0f)
            return;
    }
    if (linearSpeed == 0.0f)
        return;
    float den = stepTime;
    float num = bodyMass;
    float charge = linearSpeed;
    if (*speedBudget < charge)
        charge = *speedBudget;
    if (charge <= 0.0f)
        charge = 0.0f;
    float massRate = num / den;
    float limit = massRate * charge;
    Vec3 drag;
    if (length > limit) {
        Vec3 scaled = scratchVector * (limit / length);
        *speedBudget -= charge;
        drag = scaled;
    } else {
        *speedBudget -= length / massRate;
        drag = scratchVector;
    }
    scratchVector2 = drag;
    *force += scratchVector2;
}
