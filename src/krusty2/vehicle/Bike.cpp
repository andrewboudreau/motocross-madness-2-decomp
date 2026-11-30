// Bike.cpp: reconstruction of the motorcycle physics layer (see Bike.h).
#include "../../reconstructed/TrackGameGlobal.h"
#include <float.h>
#include <math.h>
#include <string.h>
#include "vehicle/Bike.h"
#include "collision/CollisionObject.h"
#include "soultree/SoultreePhysicsObject.h"
#include "collision/CollisionPoint.h"
#include "tire/Tire.h"
#include "broadphase/Terrain.h"
#include "../../reconstructed/Wrecker.h"
#include "../../reconstructed/TrackGame.h"
#include "../../reconstructed/Suspension.h"
#include "../../reconstructed/ParticleEmitters.h"
#include "../../reconstructed/LightEmitter.h"
#include "../../reconstructed/CarProcedural.h"
#include "motion/CollisionCharacter.h"
#include "math/FloatToIntFistp.h"
#include "../../reconstructed/GearRatios.h"

// Out-of-line call views for IntegrateSteerTorque (see math/Math3D.h): the Vec3 constructor
// 0x00404e60 and operator*= 0x0040ae00 (Bike.cpp's own COMDAT copy) are called at the
// marked sites.
struct BikeVec3Call : Vec3 {
    BikeVec3Call(float x_, float y_, float z_);
};

// Complete 0x00404e60 constructor behavior for this provisional call view.
BikeVec3Call::BikeVec3Call(float x_, float y_, float z_)
{
    x = x_;
    y = y_;
    z = z_;
}

// ---- slot 38: collision-response dispatch (tier 3 names) ----
// Bike's version of Vehicle slot 38 (0x005268d0).  `eventKind` is the collision kind, `event`
// the event record whose +0x60 member is the other party.  The kind selects what the other party looks
// like (another vehicle, a static body, a terrain node) and how the contact is described; the
// tail then hands the contact to the impulse solver (slot 4 with a body, slot 3 without) and
// optionally notifies via slot 100.  Kind 0x67 and unknown kinds return immediately.
struct BikeContactSet {         // collisionObject: CollisionObject +0xa0 hitPoint, +0xac hitNormal
    char pad_0x00[0xA0];
    Vec3 hitPoint;              // +0xa0 contact point
    Vec3 hitNormal;             // +0xac contact normal
};
struct BikeCollisionEvent {
    char pad_0x00[0x60];
    Vehicle* otherBody;         // +0x60 other party
};
// Polymorphic body reached through the other party's +0xc4 (kind 0x3ea); slot 43 (+0xac)
// returns a velocity vector.  The placeholder slots only exist to number it.
struct BikeBodyObj {
    virtual void S0(); virtual void S1(); virtual void S2(); virtual void S3();
    virtual void S4(); virtual void S5(); virtual void S6(); virtual void S7();
    virtual void S8(); virtual void S9(); virtual void S10(); virtual void S11();
    virtual void S12(); virtual void S13(); virtual void S14(); virtual void S15();
    virtual void S16(); virtual void S17(); virtual void S18(); virtual void S19();
    virtual void S20(); virtual void S21(); virtual void S22(); virtual void S23();
    virtual void S24(); virtual void S25(); virtual void S26(); virtual void S27();
    virtual void S28(); virtual void S29(); virtual void S30(); virtual void S31();
    virtual void S32(); virtual void S33(); virtual void S34(); virtual void S35();
    virtual void S36(); virtual void S37(); virtual void S38(); virtual void S39();
    virtual void S40(); virtual void S41(); virtual void S42();
    virtual Vec3* GetWorldAngularVelocity(Vec3* out);
    char pad_0x004[0x150];
    Vec3 currentPoint;          // +0x154
    char pad_0x160[0x0c];
    Vec3 angularVelocity;       // +0x16c, slot 38's otherAngVel
    float mass;                 // +0x178 PhysicsBody mass
    float invMass;              // +0x17c
    char pad_0x180[0x50];
    float invInertiaXX;         // +0x1d0: the inverse inertia diagonal, 0x14 apart
    char pad_0x1d4[0x10];
    float invInertiaYY;         // +0x1e4
    char pad_0x1e8[0x10];
    float invInertiaZZ;         // +0x1f8
    char pad_0x1fc[0x2c];
    Vec3 localCenter;           // +0x228, mapped through node for the contact arm
    SoultreeObject* node;       // +0x234
    char pad_0x238[4];
    Vec3 previousPoint;         // +0x23c
};
struct BikeKindInfo {           // reached through the other party's +0x5c
    char pad_0x00[0x24];
    float fraction;             // +0x24 CollisionSweepQuery fraction (the contact record)
};
struct BikeKindParty {          // other party of kind 0x3ea
    char pad_0x00[0x5c];
    BikeKindInfo* kind;         // +0x5c
    char pad_0x60[0x64];
    BikeBodyObj* body;          // +0xc4
};

void Bike::ApplyCollisionEvent(int notify, int eventKind, void* event)
{
    float impulse;              // slot 3/4 impulse result, forwarded to slot 100
    Vec3 angScale;              // per-axis angular response scale (1,1,1 for static parties)
    Vec3 otherWorldAngVel;      // other party's world angular velocity
    Vec3 otherInvInertia;       // other party's inverse inertia diagonal (+0xe4, or +0xf0 when crashed)
    Vec3 otherArm;              // contact point relative to the other party
    Vec3 arm;                   // contact point relative to our centre of mass
    Vec3 blend;                 // kind 0x3ea: other point interpolated by its kind info
    Vec3 tmp;
    float otherInvMass;         // other party's invMass (0 for static parties)
    int hasBody = 0;
    int notifyOther = 0;
    float impulseScale = 1.0f;  // angle-based response scale (kind 100)
    Vehicle* other = 0;
    int otherNode;              // other party's scene node, passed as an int
    Vec3* otherVel;             // provisional: left uninitialised as retail reads it (no-body join reloads it)
    Vec3* otherAngVel;          // other party's body-frame angular velocity, or 0
    Vec3 staticArm;             // kind 0x3e8 arm; at function scope it keeps its own slot (frame 0xac)

    switch (eventKind) {
    case 100: {
        notifyOther = 1;
        other = ((BikeCollisionEvent*)event)->otherBody;
        otherInvMass = other->invMass;
        otherWorldAngVel = other->worldAngularVelocity;
        otherInvInertia = other->crashState ? other->shapeInvInertia : other->invInertia;
        hasBody = 1;
        otherVel = &other->velocity;
        otherNode = (int)other->modelNode;
        otherArm = ((BikeContactSet*)collisionObject)->hitPoint - other->position;
        otherAngVel = &other->angularVelocity;
        if (other->position.y - position.y > 1.5f)
            linkedVehicle = other;
        else if (position.y - other->position.y > 1.5f)
            ((Bike*)other)->linkedVehicle = this;
        {
            float ang = (float)atan2(((BikeContactSet*)collisionObject)->hitPoint.x - position.x,
                                     ((BikeContactSet*)collisionObject)->hitPoint.z - position.z) - savedYaw;
            if (ang < 0.0)
                ang = -ang;
            if (ang > 3.1415927f)
                ang -= 6.2831853f;
            if (ang > 2.62f)
                impulseScale = 0.2f;
            else if (ang > 2.09f)
                impulseScale = 0.6f;
            else if (ang > 0.5236f)
                impulseScale = 0.8f;
            else
                impulseScale = 1.0f;
        }
        if (particleManager && (particleManager->isEnabled)) {
            sparkEmitter->SetPosition(
                reinterpret_cast<const ParticleVec3&>(((BikeContactSet*)collisionObject)->hitPoint));
            sparkEmitter->launchVelocity = ParticleVec3(0.0f, 12.0f, 0.0f);
            sparkEmitter->burstPending = 1;
        }
        break;
    }
    case 0x68:
        other = ((BikeCollisionEvent*)event)->otherBody;
        hasBody = 1;
        otherInvMass = other->invMass;
        otherNode = (int)other->sceneNode;
        otherVel = &other->velocity;
        otherArm = ((BikeContactSet*)collisionObject)->hitPoint - other->centerOfMass;
        otherWorldAngVel = other->worldAngularVelocity;
        otherAngVel = &other->angularVelocity;
        otherInvInertia = other->invInertia;
        break;
    case 0x65:
        break;
    case 0:
    case 1:
    case 0x66:
    case 0x6a:
        angScale = Vec3(1.0f, 1.0f, 1.0f);
        hasBody = 0;
        if (particleManager && (particleManager->isEnabled)) {
            sparkEmitter->SetPosition(
                reinterpret_cast<const ParticleVec3&>(((BikeContactSet*)collisionObject)->hitPoint));
            sparkEmitter->launchVelocity = ParticleVec3(0.0f, 12.0f, 0.0f);
            sparkEmitter->burstPending = 1;
        }
        break;
    case 0x69: {
        CarProcedural* car = (CarProcedural*)((BikeCollisionEvent*)event)->otherBody;
        otherNode = (int)car->carModel;
        otherWorldAngVel = kVec3Zero; otherInvInertia = kVec3Zero; otherArm = kVec3Zero;
        angScale = Vec3(1.0f, 1.0f, 1.0f);
        otherInvMass = 0.0f;
        otherVel = (Vec3*)&car->pathVelocity;
        otherAngVel = 0;
        hasBody = 1;
        break;
    }
    case 0x3e8: {
        staticArm = ((BikeContactSet*)collisionObject)->hitPoint - centerOfMass;
        ApplyStaticContactImpulse(&((BikeContactSet*)collisionObject)->hitNormal, &velocity, &staticArm,
                            &angScale, 0x3e8, 0, &impulse);
        return;
    }
    case 0x3e9:
        angScale = Vec3(1.0f, 1.0f, 1.0f);
        hasBody = 0;
        break;
    case 0x3ea: {
        BikeKindParty* other = (BikeKindParty*)((BikeCollisionEvent*)event)->otherBody;
        BikeKindInfo* kind = other->kind;
        otherWorldAngVel = *other->body->GetWorldAngularVelocity(&tmp);
        otherVel = &blend;
        otherAngVel = &other->body->angularVelocity;
        // other point: interpolate body->previousPoint toward body->currentPoint by kind->fraction; retail
        // adds a struct copy of previousPoint (int moves into the low temporaries) as a named copy does
        {
            Vec3 prev = other->body->previousPoint;
            blend = (other->body->currentPoint - prev) * kind->fraction + prev;
        }
        otherInvMass = other->body->invMass;
        otherInvInertia.x = other->body->invInertiaXX;
        otherInvInertia.y = other->body->invInertiaYY;
        otherInvInertia.z = other->body->invInertiaZZ;
        Vec3 wp = other->body->node->LocalToWorldPoint(other->body->localCenter);
        hasBody = 1;
        otherArm = ((BikeContactSet*)collisionObject)->hitPoint - wp;
        otherNode = (int)other->body->node;
        break;
    }
    case 0x2711: {
        CollisionCharacter* character = (CollisionCharacter*)((BikeCollisionEvent*)event)->otherBody;
        otherNode = (int)character->modelNode;
        otherWorldAngVel = kVec3Zero; otherInvInertia = kVec3Zero; otherArm = kVec3Zero;
        angScale = Vec3(1.0f, 1.0f, 1.0f);
        otherInvMass = 0.0f;
        otherVel = &character->nodeVelocity;
        otherAngVel = 0;
        hasBody = 1;
        break;
    }
    default:
        return;
    }

    arm = ((BikeContactSet*)collisionObject)->hitPoint - centerOfMass;
    if (hasBody) {
        // retail stores otherVel first and overwrites it with an immediate 0; with the
        // uninitialised otherVel this keeps the entry zero in ebx as retail does
        int otherVelOrNull = (int)otherVel;
        if (eventKind == 0x2711 || eventKind == 0x69 || eventKind == 0x3ea)
            otherVelOrNull = 0;
        ApplyBodyContactImpulse(&((BikeContactSet*)collisionObject)->hitNormal, &velocity, &worldAngularVelocity,
                            &arm, eventKind, otherInvMass, otherNode, otherVel, &otherWorldAngVel,
                            &otherArm, &otherInvInertia, otherAngVel, otherVelOrNull, &impulse,
                            impulseScale);
        if (other) {
            other->asleep = 0;
            float len2 = otherVel->z * otherVel->z + (otherVel->x * otherVel->x + otherVel->y * otherVel->y);
            other->linearSpeed = (len2 == 1.0f) ? 1.0f : (float)sqrt(len2);
            other->worldAngularVelocity = other->sceneNode->LocalToWorldDirection(*otherAngVel);
        }
    } else {
        // retail crosses a copy of the angular velocity and passes the sum through the
        // same stack slot, so both reuse the function-scope tmp (frame 0xac)
        tmp = worldAngularVelocity;
        scratchVector = CrossProduct(tmp, arm);
        tmp = velocity + scratchVector;
        ApplyStaticContactImpulse(&((BikeContactSet*)collisionObject)->hitNormal, &tmp, &arm, &angScale,
                            eventKind, 0, &impulse);
        if (prevSpeed < 0.001f && linearSpeed < 0.1f) {
            velocity = kVec3Zero;
            angularVelocity.y = 0.0f;
            linearSpeed = 0.0f;
        }
        impulse = 0.0f;
    }
    if (notify)
        UpdateCrashState(fixedStepTime, hasBody, impulse);
    if (notifyOther && other->CanCrash())
        ((Bike*)other)->UpdateCrashState(((Bike*)other)->fixedStepTime, 1, impulse);
}

// ---- the loader (0x004079c0) --------------------------------------------------------------
// The loader uses the shared CollisionPoint allocation helper. Its final
// argument retains the 32-bit track/surface-owner address.
void BikeCollisionCallback(CollisionObject* self, CollisionObject* other);

// ---- collision callbacks (0x00405cd0, 0x00405d70) -------------------------------------
// The bike's version of SoulTreePhysics.cpp's pair: 0x004079c0 stores them at the collision
// object's +0x88 / +0x8c (0x004092c0, 0x004092d0).  The other object's type tag is recorded
// and forwarded to slot 38; slot 38's first argument is slot 52's answer unless the tag is
// 0x3e8.  Tags 0x64/0x65 (and 0x68 for the second) are filtered as below (tier 1 data flow).
void BikeCollisionCallback(CollisionObject* self, CollisionObject* other)
{
    Vehicle* vehicle = (Vehicle*)self->ownerObject;
    int kind = other->ownerType;
    vehicle->lastCollisionType = kind;
    if (!vehicle->IsSpawnProtected() || kind == 0x66 || kind == 0x3e9 || kind == 0x6a) {
        if (kind == 0x64) {
            if (((Vehicle*)other->ownerObject)->IsSpawnProtected())
                return;
        } else if (kind == 0x65) {
            return;
        }
        vehicle->ApplyCollisionEvent(vehicle->CanCrash() && kind != 0x3e8 ? 1 : 0, kind, other);
    }
}

void BikeStaticCollisionCallback(CollisionObject* self, CollisionObject* other);

void BikeStaticCollisionCallback(CollisionObject* self, CollisionObject* other)
{
    Vehicle* vehicle = (Vehicle*)self->ownerObject;
    int kind = other->ownerType;
    if (!vehicle->IsSpawnProtected() && kind != 0x64 && kind != 0x65 && kind != 0x68)
        BikeCollisionCallback(self, other);
}

// Callers pass operator temporaries (a - b, (a + b) * 0.5f): only then are the vector's
// components newer than the scale factor, so every scaling loads the component first.
static inline Vec3 BikeNormalized(const Vec3& v)
{
    float lenSq = v.y * v.y + v.x * v.x;
    lenSq += v.z * v.z;
    if (lenSq == 1.0f)
        return v;
    float invLen = FastInvSqrt(lenSq);
    return v * invLen;
}

// *v scaled to unit length in place (the zero vector when it has none).  Slot 72 needs it as
// an inline helper: the cross product that follows loads *out's components as fresh leaves
// (retail's operand order, docs/VC6_OPERAND_ORDER.md) only when the normalisation went
// through the helper's own pointer.
static inline void BikeNormalizeInPlace(Vec3* v)
{
    float lenSq = v->y * v->y + v->x * v->x;
    lenSq += v->z * v->z;
    if (lenSq == 0.0f) {
        *v = kVec3Zero;
    } else {
        float invLen = FastInvSqrt(lenSq);
        v->x *= invLen;
        v->y *= invLen;
        v->z *= invLen;
    }
}

void Bike::ComputeGroundNormalAndTurn(Vec3* out, VehicleWheel*)
{
    if (crashState)
        return;
    Tire* front = frontWheel;
    if (!(front->inContact || (rearWheel->inContact && front->penetration > -0.2f) || frontWheelLifted)) {
        *out = (const Vec3&)rearWheel->surfaceNormal;
    } else {
        *out = (const Vec3&)front->surfaceNormal;
        Tire* rear = rearWheel;
        float weight = frontWheel->surfaceGrip;
        if (rear->penetration > -0.2f) {
            out->x += rear->surfaceNormal.x;
            out->y += rear->surfaceNormal.y;
            out->z += rear->surfaceNormal.z;
            weight += rearWheel->surfaceGrip;
            BikeNormalizeInPlace(out);
            weight *= 0.5f;
            const Vec3& rollDir = (const Vec3&)frontWheel->rollDirection;
            Vec3 cross = CrossProduct(rollDir, *out);
            Vec3 perp = BikeNormalized(cross);
            float scale;
            if (frontWheelLifted) {
                float pitchTerm = savedCosPitch * 0.35f;
                pitchTerm = (0.001f > pitchTerm) ? 0.001f : pitchTerm;
                scale = 1.0f / pitchTerm;
            } else {
                scale = 1.0f;
            }
            float clampedWeight = (weight < 1.0f) ? weight : 1.0f;
            turnAngle = DeflectVelocity((Vec3*)&frontWheel->sideAxis, &perp, clampedWeight, scale);
            turnRate = turnAngle * invStepTime;
            return;
        }
    }
    turnAngle = 0.0f;
    turnRate = 0.0f;
}

#include "../../reconstructed/VectorScaleAssign.h"

float Bike::GetTurnRadius(const Vec3* point, const Vec3* dir)
{
    float radius = Vehicle::GetTurnRadius(point, dir);
    float alignment = point->y * dir->y + point->x * dir->x;
    alignment += point->z * dir->z;
    return radius * alignment;
}

static inline float BikeMin(float a, float b) { return a < b ? a : b; }

static inline float BikeDot(const Vec3* a, const Vec3* b)
{
    float d = a->y * b->y + a->x * b->x;
    d += a->z * b->z;
    return d;
}

// ---------------------------------------------------------------------------
// Second pass: larger dynamics functions (all provisional, tier 3 semantics).
// ---------------------------------------------------------------------------

// Length of a vector from its squared length; FastInvSqrt is 1/sqrt.
static inline float BikeLength(float lenSq)
{
    if (lenSq == 0.0f)
        return 0.0f;
    if (lenSq == 1.0f)
        return 1.0f;
    return 1.0f / FastInvSqrt(lenSq);
}

// Slot 7: distributes an applied force/direction over the tyre contacts.
// Mode pointsTouching: weights the active contact elements by distance.
// Otherwise splits the force between front and rear wheel.
// 0x004060c0 PARTIAL (1677/1678, one SIB order; docs/NEAR_MISS_INDEX.md).  Session 17:
// BikeContactDistance for one or both wheel distances (3/5) and BikeWheelDistance in the
// contact loop (55/79) are worse.
// Round 15, all 1677 unless noted: i, active or total cleared early (function top or after
// contactTotal, 12 combinations); `active = 0` before `total = 0.0f` 1676; `last`
// initialised 71-184; an inline element accessor over (list, i), (i, list), (this, i),
// (i, this) or a byte offset, in the first, the second or both loops; a list local in
// the second loop.
static inline void BikeSteerToward(VehicleSmoother* p, float target, float dt)
{
    float step = BikeMin(dt, p->timeConstant);
    float fraction = step / p->timeConstant;
    p->blendFactor = fraction;
    p->smoothedValue = (target - p->smoothedValue) * fraction + p->smoothedValue;
}
static inline float BikeWheelDistance(const Vec3& a, const Vec3& b)
{
    Vec3 d(a.x - b.x, a.y - b.y, a.z - b.z);
    return BikeLength(BikeDot(&d, &d));
}
static inline float BikeContactDistance(const Vec3& a, const Vec3& b)
{
    float dx = a.x - b.x;
    float dy = a.y - b.y;
    float dz = a.z - b.z;
    return BikeLength((dy * dy + dx * dx) + dz * dz);
}

void Bike::DistributeContactForce(const Vec3* force)
{
    float total;
    float dist[128];
    int i;
    int active;

    contactTotal = touchingPointCount + wheelsInContact;
    if (pointsTouching) {
        total = 0.0f;
        active = 0;
        int last;
        for (i = 0; i < collisionPointCount; i++) {
            VehicleContact* contact = ((VehicleContact**)collisionPoints)[i];
            if (contact->contactActive) {
                dist[i] = BikeContactDistance(centerOfMass, contact->contactPosition);
                total += dist[i];
                active++;
                last = i;
            } else {
                contact->blendWeight = 0.0f;
                contact->appliedShare = kVec3Zero;
            }
        }
        if (active == 1) {
            ((VehicleContact**)collisionPoints)[last]->blendWeight = 1.0f;
            ((VehicleContact**)collisionPoints)[last]->appliedShare = *force;
            return;
        }
        for (i = 0; active > 0; i++) {
            VehicleContact* contact = ((VehicleContact**)collisionPoints)[i];
            if (contact->contactActive) {
                float weight = 1.0f - dist[i] / total;
                contact->blendWeight = weight;
                contact->appliedShare = *force * weight;
                active--;
            }
        }
        return;
    }
    if (motionActive) {
        BikeSteerToward(steerAxis, 0.5f, stepTime);
        rearWheel->blendWeight = rearWheel->restLoadWeight;
        (Vec3&)rearWheel->appliedShare = *force * rearWheel->blendWeight;
        frontWheel->blendWeight = frontWheel->restLoadWeight;
        (Vec3&)frontWheel->appliedShare = *force * frontWheel->blendWeight;
        return;
    }
    int mode = wheelsInContact;
    if (mode > 1) {
        BikeSteerToward(steerAxis, controlInput.y * 0.25f + 0.5f, stepTime);
        // weight rear/front by the opposite wheel's distance from the centre of mass
        float lf = BikeWheelDistance(centerOfMass, (const Vec3&)frontWheel->worldPosition);
        float lr = BikeWheelDistance(centerOfMass, (const Vec3&)rearWheel->worldPosition);
        rearWheel->blendWeight = lf / (lr + lf);
        (Vec3&)rearWheel->appliedShare = *force * rearWheel->blendWeight;
        frontWheel->blendWeight = 1.0f - rearWheel->blendWeight;
        (Vec3&)frontWheel->appliedShare = *force * frontWheel->blendWeight;
    } else if (mode == 1) {
        BikeSteerToward(steerAxis, controlInput.y * 0.25f + 0.5f, stepTime);
        if (frontWheel->inContact) {
            frontWheel->blendWeight = 1.0f;
            (Vec3&)frontWheel->appliedShare = *force;
            rearWheel->blendWeight = 0.0f;
            (Vec3&)rearWheel->appliedShare = kVec3Zero;
        } else {
            frontWheel->blendWeight = 0.0f;
            (Vec3&)frontWheel->appliedShare = kVec3Zero;
            rearWheel->blendWeight = 1.0f;
            (Vec3&)rearWheel->appliedShare = *force;
        }
    } else {
        BikeSteerToward(steerAxis, controlInput.y * 0.25f + 0.5f, stepTime);
        rearWheel->blendWeight = 0.0f;
        (Vec3&)rearWheel->appliedShare = kVec3Zero;
        frontWheel->blendWeight = 0.0f;
        (Vec3&)frontWheel->appliedShare = kVec3Zero;
    }
}

void Bike::UpdateLocalCenterOfMass()
{
    localCenterOfMass = poseNode->WorldToLocalPoint(centerOfMass);
    if (crashState == 0 && steerAxis) {
        float steer = (steerAxis->smoothedValue - 0.5f) * 4.0f;
        localCenterOfMass.x = 0.0f;
        localCenterOfMass.z += steer;
        centerOfMass = poseNode->LocalToWorldPoint(localCenterOfMass);
    }
    rotationPivot = localCenterOfMass;
    frontWheelLifted = (wheelsInContact > 0 && frontWheel->penetration < -2.5f);
}

Vec3 Bike::ComputeDriveTorque(const Vec3* arm, const Vec3* force)
{
    Vec3 v = Vehicle::ComputeDriveTorque(arm, force);
    if (linearSpeed < 10.0f && savedPitch > 0.8727f && frontWheel->inContact) {
        v = kVec3Zero;
        if (angularVelocity.x < 0.0f)
            angularVelocity.x = 0;
    } else if (angularVelocity.x < -1.0f) {
        v *= 0.2f;
    } else {
        float lean = savedPitch;
        if (lean < 0.0f)
            lean = -lean;
        lean = BikeMin(lean, 1.0f);
        float k = -(controlInput.y + 0.125f);
        k = (0.0f > k) ? 0.0f : k;
        // Retail multiplies v.x by the freshly computed scale (fld st(0); fmul [v.x]) and
        // v.y/v.z by the stored copy; only the assignment-expression form reproduces that
        // (arm named `s` first, then `v *= s` or per-component scaling, loads v.x first: 389/395).
        float s;
        v.x *= (s = (1.4f - lean) * k * 1.6f);
        v.y *= s;
        v.z *= s;
    }
    return v;
}

Vec3 Bike::LocalTorqueToAngularAcceleration(const Vec3* localTorque)
{
    Vec3 r;
    if (crashState == 0) {
        r.x = invInertia.x * localTorque->x;
        r.y = 0.0f;
        r.z = 0.0f;
    } else {
        r.x = shapeInvInertia.x * localTorque->x;
        r.y = shapeInvInertia.y * localTorque->y;
        r.z = shapeInvInertia.z * localTorque->z;
    }
    return r;
}

int Bike::ResetToPlacement(const Vec3* newPosition, const Vec3* newForward, const Vec3* newUp,
                               const Vec3* settleUp, int keepPlacement, float extraWeight)
{
    Matrix4 tmp;
    RunTickers();
    int result = Vehicle::ResetToPlacement(newPosition, newForward, newUp, settleUp, keepPlacement,
                                               extraWeight);
    int mode = wrecker->wreckState;
    if (mode == 0 || mode == 1) {
        modelNode->GetMatrixIn(0, &tmp);
        riderCharacter->modelNode->SetMatrixIn(0, &tmp);
    }
    wrecker->collisionModel->SnapPlacement();
    return result;
}

// Slot 61's decay step count and slot 89's pose index are rounded with retail's inline-asm
// fistp helper (math/FloatToIntFistp.h, docs/INLINE_ASM_FLOATTOINT.md).  It
// rounds under the x87 control word, round-to-nearest-even by default, so the callers'
// fistp(v - 0.5f) is floor(v) except that an integral v (an exact tie) goes to the even
// neighbour; the asm block also gives both callers retail's ebp frame.

// ---- slot 89: rider pose blend (tier 3 names) ----
// Reached from slot 90 (and Vehicle's per-frame code) with the frame time.  Derives a lean
// value from the wheel state, picks a pose pair (poseIndex/poseState) with a blend weight
// (poseBlend/poseLeanBlend) from the animation parameter at steerAxis, then advances a
// smoothed value (poseSmoother) toward controlInput and maps it through a small 5-state machine
// (steerPoseState) to poseParam.  The pose index is rounded with the fistp helper
// (round-to-nearest after the -0.5; a plain (int) truncated it, one index too low with
// poseBlend above 1 for half the steer range).
// The clamps are small inline helpers: retail copies each memory limit into a frame temp
// and keeps each clamped value in memory, the shape of a by-value inline argument, and it
// rereads controlInput.x at every use rather than caching it.
//
// Not exact: strict 2381/2396 (2359 bytes of code, one pad byte and the 4- and 5-entry jump
// tables at 0x00407418/0x00407428; the extent matches).  The shape is KrustyBike's override
// (0x0048e3e0, KrustyBike.cpp), which retail compiles the same way:
//  - every clamp takes its expression straight (`poseParam = BikeRange(EXPR, lo, hi)`):
//    retail repeats each clamp arm (its own `fst [ebp+8]` and lower-bound test, then a jump
//    into the shared upper test), and one shared `x = EXPR; BikeRange(x, ...)` let VC6
//    cross-jump the arms (candidate 2168 bytes, 827/2396); steer case 1 has the state
//    store inside each arm, as retail lays it out;
//  - BikeAtLeast as `x > lo ? x : lo` (retail's `test ah,0x41; jne` to the shared
//    lower-bound exit; `x <= lo ? lo : x` gave an inline exit per arm);
//  - the smoother step through BikeAtMost (`fld time; fld t; fcomp st(1)`), the crossover
//    case 1 storing poseParam before the state, and `(t * -0.25f) + 1.0f` (retail's
//    `fmul -0.25; fadd 1.0`; unparenthesised VC6 folds it to `fmul 0.25; fsubr 1.0`);
//  - one function-scope `idx` (retail's single [ebp-4]) and the steer lead named before
//    the pose stores, where retail reloads smoothedValue;
//  - `(lead * 3.99f) - idx`: unparenthesised, VC6 schedules the crossoverPose test (site 1)
//    and the poseState store (site 3) between the fmul and the fisub (2367).
// What remains (one instruction): in the smoother reset retail loads esi+0x644 and 1.0f
// between `fld poseSmoothTime` and `fcom FLT_MAX`; VC6 issues the fcom first.  Tried
// without effect: a reset helper `(BikeA644*, float)` and `(BikeA644*, tc, rise, fall)`,
// the two declarations swapped, `!(initialTime == FLT_MAX)`, the int store
// `smoothedValue = 0`; worse: the zero store before the time read (VC6 then loads after
// the store, 2373), reading poseSmoothTime twice (reload, 252), `FLT_MAX != initialTime`
// (303).  The reset is now BikeA644::Reset(tc, rise, fall) (Bike.h), the expansion this
// function, KrustyBike's override and ResetDynamicState (exact) share: same bytes.
// Member-helper forms after FollowCameraEase::Set and VehicleSmoother::Reset, all identical
// (2381 here, 2729 in KrustyBike): Reset(tc, rise, fall); Set(0.0f, tc) with the limits
// stored after; Set(value, tc, rise, fall); a chained Reset(tc).SetLimits(1, -1); a
// `BikeA644&` local; the field typed float; an `== FLT_MAX` empty arm; a `one` local for
// 1.0f.  Set then SetLimits through poseSmoother reloads it after the stores (890 in
// KrustyBike); a double tc compares against a qword constant.  Diagnosis: VC6 SP3 keeps
// `fld m32` and its `fcom m32` adjacent in every spelling tried: the x87 forms of a
// 40-form standalone reduction of this block (this in esi; a `const float&` tc or a
// reread member compares as an integer instead), /G3../G6, /Op, /Oa, /Ow and /Ob2 all
// give the candidate's order, and 1..8 dead `g_probe[i] = i` stores at nine positions of
// KrustyBike's copy (the block, the function top, the fistp sites) never move the fcom.  The integer work lands between
// them only when the compare waits on a second x87 op (`FLT_MAX != t` gives `fld; fld;
// mov; mov; fcomp st(1)`).  Retail's order is the only instance of `fld m32; mov; mov;
// fcom m32` in the executable (both copies); EcoSystem's TestDistance 0x00456890 has the
// same kind of residue (integer loads ahead of an fmul).  Emu case bike_select_rider_pose.
static inline float BikeAtLeast(float x, float lo)
{
    return x > lo ? x : lo;
}

static inline float BikeAtMost(float x, float hi)
{
    return x >= hi ? hi : x;
}

static inline float BikeRange(float x, float lo, float hi)
{
    return BikeAtMost(BikeAtLeast(x, lo), hi);
}

void Bike::SelectRiderPose(float t)
{
    if (IsRiderPoseLocked())
        return;

    int idx;
    float lean;
    if (airborne || rearWheel->inContact)
        lean = -frontWheel->penetration;
    else
        lean = 0.0f;

    if (airborne && lean > 2.0f && rearWheel->penetration < -1.0f) {
        FloatToIntFistp((0.75f - steerAxis->smoothedValue) * 3.99f - 0.5f, &poseIndex);
        idx = poseIndex;
        float lead = 0.75f - steerAxis->smoothedValue;
        poseIndex = idx + RiderPose_CrosOv1;
        poseBlend = (lead * 3.99f) - idx;
        if (crossoverPose == 0) {
            poseSmoother->Reset(poseSmoothTime, 1.0f, -1.0f);
            steerPoseState = 1;
        }
        crossoverPose = 1;
    } else {
        EndMotion();
        if (!airborne && lean > leanPoseMax) {
            poseBlend = 1.0f;
            poseIndex = RiderPose_Wheelie;
            poseState = RiderPose_Wheelie;
        } else if (!airborne && lean > leanPoseMin) {
            poseIndex = RiderPose_Turn2D;
            poseState = RiderPose_Wheelie;
            poseBlend = (controlInput.y + 1.0f) * 0.5f;
            poseLeanBlend = (lean - leanPoseMin) / (leanPoseMax - leanPoseMin);
        } else if (rearWheel->slipSpeed > 14.0f) {
            FloatToIntFistp((0.75f - steerAxis->smoothedValue) * 3.99f - 0.5f, &poseIndex);
            idx = poseIndex;
            if (idx == 2) {
                if (rearWheel->slipSpeed > 32.0f)
                    poseBlend = (0.75f - steerAxis->smoothedValue) * 3.99f - 2.0f;
                else
                    poseBlend = (rearWheel->slipSpeed - 14.0f) * 0.0555f;
            } else {
                poseBlend = (0.75f - steerAxis->smoothedValue) * 3.99f - idx;
            }
            poseState = idx * 2 + RiderPose_Turn1U;
            poseIndex = poseState - 1;
        } else {
            FloatToIntFistp((0.75f - steerAxis->smoothedValue) * 3.99f - 0.5f, &poseIndex);
            idx = poseIndex;
            float lead = 0.75f - steerAxis->smoothedValue;
            poseState = idx * 2 + RiderPose_Turn1D;
            poseBlend = (lead * 3.99f) - idx;
            poseLeanBlend = (14.0f - rearWheel->slipSpeed) * 0.0714285746f;
        }
    }

    if (crossoverPose) {
        // advance the smoothed value toward controlInput.x, limited by maxFall/maxRise and smoothTime
        BikeA644* smoother = poseSmoother;
        float change = controlInput.x - *(float*)&smoother->smoothedValue;
        if (change < 0.0f)
            change = BikeAtLeast(change, smoother->maxFall);
        else
            change = BikeAtMost(change, smoother->maxRise);
        float step = BikeAtMost(t, smoother->smoothTime);
        smoother->smoothRatio = step / smoother->smoothTime;
        *(float*)&smoother->smoothedValue = change * smoother->smoothRatio + *(float*)&smoother->smoothedValue;
        t = *(float*)&smoother->smoothedValue;
        float x;
        switch (steerPoseState) {
        case 1:
            x = t * -0.25f;
            poseParam = x;
            if (x < 0.0f) {
                poseParam = 0.5f - x;
                steerPoseState = 3;
            } else if (x > 0.225f) {
                poseParam = 0.5f - x;
                steerPoseState = 2;
            }
            break;
        case 2:
            x = t * 0.25f + 0.5f;
            poseParam = x;
            if (x > 0.5f)
                steerPoseState = 3;
            break;
        case 3:
            x = t * 0.25f + 0.5f;
            poseParam = x;
            if (x < 0.5f) {
                poseParam = 0.5f - x;
                steerPoseState = 1;
            } else if (x > 0.725f) {
                poseParam = 1.5f - x;
                steerPoseState = 4;
            }
            break;
        case 4:
            x = (t * -0.25f) + 1.0f;
            poseParam = x;
            if (x > 1.0f) {
                poseParam = x - 1.0f;
                steerPoseState = 1;
            }
            break;
        }
    } else {
        switch (steerPoseState) {
        case 1:
            if (controlInput.x < 0.0f) {
                if (controlInput.x < -0.9f) {
                    steerPoseState = 2;
                    poseParam = BikeRange(controlInput.x * -0.25f, 0.0f, 0.25f);
                } else {
                    poseParam = BikeRange(controlInput.x * -0.25f, 0.0f, 0.25f);
                }
            } else {
                if (controlInput.x > 0.9f) {
                    steerPoseState = 4;
                    poseParam = BikeRange(controlInput.x * 0.25f + 0.5f, 0.5f, 0.75f);
                } else {
                    poseParam = BikeRange(controlInput.x * 0.25f + 0.5f, 0.5f, 0.75f);
                }
            }
            break;
        case 2:
            if (controlInput.x > prevControlInput.x) {
                steerPoseState = 3;
                poseParam = BikeRange(controlInput.x * 0.25f + 0.5f, 0.25f, 0.5f);
            } else {
                poseParam = BikeRange(controlInput.x * -0.25f, 0.0f, 0.25f);
            }
            break;
        case 3:
            if (controlInput.x > -0.032f) {
                steerPoseState = 1;
                if (controlInput.x < 0.0f) {
                    poseParam = BikeRange(controlInput.x * -0.25f, 0.0f, 0.25f);
                } else {
                    poseParam = BikeRange(controlInput.x * 0.25f + 0.5f, 0.5f, 0.75f);
                }
            } else {
                poseParam = BikeRange(controlInput.x * 0.25f + 0.5f, 0.25f, 0.5f);
            }
            break;
        case 4:
            if (controlInput.x < prevControlInput.x) {
                steerPoseState = 5;
                poseParam = BikeRange((controlInput.x * -0.25f) + 1.0f, 0.75f, 1.0f);
            } else {
                poseParam = BikeRange(controlInput.x * 0.25f + 0.5f, 0.5f, 0.75f);
            }
            break;
        case 5:
            if (controlInput.x < 0.032f) {
                steerPoseState = 1;
                if (controlInput.x < 0.0f) {
                    poseParam = BikeRange(controlInput.x * 0.25f + 0.5f, 0.5f, 0.75f);
                } else {
                    poseParam = BikeRange(controlInput.x * -0.25f, 0.0f, 0.25f);
                }
            } else {
                poseParam = BikeRange((controlInput.x * -0.25f) + 1.0f, 0.75f, 1.0f);
            }
            break;
        }
    }
}

static inline float BikeMaxF(float a, float b) { return a > b ? a : b; }

void Bike::UpdateRiderPose(float)
{
    if (crashState) {
        float steerPose = -(steerState->angle / steerState->maxAngle);
        steerPose = (steerPose + 1.0f) * 0.25f;
        steerPose += 0.25f;
        steerPose = BikeMin(BikeMaxF(steerPose, 0.25f), 0.75f);
        poseParam = steerPose;
        D3DIMSoultreeCharacter::ApplyMotionAtPhase(bikePoseHandles[RiderPose_LeanR02], steerPose);
        return;
    }
    if (motionActive)
        return;
    int cnt = poseState;
    int step = crossoverPose;
    int idx = poseIndex;
    int next;
    if (step) {
        next = idx + 1;
        if (next > RiderPose_CrosOv3)
            next = RiderPose_CrosOv3;
    } else if (idx > RiderPose_LeanR03) {
        if (!(cnt == RiderPose_Wheelie && idx == RiderPose_Turn2D)) {
            float verticalAccel = BikeMaxF(BikeMin(smoothedVerticalAccel, 32.2f), -32.2f);
            poseLeanBlend = (verticalAccel * 0.0310559f + 1.0f) * 0.5f;
        }
        next = idx + 2;
        if (idx == RiderPose_Wheelie)
            next = idx;
    } else {
        next = idx + 1;
        cnt += 2;
    }
    float blend = 1.0f - poseBlend;
    riderCharacter->ApplyMotionBlendAtPhase(riderPoseHandles[idx],
                                                                    riderPoseHandles[next], poseParam, blend);
    D3DIMSoultreeCharacter::ApplyMotionBlendAtPhase(bikePoseHandles[idx], bikePoseHandles[next], poseParam, blend);
    int mode = wrecker->wreckState;
    if (mode == 0 || mode == 1) {
        Matrix4 tmp;
        modelNode->GetMatrixIn(0, &tmp);
        riderCharacter->modelNode->SetMatrixIn(0, &tmp);
    }
}

void Bike::ResetDynamicState(float extraWeight)
{
    Vehicle::ResetDynamicState(extraWeight);
    if (poseSmoother)
        poseSmoother->Reset(poseSmoothTime, 1.0f, -1.0f);
    crossoverPose = 0;
    steerPoseState = 1;
    field_0x634 = 0;
    field_0x638 = 0;
    driveSlideAngle = 0;
    driveSlideAngleStep = 0;
    driveSlideStepsLeft = 0;
    poseIndex = RiderPose_LeanR02;
    poseParam = 0.5f;
    poseBlend = 0;
    poseLeanBlend = 0;
    backUpPhase = 0;
    backUpPhaseRate = 0;
    poseState = 5;
    linkedVehicle = 0;
    wobbleSign = 0;
    wobbleOffset = 0;
    wobbleStage = 0;
    frontWheelLifted = 0;
}

// owner: Bike.cpp (neighbour of slot 1 0x00407630; Bike's __FILE__ xrefs start at 0x00407c3a)
// 0x00407700, ret 8 = flags + the hidden most-derived flag.  Retail passes the flags to
// Vehicle's ctor 0x005257a0 as (flags, 0) and runs GameObject(1) first when most-derived.
Bike::Bike(int flags) : GameObject(1), Vehicle(flags)
{
    frontWheel = 0;
    rearWheel = 0;
    handlebars = 0;
    steerAxis = 0;
    poseSmoother = 0;
    Bike::ResetDynamicState(165.0f);
    gasGyro = 0;
    brakeGyro = 1;
    wrecker = 0;
    riderCharacter = 0;
    strcpy(riderName, "");
    poseSmoothTime = 0.55f;
    tailContact = 0;
    leftBarContact = 0;
    rightBarContact = 0;
    leanSpeedThreshold = 32.0f;
    dustEmitter = 0;
    dirtChunkEmitter = 0;
    steamEmitter = 0;
    steerTorque = kVec3Zero;
    frontWheelLifted = 0;
}

// Name/kind table the loader matches the wheel names against.
struct BikeWheelKind {
    char name[20];
    int kind;
};

// A truncating copy into a `size`-byte buffer (the shape BikeRace.cpp's COPY_TEXT and the
// SoulTreePhysics loaders use).
#define BIKE_COPY_TEXT(dest, source, size)                         \
    {                                                              \
        int length = strlen(source);                               \
        int copied = length > (size) - 1 ? (size) - 1 : length;    \
        strncpy(dest, source, copied);                             \
        (dest)[copied] = 0;                                        \
    }

// Distance between two points with the three squares kept in named temporaries (the
// shock-arm length: retail stores dx*dx and dy*dy and keeps dz*dz on the stack before the
// sum; with dz*dz inline VC6 folds dy*dy into it), and the plain accumulated form (the wheel
// base); both treat a unit squared length as 1 (the shape every Vehicle/Bike length helper has).
static inline float BikeDistance(const Vec3& a, const Vec3& b)
{
    float dz = a.z - b.z;
    float dy = a.y - b.y;
    float dx = a.x - b.x;
    float dx2 = dx * dx;
    float dy2 = dy * dy;
    float dz2 = dz * dz;
    float len2 = dz2 + (dx2 + dy2);
    if (len2 == 1.0f)
        return 1.0f;
    return (float)sqrt(len2);
}
static inline float BikeDistanceAcc(const Vec3& a, const Vec3& b)
{
    float dx = a.x - b.x;
    float dy = a.y - b.y;
    float dz = a.z - b.z;
    float len2 = (dx * dx + dy * dy) + dz * dz;
    if (len2 == 1.0f)
        return 1.0f;
    return (float)sqrt(len2);
}
// The wheel as the GameObject tree sees it: Tire derives from CollisionObject (a
// QuadTreeObject head of 12 bytes) and then GameObject, so the GameObject subobject sits at
// +0xc (Tire.h base offsets).  Only used to convert the new wheel.
struct BikeQuadTreeHead {
    virtual void ComputeSortKey();  // QuadTreeObject slot 0 (Tire's +0 vtable 0x00558578 holds 0x004dc610)
    short queryStamp;          // +0x04 QuadTreeObject queryStamp
    short sortKey;              // +0x06 QuadTreeObject sortKey
    int objectTypeId;           // +0x08 QuadTreeObject objectTypeId (a char there)
};
struct BikeTireObject : BikeQuadTreeHead, GameObject {
};

// Wheel kind of a named wheel (0 when the name is not in the table); the CRT _stricmp at
// 0x00536070 compares the names case-insensitively. The early return keeps
// the kind in a register: retail zeroes esi on the loop's exit and loads the match out of line.
static inline int BikeFindWheelKind(const char* name, const BikeWheelKind* kinds)
{
    for (int k = 0; k < 4; k++) {
        if (_stricmp(name, kinds[k].name) == 0)
            return kinds[k].kind;
    }
    return 0;
}

GameObject* Bike::LoadBike(int context, const char* engineName, const char* modelPath, const char* riderModel,
                           const LightManager* lights, const TextureContext* textures, Vec3 startPosition,
                           Vec3 forward, Vec3 up, void* terrainProbe, VehicleInputMap* map,
                           const char* name, int a19, int defaultEngine, int* torqueTable,
                           int rpmLow, int rpmHigh, int rpmStep, float frontSpring, float frontDamper,
                           float rearSpring, float rearDamper, float frontRatio, float rearRatio,
                           int gasGyroOption, int brakeGyroOption, void* linkedObject, void* device, VehicleAxis* steer,
                           VehicleAxis* lean, VehicleAxis* throttle, Scene* trackObject,
                           float weight, int createCollision)
{
    int i;
    char partName[64];
    Vec3 wheelPoint;
    Vec3 shockPoint;
    Vec3 frontPoint;
    Vec3 rearPoint;
    Vec3 bikeCenter;
    Vec3 bikeExtents;
    Vec3 riderCenter;
    Vec3 riderExtents;
    Matrix4 riderMatrix;
    Vec3* wheelPos;
    float riderMass;
    float maxZ;
    float minZ;

    if (weight <= 0.0f)
        weight = 230.0f;
    LoadVehicle(context, engineName, modelPath, lights, textures, startPosition, forward, up, terrainProbe,
                map, linkedObject, weight,
                0.9f, 40.0f * 0.01745329f, device, 2, 3, 3, 1, 1, defaultEngine, torqueTable, rpmLow, rpmHigh,
                rpmStep, 0.18f, steer, lean, throttle, trackObject, createCollision);
    gasGyro = gasGyroOption;
    brakeGyro = brakeGyroOption;
    BIKE_COPY_TEXT(riderName, name, 16);
    loadWeight = 165.0f;
    leanSpeedThreshold = 32.0f;
    sideLieThreshold = (float)cos(5.0f * 0.01745329f);
    field_0x70c = 0.85f;
    poseSmoothTime = 0.55f;
    leanPoseMin = 0.8f;
    leanPoseMax = 1.8f;
    riderMass = loadWeight * 0.0310559f;
    if (loadWeight != 0.0f)
        inverseLoadMass = 32.2f / loadWeight;
    else
        inverseLoadMass = 1.0f;
    UpdateMass(loadWeight);
    wobbleTime = 0.0f;
    crashGraceTime = crashTimerReload - 0.5f;
    ResetDynamicState(loadWeight);

    riderCharacter = new(__FILE__, 0x583) D3DIMSoultreeCharacter(GameObject::isEnabled);
    if (!GameObject::AppendChild(
            riderCharacter->LoadCharacter(
                (int)GameObject::renderContext, riderModel, lights, textures, 1, 1), -1))
        riderCharacter = 0;
    if (lights && lights->isEnabled)
        ((D3DIMSoultreeObject*)riderCharacter->modelNode)->SetUseLighting(1);
    if (textures)
        loadTextures = *textures;
    bodyForward = kVec3ZAxis;
    bodyUp = kVec3YAxis;
    StoreBodyAxes(1, 1);
    LoadBodyAxes();
    savedForward = bodyForward;
    savedUp = bodyUp;
    poseNode = modelNode->FindByName("Bike");
    handlebars = new(__FILE__, 0x660) MovingPart("Handlebars", modelNode, (int)steerState);
    wheelPos = (Vec3*)new(__FILE__, 0x664) char[2 * sizeof(Vec3)];

    // Per-wheel configuration: front, rear (tier 3 names; the defaults apply with the
    // default engine, otherwise the caller's six values scale them).
    int rotating[2] = { 0, 1 };
    float damper[2] = { 800.0f, 400.0f };
    float spring[2] = { 1700.0f, 1000.0f };
    float ratio[2] = { 0.7f, 0.7f };
    float limit[2] = { 80.0f, 80.0f };
    if (!defaultEngine) {
        damper[0] = frontDamper * 400.0f + 600.0f;
        damper[1] = rearDamper * 200.0f + 300.0f;
        spring[0] = frontSpring * 400.0f + 1500.0f;
        spring[1] = rearSpring * 400.0f + 800.0f;
        ratio[0] = frontRatio * 0.2f + 0.6f;
        ratio[1] = rearRatio * 0.2f + 0.6f;
    }

    for (i = 0; i < 2; i++) {
        char wheelNames[2][32] = { "Inline", "InlineRear" };
        BikeWheelKind kinds[4] = {
            { "InlineRear", 0 }, { "InlineFront", 1 }, { "TransverseLeft", 2 }, { "TransverseRight", 3 }
        };
        int kind = BikeFindWheelKind(wheelNames[i], kinds);
        char shockNames[2][32] = { "Shocks", "SwingArm" };
        BIKE_COPY_TEXT(partName, shockNames[i], 64);
        VehicleRotatingShock* rotShock;
        VehicleInlineShock* lineShock;
        if (rotating[i]) {
            rotShock = new(__FILE__, 0x683) VehicleRotatingShock(partName, modelNode, 32.0f * 0.01745329f, 1.5f, damper[i],
                                                                 spring[i], ratio[i], limit[i], 0.25f, kind, 0);
            AddLateTicker((VehicleTicker*)rotShock);
        } else {
            lineShock = new(__FILE__, 0x696) VehicleInlineShock(partName, modelNode, handlebars->node, 1.0f,
                                                                damper[i], spring[i], ratio[i], limit[i], 0.25f);
            AddEarlyTicker((VehicleTicker*)lineShock);
        }
        int driven[2] = { 0, 1 };
        int steered[2] = { 1, 0 };
        int kind5[2] = { 0, 1 };
        char tireNames[2][32] = { "TireFront", "TireRear" };
        BIKE_COPY_TEXT(partName, tireNames[i], 64);
        if (strlen(partName) == 0) {
            Release();
            return 0;
        }
        float sideFrictionScale[2] = { 0.1f, 1.0f };
        float driveTorqueScale[2] = { 0.5f, 1.0f };
        float levelRiseRate = controlResponse[4] * 10.0f;
        float levelFallRate = controlResponse[5] * 25.0f;
        VehicleWheel* wheel = new(__FILE__, 0x6b8) VehicleWheel(partName, modelNode, 0.15f, 2.0f, kind5[i],
                                                                steered[i] ? steerState : 0, 45.0f, 1.0f,
                                                                sideFrictionScale[i], 255.0f, driveTorqueScale[i], levelRiseRate, levelFallRate, 0.5f, trackObject);
        BikeTireObject* tire = (BikeTireObject*)wheel;
        tire->SetRenderContext(GameObject::renderContext);
        GameObject::AppendChild(tire, -1);
        if (rotating[i]) {
            // two calls (VC6 merges their common tail): retail pushes the aux argument in each arm
            if (driven[i])
                AddWheel(wheel, 0, 0, (int)rotShock, (VehicleWheelAux*)engineState);
            else
                AddWheel(wheel, 0, 0, (int)rotShock, 0);
            wheel->sceneNode->GetPositionIn(0, &wheelPoint);
            wheelPos[i] = modelNode->WorldToLocalPoint(wheelPoint);
            wheel->sceneNode->GetPositionIn(0, &wheelPoint);
            rotShock->node->GetPositionIn(0, &shockPoint);
            float len = BikeDistance(wheelPoint, shockPoint);
            rotShock->armLength = len;
            rotShock->armLengthSq = len * len;
            rotShock->chord = (float)sin(rotShock->swingAngle * 0.5f) * len * 2.0f;
        } else {
            if (driven[i])
                AddWheel(wheel, 0, (int)lineShock, 0, (VehicleWheelAux*)engineState);
            else
                AddWheel(wheel, 0, (int)lineShock, 0, 0);
            wheel->sceneNode->GetPositionIn(0, &wheelPoint);
            wheelPos[i] = modelNode->WorldToLocalPoint(wheelPoint);
            reinterpret_cast<InlineShock*>(lineShock)->UpdateAxis(
                reinterpret_cast<ShockNode*>(wheel->sceneNode),
                reinterpret_cast<ShockNode*>(handlebars->node));
        }
    }

    maxZ = -3.402823466e+38f;
    minZ = 3.402823466e+38f;
    for (i = 0; i < wheelCount; i++) {
        if (wheelPos[i].z > maxZ) {
            frontWheel = (Tire*)wheelList[i];
            maxZ = wheelPos[i].z;
        }
        if (wheelPos[i].z < minZ) {
            rearWheel = (Tire*)wheelList[i];
            minZ = wheelPos[i].z;
        }
    }
    delete wheelPos;
    centerNode = modelNode->FindByName("NullFrame");

    if (particleManager) {
        dustEmitter = new(__FILE__, 0x70f) DustParticleEmitter(1);
        GameObject::AppendChild((GameObject*)dustEmitter->Create(GameObject::renderContext, (ParticleManager*)particleManager), -1);
        dirtChunkEmitter = new(__FILE__, 0x710) DirtChunkParticleEmitter(1);
        GameObject::AppendChild((GameObject*)dirtChunkEmitter->Create(GameObject::renderContext, (ParticleManager*)particleManager), -1);
        steamEmitter = new(__FILE__, 0x711) SteamParticleEmitter(1);
        GameObject::AppendChild((GameObject*)steamEmitter->Create(GameObject::renderContext, (ParticleManager*)particleManager), -1);
        steamEmitter->emitting = 1;
    }

    Vec3 leftBarEnd = Vec3(-1.305f, 0.225f, -0.228f);
    Vec3 rightBarEnd = Vec3(1.305f, 0.225f, -0.228f);
    Vec3 tailPoint = Vec3(0.0f, 3.345f, -3.206f);
    leftBarContact = AddCollisionPoint(collisionPointCapacity,
        reinterpret_cast<CollisionPoint**>(collisionPoints), reinterpret_cast<const CollisionVec3*>(&leftBarEnd),
        reinterpret_cast<CollisionContactOwner*>(handlebars->node), 0.0f, &collisionPointCount, 0.6f,
        reinterpret_cast<int>(track));
    rightBarContact = AddCollisionPoint(collisionPointCapacity,
        reinterpret_cast<CollisionPoint**>(collisionPoints), reinterpret_cast<const CollisionVec3*>(&rightBarEnd),
        reinterpret_cast<CollisionContactOwner*>(handlebars->node), 0.0f, &collisionPointCount, 0.6f,
        reinterpret_cast<int>(track));
    tailContact = AddCollisionPoint(collisionPointCapacity,
        reinterpret_cast<CollisionPoint**>(collisionPoints), reinterpret_cast<const CollisionVec3*>(&tailPoint),
        reinterpret_cast<CollisionContactOwner*>(modelNode), -0.3f, &collisionPointCount, 0.6f,
        reinterpret_cast<int>(track));
    AddAttachment(1, dustEmitter, (SoultreeAttachTarget*)(CollisionPoint*)rearWheel, 0);
    AddAttachment(2, dirtChunkEmitter, (SoultreeAttachTarget*)(CollisionPoint*)rearWheel, 0);
    Vec3 steamOffset = Vec3(0.0f, 2.5f, -2.75f);
    AddAttachment(4, steamEmitter, 0, &steamOffset);
    if (centerNode == 0) {
        Release();
        return 0;
    }

    modelNode->GetMatrixIn(0, &riderMatrix);
    riderCharacter->modelNode->SetMatrixIn(0, &riderMatrix);
    CreateWrecker();
    steerState->SetAxisFromPoints(frontWheel->node, handlebars->node, poseNode);
    steerState->SetAngle(0.0f, poseNode);
    frontWheel->node->GetPositionIn(0, &frontPoint);
    rearWheel->node->GetPositionIn(0, &rearPoint);
    scratchVector = frontPoint;
    scratchVector.y = 0.0f;
    scratchVector2 = rearPoint;
    scratchVector2.y = 0.0f;
    wheelBase = BikeDistanceAcc(scratchVector2, scratchVector);
    centerNode->GetPositionIn(0, &centerOfMass);
    localCenterOfMass = poseNode->WorldToLocalPoint(centerOfMass);
    scratchVector = poseNode->WorldToLocalPoint((const Vec3&)frontWheel->wheelCenter);
    float share = scratchVector.z - localCenterOfMass.z;
    if (share < 0.0f)
        share = -share;
    rearWheel->restLoadWeight = share / wheelBase;
    frontWheel->restLoadWeight = 1.0f - rearWheel->restLoadWeight;
    UpdateLocalCenterOfMass();

    // Box inertia of the bike (length from the model, width/height from the rider), of the
    // rider and of the steering integrator gains (tier 3 reading).
    modelNode->GetSubtreeBounds(&bikeCenter, &bikeExtents);
    float length = bikeExtents.z * 2.0f;
    riderCharacter->modelNode->GetSubtreeBounds(&riderCenter, &riderExtents);
    float width = riderExtents.x * 2.0f;
    float height = riderExtents.y * 2.0f;
    float h2 = height * height;
    float l2 = length * length;
    invInertia.x = 1.0f / ((l2 + h2) * (bodyMass * (1.0f / 12.0f)));
    float w2 = width * width;
    invInertia.y = 1.0f / ((w2 + l2) * (bodyMass * (1.0f / 12.0f)));
    float wh2 = w2 + h2;
    invInertia.z = 1.0f / ((bodyMass * (1.0f / 12.0f)) * wh2);
    float depth = riderExtents.z * 2.0f;
    float d2 = depth * depth;
    float riderMk = riderMass * (1.0f / 12.0f);
    field_0xfc.x = 1.0f / ((d2 + h2) * riderMk);
    field_0xfc.y = 1.0f / ((w2 + d2) * riderMk);
    field_0xfc.z = 1.0f / (riderMk * wh2);
    float wheelMass = baseWeight * 0.05f;
    wheelMass = wheelMass * 0.0310559f;
    float wheelDiameter = frontWheel->wheelRadius * 2.0f;
    float diameterSq = wheelDiameter * wheelDiameter;
    steerTorqueGains.x = 1.0f / ((diameterSq + h2) * (wheelMass * (1.0f / 12.0f)));
    steerTorqueGains.y = 1.0f / ((w2 + diameterSq) * (wheelMass * (1.0f / 12.0f)));
    steerTorqueGains.z = 1.0f / ((wheelMass * (1.0f / 12.0f)) * wh2);
    SnapshotRespawnPose();

    bodyForward = forward;
    bodyUp = up;
    StoreBodyAxes(1, 1);
    LoadBodyAxes();
    savedForward = bodyForward;
    savedUp = bodyUp;
    OrientationAnglesFromVectors(bodyForward, bodyUp, &bodyYaw, &bodyPitch, &bodyRoll,
                                 &bodySinRoll, &bodyCosRoll, &bodyCosPitch, &bodySinPitch);
    savedYaw = bodyYaw;
    savedPitch = bodyPitch;
    savedRoll = bodyRoll;
    savedSinRoll = bodySinRoll;
    savedCosRoll = bodyCosRoll;
    savedCosPitch = bodyCosPitch;
    savedSinPitch = bodySinPitch;
    ResetToPlacement(&position, &bodyForward, &bodyUp, &kVec3YAxis, 0, loadWeight);
    crashHeading = Vec3(bodyForward.x, 0.0f, bodyForward.z);

    riderPoseHandles[RiderPose_LeanR01] = (int)riderCharacter->FindMotion("LeanR01", 1);
    riderPoseHandles[RiderPose_LeanR02] = (int)riderCharacter->FindMotion("LeanR02", 1);
    riderPoseHandles[RiderPose_LeanR03] = (int)riderCharacter->FindMotion("LeanR03", 1);
    riderPoseHandles[RiderPose_Turn1D] = (int)riderCharacter->FindMotion("Turn1D", 1);
    riderPoseHandles[RiderPose_Turn1U] = (int)riderCharacter->FindMotion("Turn1U", 1);
    riderPoseHandles[RiderPose_Turn2D] = (int)riderCharacter->FindMotion("Turn2D", 1);
    riderPoseHandles[RiderPose_Turn2U] = (int)riderCharacter->FindMotion("Turn2U", 1);
    riderPoseHandles[RiderPose_Turn3D] = (int)riderCharacter->FindMotion("Turn3D", 1);
    riderPoseHandles[RiderPose_Turn3U] = (int)riderCharacter->FindMotion("Turn3U", 1);
    riderPoseHandles[RiderPose_Wheelie] = (int)riderCharacter->FindMotion("Wheelie", 1);
    riderPoseHandles[RiderPose_CrosOv1] = (int)riderCharacter->FindMotion("CrosOv1", 1);
    riderPoseHandles[RiderPose_CrosOv2] = (int)riderCharacter->FindMotion("CrosOv2", 1);
    riderPoseHandles[RiderPose_CrosOv3] = (int)riderCharacter->FindMotion("CrosOv3", 1);
    riderPoseHandles[RiderPose_LookBack] = (int)riderCharacter->FindMotion("LookBack", 1);
    riderPoseHandles[RiderPose_Victory] = (int)riderCharacter->FindMotion("Victory", 1);
    riderPoseHandles[RiderPose_BackUpTop] = (int)riderCharacter->FindMotion("BackUpTop", 1);
    riderPoseHandles[RiderPose_BackUpBottom] = (int)riderCharacter->FindMotion("BackUpBottom", 1);
    bikePoseHandles[RiderPose_LeanR01] = bikePoseHandles[RiderPose_LeanR02] = (int)D3DIMSoultreeCharacter::FindMotion("BLeanR02", 1);
    bikePoseHandles[RiderPose_LeanR03] = bikePoseHandles[RiderPose_LeanR02];
    bikePoseHandles[RiderPose_Turn1D] = bikePoseHandles[RiderPose_Turn2D] = (int)D3DIMSoultreeCharacter::FindMotion("BTurn2D", 1);
    bikePoseHandles[RiderPose_Turn3D] = bikePoseHandles[RiderPose_Turn2D];
    bikePoseHandles[RiderPose_Turn1U] = bikePoseHandles[RiderPose_Turn2U] = (int)D3DIMSoultreeCharacter::FindMotion("BTurn2U", 1);
    bikePoseHandles[RiderPose_Turn3U] = bikePoseHandles[RiderPose_Turn2U];
    bikePoseHandles[RiderPose_Wheelie] = (int)D3DIMSoultreeCharacter::FindMotion("BWheelie", 1);
    bikePoseHandles[RiderPose_CrosOv1] = (int)D3DIMSoultreeCharacter::FindMotion("CrosBik1", 1);
    bikePoseHandles[RiderPose_CrosOv2] = (int)D3DIMSoultreeCharacter::FindMotion("CrosBik2", 1);
    bikePoseHandles[RiderPose_CrosOv3] = (int)D3DIMSoultreeCharacter::FindMotion("CrosBik3", 1);
    bikePoseHandles[RiderPose_LookBack] = (int)D3DIMSoultreeCharacter::FindMotion("bLookBack", 1);
    bikePoseHandles[RiderPose_BackUpTop] = (int)D3DIMSoultreeCharacter::FindMotion("bBackUpTop", 1);
    if (collisionObject) {
        collisionObject->onHitCallback = BikeCollisionCallback;
        collisionObject->onHitByCallback = BikeStaticCollisionCallback;
    }
    wrecker->EndWreck();
    D3DIMSoultreeCharacter::ApplyMotionAtPhase(bikePoseHandles[RiderPose_LeanR02], 0.5f);
    riderCharacter->ApplyMotionAtPhase(riderPoseHandles[RiderPose_LeanR02], 0.5f);
    verticalAccelSmoother->Reset(fixedStepTime * 7.0f);
    forwardAccelSmoother->Reset(0.5f);
    steerAxis = new(__FILE__, 0x7df) VehicleSmoother(fixedStepTime * 6.3f, frontWheel->restLoadWeight);
    poseSmoother = new(__FILE__, 0x7e0) BikeA644(poseSmoothTime, 1.0f, -1.0f);
    return this;
}

static inline float BikeMagnitude(const Vec3& v)
{
    float lenSq = BikeDot(&v, &v);
    if (lenSq == 0.0f)
        return 0.0f;
    if (lenSq == 1.0f)
        return 1.0f;
    return 1.0f / FastInvSqrt(lenSq);
}

// Slot 97: builds the rider ragdoll ("rider.col") and attaches the 15 body
// bones by name (Pelvis, UprTorso, Head, arms, legs, feet) with local offsets.
// BikeAttachBone is __forceinline because retail expands the same sequence at each of the 15
// call sites; the original was probably a macro or an inline member (tier 3), and a plain
// call does not reproduce the bytes.
static __forceinline void BikeAttachBone(Bike* self, const char* name, float x, float y, float z)
{
    Vector3 offset;
    offset.x = x;
    offset.y = y;
    offset.z = z;
    int bone = reinterpret_cast<int>(self->wrecker->character->modelNode->FindByName(name));
    self->wrecker->AddProbe(offset, bone);
}

void Bike::CreateWrecker()
{
    wrecker = new(__FILE__, 2023) Wrecker(1);
    if (wrecker->SetupWrecker(GameObject::renderContext, riderCharacter, "rider.col")) {
        GameObject::AppendChild(wrecker, -1);
        wrecker->collisionModel->terrain = terrain;
        wrecker->collisionModel->ownerType = 0x65;
        BikeAttachBone(this, "Pelvis", 0.0f, 0.0f, -0.35f);
        BikeAttachBone(this, "UprTorso", 0.0f, 0.0f, 0.0f);
        BikeAttachBone(this, "Head", 0.0f, 0.75f, 0.0f);
        BikeAttachBone(this, "UprArmL", 0.0f, 0.0f, 0.0f);
        BikeAttachBone(this, "UprArmR", 0.0f, 0.0f, 0.0f);
        BikeAttachBone(this, "LwrArmL", 0.0f, 0.0f, 0.0f);
        BikeAttachBone(this, "HandL", 0.0f, -0.5f, 0.0f);
        BikeAttachBone(this, "LwrArmR", 0.0f, 0.0f, 0.0f);
        BikeAttachBone(this, "HandR", 0.0f, -0.5f, 0.0f);
        BikeAttachBone(this, "LwrLegL", 0.0f, 0.0f, 0.0f);
        BikeAttachBone(this, "FootL", 0.0f, -0.5f, 0.75f);
        BikeAttachBone(this, "FootL", 0.0f, -1.0f, 0.0f);
        BikeAttachBone(this, "LwrLegR", 0.0f, 0.0f, 0.0f);
        BikeAttachBone(this, "FootR", 0.0f, -0.5f, 0.75f);
        BikeAttachBone(this, "FootR", 0.0f, -1.0f, 0.0f);
        wrecker->particles = (ParticleManager*)particleManager;
    }
}

// Retail 0x00409a10 is ~Bike's body (reached through the vbase-adjusted deleting destructor
// 0x0040ca40); ~Vehicle (0x00526380) runs after it.  0x0043a5e0 is CollisionPoint.cpp's
// RemoveCollisionPoint removes the embedded wheel contact from the pointer list.
// owner: bracket only (not xref-anchored)

Bike::~Bike()
{
    if (steerAxis)
        delete steerAxis;
    if (poseSmoother)
        delete poseSmoother;
    if (frontWheel)
        RemoveCollisionPoint(reinterpret_cast<CollisionPoint**>(collisionPoints),
                             frontWheel, &collisionPointCount);
    if (handlebars)
        delete handlebars;
    if (rearWheel)
        RemoveCollisionPoint(reinterpret_cast<CollisionPoint**>(collisionPoints),
                             rearWheel, &collisionPointCount);
}

// Slot 99: crash test.  Classifies the current impact/attitude and, if the
// rider is thrown, records the crash direction (crashDirection: 1..5) and the
// reason code (crashReason) and returns 1.
int Bike::EvaluateCrash(float dt, float noseOverLimit, int impact, float impulse)
{
    // Retail returns the nonzero state itself (the branch reaches the epilogue with
    // the loaded crashState still in eax).
    if (crashState != 0)
        return crashState;
    Wrecker* rider = wrecker;
    if (rider->anyProbeHit) {
        scratchVector = rider->character->modelNode->firstChild->WorldToLocalPoint(reinterpret_cast<const Vec3&>(rider->hitCenter));
        if (scratchVector.y > 1.0f) {
            if (scratchVector.x < -1.0f) {
                crashDirection = 5;
                crashReason = 11;
                return 1;
            }
            if (scratchVector.x > 1.0f) {
                crashDirection = 4;
                crashReason = 11;
                return 1;
            }
            if (scratchVector.z < -0.9f)
                crashDirection = 1;
            else
                crashDirection = 3;
            crashReason = 11;
            return 1;
        }
    }
    // front wheel planted, rear wheel not: nose-over crash
    if ((airborne || crossoverPose == 0) && frontWheel->inContact && !rearWheel->inContact
        && wheelForwardAlignment < noseOverLimit && angularVelocity.x > 0.0f) {
        crashDirection = 1;
        crashReason = 7;
        return 1;
    }
    float forwardVertical = BikeDot(&kVec3YAxis, &savedForward);
    if (forwardVertical < 0.0f)
        forwardVertical = -forwardVertical;
    float lieLimit = sideLieThreshold;
    if (forwardVertical > lieLimit) {
        // bike is lying on its side
        if (savedForward.y > 0.0f) {
            crashDirection = 3;
            crashReason = 8;
            return 1;
        }
        crashDirection = 1;
        crashReason = 8;
        return 1;
    }
    float roll = savedRoll;
    if (roll < 0.0f)
        roll = -roll;
    if (roll > 1.919862f) {
        // rolled past ~110 degrees
        if (savedRoll > 0.0f) {
            crashDirection = 5;
            crashReason = 6;
            return 1;
        }
        crashDirection = 4;
        crashReason = 6;
        return 1;
    }
    if (rearWheel->tangentSin > 0.707f && leanCos < 0.707f) {
        if (savedRoll < 0.0f) {
            crashDirection = 4;
            crashReason = 13;
            return 1;
        }
        crashDirection = 5;
        crashReason = 13;
        return 1;
    }
    // The clamped step is its own local (sharing dt's slot): retail copies dt into it on
    // both pass-through paths.
    float step;
    if (dt < fixedStepTime) {
        float minStep = fixedStepTime * 0.8f;
        step = minStep > dt ? minStep : dt;
    } else
        step = dt;
    if (IsSpawnProtected()) {
        linkedVehicle = 0;
        return 0;
    }
    if (IsSpeedGainBelowLimit(step)) {
        crashDirection = 1;
        crashReason = 4;
        return 1;
    }
    if (impact && impulse * invMass > step * impactAccelLimit) {
        if (angularVelocity.z > 0.0f) {
            crashDirection = 4;
            crashReason = 10;
            return 1;
        }
        crashDirection = 5;
        crashReason = 10;
        return 1;
    }
    if (linkedVehicle) {
        // collision with another vehicle: compare headings
        Vehicle* other = linkedVehicle;
        float speed = linearSpeed;
        float inv = 1.0f / speed;
        Vec3 u1(inv * velocity.x, inv * velocity.y, inv * velocity.z);
        float otherSpeed = other->linearSpeed;
        float inv2 = 1.0f / otherSpeed;
        Vec3 u2(inv2 * other->velocity.x, inv2 * other->velocity.y, inv2 * other->velocity.z);
        float dot = BikeDot(&u1, &u2);
        if (dot > 0.707f) {
            crashDirection = 1;
            crashReason = 2;
            return 1;
        }
        if (dot < -0.707f) {
            crashDirection = 3;
            crashReason = 2;
            return 1;
        }
        if (angularVelocity.z > 0.0f) {
            crashDirection = 4;
            crashReason = 2;
            return 1;
        }
        crashDirection = 5;
        crashReason = 2;
        return 1;
    }
    return 0;
}

int Bike::UpdateCrashState(float dt, int impact, float impulse)
{
    float noseOverLimit = 0.766f;
    if (terrain->field_0xbe8 != 1)
        noseOverLimit = 0.342f;
    crashState = EvaluateCrash(dt, noseOverLimit, impact, impulse);
    if (crashState) {
        crashHeading = Vec3(savedForward.x, 0.0f, savedForward.z);
        motionIndex = 0;
        int neg = savedUp.y < 0.0f;
        crashYaw = savedYaw;
        crashedUpsideDown = neg;
        wreckPending = 1;
        ResetCrashTimer();
        EndMotion();
        motionCompleted = 0;
    }
    return crashState;
}

void Bike::ClearCrashState()
{
    int i;
    for (i = 0; i < collisionPointCount; i++) {
        CollisionPoint* contact = ((CollisionPoint**)collisionPoints)[i];
        if (contact->ownerNode != 0)
            contact->inContact = 0;
    }
    crashState = 0;
    crashTimer = 0.0f;
    prevCrashState = 0;
    linkedVehicle = 0;
    steerTorque = kVec3Zero;
}

int Bike::ApplyPendingRespawn(float dt)
{
    int result = Vehicle::ApplyPendingRespawn(dt);
    if (result)
        return result;
    if (crashState) {
        if (crashTimer != 0.0f && wrecker->hadContact) {
            crashTimer -= g_TrackGame->frameTime;
            if (crashTimer > crashGraceTime) {
                wrecker->hadContact = 0;
            } else if (crashTimer <= 0.0f) {
                if (crashTimer == 0.0f)
                    crashTimer = -0.1f;
                if (rearWheel->surfaceNormal.y > 0.866 || prevSpeed < 1.0f) {
                    ClearCrashState();
                    return 1;
                }
                if (crashTimer <= -2.0f) {
                    ClearCrashState();
                    return 1;
                }
            }
        }
        if (crashState == 0) {
            ClearCrashState();
            return 1;
        }
    }
    return 0;
}

float Bike::GetMaxSteerAngle()
{
    if (poseState == 10)
        return steerState->maxAngle;
    float limit = steerState->maxAngle -
              FastSqrt(prevSpeed / referenceSpeed * (steerState->maxAngle * steerState->maxAngle));
    limit = (0.0f > limit) ? 0.0f : limit;
    float maxAngle = steerState->maxAngle;
    return (maxAngle < limit) ? maxAngle : limit;
}

void Bike::UpdateLeanFromNormal(Vec3* forward, int updateLeanCos, Vec3* up)
{
    Vehicle::UpdateLeanFromNormal(forward, updateLeanCos, up);
    if (updateLeanCos) {
        rearWheel->leanCos = leanCos;
        frontWheel->leanCos = leanCos;
    }
}

static inline float BikeAbs(float x);   // defined below (slot 99 region)

static inline float BikeAbs(float x)
{
    if (x < 0.0f)
        x = -x;
    return x;
}

float Bike::GetLeanAngle()
{
    if (crashState == 0 && prevSpeed < leanSpeedThreshold)
        return savedRoll;
    float steerAngle = steerState->angle;
    float absSteer = (steerAngle < 0.0f) ? -steerAngle : steerAngle;
    float lean = leanAngle;
    if (absSteer < 0.52359878f)
        lean = lean - (leanAngle - savedRoll) * ((0.52359878f - absSteer) * 1.9098593f);
    return lean;
}

void Bike::UpdateAirborneState(int nowAirborne)
{
    if (crashState == 0) {
        if (airborne) {
            if (nowAirborne == 0 && landingLatched == 0) {
                wobbleTime = nowAirborne;
                Vehicle::UpdateAirborneState(nowAirborne);
                return;
            }
        } else if (nowAirborne) {
            wobbleStage = 1;
            wobbleSign = (savedRoll < 0.0f) ? -1.0f : 1.0f;
            wobbleOffset = angularVelocity.z;
        }
    }
    Vehicle::UpdateAirborneState(nowAirborne);
}

void Bike::RemoveFromRace()
{
    Vehicle::RemoveFromRace();
    ((D3DIMSoultreeObject*)riderCharacter->modelNode)->ClearScreenRects();
}

// Dot product in the operand order retail 0x0040a520 evaluates (y and x terms, then z).
static inline float BikeDotZ(const Vec3& a, const Vec3& b)
{
    return a.z * b.z + (a.x * b.x + a.y * b.y);
}

// The out-of-line subtraction (0x00421d00) and scale (0x005015b0)
// calls use the explicit-output providers in math/Math3D.h. Scoped result
// storage preserves each former returned temporary and its subsequent copy.

// 0x0040a520 (tier 3 reading).  Builds a world-space steering torque `torque`: a quarter of
// the force accumulator weightForce, turned by the front wheel's contact (offset x normalLoadVector) and by each
// active +0x5f8/+0x5fc contact (offset x the contact's axis scaled by the negative
// projection), or by wheelRadius * wheelForwardAxis while airborne.  Its body-space direction
// (projected on the wheel frame's axis, normalised) scales the per-axis gains into the
// integrator steerTorque; the integrator's length, signed by that axis, is the angle fed to
// the steer state unless the limit (0.785 rad) is reached, in which case the angle is
// clamped and the integrator reversed.  Returns the normalised projection.
// Near miss (1671/2272 strict). Retail keeps each contact's axis address in edi for the dot
// and the scale (the `axis` references) and lays out the zero arm first (`if (d >= 0)`:
// `test ah, 1; jne <scale>`), 447 -> 1667; base initialised where it is declared, 1671.
// The gain products are float locals gx/gy/gz, which VC6 keeps on the x87 stack while it
// scales each by the stored k, and the increment is a named `delta` (retail's copy through
// a temporary before the adds); `(len * stepTime) * sign` keeps retail's left-to-right
// product. 1671 -> 2080 and retail's 2272 bytes. In the left-contact-only arm `driven = 1`
// comes before the subtraction (retail sets ebx ahead of the call), 2112.
// Behaviour (tools/emu_cases/bike_steer_torque.py): both left-contact arms store
// point - nodePosition into `offset` (frame +0x20) and dot `base` (+0x38), like the right
// arms; the earlier `torque = ...; dot(torque)` reading differed in 140/600 runs. The row goes
// 92.50% -> 91.15% (match_one 2084/2272): the push/offset frame slots swap (declaration order inert).
// Left: the return temporary of the out-of-line operators and base swap slots (retail base
// 0x38, temporary 0x44), every cross product loads the multiplicand stored first (spin.x,
// push.x) second where VC6 loads it first (all 64 operand orders and all 64
// parenthesisations of a local cross helper compile the same), and the `test al, al` of the airborne test is scheduled earlier.
// Inert: the declaration order of push/base/torque/offset and len/result; push declared
// per branch (1555); spin, d or lenSq at function scope.
// Per component (session 14f, against VC6_PATTERN_CORPUS section 6): in the airborne
// cross retail loads spin.y before torque.z and torque.x but spin.x after torque.z and
// torque.y, so only spin.x acts like a directly stored frame word (rule 6). A
// component-wise or constructed spin gives 269, `torque = weightForce * 0.25f` 238, and
// `axis * radius` the base bytes.
float Bike::IntegrateSteerTorque()
{
    Vec3 push;
    Vec3 torque;
    Vec3 offset;
    float len;
    float result;
    torque.x = weightForce.x * 0.25f;
    torque.y = weightForce.y * 0.25f;
    torque.z = weightForce.z * 0.25f;
    Vec3 base = torque;
    int driven = 0;

    if (airborne) {
        Vec3 spin = frontWheel->wheelRadius * (const Vec3&)frontWheel->wheelForwardAxis;
        torque = CrossProduct(spin, torque);
        result = 0.0f;
    } else {
        if (frontWheel->inContact) {
            {
                Vec3 callResult;
                offset = *Vec3SubtractCall(&callResult, (const Vec3*)&frontWheel->worldPosition, (const Vec3*)&frontWheel->wheelCenter);
            }
            driven = 1;
            torque = CrossProduct(offset, (const Vec3&)frontWheel->normalLoadVector);
            frontWheel->contactState = 2;
            if (leftBarContact->inContact) {
                {
                    Vec3 callResult;
                    offset = *Vec3SubtractCall(&callResult, (const Vec3*)&leftBarContact->worldPosition, (const Vec3*)&frontWheel->wheelCenter);
                }
                const Vec3& axis = (const Vec3&)leftBarContact->surfaceNormal;
                float d = Vec3DotCall(&base, &axis);
                if (d >= 0.0f)
                    push = Vec3(0.0f, 0.0f, 0.0f);
                else {
                    Vec3 callResult;
                    push = *Vec3ScaleCall(&callResult, &axis, -d);
                }
                torque += CrossProduct(offset, push);
                leftBarContact->contactState = 2;
            } else if (rightBarContact->inContact) {
                const Vec3& axis = (const Vec3&)rightBarContact->surfaceNormal;
                float d = Vec3DotCall(&base, &axis);
                if (d >= 0.0f)
                    push = BikeVec3Call(0.0f, 0.0f, 0.0f);
                else {
                    Vec3 callResult;
                    push = *Vec3ScaleCall(&callResult, &axis, -d);
                }
                {
                    Vec3 callResult;
                    offset = *Vec3SubtractCall(&callResult, (const Vec3*)&rightBarContact->worldPosition, (const Vec3*)&frontWheel->wheelCenter);
                }
                torque += CrossProduct(offset, push);
                rightBarContact->contactState = 2;
            }
        } else if (leftBarContact->inContact) {
            driven = 1;
            {
                Vec3 callResult;
                offset = *Vec3SubtractCall(&callResult, (const Vec3*)&leftBarContact->worldPosition, (const Vec3*)&frontWheel->wheelCenter);
            }
            const Vec3& axis = (const Vec3&)leftBarContact->surfaceNormal;
            float d = Vec3DotCall(&base, &axis);
            if (d >= 0.0f)
                push = BikeVec3Call(0.0f, 0.0f, 0.0f);
            else {
                Vec3 callResult;
                push = *Vec3ScaleCall(&callResult, &axis, -d);
            }
            torque = CrossProduct(offset, push);
            leftBarContact->contactState = 2;
        } else if (rightBarContact->inContact) {
            driven = 1;
            const Vec3& axis = (const Vec3&)rightBarContact->surfaceNormal;
            float d = Vec3DotCall(&base, &axis);
            if (d >= 0.0f)
                push = BikeVec3Call(0.0f, 0.0f, 0.0f);
            else {
                Vec3 callResult;
                push = *Vec3ScaleCall(&callResult, &axis, -d);
            }
            {
                Vec3 callResult;
                offset = *Vec3SubtractCall(&callResult, (const Vec3*)&rightBarContact->worldPosition, (const Vec3*)&frontWheel->wheelCenter);
            }
            torque = CrossProduct(offset, push);
            rightBarContact->contactState = 2;
        } else {
            result = 0.0f;
            goto integrate;
        }
        float lenSq = Vec3DotCall(&torque, &torque);
        if (lenSq == 1.0f) {
            len = 1.0f;
        } else {
            len = (float)sqrt(lenSq);
            if (len <= 0.001f) {
                result = 0.0f;
                goto integrate;
            }
        }
        offset = modelNode->WorldToLocalDirection(torque);
        float d = BikeDotZ(offset, ((SteeringControl*)frontWheel->ownerRef)->axis);
        if (d < 0.0f)
            d = -d;
        result = d / len;
        float gx = offset.x * steerTorqueGains.x;
        float gy = offset.y * steerTorqueGains.y;
        float gz = offset.z * steerTorqueGains.z;
        float k = result * stepTime;
        Vec3 delta = BikeVec3Call(gx * k, gy * k, gz * k);
        steerTorque += delta;
    }
integrate:
    float sign = -1.0f;
    if (BikeDotZ(steerTorque, ((SteeringControl*)frontWheel->ownerRef)->axis) >= 0.0f)
        sign = 1.0f;
    float lenSq = Vec3DotCall(&steerTorque, &steerTorque);
    if (lenSq == 1.0f)
        len = 1.0f;
    else
        len = (float)sqrt(lenSq);
    float angle = (len * stepTime) * sign;
    if (BikeAbs(angle + steerState->angle) < 0.785f) {
        steerState->AddAngle(angle, poseNode);
        *(BikeVec3ScaleAssign*)&steerTorque *= 0.99f;
        return result;
    }
    if (BikeAbs(steerState->angle) < 0.785f) {
        steerState->SetAngle((steerState->angle < 0.0f ? -1.0f : 1.0f) * 0.7851f, poseNode);
        float decay = -0.02f;
        if (!driven)
            decay = -0.1f;
        *(BikeVec3ScaleAssign*)&steerTorque *= decay;
        return result;
    }
    steerState->AddAngle(angle, poseNode);
    *(BikeVec3ScaleAssign*)&steerTorque *= 0.99f;
    return 0.0f;
}

void Bike::ClampSubStepsOnCrash(int* steps, float frame)
{
    if (UpdateCrashState(stepTime, 0, 0)) {
        *steps = 1;
        stepRemainder = 0.0f;
    } else if (*steps == 1 && stepRemainder <= 0.0001f) {
        SelectRiderPose(frame);
    }
}

// Slot 91: per-step drive/lateral force.  Builds a force from throttle and
// wheel state, turns the velocity toward the heading, applies the force
// through the transform, then decays the accumulated lean terms.
void Bike::ApplyAirControl()
{
    float dt = stepTime * 0.83f;
    float leanForce = controlResponse[1] * controlInput.y * dt;
    Vec3 force;
    if (motionActive)
        force = Vec3(leanForce * 0.5f, 0.0f, 0.0f);
    else
        force = Vec3(leanForce, controlInput.x * stepTime * -0.2f, 0.0f);
    if (crossoverPose && rearWheel->penetration < -2.0f) {
        if (brakeGyro && rearWheel->rampLevel > 0.0f)
            force.x += dt * rearWheel->rampLevel;
        if (gasGyro && throttleOn && engineState->throttleFraction > 0.0f && !driveDisengaged)
            force.x -= dt * engineState->throttleFraction;
        float speed = linearSpeed;
        float inv = 1.0f / speed;
        Vec3* heading = &scratchVector;
        *heading = Vec3(inv * velocity.x, inv * velocity.y, inv * velocity.z);
        float headingDot = BikeDot(&savedForward, heading);
        if (headingDot > 0.55f && headingDot < 0.984f) {
            // steer the velocity toward the lean plane
            scratchVector2 = Vec3(scratchVector.z, 0.0f, -heading->x);
            float side = (poseParam < 0.5f) ? 1.0f : -1.0f;
            float misalignment = (1.0f - headingDot) * 3.41296911f;
            float deflection = side * (misalignment * linearSpeed * 0.075f) * stepTime;
            velocity += scratchVector2 * deflection;
            velocity *= linearSpeed / (deflection + linearSpeed);
            // Component copies: retail loads y, x and z once and squares the registers.
            float y = velocity.y;
            float x = velocity.x;
            float z = velocity.z;
            float lenSq = y * y + x * x;
            lenSq += z * z;
            linearSpeed = (lenSq == 1.0f) ? 1.0f : (float)sqrt(lenSq);
        }
    }
    float mag = BikeMagnitude(force);
    if (_finite(mag) && ((mag < 0.0f) ? -mag : mag) >= 0.0001f) {
        // force is normalized in place (retail writes the unit vector back into its
        // slot; an inline helper taking Vec3& flips the operand order of the
        // heading dot above) and the pivot is read through a reference
        float lenSq = BikeDot(&force, &force);
        if (lenSq == 0.0f) {
            force = kVec3Zero;
        } else {
            float invLen = FastInvSqrt(lenSq);
            force *= invLen;
        }
        const Vec3& pivot = rotationPivot;
        modelNode->RotateAboutPoint(pivot, force, mag);
    }
    // operator*= keeps the wobbleStage load below the decay stores
    angularVelocity *= 0.9f;
    // wobble: ramps a short-lived oscillation on angularVelocity.z (cnt 1..2)
    float elapsed = wobbleTime + stepTime;
    int cnt = wobbleStage;
    wobbleTime = elapsed;
    if (cnt > 0 && cnt <= 2) {
        float sgn = (bodyRoll < 0.0f) ? -1.0f : 1.0f;
        float rollRate = invStepTime * bodyRoll;
        if (rollRate < 0.0f)
            rollRate = -rollRate;
        float cube = elapsed * elapsed * elapsed * 0.357792467f;
        if (cube < rollRate)
            rollRate = cube;
        angularVelocity.z = sgn * rollRate + wobbleOffset;
        wobbleOffset = wobbleOffset * 0.9f;
        if (sgn != wobbleSign) {
            wobbleStage = cnt + 1;
            if (wobbleStage > 2)
                wobbleStage = 1;
            wobbleSign = sgn;
            wobbleOffset = angularVelocity.z;
            wobbleTime = elapsed * 0.5f;
        }
    }
}

static inline Vec3 BikeOolSub(const Vec3& a, const Vec3& b)
{
    return Vec3(a.x - b.x, a.y - b.y, a.z - b.z);
}
static inline Vec3 BikeOolAdd(const Vec3& a, const Vec3& b)
{
    return Vec3(a.x + b.x, a.y + b.y, a.z + b.z);
}
static inline Vec3 BikeOolHalf(const Vec3& v)
{
    return Vec3(v.x * 0.5f, v.y * 0.5f, v.z * 0.5f);
}

// Slot 46: focus/anchor point of the bike in local space.  Airborne or flagged
// bikes return the stored anchor (rotationPivot); otherwise it is the front
// wheel position (slideAngle != 0) or a blend toward the rear wheel, relative to the
// body, mapped through the transform.
Vec3* Bike::ComputeRotationPivot(Vec3* out, float slideAngle)
{
    if (airborne || pointsTouching) {
        *out = rotationPivot;
        return out;
    }
    if (wheelsInContact == 2) {
        if (slideAngle != 0.0f) {
            *out = modelNode->WorldToLocalDirection(scratchVector = (const Vec3&)frontWheel->worldPosition - position);
            return out;
        } else if (rearWheel->driveShare < 0.9f) {
            float rearBias = rearWheel->driveShare - 0.4f;
            if (!(rearBias > 0.0f))
                rearBias = 0.0f;
            Vec3 span = (const Vec3&)rearWheel->worldPosition - (const Vec3&)frontWheel->worldPosition;
            Vec3 anchor = span * rearBias + (const Vec3&)frontWheel->worldPosition;
            *out = modelNode->WorldToLocalDirection(scratchVector = anchor - position);
            return out;
        } else {
            // the midpoint chain goes through the out-of-line Vec3 constructor;
            // a separate statement lets the transform's result reuse a dead
            // temporary slot
            scratchVector = BikeOolSub(BikeOolAdd(BikeOolHalf(
                BikeOolSub((const Vec3&)rearWheel->worldPosition, (const Vec3&)frontWheel->worldPosition)), (const Vec3&)frontWheel->worldPosition), position);
            *out = modelNode->WorldToLocalDirection(scratchVector);
            return out;
        }
    } else {
        // named rear/front references give retail's register pair for the
        // wheel positions; the half vector is built with the out-of-line
        // constructor and the sum/difference go through the out-of-line
        // operators, all as temporaries of one statement
        const Vec3& rear = (const Vec3&)rearWheel->worldPosition;
        const Vec3& front = (const Vec3&)frontWheel->worldPosition;
        scratchVector = (const Vec3&)frontWheel->worldPosition + BikeOolHalf(BikeOolSub(rear, front)) - position;
        *out = modelNode->WorldToLocalDirection(scratchVector);
        return out;
    }
}

// Moves a stored value toward zero by 1.5 * delta without crossing zero.
static inline void BikeCancelToward(float* value, const float& delta)
{
    if (delta > 0.0f) {
        if (*value < 0.0f) {
            float moved = delta * 1.5f + *value;
            if (0.0f < moved)
                moved = 0.0f;
            *value = moved;
        }
    } else if (*value > 0.0f) {
        float moved = delta * 1.5f + *value;
        if (0.0f > moved)
            moved = 0.0f;
        *value = moved;
    }
}

// Scales a vector by k (slot 92 scales the local axis by the lean error, then by 1/dt).
static inline Vec3 BikeScale92(const Vec3& v, float k)
{
    Vec3 r;
    r.x = v.x * k;
    r.y = v.y * k;
    r.z = v.z * k;
    return r;
}

// Slot 92: steering-torque limiter.  Derives a target steering angle from
// speed/lean terms, clamps it (rider lean, maxLeanAngle), computes the residual
// vs the current angle (slot 57) and applies a corrective force through the
// transform, then bleeds off the accumulated lean impulses.
// RotateAboutPoint takes the pivot (*point) first and the local axis second, as retail
// passes them.  Retail reads each cancel delta from scratchVector2 in place (by reference).
// Byte-exact: the error goes through a float local (retail stores leanError before reserving
// _finite's argument), the cancel clamp is written `0.0f > n`, and both scales go through
// BikeScale92.  Tried: BikeAbsRef in the condition, az/ay/ax locals, explicit t/r scale.
void Bike::ApplyLeanCorrection(const Vec3* worldDir, const Vec3* point)
{
    float target = (steerState->angle * 0.05f + turnRate * 0.2f) * wheelForwardAlignment;
    targetLeanAngle = target;
    if (target < 0.0f)
        target = -target;
    if (driveSlideAngle != 0.0f) {
        float lim = ((driveSlideAngle < 0.0f) ? -1.0f : 1.0f) * 0.087f;
        float absLim = (lim < 0.0f) ? -lim : lim;
        if (target < absLim)
            targetLeanAngle = lim;
    }
    if (target > maxLeanAngle) {
        if (targetLeanAngle < 0.0f)
            targetLeanAngle = -maxLeanAngle;
        else
            targetLeanAngle = maxLeanAngle;
    }
    float err = GetLeanAngle() - targetLeanAngle;
    leanError = err;
    if (_finite(leanError) && BikeAbs(leanError) >= 0.0001f) {
        int errSign = (leanError < 0.0f) ? -1 : 1;
        int steerSign = (bodyRoll < 0.0f) ? -1 : 1;
        float lim = maxLeanRate;
        if (errSign == steerSign)
            lim = lim * 0.8f;
        float mag = BikeAbs(leanError);
        mag = mag * invStepTime;
        if (mag > lim)
            leanError = ((leanError < 0.0f) ? -1.0f : 1.0f) * stepTime * lim;
        if (anyWheelInContact) {
            Vec3 localAxis = modelNode->WorldToLocalDirection(*worldDir);
            if (((localAxis.z < 0.0f) ? -localAxis.z : localAxis.z) > 0.001f
                || ((localAxis.y < 0.0f) ? -localAxis.y : localAxis.y) > 0.001f
                || ((localAxis.x < 0.0f) ? -localAxis.x : localAxis.x) > 0.001f) {
                modelNode->RotateAboutPoint(*point, localAxis, leanError);
                Vec3 scaled = BikeScale92(localAxis, leanError);
                scratchVector2 = BikeScale92(scaled, invStepTime);
                BikeCancelToward(&angularVelocity.x, scratchVector2.x);
                BikeCancelToward(&angularVelocity.y, scratchVector2.y);
                BikeCancelToward(&angularVelocity.z, scratchVector2.z);
            }
        }
    }
}

void Bike::SaveBodyOrientation(int)
{
    if (crossoverPose == 0 && motionActive == 0) {
        savedForward = bodyForward;
        savedUp = bodyUp;
        savedYaw = bodyYaw;
        savedPitch = bodyPitch;
        savedRoll = bodyRoll;
        savedSinRoll = bodySinRoll;
        savedCosRoll = bodyCosRoll;
        savedCosPitch = bodyCosPitch;
        savedSinPitch = bodySinPitch;
    } else {
        poseNode->GetAxesIn(0, &savedForward, &savedUp);
        OrientationAnglesFromVectors(savedForward, savedUp, &savedYaw, &savedPitch, &savedRoll,
                            &savedSinRoll, &savedCosRoll, &savedCosPitch, &savedSinPitch);
    }
    int mode = wrecker->wreckState;
    if (mode == 0 || mode == 1) {
        Matrix4 tmp;
        modelNode->GetMatrixIn(0, &tmp);
        riderCharacter->modelNode->SetMatrixIn(0, &tmp);
    }
}

// Steps the drive slide angle back toward zero.  Retail expands this twice in slot 61,
// once per decay path (inferred from the bytes: the two copies are identical).  It takes
// the bike and reads the members in place, counts the step down before the sign test and
// adds the step in each arm: VC6 hoists the shared add above the branch, and only this
// form schedules the decrement between the add and the status save as retail does.  The
// reference-parameter helper and the forms that decrement inside the arms either keep
// the old angle on the stack or move the decrement between `test ah, 1` and its `jne`,
// where it clobbers the flags (a VC6 scheduling miscompile, never acceptable).
static inline void BikeDecayDriveSlide(Bike* bike)
{
    --bike->driveSlideStepsLeft;
    if (bike->driveSlideAngle < 0.0f) {
        bike->driveSlideAngle += bike->driveSlideAngleStep;
        if (bike->driveSlideAngle > 0.0f || bike->driveSlideStepsLeft < 0)
            bike->driveSlideAngle = 0.0f;
    } else {
        bike->driveSlideAngle += bike->driveSlideAngleStep;
        if (bike->driveSlideAngle < 0.0f || bike->driveSlideStepsLeft < 0)
            bike->driveSlideAngle = 0.0f;
    }
}

float Bike::ComputeSlideAngle(float threshold)
{
    float result = 0.0f;
    if (allWheelsInContact) {
        Tire* rear = rearWheel;
        if (rear->tangentSpeed > 7.0f && rear->tangentSin >= 0.0001f && frontWheel->tangentSin < 0.5f) {
            Vec3 slipAxis;
            // Parenthesised products as in Math3D CrossProduct, and the square magnitude in
            // QuerySquareMagnitude's z + (x + y) shape: retail's operand order (inferred
            // from the bytes; each of the four ComputeSlideAngle forms below is required).
            slipAxis.x = (rear->frictionDirection.z * rear->rollDirection.y)
                         - (rear->frictionDirection.y * rear->rollDirection.z);
            slipAxis.y = (rear->frictionDirection.x * rear->rollDirection.z)
                         - (rear->frictionDirection.z * rear->rollDirection.x);
            slipAxis.z = (rear->frictionDirection.y * rear->rollDirection.x)
                         - (rear->frictionDirection.x * rear->rollDirection.y);
            scratchVector = slipAxis;
            Vec3& v = scratchVector;   // retail reads the copy back through its address
            float lenSq = v.z * v.z + (v.x * v.x + v.y * v.y);
            if (lenSq != 1.0f) {
                float len = (float)sqrt(lenSq);
                if (len < 0.4795f) {
                    len = (float)asin(len);
                    if (_finite(len)) {
                        float sign = (scratchVector.y < 0.0f) ? -1.0f : 1.0f;
                        float cap = stepTime * 0.8f;
                        float clamped = (len < cap) ? len : cap;
                        // Sign first, then scaled: retail keeps the clamped length on the
                        // stack under the sign (`fxch; fmul st(1)`), which `sign * clamped`,
                        // BikeMin, an if-clamp of len and the ternary sign stored straight to
                        // result (12 spellings) do not give (inferred from the bytes).
                        result = sign;
                        result *= clamped;
                        float mag = (result < 0.0f) ? -result : result;
                        if (threshold > mag)
                            result = 0.0f;
                    }
                }
            }
        }
    }
    if (allWheelsInContact) {
        Tire* rear = rearWheel;
        if (rear->driveShare < 0.9f && rear->driveMagnitude > 0.0f) {
            // The parentheses are VC6 /O2 reassociation barriers: without them it factors
            // hw + hw*c into hw*(c + 1) and reorders both products, and the drive slide and its
            // step differ from retail by an ulp at 24-bit (emu case bike_compute_slide_angle).
            // Retail's body evaluates in this source order.
            float halfWheelBase = wheelBase * 0.5f;
            float slide = halfWheelBase + (halfWheelBase * rear->driveShareComplement);
            slide = (((slide * invInertia.y) * stepTime) * rear->driveShareComplement) * rear->driveMagnitude;
            // A copy, then the conditional negate: retail homes |lean| after the fchs, not
            // before it (inferred from the bytes; the in-place negate and BikeAbs store early).
            float lean = leanAngle;
            float absLean = lean < 0.0f ? -lean : lean;
            if (absLean > 0.005f) {
                slide *= 32.0f;
                slide = BikeMin(slide, 1.57f);
                float leanFactor = absLean * 5.0f;
                leanFactor = BikeMin(leanFactor, 1.5f);
                slide = (slide * stepTime) * leanFactor;
                // An if/else rather than a ternary: retail rereads driveSlideAngle from memory for
                // the step (inferred from the bytes; the ternary kept the 80-bit value and
                // differed from retail at 53-bit precision).
                if (leanAngle < 0.0f)
                    driveSlideAngle = -slide;
                else
                    driveSlideAngle = slide;
                driveSlideAngleStep = (fixedStepTime * -1.333f) * driveSlideAngle;
                FloatToIntFistp(0.75f / fixedStepTime - 0.5f, &driveSlideStepsLeft);
            } else {
                driveSlideAngle = 0.0f;
            }
        } else if (driveSlideAngle != 0.0f) {
            BikeDecayDriveSlide(this);
        }
    } else if (anyWheelInContact == 0 || driveSlideAngle == 0.0f) {
        driveSlideAngle = 0.0f;
    } else {
        BikeDecayDriveSlide(this);
    }
    if (driveSlideAngle != 0.0f)
        return driveSlideAngle;
    return result;
}

int Bike::ClassifyGroundContact(float slideAngle)
{
    if (frontWheelLifted)
        return 2;
    if (anyWheelInContact && crashState == 0) {
        if (allWheelsInContact || turnRate != 0.0f || slideAngle != 0.0f)
            return 1;
        if (rearWheel->inContact) {
            if (frontWheel->penetration > -5.2f)
                return 3;
        } else if (frontWheel->inContact) {
            if (rearWheel->penetration > -5.2f)
                return 1;
        }
    }
    return 0;
}

void Bike::ApplyLaunchImpulse(float arg)
{
    if (smoothedVerticalAccel <= 5.0f || arg == 0.0f)
        return;
    Tire* rear = rearWheel;
    if (rear->shockEngaged == 0 && frontWheel->shockEngaged == 0)
        return;
    arg = (controlInput.y - prevControlInput.y) / arg;
    if (controlInput.y <= 0.4f || arg <= 11.0f)
        return;
    float impulse = smoothedVerticalAccel * 0.6f;
    impulse = BikeMin(impulse, 100.0f);
    impulse = impulse * arg * 5.0f;
    impulse = BikeMin(impulse, 10000.0f);
    if (rear->shockEngaged && rear->tangentSpeed > 30.0f) {
        rear->rotatingShock->impulseScale = impulse;
        return;
    }
    Tire* front = frontWheel;
    if (front->shockEngaged && front->tangentSpeed > 30.0f)
        front->inlineShock->impulseScale = impulse;
}

Vec3* Bike::GetContactGroundNormal(Vec3* out)
{
    if (wheelsInContact == 0) {
        *out = (const Vec3&)rearWheel->surfaceNormal;
        return out;
    }
    if (frontWheel->inContact != 0) {
        if (rearWheel->inContact != 0) {
            *out = BikeNormalized(((const Vec3&)frontWheel->surfaceNormal + (const Vec3&)rearWheel->surfaceNormal) * 0.5f);
            return out;
        }
        *out = (const Vec3&)frontWheel->surfaceNormal;
        return out;
    }
    *out = (const Vec3&)rearWheel->surfaceNormal;
    return out;
}

void Bike::SimulateFrame(float dt)
{
    Vehicle::SimulateFrame(dt);
    UpdateRiderPose(dt);
}

float Bike::EffectiveLoadWeight()
{
    return loadWeight;
}

float Bike::GetDriveShareScale(float)
{
    return 1.05f - controlInput.y * 0.25f;
}

void Bike::EndMotion()
{
    if (crossoverPose == 0 && motionActive == 0)
        return;
    poseNode->GetAxesIn(0, &savedForward, &savedUp);
    modelNode->SetAxesIn(0, &savedForward, &savedUp, 1, 0);
    D3DIMSoultreeCharacter::ApplyRestPose();
    motionActive = 0;
    LoadBodyAxes();
    OrientationAnglesFromVectors(bodyForward, bodyUp, &bodyYaw, &bodyPitch, &bodyRoll,
                        &bodySinRoll, &bodyCosRoll, &bodyCosPitch, &bodySinPitch);
    savedForward = bodyForward;
    savedUp = bodyUp;
    savedYaw = bodyYaw;
    savedPitch = bodyPitch;
    savedRoll = bodyRoll;
    savedSinRoll = bodySinRoll;
    savedCosRoll = bodyCosRoll;
    savedCosPitch = bodyCosPitch;
    savedSinPitch = bodySinPitch;
    crossoverPose = 0;
    if (controlInput.x <= 0.0f) {
        if (controlInput.x < -0.9f)
            steerPoseState = 2;
        else if (controlInput.x > -0.032f)
            steerPoseState = 1;
        else
            steerPoseState = 3;
    } else {
        if (controlInput.x > 0.9f)
            steerPoseState = 4;
        else if (controlInput.x < 0.032f)
            steerPoseState = 1;
        else
            steerPoseState = 5;
    }
    for (int i = 0; i < wheelCount; i++)
        wheelList[i]->UpdateAttachment();
}

int Bike::IsWrecking()
{
    if (crashState && wrecker->wreckState)
        return 1;
    return 0;
}

int Bike::CheckMotionComplete()
{
    if (crashState == 0 && motionIndex >= 0 && motionActive && riderCharacter->motionStopped)
        return 1;
    return 0;
}

float Bike::ComputeWheelForwardAlignment()
{
    float alignment = BikeDot(&savedForward, (const Vec3*)&rearWheel->rollDirection);
    if (alignment < 0.0f)
        alignment = -alignment;
    return alignment;
}

Vec3* Bike::GetPivotAndForwardAxis(Vec3* out, Vec3* pos)
{
    *pos = modelNode->WorldToLocalPoint((const Vec3&)rearWheel->worldPosition);
    *out = BikeNormalized((const Vec3&)frontWheel->worldPosition - (const Vec3&)rearWheel->worldPosition);
    return out;
}

static inline float BikeAbsRef(const float& x)
{
    float r = x;
    if (r < 0.0f)
        r = -r;
    return r;
}

int Bike::ShouldRefreshContacts(int value)
{
    if (value)
        return BikeAbsRef(savedRoll) > 0.2618f;
    return BikeAbsRef(savedRoll) > 0.2618f || BikeAbsRef(savedPitch) > 1.05f;
}

int Bike::IsRiderPoseLocked()
{
    if (crashState || motionActive)
        return 1;
    return 0;
}

float Bike::ApplySteerRate()
{
    if (crashState == 0) {
        float angle = steerRate * stepTime;
        steerState->AddAngle(angle, poseNode);
        return 1.0f;
    }
    return 1.0f - IntegrateSteerTorque();
}

// Slot 93: 0x00464e90, the shared empty body.
void Bike::InitForceFeedback()
{
}

void Bike::InitControlResponses()
{
    controlResponse[0] = 0.675f;
    crossupScale = 1.0f;
    controlResponse[1] = 1.0f;
    controlResponse[2] = 1.0f;
    controlResponse[3] = 1.0f;
    controlResponse[4] = 1.0f;
    controlResponse[5] = 1.0f;
}
