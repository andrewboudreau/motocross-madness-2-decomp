// PhysicsBody.cpp
//
// The base of the rigid bodies: mass, inertia and motion, tied to a scene
// node. This file has the constructor and destructor, the node, mass and
// inertia setters and the velocity getters; PhysicsRigidBody.cpp has the rest.
#include "PhysicsBody.h"
#include "Math3D.h"   // Vec3 operators, Quat/matrix helpers and the per-file constant vectors

PhysicsBody::PhysicsBody(int flags)
    : GraphicsTest(flags)
{
    active = 1;
    initialVelocity = kVec3Zero;
    initialAngularVelocity = kVec3Zero;
    velocity = kVec3Zero;
    angularVelocity = kVec3Zero;
    mass = 0.0f;
    invMass = 0.0f;
    field_0x180 = 0;
    inertia = MatrixZero();
    invInertia = MatrixZero();
    field_0x184 = kVec3Zero;
    integrate = IntegrateAdamsBashforth2;
    centerOfMass = kVec3Zero;
    node = 0;
}

PhysicsBody::~PhysicsBody()
{
}

void PhysicsBody::SetNode(SoultreeObject* n)
{
    if (n)
        node = n;
}

// A mass that is not positive is ignored.
void PhysicsBody::SetMass(float m)
{
    if (m > 0.0) {
        mass = m;
        invMass = 1.0f / m;
    }
}

void PhysicsBody::SetInertia(const Matrix4& I)
{
    inertia = I;
    invInertia = MatrixInverse(I);
}

Vec3 PhysicsBody::GetLocalVelocity()
{
    return node->WorldToLocalDirection(velocity);
}

Vec3 PhysicsBody::GetWorldAngularVelocity()
{
    return node->LocalToWorldDirection(angularVelocity);
}

int PhysicsBody::Render3D()
{
    GraphicsTest::Render3D();
    return 1;
}
