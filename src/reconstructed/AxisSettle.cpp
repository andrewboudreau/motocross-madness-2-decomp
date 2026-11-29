// 0x004cb6e0 (1058 bytes, __cdecl): adds an acceleration to a body's acceleration without
// letting it start an axis at rest or reverse a moving one.  The function sits alone between
// PeakHold.cpp (0x4cb668..) and PhysicsBody (0x4cbc50..) with the Math3D.h vector set
// .CRT$XCU 220-223 (0x4cbb10.., globals 0x689970..) behind it, suggesting a separate unit
// (strong inference, Pe..Ph; no __FILE__ string, no RTTI).  Called from KrustyBike 0x495d51
// and SoulTreePhysics 0x50229f, both ApplyWorldTorque, as (&angularVelocity, angularAccel,
// the torque's local acceleration, stepTime, 0); velocity and accel are named from those
// callers.  The function name describes the arithmetic (tier 3); what kind of torque it
// models (friction, say) is not established.
//
// For each axis k (bit 1 << k of 'mask'), nothing happens when added[k] is zero.  Otherwise:
//  * axis free (bit clear) and at rest (velocity[k] == 0): a nonzero accel[k] of the opposite
//    sign to added[k] either absorbs it (|accel| > |added|) or is zeroed;
//  * axis masked or moving: with t = velocity[k] + dt*accel[k] and d = dt*added[k],
//    accel[k] += added[k] unless t and d have opposite signs with |t| <= |d| and t != 0, in
//    which case the step would reverse the axis and velocity[k] and accel[k] are zeroed.
// Retail writes the sum as accel + added on the x axis and added + accel on y and z, so the
// three axes are spelled out rather than generated from one helper.
#include "math/Math3D.h"

// Sign as -1 / +1 (zero counts as positive) and the magnitude by conditional negation: retail
// compares against 0.0f and uses fchs, not fabs.
inline int SignOf(float x)
{
    return x < 0.0f ? -1 : 1;
}

inline float Magnitude(float x)
{
    return x < 0.0f ? -x : x;
}

void AddAccelerationWithoutReversal(float* velocity, float* accel, const float* added, float dt,
                                    unsigned char mask)
{
    if (added[0] != 0.0f) {
        if (!(mask & 1) && velocity[0] == 0.0f) {
            if (accel[0] != 0.0f && SignOf(accel[0]) != SignOf(added[0])) {
                if (Magnitude(accel[0]) > Magnitude(added[0]))
                    accel[0] = accel[0] + added[0];
                else
                    accel[0] = 0.0f;
            }
        } else {
            float t = dt * accel[0] + velocity[0];
            float d = dt * added[0];
            if (SignOf(t) == SignOf(d) || Magnitude(t) > Magnitude(d) || t == 0.0f) {
                accel[0] = accel[0] + added[0];
            } else {
                velocity[0] = 0.0f;
                accel[0] = 0.0f;
            }
        }
    }
    if (added[1] != 0.0f) {
        if (!(mask & 2) && velocity[1] == 0.0f) {
            if (accel[1] != 0.0f && SignOf(accel[1]) != SignOf(added[1])) {
                if (Magnitude(accel[1]) > Magnitude(added[1]))
                    accel[1] = added[1] + accel[1];
                else
                    accel[1] = 0.0f;
            }
        } else {
            float t = dt * accel[1] + velocity[1];
            float d = dt * added[1];
            if (SignOf(t) == SignOf(d) || Magnitude(t) > Magnitude(d) || t == 0.0f) {
                accel[1] = added[1] + accel[1];
            } else {
                velocity[1] = 0.0f;
                accel[1] = 0.0f;
            }
        }
    }
    if (added[2] != 0.0f) {
        if (!(mask & 4) && velocity[2] == 0.0f) {
            if (accel[2] != 0.0f && SignOf(accel[2]) != SignOf(added[2])) {
                if (Magnitude(accel[2]) > Magnitude(added[2]))
                    accel[2] = added[2] + accel[2];
                else
                    accel[2] = 0.0f;
            }
        } else {
            float t = dt * accel[2] + velocity[2];
            float d = dt * added[2];
            if (SignOf(t) == SignOf(d) || Magnitude(t) > Magnitude(d) || t == 0.0f) {
                accel[2] = added[2] + accel[2];
            } else {
                velocity[2] = 0.0f;
                accel[2] = 0.0f;
            }
        }
    }
}
