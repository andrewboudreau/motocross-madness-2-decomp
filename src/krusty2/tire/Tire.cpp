// Tire.cpp -- Tire (CollisionObject + MovingPart + CollisionPoint), see Tire.h.
#include "Tire.h"
#include "broadphase/Terrain.h"
#include "../../reconstructed/Suspension.h"
#include "core/SoultreeObject.h"
#include "math/Vec3.h"
#include "vehicle/VehicleCore.h"
#include <float.h>
#include <math.h>

#define TIRE_PI 3.14159265358979f

// The four Math3D vector constants of this unit (.CRT$XCU 319-322, initialisers
// 0x00515740..0x0051587b): 0x0068a3d0, 0x0068a3e0, 0x0068a3f0 and 0x0068a3c0.
// The constructor, UpdateSuspensionProbe and CollisionPoint slot 1 read them.
// CollisionVec3's (x, y, z) constructor is out of line, so the values go through
// an inline helper; it gives the same initialiser code as Math3D.h's.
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

// Callback stored in CollisionObject::onHitCallback by slot 8 (0x00512e30).  self is the
// tire's own CollisionObject (ownerObject = owner, the Tire), other is the object that was hit.
static void TireCollisionCallback(CollisionObject* self, CollisionObject* other)
{
    Tire* tire = (Tire*)self->ownerObject;
    int tag = other->ownerType;
    if (tag == 0x64) {
        // the other bike's owner (ownerType 100 is KrustyBike's tag); slot 51 (+0xcc)
        if (((Vehicle*)other->ownerObject)->IsSpawnProtected())
            return;
    } else if (tag == 0x65)
        return;
    tire->HandleContact(1, tag, other);
}

// The only layout facts known about the other object's owner (tier 3): three Vec3 members.
struct TireContactOwner {
    char pad0[0x40];
    CollisionVec3 carPathVelocity;
    char pad1[0x64 - 0x4c];
    CollisionVec3 physicsVelocity;
    char pad2[0x224 - 0x70];
    CollisionVec3 characterVelocity;
};

// 0x00512e80.  Records a contact vector taken from the other object's owner:
// hasContactObjectVelocity and contactObjectVelocity.  The owner's tag picks the velocity
// (0x64/0x68 physics body +0x64, 0x2711 CollisionCharacter +0x224, 0x69 car +0x40).
void Tire::HandleContact(int unused, int tag, CollisionObject* other)
{
    // Each case copies its own vector (VC6 merges the three copies into one tail and keeps
    // the source in edx); selecting a source pointer first gives a different register plan.
    switch (tag) {
    case 0x64:
    case 0x68:
        contactObjectVelocity = ((TireContactOwner*)other->ownerObject)->physicsVelocity;
        break;
    case 0x2711:
        contactObjectVelocity = ((TireContactOwner*)other->ownerObject)->characterVelocity;
        break;
    case 0x69:
        contactObjectVelocity = ((TireContactOwner*)other->ownerObject)->carPathVelocity;
        break;
    case 0x65:
        hasContactObjectVelocity = 0;
        return;
    default:
        hasContactObjectVelocity = 0;
        return;
    }
    hasContactObjectVelocity = 1;
}

// ---------------------------------------------------------------------------------------
// Constructor 0x00512f10.  CollisionObject(1), MovingPart, then CollisionPoint whose constructor
// is inlined here (it is only declared in CollisionPoint.h).  Same body as the one in
// CollisionPoint.cpp but with this translation unit's zero/unit vector globals (tier 2:
// the stores read 0x0068a3d0 / 0x0068a3f0, not the collision globals).
inline CollisionPoint::CollisionPoint(float force, int owner)
{
    normalForce = force;
    surfaceOwner = owner;
    localPosition = kVec3Zero;
    ownerNode = 0;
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

Tire::Tire(void* name, int root, float rollFriction_, float sideFriction_, int field_0x298_,
           int steer, float slipThreshold_, float rollFrictionScale_, float sideFrictionScale_,
           float driveStrength_, float driveTorqueScale_, float levelRiseRate_, float levelFallRate_,
           float blendWeight_, int track)
    : CollisionObject(1), MovingPart((const char*)name, (SoultreeObject*)root, steer), CollisionPoint(sideFriction_, track)
{
    Vec3 boundsCenter;
    Vec3 halfExtent;
    MovingPart::node->GetLocalBounds(&boundsCenter, &halfExtent);
    wheelRadius = halfExtent.y;
    invWheelRadius = 1.0f / halfExtent.y;
    rollAngle = 0.0f;
    MovingPart::node->GetPositionIn(0, (Vec3*)&wheelCenter);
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
    engine = 0;
    rotatingShock = 0;
    inlineShock = 0;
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

// Inline form of the dot product (the out-of-line dot is TireDot).
static inline float TireDotInline(const CollisionVec3& a, const CollisionVec3& b)
{
    return a.z * b.z + (a.x * b.x + a.y * b.y);
}

// 0x0040ae30 (cdecl, out of line): dot product of two vectors, result in st(0).
float TireDot(const CollisionVec3* a, const CollisionVec3* b);

// Record behind CollisionPoint::surfaceOwner (offset 0xa4 -> per-surface-kind tables).
struct TireSurfaceTables {
    char pad[0x3a0];
    float gripScale[16];       // 0x3a0
    float secondScale[16];     // 0x3e0
};

// Bounds record behind CollisionObject::contactRecord: scale at +0, box pointer at +4 (min[3], max[3]),
// and +8 a normal.
struct TireBox {
    float min[3];
    float max[3];
};

// v * s with all three products computed before the result is stored: retail
// stores the x component before the z product is spilled (0x00515b50, 0x005135f0),
// where the CollisionTypes.h operator* stores x and y after it.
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

// Length from a squared length, as inlined in 0x005135f0 (1.0 is special-cased).
static inline float TireLengthFromSq(float lenSq)
{
    if (lenSq == 1.0f)
        return 1.0f;
    return FastSqrt(lenSq);
}

// v / len through the out-of-line constructor; the reciprocal is taken from the
// loaded length (`fld len; fdivr 1.0`).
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

// v * s through local copies of v.x and v.y: the copies are newer leaves, so VC6
// loads each component first and multiplies by the held s (`fld mem; fmul st(1)`).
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

// a x b as a Math3D Vec3 temporary built by its constructor, each first product grouped
// (UpdateContactPatch: retail's frame slots and copy schedule for both crosses).
static inline Vec3 TireCrossCtor(const CollisionVec3& a, const CollisionVec3& b)
{
    return Vec3((a.y * b.z) - a.z * b.y, (a.z * b.x) - a.x * b.z, (a.x * b.y) - a.y * b.x);
}

// ---------------------------------------------------------------------------------------
// 0x00514550: Tire::UpdateSuspensionProbe (4258 bytes).  Everything here is tier 3.

// Out-of-line 0x00515600 (cdecl, hidden result): a x b.
CollisionVec3 TireCross(const CollisionVec3& a, const CollisionVec3& b);
// d3drm.dll's D3DRMVectorRotate (import thunk 0x0053304c, stdcall: the callee pops its
// arguments): rotates `vector` about `axis` by `theta`. The SDK types are LPD3DVECTOR;
// CollisionVec3 has the same layout.
extern "C" CollisionVec3* __stdcall D3DRMVectorRotate(CollisionVec3* result, const CollisionVec3* vector,
                                                     const CollisionVec3* axis, float theta);
// 0x0042a510 / 0x0042a580 (cdecl): transform a point / a direction by a matrix.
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

struct TireBoundsRef {
    float scale;
    TireBox* box;
    CollisionVec3 normal;
};

// The ground query's surface flags byte (CollisionPoint::surfaceType), as the
// unsigned byte retail writes and indexes the per-surface tables with.
static inline unsigned char* TireSurfaceByte(Tire* tire)
{
    return (unsigned char*)&tire->CollisionPoint::surfaceType;
}

// Scales v to unit length in place (the zero vector when it has none). The
// components are read into locals y, x, z and summed z^2 + (x^2 + y^2): retail
// loads them in that order and squares them from the x87 stack.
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
// vector. The copy is scaled in place and returned once, as retail keeps the result in it.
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

// Componentwise equality, compared in y, x, z order like retail.
static inline int TireSameVec(const CollisionVec3& a, const CollisionVec3& b)
{
    return a.y == b.y && a.x == b.x && a.z == b.z;
}

// TireSameVec against the tire's surface normal; going through the tire pointer keeps the
// member addressed directly off esi instead of through a reference register.
static inline int TireNormalSame(Tire* tire, const CollisionVec3& n)
{
    return tire->CollisionPoint::surfaceNormal.y == n.y && tire->CollisionPoint::surfaceNormal.x == n.x && tire->CollisionPoint::surfaceNormal.z == n.z;
}

// Negates v in place (each component times -1, as retail multiplies).
static inline void TireNegateInPlace(CollisionVec3& v)
{
    v.x = v.x * -1.0f;
    v.y = v.y * -1.0f;
    v.z = v.z * -1.0f;
}

// CollisionCross with the first product of the y and z components parenthesised:
// the extra node places each fsubp between the load and the store of the previous
// component's integer copy, as retail does in ApplyDrive's moment and in the
// suspension probe's crosses.
static inline CollisionVec3 TireCrossGrouped(const CollisionVec3& a, const CollisionVec3& b)
{
    CollisionVec3 r;
    r.x = a.y * b.z - a.z * b.y;
    r.y = (a.z * b.x) - a.x * b.z;
    r.z = (a.x * b.y) - a.y * b.x;
    return r;
}

// TireCrossGrouped with the x component's first product parenthesised too: retail loads
// a's component first in both x products of the lateral axis (the plain form commutes them).
static inline CollisionVec3 TireCrossGroupedXY(const CollisionVec3& a, const CollisionVec3& b)
{
    CollisionVec3 r;
    r.x = (a.y * b.z) - a.z * b.y;
    r.y = (a.z * b.x) - a.x * b.z;
    r.z = (a.x * b.y) - a.y * b.x;
    return r;
}

// z^2-first dot with the last product parenthesised: the extra node holds the integer
// copy of the cross's z into the destination until after the first faddp, as retail does
// for the probe's sign and length tests.
static inline float TireDotGroupedLast(const CollisionVec3& a, const CollisionVec3& b)
{
    return a.z * b.z + (a.x * b.x + (a.y * b.y));
}

// a + b with the z sum parenthesised: the extra node stores z before the y copy, as
// retail does for the first probe position.
static inline CollisionVec3 TireSumGroupedZ(const CollisionVec3& a, const CollisionVec3& b)
{
    CollisionVec3 r;
    r.x = a.x + b.x;
    r.y = a.y + b.y;
    r.z = (a.z + b.z);
    return r;
}

// TireScaledCtor through local copies of v.y and v.z: the constructor's arguments are
// evaluated z, y, x, and the copies make VC6 load z and y first and multiply by the held s
// (`fld mem; fmul st(1)`), with x as `fmul mem`, as retail does for the refined probe.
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

// Slot 8 (base GameObject::slot 8 stores its argument in renderContext and returns this).
// Tier 3 semantics: sets up the collision shape as a half-circle polyline of 8 points in
// the wheel's y/z plane, radius wheelRadius (0x274 is the tire radius: the ctor stores the
// y extent of the wheel node there), running from angle pi/2 to 3*pi/2:
//   angle = i/7 * pi + pi/2,  point = (0, -cos(angle)*r, sin(angle)*r)
// Each element is 24 bytes: a zero vector followed by the point.  The shape is installed
// with CollisionObject 0x00432ab0 (type 2), the owner pointer (ownerObject) is this tire
// and onHitCallback/onHitByCallback get the contact callback and no second callback.
GameObject* Tire::SetRenderContext(void* context)
{
    struct TirePoint {
        Vec3 origin;
        CollisionVec3 rim;
    };
    TirePoint pts[8];

    Configure(context, 1, 1, 1);
    // The zero vector is assigned from a Math3D Vec3 temporary: VC6 keeps its three
    // components in registers across the loop with retail's allocation (x edi, y edx, z ebx).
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
    CollisionObject::onHitByCallback = 0;
    ownerObject = this;
    return this;
}

// CollisionPoint slot 1 override (0x00515b50, compiled with this = the CollisionPoint
// subobject at +0xb8, hence the +0xb8 Tire offsets 0x230.. behind CollisionPoint-relative
// disassembly displacements).  The base implementation (0x0043b240) computes the contact
// force magnitude frictionMagnitude = -friction(normalForce) * surfaceGrip * frictionCoefficient and applies
// it along the tangent frictionDirection.  The tire replaces the single friction coefficient by an
// anisotropic one (tier 3 reading):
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

// 0x005135f0.  Semantics are tier 3.  `this` is the complete Tire; the CollisionPoint
// members are addressed through the subobject (+0xb8).
//   relativePosition = contact position - *center, rotationalVelocity = angularVelocity x relativePosition;
//   normalLeverCross = (n (angularVelocity . n)) x relativePosition with n = the contact normal surfaceNormal.
// When speed > 0.001, `velocity` is rejected from the normal into `tangent` (0x0043b190)
// and renormalised, tangentSpeed = tangent . velocity and the slip vector slipVector =
// tangentSpeed * tangent + normalLeverCross; otherwise (or when that dot is <= 0.001, which
// also zeroes tangentSpeed) slipVector = normalLeverCross.
// frictionDirection is slipVector normalised, spinSpeed its length, and the outputs report
// |frictionDirection . rollDirection| scaled by that length in slipSpeed plus its sign.
// Near miss, 1630 of 1664 bytes (strict, full length). `tangent` is a local so VC6 homes
// it (and the projection) in the dead `angularVelocity` argument slot like retail; `(-c) * x` keeps
// retail's fchs-then-fmul where `-c * x` lets VC6 hoist c * x above the branch. The slip
// vector is scaled through TireScaleCopy (retail's `fld mem; fmul st(1)`) and summed
// and normalised through TireSum/TireScaled (retail's copy-store schedule). Session 16:
// both crosses as Math3D Vec3 constructor temporaries (TireCrossCtor) and the projection
// as a named local give retail's cross frame slots and the rollCos operand order
// (1588 -> 1630); the rotationalVelocity cross needs every first product grouped, the lever
// cross is insensitive to grouping. Left: retail forms the lever's `lea edi` and loads
// its first component during the z product (VC6: after it), and the second TireDot push
// comes before the y product instead of after it.
// The d-path dot is written `ref.z * tangent.z + ref.x * tangent.x + ref.y * tangent.y`:
// VC6 emits a three-term chain in reverse source order with each product's operands
// swapped, which gives retail's `t.y * ref.y`, `t.x * ref.x`, `t.z * ref.z` (1584 -> 1588).
// Before Session 16 (CollisionVec3 crosses), no gain from a products-first cross or
// projection for the lever (1571), a named lever or projection local (1575), a pointer or
// reference alias of the lever member (767), a TireScaleCopy that copies all three
// components or none (1548..1555), the d-path dot through a helper with copied or swapped
// x operands (1575..1582), a named scaled vector or the TireSum operands swapped, or any
// parenthesisation of the six products of either cross (64 forms each through a local
// helper; only the unparenthesised form kept 1588). With the Vec3 crosses, the 64
// groupings, an unnamed or Vec3-view copy and a Vec3 projection stay at 1623..1630.
// Session 20: moving any body statement by one to three lines keeps 1630 at best.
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

void Tire::UpdateSuspensionProbe(Terrain* terrain, const CollisionVec3* position, float pitch,
                                 float sinRoll, float yaw, const CollisionVec3* forward,
                                 const CollisionVec3* up, TireNode* node)
{
    CollisionVec3& origin = wheelCenter;                 // wheel centre in world space

    MovingPart::node->GetPositionIn(0, (Vec3*)&origin);
    this->CollisionPoint::surfacePosition = origin;
    terrain->QueryGround(reinterpret_cast<TerrainVec3*>(&this->CollisionPoint::surfacePosition),
                         reinterpret_cast<TerrainVec3*>(&this->CollisionPoint::surfaceNormal), 0,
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
        if (up == 0) {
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
    terrain->QueryGround(reinterpret_cast<TerrainVec3*>(&this->CollisionPoint::surfacePosition),
                         reinterpret_cast<TerrainVec3*>(&n1), 0, TireSurfaceByte(this));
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
    terrain->QueryGround(reinterpret_cast<TerrainVec3*>(&pt), reinterpret_cast<TerrainVec3*>(&n2), 0, &kind);
    CollisionVec3 probeRoll = TireNormalizeOr(TireCross(n2, sideAxis), wheelForwardAxis);
    CollisionVec3 probeLateral = TireCrossGrouped(probeRoll, sideAxis);
    CollisionVec3 lateral2 = probeLateral;
    if (probeLateral.z * n2.z + (probeLateral.y * n2.y + (probeLateral.x * n2.x)) > 0.0f) {
        // retail reads x from probeLateral and negates y and z in lateral2 (an in-place negate
        // helper gives the same reads but computes the scaled x argument early)
        lateral2.x = probeLateral.x * -1.0f;
        lateral2.y = lateral2.y * -1.0f;
        lateral2.z = lateral2.z * -1.0f;
    }

    CollisionVec3 scaled = TireScaledCtorCopyYZ(lateral2, wheelRadius);
    CollisionVec3 rimPoint = CollisionVec3(scaled.x + origin.x, scaled.y + origin.y, scaled.z + origin.z);
    pt = rimPoint;
    CollisionVec3 n3;
    terrain->QueryGround(reinterpret_cast<TerrainVec3*>(&pt), reinterpret_cast<TerrainVec3*>(&n3), 0, &kind);
    // delta is assigned inside the score expression: retail keeps it with `fst` and the
    // score on the x87 stack for the penetration store.  The score is a statement before the
    // test, which compares it with `fcom` as retail does (assigned inside the test, VC6
    // copies it with `fld st(0)` and compares with `fcomp`).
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
    CollisionVec3 rolled;   // function scope: retail gives it its own slot (frame 0xc0)
    TireBuildFrame(&frame, &origin, &wheelForwardAxis, &lateral, 1, 1);
    SetTransform((const Matrix4*)&frame);   // CollisionObject 0x00435830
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

// 0x00513560
void Tire::SetRollDistance(float distance)
{
    rollAngle = distance * invWheelRadius;
    if (_finite(rollAngle))
        MovingPart::node->RotateAbout(1.0f, 0.0f, 0.0f, rollAngle);
}

// 0x005135b0
void Tire::ApplyRollAngle()
{
    if (_finite(rollAngle))
        MovingPart::node->RotateAbout(1.0f, 0.0f, 0.0f, rollAngle);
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

static inline CollisionVec3 TireTimes(float s, const CollisionVec3& v)
{
    CollisionVec3 r;
    r.x = s * v.x;
    r.y = s * v.y;
    r.z = s * v.z;
    return r;
}

static inline CollisionVec3 TireNegate(const CollisionVec3& v)
{
    CollisionVec3 r;
    r.x = -v.x;
    r.y = -v.y;
    r.z = -v.z;
    return r;
}

// Scales v by numerator / denominator for ApplyDrive.  The x product uses the
// quotient expression and y and z multiply copies of their components by a named
// quotient: VC6 then keeps the fresh quotient for x (`fld st(0); fmul mem`) and
// loads y and z first (`fld mem; fmul st(1)`), as retail does.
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

// In-place component sum through references: the rotating shock path of 0x00513c70
// adds the attachment's offset to the contact's world position with it.
static inline void TireAddIn(CollisionVec3& w, const CollisionVec3& d)
{
    w.x += d.x;
    w.y += d.y;
    w.z += d.z;
}

// 0x005143d0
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

// 0x00513f90: exact. Retail keeps `boost` in the dead argument slot. With a
// single `&&` condition boost has one IR store fewer than `minimum` and loses the
// slot; the nested if (outer test on savedForwardY, inner test on the product, a
// `boost = 1.0f` store in each else) gives boost four references like minimum,
// the tie goes to the earlier last reference, and VC6 tail-merges the duplicate
// stores, so only the frame moves.
void Tire::UpdateDriveShare(TireVehicle* vehicle)
{
    if (!engine)
        return;
    if (slipSpeed < slipThreshold && !vehicle->crashState) {
        float boost;
        if (vehicle->savedForwardY > 0.0f) {
            if (vehicle->savedCosPitch * 1.25f > 1.0f)
                boost = vehicle->savedCosPitch * 1.25f;
            else
                boost = 1.0f;
        } else {
            boost = 1.0f;
        }
        float grip = vehicle->GetDriveShareScale(this);
        float excess = driveMagnitude * vehicle->invMass - TireLength(vehicle->acceleration);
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

// 0x00514170 (strict exact): clamping as `*speed < amount` gives retail's `fcom`,
// and scaling the cross product component-wise through a local copy of +0x1d8
// gives its moment. TireRatioTimes gives the scaled push's x87 operand order.
// The scaled push is a named local copied into `push` after `*speed -= amount`,
// which schedules the push.y copy after the speed store (assigned straight to
// `push` VC6 copies y right after its product), and TireCrossGrouped places the
// cross product's fsubp/mov pairs.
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

// 0x00513c70 (797 bytes, strict exact): runs the attached shock against the
// contact. The inline (+0x2b0) and rotating (+0x2ac) shocks are solved with
// the same follow-up, written out twice as retail keeps two copies; the solve's
// load and active flag become the contact's penetration and inContact. The
// outputs live in the dead `dt` and `velocity` argument slots, as in retail.
// Each attachment clears shockExtending and inContact on its own failure path
// (VC6 merges the two tails into retail's single block); with the clears
// written once after the if/else chain VC6 has too few zero stores to keep
// retail's zero register (ebx) across the solve call and compiles every null
// test as `test` (96 of 805 bytes). The surface position is summed through
// TireSum (sums into float locals, then stored), which stages z in the dead y
// slot like retail (769 -> 793). The inline path adds the attachment offset
// component-wise in the body (attachment x loaded first, as retail); the
// rotating path adds it through TireAddIn, after which the contact's x loads
// first like retail (793 -> 797). Written in the body (`+=`, `w = w + d`,
// `w = d + w`, the hinge local, a reference or copy of stepDisplacement, a reference
// to worldPosition) the attachment's x loads first; TireAddIn in the inline
// path as well costs 8 differing lines.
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

// 0x00515660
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

// Normalised copy of v (returned unchanged when |v|^2 is exactly 1); retail's y-axis path
// (inline dot, out-of-line constructor).
static inline CollisionVec3 TireNormalizeY(const CollisionVec3& v)
{
    float lenSq = TireDotInline(v, v);
    if (lenSq == 1.0f)
        return v;
    float invLen = FastInvSqrt(lenSq);
    return CollisionVec3(v.x * invLen, v.y * invLen, v.z * invLen);
}

// Normalised copy of v (returned unchanged when |v|^2 is exactly 1); retail's z-axis path.
static inline CollisionVec3 TireNormalizeZ(const CollisionVec3& v)
{
    float lenSq = TireDot(&v, &v);
    if (lenSq == 1.0f)
        return v;
    return v * FastInvSqrt(lenSq);
}

// 0x00515880 (cdecl, 703 bytes; single caller 0x00515376 inside 0x00514550).  Tier 3 name.
// Builds a rotation frame (row-vector convention, translation in row 3) from two axes:
//   row 2 = yAxis, row 3 = zAxis, row 1 = yAxis x zAxis, row 4 = pos, last column 0,0,0,1.
// Both axes are normalised (skipped when |v|^2 is exactly 1).  When `orthogonalize` is set
// the vectors are first made perpendicular using c = y x z:
//   keepZ != 0 : y = z x c  (z is kept)      keepZ == 0 : z = c x y  (y is kept).
// y's components are read into scalars before the cross c = y x z: their leaves are then
// older than z's, and every c product loads its z operand first as retail does
// (VC6_OPERAND_ORDER.md section 1). Without the copies the two y.z products load y.z
// first (699/703); a dead read of y.z alone before c also gives 703, so it is the age of
// the y leaves that matters (strong inference: the Vec3 arguments seem to be generated
// right to left, which creates y.z after z.x and z.y).
void TireBuildFrame(CollisionMatrix4* out, const CollisionVec3* pos, const CollisionVec3* zAxis,
                           const CollisionVec3* yAxis, int orthogonalize, int keepZ)
{
    CollisionVec3 z = *zAxis;
    CollisionVec3 y = *yAxis;

    if (orthogonalize) {
        // c = y x z as a Math3D Vec3 temporary; the first product is grouped: retail tests
        // keepZ after the second product.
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

// 0x00515c90 (exact, 292 bytes): the normalised cross product a x b; the
// fallback when it is exactly zero (this is unused). Source shapes that give
// retail's leaf ages (docs/VC6_OPERAND_ORDER.md section 1.2): the reference
// `av` for a.y in the first product puts the y and z products' b components
// first; assigning n after its declaration instead of initialising it gives
// retail's esi/ecx/edx result registers; testing n's components for zero
// makes y and z older than the FastInvSqrt result, so their scales load the
// scalar first and the last one consumes it. The x scale reads its component
// through a local stored after the call (`nx`), a leaf newer than the scalar,
// so it loads the component first (`fld c.x; fmul st(1)`) like retail; every
// spelling of `n.x * inv`, inline float helpers by value or reference and
// helper-based zero tests kept `fld st(0); fmul c.x` (287).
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
