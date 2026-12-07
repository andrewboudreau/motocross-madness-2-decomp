// CollisionPoint.cpp
//
// The contact points of the physics bodies: adding and removing them, placing
// them on the ground under their owners, merging the touching ones into one
// push and working out each point's friction.
#include "CollisionPoint.h"

#include "CollisionPointCtor.h"
#include "Vec3.h"
#include "Matrix4.h"
#include "SoultreeObject.h"
#include "Terrain.h"
#include "SceneManager.h"

// Math3D.h's dot product.
//! codegen: declared here; Math3D.h would add its vector constants -> COLLISIONPOINT.md#the-vector-constants
float Vec3DotCall(const Vec3* a, const Vec3* b);

CollisionPoint* AddCollisionPoint(int capacity, CollisionPoint** points, const CollisionVec3* position,
                                  CollisionContactOwner* owner, float threshold, int* count, float normalForce,
                                  int surfaceOwner)
{
    if (*count < capacity) {
        points[*count] = new(__FILE__, 27) CollisionPoint(normalForce, surfaceOwner);
        CollisionPoint* added = points[*count];
        added->localPosition = *position;
        added->penetration = threshold - 999.0f;
        added->ownerNode = owner;
        added->penetrationThreshold = threshold;
        (*count)++;
        return added;
    }
    return NULL;
}

// AddCollisionPoint for a point the caller already owns (`point` may be null to reuse the
// slot's current pointer): resets its position to zero and records the penetration threshold.
CollisionPoint* AddExistingCollisionPoint(int capacity, CollisionPoint** points, float threshold, int* count,
                                          CollisionPoint* point)
{
    if (*count < capacity) {
        if (point)
            points[*count] = point;
        CollisionPoint* added = points[*count];
        added->localPosition = (*reinterpret_cast<const CollisionVec3*>(&kCollisionPointZero));
        added->penetration = threshold - 999.0f;
        added->ownerNode = NULL;
        added->penetrationThreshold = threshold;
        (*count)++;
        return added;
    }
    return NULL;
}

// Removes `point` from the pointer list by shifting the tail down; the vacated last slot is cleared.
void RemoveCollisionPoint(CollisionPoint** points, CollisionPoint* point, int* count)
{
    for (int i = 0; i < *count; i++) {
        if (points[i] == point) {
            for (int j = i; j < *count - 1; j++)
                points[j] = points[j + 1];
            (*count)--;
            points[*count] = NULL;
            return;
        }
    }
}

// Vector arithmetic for UpdateRelativeMotion, as the header's inline operators.
//! codegen: these five, in the header inlines' shapes -> COLLISIONPOINT.md#updaterelativemotion
static inline float CollisionPointDot(const CollisionVec3& a, const CollisionVec3& b)
{
    return a.z * b.z + (a.x * b.x + (a.y * b.y));
}

static inline CollisionVec3 CollisionPointCross(const CollisionVec3& a, const CollisionVec3& b)
{
    CollisionVec3 r;
    r.x = (a.y * b.z) - (a.z * b.y);
    r.y = (a.z * b.x) - (a.x * b.z);
    r.z = (a.x * b.y) - (a.y * b.x);
    return r;
}

static inline CollisionVec3 ScaledVec3(const CollisionVec3& v, float s)
{
    return CollisionVec3(v.x * s, v.y * s, v.z * s);
}

static inline CollisionVec3 SummedVec3(const CollisionVec3& a, const CollisionVec3& b)
{
    return CollisionVec3(a.x + b.x, a.y + b.y, a.z + b.z);
}

static inline CollisionVec3 DividedVec3(const CollisionVec3& v, float s)
{
    return ScaledVec3(v, 1.0f / s);
}

// With the contact normal n:
//   relativePosition = worldPosition - center
//   spin = (n * (n . angularVelocity)) x leverArm   (the spin about the normal at the lever arm)
//   speed > 0.001: tangent = velocity with its component along n removed, normalised;
//               tangentSpeed = tangent . velocity;
//               if that is above 0.001 the direction is spin + tangent * tangentSpeed,
//               normalised, and spinSpeed = |spin|; otherwise tangentSpeed = 0 and the
//               direction is spin normalised, with spinSpeed = |spin|
//   otherwise:  tangentSpeed = 0, the direction spin normalised, spinSpeed = |spin|
// The direction goes to frictionDirection; a degenerate one (|spin| <= 0.001) is zero with
// spinSpeed 0.
//! codegen: the later dot, length and division as calls -> COLLISIONPOINT.md#updaterelativemotion
void CollisionPoint::UpdateRelativeMotion(const CollisionVec3* center, const CollisionVec3* angularVelocity,
                                          const CollisionVec3* velocity, const CollisionVec3* leverArm, float speed)
{
    relativePosition = worldPosition - *center;
    float spinRate = CollisionPointDot(surfaceNormal, *angularVelocity);
    CollisionVec3 normalSpin = surfaceNormal * spinRate;
    CollisionVec3 spin = CollisionPointCross(normalSpin, *leverArm);
    CollisionVec3 direction;
    if (speed > 0.001f) {
        CollisionVec3 tangent;
        if (CollisionRejectFrom(&tangent, velocity, &surfaceNormal)) {
            CollisionVec3 normalized;
            tangent = *Vec3Normalize(&normalized, &tangent);
        }
        float along = CollisionPointDot(tangent, *velocity);
        tangentSpeed = along;
        if (along > 0.001f) {
            CollisionVec3 v1 = ScaledVec3(tangent, along);
            direction = SummedVec3(spin, v1);
            float lenSq = Vec3DotCall(reinterpret_cast<const Vec3*>(&direction),
                                   reinterpret_cast<const Vec3*>(&direction));
            float len;
            if (lenSq == 0.0f)
                len = 0.0f;
            else if (lenSq == 1.0f)
                len = 1.0f;
            else
                len = 1.0f / FastInvSqrt(lenSq);
            float inv = 1.0f / len;
            frictionDirection = ScaledVec3(direction, inv);
            float cm = Vec3DotCall(reinterpret_cast<const Vec3*>(&spin), reinterpret_cast<const Vec3*>(&spin));
            float cl;
            if (cm == 1.0f)
                cl = 1.0f;
            else
                cl = FastSqrt(cm);
            spinSpeed = cl;
        } else {
            tangentSpeed = 0.0f;
            direction = spin;
            float cm = Vec3DotCall(reinterpret_cast<const Vec3*>(&direction),
                                   reinterpret_cast<const Vec3*>(&direction));
            float len;
            if (cm == 1.0f)
                len = 1.0f;
            else
                len = FastSqrt(cm);
            spinSpeed = len;
            if (len > 0.001f) {
                frictionDirection = DividedVec3(direction, len);
            } else {
                frictionDirection = (*reinterpret_cast<const CollisionVec3*>(&kCollisionPointZero));
                spinSpeed = 0.0f;
            }
        }
    } else {
        tangentSpeed = 0.0f;
        direction = spin;
        float len = CollisionLength(&direction);
        spinSpeed = len;
        if (len > 0.001f) {
            CollisionVec3 divided;
            frictionDirection = *CollisionDivide(&divided, &direction, len);
        } else {
            frictionDirection = (*reinterpret_cast<const CollisionVec3*>(&kCollisionPointZero));
            spinSpeed = 0.0f;
        }
    }
}

// A vector whose three-float constructor is inline, for the results below.
//! codegen: CollisionVec3's constructor is the out-of-line one -> COLLISIONPOINT.md#helpers
struct CollisionPointVec3 : CollisionVec3 {
    CollisionPointVec3(float x_, float y_, float z_) { x = x_; y = y_; z = z_; }
};

// v * s.
//! codegen: returned through the constructor, as Math3D.h's operator* -> COLLISIONPOINT.md#helpers
static inline CollisionPointVec3 ScaleVec3(const CollisionVec3& v, float s)
{
    return CollisionPointVec3(s * v.x, s * v.y, s * v.z);
}

// Vector arithmetic for the contact merge.
//! codegen: these three, in the header inlines' shapes -> COLLISIONPOINT.md#helpers
static inline float ClampNonNegative(float v) { return v > 0.0f ? v : 0.0f; }
static inline CollisionPointVec3 InlineSum(const CollisionVec3& a, const CollisionVec3& b)
{
    return CollisionPointVec3(a.x + b.x, a.y + b.y, a.z + b.z);
}
static inline CollisionPointVec3 InlineDifference(const CollisionVec3& a, const CollisionVec3& b)
{
    return CollisionPointVec3(a.x - b.x, a.y - b.y, a.z - b.z);
}
// a * b, component by component.
//! codegen: a by value, copied before the product -> COLLISIONPOINT.md#helpers
static inline CollisionVec3 ComponentProduct(CollisionVec3 a, const CollisionVec3& b)
{
    CollisionVec3 r;
    r.x = a.x * b.x;
    r.y = a.y * b.y;
    r.z = a.z * b.z;
    return r;
}
// a x b.
//! codegen: each product bracketed -> COLLISIONPOINT.md#helpers
static inline CollisionVec3 GroupedCross(const CollisionVec3& a, const CollisionVec3& b)
{
    CollisionVec3 r;
    r.x = (a.y * b.z) - (a.z * b.y);
    r.y = (a.z * b.x) - (a.x * b.z);
    r.z = (a.x * b.y) - (a.y * b.x);
    return r;
}

// Merges the touching contacts into one: their mean position, their normal (summed and
// normalised) and the deepest penetration. The push along that normal is added to linA
// and origin; delta gets the mean's offset from origin and angular the turning term.
// Returns how many points touched.
//! codegen: the clamp by value, y summed through a pointer, y squared first -> COLLISIONPOINT.md#soultreemergecontacts
int SoultreeMergeContacts(int count, CollisionPoint** points, const CollisionVec3* scaleA, const CollisionVec3* scaleB,
                          const CollisionVec3* bias, CollisionVec3* origin, CollisionVec3* linA,
                          CollisionVec3* delta, CollisionVec3* normal, CollisionVec3* angular)
{
    CollisionVec3 sum;
    float deepest;
    int merged;
    CollisionPoint* first = points[0];
    if (first->inContact) {
        merged = 1;
        deepest = ClampNonNegative(first->penetration);
        sum = first->worldPosition;
        *normal = first->surfaceNormal;
    } else {
        sum = (*reinterpret_cast<const CollisionVec3*>(&kCollisionPointZero));
        *normal = (*reinterpret_cast<const CollisionVec3*>(&kCollisionPointZero));
        merged = 0;
        deepest = 0.0f;
    }
    for (int i = 1; i < count; ++i) {
        CollisionPoint* point = points[i];
        if (point->inContact) {
            CollisionVec3* total = &sum;
            float pen = point->penetration;
            if (pen > 0.0f && pen > deepest)
                deepest = point->penetration;
            ++merged;
            sum.x += point->worldPosition.x;
            total->y += point->worldPosition.y;
            sum.z += point->worldPosition.z;
            normal->x += point->surfaceNormal.x;
            normal->y += point->surfaceNormal.y;
            normal->z += point->surfaceNormal.z;
        }
    }
    if (merged > 0) {
        if (merged > 1) {
            sum = ScaleVec3(sum, 1.0f / merged);
            float len2 = normal->y * normal->y;
            len2 += normal->x * normal->x;
            len2 += normal->z * normal->z;
            if (len2 == 0.0f) {
                *normal = (*reinterpret_cast<const CollisionVec3*>(&kCollisionPointZero));
            } else {
                float invLen = FastInvSqrt(len2);
                normal->x *= invLen;
                normal->y *= invLen;
                normal->z *= invLen;
            }
        }
        *delta = InlineDifference(sum, *origin);
        *angular = GroupedCross(ComponentProduct(*scaleB, *scaleA), *delta);
        *angular = InlineSum(*bias, *angular);
        CollisionVec3 push = *normal * deepest;
        linA->x += push.x;
        linA->y += push.y;
        linA->z += push.z;
        origin->x += push.x;
        origin->y += push.y;
        origin->z += push.z;
        return merged;
    }
    return 0;
}

// Drops p onto the ground and works out its depth, whether it touches and its grip;
// counts it in *penetrating when it touches.
//! codegen: inline, as retail repeats it in both paths -> COLLISIONPOINT.md#soultreerefreshcontacts
static inline void CollisionRefreshContact(CollisionPoint* p, Terrain* terrain, int* penetrating)
{
    terrain->QueryGround(reinterpret_cast<Vec3*>(&p->surfacePosition),
                         reinterpret_cast<Vec3*>(&p->surfaceNormal), 0,
                         reinterpret_cast<unsigned char*>(&p->surfaceType));
    p->penetration = (p->surfacePosition.y - p->worldPosition.y) * p->surfaceNormal.y;
    p->surfaceType &= 7;
    p->inContact = (p->penetration >= p->penetrationThreshold) ? 1 : 0;
    if (p->inContact)
        ++*penetrating;
    if (p->surfaceOwner) {
        // surfaceOwner is the track Scene (AddCollisionPoint's last argument); its environment
        // holds the per-zone grip.
        p->surfaceGrip = ((Scene*)p->surfaceOwner)->environment->surfaceFriction[(unsigned char)p->surfaceType];
    } else {
        p->surfaceGrip = 1.0f;
    }
}

// Places every contact point that has an owner: in the world, on the ground under it
// (Terrain::QueryGround), with its depth, contact flag and grip. In mode 1 a single
// contact goes to offset - k * normal instead. Returns 0 when enabled is null, else 1.
//! codegen: one exit, the pointer walk behind a count test, the sum through InlineSum -> COLLISIONPOINT.md#soultreerefreshcontacts
int SoultreeRefreshContacts(void* enabled, int* penetrating, int count, CollisionPoint** points,
                            Terrain* terrain, CollisionVec3* offset, int mode, float k)
{
    if (!enabled)
        return 0;
    *penetrating = 0;
    if (mode == 1 && count == 1) {
        CollisionPoint* point = points[0];
        if (point->ownerNode) {
            CollisionVec3 tmp = *offset;
            terrain->QueryGround(reinterpret_cast<Vec3*>(&tmp),
                                 reinterpret_cast<Vec3*>(&point->surfaceNormal), 0, NULL);
            CollisionVec3 contactPos = InlineSum(point->surfaceNormal * -k, *offset);
            point->worldPosition = contactPos;
            point->surfacePosition = contactPos;
            CollisionRefreshContact(point, terrain, penetrating);
        }
    } else {
        if (count > 0) {
            CollisionPoint** pp = points;
            for (; count > 0; count--, pp++) {
                CollisionPoint* point = *pp;
                if (point->ownerNode) {
                    const CollisionVec3& world = reinterpret_cast<const CollisionVec3&>(
                        reinterpret_cast<SoultreeObject*>((*pp)->ownerNode)->LocalToWorldPoint(
                            reinterpret_cast<const Vec3&>(point->localPosition)));
                    point->worldPosition = world;
                    point->surfacePosition = world;
                    CollisionRefreshContact(point, terrain, penetrating);
                }
            }
        }
    }
    return 1;
}

// Refreshes the world position (worldPosition) of every owned, active contact point from the
// owner's transform of its local position (localPosition).
void UpdateCollisionPointWorldPositions(int count, CollisionPoint** points)
{
    for (int i = count; i > 0; i--, points++) {
        CollisionPoint* point = *points;
        if (point->ownerNode && point->inContact) {
            reinterpret_cast<Vec3&>((*points)->worldPosition) =
                reinterpret_cast<SoultreeObject*>((*points)->ownerNode)->LocalToWorldPoint(
                    reinterpret_cast<const Vec3&>(point->localPosition));
        }
    }
}

// Three floats with an inline constructor, for the constants below.
//! codegen: a constructor, so each constant is built in a temporary and copied -> COLLISIONPOINT.md#the-vector-constants
struct CollisionPointConstVec3 {
    float x, y, z;
    CollisionPointConstVec3(float a, float b, float c) : x(a), y(b), z(c) {}
};
// The zero vector and the three unit axes. Other files read the zero vector and the
// y axis; nothing reads the other two.
//! codegen: these four copy-initialised, for retail's initializers -> COLLISIONPOINT.md#the-vector-constants
const CollisionPointConstVec3 kCollisionPointZero = CollisionPointConstVec3(0.0f, 0.0f, 0.0f);
static const CollisionPointConstVec3 kCollisionPointXAxis = CollisionPointConstVec3(1.0f, 0.0f, 0.0f);
const CollisionPointConstVec3 kCollisionPointYAxis = CollisionPointConstVec3(0.0f, 1.0f, 0.0f);
static const CollisionPointConstVec3 kCollisionPointZAxis = CollisionPointConstVec3(0.0f, 0.0f, 1.0f);

// out = a - b * (a . b), the part of a perpendicular to the (unit) vector b; returns 0
// when the result is exactly the zero vector, else out.
//! codegen: the middle product bracketed -> COLLISIONPOINT.md#collisionrejectfrom
CollisionVec3* CollisionRejectFrom(CollisionVec3* out, const CollisionVec3* a, const CollisionVec3* b)
{
    float d = a->x * b->x + (a->y * b->y) + a->z * b->z;
    *out = *a - *b * d;
    if (out->x == 0.0f && out->y == 0.0f && out->z == 0.0f)
        return NULL;
    return out;
}

// The friction force of the contact. Without tangential or rotational slip (both
// <= 0.001) it is zero; otherwise its magnitude is
// -normalForce * surfaceGrip * frictionCoefficient along frictionDirection, and the
// stored magnitude is made non-negative.
void CollisionPoint::ComputeFrictionForce()
{
    if (!(tangentSpeed > 0.001f) && !(spinSpeed > 0.001f)) {
        frictionMagnitude = 0.0f;
        frictionForce = (*reinterpret_cast<const CollisionVec3*>(&kCollisionPointZero));
    } else {
        frictionMagnitude = (-normalForce) * surfaceGrip * frictionCoefficient;
        frictionForce = ScaleVec3(frictionDirection, frictionMagnitude);
        if (frictionMagnitude < 0.0f)
            frictionMagnitude = -frictionMagnitude;
    }
}
