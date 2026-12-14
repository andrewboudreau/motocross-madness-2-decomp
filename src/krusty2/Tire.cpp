// Tire.cpp
//
// The wheel (see Tire.h): its contact with the ground and with other objects,
// its friction, its drive and roll, and the shock it hangs from.
#include "Tire.h"
#include "Terrain.h"
#include "Suspension.h"
#include "SoultreeObject.h"
#include "Vec3.h"
#include "VehicleCore.h"
#include "GearRatios.h"
#include "CollisionOwnerType.h"
#include <float.h>
#include <math.h>

#define TIRE_PI 3.14159265358979f

// The file's four vector constants. The constructor, UpdateSuspensionProbe and
// ComputeFrictionForce read them.
//! codegen: the constants built without the out-of-line constructor -> TIRE.md#helpers
static inline CollisionVec3 TireVec3(float x, float y, float z)
{
    CollisionVec3 v;
    v.x = x;
    v.y = y;
    v.z = z;
    return v;
}
static const CollisionVec3 kVec3Zero = TireVec3(0.0f, 0.0f, 0.0f);
static const CollisionVec3 kVec3XAxis = TireVec3(1.0f, 0.0f, 0.0f);
static const CollisionVec3 kVec3YAxis = TireVec3(0.0f, 1.0f, 0.0f);
static const CollisionVec3 kVec3ZAxis = TireVec3(0.0f, 0.0f, 1.0f);

// The hit callback SetRenderContext installs. self is the tire's own collision
// object (its ownerObject is the Tire), other is the object that was hit.
static void TireCollisionCallback(CollisionObject* self, CollisionObject* other)
{
    Tire* tire = (Tire*)self->ownerObject;
    int tag = other->ownerType;
    if (tag == kOwnerBike) {
        // the other bike's owner (ownerType 100 is KrustyBike's tag)
        if (((Vehicle*)other->ownerObject)->IsSpawnProtected())
            return;
    } else if (tag == kOwnerWrecker)
        return;
    tire->HandleContact(1, tag, other);
}

// The owner of the object hit, as HandleContact reads it: one velocity for each
// kind of owner.
struct TireContactOwner {
    char pad0[0x40];
    CollisionVec3 carPathVelocity;
    char pad1[0x64 - 0x4c];
    CollisionVec3 physicsVelocity;
    char pad2[0x224 - 0x70];
    CollisionVec3 characterVelocity;
};

// Records the velocity of the hit object's owner in contactObjectVelocity and
// sets hasContactObjectVelocity. The owner's tag picks the velocity: 0x64 and
// 0x68 a physics body's, 0x2711 a CollisionCharacter's, 0x69 a car's.
//! codegen: a copy in each case -> TIRE.md#handlecontact
void Tire::HandleContact(int unused, int tag, CollisionObject* other)
{
    switch (tag) {
    case kOwnerBike:
    case kOwnerPhysicsBody:
        contactObjectVelocity = ((TireContactOwner*)other->ownerObject)->physicsVelocity;
        break;
    case kOwnerCharacter:
        contactObjectVelocity = ((TireContactOwner*)other->ownerObject)->characterVelocity;
        break;
    case kOwnerCar:
        contactObjectVelocity = ((TireContactOwner*)other->ownerObject)->carPathVelocity;
        break;
    case kOwnerWrecker:
        hasContactObjectVelocity = 0;
        return;
    default:
        hasContactObjectVelocity = 0;
        return;
    }
    hasContactObjectVelocity = 1;
}

// The CollisionPoint constructor, which CollisionPoint.h only declares: the body
// of CollisionPoint.cpp's, with this file's vector constants.
//! codegen: written here, with this file's constants -> TIRE.md#collisionpoint-constructor
inline CollisionPoint::CollisionPoint(float force, int owner)
{
    normalForce = force;
    surfaceOwner = owner;
    localPosition = kVec3Zero;
    ownerNode = NULL;
    worldPosition = kVec3Zero;
    surfacePosition = kVec3Zero;
    surfaceNormal = kVec3YAxis;
    relativePosition = kVec3Zero;
    appliedShare = kVec3Zero;
    frictionDirection = kVec3Zero;
    rotationalVelocity = kVec3Zero;
    tangentSpeed = 0;
    spinSpeed = 0;
    penetration = -999.0f;
    penetrationThreshold = 0;
    inContact = 0;
    impactPosted = 0;
    slidePosted = 0;
    scrapePosted = 0;
    contactState = 0;
    blendWeight = 0.5f;
    field_0xb8 = 1.0f;
    surfaceType = 0;
    surfaceGrip = 1.0f;
    frictionMagnitude = 0;
    frictionForce = kVec3Zero;
    frictionCoefficient = 0;
    normalLoadVector = kVec3Zero;
}

Tire::Tire(const char* name, SoultreeObject* root, float rollFriction_, float sideFriction_, int field_0x298_,
           int steer, float slipThreshold_, float rollFrictionScale_, float sideFrictionScale_,
           float driveStrength_, float driveTorqueScale_, float levelRiseRate_, float levelFallRate_,
           float blendWeight_, int track)
    : CollisionObject(1), MovingPart(name, root, steer), CollisionPoint(sideFriction_, track)
{
    Vec3 boundsCenter;
    Vec3 halfExtent;
    MovingPart::node->GetLocalBounds(&boundsCenter, &halfExtent);
    wheelRadius = halfExtent.y;
    invWheelRadius = 1.0f / halfExtent.y;
    rollAngle = 0.0f;
    MovingPart::node->GetPositionIn(NULL, (Vec3*)&wheelCenter);
    slipVector = kVec3Zero;
    inContact = 0;
    bodyPosition = kVec3Zero;
    rollDirection = kVec3Zero;
    sideAxis = kVec3Zero;
    driveForce = kVec3Zero;
    driveMagnitude = 0;
    field_0x254 = kVec3Zero;
    tangentCos = 0;
    rollFriction = rollFriction_;
    sideFriction = sideFriction_;
    restLoadWeight = blendWeight_;
    CollisionPoint::blendWeight = blendWeight_;
    field_0x298 = field_0x298_;
    slipThreshold = slipThreshold_;
    rollFrictionScale = rollFrictionScale_;
    sideFrictionScale = sideFrictionScale_;
    driveStrength = driveStrength_;
    driveTorqueScale = driveTorqueScale_;
    tangentSin = 1.0f;
    engine = NULL;
    rotatingShock = NULL;
    inlineShock = NULL;
    driveShare = 1.0f;
    driveShareComplement = 0;
    reportContactOutputs = 0;
    shockEngaged = 0;
    rampLevel = 0;
    levelRiseRate = levelRiseRate_;
    levelFallRate = levelFallRate_;
    driveDistance = 0;
    wheelForwardAxis = kVec3ZAxis;
    surfaceScaleB = 1.0f;
    shockExtending = 0;
    contactObjectVelocity = kVec3Zero;
    hasContactObjectVelocity = 0;
    leanCos = 1.0f;
    normalLeverCross = kVec3Zero;
}

// The dot product, inline.
//! codegen: TireDot written inline -> TIRE.md#helpers
static inline float TireDotInline(const CollisionVec3& a, const CollisionVec3& b)
{
    return a.z * b.z + (a.x * b.x + a.y * b.y);
}

// The dot product, out of line.
float TireDot(const CollisionVec3* a, const CollisionVec3* b);

// The surface tables behind CollisionPoint::surfaceOwner: a grip scale and a
// second scale for each surface kind.
struct TireSurfaceTables {
    char pad[0x3a0];
    float gripScale[16];
    float secondScale[16];
};

// The two end points TireBoundsRef::box points at.
struct TireBox {
    float min[3];
    float max[3];
};

// v * s with all three products computed before the result is stored.
//! codegen: the products before the stores -> TIRE.md#helpers
static inline CollisionVec3 TireScaled(const CollisionVec3& v, float s)
{
    float x = v.x * s;
    float y = v.y * s;
    float z = v.z * s;
    CollisionVec3 r;
    r.x = x;
    r.y = y;
    r.z = z;
    return r;
}

// The length from a squared length (1.0 is special-cased).
static inline float TireLengthFromSq(float lenSq)
{
    if (lenSq == 1.0f)
        return 1.0f;
    return FastSqrt(lenSq);
}

// v / len, through the out-of-line constructor.
//! codegen: the reciprocal taken first -> TIRE.md#helpers
static inline CollisionVec3 TireDivide(const CollisionVec3& v, float len)
{
    float inv = 1.0f / len;
    return CollisionVec3(v.x * inv, v.y * inv, v.z * inv);
}

// The part of v along the unit normal n.
static inline CollisionVec3 TireProjectOnto(const CollisionVec3& v, const CollisionVec3& n)
{
    float k = TireDotInline(v, n);
    CollisionVec3 p;
    p.x = k * n.x;
    p.y = k * n.y;
    p.z = k * n.z;
    return p;
}

// a + b, again with the sums computed before the stores.
//! codegen: the sums before the stores -> TIRE.md#helpers
static inline CollisionVec3 TireSum(const CollisionVec3& a, const CollisionVec3& b)
{
    float x = a.x + b.x;
    float y = a.y + b.y;
    float z = a.z + b.z;
    CollisionVec3 r;
    r.x = x;
    r.y = y;
    r.z = z;
    return r;
}

// v * s through local copies of v.x and v.y.
//! codegen: copies of x and y -> TIRE.md#helpers
static inline CollisionVec3 TireScaleCopy(const CollisionVec3& v, float s)
{
    CollisionVec3 r;
    float x = v.x;
    r.x = x * s;
    float y = v.y;
    r.y = y * s;
    r.z = v.z * s;
    return r;
}

// a x b as a Math3D Vec3 built by its constructor, each first product grouped.
//! codegen: a Vec3 temporary -> TIRE.md#helpers
static inline Vec3 TireCrossCtor(const CollisionVec3& a, const CollisionVec3& b)
{
    return Vec3((a.y * b.z) - a.z * b.y, (a.z * b.x) - a.x * b.z, (a.x * b.y) - a.y * b.x);
}

// What UpdateSuspensionProbe calls.

// a x b, out of line.
CollisionVec3 TireCross(const CollisionVec3& a, const CollisionVec3& b);
// d3drm.dll's D3DRMVectorRotate (stdcall: the callee pops its arguments): rotates
// `vector` about `axis` by `theta`. The SDK types are LPD3DVECTOR; CollisionVec3
// has the same layout.
extern "C" CollisionVec3* __stdcall D3DRMVectorRotate(CollisionVec3* result, const CollisionVec3* vector,
                                                     const CollisionVec3* axis, float theta);
// Transform a point and a direction by a matrix, out of line.
void TireTransformPoint(CollisionVec3* out, CollisionVec3 v, const CollisionMatrix4* m);
void TireTransformDirection(CollisionVec3* out, const CollisionVec3* v, const CollisionMatrix4* m);
void TireBuildFrame(CollisionMatrix4* out, const CollisionVec3* pos, const CollisionVec3* zAxis,
                    const CollisionVec3* yAxis, int orthogonalize, int keepZ);

// Wheel/owner record reached through MovingPart::ownerRef (first member is the node).
struct TireOwnerRef {
    TireNode* node;
};

struct TireSurfaceRef {
    char pad[0xa4];
    TireSurfaceTables* tables;
};

// The contact record of the last hit, as the probe reads it: the fraction along
// the segment hit, a pointer to the segment's two end points, and the normal.
struct TireBoundsRef {
    float scale;
    TireBox* box;
    CollisionVec3 normal;
};

// The ground query's surface flags byte (CollisionPoint::surfaceType): the probe
// writes it and indexes the per-surface tables with it.
//! codegen: surfaceType as an unsigned byte -> TIRE.md#helpers
static inline unsigned char* TireSurfaceByte(Tire* tire)
{
    return (unsigned char*)&tire->CollisionPoint::surfaceType;
}

// Scales v to unit length in place (the zero vector when it has none).
//! codegen: the components read y, x, z -> TIRE.md#helpers
static inline void TireNormalizeInPlace(CollisionVec3& v)
{
    float y = v.y, x = v.x, z = v.z;
    float lenSq = z * z + (x * x + y * y);
    if (lenSq == 0.0f) {
        v = kVec3Zero;
    } else {
        float inv = FastInvSqrt(lenSq);
        v.x *= inv;
        v.y *= inv;
        v.z *= inv;
    }
}

// v scaled by s through the out-of-line constructor (s is read once).
static inline CollisionVec3 TireScaledCtor(const CollisionVec3& v, float s)
{
    return CollisionVec3(v.x * s, v.y * s, v.z * s);
}

// Normalised copy of v: an all-zero v yields the fallback, a zero squared length the zero
// vector.
//! codegen: the copy scaled in place -> TIRE.md#helpers
static inline CollisionVec3 TireNormalizeOr(CollisionVec3 v, const CollisionVec3& fallback)
{
    if (v.x == 0.0f && v.y == 0.0f && v.z == 0.0f) {
        v = fallback;
    } else {
        float lenSq = TireDot(&v, &v);
        if (lenSq == 0.0f) {
            v = kVec3Zero;
        } else {
            float inv = FastInvSqrt(lenSq);
            v.x *= inv;
            v.y *= inv;
            v.z *= inv;
        }
    }
    return v;
}

// Componentwise equality.
//! codegen: compared y, x, z -> TIRE.md#helpers
static inline int TireSameVec(const CollisionVec3& a, const CollisionVec3& b)
{
    return a.y == b.y && a.x == b.x && a.z == b.z;
}

// TireSameVec against the tire's surface normal.
//! codegen: through the tire pointer -> TIRE.md#helpers
static inline int TireNormalSame(Tire* tire, const CollisionVec3& n)
{
    return tire->CollisionPoint::surfaceNormal.y == n.y && tire->CollisionPoint::surfaceNormal.x == n.x && tire->CollisionPoint::surfaceNormal.z == n.z;
}

// Negates v in place.
//! codegen: times -1 -> TIRE.md#helpers
static inline void TireNegateInPlace(CollisionVec3& v)
{
    v.x = v.x * -1.0f;
    v.y = v.y * -1.0f;
    v.z = v.z * -1.0f;
}

// CollisionCross with the first product of the y and z components parenthesised.
//! codegen: the y and z first products bracketed -> TIRE.md#helpers
static inline CollisionVec3 TireCrossGrouped(const CollisionVec3& a, const CollisionVec3& b)
{
    CollisionVec3 r;
    r.x = a.y * b.z - a.z * b.y;
    r.y = (a.z * b.x) - a.x * b.z;
    r.z = (a.x * b.y) - a.y * b.x;
    return r;
}

// TireCrossGrouped with the x component's first product parenthesised too.
//! codegen: every first product bracketed -> TIRE.md#helpers
static inline CollisionVec3 TireCrossGroupedXY(const CollisionVec3& a, const CollisionVec3& b)
{
    CollisionVec3 r;
    r.x = (a.y * b.z) - a.z * b.y;
    r.y = (a.z * b.x) - a.x * b.z;
    r.z = (a.x * b.y) - a.y * b.x;
    return r;
}

// The dot product, z first, with the last product parenthesised.
//! codegen: the last product bracketed -> TIRE.md#helpers
static inline float TireDotGroupedLast(const CollisionVec3& a, const CollisionVec3& b)
{
    return a.z * b.z + (a.x * b.x + (a.y * b.y));
}

// a + b with the z sum parenthesised.
//! codegen: the z sum bracketed -> TIRE.md#helpers
static inline CollisionVec3 TireSumGroupedZ(const CollisionVec3& a, const CollisionVec3& b)
{
    CollisionVec3 r;
    r.x = a.x + b.x;
    r.y = a.y + b.y;
    r.z = (a.z + b.z);
    return r;
}

// TireScaledCtor through local copies of v.y and v.z.
//! codegen: copies of y and z -> TIRE.md#helpers
static inline CollisionVec3 TireScaledCtorCopyYZ(const CollisionVec3& v, float s)
{
    float y = v.y;
    float z = v.z;
    return CollisionVec3(v.x * s, y * s, z * s);
}

Tire::~Tire()
{
    if (inlineShock)
        delete inlineShock;
    else if (rotatingShock)
        delete rotatingShock;
}

// Sets up the collision shape: a half-circle polyline of 8 points in the wheel's
// y/z plane, radius wheelRadius, from angle pi/2 to 3*pi/2:
//   angle = i/7 * pi + pi/2,  point = (0, -cos(angle)*r, sin(angle)*r)
// Each element is a zero vector followed by the point. The shape is a static
// mesh; its owner (ownerObject) is this tire, and the hit callback is
// TireCollisionCallback with no second callback.
//! codegen: the zero vector from a Vec3 temporary -> TIRE.md#setrendercontext
GameObject* Tire::SetRenderContext(RenderTarget* context)
{
    struct TirePoint {
        Vec3 origin;
        CollisionVec3 rim;
    };
    TirePoint pts[8];

    Configure(context, 1, 1, 1);
    int i = 0;
    Vec3 zero;
    zero = Vec3(0.0f, 0.0f, 0.0f);
    for (; i < 8; i++) {
        float t = i * 0.142857149f;
        float angle = t * TIRE_PI + 1.57079637f;
        pts[i].origin = zero;
        pts[i].rim.x = 0.0f;
        pts[i].rim.y = -cos(angle) * wheelRadius;
        pts[i].rim.z = sin(angle) * wheelRadius;
    }
    SetMeshShape(8, pts);
    CollisionObject::onHitCallback = TireCollisionCallback;
    CollisionObject::onHitByCallback = NULL;
    ownerObject = this;
    return this;
}

void Tire::SetRollDistance(float distance)
{
    rollAngle = distance * invWheelRadius;
    if (_finite(rollAngle))
        MovingPart::node->RotateAbout(1.0f, 0.0f, 0.0f, rollAngle);
}

void Tire::ApplyRollAngle()
{
    if (_finite(rollAngle))
        MovingPart::node->RotateAbout(1.0f, 0.0f, 0.0f, rollAngle);
}

// The contact patch for this step. `this` is the complete Tire; the
// CollisionPoint members are addressed through the subobject.
//   relativePosition = contact position - *center, rotationalVelocity = angularVelocity x relativePosition;
//   normalLeverCross = (n (angularVelocity . n)) x relativePosition with n = the contact normal surfaceNormal.
// When speed > 0.001, `velocity` is rejected from the normal into `tangent`
// and renormalised, tangentSpeed = tangent . velocity and the slip vector slipVector =
// tangentSpeed * tangent + normalLeverCross; otherwise (or when that dot is <= 0.001, which
// also zeroes tangentSpeed) slipVector = normalLeverCross.
// frictionDirection is slipVector normalised, spinSpeed its length, and the outputs report
// |frictionDirection . rollDirection| scaled by that length in slipSpeed plus its sign.
//! nonmatching -> TIRE.md#updatecontactpatch
void Tire::UpdateContactPatch(const CollisionVec3* center, CollisionVec3 angularVelocity, CollisionVec3 velocity,
                              float speed, float* outSpeed, int* outForward)
{
    CollisionVec3 rel;
    rel.x = this->CollisionPoint::worldPosition.x - center->x;
    rel.y = this->CollisionPoint::worldPosition.y - center->y;
    rel.z = this->CollisionPoint::worldPosition.z - center->z;
    this->CollisionPoint::relativePosition = rel;

    Vec3 axisCross = TireCrossCtor(angularVelocity, this->CollisionPoint::relativePosition);
    this->CollisionPoint::rotationalVelocity = *(CollisionVec3*)&axisCross;

    CollisionVec3 projected = TireProjectOnto(angularVelocity, this->CollisionPoint::surfaceNormal);
    Vec3 lever = TireCrossCtor(projected, this->CollisionPoint::relativePosition);
    normalLeverCross = *(CollisionVec3*)&lever;

    if (speed > 0.001f) {
        CollisionVec3 tangent;
        if (CollisionRejectFrom(&tangent, &velocity, &this->CollisionPoint::surfaceNormal)) {
            CollisionVec3 normalized;
            tangent = *Vec3Normalize(&normalized, &tangent);
        }
        float d = velocity.z * tangent.z + velocity.x * tangent.x + velocity.y * tangent.y;
        this->CollisionPoint::tangentSpeed = d;
        if (d > 0.001f) {
            if (reportContactOutputs)
                *outSpeed = d;
            slipVector = TireSum(TireScaleCopy(tangent, this->CollisionPoint::tangentSpeed), normalLeverCross);
            float lenSq = TireDot(&slipVector, &slipVector);
            float len;
            if (lenSq == 0.0f)
                len = 0.0f;
            else if (lenSq == 1.0f)
                len = 1.0f;
            else
                len = 1.0f / FastInvSqrt(lenSq);
            float inv = 1.0f / len;
            this->CollisionPoint::frictionDirection = TireScaled(slipVector, inv);
            lenSq = TireDot(&normalLeverCross, &normalLeverCross);
            this->CollisionPoint::spinSpeed = TireLengthFromSq(lenSq);
            float rollCos = TireDotInline(this->CollisionPoint::frictionDirection, rollDirection);
            if (rollCos >= 0.0f) {
                slipSpeed = TireLengthFromSq(TireDot(&slipVector, &slipVector)) * rollCos;
                if (reportContactOutputs)
                    *outForward = 1;
            } else {
                slipSpeed = (-rollCos) * TireLengthFromSq(TireDot(&slipVector, &slipVector));
                if (reportContactOutputs)
                    *outForward = 0;
            }
            return;
        }
        // d <= 0.001: same tail as the low-speed case below, with the dot product inlined.
        this->CollisionPoint::tangentSpeed = 0.0f;
        slipVector = normalLeverCross;
        float len = TireLengthFromSq(TireDot(&slipVector, &slipVector));
        this->CollisionPoint::spinSpeed = len;
        if (reportContactOutputs)
            *outSpeed = len;
        if (this->CollisionPoint::spinSpeed > 0.001f) {
            this->CollisionPoint::frictionDirection = TireDivide(slipVector, this->CollisionPoint::spinSpeed);
        } else {
            this->CollisionPoint::frictionDirection = kVec3Zero;
            this->CollisionPoint::spinSpeed = 0.0f;
        }
        float rollCos = TireDotInline(this->CollisionPoint::frictionDirection, rollDirection);
        if (rollCos >= 0.0f) {
            slipSpeed = rollCos * this->CollisionPoint::spinSpeed;
            if (reportContactOutputs)
                *outForward = 1;
        } else {
            slipSpeed = (-rollCos) * this->CollisionPoint::spinSpeed;
            if (reportContactOutputs)
                *outForward = 0;
        }
    } else {
        this->CollisionPoint::tangentSpeed = 0.0f;
        slipVector = normalLeverCross;
        float len = TireLengthFromSq(TireDot(&slipVector, &slipVector));
        this->CollisionPoint::spinSpeed = len;
        if (reportContactOutputs)
            *outSpeed = len;
        if (this->CollisionPoint::spinSpeed > 0.001f) {
            this->CollisionPoint::frictionDirection = TireDivide(slipVector, this->CollisionPoint::spinSpeed);
        } else {
            this->CollisionPoint::frictionDirection = kVec3Zero;
            this->CollisionPoint::spinSpeed = 0.0f;
        }
        float rollCos = TireDot(&this->CollisionPoint::frictionDirection, &rollDirection);
        if (rollCos >= 0.0f) {
            slipSpeed = rollCos * this->CollisionPoint::spinSpeed;
            if (reportContactOutputs)
                *outForward = 1;
        } else {
            slipSpeed = (-rollCos) * this->CollisionPoint::spinSpeed;
            if (reportContactOutputs)
                *outForward = 0;
        }
    }
}

static inline CollisionVec3 TireTimes(float s, const CollisionVec3& v)
{
    CollisionVec3 r;
    r.x = s * v.x;
    r.y = s * v.y;
    r.z = s * v.z;
    return r;
}

// w += d, through references. UpdateShock's rotating-shock path adds the shock's
// offset to the contact's world position with it.
//! codegen: an in-place sum through references -> TIRE.md#updateshock
static inline void TireAddIn(CollisionVec3& w, const CollisionVec3& d)
{
    w.x += d.x;
    w.y += d.y;
    w.z += d.z;
}

// Runs the attached shock against the contact. The inline and the rotating shock
// get the same follow-up, written out for each; the solve's load and active
// flag become the contact's penetration and inContact.
//! codegen: the follow-up and the clears written out per shock -> TIRE.md#updateshock
void Tire::UpdateShock(float dt, int pointsTouching, int crashed, const CollisionVec3* offset,
                       const CollisionVec3* velocity, const CollisionVec3* axisB)
{
    float depth;
    int active;
    float load;
    if (InlineShock* slider = inlineShock) {
        if (inContact) {
            depth = CollisionPoint::penetration;
            if (depth != 0.0f || slider->ratio != 0.0f) {
                slider->SolveContact(dt, (const ShockVec3*)velocity,
                                     (const ShockVec3*)&this->CollisionPoint::rotationalVelocity,
                                     (const ShockVec3*)&wheelCenter,
                                     (const ShockVec3*)&this->CollisionPoint::surfaceNormal, depth, &load, &active);
                shockExtending = inlineShock->extending;
                if (active || crashed)
                    CollisionPoint::inContact = 1;
                CollisionPoint::penetration = load;
                CollisionPoint::worldPosition.x += inlineShock->stepDisplacement.x;
                CollisionPoint::worldPosition.y += inlineShock->stepDisplacement.y;
                CollisionPoint::worldPosition.z += inlineShock->stepDisplacement.z;
                if (active)
                    CollisionPoint::surfacePosition = TireSum(TireTimes(load, CollisionPoint::surfaceNormal), CollisionPoint::worldPosition);
                else
                    CollisionPoint::surfacePosition = CollisionPoint::worldPosition;
                shockEngaged = 1;
                return;
            }
        }
        shockExtending = 0;
        CollisionPoint::inContact = 0;
        return;
    } else if (RotatingShock* hinge = rotatingShock) {
        if (inContact) {
            depth = CollisionPoint::penetration;
            if (depth != 0.0f || hinge->ratio != 0.0f) {
                hinge->SolveContact(dt, (const ShockVec3*)&sideAxis, (const ShockVec3*)axisB,
                                    (const ShockVec3*)&wheelCenter,
                                    (const ShockVec3*)&this->CollisionPoint::surfaceNormal,
                                    (const ShockVec3*)velocity,
                                    (const ShockVec3*)&this->CollisionPoint::rotationalVelocity, depth, &load, &active);
                shockExtending = rotatingShock->extending;
                if (active || crashed)
                    CollisionPoint::inContact = 1;
                CollisionPoint::penetration = load;
                TireAddIn(CollisionPoint::worldPosition, *(const CollisionVec3*)&rotatingShock->stepDisplacement);
                if (active)
                    CollisionPoint::surfacePosition = TireSum(TireTimes(load, CollisionPoint::surfaceNormal), CollisionPoint::worldPosition);
                else
                    CollisionPoint::surfacePosition = CollisionPoint::worldPosition;
                shockEngaged = 1;
                return;
            }
        }
        shockExtending = 0;
        CollisionPoint::inContact = 0;
        return;
    } else {
        CollisionPoint::inContact = 1;
    }
}

// Length from a squared length (1.0 is special-cased), with the table square root.
static inline float TireLength(const CollisionVec3& v)
{
    float lenSq = v.z * v.z + (v.x * v.x + v.y * v.y);
    if (lenSq == 1.0f)
        return 1.0f;
    return FastSqrt(lenSq);
}

// In-place scale through a reference.
static inline void TireScale(CollisionVec3& v, float s)
{
    v.x *= s;
    v.y *= s;
    v.z *= s;
}

//! codegen: boost set in nested ifs -> TIRE.md#updatedriveshare
void Tire::UpdateDriveShare(Vehicle* vehicle)
{
    if (!engine)
        return;
    if (slipSpeed < slipThreshold && !vehicle->crashState) {
        float boost;
        if (vehicle->savedForward.y > 0.0f) {
            if (vehicle->savedCosPitch * 1.25f > 1.0f)
                boost = vehicle->savedCosPitch * 1.25f;
            else
                boost = 1.0f;
        } else {
            boost = 1.0f;
        }
        float grip = vehicle->GetDriveShareScale(this);
        float excess = driveMagnitude * vehicle->invMass - TireLength((const CollisionVec3&)vehicle->acceleration);
        float share;
        if (excess < 1.01f) {
            share = 1.0f;
        } else {
            if (!(excess < 320.0f))
                excess = 320.0f;
            share = (400.0f - excess) * 0.0025f;
        }
        float minimum;
        if (slipSpeed > slipThreshold)
            minimum = 1.0f;
        else
            minimum = 1.0f - (slipThreshold - slipSpeed) / slipThreshold;
        share = share * grip * boost;
        if (!(share < 1.0f))
            share = 1.0f;
        if (!(share > minimum))
            share = minimum;
        driveShare = share * surfaceScaleB;
        TireScale(driveForce, driveShare);
        driveShareComplement = 1.0f - driveShare;
    } else {
        driveShare = 1.0f;
        driveShareComplement = 0.0f;
    }
}

static inline CollisionVec3 TireNegate(const CollisionVec3& v)
{
    CollisionVec3 r;
    r.x = -v.x;
    r.y = -v.y;
    r.z = -v.z;
    return r;
}

// Scales v by numerator / denominator for ApplyDrive.
//! codegen: the quotient written out for x, named for y and z -> TIRE.md#applydrive
static inline CollisionVec3 TireRatioTimes(float numerator, float denominator,
                                           const CollisionVec3& v)
{
    CollisionVec3 r;
    r.x = numerator / denominator * v.x;
    float ratio = numerator / denominator;
    float y = v.y;
    float z = v.z;
    r.y = y * ratio;
    r.z = z * ratio;
    return r;
}

//! codegen: the clamp, the named scaled push and the moment's scale copy -> TIRE.md#applydrive
void Tire::ApplyDrive(float share, float stepTime, int forward, float mass, float* speed,
                      CollisionVec3* torque, CollisionVec3* force)
{
    if (!inContact || driveStrength == 0.0f || rampLevel == 0.0f || slipSpeed == 0.0f)
        return;
    float grip = CollisionPoint::surfaceGrip * driveStrength * rampLevel;
    CollisionVec3 push = rollDirection * -grip;
    CollisionVec3 dir = push;
    float amount = share * slipSpeed;
    if (!forward)
        dir = TireNegate(push);
    amount = *speed < amount ? *speed : amount;
    amount = amount > 0.0f ? amount : 0.0f;
    float rate = mass / stepTime;
    float needed = rate * amount;
    if (grip > needed) {
        CollisionVec3 scaled = TireRatioTimes(needed, grip, dir);
        *speed -= amount;
        push = scaled;
    } else {
        *speed -= grip / rate;
        push = dir;
    }
    force->x += push.x;
    force->y += push.y;
    force->z += push.z;
    CollisionVec3 moment = TireCrossGrouped(CollisionPoint::relativePosition, push);
    float momentScale = driveTorqueScale;
    moment.x *= momentScale;
    moment.y *= momentScale;
    moment.z *= momentScale;
    torque->x += moment.x;
    torque->y += moment.y;
    torque->z += moment.z;
}

void Tire::UpdateRoll(float dt, float distanceScale, int locked, int driven, int crashState, float driveScale)
{
    if (locked) {
        if (rampLevel != 0.0f) {
            rollAngle = (1.0f - rampLevel) * rollAngle;
            ApplyRollAngle();
            return;
        }
        if (engine && engine->throttleFraction < 1.0f && engine->throttleFraction != 0.0f)
            rollAngle = engine->throttleFraction * 6.0f;
        ApplyRollAngle();
    } else if (driven) {
        if (engine) {
            float drive = driveShareComplement * driveMagnitude * dt * driveScale;
            driveDistance = drive;
            if (slipSpeed > 0.1f)
                SetRollDistance(distanceScale * slipSpeed + drive);
        } else if (slipSpeed > 0.1f) {
            SetRollDistance(distanceScale * slipSpeed);
        }
    } else if (inContact) {
        if (engine) {
            float drive = driveShareComplement * driveMagnitude * dt * driveScale;
            driveDistance = drive;
            SetRollDistance(distanceScale * slipSpeed + drive);
        } else {
            SetRollDistance(distanceScale * slipSpeed);
        }
    } else {
        if (engine && engine->throttleFraction < 1.0f && engine->throttleFraction != 0.0f)
            rollAngle = engine->throttleFraction * 6.0f;
        ApplyRollAngle();
    }
}

//! nonmatching -> TIRE.md#updatesuspensionprobe
void Tire::UpdateSuspensionProbe(Terrain* terrain, const CollisionVec3* position, float pitch,
                                 float sinRoll, float yaw, const CollisionVec3* forward,
                                 const CollisionVec3* up, TireNode* node)
{
    CollisionVec3& origin = wheelCenter;                 // wheel centre in world space

    MovingPart::node->GetPositionIn(NULL, (Vec3*)&origin);
    this->CollisionPoint::surfacePosition = origin;
    terrain->QueryGround(reinterpret_cast<Vec3*>(&this->CollisionPoint::surfacePosition),
                         reinterpret_cast<Vec3*>(&this->CollisionPoint::surfaceNormal), 0,
                         TireSurfaceByte(this));

    if (MovingPart::ownerRef) {
        CollisionVec3 nodeY;
        CollisionVec3 scratch;
        wheelForwardAxis = *((TireOwnerRef*)MovingPart::ownerRef)->node->LocalToWorldDirection(&nodeY, &kVec3ZAxis);
        nodeY = *((TireOwnerRef*)MovingPart::ownerRef)->node->LocalToWorldDirection(&scratch, &kVec3YAxis);
        sideAxis = TireCross(wheelForwardAxis, nodeY);
        TireNormalizeInPlace(sideAxis);
    } else {
        CollisionVec3& side = sideAxis;
        wheelForwardAxis = *forward;
        if (up == NULL) {
            CollisionVec3 scratch;
            CollisionVec3 nodeY = *node->LocalToWorldDirection(&scratch, &kVec3YAxis);
            side = TireCross(*forward, nodeY);
        } else {
            side = TireCross(*forward, *up);
        }
        TireNormalizeInPlace(side);
    }

    rollDirection = TireNormalizeOr(TireCross(this->CollisionPoint::surfaceNormal, sideAxis), wheelForwardAxis);

    CollisionVec3 lateral;
    lateral = TireCrossGroupedXY(rollDirection, sideAxis);
    if (TireDotGroupedLast(lateral, this->CollisionPoint::surfaceNormal) > 0.0f) {
        lateral.x = lateral.x * -1.0f;
        lateral.y = lateral.y * -1.0f;
        lateral.z = lateral.z * -1.0f;
        TireNegateInPlace(sideAxis);
    }

    // First probe: the wheel centre pushed out along the lateral axis by wheelRadius.
    CollisionVec3 firstProbe = TireSumGroupedZ(TireScaleCopy(lateral, wheelRadius), origin);
    this->CollisionPoint::worldPosition = firstProbe;
    this->CollisionPoint::surfacePosition = firstProbe;
    CollisionVec3 n1;
    terrain->QueryGround(reinterpret_cast<Vec3*>(&this->CollisionPoint::surfacePosition),
                         reinterpret_cast<Vec3*>(&n1), 0, TireSurfaceByte(this));
    this->CollisionPoint::penetration = (this->CollisionPoint::surfacePosition.y - this->CollisionPoint::worldPosition.y) * n1.y;

    // Second probe position pt: on the wheel rim, in the direction selected by `pitch`.
    CollisionVec3 pt;
    float mag = pitch < 0.0f ? -pitch : pitch;
    if (mag != 1.5707964f) {
        if (MovingPart::ownerRef) {
            CollisionVec3 base = rollDirection * wheelRadius + origin;
            CollisionVec3 rimDirection = TireCrossGrouped(rollDirection, kVec3YAxis);
            float cLenSq = TireDotGroupedLast(rimDirection, rimDirection);
            if (cLenSq == 0.0f) {
                rimDirection = kVec3Zero;
            } else {
                float inv = FastInvSqrt(cLenSq);
                rimDirection.x = rimDirection.x * inv;
                rimDirection.y = rimDirection.y * inv;
                rimDirection.z = rimDirection.z * inv;
            }
            float reach = sinRoll * wheelRadius;
            pt = rimDirection * reach + base;
        } else {
            CollisionVec3 rotated;
            D3DRMVectorRotate(&rotated, &kVec3ZAxis, &kVec3YAxis, yaw);
            CollisionVec3 base = rotated * -wheelRadius + origin;
            CollisionVec3 rimDirection = TireCrossGrouped(rotated, kVec3YAxis);
            float cLenSq = TireDot(&rimDirection, &rimDirection);
            if (cLenSq == 0.0f) {
                rimDirection = kVec3Zero;
            } else {
                float inv = FastInvSqrt(cLenSq);
                rimDirection.x = rimDirection.x * inv;
                rimDirection.y = rimDirection.y * inv;
                rimDirection.z = rimDirection.z * inv;
            }
            float reach = sinRoll * wheelRadius;
            pt = rimDirection * reach + base;
        }
    } else {
        pt = *up * -wheelRadius + origin;
    }

    // Second probe at pt, then a refinement using the axes found there.
    CollisionVec3 n2;
    unsigned char kind;
    terrain->QueryGround(reinterpret_cast<Vec3*>(&pt), reinterpret_cast<Vec3*>(&n2), 0, &kind);
    CollisionVec3 probeRoll = TireNormalizeOr(TireCross(n2, sideAxis), wheelForwardAxis);
    CollisionVec3 probeLateral = TireCrossGrouped(probeRoll, sideAxis);
    CollisionVec3 lateral2 = probeLateral;
    if (probeLateral.z * n2.z + (probeLateral.y * n2.y + (probeLateral.x * n2.x)) > 0.0f) {
        // lateral2 = -lateral2; x is read from probeLateral, which holds the same value
        lateral2.x = probeLateral.x * -1.0f;
        lateral2.y = lateral2.y * -1.0f;
        lateral2.z = lateral2.z * -1.0f;
    }

    CollisionVec3 scaled = TireScaledCtorCopyYZ(lateral2, wheelRadius);
    CollisionVec3 rimPoint = CollisionVec3(scaled.x + origin.x, scaled.y + origin.y, scaled.z + origin.z);
    pt = rimPoint;
    CollisionVec3 n3;
    terrain->QueryGround(reinterpret_cast<Vec3*>(&pt), reinterpret_cast<Vec3*>(&n3), 0, &kind);
    // the depth along the normal at the refined probe; delta is kept for the n2 case
    float delta;
    float score = (delta = pt.y - rimPoint.y) * n3.y;
    if (score > this->CollisionPoint::penetration) {
        lateral = lateral2;
        this->CollisionPoint::worldPosition = rimPoint;
        this->CollisionPoint::penetration = score;
        this->CollisionPoint::surfacePosition = pt;
        *TireSurfaceByte(this) = kind & 7;
        if (!TireSameVec(n2, n3)) {
            this->CollisionPoint::surfaceNormal = n3;
            rollDirection = TireNormalizeOr(TireCross(n3, sideAxis), wheelForwardAxis);
        } else {
            this->CollisionPoint::surfaceNormal = n2;
            this->CollisionPoint::penetration = delta * n2.y;
            rollDirection = probeRoll;
        }
    } else {
        *TireSurfaceByte(this) = *TireSurfaceByte(this) & 7;
        if (!TireNormalSame(this, n1)) {
            this->CollisionPoint::surfaceNormal = n1;
            rollDirection = TireNormalizeOr(TireCross(n1, sideAxis), wheelForwardAxis);
        } else {
            this->CollisionPoint::penetration = (this->CollisionPoint::surfacePosition.y - this->CollisionPoint::worldPosition.y) * this->CollisionPoint::surfaceNormal.y;
        }
    }

    CollisionMatrix4 frame;
    CollisionVec3 rolled;
    TireBuildFrame(&frame, &origin, &wheelForwardAxis, &lateral, 1, 1);
    SetTransform((const Matrix4*)&frame);
    QueryCollisions();

    if (CollisionObject::hasContact) {
        TireBoundsRef* bounds = (TireBoundsRef*)CollisionObject::contactRecord;
        float boxDepth = (1.0f - bounds->scale) * wheelRadius;
        if (boxDepth > this->CollisionPoint::penetration) {
            this->CollisionPoint::penetration = boxDepth;
            CollisionVec3 ext = CollisionVec3(bounds->box->max[0] - bounds->box->min[0], bounds->box->max[1] - bounds->box->min[1], bounds->box->max[2] - bounds->box->min[2]);
            CollisionVec3 e2 = TireScaledCtor(ext, bounds->scale);
            CollisionVec3 e3 = CollisionVec3(e2.x + bounds->box->min[0], e2.y + bounds->box->min[1], e2.z + bounds->box->min[2]);
            TireTransformPoint(&this->CollisionPoint::surfacePosition, e3, &frame);
            this->CollisionPoint::surfaceNormal = bounds->normal;
            *TireSurfaceByte(this) = 7;
            TireTransformDirection(&this->CollisionPoint::worldPosition, (const CollisionVec3*)bounds->box->max, &frame);
            rollDirection = *NormalizedCross(&rolled, &this->CollisionPoint::surfaceNormal, &sideAxis, &wheelForwardAxis);
        }
    }

    if (this->CollisionPoint::penetration < 0.0f && this->CollisionPoint::penetration > -0.01f)
        this->CollisionPoint::penetration = 0.0f;
    inContact = (this->CollisionPoint::penetration >= CollisionPoint::penetrationThreshold) ? 1 : 0;
    bodyPosition = *position;
    if (CollisionPoint::surfaceOwner) {
        TireSurfaceRef* ref = (TireSurfaceRef*)CollisionPoint::surfaceOwner;
        CollisionPoint::surfaceGrip = ref->tables->gripScale[*TireSurfaceByte(this)];
        surfaceScaleB = ref->tables->secondScale[*TireSurfaceByte(this)];
    } else {
        CollisionPoint::surfaceGrip = 1.0f;
        surfaceScaleB = 1.0f;
    }
    reportContactOutputs = 0;
    shockEngaged = 0;
    CollisionPoint::inContact = 0;
    CollisionPoint::tangentSpeed = 0.0f;
    CollisionPoint::spinSpeed = 0.0f;
}

void Tire::UpdateAttachment()
{
    if (InlineShock* slider = inlineShock) {
        float offset = -slider->length;
        slider->node->SetPositionVec3(Vec3(offset * slider->axis.x,
                                           offset * slider->axis.y,
                                           offset * slider->axis.z));
    } else if (RotatingShock* hinge = rotatingShock) {
        float angle = hinge->length / hinge->armLength;
        if (_finite(angle)) {
            hinge->node->SetLocalMatrix(&hinge->matrix);
            hinge->node->Rotate(*(const Vec3*)&hinge->rotationAxis, angle);
        }
    }
}

// Normalised copy of v (returned unchanged when |v|^2 is exactly 1), for
// TireBuildFrame's y axis.
//! codegen: the inline dot and the out-of-line constructor -> TIRE.md#tirebuildframe
static inline CollisionVec3 TireNormalizeY(const CollisionVec3& v)
{
    float lenSq = TireDotInline(v, v);
    if (lenSq == 1.0f)
        return v;
    float invLen = FastInvSqrt(lenSq);
    return CollisionVec3(v.x * invLen, v.y * invLen, v.z * invLen);
}

// Normalised copy of v (returned unchanged when |v|^2 is exactly 1), for
// TireBuildFrame's z axis.
//! codegen: TireDot and operator* -> TIRE.md#tirebuildframe
static inline CollisionVec3 TireNormalizeZ(const CollisionVec3& v)
{
    float lenSq = TireDot(&v, &v);
    if (lenSq == 1.0f)
        return v;
    return v * FastInvSqrt(lenSq);
}

// Builds a rotation frame (row-vector convention, translation in row 3) from two axes:
//   row 2 = yAxis, row 3 = zAxis, row 1 = yAxis x zAxis, row 4 = pos, last column 0,0,0,1.
// Both axes are normalised (skipped when |v|^2 is exactly 1).  When `orthogonalize` is set
// the vectors are first made perpendicular using c = y x z:
//   keepZ != 0 : y = z x c  (z is kept)      keepZ == 0 : z = c x y  (y is kept).
//! codegen: y read into scalars before the cross -> TIRE.md#tirebuildframe
void TireBuildFrame(CollisionMatrix4* out, const CollisionVec3* pos, const CollisionVec3* zAxis,
                           const CollisionVec3* yAxis, int orthogonalize, int keepZ)
{
    CollisionVec3 z = *zAxis;
    CollisionVec3 y = *yAxis;

    if (orthogonalize) {
        // c = y x z
        float yx = y.x, yy = y.y, yz = y.z;
        Vec3 c((yy * z.z) - yz * z.y, yz * z.x - yx * z.z, yx * z.y - yy * z.x);
        CollisionVec3 perpendicular;
        if (keepZ) {
            perpendicular.x = c.z * z.y - c.y * z.z;
            perpendicular.y = (c.x * z.z) - c.z * z.x;
            perpendicular.z = c.y * z.x - c.x * z.y;
            y = perpendicular;
        } else {
            perpendicular.x = c.y * y.z - c.z * y.y;
            perpendicular.y = c.z * y.x - c.x * y.z;
            perpendicular.z = (c.x * y.y) - c.y * y.x;
            z = perpendicular;
        }
    }

    y = TireNormalizeY(y);

    CollisionVec3 unitZ = TireNormalizeZ(z);

    CollisionVec3 xAxis;
    xAxis.x = y.y * unitZ.z - y.z * unitZ.y;
    xAxis.y = (unitZ.x * y.z) - y.x * unitZ.z;
    xAxis.z = (y.x * unitZ.y) - unitZ.x * y.y;
    out->m[0] = xAxis.x;
    out->m[1] = xAxis.y;
    out->m[2] = xAxis.z;
    out->m[3] = 0.0f;
    out->m[4] = y.x;
    out->m[5] = y.y;
    out->m[6] = y.z;
    out->m[7] = 0.0f;
    out->m[8] = unitZ.x;
    out->m[9] = unitZ.y;
    out->m[10] = unitZ.z;
    out->m[11] = 0.0f;
    out->m[12] = pos->x;
    out->m[13] = pos->y;
    out->m[14] = pos->z;
    out->m[15] = 1.0f;
}

// CollisionPoint's friction computes the contact force magnitude
// frictionMagnitude = -friction(normalForce) * surfaceGrip * frictionCoefficient and applies
// it along the tangent frictionDirection.  The tire replaces the single friction coefficient by an
// anisotropic one:
//   cosA = |frictionDirection . rollDirection|      (tangent against the tire's rolling axis)
//   sinA = sqrt(1 - cosA^2)
//   force = -(mu_a*cosA + mu_b*sinA) * frictionCoefficient * surfaceGrip,  mu_a = rollFriction*rollFrictionScale,
//                                                               mu_b = sideFriction*sideFrictionScale
// The force vector frictionForce = frictionDirection * force and frictionMagnitude is stored as |force|.
// The cos/sin pair is kept in tangentCos / tangentSin.
void Tire::ComputeFrictionForce()
{
    if (!(CollisionPoint::tangentSpeed > 0.001f) && !(CollisionPoint::spinSpeed > 0.001f)) {
        CollisionPoint::frictionMagnitude = 0.0f;
        CollisionPoint::frictionForce = kVec3Zero;
    } else {
        float rollCos = TireDotInline(CollisionPoint::frictionDirection, rollDirection);
        if (rollCos < 0.0f)
            rollCos = -rollCos;
        if (rollCos >= 1.0f)
            rollCos = 1.0f;
        tangentCos = rollCos;
        float sinA = sqrt(1.0f - rollCos * rollCos);
        tangentSin = sinA;   // the side term below reads the member back, not sinA
        float rollTerm = (-rollFriction) * rollFrictionScale * tangentCos * CollisionPoint::frictionCoefficient;
        CollisionPoint::frictionMagnitude = (rollTerm + (-sideFriction) * sideFrictionScale * tangentSin
                                                        * CollisionPoint::frictionCoefficient)
                                     * CollisionPoint::surfaceGrip;
        CollisionPoint::frictionForce = TireScaled(CollisionPoint::frictionDirection, CollisionPoint::frictionMagnitude);
        if (CollisionPoint::frictionMagnitude < 0.0f)
            CollisionPoint::frictionMagnitude = -CollisionPoint::frictionMagnitude;
    }
}

// The normalised cross product a x b, or *fallback when the cross product is
// exactly zero. It does not read the tire.
//! codegen: the av reference, n assigned late, the nx copy -> TIRE.md#normalizedcross
CollisionVec3* Tire::NormalizedCross(CollisionVec3* out, const CollisionVec3* a, const CollisionVec3* b,
                                 const CollisionVec3* fallback)
{
    const CollisionVec3& av = *a;
    CollisionVec3 c;
    c.x = (av.y * b->z) - a->z * b->y;
    c.y = (a->z * b->x) - a->x * b->z;
    c.z = (a->x * b->y) - a->y * b->x;
    CollisionVec3 n;
    n = c;
    if (n.x == 0.0f && n.y == 0.0f && n.z == 0.0f) {
        n = *fallback;
    } else {
        float lenSq = TireDotInline(n, n);
        if (lenSq == 0.0f) {
            n = kVec3Zero;
        } else {
            float inv = FastInvSqrt(lenSq);
            float nx = n.x;
            n.x = nx * inv;
            n.y *= inv;
            n.z *= inv;
        }
    }
    *out = n;
    return out;
}
