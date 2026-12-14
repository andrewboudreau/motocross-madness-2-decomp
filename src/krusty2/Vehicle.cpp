// Vehicle.cpp
//
// The vehicle: wheels, suspension, engine and steering on the physics character, the
// player's controls, crashes and respawns, and the frame's simulation step.
#include "Vehicle.h"
#include "GearRatios.h"
#include "InputDevice.h"
#include "JoystickDevice.h"
#include "KeyboardDevice.h"
#include <math.h>
#include <stdlib.h>
#include <float.h>
#include "CollisionObject.h"
#include "CollisionOwnerType.h"
#include "SoultreePhysicsObject.h"
#include "SoultreePhysicsCallees.h"
#include "CollisionPoint.h"
#include "Tire.h"
#include "Suspension.h"
#include "ParticleEmitters.h"
#include "SceneManager.h"
#include "InputModifier.h"
#include "DIKeyCodes.h"
#include "CarProcedural.h"
#include "CollisionCharacter.h"

void Vehicle::UpdateMass(float extraWeight)
{
    SoultreePhysicsCharacter::UpdateMass(extraWeight);
    suspensionMass = (suspensionWeightScale * baseWeight + extraWeight) * 0.0310558993f;   // 1/32.2
}

// Mean of a sum over n entries.
//! codegen: the reciprocal is the helper's own local -> VEHICLE.md#getaveragegroundnormal
static inline Vec3 VehMean(const Vec3& sum, int n)
{
    float k = 1.0f / n;
    return Vec3(k * sum.x, k * sum.y, k * sum.z);
}

// Normalise with the fast inverse square root; a unit vector is returned as it is.
//! codegen: v by value, and (x*x + y*y) + z*z -> VEHICLE.md#getaveragegroundnormal
static inline Vec3 VehNormalizedV(Vec3 v)
{
    float len2 = (v.x * v.x + v.y * v.y) + v.z * v.z;
    if (len2 == 1.0f)
        return v;
    float inv = FastInvSqrt(len2);
    return Vec3(v.x * inv, v.y * inv, v.z * inv);
}

// Resets the vehicle after the base reset. The contacts and the crash state are
// cleared as ClearCrashState clears them, the lean, steering and wheel members get
// their defaults, and the gearbox goes back to its first gear with a random up-shift
// point in that gear's shift window (rand() / 32768).
void Vehicle::ResetDynamicState(float extraWeight)
{
    SoultreePhysicsCharacter::ResetDynamicState(extraWeight);
    scaledTurnRadius = 0.0f;
    forwardSpeed = 0.0f;
    movingForward = 1;
    for (int i = 0; i < collisionPointCount; i++) {
        VehicleContact* contact = ((VehicleContact**)collisionPoints)[i];
        if (contact->ownerNode != 0)
            contact->contactActive = 0;
    }
    crashState = 0;
    crashTimer = 0.0f;
    prevCrashState = 0;
    wheelPointInContact = 0;
    landingLatched = 0;
    smoothedVerticalAccel = 0.0f;
    smoothedForwardAccel = 0.0f;
    prevLocalForwardVelocity = 0.0f;
    tiltAxisLocal = kVec3Zero;
    leanError = 0.0f;
    turnRate = 0.0f;
    steerRate = 0.0f;
    leanAngle = 0.0f;
    leanCos = 1.0f;
    wheelForwardAlignment = 1.0f;
    targetLeanAngle = 0.0f;
    contactTotal = 0;
    steerPoseState = 1;
    throttleInput = 0.0f;
    prevControlInput = kVec3Zero;
    throttleOn = false;
    driveDisengaged = false;
    backingUp = 0;
    EngineGearbox* gearbox = engineState;
    if (gearbox) {
        gearbox->currentGear = 0;
        gearbox->currentRpm = 0.0f;
        gearbox->lastUpdateRpm = 0.0f;
        gearbox->throttleFraction = 0.0f;
        gearbox->shiftTimer = 0.0f;
        gearbox->driveCut = 1;
        float unit = (float)rand() * 3.05175781e-05f;
        gearbox->upShiftRpm = unit * gearbox->shiftWindowWidths[gearbox->currentGear]
                              + gearbox->shiftRanges[gearbox->currentGear].lowerRpm;
    }
    RunTickers();
    ResetWheelContacts();
}

//! codegen: (x*x + y*y) + z*z -> VEHICLE.md#vector-helpers
static inline float VehLen2(const Vec3& v) { return (v.x * v.x + v.y * v.y) + v.z * v.z; }

// Keeps the respawn point: the position and the horizontal heading (savedForward with
// y = 0), normalised; a zero vector when the heading is vertical.
void Vehicle::SnapshotRespawnPose()
{
    respawnPosition = position;
    respawnHeading = savedForward;
    respawnHeading.y = 0.0f;
    float len2 = VehLen2(respawnHeading);
    if (len2 == 0.0f) {
        respawnHeading = kVec3Zero;
        return;
    }
    float inv = FastInvSqrt(len2);
    respawnHeading.x *= inv;
    respawnHeading.y *= inv;
    respawnHeading.z *= inv;
}

//! nonmatching -> VEHICLE.md#constructor
Vehicle::Vehicle(int flags) : GameObject(1), SoultreePhysicsCharacter(flags)
{
    inverseLoadMass = 1.0f;
    loadWeight = 0;
    engineState = NULL;
    drivenWheelCount = 0;
    steerState = NULL;
    verticalAccelSmoother = NULL;
    forwardAccelSmoother = NULL;
    weightForce = kVec3Zero;
    particleManager = NULL;
    sparkEmitter = NULL;
    inShadow = 0;
    shadowLight = NULL;
    attachmentResetPending = 0;
    crashYaw = 0;
    crashedUpsideDown = 0;
    pointsTouching = 0;
    outOfRace = 0;
    wheelList = NULL;
    wheelCapacity = 0;
    wheelCount = 0;
    lateTickers = NULL;
    lateTickerCapacity = 0;
    lateTickerCount = 0;
    earlyTickers = NULL;
    earlyTickerCapacity = 0;
    earlyTickerCount = 0;
    collisionPoints = NULL;
    collisionPointCapacity = 0;
    collisionPointCount = 0;
    attachments = NULL;
    attachmentCount = 0;
    attachmentCapacity = 0;
    terrainScale = 1.0f;
    inputMap = NULL;
    steerAxis = NULL;
    driveForceScale = 1.0f;
    leanAxis = NULL;
    throttleAxis = NULL;
    leanCos = 1.0f;
    wheelForwardAlignment = 1.0f;
    anyWheelInContact = 0;
    wheelPointInContact = 0;
    turnAngle = 0;
    turnRate = 0;
    primaryWheel = NULL;
    secondaryWheel = NULL;
    wheelsInContact = 0;
    ownedWheelsInContact = 0;
    steerRate = 0;
    stepTime = 0.025f;
    invStepTime = 40.0f;
    frameTime = 0;
    lastStepTime = 0.025f;
    allWheelsInContact = 0;
    prevCrashState = 0;
    prevThrottleFraction = 0;
    controlInput = kVec3Zero;
    prevControlInput = kVec3Zero;
    steerInput = 0;
    contactTotal = 0;
    touchingPointCount = 0;
    track = NULL;
    inputDevice = NULL;
    throttleInput = 0;
    steerPoseState = 1;
    *(int*)&pad_0x5B8 = 0;
    Vehicle::ResetDynamicState(165.0f);
    spawnProtected = 0;
    takeoffVelocity = kVec3Zero;
    takeoffPosition = kVec3Zero;
}

// Resets every wheel's contact state and vectors to defaults.
void Vehicle::ResetWheelContacts()
{
    for (int i = 0; i < wheelCount; i++) {
        VehicleWheel* wheel = wheelList[i];
        wheel->leanCos = 1.0f;
        wheel->slipVector = kVec3Zero;
        wheel->driveForce = kVec3Zero;
        wheel->driveMagnitude = 0.0f;
        wheel->field_0x254 = kVec3Zero;
        wheel->driveShare = 1.0f;
        wheel->tangentSin = 1.0f;
        wheel->driveShareComplement = 0.0f;
        wheel->rampLevel = 0.0f;
        wheel->driveDistance = 0.0f;
        wheel->rollAngle = 0;
        wheel->slipSpeed = 0;
        wheel->inContact = 0;
        wheel->tangentCos = 0.0f;
        wheel->shockExtending = 0;
        wheel->sceneNode->GetPositionIn(NULL, &wheel->wheelCenter);
        wheel->contactState = 0;
        wheel->frictionDirection = kVec3Zero;
        wheel->rotationalVelocity = kVec3Zero;
        wheel->penetration = -999.0f;
        wheel->tangentSpeed = 0;
        wheel->spinSpeed = 0;
        wheel->appliedShare = kVec3Zero;
        wheel->pointInContact = 0;
        wheel->frictionMagnitude = 0.0f;
        wheel->frictionForce = kVec3Zero;
        wheel->normalLoad = 0;
        wheel->normalLoadVector = kVec3Zero;
    }
}

// Resets every ticker (the shocks), the early ones first.
void Vehicle::RunTickers()
{
    for (int i = 0; i < earlyTickerCount; i++)
        earlyTickers[i]->Reset();
    for (int j = 0; j < lateTickerCount; j++)
        lateTickers[j]->Reset();
}

int Vehicle::AddEarlyTicker(Shock* t)
{
    if (earlyTickerCount < earlyTickerCapacity) {
        earlyTickers[earlyTickerCount] = t;
        earlyTickerCount++;
        return 1;
    }
    return 0;
}

int Vehicle::AddLateTicker(Shock* t)
{
    if (lateTickerCount < lateTickerCapacity) {
        lateTickers[lateTickerCount] = t;
        lateTickerCount++;
        return 1;
    }
    return 0;
}

// Appends a wheel with its shocks (an InlineShock or a RotatingShock) and its engine, and
// registers its contact point with the vehicle's contacts, with contactThreshold as its
// penetration threshold (Bike passes 0).
//! codegen: the shocks are ints; typed, they add two declarations to VehicleCore.h -> VEHICLE.md#addwheel
int Vehicle::AddWheel(VehicleWheel* wheel, int contactThreshold, int inlineShock, int rotatingShock,
                      VehicleWheelAux* engine)
{
    if (wheelCount < wheelCapacity) {
        wheel->inlineShock = (InlineShock*)inlineShock;
        wheel->rotatingShock = (RotatingShock*)rotatingShock;
        wheel->engine = (EngineGearbox*)engine;
        wheelList[wheelCount] = wheel;
        void* contact = wheel ? &wheel->contactPoint : NULL;
        VehAddContact(collisionPointCapacity, collisionPoints, contactThreshold, &collisionPointCount, contact);
        wheelCount++;
        if (engine)
            drivenWheelCount++;
        return 1;
    }
    return 0;
}

// The vehicle's collision object calls these on a hit. The owner records the other
// object's tag and handles the hit; HitOwner declares only what they use.
struct HitOwner {
    virtual void s0(); virtual void s1(); virtual void s2(); virtual void s3(); virtual void s4(); virtual void s5(); virtual void s6(); virtual void s7(); virtual void s8(); virtual void s9();
    virtual void s10(); virtual void s11(); virtual void s12(); virtual void s13(); virtual void s14(); virtual void s15(); virtual void s16(); virtual void s17(); virtual void s18(); virtual void s19();
    virtual void s20(); virtual void s21(); virtual void s22(); virtual void s23(); virtual void s24(); virtual void s25(); virtual void s26(); virtual void s27(); virtual void s28(); virtual void s29();
    virtual void s30(); virtual void s31(); virtual void s32(); virtual void s33(); virtual void s34(); virtual void s35(); virtual void s36(); virtual void s37();
    virtual void Slot38(int a);
    virtual void s39(); virtual void s40(); virtual void s41(); virtual void s42(); virtual void s43(); virtual void s44(); virtual void s45(); virtual void s46(); virtual void s47(); virtual void s48(); virtual void s49();
    virtual void s50(); virtual void s51();
    virtual int Slot52(int tag, CollisionObject* other);
    char pad[0x134-4];
    int hitTag;
};
void VehicleHit(CollisionObject* self, CollisionObject* other)
{
    HitOwner* owner = (HitOwner*)self->ownerObject;
    int tag = other->ownerType;
    owner->hitTag = tag;
    owner->Slot38(owner->Slot52(tag, other));
}

void VehicleHitBy(CollisionObject* self, CollisionObject* other)
{
    VehicleHit(self, other);
}

// The vehicle loader, called by the bike's. Allocates the wheel and ticker arrays and the
// two acceleration smoothers, builds the gearbox from the caller's tables or with zeros,
// runs the physics character's loader, then builds the spark emitter (a child object) and
// the steering control, aligned with the downward axis (startUp negated), and installs the
// hit callbacks.
GameObject* Vehicle::LoadVehicle(RenderTarget* context, const char* engineName, const char* modelPath,
                                 const LightManager* lights, const TextureContext* textures, Vec3 startPosition, Vec3 startForward,
                                 Vec3 startUp, void* terrainProbe, ControlInterface* map, void* linkedObject,
                                 float weight, float suspensionScale, float steerScale, void* device, int wheelCap,
                                 int extraContacts, int attachmentSlots, int earlyCap, int lateCap, int defaultEngine,
                                 int* torqueTable, int rpmLow, int rpmHigh, int rpmStep, float gearArg,
                                 VehicleAxis* steer, VehicleAxis* lean, VehicleAxis* throttle,
                                 Scene* trackObject, int createCollision)
{
    int i;

    inputMap = map;
    steerAxis = steer;
    leanAxis = lean;
    throttleAxis = throttle;
    suspensionWeightScale = suspensionScale;
    inputDevice = device;
    wheelCapacity = wheelCap;
    if (wheelCapacity > 0) {
        wheelList = (VehicleWheel**)new(__FILE__, 337) char[wheelCapacity * sizeof(VehicleWheel*)];
        for (i = 0; i < wheelCapacity; i++)
            wheelList[i] = NULL;
    }
    earlyTickerCapacity = earlyCap;
    if (earlyCap > 0) {
        earlyTickers = (Shock**)new(__FILE__, 348) char[earlyCap * sizeof(Shock*)];
        for (i = 0; i < earlyCap; i++)
            earlyTickers[i] = NULL;
    }
    lateTickerCapacity = lateCap;
    if (lateCap > 0) {
        lateTickers = (Shock**)new(__FILE__, 359) char[lateCap * sizeof(Shock*)];
        for (i = 0; i < lateCap; i++)
            lateTickers[i] = NULL;
    }
    crashReason = 0;
    justLanded = 0;
    referenceSpeed = 180.0f;
    maxLeanAngle = 40.0f * 0.01745329f;
    maxLeanRate = 120.0f * 0.01745329f;
    crashTimerReload = 2.0f;
    impactAccelLimit = 200.0f;
    speedGainLimit = -1000.0f;
    verticalAccelSmoother = new(__FILE__, 413) VehicleSmoother(0.14f);
    forwardAccelSmoother = new(__FILE__, 416) VehicleSmoother(0.5f);
    InitControlResponses();
    // the gearbox stores gearArg's bits as they are
    if (defaultEngine)
        engineState = new(__FILE__, 426) EngineGearbox(
            engineName, 0.02f, NULL, 0, 0, 0, reinterpret_cast<const int&>(gearArg),
            controlResponse[2], controlResponse[3]);
    else
        engineState = new(__FILE__, 437) EngineGearbox(
            engineName, 0.02f, torqueTable, rpmLow, rpmHigh, rpmStep, reinterpret_cast<const int&>(gearArg),
            controlResponse[2], controlResponse[3]);
    SoultreePhysicsCharacter::LoadPhysicsModel(context, 0, modelPath, lights, textures, startPosition,
                                                   startForward, startUp, terrainProbe, linkedObject,
                                                   weight, wheelCap + extraContacts, attachmentSlots,
                                                   trackObject, 0.02f, 100, 0.001f, 0.1f, 3,
                                                   trackObject ? trackObject->groundProbeMask : 0,
                                                   createCollision);
    if (particleManager) {
        sparkEmitter = new(__FILE__, 476) SparkParticleEmitter(1);
        GameObject::AppendChild((GameObject*)sparkEmitter->Create(renderContext, (ParticleManager*)particleManager), -1);
    }
    steerState = new(__FILE__, 480) SteeringControl(steerScale, controlResponse[0], &startForward, &startUp);
    Vec3 down = startUp * -1.0f;
    steerState->SetAxisFromDirection(&down, modelNode);
    steerState->SetAngle(0, modelNode);
    spawnProtectTimer = 0.0f;
    crashDirection = 0;
    if (collisionObject) {
        collisionObject->onHitCallback = VehicleHit;
        collisionObject->onHitByCallback = VehicleHitBy;
    }
    return this;
}

// The smoothers are plain structs; the engine and the steering have destructors of their
// own. The three arrays are freed and cleared, and the input map's value source releases
// its effects and resets the force feedback.
Vehicle::~Vehicle()
{
    if (verticalAccelSmoother)
        delete verticalAccelSmoother;
    if (forwardAccelSmoother)
        delete forwardAccelSmoother;
    if (engineState)
        delete engineState;
    if (steerState)
        delete steerState;
    if (wheelList) {
        delete wheelList;
        wheelList = NULL;
    }
    if (lateTickers) {
        delete lateTickers;
        lateTickers = NULL;
    }
    if (earlyTickers) {
        delete earlyTickers;
        earlyTickers = NULL;
    }
    if (inputMap && inputMap->activeJoystick) {
        inputMap->activeJoystick->ReleaseEffects();
        inputMap->activeJoystick->ResetForceFeedback();
    }
}

// Length with SoultreePhysicsBaseObject's sum: x*x, then y*y and z*z added; a unit squared
// length gives 1.0f without the square root.
//! codegen: written as SoultreePhysicsBaseObject's -> VEHICLE.md#applystaticcontactimpulse
static inline float VehLengthAcc(const Vec3& v)
{
    float lenSq = v.x * v.x;
    lenSq += v.y * v.y;
    lenSq += v.z * v.z;
    if (lenSq == 1.0f)
        return 1.0f;
    return (float)sqrt(lenSq);
}

// SoultreePhysicsBaseObject's contact impulse, except that while crashed it uses a 0.1
// restitution, shapeInvInertia and a zero scale. The world angular velocity is not
// refreshed for event 0x67.
void Vehicle::ApplyStaticContactImpulse(const Vec3* normal, const Vec3* relVel, const Vec3* arm,
                                  const Vec3* angScale, int eventKind, int scaleBits, float* impulseOut)
{
    if (crashState)
        ResolveContactImpulse(0.1f, invMass, modelNode, normal, relVel, arm, &shapeInvInertia, angScale,
                              &angularVelocity, &velocity, impulseOut, 0);
    else
        ResolveContactImpulse(restitution, invMass, modelNode, normal, relVel, arm, &invInertia, angScale,
                              &angularVelocity, &velocity, impulseOut, scaleBits);
    linearSpeed = VehLengthAcc(velocity);
    if (eventKind != kOwnerGround)
        worldAngularVelocity = modelNode->LocalToWorldDirection(angularVelocity);
}

// a x b.
//! codegen: each product parenthesised, inside the constructor -> VEHICLE.md#applybodycontactimpulse
static inline Vec3 VehCrossCtor(const Vec3& a, const Vec3& b)
{
    return Vec3((a.y * b.z) - (a.z * b.y), (a.z * b.x) - (a.x * b.z), (a.x * b.y) - (a.y * b.x));
}

// Each body's velocity at its contact arm (velA + worldAngVelA x armA, likewise for B),
// scaled by `scale`, goes with the frame data to ContactSolveImpulse. Then linearSpeed is
// |*velA| and worldAngularVelocity the angular velocity in world space.
//! codegen: one solver call per crashState arm -> VEHICLE.md#applybodycontactimpulse
void Vehicle::ApplyBodyContactImpulse(const Vec3* normal, Vec3* velA, const Vec3* worldAngVelA,
                                  const Vec3* armA, int eventKind, float invMassB, int nodeB,
                                  const Vec3* velB, const Vec3* worldAngVelB, const Vec3* armB,
                                  Vec3* invInertiaB, Vec3* angVelB, int velBOrNull,
                                  float* impulseOut, float scale)
{
    scratchVector = VehCrossCtor(*worldAngVelA, *armA);
    Vec3 pointVelA = (*velA + scratchVector) * scale;
    scratchVector = VehCrossCtor(*worldAngVelB, *armB);
    Vec3 pointVelB = (scratchVector + *velB) * scale;
    if (crashState)
        ContactSolveImpulse(restitution, normal, invMass, modelNode, &pointVelA, armA, &shapeInvInertia,
                            &angularVelocity, velA, invMassB, (SoultreeObject*)nodeB, &pointVelB, armB,
                            invInertiaB, angVelB, (Vec3*)velBOrNull, impulseOut);
    else
        ContactSolveImpulse(restitution, normal, invMass, modelNode, &pointVelA, armA, &invInertia,
                            &angularVelocity, velA, invMassB, (SoultreeObject*)nodeB, &pointVelB, armB,
                            invInertiaB, angVelB, (Vec3*)velBOrNull, impulseOut);
    float len2 = velA->z * velA->z + (velA->x * velA->x + velA->y * velA->y);
    linearSpeed = (len2 == 1.0f) ? 1.0f : (float)sqrt(len2);
    worldAngularVelocity = modelNode->LocalToWorldDirection(angularVelocity);
}

// True when the speed change this step (linearSpeed - prevSpeed) is below
// dt * speedGainLimit; Bike's crash test passes its clamped step time and treats a true
// answer as crash reason 4.
int Vehicle::IsSpeedGainBelowLimit(float dt)
{
    return linearSpeed - prevSpeed < dt * speedGainLimit;
}

// Asks DetectCrash, which a plain vehicle answers with 0, whether the vehicle crashed, and
// stores the answer in crashState. On a crash the motion stops, the horizontal heading, the
// yaw and whether the vehicle lies upside down are recorded, and a wreck is requested.
int Vehicle::CheckCrash()
{
    int crashed = DetectCrash();
    crashState = crashed;
    if (crashed) {
        Vec3 heading(bodyForward.x, 0.0f, bodyForward.z);
        motionActive = 0;
        motionCompleted = 0;
        motionIndex = 0;
        crashHeading = heading;
        crashedUpsideDown = savedUp.y < 0.0f;
        crashYaw = savedYaw;
        wreckPending = 1;
    }
    return crashed;
}

static inline Vec3 VehOffset(const Vec3& a, const Vec3& b)
{
    Vec3 r;
    r.x = a.x - b.x;
    r.y = a.y - b.y;
    r.z = a.z - b.z;
    return r;
}

static inline Vec3 VehOnes()
{
    Vec3 r;
    r.x = 1.0f;
    r.y = 1.0f;
    r.z = 1.0f;
    return r;
}

// The collision object's contact and the event's other body, as ApplyCollisionEvent
// reads them.
struct VehicleContactSet {
    char pad_0x00[0xA0];
    Vec3 contactPoint;
    Vec3 contactNormal;
};
struct VehicleCollisionEvent {
    char pad_0x00[0x60];
    Vehicle* otherBody;
};

// The response to a collision of the given kind with another party. Builds the contact
// geometry (the contact point relative to each centre of mass, the other body's velocity,
// angular state and inverse inertia) and hands it to the impulse solver:
// ApplyBodyContactImpulse when there is another body, else ApplyStaticContactImpulse.
// Then it stops a residual creep and, if `notify` is set, runs CheckCrash.
void Vehicle::ApplyCollisionEvent(int notify, int eventKind, void* event)
{
    float otherInvMass;         // the other body's invMass or 0; then the solver's impulse
    int otherVelOrNull;         // the other body's velocity, or 0 for static parties
    Vec3 angScale;              // per-axis angular response scale (1,1,1)
    Vec3 otherInvInertia;       // the other body's inverse inertia diagonal
    Vec3 otherArm;              // contact point relative to the other body's centre of mass
    Vec3 otherWorldAngVel;      // the other body's world angular velocity
    int otherNode;              // the other body's scene node, passed as an int
    int hasBody;
    Vec3* otherVel = NULL;
    Vehicle* other = NULL;
    Vec3* otherAngVel;          // the other body's angularVelocity, or 0
    Vec3 arm;                   // contact point relative to our centre of mass

    angScale = VehOnes();
    switch (eventKind) {
    case kOwnerUnknown102:
    case kOwnerCourseObject:
        angScale = VehOnes();
        hasBody = 0;
        if (particleManager && (particleManager->isEnabled)) {
            sparkEmitter->SetPosition(
                reinterpret_cast<const ParticleVec3&>(((VehicleContactSet*)collisionObject)->contactPoint));
            sparkEmitter->launchVelocity = ParticleVec3(0.0f, 12.0f, 0.0f);
            sparkEmitter->burstPending = 1;
        }
        break;
    case kOwnerVegetationHull:
        angScale = VehOnes();
        hasBody = 0;
        break;
    case 0:
    case 1:
        hasBody = 1;
        other = ((VehicleCollisionEvent*)event)->otherBody;
        otherInvMass = other->invMass;
        otherVel = &other->velocity;
        otherNode = (int)other->modelNode;
        otherArm = VehOffset(((VehicleContactSet*)collisionObject)->contactPoint, other->centerOfMass);
        otherWorldAngVel = other->worldAngularVelocity;
        otherAngVel = &other->angularVelocity;
        otherInvInertia = other->invInertia;
        break;
    case kOwnerCar: {
        otherInvMass = 0;
        CarProcedural* car = (CarProcedural*)((VehicleCollisionEvent*)event)->otherBody;
        otherNode = (int)car->carModel;
        otherArm = kVec3Zero; otherWorldAngVel = kVec3Zero; otherInvInertia = kVec3Zero;
        otherVel = (Vec3*)&car->pathVelocity;
        otherAngVel = NULL;
        angScale = VehOnes();
        hasBody = 1;
        break;
    }
    case kOwnerCharacter: {
        otherInvMass = 0;
        CollisionCharacter* character = (CollisionCharacter*)((VehicleCollisionEvent*)event)->otherBody;
        otherNode = (int)character->modelNode;
        otherArm = kVec3Zero; otherWorldAngVel = kVec3Zero; otherInvInertia = kVec3Zero;
        otherVel = &character->nodeVelocity;
        otherAngVel = NULL;
        angScale = VehOnes();
        hasBody = 1;
        break;
    }
    default:
        return;
    }

    arm = VehOffset(((VehicleContactSet*)collisionObject)->contactPoint, centerOfMass);
    if (hasBody) {
        otherVelOrNull = (eventKind == kOwnerCharacter || eventKind == kOwnerCar) ? 0 : (int)otherVel;
        ApplyBodyContactImpulse(&((VehicleContactSet*)collisionObject)->contactNormal, &velocity,
                            &worldAngularVelocity, &arm, eventKind, otherInvMass, otherNode,
                            otherVel, &otherWorldAngVel, &otherArm, &otherInvInertia, otherAngVel,
                            otherVelOrNull, &otherInvMass, 1.0f);
        if (other) {
            other->asleep = 0;
            float len2 = VehLen2(*otherVel);
            other->linearSpeed = (len2 == 1.0f) ? 1.0f : (float)sqrt(len2);
            other->worldAngularVelocity = other->sceneNode->LocalToWorldDirection(*otherAngVel);
        }
    } else {
        Vec3 scaledAngVel = worldAngularVelocity;
        scaledAngVel.x *= angScale.x;
        scaledAngVel.y *= angScale.y;
        scaledAngVel.z *= angScale.z;
        scratchVector = CrossProduct(scaledAngVel, arm);
        Vec3 contactVelocity = velocity + scratchVector;
        ApplyStaticContactImpulse(&((VehicleContactSet*)collisionObject)->contactNormal, &contactVelocity, &arm,
                            &angScale, eventKind, 0, &otherInvMass);
    }
    if (prevSpeed < 0.001f && linearSpeed < 0.1f) {
        velocity = kVec3Zero;
        angularVelocity.y = 0.0f;
        linearSpeed = 0;
    }
    if (notify)
        CheckCrash();
}

// With respawnPending set, clears the crash state and puts the vehicle back at the respawn
// position (1). Otherwise, when GetRespawnKey names a key and it is down, clears the crash
// state (2). Returns 0 when neither happens.
int Vehicle::ApplyPendingRespawn(float dt)
{
    int code;
    if (respawnPending) {
        ClearCrashState();
        position = respawnPosition;
        modelNode->SetPosition(position);
        return 1;
    }
    if (GetRespawnKey(&code) && inputMap
        && inputMap->keyboard->IsButtonDown(code, kModifierAny, 0)) {
        ClearCrashState();
        return 2;
    }
    return 0;
}

static inline Vec3 VehScale(const Vec3& v, float k)
{
    Vec3 r;
    r.x = v.x * k;
    r.y = v.y * k;
    r.z = v.z * k;
    return r;
}

static inline float VehDistance(const Vec3& a, const Vec3& b)
{
    float dx = a.x - b.x;
    float dy = a.y - b.y;
    float dz = a.z - b.z;
    float d2 = (dy * dy + dx * dx) + dz * dz;
    if (d2 == 1.0f)
        return 1.0f;
    return FastSqrt(d2);
}

// Spreads a force over the active contacts, or over the wheels. One contact takes all of
// it; several share it by distance, weight = 1 - dist_i / sum(dist), so the nearest takes
// the biggest share. While a motion runs each wheel takes its stored weight; otherwise the
// wheels share it as contacts do, or the lead wheel takes it.
//! retail-quirk: last is never initialised, and one wheel makes a dead zero vector -> VEHICLE.md#distributecontactforce
void Vehicle::DistributeContactForce(const Vec3* force)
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
                dist[i] = VehDistance(centerOfMass, contact->contactPosition);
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
        for (i = 0; i < wheelCount; i++) {
            wheelList[i]->loadWeight = wheelList[i]->restLoadWeight;
            float share = wheelList[i]->loadWeight;
            wheelList[i]->appliedShare = *force * share;
        }
        return;
    }
    if (wheelsInContact > 1) {
        total = 0.0f;
        for (i = 0; i < wheelCount; i++) {
            VehicleWheel* wheel = wheelList[i];
            if (wheel->inContact) {
                dist[i] = VehDistance(centerOfMass, wheel->wheelPosition);
                total += dist[i];
            } else {
                wheel->loadWeight = 0.0f;
                wheel->appliedShare = kVec3Zero;
            }
        }
        for (i = 0; i < wheelCount; i++) {
            VehicleWheel* wheel = wheelList[i];
            if (wheel->inContact) {
                float weight = 1.0f - dist[i] / total;
                wheel->loadWeight = weight;
                wheel->appliedShare = *force * weight;
            }
        }
    } else if (wheelsInContact == 1) {
        for (i = 0; i < wheelCount; i++) {
            wheelList[i]->loadWeight = 0.0f;
            wheelList[i]->appliedShare = Vec3(0.0f);
        }
        primaryWheel->loadWeight = 1.0f;
        primaryWheel->appliedShare = *force;
    } else {
        for (i = 0; i < wheelCount; i++) {
            wheelList[i]->loadWeight = 0.0f;
            wheelList[i]->appliedShare = kVec3Zero;
        }
    }
}

// Places the vehicle at newPosition (its y at -1000 unless keepPlacement) with the new
// axes and settles it on its wheels twice (with keepPlacement SettleBodyToWheels keeps the
// height and takes settleUp as the up axis, else the ground normal). Then the wheel and
// body node positions are refreshed and the spawn protection starts, unless its duration
// is 0.
int Vehicle::ResetToPlacement(const Vec3* newPosition, const Vec3* newForward, const Vec3* newUp, const Vec3* settleUp,
                                  int keepPlacement, float extraWeight)
{
    ResetDynamicState(extraWeight);
    bodyForward = *newForward;
    bodyUp = *newUp;
    float y;
    if (keepPlacement)
        y = newPosition->y;
    else
        y = -1000.0f;
    modelNode->SetPosition(newPosition->x, y, newPosition->z);
    modelNode->GetPosition(&position);
    ResetBodyOrientation();
    PlaceWheels();
    SettleBodyToWheels((Vec3*)settleUp, keepPlacement);
    PlaceWheels();
    SettleBodyToWheels((Vec3*)settleUp, keepPlacement);
    for (int i = 0; i < wheelCount; i++) {
        VehicleWheel* wheel = wheelList[i];
        wheel->sceneNode->GetPositionIn(NULL, &wheel->wheelCenter);
    }
    centerNode->GetPositionIn(NULL, &centerOfMass);
    ApplyRestPose();
    if (collisionObject)
        collisionObject->SnapPlacement();
    justReset = 1;
    attachmentResetPending = 1;
    respawnPending = 0;
    int flag = 1;
    if (GetSpawnProtectionDuration() == 0.0f)
        flag = 0;
    SetSpawnProtection(flag, GetSpawnProtectionDuration(), 0);
    return 0;
}

// Sorts the stick (controlInput.y, steerInput) into eight directions, 0 to 7, by the band
// +-0.52057 * |v| around each axis; -1 inside the dead zone (|v|^2 <= 0.25).
int Vehicle::ClassifyInputDirection()
{
    float magnitudeSq = steerInput * steerInput + controlInput.y * controlInput.y;
    if (magnitudeSq > 0.25f) {
        float band = FastSqrt(magnitudeSq) * 0.52057f;
        if (controlInput.y > band) {
            if (steerInput > band)
                return 3;
            if (-band > steerInput)
                return 0;
            return 4;
        }
        float negBand = -band;
        if (controlInput.y < negBand) {
            if (steerInput > band)
                return 2;
            if (steerInput < negBand)
                return 1;
            return 6;
        }
        if (steerInput > 0.0f)
            return 7;
        return 5;
    }
    return -1;
}

void Vehicle::SelectRiderPose(float frame)
{
    IsRiderPoseLocked();
}

// The point the body turns about, from the position in body axes: the wheel in contact;
// with two, the undriven one, or their midpoint once the driven wheel takes 0.9 of the
// drive (rotationPivot when neither is driven). In the air, with body contacts or with more
// than two wheels down it is rotationPivot.
//! codegen: a transform per branch, and the midpoint through three temporaries -> VEHICLE.md#computerotationpivot
Vec3* Vehicle::ComputeRotationPivot(Vec3* out, float slideAngle)
{
    if (!airborne && !pointsTouching && wheelsInContact <= 2) {
        if (wheelsInContact == 2) {
            // driven has the engine (drive) object, other is the remaining wheel
            VehicleWheel* driven;
            VehicleWheel* other = secondaryWheel;
            if (other->engine) {
                driven = other;
                other = primaryWheel;
            } else {
                driven = primaryWheel;
                if (!driven->engine) {
                    *out = rotationPivot;
                    return out;
                }
            }
            if (driven->driveShare < 0.9f) {
                scratchVector = other->wheelPosition - position;
                *out = modelNode->WorldToLocalDirection(scratchVector);
            } else {
                Vec3 span = driven->wheelPosition - other->wheelPosition;
                Vec3 half = span * 0.5f;
                Vec3 mid = half + other->wheelPosition;
                scratchVector = mid - position;
                *out = modelNode->WorldToLocalDirection(scratchVector);
            }
        } else {
            scratchVector = primaryWheel->wheelPosition - position;
            *out = modelNode->WorldToLocalDirection(scratchVector);
        }
    } else {
        *out = rotationPivot;
    }
    return out;
}

static inline float VehDotG(const Vec3& a, const Vec3& b)
{
    return (a.x * b.x + a.y * b.y) + a.z * b.z;
}

//! codegen: member copies, stored through the wheel -> VEHICLE.md#applywheeldriveandfriction
static inline void VehSetV(Vec3& d, const Vec3& s) { d.x = s.x; d.y = s.y; d.z = s.z; }
//! codegen: dword copies keep the zero temporary -> VEHICLE.md#applywheeldriveandfriction
static inline void VehCopyBits(Vec3& d, const Vec3& s)
{
    ((long*)&d)[0] = ((const long*)&s)[0];
    ((long*)&d)[1] = ((const long*)&s)[1];
    ((long*)&d)[2] = ((const long*)&s)[2];
}

// Unless crashed, every wheel applies its share of the drive: 1 / the number of wheels in
// contact that have a driveStrength. Then for every wheel in contact the load pressing it
// into the ground, -(appliedShare . groundNormal) and at least 0, is stored with its vector
// and the contact point's friction force is updated. When frictionMagnitude is positive
// and the budget (spinSpeed + tangentSpeed) is not 0, the friction takes up to
// min(*speed, budget) of *speed: frictionForce, scaled by (mass / dt * taken) /
// frictionMagnitude when that is below 1, goes into *force and its moment about
// relativePosition into *worldTorque.
//! nonmatching -> VEHICLE.md#applywheeldriveandfriction
void Vehicle::ApplyWheelDriveAndFriction(float* speed, Vec3* worldTorque, Vec3* force)
{
    int i;
    float driven = 0.0f;
    for (i = 0; i < wheelCount; i++) {
        VehicleWheel* wheel = wheelList[i];
        if (wheel->inContact && wheel->driveStrength != 0.0f)
            driven += 1.0f;
    }
    if (crashState == 0 && driven != 0.0f) {
        float share = 1.0f / driven;
        for (i = 0; i < wheelCount; i++)
            wheelList[i]->ApplyDrive(share, stepTime, movingForward, bodyMass, speed, worldTorque, force);
    }
    for (i = 0; i < wheelCount; i++) {
        VehicleWheel* wheel = wheelList[i];
        if (!wheel->inContact)
            continue;
        float load = VehDotG(wheel->appliedShare, wheel->groundNormal);
        wheel->normalLoad = load;
        if (load >= 0.0f) {
            VehCopyBits(wheel->normalLoadVector, Vec3(0.0f, 0.0f, 0.0f));
            wheel->normalLoad = 0.0f;
        } else {
            Vec3 scaled;
            load = -load;
            wheel->normalLoad = load;
            VehSetV(wheel->normalLoadVector, *Vec3ScaleCall(&scaled, &wheel->groundNormal, load));
        }
        wheel->contactPoint.ComputeFrictionForce();
        float budget = wheel->spinSpeed + wheel->tangentSpeed;
        float timeScale = wheel->frictionMagnitude;
        if (timeScale > 0.0f && budget != 0.0f) {
            float dt = stepTime;
            float mass = bodyMass;
            float taken = (*speed < budget) ? *speed : budget;
            if (taken <= 0.0f)
                taken = 0.0f;
            float rate = mass / dt;
            Vec3 impulse;
            if (timeScale > rate * taken) {
                float fraction = rate * taken / timeScale;
                Vec3 scaled = wheel->frictionForce * fraction;
                *speed = *speed - taken;
                impulse = scaled;
            } else {
                *speed = *speed - timeScale / rate;
                VehCopyBits(impulse, wheel->frictionForce);
            }
            *force += impulse;
            *worldTorque += CrossProduct(wheel->relativePosition, impulse);
        }
    }
}

void Vehicle::UpdateAirborneState(int nowAirborne)
{
    if (crashState) {
        landingLatched = 0;
        if (airborne && !nowAirborne)
            justLanded = 1;
    } else if (airborne && !nowAirborne && !landingLatched) {
        landingLatched = 1;
        justLanded = 1;
    }
    if (!airborne && nowAirborne) {
        takeoffVelocity = velocity;
        takeoffPosition = position;
    }
}

static inline Vec3 VehNormalized(const Vec3& v)
{
    float len2 = VehLen2(v);
    if (len2 == 1.0f)
        return v;
    float inv = FastInvSqrt(len2);
    Vec3 r;
    r.x = inv * v.x;
    r.y = inv * v.y;
    r.z = inv * v.z;
    return r;
}

// The smaller of a and b.
//! codegen: by value, so each component stays on the x87 stack -> VEHICLE.md#vector-helpers
static inline float VehMinF(float a, float b) { return (a < b) ? a : b; }

// Sums the ground normals and the loads of the wheels in contact (of every wheel when
// `wheel` is given) and the roll directions of the steered ones; with more than one wheel
// in contact the normal is normalised and the load averaged. With steered and unsteered
// wheels together, or a given wheel, the velocity is deflected along roll direction x
// normal: turnAngle is DeflectVelocity's angle at the last steered wheel and turnRate that
// angle per second. Otherwise both are 0. Nothing changes while crashed.
//! codegen: the last steered wheel kept apart from the argument -> VEHICLE.md#computegroundnormalandturn
void Vehicle::ComputeGroundNormalAndTurn(Vec3* out, VehicleWheel* wheel)
{
    if (crashState != 0)
        return;
    float load = 0.0f;
    int mixed = 0;
    int flagged = 0;
    int plain = 0;
    Vec3 sum = kVec3Zero;
    *out = kVec3Zero;
    VehicleWheel* last = wheel;
    for (int i = 0; i < wheelCount; i++) {
        VehicleWheel* current = wheelList[i];
        if (current->inContact || wheel) {
            if (current->ownerRef) {
                last = wheelList[i];
                flagged++;
                sum.x += last->rollDirection.x;
                sum.y += last->rollDirection.y;
                sum.z += last->rollDirection.z;
                out->x += last->groundNormal.x;
                out->y += last->groundNormal.y;
                out->z += last->groundNormal.z;
                load += last->contactLoad;
                if (plain != 0)
                    mixed = 1;
            } else {
                plain++;
                out->x += current->groundNormal.x;
                out->y += current->groundNormal.y;
                out->z += current->groundNormal.z;
                load += wheelList[i]->contactLoad;
                if (flagged > 0)
                    mixed = 1;
            }
        }
    }
    if (wheelsInContact > 1) {
        float len2 = VehLen2(*out);
        if (len2 == 0.0f) {
            *out = kVec3Zero;
        } else {
            float inv = FastInvSqrt(len2);
            out->x = inv * out->x;
            out->y = inv * out->y;
            out->z = inv * out->z;
        }
        float contactCount = (float)wheelsInContact;
        load = load / contactCount;
    }
    if (mixed == 0 && wheel == NULL) {
        turnAngle = 0.0f;
        turnRate = 0.0f;
        if (wheelsInContact < 1)
            *out = wheelList[0]->groundNormal;
        return;
    }
    Vec3 turnCross = ((VehV3&)sum).Cross(*out);
    Vec3 axis = VehNormalized(turnCross);
    turnAngle = DeflectVelocity(&last->sideAxis, &axis, VehMinF(load, 1.0f), 1.0f);
    turnRate = turnAngle * invStepTime;
}

// wheelBase / sin(steer angle), the turn radius; 0 with the wheel straight.
float Vehicle::GetTurnRadius(const Vec3* point, const Vec3* dir)
{
    SteeringControl* steer = steerState;
    float absAngle = steer->angle;
    if (absAngle < 0.0f)
        absAngle = -absAngle;
    if (absAngle == 0.0f)
        return 0.0f;
    return wheelBase / sinf(steer->angle);
}

static inline float VehAbs(float x)
{
    if (x < 0.0f)
        x = -x;
    return x;
}

static inline float VehAbsT(float x) { return x < 0.0f ? -x : x; }

static inline Vec3 VehSum(const Vec3& a, const Vec3& b)
{
    Vec3 r;
    r.x = a.x + b.x;
    r.y = a.y + b.y;
    r.z = a.z + b.z;
    return r;
}

// Deflects the velocity by an impulse along `dir`. k = GetTurnRadius * d, the impulse is
// r = -m^2 / k * dt with m the forward speed, and the change dir * r is scaled by
// min(1.5 * c, 1); the new velocity keeps the old speed, so it is a pure turn. Returns the
// signed angle between the old and the new velocity (negated when moving backwards); 0
// with the wheel straight, a new velocity near zero or an angle that is not finite.
//! codegen: the product stored straight into scaledTurnRadius -> VEHICLE.md#deflectvelocity
float Vehicle::DeflectVelocity(Vec3* point, Vec3* dir, float c, float d)
{
    scaledTurnRadius = GetTurnRadius(point, dir) * d;
    if (VehAbsT(scaledTurnRadius) > 0.0f) {
        float k = scaledTurnRadius;
        float m = forwardSpeed;
        float nk = -k;
        float r = m * m / nk * stepTime;
        Vec3 t = VehScale(*dir, r);
        float s = c * 1.5f;
        Vec3 u;
        u.x = t.x * (s = (s < 1.0f) ? s : 1.0f);
        u.y = t.y * s;
        u.z = t.z * s;
        scratchVector = u + velocity;
        Vec3* nv = &scratchVector;
        float len2 = VehLen2(*nv);
        float len;
        if (len2 == 1.0f)
            len = 1.0f;
        else
            len = (float)sqrt(len2);
        if (!(VehAbsT(len) < 0.01f)) {
            float sign = -1.0f;
            if (!(k < 0.0f))
                sign = 1.0f;
            float dot = VehDotG(scratchVector, velocity);
            float angle = VehAbs((float)acos(dot / (len * linearSpeed))) * sign;
            if (_finite(angle)) {
                velocity = VehScale(*nv, linearSpeed / len);
                if (movingForward)
                    return angle;
                angle = -angle;
                return angle;
            }
        }
    }
    return 0.0f;
}

void Vehicle::RemoveFromRace()
{
    outOfRace = 1;
    Disable();
    reinterpret_cast<D3DIMSoultreeObject*>(modelNode)->ClearScreenRects();
}

// The normalised average of the wheels' ground normals.
Vec3* Vehicle::GetAverageGroundNormal(Vec3* out)
{
    Vec3 sum = wheelList[0]->groundNormal;
    int count = wheelCount;
    for (int i = 1; i < count; i++)
        sum += wheelList[i]->groundNormal;
    Vec3 avg = VehMean(sum, count);
    *out = VehNormalizedV(avg);
    return out;
}

// The same for the wheels in contact (wheelsInContact of them); with none, the first
// wheel's normal as it is.
Vec3* Vehicle::GetContactGroundNormal(Vec3* out)
{
    int count = wheelsInContact;
    if (count == 0) {
        *out = wheelList[0]->groundNormal;
        return out;
    }
    Vec3 sum;
    int first = 1;
    for (int i = 0; i < wheelCount; i++) {
        VehicleWheel* wheel = wheelList[i];
        if (wheel->inContact) {
            if (first) {
                sum = wheel->groundNormal;
                first = 0;
            } else {
                sum += wheel->groundNormal;
            }
        }
    }
    Vec3 avg = VehMean(sum, count);
    *out = VehNormalizedV(avg);
    return out;
}

static inline float VehDotI(const Vec3* a, const Vec3* b)
{
    return a->y * b->y + a->x * b->x + a->z * b->z;
}
static inline Vec3 VehNormalizedD(const Vec3& v)
{
    float len2 = Vec3DotCall(&v, &v);
    if (len2 == 1.0f)
        return v;
    float inv = FastInvSqrt(len2);
    Vec3 r;
    r.x = inv * v.x;
    r.y = inv * v.y;
    r.z = inv * v.z;
    return r;
}
static inline float VehMinF56(float a, float b) { return (a < b) ? a : b; }

static inline Vec3 VehCross56(const Vec3& u, const Vec3& v)
{
    Vec3 r;
    r.x = v.z * u.y - v.y * u.z;
    r.y = v.x * u.z - v.z * u.x;
    r.z = v.y * u.x - v.x * u.y;
    return r;
}

// The lean of the body about the forward axis: the reference normal (up, or the average
// wheel normal) projected off the axis, against the body's up axis (sideAxis x forward).
// leanAngle is the asin of the length of their cross product, signed by the side it falls
// on, and its cosine goes to leanCos when updateLeanCos is set. Without wheels, or with
// the normal along the axis, the saved roll is used.
//! nonmatching -> VEHICLE.md#updateleanfromnormal
void Vehicle::UpdateLeanFromNormal(Vec3* forward, int updateLeanCos, Vec3* up)
{
    if (wheelCount == 0) {
        leanAngle = savedRoll;
        leanCos = bodyCosRoll;
        return;
    }
    Vec3 normal;
    if (!up) {
        Vec3 averageNormal;
        normal = *GetAverageGroundNormal(&averageNormal);
    } else
        normal = *up;
    Vec3* perp = &scratchVector2;
    Vec3 scaled;
    Vec3 proj = *Vec3ScaleCall(&scaled, forward, Vec3DotCall(&normal, forward));
    Vec3 difference;
    *perp = *Vec3SubtractCall(&difference, &normal, &proj);
    if (!(perp->x == 0.0f && perp->y == 0.0f && perp->z == 0.0f) && perp) {
        *perp = Vec3Normalize(*perp);
        scratchVector = VehCross56(sideAxis, *forward);
        Vec3 side = VehNormalizedD(scratchVector);
        scratchVector = ((VehV3&)scratchVector2).Cross(side);
        float sign = -1.0f;
        float facing = VehDotG(*forward, scratchVector);
        if (facing < 0.0f)
            sign = 1.0f;
        float len2 = VehLen2(scratchVector);
        float len;
        if (len2 != 1.0f) {
            float root = (float)sqrt(len2);
            len = VehMinF56(root, 1.0f);
        } else
            len = 1.0f;
        float sine = len * sign;
        double angle = asin(sine);
        leanAngle = (float)angle;
        float cosine = (float)cos(angle);
        if (updateLeanCos)
            leanCos = cosine;
        return;
    }
    leanAngle = savedRoll;
    leanCos = bodyCosRoll;
}

float Vehicle::GetLeanAngle() { return leanAngle; }

// Settles the body on the wheels: with one wheel only the height follows that wheel; with
// more, the body axes are rebuilt from the wheel normal (or settleUp), the highest wheel
// sets the height, and a two-wheeler is turned by its lean angle. The orientation block is
// then rebuilt from the axes and its previous copy refreshed.
void Vehicle::SettleBodyToWheels(Vec3* settleUp, int keepPlacement)
{
    if (wheelCount < 1)
        return;
    RunTickers();
    if (wheelCount == 1) {
        if (keepPlacement == 0) {
            float height = primaryWheel->groundPoint.y;
            position.y = height;
            modelNode->SetPosition(position.x, height, position.z);
        }
        primaryWheel->penetration = 0.0f;
    } else {
        VehicleWheel* top = wheelList[0];
        Vec3 dir;
        Vec3 axis;
        if (keepPlacement) {
            dir = *settleUp;
        } else {
            VehicleWheel* second = wheelList[1];
            for (int i = 1; i < wheelCount; i++) {
                VehicleWheel* wheel = wheelList[i];
                if (wheel->groundPoint.y > top->groundPoint.y) {
                    top = wheelList[i];
                    second = top;
                } else if (wheel->groundPoint.y > second->groundPoint.y) {
                    second = wheel;
                }
            }
            dir = *GetAverageGroundNormal(&axis);
        }
        modelNode->SetAxesIn(NULL, &bodyForward, &dir, 1, 0);
        LoadBodyAxes();
        modelNode->GetPositionIn(NULL, &position);
        if (keepPlacement == 0) {
            float height = top->bodyPositionY - top->wheelPosition.y + top->groundPoint.y;
            position.y = height;
            modelNode->SetPosition(position.x, height, position.z);
        }
        if (wheelCount == 2) {
            Vec3 localAxis;
            axis = *GetPivotAndForwardAxis(&localAxis, &rotationPivot);
            UpdateLeanFromNormal(&axis, 0, &dir);
            localAxis = modelNode->WorldToLocalDirection(axis);
            float lean = leanAngle;
            if (VehAbsT(lean) > 0.001f) {
                if (VehAbsT(localAxis.z) > 0.001f || VehAbsT(localAxis.y) > 0.001f
                    || VehAbsT(localAxis.x) > 0.001f) {
                    modelNode->RotateAboutPoint(rotationPivot, localAxis, lean);
                    LoadBodyAxes();
                    modelNode->GetPositionIn(NULL, &position);
                }
            }
        }
    }
    steerState->node->SetAxesIn(NULL, &bodyForward, &bodyUp, 0, 1);
    airborne = false;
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
}

// Reads the controls: the throttle axis into throttleInput (0 inside the 0.2 dead zone, -1
// without a device), the lean and steering axes negated into controlInput.y and
// steerInput, and the steering into controlInput.x (cubed for axis kinds 2 and 3).
void Vehicle::ReadControlAxes(float dt)
{
    if (inputDevice && throttleAxis) {
        float throttle = throttleAxis->axisValue;
        if (throttle > 0.2f)
            throttleInput = throttle;
        else
            throttleInput = 0.0f;
    } else {
        throttleInput = -1.0f;
    }
    controlInput.y = -leanAxis->axisValue;
    steerInput = -steerAxis->axisValue;
    VehicleAxisSource* src = steerAxis->axisSource;
    if (src && !reinterpret_cast<InputDevice*>(src)->IsDeviceSubtype(4)
        && (steerAxis->axisSource->kindCode == 2 || steerAxis->axisSource->kindCode == 3)) {
        float steer = steerInput;
        float sq = steer * steer;
        controlInput.z = 0.0f;
        controlInput.x = sq * steerInput;
    } else {
        controlInput.z = 0.0f;
        controlInput.x = steerInput;
    }
}

void Vehicle::UpdateControlInput(float dt)
{
    if (crashState == 0) {
        ReadControlAxes(dt);
        return;
    }
    controlInput = kVec3Zero;
    steerInput = 0.0f;
    throttleInput = 0.0f;
}

// Places the wheels. Each wheel's shock is retracted by a quarter of the last step and the
// wheel probed against the ground; a wheel not in contact is retracted by three quarters
// and probed again, one in contact has its shock forces cleared. The second loop counts
// the wheels in contact (the first two become primaryWheel and secondaryWheel) and those
// with an owner, and sets reportContactOutputs on the first wheel in contact without one,
// else on wheel 0.
void Vehicle::PlaceWheels()
{
    int i;
    int unflagged;
    if (wheelCount == 0)
        return;
    wheelsInContact = 0;
    unflagged = 1;
    ownedWheelsInContact = 0;
    for (i = 0; i < wheelCount; i++) {
        VehicleWheel* wheel = wheelList[i];
        if (wheel->inlineShock)
            wheel->inlineShock->Retract(lastStepTime * 0.25f, (const ShockCarrier*)wheel);
        else if (wheel->rotatingShock)
            wheel->rotatingShock->Retract(lastStepTime * 0.25f, (const ShockCarrier*)wheel);
        ((Tire*)wheel)->UpdateSuspensionProbe(terrain, (const CollisionVec3*)&position, savedPitch,
                                              savedSinRoll, savedYaw,
                                              (const CollisionVec3*)&savedForward,
                                              (const CollisionVec3*)&savedUp, (TireNode*)poseNode);
        if (!wheel->inContact) {
            if (wheel->inlineShock)
                wheel->inlineShock->Retract(lastStepTime * 0.75f, (const ShockCarrier*)wheel);
            else if (wheel->rotatingShock)
                wheel->rotatingShock->Retract(lastStepTime * 0.75f, (const ShockCarrier*)wheel);
            ((Tire*)wheel)->UpdateSuspensionProbe(terrain, (const CollisionVec3*)&position, savedPitch,
                                                  savedSinRoll, savedYaw,
                                                  (const CollisionVec3*)&savedForward,
                                                  (const CollisionVec3*)&savedUp, (TireNode*)poseNode);
        } else if (wheel->inlineShock) {
            wheel->inlineShock->Shock::ClearForces();
        } else if (wheel->rotatingShock) {
            wheel->rotatingShock->Shock::ClearForces();
        }
    }
    for (i = 0; i < wheelCount; i++) {
        VehicleWheel* wheel = wheelList[i];
        if (wheel->inContact) {
            if (wheel->ownerRef) {
                ownedWheelsInContact++;
            } else if (unflagged) {
                wheel->reportContactOutputs = 1;
                unflagged = 0;
            }
            if (wheelsInContact == 0)
                primaryWheel = wheelList[i];
            else if (wheelsInContact == 1)
                secondaryWheel = wheelList[i];
            wheelsInContact++;
        }
    }
    if (unflagged)
        wheelList[0]->reportContactOutputs = 1;
}

int Vehicle::IsReverseRequested()
{
    return inputMap->IsDeviceButtonDown(DIK_BACK, 0, kModifierAny, 0) != 0;
}

int Vehicle::IsClutchRequested()
{
    return inputMap->IsDeviceButtonDown(DIK_LCONTROL, 0, kModifierAny, 0) != 0;
}

// The throttle: the throttle axis past a third, a device's throttle button (unless the hat
// is pressed with the throttle closed) or the up key.
int Vehicle::IsThrottleRequested()
{
    if ((inputDevice && throttleInput > 0.33f)
        || (inputMap->IsDeviceButtonDown(0, 2, kModifierAny, 0)
            && !IsPovHatPressed(engineState->throttleFraction == 0.0f)))
        return 1;
    return inputMap->IsDeviceButtonDown(DIK_UP, 0, kModifierAny, 0) != 0;
}

int Vehicle::IsBrakeRequested(VehicleWheel* wheel)
{
    if (inputMap->IsDeviceButtonDown(1, 2, kModifierAny, 0)
        && !IsPovHatPressed(wheel->rampLevel == 0.0f))
        return 1;
    return inputMap->IsDeviceButtonDown(DIK_DOWN, 0, kModifierAny, 0) != 0;
}

// True when arg is set and the joystick's first POV hat is not centred. The hat's angle
// is read into arg itself.
//! codegen: arg stays an int, and holds the angle -> VEHICLE.md#ispovhatpressed
int Vehicle::IsPovHatPressed(int arg)
{
    if (arg && inputMap->activeJoystick
        && inputMap->activeJoystick->GetPovAngle(0, (float*)&arg)
        && *(float*)&arg != -1.0f)
        return 1;
    return 0;
}

int Vehicle::QueryControlInput(int control, int modifier)
{
    return inputMap->IsControlDown(control, modifier);
}

void Vehicle::InitForceFeedback() { forceFeedbackGain = 0.5f; }

// Ramps each wheel's rampLevel toward 1 while its brake is requested and toward 0
// otherwise. Returns the first nonzero request.
int Vehicle::UpdateWheelRampLevels()
{
    int first = 0;
    for (int i = 0; i < wheelCount; i++) {
        int answer = IsBrakeRequested(wheelList[i]);
        if (!first)
            first = answer;
        float step = stepTime;
        VehicleWheel* wheel = wheelList[i];
        if (answer) {
            if (wheel->rampLevel < 1.0f) {
                float level = wheel->rampLevel + step * wheel->levelRiseRate;
                wheel->rampLevel = level;
                if (level >= 1.0f)
                    level = 1.0f;
                wheel->rampLevel = level;
            }
        } else if (wheel->rampLevel > 0.0f) {
            float level = wheel->rampLevel - step * wheel->levelFallRate;
            wheel->rampLevel = level;
            if (level <= 0.0f)
                level = 0.0f;
            wheel->rampLevel = level;
        }
    }
    return first;
}

void Vehicle::UpdateWheelRolls()
{
    float distanceScale = movingForward ? stepTime : -stepTime;
    int noContact = wheelsInContact == 0;
    for (int i = 0; i < wheelCount; i++)
        wheelList[i]->UpdateRoll(stepTime, distanceScale, noContact, allWheelsInContact, crashState, invMass);
}

// For every wheel with an engaged shock, the shock (the inline one, else the rotating one)
// damps the speed by the wheel's load.
void Vehicle::ApplyShockDamping(float* speed)
{
    for (int i = 0; i < wheelCount; i++) {
        VehicleWheel* wheel = wheelList[i];
        if (wheel->shockEngaged) {
            Shock* shock = wheel->inlineShock ? (Shock*)wheel->inlineShock : (Shock*)wheel->rotatingShock;
            if (shock)
                shock->ApplyDamping(wheel->loadWeight, suspensionMass, lastStepTime, speed);
        }
    }
}

// True when the two vectors are equal component by component.
//! order: before ApplyShockForces, which needs the declaration -> ORIGINAL_UNITS.md#definition-order
int __cdecl VehVec3Equal(const Vec3* a, const Vec3* b)
{
    if (a->x == b->x && a->y == b->y && a->z == b->z)
        return 1;
    return 0;
}

// A Vec3 built by the out-of-line constructor, as ApplyShockForces builds them.
//! codegen: constructs through the out-of-line constructor -> VEHICLE.md#applyshockforces
struct VehVec3Call : Vec3 {
    VehVec3Call(float x_, float y_, float z_);
};

// The constructor's out-of-line body.
VehVec3Call::VehVec3Call(float x_, float y_, float z_)
{
    x = x_;
    y = y_;
    z = z_;
}

// v * s around the out-of-line constructor.
//! codegen: the nested expansion is the first the budget drops -> VEHICLE.md#applyshockforces
static inline Vec3 VehScaleCtorCall(const Vec3& v, float s)
{
    return VehVec3Call(s * v.x, s * v.y, s * v.z);
}
// VehVec3Equal written out.
//! codegen: expanded, for the first use in ApplyShockForces -> VEHICLE.md#applyshockforces
static inline int VehVec3EqualInline(const Vec3* a, const Vec3* b)
{
    if (a->x == b->x && a->y == b->y && a->z == b->z)
        return 1;
    return 0;
}
// The projection of v on `onto` (zero when `onto` is zero), with the dot products and the
// scale called out of line.
//! codegen: the calls made out of line -> VEHICLE.md#applyshockforces
static inline Vec3 VehProjectTail(const Vec3& v, const Vec3& onto)
{
    if (VehVec3Equal(&onto, &kVec3Zero))
        return kVec3Zero;
    Vec3 r;
    return *Vec3ScaleCall(&r, &onto, Vec3DotCall(&v, &onto) / Vec3DotCall(&onto, &onto));
}
//! codegen: expands the equality, for the first projection -> VEHICLE.md#applyshockforces
static inline Vec3 VehProjectFirst(const Vec3& v, const Vec3& onto)
{
    if (VehVec3EqualInline(&onto, &kVec3Zero))
        return kVec3Zero;
    Vec3 r;
    return *Vec3ScaleCall(&r, &onto, Vec3DotCall(&v, &onto) / Vec3DotCall(&onto, &onto));
}

// The three Shock members ApplyShockForces reads.
//! codegen: a plain struct, not the shock classes, for the inline budget -> VEHICLE.md#applyshockforces
struct ShockForceView {
    char pad_0x00[0x58];
    Vec3 spring;          // Shock::spring
    char pad_0x64[0x10];
    Vec3 displacement;    // Shock::displacement
    char pad_0x80[0x14];
    float impulseScale;   // Shock::impulseScale
};

// Folds each wheel's shock forces into the accumulators. For a wheel with an engaged
// shock (the inline one, else the rotating one) and no point contact, the spring force
// projected on the ground normal, scaled by leanCos, becomes scratchVector; a pending
// displacement impulse (impulseScale * displacement, projected on the Y axis and scaled
// the same way) is added to *force and consumed. Then scratchVector is added to the
// wheel's applied share and to *force, and its moment about relativePosition (in body
// space, x only) to *localTorque.
//! codegen: the impulse added through a reference -> VEHICLE.md#applyshockforces
void Vehicle::ApplyShockForces(Vec3* force, Vec3* localTorque)
{
    for (int i = 0; i < wheelCount; i++) {
        VehicleWheel* wheel = wheelList[i];
        if (!wheel->shockEngaged || wheel->pointInContact)
            continue;
        if (wheel->inlineShock) {
            Vec3 springForce = VehProjectFirst(((ShockForceView*)wheel->inlineShock)->spring,
                                               wheel->groundNormal);
            scratchVector = springForce * leanCos;
            if (((ShockForceView*)wheel->inlineShock)->impulseScale != 0.0f) {
                Vec3 shockImpulse = ((ShockForceView*)wheel->inlineShock)->impulseScale
                         * ((ShockForceView*)wheel->inlineShock)->displacement;
                Vec3 verticalImpulse = VehProjectTail(shockImpulse, kVec3YAxis);
                scratchVector2 = VehScaleCtorCall(verticalImpulse, leanCos);
                *force += scratchVector2;
                ((ShockForceView*)wheel->inlineShock)->impulseScale = 0.0f;
            }
        } else if (wheel->rotatingShock) {
            Vec3 springForce = VehProjectTail(((ShockForceView*)wheel->rotatingShock)->spring,
                                              wheel->groundNormal);
            scratchVector = VehScaleCtorCall(springForce, leanCos);
            if (((ShockForceView*)wheel->rotatingShock)->impulseScale != 0.0f) {
                Vec3 shockImpulse = VehScaleCtorCall(((ShockForceView*)wheel->rotatingShock)->displacement,
                                          ((ShockForceView*)wheel->rotatingShock)->impulseScale);
                Vec3 verticalImpulse = VehProjectTail(shockImpulse, kVec3YAxis);
                Vec3& impulse = scratchVector2;
                impulse = VehScaleCtorCall(verticalImpulse, leanCos);
                *force += impulse;
                ((ShockForceView*)wheel->rotatingShock)->impulseScale = 0.0f;
            }
        }
        wheel->appliedShare += scratchVector;
        *force += scratchVector;
        scratchVector2 = CrossProductCall(wheel->relativePosition, scratchVector);
        scratchVector = modelNode->WorldToLocalDirection(scratchVector2);
        scratchVector.y = 0.0f;
        scratchVector.z = 0.0f;
        *localTorque += scratchVector;
    }
}

// Updates the contact patch and the shock of every wheel in contact; a wheel off the
// ground has its shock's previous length reset.
void Vehicle::UpdateWheelsInContact()
{
    int i = 0;
    wheelPointInContact = 0;
    for (; i < wheelCount; i++) {
        VehicleWheel* wheel = wheelList[i];
        if (wheel->inContact) {
            ((Tire*)wheel)->UpdateContactPatch((const CollisionVec3*)&centerOfMass,
                                               *(const CollisionVec3*)&worldAngularVelocity,
                                               *(const CollisionVec3*)&velocity, linearSpeed,
                                               &forwardSpeed, &movingForward);
            wheel->UpdateShock(lastStepTime, (unsigned char)pointsTouching, crashState, linearSpeed, &velocity, &savedForward);
            if (wheel->pointInContact)
                wheelPointInContact = 1;
        } else if (wheel->inlineShock) {
            InlineShock* shock = wheel->inlineShock;
            shock->prevLength = shock->clearedLength;
        } else {
            RotatingShock* shock = wheel->rotatingShock;
            if (shock)
                shock->prevLength = shock->clearedLength;
        }
    }
}

// The drive torque arm x force, which AccumulateWheelContacts adds per driving wheel.
Vec3 Vehicle::ComputeDriveTorque(const Vec3* arm, const Vec3* force)
{
    Vec3 r;
    const Vec3& p = *force; const Vec3& q = *arm;
    r.x = p.z * q.y - p.y * q.z;
    r.y = p.x * q.z - p.z * q.x;
    r.z = p.y * q.x - p.x * q.y;
    return r;
}

void Vehicle::UpdateWheelDriveForces()
{
    for (int i = 0; i < wheelCount; i++) {
        VehicleWheel* wheel = wheelList[i];
        if (wheel->inContact) {
            if (wheel->engine) {
                float speed = linearSpeed;
                float scale = driveForceScale;
                wheel->engine->DriveForce(
                    speed, reinterpret_cast<const Vector3*>(&wheel->rollDirection), scale, backingUp, 100.0f,
                    reinterpret_cast<Vector3*>(&wheel->driveForce), &wheel->driveMagnitude);
            }
            wheel->UpdateDriveShare(this);
        }
    }
}

// Folds each in-contact wheel's contact vectors into the two accumulators.
void Vehicle::AccumulateWheelContacts(Vec3* force, Vec3* localTorque, float torqueScale)
{
    if (!airborne) {
        for (int i = 0; i < wheelCount; i++) {
            VehicleWheel* wheel = wheelList[i];
            if (wheel->inContact) {
                if (wheel->contactState == 2) {
                    localTorque->x = torqueScale * localTorque->x;
                    localTorque->y = torqueScale * localTorque->y;
                    localTorque->z = torqueScale * localTorque->z;
                    wheel->contactState = 0;
                }
                if (wheel->engine) {
                    *force += wheel->driveForce;
                    scratchVector2 = ComputeDriveTorque(&wheel->relativePosition, &wheel->driveForce);
                    scratchVector = modelNode->WorldToLocalDirection(scratchVector2);
                    *localTorque += scratchVector;
                }
            }
        }
    }
}

void Vehicle::ClampSubStepsOnCrash(int* steps, float frame)
{
    if (CheckCrash()) {
        *steps = 1;
        stepRemainder = 0.0f;
        return;
    }
    if (*steps == 1 && stepRemainder <= 0.0001f)
        SelectRiderPose(frame);
}

// The impact, slide and scrape effects of the wheels and contacts.

// Commit an impact to a sink: latch the current vector into the previous one, mark it dirty.
static inline void VehCommitImpact(VehicleImpactEvent* ev, VehicleImpactSink** sink)
{
    if (ev->resetTrail)
        (*sink)->previousVector = (*sink)->currentVector;
    (*sink)->updatePending = 1;
    ev->resetTrail = 0;
}

// Posts a one-shot impact for the first wheel (driven wheels first, then any) or contact
// whose surface material is flagged in the material table and which has not posted one.
//! codegen: the scans are guarded do-while loops -> VEHICLE.md#updatecontacteffect
void Vehicle::UpdateContactEffect(SoultreeAttachment* attachment)
{
    VehicleImpactEvent* ev = (VehicleImpactEvent*)attachment;
    int i = 0;
    if (wheelCount > 0) do {
        VehicleWheel* wheel = wheelList[i];
        if (wheel->engine && wheel->inContact && !wheel->impactPosted &&
            (!track || ((VehicleMaterialSet*)track)->environment[0x400 + wheel->surfaceMaterial])) {
            wheel->impactPosted = 1;
            float intensity = wheel->driveShareComplement * 20.0f;
            ev->impactSink->SetPosition(wheel->groundPoint, (intensity > 1.0f) ? intensity : 1.0f);
            VehCommitImpact(ev, &ev->impactSink);
            return;
        }
    } while (++i < wheelCount);
    i = 0;
    if (wheelCount > 0) do {
        VehicleWheel* wheel = wheelList[i];
        if (wheel->inContact && !wheel->impactPosted &&
            (!track || ((VehicleMaterialSet*)track)->environment[0x400 + wheel->surfaceMaterial])) {
            wheel->impactPosted = 1;
            ev->impactSink->SetPosition(wheel->groundPoint, 0.0f);
            VehCommitImpact(ev, &ev->impactSink);
            return;
        }
    } while (++i < wheelCount);
    i = 0;
    if (collisionPointCount > 0) do {
        VehicleContact* contact = ((VehicleContact**)collisionPoints)[i];
        if (contact->contactActive && !contact->impactPosted &&
            (!track || ((VehicleMaterialSet*)track)->environment[0x400 + contact->surfaceMaterial])) {
            contact->impactPosted = 1;
            ev->impactSink->SetPosition(contact->impactPosition, 0.0f);
            VehCommitImpact(ev, &ev->impactSink);
            return;
        }
    } while (++i < collisionPointCount);
}

// The slide effect, posted like the impact; a driven wheel also posts a clamped scrape
// vector (from its tangent frame, scaled by driveDistance / dt) into the sink's
// scrapeVector.
//! codegen: the scans are guarded do-while loops -> VEHICLE.md#updatecontacteffect
void Vehicle::UpdateSlideEffect(SoultreeAttachment* attachment)
{
    VehicleImpactEvent* ev = (VehicleImpactEvent*)attachment;
    int i = 0;
    if (wheelCount > 0) do {
        VehicleWheel* wheel = wheelList[i];
        if (wheel->engine && wheel->inContact && !wheel->slidePosted &&
            (!track || ((VehicleMaterialSet*)track)->environment[0x408 + wheel->surfaceMaterial])) {
            if (!(wheel->driveShare < 0.95f))
                return;
            wheel->slidePosted = 1;
            ev->slideSink->SetPosition(wheel->groundPoint);
            VehCommitImpact(ev, &ev->slideSink);
            scratchVector2.x = (turnAngle >= 0.0f ? -1.0f : 1.0f) * wheel->tangentSin;
            scratchVector2.y = 0.0f;
            scratchVector2.z = -wheel->tangentCos;
            scratchVector = modelNode->LocalToWorldDirection(scratchVector2);
            scratchVector.y = wheel->driveShareComplement * 3.0f;
            scratchVector *= wheel->driveDistance * invStepTime;
            scratchVector.x = VehMinF(scratchVector.x, 15.0f);
            scratchVector.y = VehMinF(scratchVector.y, 18.0f);
            scratchVector.z = VehMinF(scratchVector.z, 15.0f);
            ev->slideSink->scrapeVector = scratchVector;
            return;
        }
    } while (++i < wheelCount);
    i = 0;
    if (wheelCount > 0) do {
        VehicleWheel* wheel = wheelList[i];
        if (wheel->inContact && !wheel->slidePosted &&
            (!track || ((VehicleMaterialSet*)track)->environment[0x408 + wheel->surfaceMaterial])) {
            wheel->slidePosted = 1;
            if (wheel->tangentSin > 0.2f) {
                VehCommitImpact(ev, &ev->slideSink);
            }
            return;
        }
    } while (++i < wheelCount);
}

// The scrape effect: as the slide effect, without the material gate and into the scrape
// sink.
//! codegen: the scans are for loops -> VEHICLE.md#updatecontacteffect
void Vehicle::UpdateScrapeEffect(SoultreeAttachment* attachment)
{
    VehicleImpactEvent* ev = (VehicleImpactEvent*)attachment;
    int i;
    for (i = 0; i < wheelCount; i++) {
        VehicleWheel* wheel = wheelList[i];
        if (wheel->engine && wheel->inContact && !wheel->scrapePosted) {
            if (!(wheel->driveShare < 0.95f))
                return;
            wheel->scrapePosted = 1;
            ev->scrapeSink->SetPosition(wheel->groundPoint);
            VehCommitImpact(ev, &ev->scrapeSink);
            scratchVector2.x = (turnAngle >= 0.0f ? -1.0f : 1.0f) * wheel->tangentSin;
            scratchVector2.y = 0.0f;
            scratchVector2.z = -wheel->tangentCos;
            scratchVector = modelNode->LocalToWorldDirection(scratchVector2);
            scratchVector.y = wheel->driveShareComplement * 3.0f;
            scratchVector *= wheel->driveDistance * invStepTime;
            scratchVector.x = VehMinF(scratchVector.x, 15.0f);
            scratchVector.y = VehMinF(scratchVector.y, 18.0f);
            scratchVector.z = VehMinF(scratchVector.z, 15.0f);
            ev->scrapeSink->scrapeVector = scratchVector;
            return;
        }
    }
    for (i = 0; i < wheelCount; i++) {
        VehicleWheel* wheel = wheelList[i];
        if (wheel->inContact && !wheel->scrapePosted) {
            wheel->scrapePosted = 1;
            if (wheel->tangentSin > 0.2f) {
                VehCommitImpact(ev, &ev->scrapeSink);
            }
            return;
        }
    }
}

void Vehicle::UpdateAttachmentEffects()
{
    SoultreePhysicsCharacter::UpdateAttachmentEffects();
    prevThrottleFraction = engineState->throttleFraction;
}

float Vehicle::GetMaxSteerAngle() { return steerState->maxAngle; }

// steerRate turns the steer angle to -(steerAxis * maxAngle) over the remaining steps (plus
// stepRemainder); zero when the error is tiny or the vehicle is crashed.
void Vehicle::ComputeSteerRate(float steerAxis, float maxAngle, int steps)
{
    if (crashState == 0) {
        steerRate = -(steerAxis * maxAngle) - steerState->angle;
        float absRate = steerRate;
        if (absRate < 0.0f) absRate = -absRate;
        if (absRate < 0.00001f) {
            steerRate = 0.0f;
        } else {
            if (stepRemainder > 0.0001f)
                steerRate = steerRate / ((float)steps * stepTime + stepRemainder);
            else
                steerRate = steerRate / ((float)steps * stepTime);
        }
    } else {
        steerRate = 0.0f;
    }
}

float Vehicle::ComputeSlideAngle(float threshold) { return 0.0f; }

// The bike's launch and air control; a plain vehicle has neither.
//! order: these two are identical-code folds, so their place is unknown -> ORIGINAL_UNITS.md#definition-order
void Vehicle::ApplyLaunchImpulse(float) {}
void Vehicle::ApplyAirControl() {}

// The control a crashed vehicle takes each step, and the force feedback; they
// do nothing unless a vehicle overrides them.
//! order: these two are identical-code folds, so their place is unknown -> ORIGINAL_UNITS.md#definition-order
void Vehicle::ApplyCrashedControl()
{
}

void Vehicle::UpdateForceFeedback()
{
}

int Vehicle::ClassifyGroundContact(float slideAngle)
{
    return anyWheelInContact && crashState == 0;
}

// Re-places the collision object and queries it; a contact backs the position out of it
// (a crash that starts there leaves one sub-step). Then a pending wreck starts.
int Vehicle::ResolveSubstepCollisions(int steps)
{
    collisionObject->UpdatePlacement();
    int wasSet = crashState != 0;
    collisionObject->QueryCollisions();
    if (collisionObject->hasContact) {
        position -= *(const Vec3*)collisionObject->contactRecord;
        modelNode->SetPosition(position);
        collisionObject->UpdatePlacement();
        if (crashState && !wasSet) {
            steps = 1;
            stepRemainder = 0.0f;
        }
    }
    if (wreckPending) {
        StartWreck();
        wreckPending = 0;
    }
    return steps;
}

//! codegen: y, x and z read first, and z*z + (x*x + y*y) -> VEHICLE.md#rotatebyangularvelocity
static inline float VehSqLength(const Vec3& v)
{
    float y = v.y, x = v.x, z = v.z;
    return z * z + (x * x + y * y);
}

static inline float VehMagnitude(const Vec3& v)
{
    float sq = VehSqLength(v);
    if (sq == 0.0f)
        return 0.0f;
    if (sq == 1.0f)
        return 1.0f;
    return 1.0f / FastInvSqrt(sq);
}

// Turns the scene node about rotationPivot by |angularVelocity| * stepTime, around the
// angular velocity's direction (kept in scratchVector), when that angle is finite and at
// least 1e-4.
void Vehicle::RotateByAngularVelocity()
{
    float angle = VehMagnitude(angularVelocity) * stepTime;
    if (_finite(angle) && angle >= 0.0001f) {
        scratchVector = angularVelocity;
        float sq = VehSqLength(scratchVector);
        if (sq == 0.0f) {
            scratchVector = kVec3Zero;
        } else {
            float invLen = FastInvSqrt(sq);
            scratchVector.x *= invLen;
            scratchVector.y *= invLen;
            scratchVector.z *= invLen;
        }
        modelNode->RotateAboutPoint(rotationPivot, scratchVector, angle);
    }
}

// A plain vehicle never reports a crash of its own.
//! order: an identical-code fold, so its place is unknown -> ORIGINAL_UNITS.md#definition-order
int Vehicle::DetectCrash()
{
    return 0;
}

// When the current motion is finished, motionActive is cleared and motionCompleted set;
// then the frame's simulation runs and GameObject's Tick is called directly, skipping the
// physics character's.
int Vehicle::Tick(float dt)
{
    if (CheckMotionComplete()) {
        motionActive = 0;
        motionCompleted = 1;
    }
    SimulateFrame(dt);
    return GameObject::Tick(dt);
}

// Member-wise Vec3 operators for AdvancePosition.
struct VehVecOps : Vec3
{
    Vec3 operator*(float s) const { Vec3 r; r.x = x * s; r.y = y * s; r.z = z * s; return r; }
    Vec3 operator-(const Vec3& o) const { Vec3 r; r.x = x - o.x; r.y = y - o.y; r.z = z - o.z; return r; }
};

// A second-order Adams-Bashforth step: position += dt * (3 * velocity - prevVelocity) / 2.
void Vehicle::AdvancePosition()
{
    Vec3 tripled = ((VehVecOps&)velocity) * 3.0f;
    float dt = stepTime;
    Vec3 weighted = ((VehVecOps&)tripled) - prevVelocity;
    Vec3 stepVelocity = ((VehVecOps&)weighted) * 0.5f;
    Vec3 displacement = ((VehVecOps&)stepVelocity) * dt;
    position.x += displacement.x;
    position.y += displacement.y;
    position.z += displacement.z;
}

// Exponential smoothing: x += (target - x) * a with a = min(dt, tau) / tau, where tau is
// timeConstant, a is blendFactor and x is smoothedValue.
static inline float VehSmooth(VehicleSmoother* s, float target, float dt)
{
    s->blendFactor = VehMinF(dt, s->timeConstant) / s->timeConstant;
    return s->smoothedValue = (target - s->smoothedValue) * s->blendFactor + s->smoothedValue;
}

// One frame of the vehicle. ComputeFrameSteps turns the frame time into fixed sub-steps;
// the controls, the steering rate and the launch impulse are updated once, and the
// contacts are queried ahead when more than one step is due. Each step feeds the brake,
// reverse, clutch and throttle requests to the engine and handles a pending respawn;
// places the wheels, counts the spawn protection down and queries the contacts; spreads
// the weight, finds the ground normal and the wheel drive and answers a contact with an
// impulse; adds the wheel drive, friction and shock forces and integrates; then moves,
// turns and leans the body, resolves the step's collisions and keeps the body axes and the
// velocity for the next step. The attachments' effects and the smoothed forward
// acceleration come last.
//! nonmatching -> VEHICLE.md#simulateframe
void Vehicle::SimulateFrame(float frame)
{
    int steps;
    Vec3 force;       // force accumulator, seeded with weightForce
    Vec3 pivot;
    float speed;
    int respawn;
    int res;

    justReset = 0;
    ComputeFrameSteps(frame, &steps);
    ClearContactEffectFlags();
    prevControlInput = controlInput;
    UpdateControlInput(frame);
    ComputeSteerRate(controlInput.x, GetMaxSteerAngle(), steps);
    ApplyLaunchImpulse(frame);
    pointsTouching = 0;
    respawn = ApplyPendingRespawn(frame);
    if (!respawn && !crashState && steps != 1) {
        VehContactsA(ShouldRefreshContacts(0), &touchingPointCount, collisionPointCount,
                     ((VehicleContact**)collisionPoints), terrain, &centerOfMass, collisionShape,
                     collisionRadius);
        pointsTouching = touchingPointCount > 0;
    }
    justLanded = 0;
    if (steps > 0) do {
        engineState->TickShiftTimer(stepTime);
        Vec3 worldTorque = kVec3Zero;
        Vec3 mergedNormal;  // VehContactsB's merged normal
        if (crashState == 0) {
            if (UpdateWheelRampLevels())
                engineState->driveCut = 1;
        } else if (totalWeight != baseWeight) {
            if (IsAtBaseWeight())
                UpdateMass(0.0f);
        }
        backingUp = IsReverseRequested();
        driveDisengaged = crashState == 0 && (backingUp || IsClutchRequested());
        throttleOn = crashState == 0 && IsThrottleRequested();
        engineState->UpdateThrottle(stepTime, throttleOn, driveDisengaged);
        engineState->AutoShift(throttleOn, linearSpeed);
        if (respawn) {
            Vec3 placedPosition, placedForward, placedUp;
            int keepPlacement = 0;
            FindPlacement(respawn, &placedPosition, &placedForward, &placedUp, &keepPlacement);
            ResetToPlacement(&placedPosition, &placedForward, &bodyUp, &placedUp, keepPlacement, EffectiveLoadWeight());
            steps = 0;
            stepRemainder = 0.0f;
            break;
        }
        prevSpeed = linearSpeed;
        if (prevSpeed < 0.001f || !_finite(prevSpeed)) {
            prevSpeed = 0.0f;
            velocity = kVec3Zero;
            linearSpeed = 0.0f;
        }
        centerNode->GetPositionIn(NULL, &centerOfMass);
        float torqueScale = ApplySteerRate();
        PlaceWheels();
        if (spawnProtectTimer > 0.0f) {
            spawnProtectTimer -= stepTime;
            if (spawnProtectTimer <= 0.0f)
                SetSpawnProtection(0, 0, 0);
        }
        int wheels = wheelsInContact;
        allWheelsInContact = wheels == wheelCount;
        anyWheelInContact = wheels != 0;
        speed = prevSpeed;
        force = weightForce;
        Vec3 savedOut;
        Vec3 basis = *GetPivotAndForwardAxis(&savedOut, &pivot);
        UpdateLeanFromNormal(&basis, 1, NULL);
        res = VehContactsA(crashState || (steps == 1 && ShouldRefreshContacts(0)), &touchingPointCount,
                           collisionPointCount, ((VehicleContact**)collisionPoints), terrain,
                           &centerOfMass, collisionShape, collisionRadius);
        if (res)
            pointsTouching = touchingPointCount > 0;
        UpdateWheelsInContact();
        UpdateLocalCenterOfMass();
        ApplyDrag(&force, &speed);
        DistributeContactForce(&force);
        wheelForwardAlignment = ComputeWheelForwardAlignment();
        int nowAirborne;
        if (!anyWheelInContact && !pointsTouching)
            nowAirborne = 1;
        else
            nowAirborne = 0;
        UpdateAirborneState(nowAirborne);
        airborne = nowAirborne;
        if (airborne)
            landingLatched = 0;
        Vec3 lift;
        if (contactTotal > 0) {
            if (anyWheelInContact) {
                ComputeGroundNormalAndTurn(&lift, NULL);
                UpdateWheelDriveForces();
            } else {
                wheelPointInContact = 0;
                turnAngle = 0.0f;
                turnRate = 0.0f;
            }
            if (pointsTouching) {
                if (!res)
                    UpdateCollisionPointWorldPositions(collisionPointCount,
                        reinterpret_cast<CollisionPoint**>(collisionPoints));
                UpdateContactStates();
            }
        } else {
            wheelPointInContact = 0;
            turnAngle = 0.0f;
            turnRate = 0.0f;
        }
        if (wheelPointInContact || (pointsTouching && (!anyWheelInContact || crashState))) {
            Vec3 scale;
            if (crashState) {
                scale = Vec3(1.0f, 1.0f, 1.0f);
            } else {
                scale = Vec3(0.3f, 0.1f, 0.3f);
            }
            Vec3 mergedVelocity, mergedArm;
            VehContactsB(collisionPointCount, ((VehicleContact**)collisionPoints), &scale,
                         &worldAngularVelocity, &velocity, &centerOfMass, &position, &mergedArm,
                         &mergedNormal, &mergedVelocity);
            float impulse;
            ApplyStaticContactImpulse(&mergedNormal, &mergedVelocity, &mergedArm, &scale, kOwnerGround, 0, &impulse);
            if (prevSpeed * 1.3f < linearSpeed && linearSpeed > 5.0f) {
                float ratio = prevSpeed / linearSpeed;
                velocity *= ratio;
                linearSpeed = prevSpeed;
            }
            if (prevSpeed < 0.001f && linearSpeed < 0.1f) {
                velocity = kVec3Zero;
                angularVelocity.y = 0.0f;
                linearSpeed = 0.0f;
            }
        }
        float turnMagnitude = VehAbsT(turnAngle);
        Vec3 localTorque = kVec3Zero;
        AccumulateContactForces(&force, &localTorque, torqueScale);
        if (anyWheelInContact) {
            ApplyWheelDriveAndFriction(&speed, &worldTorque, &force);
            if (crashState == 0 || !pointsTouching) {
                ApplyShockDamping(&speed);
                ApplyShockForces(&force, &localTorque);
            }
            AccumulateWheelContacts(&force, &localTorque, torqueScale);
        }
        IntegrateMotion(&force, &localTorque, &worldTorque);
        smoothedVerticalAccel = VehSmooth(verticalAccelSmoother, (velocity.y - prevVelocity.y) * invStepTime, stepTime);
        float slideAngle = ComputeSlideAngle(turnMagnitude);
        Vec3 aimOut;
        Vec3 aim = *ComputeRotationPivot(&aimOut, slideAngle);
        int mode = ClassifyGroundContact(slideAngle);
        OnPhysicsStep();
        AdvancePosition();
        UpdateWheelRolls();
        modelNode->SetPosition(position);
        RotateByAngularVelocity();
        if (crashState) {
            ApplyCrashedControl();
        } else {
            if (airborne) {
                ApplyAirControl();
            } else if (mode) {
                if (mode == 1 || mode == 2) {
                    if (turnMagnitude >= 0.0001f || VehAbsT(slideAngle) > 0.0001f) {
                        if (turnMagnitude >= 0.0001f) {
                            tiltAxisLocal = modelNode->WorldToLocalDirection(lift);
                        } else {
                            Vec3 contactNormal;
                            scratchVector = *GetContactGroundNormal(&contactNormal);
                            tiltAxisLocal = modelNode->WorldToLocalDirection(scratchVector);
                        }
                        if (slideAngle != 0.0f && turnMagnitude < 0.003f)
                            modelNode->RotateAboutPoint(aim, tiltAxisLocal, slideAngle);
                        else
                            modelNode->RotateAboutPoint(aim, tiltAxisLocal, slideAngle + turnAngle);
                        angularVelocity.x *= 0.85f;
                        angularVelocity.y *= 0.85f;
                        angularVelocity.z *= 0.85f;
                    }
                }
                if (mode == 1 || mode == 3)
                    ApplyLeanCorrection(&basis, &pivot);
            }
            ClampSubStepsOnCrash(&steps, frame);
        }
        modelNode->GetPosition(&position);
        centerNode->GetPositionIn(NULL, &centerOfMass);
        worldAngularVelocity = modelNode->LocalToWorldDirection(angularVelocity);
        steps = ResolveSubstepCollisions(steps);
        lastStepTime = stepTime;
        steps--;
        if (steps == 0 && stepRemainder > 0.0001f) {
            steps = 1;
            stepTime = stepRemainder;
            invStepTime = 1.0f / stepTime;
            stepRemainder = 0.0f;
        }
        LoadBodyAxes();
        OrientationAnglesFromVectors(bodyForward, bodyUp, &bodyYaw, &bodyPitch, &bodyRoll,
                                     &bodySinRoll, &bodyCosRoll, &bodyCosPitch, &bodySinPitch);
        prevVelocity = velocity;
        prevCrashState = crashState;
        SaveBodyOrientation(steps == 0);
    } while (steps > 0);
    UpdateAttachmentEffects();
    scratchVector = modelNode->WorldToLocalDirection(velocity);
    smoothedForwardAccel = VehSmooth(forwardAccelSmoother, (scratchVector.z - prevLocalForwardVelocity) / frameTime, frameTime);
    prevLocalForwardVelocity = scratchVector.z;
}

void Vehicle::SetSpawnProtection(int protect, float duration, int forced)
{
    spawnProtected = protect;
    spawnProtectTimer = duration;
}

float Vehicle::ApplySteerRate()
{
    steerState->AddAngle(steerRate * stepTime, poseNode);
    return 1.0f;
}

Vec3* Vehicle::GetPivotAndForwardAxis(Vec3* out, Vec3* pos)
{
    *pos = kVec3Zero;
    *out = savedForward;
    return out;
}

int Vehicle::CheckMotionComplete()
{
    return crashState == 0 && motionIndex >= 0 && motionActive;
}

// Clears contactActive on every contact that has an owner node, then the crash state.
void Vehicle::ClearCrashState()
{
    for (int i = 0; i < collisionPointCount; i++) {
        VehicleContact* contact = ((VehicleContact**)collisionPoints)[i];
        if (contact->ownerNode != 0)
            contact->contactActive = 0;
    }
    crashState = 0;
    crashTimer = 0.0f;
    prevCrashState = 0;
}

//! codegen: z*z + (x*x + y*y) through a reference -> VEHICLE.md#computewheelforwardalignment
static inline float VehLenSqZ(const Vec3& v)
{
    return v.z * v.z + (v.x * v.x + v.y * v.y);
}

// The roll directions of the unsteered wheels, summed and normalised when more than one
// contributed (a zero sum stays zero), against savedForward: |sum . savedForward|, or 1.0
// with no such wheel.
float Vehicle::ComputeWheelForwardAlignment()
{
    Vec3 sum = kVec3Zero;
    int count = 0;
    for (int i = 0; i < wheelCount; i++) {
        VehicleWheel* wheel = wheelList[i];
        if (!wheel->ownerRef) {
            sum += wheel->rollDirection;
            count++;
        }
    }
    if (count > 1) {
        float scale = VehLenSqZ(sum);
        if (scale == 0.0f) {
            sum = kVec3Zero;
        } else {
            scale = FastInvSqrt(scale);
            sum.x = sum.x * scale;
            sum.y = sum.y * scale;
            sum.z = sum.z * scale;
        }
    } else if (count == 0) {
        return 1.0f;
    }
    float alignment = sum.z * savedForward.z + (sum.x * savedForward.x + sum.y * savedForward.y);
    if (alignment < 0.0f)
        alignment = -alignment;
    return alignment;
}

void Vehicle::InitControlResponses()
{
    controlResponse[0] = 1.0f;
    controlResponse[1] = 1.0f;
    controlResponse[2] = 1.0f;
    controlResponse[3] = 1.0f;
    controlResponse[4] = 1.0f;
    controlResponse[5] = 1.0f;
}
