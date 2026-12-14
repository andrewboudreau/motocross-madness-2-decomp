// SoulTreePhysics.cpp
//
// The physics bodies: SoultreePhysicsBaseObject, which steps a body and bounces
// it off what it touches, and the two bodies built on it here, the scene's
// SoultreePhysicsObject and the characters' SoultreePhysicsCharacter.
#include "TrackGameGlobal.h"
#include "TrackGame.h"
#include "ParticleEmitters.h"
#include <math.h>
#include <string.h>
#include <float.h>
#include "SoultreePhysicsBaseObject.h"
#include "SoultreePhysicsCallees.h"
#include "core/DebugAlloc.h"
#include "core/MemTag.h"
#include "SoultreePhysicsContact.h"
#include "SceneManager.h"
#include "SoultreePhysicsObject.h"
#include "SoultreePhysicsCharacter.h"
#include "CollisionPoint.h"
#include "Terrain.h"
#include "CollisionOwnerType.h"

#define g_Zero kVec3Zero

// The dot product with the z term added last.
//! codegen: z + (x + y) -> SOULTREEPHYSICS.md#soultreedot
static inline float SoultreeDot(const Vec3& a, const Vec3& b)
{
    return a.z * b.z + (a.x * b.x + a.y * b.y);
}

// The cross product through the constructor, the y and z first products
// bracketed.
//! codegen: ResolveContactImpulse's axis -> SOULTREEPHYSICS.md#resolvecontactimpulse
static inline Vec3 SoultreeCrossCtorYZ(const Vec3& a, const Vec3& b)
{
    return Vec3(a.y * b.z - a.z * b.y, (a.z * b.x) - a.x * b.z, (a.x * b.y) - a.y * b.x);
}

// The impulse of one contact against something that does not move. normal is
// the contact normal, relVel the point's velocity and arm its offset from the
// centre of mass. While the point moves into the surface, the impulse
// j = -(1 + restitution) * approach / (invMass + n . ((I^-1 (arm x n)) x arm))
// goes to *impulseOut, the velocity gains n * j * invMass (j scaled first when
// the scale is nonzero), and the spin gains I^-1 (arm x n) * j, scaled per axis
// by *angScale.
//! nonmatching -> SOULTREEPHYSICS.md#resolvecontactimpulse
void ResolveContactImpulse(float restitution, float invMass, SoultreeObject* node, const Vec3* normal,
               const Vec3* relVel, const Vec3* arm, Vec3* invInertia, const Vec3* angScale,
               Vec3* angVel, Vec3* velocity, float* impulseOut, int scaleBits)
{
    // The scale arrives as an int holding a float's bits.
    float scale = *(float*)&scaleBits;
    float approach = SoultreeDot(*relVel, *normal);
    if (approach < 0.0) {
        Vec3 axis = SoultreeCrossCtorYZ(*arm, *normal);
        Vec3 local = node->WorldToLocalDirection(axis);
        Vec3 scaled;
        scaled.x = local.x * invInertia->x;
        scaled.y = local.y * invInertia->y;
        scaled.z = local.z * invInertia->z;
        Vec3 world = node->LocalToWorldDirection(scaled);
        Vec3 c = CrossProduct(world, *arm);
        float j = ((restitution + 1.0f) * -approach) / (SoultreeDot(c, *normal) + invMass);
        *impulseOut = j;
        Vec3 impulse;
        if (scale != 0.0f)
            impulse = *normal * (j * scale);
        else
            impulse = *normal * j;
        *velocity += impulse * invMass;
        Vec3 spin = *impulseOut * scaled;
        spin.x *= angScale->x;
        spin.y *= angScale->y;
        spin.z *= angScale->z;
        *angVel += spin;
    }
}

// A Vec3 whose constructor and += are called, not expanded: they are declared
// only.
//! codegen: the out-of-line calls -> SOULTREEPHYSICS.md#contactvec3
struct ContactVec3 : public Vec3 {
    ContactVec3() {}
    ContactVec3(float x_, float y_, float z_);
    ContactVec3& operator+=(const ContactVec3& v);
};

// Vec3 * float called out of line, and a product and a sum built through the
// called constructor.
//! codegen: these three -> SOULTREEPHYSICS.md#contactvec3
ContactVec3 ContactScaleCall(const Vec3& v, float s);
inline ContactVec3 ContactScaled(const Vec3& v, float s) { return ContactVec3(v.x * s, v.y * s, v.z * s); }
inline ContactVec3 ContactSum(const Vec3& a, const Vec3& b) { return ContactVec3(a.x + b.x, a.y + b.y, a.z + b.z); }

// The cross product through the constructor, every product bracketed but x's
// first.
//! codegen: torque B's cross -> SOULTREEPHYSICS.md#contactsolveimpulse
static inline Vec3 ContactCrossCtor(const Vec3& a, const Vec3& b)
{
    return Vec3(a.y * b.z - (a.z * b.y), (a.z * b.x) - (a.x * b.z), (a.x * b.y) - (a.y * b.x));
}

// The cross product through the constructor, every product bracketed.
//! codegen: uB's cross -> SOULTREEPHYSICS.md#contactsolveimpulse
static inline Vec3 ContactCrossParen(const Vec3& a, const Vec3& b)
{
    return Vec3((a.y * b.z) - (a.z * b.y), (a.z * b.x) - (a.x * b.z), (a.x * b.y) - (a.y * b.x));
}

// The impulse between two bodies A and B at a contact. n is the contact normal,
// dispA and dispB each body's motion at the contact, rA and rB the lever arms,
// invInertiaA and invInertiaB the inverse inertias and nodeA and nodeB the
// frames the spin is turned in. With
// S = ((I_A^-1 (rA x n)) x rA) + ((I_B^-1 (rB x n)) x rB), the impulse
// j = -(1 + e) (dispA - dispB) . n / (n . S + invMassA + invMassB)
// goes to *outJ and changes A's velocity and spin, and B's when velB is set.
//! nonmatching -> SOULTREEPHYSICS.md#contactsolveimpulse
void ContactSolveImpulse(float restitution, const Vec3* n, float invMassA, SoultreeObject* nodeA,
                         const Vec3* dispA, const Vec3* rA, const Vec3* invInertiaA,
                         Vec3* angVelA, Vec3* velA, float invMassB, SoultreeObject* nodeB,
                         const Vec3* dispB, const Vec3* rB, const Vec3* invInertiaB,
                         Vec3* angVelB, Vec3* velB, float* outJ)
{
    Vec3 rel = *dispA - *dispB;
    float closingZ = rel.z * n->z;
    float closingXY = (rel.y * n->y) + rel.x * n->x;

    ContactVec3 sum;
    Vec3 angA, angB, uA;
    Vec3 torqueA = CrossProduct(*rA, *n);
    Vec3 localA = nodeA->WorldToLocalDirection(torqueA);
    angA.x = localA.x * invInertiaA->x;
    angA.y = localA.y * invInertiaA->y;
    angA.z = localA.z * invInertiaA->z;
    Vec3 worldA = nodeA->LocalToWorldDirection(angA);
    uA = CrossProduct(worldA, *rA);
    Vec3 torqueB = ContactCrossCtor(*rB, *n);
    Vec3 localB = nodeB->WorldToLocalDirection(torqueB);
    angB.x = localB.x * invInertiaB->x;
    angB.y = localB.y * invInertiaB->y;
    angB.z = localB.z * invInertiaB->z;
    Vec3 worldB = nodeB->LocalToWorldDirection(angB);
    Vec3 uB = ContactCrossParen(worldB, *rB);
    sum = ContactSum(uA, uB);
    float num = -((closingXY + closingZ) * (restitution + 1.0f));
    float j = num / (SoultreeDot(sum, *n) + invMassA + invMassB);
    *outJ = j;
    ContactVec3 J = ContactScaled(*n, j);
    ContactVec3 dvA = ContactScaled(J, invMassA);
    *velA += dvA;
    ContactVec3 dA = ContactScaleCall(angA, *outJ);
    ((ContactVec3*)angVelA)->operator+=(dA);
    if (velB) {
        ContactVec3 Jb = ContactScaleCall(*n, -*outJ);
        ((ContactVec3*)velB)->operator+=(ContactScaleCall(Jb, invMassB));
        ContactVec3 dB = ContactScaleCall(angB, *outJ);
        ((ContactVec3*)angVelB)->operator+=(dB);
    }
}

// The weight with the load, and the gravity force and mass that follow from it.
void SoultreePhysicsBaseObject::UpdateMass(float extraWeight)
{
    totalWeight = extraWeight + baseWeight;
    weightForce.y = -totalWeight;
    bodyMass = totalWeight * 0.0310559f;
    invMass = 1.0f / bodyMass;
}

// Stops the body and sets its load: no motion, no contacts, no pending wreck.
void SoultreePhysicsBaseObject::ResetDynamicState(float extraWeight)
{
    UpdateMass(extraWeight);
    velocity = g_Zero;
    prevVelocity = g_Zero;
    prevSpeed = 0.0f;
    linearSpeed = 0.0f;
    acceleration = g_Zero;
    angularAcceleration = g_Zero;
    worldAngularVelocity = g_Zero;
    angularVelocity = g_Zero;
    touchingPointCount = 0;
    pointsTouching = 0;
    bodySinRoll = 0.0f;
    bodyCosRoll = 1.0f;
    bodySinPitch = 0.0f;
    bodyCosPitch = 1.0f;
    rotationPivot = g_Zero;
    savedForward = bodyForward;
    savedUp = bodyUp;
    savedSinRoll = 0.0f;
    savedCosRoll = 1.0f;
    savedYaw = bodyYaw;
    savedPitch = bodyPitch;
    savedRoll = bodyRoll;
    savedCosPitch = 1.0f;
    savedSinPitch = 0.0f;
    airborne = 0;
    restTimer = 0;
    wreckPending = 0;
}

// An empty body at rest; InitializePhysics sets it up.
SoultreePhysicsBaseObject::SoultreePhysicsBaseObject(int flags)
    : GameObject(flags)
{
    restContactThreshold = 1;
    asleep = 0;
    inverseLoadMass = 1.0f;
    loadWeight = 0.0f;
    weightForce = g_Zero;
    terrainScale = 1.0f;
    terrain = NULL;
    particleManager = NULL;
    inShadow = 0;
    shadowLight = NULL;
    attachmentResetPending = 0;
    centerNode = NULL;
    attachments = NULL;
    attachmentCount = 0;
    attachmentCapacity = 0;
    stepTime = 0.025f;          // default step 1/40 s ...
    invStepTime = 40.0f;           // ... and its reciprocal
    frameTime = 0.0f;
    lastStepTime = 0.025f;
    track = NULL;
    collisionPoints = NULL;
    collisionPointCapacity = 0;
    collisionPointCount = 0;
    touchingPointCount = 0;
    settledLastFrame = 0;
    justReset = 0;
    groundProbeMask = 0;
    ResetDynamicState(0.0f);
}

// The collision object's hit callbacks: they note what the body hit and hand
// the other collision object to ApplyCollisionEvent.
static void SoultreeCollisionCallback(CollisionObject* self, CollisionObject* other)
{
    SoultreePhysicsBaseObject* body = (SoultreePhysicsBaseObject*)self->ownerObject;
    int kind = other->ownerType;
    body->lastCollisionType = kind;
    body->ApplyCollisionEvent(0, kind, other);
}

// The same when something else hits the body, unless it is a physics body,
// whose own callback answers for both.
static void SoultreeStaticCollisionCallback(CollisionObject* self, CollisionObject* other)
{
    if (other->ownerType != kOwnerPhysicsBody)
        SoultreeCollisionCallback(self, other);
}

// The original source path, which the debug allocations record in place of
// this build's __FILE__.
#define SP_FILE "D:\\aardvark\\VC\\krusty2\\SoulTreePhysics.cpp"

int g_SoultreeInstanceCounter;             // cycles 0..5 (staggerPhase takes the old value)

// Stores the set-up, allocates the contact and attachment arrays, derives the
// inverse inertia from the shape, creates the collision object, and places and
// orients the body. The answer is the body's GameObject.
//! codegen: the null test of inertia -> SOULTREEPHYSICS.md#initializephysics
GameObject* SoultreePhysicsBaseObject::InitializePhysics(RenderTarget* renderContext, int createCenterNode,
                                                           Vec3 startPosition, Vec3 startForward,
                                                           Vec3 startUp, void* terrainProbe,
                                                           void* linkedObject, float weight,
                                                           int contactCapacity, int attachmentSlots,
                                                           Scene* trackObject,
                                                           float fixedStep, int maxSteps, float drag,
                                                           float elasticity, float radius,
                                                           int shapeMode, int restThreshold,
                                                           unsigned char probeMask,
                                                           int createCollision)
{
    restContactThreshold = restThreshold;
    particleManager = (GameObject*)linkedObject;
    terrain = (Terrain*)terrainProbe;
    baseWeight = weight;
    track = trackObject;
    fixedStepTime = fixedStep;
    maxStepsPerFrame = maxSteps;
    dragCoefficient = drag;
    restitution = elasticity;
    collisionShape = shapeMode;
    collisionRadius = radius;
    respawnPosition = startPosition;
    respawnHeading = startForward;
    groundProbeMask = probeMask;
    if (terrainProbe)
        terrainScale = ((Terrain*)terrainProbe)->gridCellSize;
    collisionPointCapacity = contactCapacity;
    if (contactCapacity > 0) {
        collisionPoints = new(SP_FILE, 514) SoultreeContact*[contactCapacity];
        for (int i = 0; i < collisionPointCapacity; i++)
            collisionPoints[i] = NULL;
    }
    attachmentCapacity = attachmentSlots;
    if (attachmentSlots > 0)
        attachments = new(SP_FILE, 525) SoultreeAttachment[attachmentSlots];
    staggerPhase = g_SoultreeInstanceCounter;
    staggerCounter = 0;
    if (++g_SoultreeInstanceCounter > 5)
        g_SoultreeInstanceCounter = 0;
    respawnPending = 0;
    stepRemainder = 0.0f;
    ResetDynamicState(0.0f);
    sceneNode->SetPosition(0.0f, 0.0f, 0.0f);
    sceneNode->SetAxes(0.0f, 0.0f, 1.0f, 0.0f, 1.0f, 0.0f, 0, 1);
    localCenterOfMass = g_Zero;
    rotationPivot = g_Zero;

    Vec3 extents;
    Vec3 center;
    sceneNode->GetSubtreeBounds(&center, &extents);
    float mass = bodyMass;
    Vec3* inertia = &shapeInvInertia;
    float ident[9];
    memset(ident, 0, sizeof(ident));
    ident[0] = ident[4] = ident[8] = 1.0f;
    // The inverse inertia: a solid sphere's, 1 / (0.4 m r^2) on every axis, in
    // shape mode 1; otherwise a solid box's twice the extents in size, where
    // I_x = m/12 (sy^2 + sz^2) and so on.
    if (inertia) {
        if (shapeMode == 1) {
            float inv = 1.0f / ((mass / 2.5f) * (radius * radius));
            inertia->x = inv;
            inertia->y = inv;
            inertia->z = inv;
        } else {
            float sx = extents.x + extents.x;
            float sy = extents.y + extents.y;
            float sz = extents.z + extents.z;
            float zz = sz * sz;
            float yy = sy * sy;
            float boxScale = mass * (1.0f / 12.0f);
            inertia->x = 1.0f / ((yy + zz) * boxScale);
            float xx = sx * sx;
            inertia->y = 1.0f / ((xx + zz) * boxScale);
            inertia->z = 1.0f / ((xx + yy) * boxScale);
        }
    }
    memcpy(field_0x164, ident, sizeof(ident));
    invInertia = shapeInvInertia;

    int prevTag = g_MemTagStack->Push("Collision");
    if (createCollision) {
        collisionObject = new(SP_FILE, 581) CollisionObject(1);
        InstallCollisionCallbacks();
        collisionObject->Configure(renderContext, 0, 1, 1);
    } else {
        collisionObject = NULL;
    }
    g_MemTagStack->Pop(prevTag);

    bodyForward = startForward;
    bodyUp = startUp;
    sceneNode->SetPosition(startPosition.x, startPosition.y, startPosition.z);
    sceneNode->GetPosition(&position);
    StoreBodyAxes(1, 0);
    LoadBodyAxes();
    OrientationAnglesFromVectors(bodyForward, bodyUp, &bodyYaw, &bodyPitch, &bodyRoll, &bodySinRoll,
              &bodyCosRoll, &bodyCosPitch, &bodySinPitch);
    savedForward = bodyForward;
    savedUp = bodyUp;
    savedYaw = bodyYaw;
    savedPitch = bodyPitch;
    savedRoll = bodyRoll;
    savedSinRoll = bodySinRoll;
    savedCosRoll = bodyCosRoll;
    savedCosPitch = bodyCosPitch;
    savedSinPitch = bodySinPitch;
    if (createCenterNode) {
        centerNode = new(SP_FILE, 614) SoultreeObject(1);
        sceneNode->AddChild(centerNode);
        centerNode->SetPosition(center);
        centerNode->GetPositionIn(NULL, &centerOfMass);
    } else {
        sceneNode->GetPositionIn(NULL, &centerOfMass);
    }
    justReset = 1;
    respawnPending = 0;
    attachmentResetPending = 1;
    return this;
}

void SoultreePhysicsBaseObject::InstallCollisionCallbacks()
{
    collisionObject->onHitCallback = SoultreeCollisionCallback;
    collisionObject->onHitByCallback = SoultreeStaticCollisionCallback;
}

SoultreePhysicsBaseObject::~SoultreePhysicsBaseObject()
{
    if (collisionPoints) {
        for (int i = 0; i < collisionPointCapacity; i++) {
            if (collisionPoints[i] && collisionPoints[i]->ownerNode)
                delete collisionPoints[i];
        }
        delete collisionPoints;
        collisionPoints = NULL;
    }
    if (attachments) {
        delete attachments;
        attachments = NULL;
    }
}

void SoultreePhysicsBaseObject::UpdateScrapeEffect(SoultreeAttachment* attachment)
{
}

// A plain body has no wreck to start.
void SoultreePhysicsBaseObject::StartWreck()
{
}

// The squared length, summed one term at a time.
static inline float SquareMagnitudeAcc(const Vec3& v)
{
    float s = v.x * v.x;
    s += v.y * v.y;
    s += v.z * v.z;
    return s;
}

// The length: exactly 1 when the squared length is 1.
static inline float VecLength(const Vec3& v)
{
    float s = SquareMagnitudeAcc(v);
    if (s == 1.0f)
        return 1.0f;
    return (float)sqrt(s);
}

// Bounces the body off something that does not move, then updates its speed
// and its spin in world axes.
void SoultreePhysicsBaseObject::ApplyStaticContactImpulse(const Vec3* normal, const Vec3* relVel,
                                                    const Vec3* arm, const Vec3* angScale,
                                                    int eventKind, int scaleBits, float* impulseOut)
{
    ResolveContactImpulse(restitution, invMass, sceneNode, normal, relVel, arm, &invInertia, angScale,
                          &angularVelocity, &velocity, impulseOut, scaleBits);
    linearSpeed = VecLength(velocity);
    worldAngularVelocity = sceneNode->LocalToWorldDirection(angularVelocity);
}

// The cross product through the constructor, each first product bracketed.
//! codegen: the bracketed first products -> VC6_OPERAND_ORDER.md#31-the-cross-product-copy
static inline Vec3 SoultreeCrossCtor(const Vec3& a, const Vec3& b)
{
    return Vec3((a.y * b.z) - a.z * b.y, (a.z * b.x) - a.x * b.z, (a.x * b.y) - a.y * b.x);
}

// Bounces the body off another: each body's velocity at the contact is its
// velocity plus its spin about the lever arm, times scale.
void SoultreePhysicsBaseObject::ApplyBodyContactImpulse(const Vec3* normal, Vec3* velA,
                                                    const Vec3* worldAngVelA, const Vec3* armA,
                                                    int eventKind, float invMassB, int nodeB,
                                                    const Vec3* velB, const Vec3* worldAngVelB,
                                                    const Vec3* armB, Vec3* invInertiaB,
                                                    Vec3* angVelB, int velBOrNull,
                                                    float* impulseOut, float scale)
{
    Vec3 pointVelA = (SoultreeCrossCtor(*worldAngVelA, *armA) + *velA) * scale;
    Vec3 pointVelB = (SoultreeCrossCtor(*worldAngVelB, *armB) + *velB) * scale;
    ContactSolveImpulse(restitution, normal, invMass, sceneNode, &pointVelA, armA, &invInertia,
                        &angularVelocity, velA, invMassB, (SoultreeObject*)nodeB, &pointVelB, armB,
                        invInertiaB, angVelB, (Vec3*)velBOrNull, impulseOut);
    float s = SoultreeDot(*velA, *velA);
    linearSpeed = (s == 1.0f) ? 1.0f : (float)sqrt(s);
    worldAngularVelocity = sceneNode->LocalToWorldDirection(angularVelocity);
}

// The other body's collision object, as ApplyCollisionEvent reads it.
struct SoultreeCollisionEvent {
    char pad_0x00[0x60];
    SoultreePhysicsBaseObject* other;
};

// The response to a hit, by what was hit: another physics body, or something
// that does not move; other kinds are ignored, and notify is unused. A body
// left nearly still stops.
//! retail-quirk: eventKind's address receives the impulse -> SOULTREEPHYSICS.md#applycollisionevent
void SoultreePhysicsBaseObject::ApplyCollisionEvent(int notify, int eventKind, void* event)
{
    Vec3 angScale;
    float otherInvMass;
    angScale = Vec3(1.0f, 1.0f, 1.0f);
    otherInvMass = 1.0f;
    SoultreeObject* otherNode;
    Vec3* otherVel = NULL;
    SoultreePhysicsBaseObject* other = NULL;
    Vec3 otherInvInertia, otherArm, otherWorldAngVel;
    int hasBody;

    switch (eventKind) {
    case kOwnerPhysicsBody:
        other = ((SoultreeCollisionEvent*)event)->other;
        otherInvMass = other->invMass;
        otherNode = other->sceneNode;
        otherVel = &other->velocity;
        otherArm = *(Vec3*)&collisionObject->hitPoint - other->centerOfMass;
        otherWorldAngVel = other->worldAngularVelocity;
        event = &other->angularVelocity;  // from here on, the other body's spin
        otherInvInertia = other->invInertia;
        hasBody = 1;
        break;
    case kOwnerUnknown102:
    case kOwnerCourseObject:
    case kOwnerVegetationHull:
        angScale = Vec3(1.0f, 1.0f, 1.0f);
        hasBody = 0;
        break;
    default:
        return;
    }

    Vec3 arm = *(Vec3*)&collisionObject->hitPoint - centerOfMass;
    if (hasBody) {
        ApplyBodyContactImpulse((Vec3*)&collisionObject->hitNormal, &velocity, &worldAngularVelocity, &arm,
                            eventKind, otherInvMass, (int)otherNode, otherVel, &otherWorldAngVel,
                            &otherArm, &otherInvInertia, (Vec3*)event, (int)otherVel,
                            (float*)&eventKind, 1.0f);
        if (other) {
            other->asleep = 0;
            other->linearSpeed = VecLength(*otherVel);
            other->worldAngularVelocity = other->sceneNode->LocalToWorldDirection(*(Vec3*)event);
        }
    } else {
        Vec3 scaledAngVel = worldAngularVelocity;
        scaledAngVel.x *= angScale.x;
        scaledAngVel.y *= angScale.y;
        scaledAngVel.z *= angScale.z;
        scratchVector = CrossProduct(scaledAngVel, arm);
        Vec3 contactVelocity = velocity + scratchVector;
        ApplyStaticContactImpulse((Vec3*)&collisionObject->hitNormal, &contactVelocity, &arm, &angScale, eventKind,
                            0, (float*)&eventKind);
    }
    if (prevSpeed < 0.001f && linearSpeed < 0.1f) {
        velocity = g_Zero;
        linearSpeed = 0.0f;
    }
}

int SoultreePhysicsBaseObject::ApplyPendingRespawn(float dt)
{
    if (respawnPending) {
        position = respawnPosition;
        sceneNode->SetPosition(position);
        return 1;
    }
    return 0;
}

// The length through the square-root table: exactly 1 when the squared length
// is 1.
static inline float VecLengthFast(const Vec3& v)
{
    float lengthSq = v.z * v.z + (v.x * v.x + v.y * v.y);
    if (lengthSq == 1.0f)
        return 1.0f;
    return FastSqrt(lengthSq);
}

// Shares the force out among the touching points: each takes 1 less its
// distance from the centre of mass over the sum of the distances, so nearer
// points carry more, and a lone point carries it all.
void SoultreePhysicsBaseObject::DistributeContactForce(const Vec3* force)
{
    float dist[128];
    int i;
    if (pointsTouching) {
        float total = 0.0f;
        int active = 0;
        int last;
        for (i = 0; i < collisionPointCount; i++) {
            SoultreeContact* contact = collisionPoints[i];
            if (contact->touching) {
                Vec3 offset = centerOfMass - contact->worldPosition;
                float len = VecLengthFast(offset);
                dist[i] = len;
                total += len;
                active++;
                last = i;
            } else {
                contact->loadShare = 0.0f;
                contact->forceShare = g_Zero;
            }
        }
        if (active == 1) {
            collisionPoints[last]->loadShare = 1.0f;
            collisionPoints[last]->forceShare = *force;
            return;
        }
        for (i = 0; active > 0; i++) {
            SoultreeContact* contact = collisionPoints[i];
            if (contact->touching) {
                contact->loadShare = 1.0f - dist[i] / total;
                contact->forceShare = *force * contact->loadShare;
                active--;
            }
        }
    } else {
        for (i = 0; i < collisionPointCount; i++) {
            SoultreeContact* contact = collisionPoints[i];
            contact->loadShare = 0.0f;
            contact->forceShare = g_Zero;
        }
    }
}

void SoultreePhysicsBaseObject::UpdateLocalCenterOfMass()
{
    rotationPivot = localCenterOfMass = sceneNode->WorldToLocalPoint(centerOfMass);
}

// Puts the body down at rest at a new place and heading.
int SoultreePhysicsBaseObject::ResetToPlacement(const Vec3* newPosition, const Vec3* newForward,
                                                    const Vec3* newUp, const Vec3* settleUp,
                                                    int keepPlacement, float extraWeight)
{
    ResetDynamicState(extraWeight);
    bodyForward = *newForward;
    bodyUp = *newUp;
    sceneNode->SetPosition(newPosition->x, newPosition->y, newPosition->z);
    sceneNode->GetPosition(&position);
    ResetBodyOrientation();
    if (centerNode)
        centerNode->GetPositionIn(NULL, &centerOfMass);
    else
        sceneNode->GetPositionIn(NULL, &centerOfMass);
    if (collisionObject)
        collisionObject->SnapPlacement();
    respawnPending = 0;
    justReset = 1;
    attachmentResetPending = 1;
    return 0;
}

// Cuts the frame's time, with what the last frame left over, into whole fixed
// steps, at most maxStepsPerFrame, and carries the rest. Less than a step's
// time runs as one short step, or as one full step when dt is 0.
void SoultreePhysicsBaseObject::ComputeFrameSteps(float dt, int* steps)
{
    frameTime = dt + stepRemainder;
    int wholeSteps = (int)(frameTime / fixedStepTime);
    *steps = wholeSteps;
    if (wholeSteps) {
        stepRemainder = frameTime - wholeSteps * fixedStepTime;
        *steps = (*steps > maxStepsPerFrame) ? maxStepsPerFrame : *steps;
        stepTime = fixedStepTime;
    } else {
        stepRemainder = 0.0f;
        if (dt != 0.0f) {
            stepTime = frameTime;
        } else {
            stepTime = fixedStepTime;
            frameTime = fixedStepTime;
        }
        *steps = 1;
    }
    invStepTime = 1.0f / stepTime;
}

int SoultreePhysicsBaseObject::FindPlacement(int respawn, Vec3* outPosition, Vec3* outForward,
                                                    Vec3* outUp, int* outKeepPlacement)
{
    return FindObjectPlacement(collisionObject, terrain, &position, terrainScale, 0, 0x7fffffff,
                     0x7fffffff, 0, 3.0f, groundProbeMask, &savedForward, NULL, !respawnPending,
                     outPosition, outForward, outUp, outKeepPlacement);
}

// Marks the body's own points that touch the ground and updates their motion.
void SoultreePhysicsBaseObject::UpdateContactStates()
{
    for (int i = 0; i < collisionPointCount; i++) {
        SoultreeContact* contact = collisionPoints[i];
        if (contact->ownerNode && contact->penetration >= 0.0f) {
            if (contact->contactState != 2)
                contact->contactState = 1;
            reinterpret_cast<CollisionPoint*>(contact)->UpdateRelativeMotion(
                reinterpret_cast<const CollisionVec3*>(&centerOfMass),
                reinterpret_cast<const CollisionVec3*>(&worldAngularVelocity),
                reinterpret_cast<const CollisionVec3*>(&velocity),
                reinterpret_cast<const CollisionVec3*>(&contact->leverArm), linearSpeed);
        } else {
            contact->contactState = 0;
        }
    }
}

// Copies a vector as three dwords.
//! codegen: the copy through long -> SOULTREEPHYSICS.md#soultreecopybits
static inline void SoultreeCopyBits(Vec3& d, const Vec3& s)
{
    ((long*)&d)[0] = ((const long*)&s)[0];
    ((long*)&d)[1] = ((const long*)&s)[1];
    ((long*)&d)[2] = ((const long*)&s)[2];
}

// For each point in contact: the ground pushes back against the point's share
// of the force, and the point's friction joins the force and turns the body.
// A point that Bike marked scales the torque once.
//! nonmatching -> SOULTREEPHYSICS.md#accumulatecontactforces
void SoultreePhysicsBaseObject::AccumulateContactForces(Vec3* force, Vec3* localTorque, float torqueScale)
{
    if (!touchingPointCount)
        return;
    for (int i = 0; i < collisionPointCount; i++) {
        SoultreeContact* contact = collisionPoints[i];
        if (!contact->contactState)
            continue;
        Vec3 share;
        float weight = contact->loadShare;
        share.x = weight * force->x;
        share.y = weight * force->y;
        share.z = weight * force->z;
        contact->normalForceMagnitude = SoultreeDot(share, contact->contactNormal);
        if (contact->normalForceMagnitude >= 0.0f) {
            Vec3 zero(0.0f, 0.0f, 0.0f);
            contact->normalForceMagnitude = 0.0f;
            SoultreeCopyBits(contact->normalForce, zero);
        } else {
            contact->normalForceMagnitude = -contact->normalForceMagnitude;
            Vec3 scaled;
            SoultreeCopyBits(contact->normalForce, *Vec3ScaleCall(&scaled, &contact->contactNormal, contact->normalForceMagnitude));
        }
        contact->ComputeFrictionForce();
        *force += contact->frictionForce;
        *localTorque += sceneNode->WorldToLocalDirection(
            CrossProduct(contact->leverArm, contact->frictionForce));
        if (contact->contactState == 2) {
            *localTorque *= torqueScale;
            contact->contactState = 0;
        }
    }
}

// Integrates the step's force and torques into the motion.
void SoultreePhysicsBaseObject::IntegrateMotion(Vec3* force, const Vec3* localTorque,
                                                     const Vec3* worldTorque)
{
    angularAcceleration = LocalTorqueToAngularAcceleration(localTorque);
    ApplyWorldTorque(worldTorque, &angularAcceleration);
    angularVelocity += angularAcceleration * stepTime;
    angularVelocity *= 0.999f;
    acceleration = *force * invMass;
    velocity += acceleration * stepTime;
    linearSpeed = VecLength(velocity);
}

void SoultreePhysicsBaseObject::ApplyWorldTorque(const Vec3* worldTorque, Vec3* angularAccel)
{
    Vec3 localTorque = sceneNode->WorldToLocalDirection(*worldTorque);
    Vec3 localAccel;
    if (IsAtBaseWeight()) {
        localAccel.x = localTorque.x * shapeInvInertia.x;
        localAccel.y = localTorque.y * shapeInvInertia.y;
        localAccel.z = localTorque.z * shapeInvInertia.z;
    } else {
        localAccel.x = localTorque.x * invInertia.x;
        localAccel.y = localTorque.y * invInertia.y;
        localAccel.z = localTorque.z * invInertia.z;
    }
    AddAccelerationWithoutReversal(&angularVelocity.x, &angularAccel->x, &localAccel.x, stepTime, 0);
}

Vec3 SoultreePhysicsBaseObject::LocalTorqueToAngularAcceleration(const Vec3* localTorque)
{
    Vec3 accel;
    if (IsAtBaseWeight()) {
        accel.x = shapeInvInertia.x * localTorque->x;
        accel.y = shapeInvInertia.y * localTorque->y;
        accel.z = shapeInvInertia.z * localTorque->z;
    } else {
        accel.x = invInertia.x * localTorque->x;
        accel.y = invInertia.y * localTorque->y;
        accel.z = invInertia.z * localTorque->z;
    }
    return accel;
}

// Division through the reciprocal.
//! codegen: the reciprocal inside the helper -> SOULTREEPHYSICS.md#dividevec
static inline Vec3 DivideVec(const Vec3& v, float s)
{
    return v * (1.0f / s);
}

// The mean of the anchors of the attachments that follow a point: all but
// type 4.
Vec3 SoultreePhysicsBaseObject::AverageAttachmentPosition()
{
    Vec3 sum;
    int count = 0;
    int first = 1;
    for (int i = 0; i < attachmentCount; i++) {
        SoultreeAttachment* attachment = &attachments[i];
        if (attachment->type == 4)
            continue;
        if (first) {
            sum = attachment->anchor->anchorPosition;
            first = 0;
        } else {
            sum += attachment->anchor->anchorPosition;
        }
        count++;
    }
    if (count) {
        return DivideVec(sum, (float)count);
    }
    return g_Zero;
}

// Puts the dust at the first touching point whose ground raises dust and that
// has none yet this frame.
void SoultreePhysicsBaseObject::UpdateContactEffect(SoultreeAttachment* attachment)
{
    for (int i = 0; i < collisionPointCount; i++) {
        SoultreeContact* contact = collisionPoints[i];
        if (contact->touching && !contact->effectSpawned &&
            track->environment->generateDust[(unsigned char)contact->materialId] != 0) {
            contact->effectSpawned = 1;
            reinterpret_cast<DustParticleEmitter*>(attachment->contactEmitter)->SetPosition(
                reinterpret_cast<const ParticleVec3&>(contact->surfacePosition), 0.0f);
            if (attachment->resetTrail)
                attachment->contactEmitter->previousPosition = attachment->contactEmitter->currentPosition;
            attachment->contactEmitter->activeThisFrame = 1;
            attachment->resetTrail = 0;
            return;
        }
    }
}

// What UpdateAttachmentEffects uses of the model's lights and of the emitters
// it drives.

// The model's light manager: its lights.
struct SoultreeLightList {
    char pad_0x00[0x2c];
    int count;
    struct SoultreeLight* items[1];
};
struct SoultreeLight {  // one of them
    char pad_0x00[0x2c];
    int kind;  // 2 directional, 4 positional: either can cast the shadow
    char pad_0x30[0x34];
    Vec3 lightPosition;  // a positional light's: the shadow probe aims at it
    float lightDirX, lightDirY, lightDirZ;  // a directional light's: the probe runs 3000 units against it
};
struct SoultreePadObject {  // a slide or scrape emitter: only its active flag is used
    char pad_0x00[0x60];
    int activeThisFrame;  // cleared every frame, like the dust's
};
struct SoultreeSinkObject {  // the steam emitter of a type-4 attachment
    char pad_0x00[0x48];
    Vec3 currentPosition;  // where it is
    Vec3 previousPosition;  // where it was; currentPosition when the trail restarts
    // SteamParticleEmitter's setters (ParticleEmitters.h).
    void SetPosition(Vec3 v);
    void Restart();
    void Burst();
    void StopEmitting();
    void SetColor(int r, int g, int b);
};

// The steam emitter of a type-4 attachment.
//! codegen: reloaded at every use -> SOULTREEPHYSICS.md#attachmentsink
static inline SoultreeSinkObject* AttachmentSink(const SoultreeAttachment* a)
{
    return (SoultreeSinkObject*)a->pointEmitter;
}

// The body's attached effects, every frame. On its turn, one frame in six, the
// body probes toward the shadow light and darkens the dust and steam while it
// is in shadow. The dust, slide and scrape effects run while the body moves;
// the steam follows the body and restarts as the body settles. After a reset
// every emitter stops once.
void SoultreePhysicsBaseObject::UpdateAttachmentEffects()
{
    if (!attachmentCount)
        return;
    if (!particleManager || !(particleManager->isEnabled))
        return;
    if (!shadowLight) {
        SoultreeLightList* list = (SoultreeLightList*)((D3DIMSoultreeObject*)sceneNode)->lightManager;
        for (int i = 0; i < list->count; i++) {
            SoultreeLight* light = list->items[i];
            if (light->kind == 2 || light->kind == 4)
                shadowLight = light;
        }
    }
    if (ShouldUpdateShadowLight()) {
        int hit;
        Vec3 pos = AverageAttachmentPosition();
        pos.y += 1.5f;
        SoultreeLight* light = shadowLight;
        Vec3 out;
        if (light->kind == 2) {
            Vec3 to = pos + Vec3(light->lightDirX * -3000.0f, light->lightDirY * -3000.0f,
                                 light->lightDirZ * -3000.0f);
            hit = terrain->CastSegment(&pos, &to, &out, NULL, NULL, NULL);
        } else {
            hit = terrain->CastSegment(&pos, &light->lightPosition, &out,
                                       NULL, NULL, NULL);
        }
        if (hit != (unsigned char)inShadow) {
            for (int i = 0; i < attachmentCount; i++) {
                switch (attachments[i].type) {
                case 1:
                    if (hit) {
                        reinterpret_cast<DustParticleEmitter*>(attachments[i].contactEmitter)->SetColor(0x40, 0x40, 0x40);
                        attachments[i].contactEmitter->particleFlags |= 0x800;
                    } else {
                        reinterpret_cast<DustParticleEmitter*>(attachments[i].contactEmitter)->SetColor(0xff, 0xff, 0xff);
                        attachments[i].contactEmitter->particleFlags &= ~0x800;
                    }
                    break;
                case 4:
                    if (hit)
                        reinterpret_cast<SteamParticleEmitter*>(AttachmentSink(&attachments[i]))->SetColor(0x80, 0x80, 0x80);
                    else
                        reinterpret_cast<SteamParticleEmitter*>(AttachmentSink(&attachments[i]))->SetColor(0xff, 0xff, 0xff);
                    break;
                }
            }
            inShadow = (char)hit;
        }
    }
    if (++staggerCounter > 5)
        staggerCounter = 0;
    int moving = ShouldEmitMovingEffects();
    int settled = ShouldRestartSteamEffect();
    for (int i = 0; i < attachmentCount; i++) {
        SoultreeAttachment* attachment = &attachments[i];
        attachment->resetTrail = (justReset || attachment->resetTrail) ? 1 : 0;
        switch (attachment->type) {
        case 1:
            attachment->contactEmitter->activeThisFrame = 0;
            if (moving)
                UpdateContactEffect(attachment);
            break;
        case 2:
            ((SoultreePadObject*)attachment->slideEmitter)->activeThisFrame = 0;
            if (moving)
                UpdateSlideEffect(attachment);
            break;
        case 3:
            ((SoultreePadObject*)attachment->scrapeEmitter)->activeThisFrame = 0;
            if (moving)
                UpdateScrapeEffect(attachment);
            break;
        case 4:
            if (!justReset) {
                scratchVector = sceneNode->LocalToWorldPoint(attachment->localOffset);
                reinterpret_cast<SteamParticleEmitter*>(AttachmentSink(attachment))->SetPosition(
                    reinterpret_cast<const ParticleVec3&>(scratchVector));
                if (attachment->resetTrail) {
                    AttachmentSink(attachment)->previousPosition = AttachmentSink(attachment)->currentPosition;
                    attachment->resetTrail = 0;
                }
                if (settled && !settledLastFrame)
                    reinterpret_cast<SteamParticleEmitter*>(AttachmentSink(attachment))->Restart();
                else if (ShouldBurstSteamEffect())
                    reinterpret_cast<SteamParticleEmitter*>(AttachmentSink(attachment))->Burst();
            }
            break;
        }
    }
    settledLastFrame = (char)settled;
    if (attachmentResetPending) {
        attachmentResetPending = 0;
        for (int i = 0; i < attachmentCount; i++) {
            switch (attachments[i].type) {
            case 1:
                attachments[i].contactEmitter->activeThisFrame = 0;
                break;
            case 2:
                ((SoultreePadObject*)attachments[i].slideEmitter)->activeThisFrame = 0;
                break;
            case 3:
                ((SoultreePadObject*)attachments[i].scrapeEmitter)->activeThisFrame = 0;
                break;
            case 4:
                reinterpret_cast<SteamParticleEmitter*>(AttachmentSink(&attachments[i]))->StopEmitting();
                break;
            }
        }
    }
}

// Pushes the body out of what it hit and starts a pending wreck.
int SoultreePhysicsBaseObject::ResolveSubstepCollisions(int steps)
{
    collisionObject->UpdatePlacement();
    collisionObject->QueryCollisions();
    if (collisionObject->hasContact) {
        position -= *(Vec3*)collisionObject->contactRecord;
        sceneNode->SetPosition(position);
        collisionObject->UpdatePlacement();
    }
    if (wreckPending) {
        StartWreck();
        wreckPending = 0;
    }
    return steps;
}

void SoultreePhysicsBaseObject::SaveBodyOrientation(int lastStep)
{
    savedForward = bodyForward;
    savedUp = bodyUp;
    savedYaw = bodyYaw;
    savedPitch = bodyPitch;
    savedRoll = bodyRoll;
    savedSinRoll = bodySinRoll;
    savedCosRoll = bodyCosRoll;
    savedCosPitch = bodyCosPitch;
    savedSinPitch = bodySinPitch;
}

// Attaches an effect to the body; none when the array is full or the type is 0.
SoultreeAttachment* SoultreePhysicsBaseObject::AddAttachment(int type, void* target,
                                                                   SoultreeAttachTarget* anchor,
                                                                   const Vec3* v)
{
    if (attachmentCount >= attachmentCapacity || type == 0)
        return NULL;
    SoultreeAttachment* attachment = &attachments[attachmentCount];
    attachment->type = type;
    attachment->anchor = anchor;
    attachment->contactEmitter = NULL;
    attachment->slideEmitter = NULL;
    attachment->scrapeEmitter = NULL;
    attachment->pointEmitter = NULL;
    attachment->localOffset = g_Zero;
    attachment->resetTrail = 0;
    switch (type) {
    case 1:
        attachment->contactEmitter = (SoultreeAttachedObject*)target;
        break;
    case 2:
        attachment->slideEmitter = target;
        break;
    case 3:
        attachment->scrapeEmitter = target;
        break;
    case 4:
        attachment->pointEmitter = target;
        attachment->localOffset = *v;
        attachment->anchor = NULL;
        break;
    }
    attachmentCount++;
    return attachment;
}

static inline float AbsF(float v)
{
    if (v < 0.0f)
        v = -v;
    return v;
}

// Puts a slow, hardly turning body on the ground to sleep once it touches at
// restContactThreshold points or has been still for half a second, if it has
// more than one point or stands on level ground. A body still moving slowly is
// damped instead, harder after three seconds.
void SoultreePhysicsBaseObject::UpdateRestState()
{
    int spinSlow;
    if (linearSpeed < 5.0f && AbsF(angularVelocity.y) < 0.98f && AbsF(angularVelocity.x) < 0.98f &&
        AbsF(angularVelocity.z) < 0.98f)
        spinSlow = 1;
    else
        spinSlow = 0;
    if (linearSpeed < 2.0f && spinSlow && !airborne) {
        if (touchingPointCount < restContactThreshold && restTimer <= 0.5f) {
            if (touchingPointCount >= restContactThreshold - 1)
                restTimer += stepTime;
            return;
        }
        if (collisionPointCount > 1 || collisionPoints[0]->contactNormal.y > 0.95f) {
            velocity = g_Zero;
            linearSpeed = 0.0f;
            prevSpeed = 0.0f;
            angularVelocity = g_Zero;
            worldAngularVelocity = g_Zero;
            restTimer = 0.0f;
            asleep = 1;
        }
        return;
    }
    if (linearSpeed > 5.0f) {
        restTimer = 0.0f;
        return;
    }
    if (touchingPointCount < restContactThreshold - 1)
        return;
    restTimer += stepTime;
    if (restTimer > 3.0f) {
        angularVelocity *= 0.5f;
        velocity *= 0.95f;
    } else {
        angularVelocity *= 0.95f;
    }
}

// A new frame: no point has placed an effect yet.
void SoultreePhysicsBaseObject::ClearContactEffectFlags()
{
    for (int i = 0; i < collisionPointCount; i++) {
        collisionPoints[i]->effectSpawned = 0;
        collisionPoints[i]->slidePosted = 0;
        collisionPoints[i]->scrapePosted = 0;
    }
}

// The contact helpers of CollisionPoint.cpp. The merge makes one contact of the
// touching points: their mean position, summed normal and deepest penetration.
void SoultreeMergeContacts(int count, SoultreeContact** contacts, Vec3* scale, Vec3* angVel,
                           Vec3* vel, Vec3* center, Vec3* pos, Vec3* outArm, Vec3* outNormal,
                           Vec3* outVel);
void SoultreeResetContacts(int count, SoultreeContact** contacts);

// Refreshes the points from their owner nodes and counts the touching ones;
// when not enabled it does nothing and answers 0.
int SoultreeRefreshContacts(int enabled, int* activeCount, int count, SoultreeContact** contacts,
                            Terrain* terrain, Vec3* center, int mode, float radius);

// The squared length.
//! codegen: the components read into locals first -> SOULTREEPHYSICS.md#squaremagnitudeyxz
static inline float SquareMagnitudeYXZ(const Vec3& v)
{
    float y = v.y, x = v.x, z = v.z;
    return z * z + (x * x + y * y);
}

// Length through the reciprocal square-root table: 0 and 1 are returned for squared
// lengths of exactly 0 and 1.
static inline float VecLengthRsq(const Vec3& v)
{
    float sq = SquareMagnitudeYXZ(v);
    if (sq == 0.0f)
        return 0.0f;
    if (sq == 1.0f)
        return 1.0f;
    return 1.0f / FastInvSqrt(sq);
}

// The frame's sub-steps. Each gathers the contacts and bounces the body off the
// ground as one merged contact, with a clamp on the speed it can gain;
// integrates the forces; moves the body by the Adams-Bashforth estimate
// (3v - v_prev) / 2 * dt and turns it about its pivot; and then resolves
// collisions. Time left over after the last step runs as one short step. While
// a respawn is pending, the placement search and the reset replace the step.
// refreshed is unused.
//! codegen: mergedNormal at loop scope -> SOULTREEPHYSICS.md#runsteps
void SoultreePhysicsBaseObject::RunSteps(int steps, int respawn, int refreshed)
{
    Vec3 force;
    float speed;

    if (steps <= 0)
        return;
    do {
        int res;
        Vec3 worldTorque = kVec3Zero;
        prevSpeed = linearSpeed;
        if (prevSpeed < 0.001f || !_finite(prevSpeed)) {
            prevSpeed = 0.0f;
            velocity = kVec3Zero;
            linearSpeed = 0.0f;
        }
        if (respawn) {
            int keepPlacement;
            Vec3 placedPosition, placedForward, placedUp;
            FindPlacement(respawn, &placedPosition, &placedForward, &placedUp, &keepPlacement);
            ResetToPlacement(&placedPosition, &placedForward, &bodyUp, &placedUp, keepPlacement, EffectiveLoadWeight());
            stepRemainder = 0.0f;
            break;
        }
        if (centerNode)
            centerNode->GetPositionIn(NULL, &centerOfMass);
        else
            sceneNode->GetPositionIn(NULL, &centerOfMass);
        speed = prevSpeed;
        force = weightForce;
        res = SoultreeRefreshContacts(ShouldRefreshContacts(0), &touchingPointCount, collisionPointCount,
                                      collisionPoints, terrain, &centerOfMass, collisionShape,
                                      collisionRadius);
        if (res)
            pointsTouching = touchingPointCount > 0;
        UpdateLocalCenterOfMass();
        ApplyDrag(&force, &speed);
        DistributeContactForce(&force);
        airborne = !pointsTouching;
        if (pointsTouching) {
            if (!res)
                UpdateCollisionPointWorldPositions(collisionPointCount,
                    reinterpret_cast<CollisionPoint**>(collisionPoints));
            UpdateContactStates();
        }
        Vec3 mergedNormal;
        if (pointsTouching) {
            Vec3 scale;
            Vec3 mergedVelocity, mergedArm;
            float impulse;
            scale = Vec3(1.0f, 1.0f, 1.0f);
            SoultreeMergeContacts(collisionPointCount, collisionPoints, &scale, &worldAngularVelocity,
                                  &velocity, &centerOfMass, &position, &mergedArm, &mergedNormal,
                                  &mergedVelocity);
            ApplyStaticContactImpulse(&mergedNormal, &mergedVelocity, &mergedArm, &scale, kOwnerGround, 0, &impulse);
            if (prevSpeed * 5.0f < linearSpeed && linearSpeed > 5.0f) {
                velocity *= prevSpeed / linearSpeed;
                linearSpeed = prevSpeed;
            }
            if (prevSpeed < 0.001f && linearSpeed < 0.1f) {
                velocity = kVec3Zero;
                linearSpeed = 0.0f;
            }
        }
        Vec3 localTorque = kVec3Zero;
        AccumulateContactForces(&force, &localTorque, 1.0f);
        UpdateRestState();
        IntegrateMotion(&force, &localTorque, &worldTorque);
        OnPhysicsStep();
        position += (velocity * 3.0f - prevVelocity) * 0.5f * stepTime;
        sceneNode->SetPosition(position);
        float mag = VecLengthRsq(angularVelocity) * stepTime;
        if (_finite(mag) && mag >= 0.0001f) {
            scratchVector = angularVelocity;
            float sq = SquareMagnitudeYXZ(scratchVector);
            if (sq == 0.0f) {
                scratchVector = kVec3Zero;
            } else {
                float inv = FastInvSqrt(sq);
                scratchVector.x *= inv;
                scratchVector.y *= inv;
                scratchVector.z *= inv;
            }
            if (mag > 2.0f) {
                mag *= 0.95f;
                angularVelocity *= 0.95f;
            }
            sceneNode->RotateAboutPoint(rotationPivot, scratchVector, mag);
        }
        sceneNode->GetPosition(&position);
        if (centerNode)
            centerNode->GetPositionIn(NULL, &centerOfMass);
        else
            centerOfMass = position;
        worldAngularVelocity = sceneNode->LocalToWorldDirection(angularVelocity);
        steps = ResolveSubstepCollisions(steps);
        lastStepTime = stepTime;
        steps--;
        if (steps == 0 && stepRemainder > 0.0001f) {
            float t = stepRemainder;
            steps = 1;
            stepRemainder = 0.0f;
            stepTime = t;
            invStepTime = 1.0f / t;
        }
        LoadBodyAxes();
        OrientationAnglesFromVectors(bodyForward, bodyUp, &bodyYaw, &bodyPitch, &bodyRoll, &bodySinRoll,
                                     &bodyCosRoll, &bodyCosPitch, &bodySinPitch);
        prevVelocity = velocity;
        SaveBodyOrientation(steps == 0);
    } while (steps > 0);
}

// The body's frame: nothing while it sleeps; otherwise the frame is cut into
// steps, the points are refreshed unless a respawn is pending, and the steps
// run, then the attached effects.
int SoultreePhysicsBaseObject::Tick(float dt)
{
    int steps;
    int refreshed = 0;
    justReset = 0;
    if (asleep)
        return 1;
    ComputeFrameSteps(dt, &steps);
    ClearContactEffectFlags();
    pointsTouching = 0;
    int respawn = ApplyPendingRespawn(dt);
    if (!respawn) {
        refreshed = SoultreeRefreshContacts(ShouldRefreshContacts(1), &touchingPointCount, collisionPointCount,
                                            collisionPoints, terrain, &centerOfMass, collisionShape,
                                            collisionRadius);
        if (refreshed)
            pointsTouching = touchingPointCount > 0;
    }
    RunSteps(steps, respawn, refreshed);
    UpdateAttachmentEffects();
    return 1;
}

// SoultreePhysicsObject: a body that is its own model, which the scene loader
// places. The model is the body's scene node.
SoultreePhysicsObject::SoultreePhysicsObject(int flags)
    : GameObject(1), SoultreePhysicsBaseObject(flags), D3DIMSoultreeObject(flags)
{
    sceneNode = this;
}

SoultreePhysicsObject::~SoultreePhysicsObject()
{
}

// The loaders: each loads its model, sets the body up and takes the collision
// shape from the model's ".col" file when there is one.

// The archive stream and the scene-file finder the loaders search with.
#include "FileStream.h"
#include "SceneArchiveFinder.h"
#include "LightEmitter.h"

class ResourceManager;
extern ResourceManager* g_ResourceManager;

// Loads the model and sets the body up. The ".col" file, when found, is the
// collision shape; otherwise the hull comes from the model. The class has two
// GameObjects, so sceneNode and the GameObject call are qualified.
GameObject* SoultreePhysicsObject::LoadPhysicsModel(RenderTarget* renderContext, const char* modelPath,
                                                        const LightManager* lights, const TextureContext* textures,
                                                        Vec3 startPosition, Vec3 startForward,
                                                        Vec3 startUp, void* terrainProbe, void* linkedObject,
                                                        float weight, int contactCapacity, int attachmentSlots,
                                                        Scene* trackObject, float fixedStep,
                                                        int maxSteps, float drag, float elasticity,
                                                        float radius, int shapeMode, int restThreshold,
                                                        unsigned char probeMask, int createCollision)
{
    char name[0x104];
    char colPath[0x104];

    D3DIMSoultreeObject::LoadModel(renderContext, modelPath, lights, textures, 1);
    SoultreePhysicsBaseObject::InitializePhysics(renderContext, 1, startPosition, startForward, startUp, terrainProbe, linkedObject, weight, contactCapacity, attachmentSlots,
                                                   trackObject, fixedStep, maxSteps, drag, elasticity, radius, shapeMode, restThreshold,
                                                   probeMask, createCollision);
    if (lights && lights->isEnabled) {
        reinterpret_cast<D3DIMSoultreeObject*>(SoultreePhysicsBaseObject::sceneNode)->SetUseLighting(1);
    }

    int len = strlen(modelPath);
    int copyLength = len > 0x103 ? 0x103 : len;
    strncpy(name, modelPath, copyLength);
    name[copyLength] = 0;
    strcpy(strrchr(name, '.'), ".col");

    FileStream* file = new(SP_FILE, 2126) FileStream(g_ResourceManager);
    if (!LpGame->sceneObject->OpenArchiveFile(file, name, "rb", (int)colPath)) {
        colPath[0] = 0;
    }
    delete file;

    if (collisionObject) {
        if (colPath[0]) {
            collisionObject->LoadShape(SoultreePhysicsBaseObject::sceneNode, colPath);
        } else {
            collisionObject->SetHullShape(SoultreePhysicsBaseObject::sceneNode, 1, 0, 0, 0);
        }
        collisionObject->ownerType = 0;
        collisionObject->ownerObject = this;
        collisionObject->SnapPlacement();
        GameObject* child = collisionObject;
        D3DIMSoultreeObject::AppendChild(child, -1);
    }
    return static_cast<D3DIMSoultreeObject*>(this);
}

// The physics, then the model's own frame, with the same frame time.
int SoultreePhysicsObject::Tick(float dt)
{
    SoultreePhysicsBaseObject::Tick(dt);
    return D3DIMSoultreeObject::Tick(dt);
}

// SoultreePhysicsCharacter: a body that is an animated character.
SoultreePhysicsCharacter::SoultreePhysicsCharacter(int flags)
    : GameObject(1), SoultreePhysicsBaseObject(flags), D3DIMSoultreeCharacter(flags)
{
    poseNode = NULL;
}

SoultreePhysicsCharacter::~SoultreePhysicsCharacter()
{
}

// The same for a character: its model node is also the pose node, and without
// a ".col" file the shape comes from the model.
GameObject* SoultreePhysicsCharacter::LoadPhysicsModel(RenderTarget* renderContext, int createCenterNode, const char* modelPath,
                                                           const LightManager* lights, const TextureContext* textures,
                                                           Vec3 startPosition, Vec3 startForward,
                                                           Vec3 startUp, void* terrainProbe, void* linkedObject,
                                                           float weight, int contactCapacity, int attachmentSlots,
                                                           Scene* trackObject, float fixedStep,
                                                           int maxSteps, float drag, float elasticity,
                                                           int restThreshold, unsigned char probeMask, int createCollision)
{
    char name[0x104];
    char colPath[0x104];

    D3DIMSoultreeCharacter::LoadCharacter(renderContext, modelPath, lights, textures, 1, 1);
    poseNode = sceneNode = modelNode;
    SoultreePhysicsBaseObject::InitializePhysics(renderContext, createCenterNode, startPosition, startForward, startUp, terrainProbe, linkedObject, weight, contactCapacity, attachmentSlots,
                                                   trackObject, fixedStep, maxSteps, drag, elasticity, 0.0f, 0, restThreshold, probeMask,
                                                   createCollision);
    if (lights && lights->isEnabled) {
        reinterpret_cast<D3DIMSoultreeObject*>(sceneNode)->SetUseLighting(1);
    }

    int len = strlen(modelPath);
    int copyLength = len > 0x103 ? 0x103 : len;
    strncpy(name, modelPath, copyLength);
    name[copyLength] = 0;
    strcpy(strrchr(name, '.'), ".col");

    FileStream* file = new(SP_FILE, 2253) FileStream(g_ResourceManager);
    if (!LpGame->sceneObject->OpenArchiveFile(file, name, "rb", (int)colPath)) {
        colPath[0] = 0;
    }
    delete file;

    if (collisionObject) {
        if (colPath[0]) {
            collisionObject->LoadShape(sceneNode, colPath);
        } else {
            collisionObject->SetModelShape(sceneNode, 1, 0, 0, 0);
        }
        collisionObject->ownerType = 0;
        collisionObject->ownerObject = this;
        collisionObject->SnapPlacement();
        GameObject* child = collisionObject;
        GameObject::AppendChild(child, -1);
    }
    return this;
}

// Also clears the motion state.
void SoultreePhysicsCharacter::ResetDynamicState(float extraWeight)
{
    SoultreePhysicsBaseObject::ResetDynamicState(extraWeight);
    motionActive = 0;
    motionCompleted = 0;
    motionJustStarted = 0;
    motionIndex = 0;
}

// As the base's, and the character returns to its rest pose.
int SoultreePhysicsCharacter::ResetToPlacement(const Vec3* newPosition, const Vec3* newForward,
                                                   const Vec3* newUp, const Vec3* settleUp,
                                                   int keepPlacement, float extraWeight)
{
    ResetDynamicState(extraWeight);
    bodyForward = *newForward;
    bodyUp = *newUp;
    sceneNode->SetPosition(newPosition->x, newPosition->y, newPosition->z);
    sceneNode->GetPosition(&position);
    ResetBodyOrientation();
    if (centerNode) {
        centerNode->GetPositionIn(NULL, &centerOfMass);
    } else {
        sceneNode->GetPositionIn(NULL, &centerOfMass);
    }
    ApplyRestPose();
    collisionObject->SnapPlacement();
    respawnPending = 0;
    justReset = 1;
    attachmentResetPending = 1;
    return 0;
}

// As the base's, in the pose node's frame.
void SoultreePhysicsCharacter::UpdateLocalCenterOfMass()
{
    rotationPivot = localCenterOfMass = poseNode->WorldToLocalPoint(centerOfMass);
}

// Marks a finished motion completed, then runs the physics and the object's own
// frame.
int SoultreePhysicsCharacter::Tick(float dt)
{
    if (CheckMotionComplete()) {
        motionActive = 0;
        motionCompleted = 1;
    }
    SoultreePhysicsBaseObject::Tick(dt);
    return GameObject::Tick(dt);
}

void SoultreePhysicsCharacter::EndMotion()
{
    poseNode->GetAxesIn(NULL, &savedForward, &savedUp);
    modelNode->SetAxesIn(NULL, &savedForward, &savedUp, 1, 0);
    ApplyRestPose();
    motionActive = 0;
    LoadBodyAxes();
    OrientationAnglesFromVectors(bodyForward, bodyUp, &bodyYaw, &bodyPitch, &bodyRoll, &bodySinRoll,
              &bodyCosRoll, &bodyCosPitch, &bodySinPitch);
    savedForward = bodyForward;
    savedUp = bodyUp;
    savedYaw = bodyYaw;
    savedPitch = bodyPitch;
    savedRoll = bodyRoll;
    savedSinRoll = bodySinRoll;
    savedCosRoll = bodyCosRoll;
    savedCosPitch = bodyCosPitch;
    savedSinPitch = bodySinPitch;
}

int SoultreePhysicsCharacter::CheckMotionComplete()
{
    if (motionIndex >= 0 && motionActive) {
        return 1;
    }
    return 0;
}
