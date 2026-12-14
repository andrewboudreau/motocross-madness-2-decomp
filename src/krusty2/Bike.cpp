// Bike.cpp
//
// The motorbike on the vehicle: its collision response and crash tests, the rider's poses,
// the loader that builds the bike, the rider and the wheels, and the bike's own steering,
// air control and lean correction.
#include "TrackGameGlobal.h"
#include <float.h>
#include <math.h>
#include <string.h>
#include "Bike.h"
#include "CollisionObject.h"
#include "CollisionOwnerType.h"
#include "SoultreePhysicsObject.h"
#include "CollisionPoint.h"
#include "Tire.h"
#include "Terrain.h"
#include "Wrecker.h"
#include "TrackGame.h"
#include "Suspension.h"
#include "ParticleEmitters.h"
#include "LightEmitter.h"
#include "CarProcedural.h"
#include "CollisionCharacter.h"
#include "FloatToIntFistp.h"
#include "GearRatios.h"

// A Vec3 built by the out-of-line constructor, at three of IntegrateSteerTorque's zero
// pushes and for the integrator's step.
//! codegen: the constructor is called, not expanded -> BIKE.md#integratesteertorque
struct BikeVec3Call : Vec3 {
    BikeVec3Call(float x_, float y_, float z_);
};

BikeVec3Call::BikeVec3Call(float x_, float y_, float z_)
{
    x = x_;
    y = y_;
    z = z_;
}

// What ApplyCollisionEvent reads of the collision object, the event and the other party.
struct BikeContactSet {         // the bike's collision object after a hit
    char pad_0x00[0xA0];
    Vec3 hitPoint;              // where the hit is
    Vec3 hitNormal;             // the surface normal there
};
struct BikeCollisionEvent {
    char pad_0x00[0x60];
    Vehicle* otherBody;         // the other party
};
// The body of a kind 0x3ea party, a PhysicsRigidBody (ConstraintMethodCollisionModel
// +0xc4): the slots before GetWorldAngularVelocity give it its place in the table.
//! codegen: kept; PhysicsRigidBody in its place reshapes ApplyCollisionEvent -> NAMING.md#remaining-views-w6-t4
struct BikeBodyObj {
    // PhysicsRigidBody's slots before GetWorldAngularVelocity, by name only (none is called).
    virtual void DeletingDestructor(); virtual void AddRef(); virtual void Release();
    virtual void GetRefCount(); virtual void Disable(); virtual void Enable();
    virtual void OnDisable(); virtual void OnEnable(); virtual void SetRenderContext();
    virtual void PreTick(); virtual void Tick(); virtual void Step();
    virtual void PrepareGeometry(); virtual void RenderPre3D(); virtual void Render3D();
    virtual void RenderPost3D(); virtual void SetPaused(); virtual void OnDeactivate();
    virtual void OnActivate(); virtual void OnInputEvent(); virtual void OnChar();
    virtual void OnKeyDown(); virtual void OnControlRelease(); virtual void OnControlPress();
    virtual void OnNetworkMessage(); virtual void AttachRenderContext();
    virtual void MarkPendingRelease(); virtual void SetName(); virtual void SetNode();
    virtual void SetMass(); virtual void SetInertia(); virtual void UnknownVirtualSlot31();
    virtual void UnknownVirtualSlot32(); virtual void SetInitialVelocity();
    virtual void SetInitialAngularVelocity(); virtual void SyncActiveWithEnabled();
    virtual void AddWorldForceAtWorldPoint(); virtual void AddWorldForce();
    virtual void AddWorldTorque(); virtual void AddLocalForceAtLocalPoint();
    virtual void AddLocalForce(); virtual void AddLocalTorque();
    virtual void GetLocalVelocity();
    virtual Vec3* GetWorldAngularVelocity(Vec3* out);
    char pad_0x004[0x150];
    Vec3 currentPoint;
    char pad_0x160[0x0c];
    Vec3 angularVelocity;       // ApplyCollisionEvent's otherAngVel
    float mass;                 // PhysicsBody mass
    float invMass;
    char pad_0x180[0x50];
    float invInertiaXX;         // the inverse inertia's diagonal
    char pad_0x1d4[0x10];
    float invInertiaYY;
    char pad_0x1e8[0x10];
    float invInertiaZZ;
    char pad_0x1fc[0x2c];
    Vec3 localCenter;           // mapped through node for the contact arm
    SoultreeObject* node;
    char pad_0x238[4];
    Vec3 previousPoint;
};
struct BikeKindInfo {           // the kind 0x3ea party's contact record
    char pad_0x00[0x24];
    float fraction;             // how far the contact lies from previousPoint toward currentPoint
};
struct BikeKindParty {          // other party of kind 0x3ea
    char pad_0x00[0x5c];
    BikeKindInfo* kind;
    char pad_0x60[0x64];
    BikeBodyObj* body;
};

// The bike's response to a collision. eventKind says what the other party is: another
// bike (100), a physics object (0x68), a car (0x69), a constraint body (0x3ea), a character
// (0x2711) or a static body (the rest); unknown kinds are ignored, and 0x3e8 only takes
// the static impulse. A party with a body goes to the body solver, which also wakes another
// bike or object and updates its speed; the rest go to the static solver, and a bike that
// has all but stopped then stops. Against another bike the impulse is scaled by the
// contact's angle from the heading, and when one is more than 1.5 above the other the
// lower one is linked to it for the crash test. Kinds 100, 0, 1, 0x66 and 0x6a throw
// sparks. Then the bikes test for a crash.
//! nonmatching -> BIKE.md#applycollisionevent
void Bike::ApplyCollisionEvent(int notify, int eventKind, void* event)
{
    float impulse;              // the solver's impulse, for UpdateCrashState
    Vec3 angScale;              // per-axis angular response scale (1,1,1 for static parties)
    Vec3 otherWorldAngVel;      // other party's world angular velocity
    Vec3 otherInvInertia;       // other party's inverse inertia diagonal (its shape's while crashed)
    Vec3 otherArm;              // contact point relative to the other party
    Vec3 arm;                   // contact point relative to our centre of mass
    Vec3 blend;                 // kind 0x3ea: other point interpolated by its kind info
    Vec3 tmp;
    float otherInvMass;         // other party's invMass (0 for static parties)
    int hasBody = 0;
    int notifyOther = 0;
    float impulseScale = 1.0f;  // angle-based response scale (kind 100)
    Vehicle* other = NULL;
    int otherNode;              // other party's scene node, passed as an int
    Vec3* otherVel;             // other party's velocity
    Vec3* otherAngVel;          // other party's body-frame angular velocity, or 0
    Vec3 staticArm;             // kind 0x3e8's contact arm

    switch (eventKind) {
    case kOwnerBike: {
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
    case kOwnerPhysicsBody:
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
    case kOwnerWrecker:
        break;
    case 0:
    case 1:
    case kOwnerUnknown102:
    case kOwnerCourseObject:
        angScale = Vec3(1.0f, 1.0f, 1.0f);
        hasBody = 0;
        if (particleManager && (particleManager->isEnabled)) {
            sparkEmitter->SetPosition(
                reinterpret_cast<const ParticleVec3&>(((BikeContactSet*)collisionObject)->hitPoint));
            sparkEmitter->launchVelocity = ParticleVec3(0.0f, 12.0f, 0.0f);
            sparkEmitter->burstPending = 1;
        }
        break;
    case kOwnerCar: {
        CarProcedural* car = (CarProcedural*)((BikeCollisionEvent*)event)->otherBody;
        otherNode = (int)car->carModel;
        otherWorldAngVel = kVec3Zero; otherInvInertia = kVec3Zero; otherArm = kVec3Zero;
        angScale = Vec3(1.0f, 1.0f, 1.0f);
        otherInvMass = 0.0f;
        otherVel = (Vec3*)&car->pathVelocity;
        otherAngVel = NULL;
        hasBody = 1;
        break;
    }
    case kOwnerVegetation: {
        staticArm = ((BikeContactSet*)collisionObject)->hitPoint - centerOfMass;
        ApplyStaticContactImpulse(&((BikeContactSet*)collisionObject)->hitNormal, &velocity, &staticArm,
                            &angScale, 0x3e8, 0, &impulse);
        return;
    }
    case kOwnerVegetationHull:
        angScale = Vec3(1.0f, 1.0f, 1.0f);
        hasBody = 0;
        break;
    case kOwnerConstraintModel: {
        BikeKindParty* other = (BikeKindParty*)((BikeCollisionEvent*)event)->otherBody;
        BikeKindInfo* kind = other->kind;
        otherWorldAngVel = *other->body->GetWorldAngularVelocity(&tmp);
        otherVel = &blend;
        otherAngVel = &other->body->angularVelocity;
        // the other party's point, between its previous and current point by the contact's
        // fraction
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
    case kOwnerCharacter: {
        CollisionCharacter* character = (CollisionCharacter*)((BikeCollisionEvent*)event)->otherBody;
        otherNode = (int)character->modelNode;
        otherWorldAngVel = kVec3Zero; otherInvInertia = kVec3Zero; otherArm = kVec3Zero;
        angScale = Vec3(1.0f, 1.0f, 1.0f);
        otherInvMass = 0.0f;
        otherVel = &character->nodeVelocity;
        otherAngVel = NULL;
        hasBody = 1;
        break;
    }
    default:
        return;
    }

    arm = ((BikeContactSet*)collisionObject)->hitPoint - centerOfMass;
    if (hasBody) {
        // the solver does not push a car, a constraint body or a character
        int otherVelOrNull = (int)otherVel;
        if (eventKind == kOwnerCharacter || eventKind == kOwnerCar || eventKind == kOwnerConstraintModel)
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
        // the velocity of the contact point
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

// The bike's hit callbacks, which LoadBike installs on its collision object: the first
// when the bike hits something, the second when something hits it. The first records the
// other party's kind and passes the hit to ApplyCollisionEvent, with a crash test when the
// bike can crash and the kind is not 0x3e8. A spawn-protected bike only takes kinds 0x66,
// 0x3e9 and 0x6a; kind 0x65 and a spawn-protected bike's hit (0x64) are ignored. The second
// passes the rest on to the first, except kinds 0x64, 0x65 and 0x68 and any hit on a
// spawn-protected bike.
void BikeCollisionCallback(CollisionObject* self, CollisionObject* other);

void BikeCollisionCallback(CollisionObject* self, CollisionObject* other)
{
    Vehicle* vehicle = (Vehicle*)self->ownerObject;
    int kind = other->ownerType;
    vehicle->lastCollisionType = kind;
    if (!vehicle->IsSpawnProtected() || kind == kOwnerUnknown102 || kind == kOwnerVegetationHull || kind == kOwnerCourseObject) {
        if (kind == kOwnerBike) {
            if (((Vehicle*)other->ownerObject)->IsSpawnProtected())
                return;
        } else if (kind == kOwnerWrecker) {
            return;
        }
        vehicle->ApplyCollisionEvent(vehicle->CanCrash() && kind != kOwnerVegetation ? 1 : 0, kind, other);
    }
}

void BikeStaticCollisionCallback(CollisionObject* self, CollisionObject* other);

void BikeStaticCollisionCallback(CollisionObject* self, CollisionObject* other)
{
    Vehicle* vehicle = (Vehicle*)self->ownerObject;
    int kind = other->ownerType;
    if (!vehicle->IsSpawnProtected() && kind != kOwnerBike && kind != kOwnerWrecker && kind != kOwnerPhysicsBody)
        BikeCollisionCallback(self, other);
}

// v at unit length (v itself when it already is).
//! codegen: the ground-normal and pivot callers pass operator temporaries -> BIKE.md#vector-helpers
static inline Vec3 BikeNormalized(const Vec3& v)
{
    float lenSq = v.y * v.y + v.x * v.x;
    lenSq += v.z * v.z;
    if (lenSq == 1.0f)
        return v;
    float invLen = FastInvSqrt(lenSq);
    return v * invLen;
}

// *v scaled to unit length in place (the zero vector when it has none).
//! codegen: normalising through the helper's pointer -> BIKE.md#computegroundnormalandturn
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

#include "VectorScaleAssign.h"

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

// Length of a vector from its squared length; FastInvSqrt is 1/sqrt.
static inline float BikeLength(float lenSq)
{
    if (lenSq == 0.0f)
        return 0.0f;
    if (lenSq == 1.0f)
        return 1.0f;
    return 1.0f / FastInvSqrt(lenSq);
}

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

// Spreads a force over the body's contacts as Vehicle's does, or over the two wheels: while
// a motion plays each takes its rest share; with both down each takes the other's distance
// from the centre of mass over the sum; with one down it takes all. Except with body
// contacts it also steps the rider's fore-aft lean toward the lean input, or back to the
// middle while a motion plays.
//! nonmatching -> BIKE.md#distributecontactforce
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

// The vehicle's drive torque for the bike: none when it is slower than 10, pitched past
// 50 degrees and on its front wheel; a fifth while angularVelocity.x is below -1; else
// scaled by (1.4 - |pitch|) * 1.6 and by how far the lean input is below -0.125.
//! codegen: v.x scaled by the assignment that computes the factor -> BIKE.md#computedrivetorque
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
        modelNode->GetMatrixIn(NULL, &tmp);
        riderCharacter->modelNode->SetMatrixIn(NULL, &tmp);
    }
    wrecker->collisionModel->SnapPlacement();
    return result;
}

// The pose code's clamps.
//! codegen: these three, by value, so each limit and result goes through memory -> BIKE.md#selectriderpose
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

// Picks the rider's pose pair and blend from the wheels and the stick. In the air with the
// front wheel more than 2 up and the rear more than 1, the crossover poses follow the
// rider's lean; on the ground a lifted front wheel blends in the wheelie (all of it past
// leanPoseMax); otherwise the lean picks a turn pose, by the rear wheel's slip. The steering
// then moves poseParam through a five-state machine (steerPoseState), smoothed during a
// crossover.
//! nonmatching -> BIKE.md#selectriderpose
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

// Plays the rider's and the bike's poses: poseIndex blended with the next pose at
// poseParam, with the turn poses' lean blend set from the vertical acceleration; the rider's
// model follows the bike's while wreckState is 0 or 1. A crashed bike only plays its own
// pose at the steering angle, and nothing plays while a motion runs.
//! nonmatching -> BIKE.md#updateriderpose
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
            poseLeanBlend = (verticalAccel / 32.2f + 1.0f) * 0.5f;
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
        modelNode->GetMatrixIn(NULL, &tmp);
        riderCharacter->modelNode->SetMatrixIn(NULL, &tmp);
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
    linkedVehicle = NULL;
    wobbleSign = 0;
    wobbleOffset = 0;
    wobbleStage = 0;
    frontWheelLifted = 0;
}

// A bike with nothing loaded: LoadBike builds the wheels, the rider and the rest.
Bike::Bike(int flags) : GameObject(1), Vehicle(flags)
{
    frontWheel = NULL;
    rearWheel = NULL;
    handlebars = NULL;
    steerAxis = NULL;
    poseSmoother = NULL;
    Bike::ResetDynamicState(165.0f);
    gasGyro = 0;
    brakeGyro = 1;
    wrecker = NULL;
    riderCharacter = NULL;
    strcpy(riderName, "");
    poseSmoothTime = 0.55f;
    tailContact = NULL;
    leftBarContact = NULL;
    rightBarContact = NULL;
    leanSpeedThreshold = 32.0f;
    dustEmitter = NULL;
    dirtChunkEmitter = NULL;
    steamEmitter = NULL;
    steerTorque = kVec3Zero;
    frontWheelLifted = 0;
}

// Name/kind table the loader matches the wheel names against.
struct BikeWheelKind {
    char name[20];
    int kind;
};

// A truncating copy into a `size`-byte buffer (the shape bikerace.cpp's COPY_TEXT and the
// SoulTreePhysics loaders use).
#define BIKE_COPY_TEXT(dest, source, size)                         \
    {                                                              \
        int length = strlen(source);                               \
        int copied = length > (size) - 1 ? (size) - 1 : length;    \
        strncpy(dest, source, copied);                             \
        (dest)[copied] = 0;                                        \
    }

// The distance between two points: the shock arm's length, and the wheel base.
//! codegen: these two, the first with each square named -> BIKE.md#loadbike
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

// A new wheel as the scene tree sees it: Tire is a CollisionObject, whose QuadTreeObject
// head comes first, and then a GameObject.
//! codegen: kept with VehicleWheel -> NAMING.md#remaining-views-w6-t4
struct BikeQuadTreeHead {
    virtual void ComputeSortKey();
    short queryStamp;
    short sortKey;
    int objectTypeId;
};
struct BikeTireObject : BikeQuadTreeHead, GameObject {
};

// The kind of a named wheel, matched case-insensitively; 0 when it is not in the table.
//! codegen: the early return keeps the kind in a register -> BIKE.md#loadbike
static inline int BikeFindWheelKind(const char* name, const BikeWheelKind* kinds)
{
    for (int k = 0; k < 4; k++) {
        if (_stricmp(name, kinds[k].name) == 0)
            return kinds[k].kind;
    }
    return 0;
}

//! nonmatching -> BIKE.md#loadbike
GameObject* Bike::LoadBike(RenderTarget* context, const char* engineName, const char* modelPath, const char* riderModel,
                           const LightManager* lights, const TextureContext* textures, Vec3 startPosition,
                           Vec3 forward, Vec3 up, void* terrainProbe, ControlInterface* map,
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

    riderCharacter = new(__FILE__, 1411) D3DIMSoultreeCharacter(GameObject::isEnabled);
    if (!GameObject::AppendChild(
            riderCharacter->LoadCharacter(
                GameObject::renderContext, riderModel, lights, textures, 1, 1), -1))
        riderCharacter = NULL;
    if (lights && lights->isEnabled)
        static_cast<D3DIMSoultreeObject*>(riderCharacter->modelNode)->SetUseLighting(1);
    if (textures)
        loadTextures = *textures;
    bodyForward = kVec3ZAxis;
    bodyUp = kVec3YAxis;
    StoreBodyAxes(1, 1);
    LoadBodyAxes();
    savedForward = bodyForward;
    savedUp = bodyUp;
    poseNode = modelNode->FindByName("Bike");
    handlebars = new(__FILE__, 1632) MovingPart("Handlebars", modelNode, (int)steerState);
    wheelPos = (Vec3*)new(__FILE__, 1636) char[2 * sizeof(Vec3)];

    // Per-wheel settings, front then rear: the defaults with the default engine, else the
    // caller's six values scale them.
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
        RotatingShock* rotShock;
        InlineShock* lineShock;
        if (rotating[i]) {
            rotShock = new(__FILE__, 1667) RotatingShock(partName, modelNode, 32.0f * 0.01745329f, 1.5f, damper[i],
                                                                 spring[i], ratio[i], limit[i], 0.25f, kind, NULL);
            AddLateTicker(rotShock);
        } else {
            lineShock = new(__FILE__, 1686) InlineShock(partName, modelNode, (ShockNode*)handlebars->node, 1.0f,
                                                                damper[i], spring[i], ratio[i], limit[i], 0.25f);
            AddEarlyTicker(lineShock);
        }
        int driven[2] = { 0, 1 };
        int steered[2] = { 1, 0 };
        int kind5[2] = { 0, 1 };
        char tireNames[2][32] = { "TireFront", "TireRear" };
        BIKE_COPY_TEXT(partName, tireNames[i], 64);
        if (strlen(partName) == 0) {
            Release();
            return NULL;
        }
        float sideFrictionScale[2] = { 0.1f, 1.0f };
        float driveTorqueScale[2] = { 0.5f, 1.0f };
        float levelRiseRate = controlResponse[4] * 10.0f;
        float levelFallRate = controlResponse[5] * 25.0f;
        VehicleWheel* wheel = new(__FILE__, 1720) VehicleWheel(partName, modelNode, 0.15f, 2.0f, kind5[i],
                                                                steered[i] ? steerState : NULL, 45.0f, 1.0f,
                                                                sideFrictionScale[i], 255.0f, driveTorqueScale[i], levelRiseRate, levelFallRate, 0.5f, trackObject);
        BikeTireObject* tire = (BikeTireObject*)wheel;
        tire->SetRenderContext(GameObject::renderContext);
        GameObject::AppendChild(tire, -1);
        if (rotating[i]) {
            // a driven wheel gets the engine
            if (driven[i])
                AddWheel(wheel, 0, 0, (int)rotShock, (VehicleWheelAux*)engineState);
            else
                AddWheel(wheel, 0, 0, (int)rotShock, NULL);
            wheel->sceneNode->GetPositionIn(NULL, &wheelPoint);
            wheelPos[i] = modelNode->WorldToLocalPoint(wheelPoint);
            wheel->sceneNode->GetPositionIn(NULL, &wheelPoint);
            rotShock->node->GetPositionIn(NULL, &shockPoint);
            float len = BikeDistance(wheelPoint, shockPoint);
            rotShock->armLength = len;
            rotShock->armLengthSq = len * len;
            rotShock->chord = (float)sin(rotShock->maxAngle * 0.5f) * len * 2.0f;
        } else {
            if (driven[i])
                AddWheel(wheel, 0, (int)lineShock, 0, (VehicleWheelAux*)engineState);
            else
                AddWheel(wheel, 0, (int)lineShock, 0, NULL);
            wheel->sceneNode->GetPositionIn(NULL, &wheelPoint);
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
        dustEmitter = new(__FILE__, 1807) DustParticleEmitter(1);
        GameObject::AppendChild((GameObject*)dustEmitter->Create(GameObject::renderContext, (ParticleManager*)particleManager), -1);
        dirtChunkEmitter = new(__FILE__, 1808) DirtChunkParticleEmitter(1);
        GameObject::AppendChild((GameObject*)dirtChunkEmitter->Create(GameObject::renderContext, (ParticleManager*)particleManager), -1);
        steamEmitter = new(__FILE__, 1809) SteamParticleEmitter(1);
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
    AddAttachment(1, dustEmitter, (SoultreeAttachTarget*)(CollisionPoint*)rearWheel, NULL);
    AddAttachment(2, dirtChunkEmitter, (SoultreeAttachTarget*)(CollisionPoint*)rearWheel, NULL);
    Vec3 steamOffset = Vec3(0.0f, 2.5f, -2.75f);
    AddAttachment(4, steamEmitter, NULL, &steamOffset);
    if (centerNode == NULL) {
        Release();
        return NULL;
    }

    modelNode->GetMatrixIn(NULL, &riderMatrix);
    riderCharacter->modelNode->SetMatrixIn(NULL, &riderMatrix);
    CreateWrecker();
    steerState->SetAxisFromPoints(frontWheel->node, handlebars->node, poseNode);
    steerState->SetAngle(0.0f, poseNode);
    frontWheel->node->GetPositionIn(NULL, &frontPoint);
    rearWheel->node->GetPositionIn(NULL, &rearPoint);
    scratchVector = frontPoint;
    scratchVector.y = 0.0f;
    scratchVector2 = rearPoint;
    scratchVector2.y = 0.0f;
    wheelBase = BikeDistanceAcc(scratchVector2, scratchVector);
    centerNode->GetPositionIn(NULL, &centerOfMass);
    localCenterOfMass = poseNode->WorldToLocalPoint(centerOfMass);
    scratchVector = poseNode->WorldToLocalPoint((const Vec3&)frontWheel->wheelCenter);
    float share = scratchVector.z - localCenterOfMass.z;
    if (share < 0.0f)
        share = -share;
    rearWheel->restLoadWeight = share / wheelBase;
    frontWheel->restLoadWeight = 1.0f - rearWheel->restLoadWeight;
    UpdateLocalCenterOfMass();

    // Box inertia of the bike (length from the model, width and height from the rider), of
    // the rider and of the steering integrator's gains.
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
    steerAxis = new(__FILE__, 2015) VehicleSmoother(fixedStepTime * 6.3f, frontWheel->restLoadWeight);
    poseSmoother = new(__FILE__, 2016) BikeA644(poseSmoothTime, 1.0f, -1.0f);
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

// Puts one of the wrecker's probes on the rider's named bone, at an offset from it.
//! codegen: __forceinline, expanded at all fifteen bones -> BIKE.md#createwrecker
static __forceinline void BikeAttachBone(Bike* self, const char* name, float x, float y, float z)
{
    Vector3 offset;
    offset.x = x;
    offset.y = y;
    offset.z = z;
    int bone = reinterpret_cast<int>(self->wrecker->character->modelNode->FindByName(name));
    self->wrecker->AddProbe(offset, bone);
}

// Builds the wrecker from the rider and "rider.col", on the bike's track, with fifteen
// probes on his pelvis, torso, head, arms, hands, legs and feet.
void Bike::CreateWrecker()
{
    wrecker = new(__FILE__, 2023) Wrecker(1);
    if (wrecker->SetupWrecker(GameObject::renderContext, riderCharacter, "rider.col")) {
        GameObject::AppendChild(wrecker, -1);
        wrecker->collisionModel->terrain = terrain;
        wrecker->collisionModel->ownerType = kOwnerWrecker;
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

// Frees the smoothers and the handlebars and takes the wheels out of the contact list;
// ~Vehicle does the rest.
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

// Whether the rider is thrown off: a probe hit high on his body, a nose-over, the bike
// standing on end or rolled past 110 degrees, the rear wheel sliding sideways while the
// bike leans past 45 degrees, a sudden stop, a hard impact, or a vehicle that hit him from
// above. Records the direction (crashDirection, 1 to 5) and the reason (crashReason) and
// answers 1; a spawn-protected bike skips the last three. An already crashed bike answers
// its crash state.
//! codegen: the clamped step is its own local -> BIKE.md#evaluatecrash
int Bike::EvaluateCrash(float dt, float noseOverLimit, int impact, float impulse)
{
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
        // standing on its nose or its tail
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
    // dt, but at least 0.8 of a fixed step
    float step;
    if (dt < fixedStepTime) {
        float minStep = fixedStepTime * 0.8f;
        step = minStep > dt ? minStep : dt;
    } else
        step = dt;
    if (IsSpawnProtected()) {
        linkedVehicle = NULL;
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
        if (contact->ownerNode != NULL)
            contact->inContact = 0;
    }
    crashState = 0;
    crashTimer = 0.0f;
    prevCrashState = 0;
    linkedVehicle = NULL;
    steerTorque = kVec3Zero;
}

int Bike::ApplyPendingRespawn(float dt)
{
    int result = Vehicle::ApplyPendingRespawn(dt);
    if (result)
        return result;
    if (crashState) {
        if (crashTimer != 0.0f && wrecker->hadContact) {
            crashTimer -= LpGame->frameTime;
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

static inline float BikeAbs(float x);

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
    static_cast<D3DIMSoultreeObject*>(riderCharacter->modelNode)->ClearScreenRects();
}

// a . b, summed z + (x + y).
//! codegen: the operand order IntegrateSteerTorque needs -> BIKE.md#integratesteertorque
static inline float BikeDotZ(const Vec3& a, const Vec3& b)
{
    return a.z * b.z + (a.x * b.x + a.y * b.y);
}

// Turns the steering by the torque the ground puts on the front wheel and the handlebars:
// the front wheel's contact (offset x normalLoadVector) and a touching handlebar end (offset
// x its push against the surface, from a quarter of weightForce). Each step adds that
// torque, in the bike's axes, times steerTorqueGains and its share along the steering axis,
// to steerTorque, whose length turns the steering; steerTorque decays by 0.99 a step. At
// 0.785 rad the steering stops and steerTorque reverses, harder when no contact drives it.
// Returns the share, 0 in the air or when nothing touches.
//! nonmatching -> BIKE.md#integratesteertorque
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

// The rider's control of the bike's attitude: the lean input pitches it and the steering
// turns it, about rotationPivot (half the pitch and no turn while a motion plays). In a
// crossover with the rear wheel more than 2 up, the brake gyro pitches it by the brake
// level and the gas gyro the other way by the throttle, and a velocity 10 to 57 degrees off
// the bike's heading is steered toward the lean plane. Then the angular velocity decays,
// and the wobble sets the roll rate from bodyRoll, capped by the cube of wobbleTime.
//! codegen: component copies, the force normalised in place, operator*= -> BIKE.md#applyaircontrol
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
            // the new speed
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
        // the force becomes the unit axis of the turn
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
    angularVelocity *= 0.9f;
    // the wobble: angularVelocity.z swings with the roll while wobbleStage is 1 or 2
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

// a - b, a + b and v / 2, as Vec3 temporaries.
//! codegen: these three, so the constructor runs out of line -> BIKE.md#computerotationpivot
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

// The point the bike turns about, in body axes: rotationPivot in the air or with body
// contacts. With both wheels down it is the front wheel while the bike slides, else a point
// from the front wheel toward the rear one by the rear wheel's drive share past 0.4, or
// their midpoint once that share reaches 0.9. Otherwise it is the midpoint.
//! codegen: scratchVector on its own, and the out-of-line operators -> BIKE.md#computerotationpivot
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
            // the midpoint
            scratchVector = BikeOolSub(BikeOolAdd(BikeOolHalf(
                BikeOolSub((const Vec3&)rearWheel->worldPosition, (const Vec3&)frontWheel->worldPosition)), (const Vec3&)frontWheel->worldPosition), position);
            *out = modelNode->WorldToLocalDirection(scratchVector);
            return out;
        }
    } else {
        // the midpoint
        const Vec3& rear = (const Vec3&)rearWheel->worldPosition;
        const Vec3& front = (const Vec3&)frontWheel->worldPosition;
        scratchVector = (const Vec3&)frontWheel->worldPosition + BikeOolHalf(BikeOolSub(rear, front)) - position;
        *out = modelNode->WorldToLocalDirection(scratchVector);
        return out;
    }
}

// Moves *value toward zero by 1.5 * delta when delta opposes it, without crossing zero.
//! codegen: delta by reference -> BIKE.md#applyleancorrection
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

// v * k, component by component.
//! codegen: by value, for ApplyLeanCorrection's scales -> BIKE.md#applyleancorrection
static inline Vec3 BikeScale92(const Vec3& v, float k)
{
    Vec3 r;
    r.x = v.x * k;
    r.y = v.y * k;
    r.z = v.z * k;
    return r;
}

// Leans the bike toward the lean its steering and turn rate ask for: the target is
// (steer angle * 0.05 + turnRate * 0.2) * wheelForwardAlignment, at least 0.087 rad toward
// the drive slide while it lasts and at most maxLeanAngle. The error from GetLeanAngle,
// limited to maxLeanRate (0.8 of it when the error has the roll's sign), turns the bike
// about *point while a wheel touches, and angular velocity against that turn is cut by 1.5
// times its rate.
//! codegen: the error through a local, the pivot first, the scales by value -> BIKE.md#applyleancorrection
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
        poseNode->GetAxesIn(NULL, &savedForward, &savedUp);
        OrientationAnglesFromVectors(savedForward, savedUp, &savedYaw, &savedPitch, &savedRoll,
                            &savedSinRoll, &savedCosRoll, &savedCosPitch, &savedSinPitch);
    }
    int mode = wrecker->wreckState;
    if (mode == 0 || mode == 1) {
        Matrix4 tmp;
        modelNode->GetMatrixIn(NULL, &tmp);
        riderCharacter->modelNode->SetMatrixIn(NULL, &tmp);
    }
}

// Steps the drive slide toward zero; it ends at zero once it would cross it or its steps run
// out.
//! codegen: takes the bike, counts down first, adds in each arm -> BIKE.md#computeslideangle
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

// The bike's slide angle. With both wheels down it is the rear wheel's slip angle while that
// wheel slides sideways (at most stepTime * 0.8, and 0 below threshold); the drive slide,
// which starts under power while the bike leans and decays over 0.75 s, takes precedence.
//! codegen: parenthesised products, copies and an if/else, as written -> BIKE.md#computeslideangle
float Bike::ComputeSlideAngle(float threshold)
{
    float result = 0.0f;
    if (allWheelsInContact) {
        Tire* rear = rearWheel;
        if (rear->tangentSpeed > 7.0f && rear->tangentSin >= 0.0001f && frontWheel->tangentSin < 0.5f) {
            Vec3 slipAxis;
            // the rear wheel's slip axis: rollDirection x frictionDirection
            slipAxis.x = (rear->frictionDirection.z * rear->rollDirection.y)
                         - (rear->frictionDirection.y * rear->rollDirection.z);
            slipAxis.y = (rear->frictionDirection.x * rear->rollDirection.z)
                         - (rear->frictionDirection.z * rear->rollDirection.x);
            slipAxis.z = (rear->frictionDirection.y * rear->rollDirection.x)
                         - (rear->frictionDirection.x * rear->rollDirection.y);
            scratchVector = slipAxis;
            Vec3& v = scratchVector;
            float lenSq = v.z * v.z + (v.x * v.x + v.y * v.y);
            if (lenSq != 1.0f) {
                float len = (float)sqrt(lenSq);
                if (len < 0.4795f) {
                    len = (float)asin(len);
                    if (_finite(len)) {
                        float sign = (scratchVector.y < 0.0f) ? -1.0f : 1.0f;
                        float cap = stepTime * 0.8f;
                        float clamped = (len < cap) ? len : cap;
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
            float halfWheelBase = wheelBase * 0.5f;
            float slide = halfWheelBase + (halfWheelBase * rear->driveShareComplement);
            slide = (((slide * invInertia.y) * stepTime) * rear->driveShareComplement) * rear->driveMagnitude;
            float lean = leanAngle;
            float absLean = lean < 0.0f ? -lean : lean;
            if (absLean > 0.005f) {
                slide *= 32.0f;
                slide = BikeMin(slide, 1.57f);
                float leanFactor = absLean * 5.0f;
                leanFactor = BikeMin(leanFactor, 1.5f);
                slide = (slide * stepTime) * leanFactor;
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

// Reads the body's forward and up axes from its model node; the side axis is their
// cross product.
//! codegen: the side vector goes through a named local -> BIKE.md#vehicleloadbodyaxes
void Vehicle::LoadBodyAxes()
{
    modelNode->GetAxesIn(NULL, &bodyForward, &bodyUp);
    Vec3 side = ((VehV3&)bodyForward).CrossB(bodyUp);
    sideAxis = side;
}

// Writes the body's axes back to its model node and takes the side axis again.
void Vehicle::StoreBodyAxes(int orthogonalize, int keepZ)
{
    modelNode->SetAxesIn(NULL, &bodyForward, &bodyUp, orthogonalize, keepZ);
    sideAxis = ((VehV3&)bodyForward).CrossB(bodyUp);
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

float Vehicle::GetSpawnProtectionDuration() { return 3.0f; }

int Vehicle::IsSpawnProtected() { return spawnProtected; }

int Vehicle::CanCrash() { return crashState == 0; }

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

int Vehicle::GetRespawnKey(int* out)
{
    *out = 15;
    return 1;
}

void Vehicle::ResetCrashTimer() { crashTimer = crashTimerReload; }

// The moving effects play on the ground at a forward speed of 0.2 or more.
int Vehicle::ShouldEmitMovingEffects()
{
    return !airborne && forwardSpeed >= 0.2f;
}

// The steam effect restarts as the throttle opens and bursts as it closes, while the
// vehicle has not crashed and is slower than 22.
int Vehicle::ShouldRestartSteamEffect()
{
    return prevThrottleFraction < engineState->throttleFraction && crashState == 0 && linearSpeed < 22.0f;
}

int Vehicle::ShouldBurstSteamEffect()
{
    return prevThrottleFraction > engineState->throttleFraction && crashState == 0 && linearSpeed < 22.0f;
}

float Bike::EffectiveLoadWeight()
{
    return loadWeight;
}

float Bike::GetDriveShareScale(Tire*)
{
    return 1.05f - controlInput.y * 0.25f;
}

void Bike::EndMotion()
{
    if (crossoverPose == 0 && motionActive == 0)
        return;
    poseNode->GetAxesIn(NULL, &savedForward, &savedUp);
    modelNode->SetAxesIn(NULL, &savedForward, &savedUp, 1, 0);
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

// Leaves the force-feedback gain alone.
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
