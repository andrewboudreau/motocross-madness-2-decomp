// SoultreePhysicsCallees.h
//
// The free functions SoulTreePhysics.cpp calls: its own contact solver, and
// the headers that declare the others.
#ifndef SOULTREE_PHYSICS_CALLEES_H
#define SOULTREE_PHYSICS_CALLEES_H

#include "SoultreePhysicsTypes.h"
#include "ContactImpulse.h"
#include "ObjectPlacement.h"

// The body's sceneNode and centerNode are SoultreeObjects (SoultreeObject.h,
// which Math3D.h includes).

// cdecl helpers outside this class.
extern "C++" {
// AddAccelerationWithoutReversal is in Math3D.h.
}


// The unit's own contact solver. ContactSolveImpulse is in ContactImpulse.h,
// FindObjectPlacement in ObjectPlacement.h.
void ResolveContactImpulse(float restitution, float invMass, SoultreeObject* node,
                           const Vec3* normal, const Vec3* relVel, const Vec3* arm,
                           Vec3* invInertia, const Vec3* angScale, Vec3* angVel,
                           Vec3* velocity, float* impulseOut, int scaleBits);


// Vec3ScaleCall is among Math3D.h's vector operators as functions.

#endif
