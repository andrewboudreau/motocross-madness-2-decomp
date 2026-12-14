// SelectiveGravityModel.h
//
// Gravity for a chosen set of bodies, rather than for everything: the wrecker
// adds its rigid body to one.
#ifndef SELECTIVE_GRAVITY_MODEL_H
#define SELECTIVE_GRAVITY_MODEL_H

// Wrecker.h includes this header for the model the wrecker creates. Math3D.h
// stays in SelectiveGravityModel.cpp: its per-file constant vectors would clash
// with the Vector3 set wrecker.cpp defines for itself.
#include "core/GameObject.h"
#include "Vec3.h"

// A body the model pulls on, as the model sees it: PhysicsBody's force input
// and its mass.
//! codegen: kept; PhysicsBody in its place moves BikeRace::CreateRacers -> SELECTIVEGRAVITYMODEL.md#header
class GravityBody : public GameObject {
public:
    // PhysicsBody's slots from SetName on, by name only (the model calls none of them).
    virtual void SetName(); virtual void SetNode(); virtual void SetMass(); virtual void SetInertia();
    virtual void UnknownVirtualSlot31(); virtual void UnknownVirtualSlot32(); virtual void SetInitialVelocity();
    virtual void SetInitialAngularVelocity(); virtual void SyncActiveWithEnabled();
    virtual void AddWorldForceAtWorldPoint();
    virtual void AddWorldForce(Vec3 force);
    char field_0x2c[0x14c];
    float mass;
};

class SelectiveGravityModel : public GameObject {
public:
    explicit SelectiveGravityModel(int flags);
    virtual ~SelectiveGravityModel();
    virtual int Tick(float dt);                                // steps the model unless its owner does
    virtual int Step(float dt);             // pulls each body down by its weight
    virtual void AddBody(GravityBody* body);
    //! codegen: defined in the class, so its copy follows the vector initializers -> SELECTIVEGRAVITYMODEL.md#setgravity
    virtual void SetGravity(float g) { gravity = g; }

    float gravity;          // 32.2 (feet per second squared) to begin with
    GravityBody** bodies;   // grown by AddBody, freed by the destructor
    int bodyCount;
    int manualStep;         // set when the owner steps the model itself (the wrecker does)
};

#endif
