// SelectiveGravityModel.cpp
//
// Gravity for the bodies added to the model: each step pulls every one of them
// down by its weight.
#include "SelectiveGravityModel.h"
#include "Math3D.h"   // Vec3 operators and the per-file constant vectors
#include "core/DebugAlloc.h"

SelectiveGravityModel::SelectiveGravityModel(int flags)
    : GameObject(flags)
{
    bodies = 0;
    bodyCount = 0;
    manualStep = 0;
    gravity = 32.2f;
}

SelectiveGravityModel::~SelectiveGravityModel()
{
    if (bodies)
        DebugFree(bodies, __FILE__, 0x12);
}

void SelectiveGravityModel::AddBody(GravityBody* body)
{
    bodies = (GravityBody**)DebugRealloc(bodies, bodyCount * 4 + 4, __FILE__, 0x18);
    bodies[bodyCount] = body;
    bodyCount++;
}

// Steps the model unless its owner steps it.
int SelectiveGravityModel::Tick(float dt)
{
    GameObject::Tick(dt);
    if (!manualStep)
        Step(dt);
    return 1;
}

// Pulls each body down along -Y with its weight.
//! codegen: the unit vector scaled by the weight -> SELECTIVEGRAVITYMODEL.md#step
int SelectiveGravityModel::Step(float dt)
{
    for (int i = 0; i < bodyCount; i++) {
        GravityBody* body = bodies[i];
        body->AddWorldForce(Vec3(0.0f, -1.0f, 0.0f) * (body->mass * gravity));
    }
    return 1;
}
