// Vehicle.h
//
// The types the vehicle's code uses beside the class (VehicleCore.h): views of the input
// map and its devices, of the contacts, wheels and effect emitters it touches, the smoother
// and the vector helpers.
#ifndef MCM2_PHYSICS_VEHICLE_H
#define MCM2_PHYSICS_VEHICLE_H

#include <stddef.h>
#include "SoultreePhysicsCharacter.h"
#include "ContactImpulse.h"

#define VEH_CHECK_OFFSET(cls, member, off) \
    typedef char veh_assert_##member##_##off[(offsetof(cls, member) == (off)) ? 1 : -1]

struct VehBlock7 { float f[7]; };   // seven floats; nothing uses them

// Two vectors nothing reads: the first is zero, the second the Y axis.
extern Vec3 g_VehZeroVec3_005778a8;
extern Vec3 g_VehZeroVec3_005778c8;

// Views of the vehicle's collaborators: each declares only what the vehicle's code
// touches.

struct VehicleContact;
// The contact-array helpers SoultreeRefreshContacts and SoultreeMergeContacts, as
// SimulateFrame calls them. Nothing calls VehContactsC.
extern int  __cdecl VehContactsA(int enabled, int* activeCount, int count, VehicleContact** contacts,
                                 Terrain* terrain, Vec3* center, int mode, float radius);
extern void __cdecl VehContactsB(int count, VehicleContact** contacts, Vec3* scale, Vec3* angVel,
                                 Vec3* vel, Vec3* center, Vec3* pos, Vec3* outArm,
                                 Vec3* outNormal, Vec3* outVel);
extern void __cdecl VehContactsC(int n, VehicleContact** arr);

// Views of the game's ControlInterface (ControlInterface.h), its active joystick and its
// keyboard, as the vehicle calls them.
struct VehicleValueSource {          // the active JoystickDevice
    virtual void RemoveBindings();
    virtual void DeletingDestructor();  // ~JoystickDevice
    virtual void IsButtonDown();
    virtual int  GetPovAngle(int index, float* angle);
    virtual void GetPovDirection();
    virtual void SetAutoCenter();
    virtual void CreateConstantForce();
    virtual void SetConstantForce();
    virtual void SetDirection();
    virtual void CreateEnvelopedForce();
    virtual void CreateSquareWave();
    virtual void StopEffect();
    virtual void StartEffect();
    virtual void IsEffectPlaying();
    virtual void EnumEffects();
    virtual void ReleaseEffects();
    virtual void ResetForceFeedback();
};
struct VehicleKeyTable {             // the KeyboardDevice
    virtual void RemoveBindings();
    virtual void DeletingDestructor();  // ~KeyboardDevice
    virtual void CreateDevice();
    virtual void DetectSubtype();
    virtual void IsControlDown();
    virtual int  IsButtonDown(int key, int modifier, int entry);
};
struct VehicleInputMap {             // ControlInterface
    virtual void DeletingDestructor();  // ~ControlInterface
    virtual void CreateDevices();
    virtual int  IsControlDown(int control, int modifier);
    virtual int  IsDeviceButtonDown(int control, int kind, int modifier, int device);
    char pad_0x04[0x8];
    VehicleValueSource* valueSource;  // the active joystick
    char pad_0x10[0x24];
    VehicleKeyTable* keyTable;  // the keyboard, where ApplyPendingRespawn tests the respawn key
};

struct VehicleContact {              // an element of the physics character's collisionPoints
    char pad_0x00[4];
    int  ownerNode;                    // CollisionPoint::ownerNode (null for unowned points)
    char pad_0x08[0xC];
    Vec3 contactPosition;              // DistributeContactForce weighs the contact by its distance
    Vec3 impactPosition;              // where UpdateContactEffect posts the impact
    char pad_0x2C[0x18];
    Vec3 appliedShare;              // per-contact share of the applied vector
    char pad_0x50[0x50];
    float blendWeight;                // its weight in DistributeContactForce's split
    int  contactActive;                 // contact active flag
    int  impactPosted;                 // UpdateContactEffect has posted its impact
    char pad_0xAC[0x10];
    unsigned char surfaceMaterial;        // surface material id
};
// The track's Scene (SceneManager.h) as the effects read it: environment points at the
// "Environment" section, whose generateDust and generateDirt bytes are indexed by material.
struct VehicleMaterialSet {
    char pad_0x00[0xA4];
    char* environment;                        // SceneEnvironment as bytes: UpdateContactEffect tests generateDust, UpdateSlideEffect generateDirt
};
// A particle emitter (ParticleEmitters.h) as the effects post an impact to it.
struct VehicleImpactSink {
    char pad_0x00[0x44];
    Vec3 currentVector;  // VehCommitImpact copies it to previousVector
    Vec3 previousVector;  // the copy VehCommitImpact latches
    char pad_0x5C[4];
    int updatePending;  // set to 1 by VehCommitImpact
    char pad_0x64[0x10];
    Vec3 scrapeVector;  // the slide and scrape effects write the clamped scrape vector
    void SetPosition(Vec3 pos, float intensity);   // DustParticleEmitter's position setter
    void SetPosition(Vec3 pos);                    // SparkParticleEmitter's
};
struct VehicleImpactEvent {          // the attachment the impact, slide and scrape effects receive
    char pad_0x00[4];
    VehicleImpactSink* impactSink;  // UpdateContactEffect's emitter
    VehicleImpactSink* slideSink;  // UpdateSlideEffect's
    VehicleImpactSink* scrapeSink;  // UpdateScrapeEffect's
    char pad_0x10[0x14];
    char resetTrail;                // SoultreeAttachment::resetTrail: VehCommitImpact latches the vector, then clears it
};
// An exponential smoother, stepped by VehSmooth: the vehicle's two acceleration smoothers,
// Bike's steering one and a file-static one in BikeAI.cpp.
struct VehicleSmoother {
    VehicleSmoother(float tc, float value = 0.0f, float minStart = 3.402823466e+38f,
                    float maxStart = -3.402823466e+38f)
    {
        smoothedValue = value;
        timeConstant = tc;
        minValue = minStart;
        maxValue = maxStart;
        blendFactor = 1.0f;
    }
    // Bike's loader re-arms the two smoothers in place: the value is reset, and a time
    // constant other than FLT_MAX also sets the blend factor back to 1.
    void Reset(float tc)
    {
        smoothedValue = 0.0f;
        if (tc != 3.402823466e+38f) {
            timeConstant = tc;
            blendFactor = 1.0f;
        }
    }
    float smoothedValue;  // VehSmooth moves it by (target - value) * blendFactor
    float timeConstant;                // VehSmooth caps dt at it
    float blendFactor;                // last blend factor
    float minValue;                   // FLT_MAX at construction
    float maxValue;                   // -FLT_MAX at construction
};
struct VehicleContactSet;            // the collision object's contact, as ApplyCollisionEvent reads it
// The vehicle's name for its steering control.
#include "SteeringControl.h"
typedef SteeringControl VehicleSteerState;
struct VehicleAxisSource {           // the InputDevice behind a control axis
    char pad_0x00[0xC];
    int kindCode;                  // ReadControlAxes cubes the steering for kinds 2 and 3
};
struct VehicleAxis {                 // a control axis: the steering, lean or throttle
    VehicleAxisSource* axisSource;  // its device
    char pad_0x04[0x20];
    float axisValue;                // the axis position, read by ReadControlAxes
};
struct VehicleTicker {               // a ticker; the bike adds its two shocks
    virtual void Reset();            // Shock's Reset, the one method RunTickers calls
};
class SoultreeContact;
// Appends a contact to the owner's contact array.  The same function as
// AddExistingCollisionPoint, whose third argument is the float penetration threshold;
// this view passes its bits as an int.
extern void __cdecl VehAddContact(int capacity, SoultreeContact** arr, int threshold, int* count,
                                  void* contact);
class Vehicle;
// The wheel's suspension, an InlineShock or a RotatingShock (Suspension.h). PlaceWheels
// retracts it by a fraction of the last step and clears its forces while the wheel is in
// contact.
struct VehicleWheel;
class InlineShock;
class RotatingShock;
// A driven wheel's engine (GearRatios.h), which Bike's loader passes to AddWheel.
class EngineGearbox;
// The wheel's collision point, Tire's CollisionPoint base. ApplyWheelDriveAndFriction calls
// its friction update.
struct VehicleContactPoint {
    virtual void DeletingDestructor();  // ~Tire, through the CollisionPoint table
    virtual void ComputeFrictionForce();
};
// A wheel: the Tire (Tire.h) as the vehicle's code reads it, with only the members it
// touches.
struct VehicleWheel {
    // Tire's constructor: the wheel's name, the model node, eleven tuning values, the steer
    // state of a steered wheel (else 0) and the track.
    VehicleWheel(const char* name, SoultreeObject* root, float rollFriction_, float sideFriction_,
                 int field_0x298_, VehicleSteerState* steer, float slipThreshold_,
                 float rollFrictionScale_, float sideFrictionScale_, float driveStrength_,
                 float driveTorqueScale_, float levelRiseRate_, float levelFallRate_, float blendWeight_,
                 Scene* track);
    char pad_0x00[0xB8];
    VehicleContactPoint contactPoint;  // AddWheel registers it in collisionPoints
    char pad_0xBC[0x10];
    Vec3 wheelPosition;              // contact position; DistributeContactForce weighs the wheel by its distance
    Vec3 groundPoint;              // SettleBodyToWheels reads its y as a height
    Vec3 groundNormal;              // contact normal (averaged by GetAverageGroundNormal)
    Vec3 relativePosition;  // CollisionPoint::relativePosition; crossed with the friction force for the torque
    Vec3 appliedShare;              // per-wheel share of the applied vector
    Vec3 frictionDirection;  // CollisionPoint::frictionDirection
    Vec3 rotationalVelocity;  // CollisionPoint::rotationalVelocity; UpdateContactPatch writes it, UpdateShock hands it to the shock solve
    Vec3 normalLoadVector;                    // groundNormal * normalLoad; zero when appliedShare points away from the ground
    float normalLoad;                         // CollisionPoint::frictionCoefficient: -(appliedShare . groundNormal), at least 0, set before the friction update
    Vec3 frictionForce;  // CollisionPoint::frictionForce
    float frictionMagnitude;                  // CollisionPoint::frictionMagnitude; ApplyWheelDriveAndFriction limits the friction impulse by it
    char pad_0x140[4];
    float contactLoad;  // ComputeGroundNormalAndTurn averages it over the wheels in contact
    float tangentSpeed;  // CollisionPoint::tangentSpeed; ApplyWheelDriveAndFriction adds it to spinSpeed for the friction's budget
    float spinSpeed;  // CollisionPoint::spinSpeed
    float penetration;  // CollisionPoint::penetration; ResetWheelContacts sets -999
    char pad_0x154[4];
    float loadWeight;               // its weight in DistributeContactForce's split
    int pointInContact;  // CollisionPoint::inContact; the wheel's own is inContact
    int impactPosted;                 // UpdateContactEffect has posted its impact
    int slidePosted;                 // UpdateSlideEffect has posted its slide
    int scrapePosted;                 // UpdateScrapeEffect has posted its scrape
    int contactState;  // CollisionPoint::contactState; at 2 AccumulateWheelContacts scales the torque and clears it
    char pad_0x170[4];
    unsigned char surfaceMaterial;       // surface material id
    char pad_0x175[0x47];
    SoultreeObject* sceneNode;     // the wheel's scene node; ResetToPlacement reads its position
    int ownerRef;  // MovingPart::ownerRef: the steer state of a steered wheel, else 0
    char pad_0x1C4[0x18];
    float levelRiseRate;               // how fast UpdateWheelRampLevels raises rampLevel
    float levelFallRate;               // and how fast it lowers it
    char pad_0x1E4[4];
    Vec3 slipVector;                 // Tire::slipVector (UpdateContactPatch)
    char pad_0x1F4[0xC];
    Vec3 wheelCenter;                 // Tire::wheelCenter: the wheel node's world position
    char pad_0x20C[0x1C];
    float bodyPositionY;  // y of Tire::bodyPosition, UpdateSuspensionProbe's position argument; SettleBodyToWheels measures the body height from it
    char pad_0x22C[4];
    Vec3 rollDirection;              // normal x side, normalised, as Tire computes it
    Vec3 sideAxis;                   // the axle's direction
    Vec3 driveForce;                          // DriveForce's force output; AccumulateWheelContacts adds it and its moment
    Vec3 field_0x254;
    int inContact;  // the wheel touches the ground; wheelsInContact counts these
    int reportContactOutputs;  // PlaceWheels sets it on the first wheel in contact without an ownerRef, else on wheel 0
    int shockEngaged;                         // UpdateShock sets it after a shock solve; ApplyShockDamping and ApplyShockForces act only while it is set
    int shockExtending;                       // UpdateShock copies the shock's extending flag here; ResetWheelContacts clears it
    char pad_0x270[8];
    int rollAngle;  // a float in Tire; the vehicle only clears it
    int slipSpeed;  // a float in Tire too; the vehicle only clears it
    float driveMagnitude;          // DriveForce's magnitude output
    float surfaceScaleB;
    float tangentSin;              // the square root of 1 - tangentCos^2; the slide and scrape effects scale their vector by it
    float tangentCos;              // |tangent . rollDirection|, clamped to 1
    float driveDistance;                      // UpdateRoll's driveShareComplement * drive magnitude * dt * scale; the slide and scrape effects turn it into a speed
    float restLoadWeight;                     // the static weight split Bike's loader passes (rear = share / wheelBase, front = 1 - rear); loadWeight is reset to it
    char pad_0x298[0x4];
    float rampLevel;               // the brake level UpdateWheelRampLevels ramps; IsBrakeRequested tells IsPovHatPressed whether it is 0
    float driveStrength;           // ApplyDrive reads it; ApplyWheelDriveAndFriction counts the wheels in contact where it is nonzero
    float leanCos;
    EngineGearbox* engine;         // set only on driven wheels
    RotatingShock* rotatingShock;  // used when inlineShock is null
    InlineShock* inlineShock;      // AddWheel stores it; the shock passes try it first
    char pad_0x2B4[0x4];
    float driveShare;  // UpdateDriveShare's share (1.0 on its other path)
    float driveShareComplement;  // 1 - driveShare (0 on that path)
    // Tire's methods, called on the wheel.
    void UpdateRoll(float dt, float distanceScale, int locked, int driven, int crashState, float driveScale);
    void UpdateShock(float bias, int flag, int crashState, float speed, Vec3* velocity, Vec3* anchor);   // sets shockEngaged and shockExtending
    void UpdateDriveShare(Vehicle* owner);       // driveShare from the vehicle's speed
    void UpdateAttachment();                    // Bike's EndMotion calls it for each wheel
    // The wheel's drive and brake step: ApplyWheelDriveAndFriction passes 1 / the number of
    // driven wheels in contact, the step time, the direction flag and the mass.
    void ApplyDrive(float share, float stepTime, int movingForward, float bodyMass,
                         float* speed, Vec3* torque, Vec3* force);
};

#include "VehicleCore.h"

// A Vec3 with the cross products the vehicle's code uses.
struct VehV3 : Vec3
{
    // *this x b.
    //! codegen: a member, so VC6 keeps the written multiplicand order -> VEHICLE.md#vector-helpers
    Vec3 Cross(const Vec3& b) const
    {
        Vec3 r;
        r.x = y * b.z - z * b.y;
        r.y = z * b.x - x * b.z;
        r.z = x * b.y - b.x * y;
        return r;
    }
    // The same, with each first product parenthesised.
    //! codegen: the parentheses place each fsubp inside the previous component's copy -> VEHICLE.md#vector-helpers
    Vec3 CrossB(const Vec3& b) const
    {
        Vec3 r;
        r.x = (y * b.z) - z * b.y;
        r.y = (z * b.x) - x * b.z;
        r.z = (x * b.y) - y * b.x;
        return r;
    }
};

#endif
