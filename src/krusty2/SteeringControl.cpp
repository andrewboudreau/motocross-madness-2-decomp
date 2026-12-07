// SteeringControl.cpp
//
// The steering of a wheel: setting the steering axis from a direction or from
// two points of the model, and turning the node about it.
#include "core/GameObject.h"
#include "core/DebugAlloc.h"
#include "Math3D.h"
#include "SteeringControl.h"
#include <math.h>

// Absolute value.
//! codegen: compare and negate, not fabs -> STEERING_AXIS_FROM_POINTS.md#abs
static inline float Abs(float v) { return v < 0.0f ? -v : v; }

// A second set of the vector constants (zero and the three axes), besides
// Math3D.h's; nothing here reads them.
static const Vec3 kSecondVec3Zero = Vec3(0.0f, 0.0f, 0.0f);
static const Vec3 kSecondVec3XAxis = Vec3(1.0f, 0.0f, 0.0f);
static const Vec3 kSecondVec3YAxis = Vec3(0.0f, 1.0f, 0.0f);
static const Vec3 kSecondVec3ZAxis = Vec3(0.0f, 0.0f, 1.0f);

extern "C" int _finite(double);

SteeringControl::SteeringControl(float scale, float t, const Vec3* axisZ, const Vec3* axisY)
{
    angle = 0.0f;
    axis = kVec3Zero;
    float s = t > 0.0f ? t : 0.0f;
    if (s >= 1.0f)
        s = 1.0f;
    maxAngle = scale * s;
    node = new(__FILE__, 0x17) SoultreeObject(1);
    node->SetPosition(0.0f, 0.0f, 0.0f);
    node->SetAxesPtr(axisZ, axisY, 1, 0);
}

SteeringControl::~SteeringControl()
{
    if (node) {
        GameObject* base = node;
        base->Release();
        node = 0;
    }
}

int SteeringControl::SetAxisFromDirection(const Vec3* worldDir, SoultreeObject* frame)
{
    float lenSq = worldDir->x * worldDir->x + worldDir->y * worldDir->y;
    lenSq += worldDir->z * worldDir->z;
    float len = lenSq == 1.0f ? 1.0f : (float)sqrt(lenSq);
    float inv = 1.0f / len;
    Vec3 dir = Vec3(worldDir->x * inv, worldDir->y * inv, worldDir->z * inv);
    if (frame) {
        axis = frame->WorldToLocalDirection(dir);
        return 1;
    }
    return 0;
}

// The axis from `to` to `from`, in the frame's space.
//! codegen: the difference per component, y and z through copies after the inverse length -> STEERING_AXIS_FROM_POINTS.md#source-helper-and-object-evidence
int SteeringControl::SetAxisFromPoints(SoultreeObject* from, SoultreeObject* to, SoultreeObject* frame)
{
    Vec3 fromPos;
    Vec3 toPos;
    from->GetPositionIn(0, &fromPos);
    to->GetPositionIn(0, &toPos);
    Vec3 d;
    d.x = fromPos.x - toPos.x;
    d.y = fromPos.y - toPos.y;
    d.z = fromPos.z - toPos.z;
    float lenSq = d.x * d.x + d.y * d.y;
    lenSq += d.z * d.z;
    float len = lenSq == 1.0f ? 1.0f : (float)sqrt(lenSq);
    float inv = 1.0f / len;
    float y = d.y;
    float z = d.z;
    Vec3 dir = Vec3(d.x * inv, y * inv, z * inv);
    if (frame) {
        axis = frame->WorldToLocalDirection(dir);
        return 1;
    }
    return 0;
}

void SteeringControl::SetAngle(float newAngle, SoultreeObject* frame)
{
    if (_finite(newAngle)) {
        if (Abs(newAngle) < 0.001f)
            newAngle = 0.0f;
        angle = newAngle;
        Matrix4 m;
        frame->GetMatrixIn(0, &m);
        node->SetMatrixIn(0, &m);
        node->SetPosition(kVec3Zero);
        node->RotateAbout(axis.x, axis.y, axis.z, -angle);
    }
}

void SteeringControl::AddAngle(float delta, SoultreeObject* frame)
{
    angle += delta;
    if (!_finite(angle) || Abs(angle) < 0.0001f)
        angle = 0.0f;
    Matrix4 m;
    frame->GetMatrixIn(0, &m);
    node->SetMatrixIn(0, &m);
    node->SetPosition(kVec3Zero);
    if (angle != 0.0f)
        node->RotateAbout(axis.x, axis.y, axis.z, -angle);
}
