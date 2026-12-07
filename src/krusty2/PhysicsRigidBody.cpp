// PhysicsRigidBody.cpp
//
// The rigid body: its force and torque inputs, the reset and the integration
// step. The file starts with the last of PhysicsBody's setters.
#include <string.h>
#include "PhysicsBody.h"
#include "Math3D.h"   // Vec3 operators, Quat/matrix helpers and the per-TU constant vectors

void PhysicsBody::SetName(const char* s)
{
    int sourceLength = strlen(s);
    int len = sourceLength > 255 ? 255 : sourceLength;
    strncpy(name, s, len);
    name[len] = 0;
}

void PhysicsBody::UnknownVirtualSlot31(int v)
{
    field_0x180 = v;
}

//! codegen: v by value -> PHYSICSBODY.md#unknownvirtualslot32
void PhysicsBody::UnknownVirtualSlot32(Vec3 v)
{
    field_0x184 = v;
}

void PhysicsBody::SetInitialVelocity(const Vec3& v)
{
    initialVelocity = v;
}

void PhysicsBody::SetInitialAngularVelocity(const Vec3& w)
{
    initialAngularVelocity = w;
}

void PhysicsBody::SyncActiveWithEnabled(int)
{
    active = isEnabled;
}

PhysicsRigidBody::PhysicsRigidBody(int flags)
    : PhysicsBody(flags)
{
    field_0x34 = 0;
    force = kVec3Zero;
    torque = kVec3Zero;
    ResetState();
    stepDisabled = 0;
}

PhysicsRigidBody::~PhysicsRigidBody()
{
}

void PhysicsRigidBody::AddWorldForce(Vec3 f)
{
    force += f;
}

// A world-space force at a world-space point. The force is accumulated in world
// space. The torque arm r (from the centre of mass) and the force are both taken
// into body space, so the torque accumulates in body space.
void PhysicsRigidBody::AddWorldForceAtWorldPoint(Vec3 f, Vec3 p)
{
    if (node) {
        Vec3 localForce = node->WorldToLocalDirection(f);
        Vec3 r = node->WorldToLocalPoint(p) - centerOfMass;
        force += f;
        torque += CrossProduct(r, localForce);
    }
}

void PhysicsRigidBody::AddWorldTorque(Vec3 t)
{
    if (node)
        torque += node->WorldToLocalDirection(t);
}

void PhysicsRigidBody::AddLocalForce(Vec3 f)
{
    if (node)
        force += node->LocalToWorldDirection(f);
}

void PhysicsRigidBody::AddLocalForceAtLocalPoint(Vec3 f, Vec3 p)
{
    if (node) {
        force += node->LocalToWorldDirection(f);
        torque += CrossProduct(p - centerOfMass, f);
    }
}

void PhysicsRigidBody::AddLocalTorque(Vec3 t)
{
    torque += t;
}

//! codegen: memset clears the derivative history -> PHYSICSBODY.md#resetstate
void PhysicsRigidBody::ResetState()
{
    force = kVec3Zero;
    torque = kVec3Zero;
    velocity = initialVelocity;
    prevVelocity = initialVelocity;
    angularVelocity = initialAngularVelocity;
    for (int i = 0; i < 2; i++) {
        memset(&dPosition[i], 0, sizeof(dPosition[i]));
        dOrientation[i] = g_QuatIdentity;
        memset(&dVelocity[i], 0, sizeof(dVelocity[i]));
        memset(&dAngularVelocity[i], 0, sizeof(dAngularVelocity[i]));
    }
}

int PhysicsRigidBody::Tick(float dt)
{
    if (!stepDisabled)
        Step(dt);
    return GraphicsTest::Tick(dt);
}

// One rigid-body integration step of length dt.
// State: centre-of-mass world position, world velocity, orientation quaternion,
// and body angular velocity. Derivatives: velocity, force/m, 0.5*q*(0,w), and
// Euler's equations I^-1 (tau - w x Iw). Each pair goes through the integrator
// callback (two-step Adams-Bashforth by default). The node transform is then
// rebuilt from the new orientation and centre-of-mass position.
//! codegen: the derivatives stored component by component -> PHYSICSBODY.md#step
int PhysicsRigidBody::Step(float dt)
{
    GraphicsTest::Tick(dt);
    if (node && active) {
        prevVelocity = velocity;

        Vec3 position = node->LocalToWorldPoint(centerOfMass);
        Matrix4 rotation;
        node->GetMatrixIn(NULL, &rotation);
        Quat orientation = QuatFromMatrix(rotation);

        dPosition[0].x = velocity.x;
        dPosition[0].y = velocity.y;
        dPosition[0].z = velocity.z;
        if (mass > 0.0) {
            float m = mass;
            Vec3 acceleration = force * (1.0f / m);
            dVelocity[0].x = acceleration.x;
            dVelocity[0].y = acceleration.y;
            dVelocity[0].z = acceleration.z;
        } else {
            dVelocity[0].x = 0.0f;
            dVelocity[0].y = 0.0f;
            dVelocity[0].z = 0.0f;
        }
        dOrientation[0] = QuatDerivative(orientation, angularVelocity);
        // Euler's rotational equation for a rigid body:
        //   L = I w;   alpha = I^-1 (tau - w x L)
        Vec3 L = RotateVector(angularVelocity, inertia);
        Vec3 alpha = RotateVector(torque - CrossProduct(angularVelocity, L), invInertia);
        dAngularVelocity[0].x = alpha.x;
        dAngularVelocity[0].y = alpha.y;
        dAngularVelocity[0].z = alpha.z;

        integrate(dt, 3, &position.x, &dPosition[0].x);
        integrate(dt, 3, &velocity.x, &dVelocity[0].x);
        integrate(dt, 4, &orientation.w, &dOrientation[0].w);
        integrate(dt, 3, &angularVelocity.x, &dAngularVelocity[0].x);

        orientation = QuatNormalize(orientation);
        rotation = QuatToMatrix(orientation);
        node->SetMatrixIn(NULL, &rotation);
        Vec3 offset = node->LocalToWorldPoint(centerOfMass);
        position = position - offset;
        node->SetPositionIn(NULL, &position);
    }
    force = kVec3Zero;
    torque = kVec3Zero;
    return 1;
}

int PhysicsRigidBody::Render3D()
{
    return PhysicsBody::Render3D();
}
