// PhysicsBody.h
//
// The physics bodies. PhysicsBody holds what every body has: mass, inertia,
// velocities, the force and torque accumulators and the scene node it moves.
// PhysicsRigidBody integrates them as a rigid body.
#ifndef MCM2_PHYSICS_RIGIDBODY_PHYSICSBODY_H
#define MCM2_PHYSICS_RIGIDBODY_PHYSICSBODY_H

// Math3D.h is left to the .cpp files: its constant vectors would clash with the
// set that wrecker.cpp, which includes this header through Wrecker.h, defines
// for itself.
#include "Vec3.h"
#include "Quat.h"
#include "Matrix4.h"
#include "GraphicsTest.h"

class SoultreeObject;

// The state integrator: advances n floats of state by dt. deriv points at two
// blocks of n derivatives, this step's and then the previous step's.
typedef void (*IntegrateFn)(float dt, int n, float* state, float* deriv);

// A body with mass and inertia that moves a scene node. PhysicsBody keeps the
// state; a derived class takes the forces and torques and integrates them.
class PhysicsBody : public GraphicsTest {
public:
    // flags are the GameObject flags.
    explicit PhysicsBody(int flags);
    virtual ~PhysicsBody();

    virtual int Render3D();

    // Copies at most 255 characters of s into name.
    virtual void SetName(const char* s);
    // Attaches the scene-graph node the body moves; a null node is ignored.
    virtual void SetNode(SoultreeObject* n);
    // Sets the mass and its reciprocal; ignored unless m > 0.
    virtual void SetMass(float m);
    // Sets the inertia tensor and its inverse.
    virtual void SetInertia(const Matrix4& I);
    // Stores v in field_0x180.
    virtual void UnknownVirtualSlot31(int v);
    // Stores v in field_0x184.
    virtual void UnknownVirtualSlot32(Vec3 v);
    // The velocities ResetState starts from.
    virtual void SetInitialVelocity(const Vec3& v);
    virtual void SetInitialAngularVelocity(const Vec3& w);
    // Makes the body active while the object is enabled. The argument is not
    // used.
    virtual void SyncActiveWithEnabled(int unused);

    // The force and torque inputs, which the rigid body implements. "World"
    // means world space, "Local" the node's body space.
    virtual void AddWorldForceAtWorldPoint(Vec3 force, Vec3 point) = 0;
    virtual void AddWorldForce(Vec3 force) = 0;
    virtual void AddWorldTorque(Vec3 torque) = 0;
    virtual void AddLocalForceAtLocalPoint(Vec3 force, Vec3 point) = 0;
    virtual void AddLocalForce(Vec3 force) = 0;
    virtual void AddLocalTorque(Vec3 torque) = 0;

    // The velocity in the body frame.
    virtual Vec3 GetLocalVelocity();
    // The angular velocity in the world frame.
    virtual Vec3 GetWorldAngularVelocity();

    int field_0x34;                   // PhysicsRigidBody constructor clears it
    char name[256];                   // SetName clamps to 255 + NUL
    int active;                       // 1 after construction; the rigid-body
                                      //        step integrates only while nonzero
    Vec3 initialVelocity;             // copied to velocity by ResetState
    Vec3 initialAngularVelocity;      // copied to angularVelocity by ResetState
    Vec3 velocity;                    // world; integrated with force*invMass
    Vec3 prevVelocity;                // velocity saved at the start of a step
    Vec3 angularVelocity;             // body frame; feeds QuatDerivative and
                                      //        Euler's equations w x (I w)
    float mass;
    float invMass;                    // 1/mass (SetMass)
    int field_0x180;
    Vec3 field_0x184;
    Matrix4 inertia;                  // body-frame inertia tensor (I w in the step)
    Matrix4 invInertia;               // MatrixInverse(inertia) (SetInertia)
    Vec3 force;                       // world-frame force accumulator
    Vec3 torque;                      // body-frame torque accumulator
    Vec3 centerOfMass;                // node-local; torque arm r = p - centerOfMass
    SoultreeObject* node;             // scene-graph node carrying the transform
    IntegrateFn integrate;            // IntegrateAdamsBashforth2 by default
};

// A rigid body. Each step integrates the centre of mass, the velocity, the
// orientation and the angular velocity, and moves the node to the result. The
// derivative arrays hold this step's value and the previous step's, for the
// two-step integrator.
class PhysicsRigidBody : public PhysicsBody {
public:
    explicit PhysicsRigidBody(int flags);
    virtual ~PhysicsRigidBody();

    virtual int Tick(float dt);
    virtual int Step(float dt);      // one integration step
    virtual int Render3D();

    virtual void AddWorldForceAtWorldPoint(Vec3 force, Vec3 point);
    virtual void AddWorldForce(Vec3 force);
    virtual void AddWorldTorque(Vec3 torque);
    virtual void AddLocalForceAtLocalPoint(Vec3 force, Vec3 point);
    virtual void AddLocalForce(Vec3 force);
    virtual void AddLocalTorque(Vec3 torque);

    // Clears the accumulators and derivative history, and
    // restores the initial velocities.
    virtual void ResetState();

    Vec3 dPosition[2];                // d(position)/dt = velocity
    Vec3 dVelocity[2];                // d(velocity)/dt = force * invMass
    Quat dOrientation[2];             // QuatDerivative(orientation, angularVelocity)
    Vec3 dAngularVelocity[2];         // invInertia * (torque - w x (I w))
    int stepDisabled;                  // nonzero: Tick skips the step
};

#endif
