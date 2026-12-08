// ConstraintMethodCollisionModel.cpp
//
// A collision model that keeps a physics body out of the terrain and out of
// other collision objects. Each step moves the body's collision shape and
// pushes the body out of any overlap, then tests the probe points against the
// terrain. A probe below the surface is a hit; the deepest hit gets one contact
// impulse, and the body is projected out of the surface.
//
// The response is a single-contact impulse on the velocities plus a small
// projection step: there is no penalty force and no iterative solver.
// ApplyContactImpulse accumulates nothing between calls; it computes
//     j = -(1+e) * (vA - vB).n / (1/mA + 1/mB + n.((Iinv (rA x n)) x rA) + ...),
// scales j by (1 - impulseLoss), clamps it to maxImpulse (0: no limit), and
// changes only this body's linear velocity (P' = m*v + j*n, damped by
// 1 - dt*damping) and angular momentum (L' = I*w + rA x J), with the speed
// clamped to maxSpeed. The other body, which may be null, only adds to the
// denominator and to the relative velocity.
#include "ConstraintMethodCollisionModel.h"
#include "Vec3.h"
#include "Matrix4.h"
#include "SoultreeObject.h"
#include "PhysicsBody.h"
#include "Terrain.h"

#include "core/DebugAlloc.h"   // DebugRealloc
#include "VectorAddAssign.h"   // Vec3AddAssignCall

// The vector operators ApplyContactImpulse calls out of line.
//! codegen: these operators declared, not defined -> CONSTRAINTMETHODCOLLISIONMODEL.md#out-of-line-operators
Vec3 operator+(const Vec3& a, const Vec3& b);
Vec3 operator*(const Vec3& v, float s);
Vec3 operator*(float s, const Vec3& v);
Vec3 operator/(const Vec3& v, float s);             // v * (1/s)
Vec3 CrossProduct(const Vec3& a, const Vec3& b);
float Magnitude(const Vec3& v);                     // 1.0 if |v|^2 == 1, else FastSqrt
Vec3 Vec3Normalize(const Vec3& v);                  // Mechanics.cpp
// Row vector times the upper 3x3 of m (x' = v.x*m00 + v.y*m10 + v.z*m20).
Vec3 RotateVector(const Vec3& v, const Matrix4& m);

// The two hit callbacks SetRenderContext installs (CollisionObject.h's CollisionCallback).
void ConstraintContactCallback(CollisionObject* self, CollisionObject* other);  // below
void CollisionEmptyCallback(CollisionObject* self, CollisionObject* other);     // below, empty

// The file's vector constants. Only ApplyContactImpulse reads one, the zero.
//! codegen: these four copy-initialised -> CONSTRAINTMETHODCOLLISIONMODEL.md#vector-constants
static const Vec3 g_ConZero = Vec3(0.0f, 0.0f, 0.0f);
static const Vec3 g_ConXAxis = Vec3(1.0f, 0.0f, 0.0f);
static const Vec3 g_ConYAxis = Vec3(0.0f, 1.0f, 0.0f);
static const Vec3 g_ConZAxis = Vec3(0.0f, 0.0f, 1.0f);

// The contact record of the last hit, as the hit callback reads it: the
// CollisionSweepQuery of the shape tests, with the fraction as a float.
struct ConContactRecord {
    Vec3 contactOffset;  // passed as ApplyContactImpulse's offset
    Vec3 contactNormal;  // passed as the normal (last argument)
    Vec3 contact;        // passed as the base point
    float t;                // time fraction
};

// The hit callback: answers the hit with a contact impulse. self is this model;
// when the other object's kind is 0x3ea, its body takes part as well.
void ConstraintContactCallback(CollisionObject* self, CollisionObject* other)
{
    ConstraintMethodCollisionModel* model = (ConstraintMethodCollisionModel*)self;
    ConContactRecord* rec = (ConContactRecord*)model->contactRecord;
    if (other->ownerType == 0x3ea)
        model->ApplyContactImpulse(((ConstraintMethodCollisionModel*)other)->body, rec->t, rec->contactOffset, rec->contact,
                                   rec->contactNormal);
    else
        model->ApplyContactImpulse(0, rec->t, rec->contactOffset, rec->contact, rec->contactNormal);
}

//! codegen: the member stores in a searched order -> CONSTRAINTMETHODCOLLISIONMODEL.md#constructor
ConstraintMethodCollisionModel::ConstraintMethodCollisionModel(int flags) : CollisionObject(flags)
{
    field_0xbc = 0.9f;
    shapeCollisionEnabled = 1;
    restitution = 0;
    applyImpulses = 1;
    body = 0;
    probeCount = 0;
    terrain = 0;
    probes = 0;
    manualStep = 0;
    damping = 0;
    impulseLoss = 0;
    maxImpulse = 0;
    maxSpeed = 0;
}

void ConstraintMethodCollisionModel::UnknownVirtualSlot2()
{
}

ConstraintMethodCollisionModel::~ConstraintMethodCollisionModel()
{
}

// The collision object's default hit-by callback, which does nothing.
// SetRenderContext installs it as the object's onHitByCallback; the collision
// query calls it with (hitObject, this).
//! order: an identical-code fold, so its place is unknown -> ORIGINAL_UNITS.md#definition-order
void CollisionEmptyCallback(CollisionObject*, CollisionObject*)
{
}

GameObject* ConstraintMethodCollisionModel::SetRenderContext(void* context)
{
    Configure(context, 1, 1, 1);
    onHitCallback = ConstraintContactCallback;
    onHitByCallback = CollisionEmptyCallback;
    ownerObject = this;
    return this;
}

void ConstraintMethodCollisionModel::SetBody(PhysicsBody* b, int useNodeModel, const char* shapePath)
{
    body = b;
    if (useNodeModel && !shapePath)
        SetModelShape(b->node, 1, 0, 0, 0);
    else
        LoadShape(b->node, shapePath);
    UpdatePlacement();
}

int ConstraintMethodCollisionModel::Tick(float t)
{
    if (!manualStep)
        Step(t);
    return CollisionObject::Tick(t);
}

// One solver step (see the top of the file). The pushes out of an overlap and
// out of the surface are 1.005 times the offset, a little more than the
// penetration.
//! codegen: two ifs, the probe locals in the terrain block, bracketed products -> CONSTRAINTMETHODCOLLISIONMODEL.md#step
int ConstraintMethodCollisionModel::Step(float t)
{
    dt = t;
    if (shapeCollisionEnabled) {
        if (refreshPending) {
            SnapPlacement();
            refreshPending = 0;
        } else {
            UpdatePlacement();
        }
    }
    if (shapeCollisionEnabled && QueryCollisions()) {
        const Vec3* contactOffset = (const Vec3*)contactRecord;
        Vec3 pos;
        body->node->GetPositionIn(0, &pos);
        Vec3 push;
        push.x = contactOffset->x * 1.005f;
        push.y = contactOffset->y * 1.005f;
        push.z = contactOffset->z * 1.005f;
        pos.x -= push.x;
        pos.y -= push.y;
        pos.z -= push.z;
        body->node->SetPositionInFrame(0, &pos);
        UpdatePlacement();
    }
    if (terrain) {
        float maxPenetration = 0.0f;
        int anyHit = 0;
        Vec3 bestNormal;
        Vec3 bestPoint;
        Vec3 surfacePoint;
        float probeY;
        Vec3 surfaceNormal;
        for (int i = 0; i < probeCount; i++) {
            // The probe stores a primary scene-node pointer.
            surfacePoint = probes[i].node->LocalToWorldPoint(probes[i].localPoint);
            probeY = surfacePoint.y;
            terrain->QueryGround(&surfacePoint,
                                 &surfaceNormal, 0, 0);
            if (probeY < surfacePoint.y) {
                anyHit = 1;
                probes[i].hit = 1;
                float penetration = surfacePoint.y - probeY;
                if (penetration > maxPenetration) {
                    maxPenetration = penetration;
                    bestNormal = surfaceNormal;
                    bestPoint = surfacePoint;
                }
                probes[i].normal = bestNormal;
            } else {
                probes[i].hit = 0;
            }
        }
        if (anyHit && applyImpulses) {
            float negPenetration = -maxPenetration;
            Vec3 offset;
            offset.x = (bestNormal.x * negPenetration);
            offset.y = (bestNormal.y * negPenetration);
            offset.z = (bestNormal.z * negPenetration);
            ApplyContactImpulse(0, 1.0f, offset, bestPoint, bestNormal);
            Vec3 pos;
            body->node->GetPositionIn(0, &pos);
            Vec3 step;
            step.x = offset.x * 1.005f;
            step.y = offset.y * 1.005f;
            step.z = offset.z * 1.005f;
            pos.x -= step.x;
            pos.y -= step.y;
            pos.z -= step.z;
            body->node->SetPositionInFrame(0, &pos);
            UpdatePlacement();
            hasContact = 1;
        }
    }
    return 1;
}

// The vector helpers of ApplyContactImpulse.

// a - b.
//! codegen: a named result, no constructor -> CONSTRAINTMETHODCOLLISIONMODEL.md#applycontactimpulse-helpers
static inline Vec3 ConSub(const Vec3& a, const Vec3& b)
{
    Vec3 r;
    r.x = a.x - b.x;
    r.y = a.y - b.y;
    r.z = a.z - b.z;
    return r;
}

// A Vec3 built by Vec3's out-of-line constructor.
//! codegen: the constructor called, not expanded -> CONSTRAINTMETHODCOLLISIONMODEL.md#applycontactimpulse-helpers
struct ConstraintVec3Call : Vec3 {
    ConstraintVec3Call(float x_, float y_, float z_);
};

// a + b.
//! codegen: built through ConstraintVec3Call -> CONSTRAINTMETHODCOLLISIONMODEL.md#applycontactimpulse-helpers
static inline ConstraintVec3Call ConAdd(const Vec3& a, const Vec3& b)
{
    return ConstraintVec3Call(a.x + b.x, a.y + b.y, a.z + b.z);
}

// a - b.
//! codegen: built through ConstraintVec3Call -> CONSTRAINTMETHODCOLLISIONMODEL.md#applycontactimpulse-helpers
static inline ConstraintVec3Call ConDiff(const Vec3& a, const Vec3& b)
{
    return ConstraintVec3Call(a.x - b.x, a.y - b.y, a.z - b.z);
}

// v * s.
//! codegen: built through ConstraintVec3Call -> CONSTRAINTMETHODCOLLISIONMODEL.md#applycontactimpulse-helpers
static inline ConstraintVec3Call ConScale(const Vec3& v, float s)
{
    return ConstraintVec3Call(v.x * s, v.y * s, v.z * s);
}

// a x b.
//! codegen: CrossProduct written inline -> CONSTRAINTMETHODCOLLISIONMODEL.md#applycontactimpulse-helpers
static inline Vec3 ConCross(const Vec3& a, const Vec3& b)
{
    Vec3 r;
    r.x = a.y * b.z - a.z * b.y;
    r.y = a.z * b.x - a.x * b.z;
    r.z = a.x * b.y - a.y * b.x;
    return r;
}

// Row vector times the upper 3x3.
//! codegen: RotateVector written inline -> CONSTRAINTMETHODCOLLISIONMODEL.md#applycontactimpulse-helpers
static inline Vec3 ConRotate(const Vec3& v, const Matrix4& m)
{
    Vec3 r;
    r.x = v.x * m.m[0][0] + v.y * m.m[1][0] + v.z * m.m[2][0];
    r.y = v.x * m.m[0][1] + v.y * m.m[1][1] + v.z * m.m[2][1];
    r.z = v.x * m.m[0][2] + v.y * m.m[1][2] + v.z * m.m[2][2];
    return r;
}

// Row vector times the matrix including the translation row.
static inline Vec3 ConTransform(const Vec3& v, const Matrix4& m)
{
    Vec3 r;
    r.x = (v.x * m.m[0][0] + v.y * m.m[1][0] + v.z * m.m[2][0]) + m.m[3][0];
    r.y = (v.x * m.m[0][1] + v.y * m.m[1][1] + v.z * m.m[2][1]) + m.m[3][1];
    r.z = (v.x * m.m[0][2] + v.y * m.m[1][2] + v.z * m.m[2][2]) + m.m[3][2];
    return r;
}

static inline float ConDot(const Vec3& a, const Vec3& b)
{
    return (a.x * b.x + a.y * b.y) + a.z * b.z;
}

// ConCross with every product parenthesised (d3dvec's CrossProduct spelling), for vA's
// wA x rA and termA's rl x nl.
//! codegen: every product bracketed -> CONSTRAINTMETHODCOLLISIONMODEL.md#applycontactimpulse-helpers
static inline Vec3 ConCrossParen(const Vec3& a, const Vec3& b)
{
    Vec3 r;
    r.x = (a.y * b.z) - (a.z * b.y);
    r.y = (a.z * b.x) - (a.x * b.z);
    r.z = (a.x * b.y) - (a.y * b.x);
    return r;
}

// ConDot with the y product parenthesised, for termB.
//! codegen: the y product bracketed -> CONSTRAINTMETHODCOLLISIONMODEL.md#applycontactimpulse-helpers
static inline float ConDotGroupedY(const Vec3& a, const Vec3& b)
{
    return (a.x * b.x + (a.y * b.y)) + a.z * b.z;
}

// The impulse response of the body to one contact. offset is the penetration
// offset, point the surface point (the contact point is point + offset), normal
// (n below) the contact normal, t the time fraction that interpolates the
// linear velocity, and other the other body or null. The steps:
//   vLin = prev + (vel - prev) * t; rA = (point + offset) - centre of mass (world);
//   vA = vLin + wA x rA;  vB = other ? vB + wB x rB : 0;  vn = (vA - vB) . n;
//   j = -(1 + e) vn / (1/mA + ((I_A^-1 (rl x nl)) x rl) . nl + 1/mB + ((M_B (rB x n)) x rB) . n)
//   (body A's term in its local frame, body B's in world with the translation row of B's
//   inverse-inertia matrix), scaled by 1 - impulseLoss and clamped to maxImpulse;
//   P = m vLin + j n; L = I w + rl x local(j n); v = P / m;
//   velocity = v (1 - dt damping), clamped to maxSpeed; w = I^-1 L (1 - dt damping).
// The last statement forms v + w' x local(rA) and does not use it. local(J) is
// computed twice into the same local, and rA is turned into the local frame in
// place.
//! nonmatching -> CONSTRAINTMETHODCOLLISIONMODEL.md#applycontactimpulse
void ConstraintMethodCollisionModel::ApplyContactImpulse(PhysicsBody* other, float t,
                                                         Vec3 offset, Vec3 point, Vec3 normal)
{
    Vec3 wA = body->GetWorldAngularVelocity();
    Vec3 vLin = ConAdd(ConScale(ConSub(body->velocity, body->prevVelocity), t), body->prevVelocity);
    Vec3 rA = body->node->LocalToWorldPoint(body->centerOfMass);
    point = ConAdd(point, offset);
    rA = ConDiff(point, rA);
    contactPoint = point;
    Vec3 rl = body->node->WorldToLocalDirection(rA);
    Vec3 nl = body->node->WorldToLocalDirection(normal);
    Vec3 vA = ConAdd(vLin, ConCrossParen(wA, rA));
    Vec3 vB;
    Vec3 rB;
    if (!other) {
        vB = g_ConZero;
    } else {
        Vec3 vbLin = other->velocity;
        Vec3 wB = other->GetWorldAngularVelocity();
        other->node->GetPositionIn(0, &rB);
        rB = ConDiff(point, rB);
        vB = ConAdd(vbLin, ConCross(wB, rB));
    }
    Vec3 vRel = ConDiff(vA, vB);
    float num = -((restitution + 1.0f) * ConDot(normal, vRel));

    float invMassA = 1.0f / body->mass;
    Vec3 axisA = ConRotate(ConCrossParen(rl, nl), body->invInertia);
    float termA = ConDot(ConCross(axisA, rl), nl);
    float invMassB = 0.0f;
    float termB = 0.0f;
    if (other) {
        invMassB = 1.0f / other->mass;
        Vec3 axisB = ConTransform(ConCross(rB, normal), other->invInertia);
        termB = ConDotGroupedY(ConCross(axisB, rB), normal);
    }
    float j = num / (invMassA + termA + invMassB + termB);
    j *= 1.0f - impulseLoss;
    if (maxImpulse != 0 && j > maxImpulse)
        j = maxImpulse;

    Vec3 J = ConScale(normal, j);
    Vec3 P = vLin * body->mass;
    Vec3 L = RotateVector(body->angularVelocity, body->inertia);
    static_cast<Vec3AddAssignCall&>(P) += J;
    rA = body->node->WorldToLocalDirection(rA);
    Vec3 Jl = body->node->WorldToLocalDirection(J);
    Jl = body->node->WorldToLocalDirection(J);
    static_cast<Vec3AddAssignCall&>(L) += CrossProduct(rl, Jl);
    Vec3 v = P / body->mass;
    body->velocity = v * (1.0f - dt * damping);
    if (maxSpeed != 0 && Magnitude(body->velocity) > maxSpeed)
        body->velocity = maxSpeed * Vec3Normalize(body->velocity);
    body->angularVelocity = RotateVector(L, body->invInertia) * (1.0f - dt * damping);
    wA = body->GetWorldAngularVelocity();
    Vec3 vPoint = v + CrossProduct(wA, rA);
}

void ConstraintMethodCollisionModel::AddProbePoint(Vec3 point, SoultreeObject* node)
{
    probes = (ConstraintProbe*)DebugRealloc(probes, (probeCount + 1) * sizeof(ConstraintProbe), __FILE__, 331);
    probes[probeCount].node = node;
    probes[probeCount].localPoint = point;
    probes[probeCount].hit = 0;
    probeCount++;
}

int ConstraintMethodCollisionModel::Render3D()
{
    return CollisionObject::Render3D();
}

// v / len, as v times 1/len.
CollisionVec3* CollisionDivide(CollisionVec3* out, const CollisionVec3* v, float len)
{
    *out = *v * (1.0f / len);
    return out;
}

// v times the upper 3x3 of m: a row vector rotated, with no translation.
//! codegen: returns out -> CONSTRAINTMETHODCOLLISIONMODEL.md#collisionrotatevector
CollisionVec3* CollisionRotateVector(CollisionVec3* out, const CollisionVec3* v, const Matrix4* m)
{
    *(Vec3*)out = Vec3(v->z * m->_31 + v->y * m->_21 + v->x * m->_11,
                       v->z * m->_32 + v->y * m->_22 + v->x * m->_12,
                       v->z * m->_33 + v->y * m->_23 + v->x * m->_13);
    return out;
}
