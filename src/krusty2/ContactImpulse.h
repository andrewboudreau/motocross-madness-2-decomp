// ContactImpulse.h
//
// The contact impulse solver, which SoulTreePhysics.cpp defines. It has a header
// of its own so that the physics object and the vehicle can include it without
// a cycle.
#ifndef CONTACT_IMPULSE_H
#define CONTACT_IMPULSE_H

#include "Math3D.h"

class SoultreeObject;

// The impulse between bodies A and B at a contact with normal n. It goes to
// *outJ and is applied to A, and to B unless velB is null; nodeA and nodeB are
// the bodies' scene nodes. Both ApplyBodyContactImpulse overrides call it.
void ContactSolveImpulse(float restitution, const Vec3* n, float invMassA, SoultreeObject* nodeA,
                         const Vec3* dispA, const Vec3* rA, const Vec3* invInertiaA,
                         Vec3* angVelA, Vec3* velA, float invMassB, SoultreeObject* nodeB,
                         const Vec3* dispB, const Vec3* rB, const Vec3* invInertiaB,
                         Vec3* angVelB, Vec3* velB, float* outJ);

#endif
