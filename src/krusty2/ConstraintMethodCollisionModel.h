// ConstraintMethodCollisionModel.h
//
// The collision model that keeps a physics body out of the terrain and out of
// other collision objects, with impulses at the contacts and probe points
// tested against the ground.
#ifndef CONSTRAINT_METHOD_COLLISION_MODEL_H
#define CONSTRAINT_METHOD_COLLISION_MODEL_H

#include "CollisionObject.h"   // the base
#include "Vec3.h"

class PhysicsBody;      // PhysicsBody.h
class SoultreeObject;   // SoultreeObject.h

class Terrain;

// A probe point: a point on a scene node that Step tests against the ground.
struct ConstraintProbe {
    Vec3 localPoint;    // point in the owner node's space
    SoultreeObject* node;  // owner node
    int hit;               // set by Step's last ground query
    Vec3 normal;        // surface normal recorded by that query
};

class ConstraintMethodCollisionModel : public CollisionObject {
public:
    ConstraintMethodCollisionModel(int flags);
    virtual void UnknownVirtualSlot2();                      // empty

    // GameObject's virtuals.
    virtual ~ConstraintMethodCollisionModel();
    virtual GameObject* SetRenderContext(void* context);
    virtual int Tick(float dt);
    virtual int Step(float dt);
    virtual int Render3D();

    void SetBody(PhysicsBody* b, int useNodeModel, const char* shapePath);
    void AddProbePoint(Vec3 point, SoultreeObject* node);
    // The impulse response to a contact; the .cpp describes the solver.
    void ApplyContactImpulse(PhysicsBody* other, float t, Vec3 offset, Vec3 point, Vec3 normal);

    float restitution;                // restitution e in -(1+e) v.n
    float field_0xbc;                // 0.9 from the constructor
    float dt;                        // Step's dt
    PhysicsBody* body;
    int refreshPending;  // the next Step snaps the placement instead of updating it, and clears this
    Vec3 contactPoint;            // world contact point of the last impulse
    int field_0xd8;
    int field_0xdc;
    int field_0xe0;
    Terrain* terrain;  // the probes' ground (its QueryGround); 0 skips them
    int manualStep;  // set when the owner steps the model itself (the wrecker does)
    int shapeCollisionEnabled;                  // 1 after the constructor
    float damping;                   // velocity *= 1 - dt*damping
    float impulseLoss;                // impulse *= 1 - impulseLoss
    float maxImpulse;                // 0 = unlimited
    float maxSpeed;                  // 0 = unlimited
    int probeCount;
    ConstraintProbe* probes;
    int applyImpulses;                 // 1 after the constructor
};

#endif
