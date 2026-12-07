// Vehicle (Vehicle.cpp), reconstructed for the retail MCM2 x86 build (VC6 SP3).
//
// EVIDENCE
//   Confirmed (tier 1): RTTI .?AVVehicle@@, direct base SoultreePhysicsCharacter,
//   vtable_records: primary vtable 0x00558a84 (object offset 0), secondary vtables
//   0x00558a50 (offset 540, Character/D3DIMSoultreeCharacter part) and 0x005589e0
//   (offset 1472, the virtual GameObject base, vbptr at +4), 97 primary slots.
//   Slot numbers below come from analysis/vtables.json; slots 0..42 are inherited
//   from SoultreePhysicsCharacter, slots 43..96 are introduced by Vehicle.
//   Member offsets are decoded from instruction displacements (tier 1 as offsets);
//   member NAMES and TYPES are tier 3 (provisional): field_0xNNN until proven.
//
// BASES: Vehicle derives from the canonical SoultreePhysicsCharacter
//   (hierarchy/SoultreePhysicsCharacter.h), so SoultreePhysicsBaseObject (0x000..0x21c),
//   D3DIMSoultreeCharacter (0x21c..0x42c), SoultreePhysicsCharacter's own fields
//   (0x42c..0x434) and the virtual GameObject base (0x5c0, vtordisp 0x5bc) are real C++
//   bases; hierarchy/LayoutProbe.cpp proves those offsets.  Vehicle's own data is
//   0x434..0x5bc.  Overrides of slots 0..39 use the reconciled SoultreePhysicsBaseObject
//   signatures (see the tier notes there); slots 43..96 are declared here and are the
//   canonical signatures for Bike and KrustyBike.
//   * Vectors use the shared Math3D Vec3.
#ifndef MCM2_PHYSICS_VEHICLE_H
#define MCM2_PHYSICS_VEHICLE_H

#include <stddef.h>
#include "soultree/SoultreePhysicsCharacter.h"
#include "contact/ContactImpulse.h"

#define VEH_CHECK_OFFSET(cls, member, off) \
    typedef char veh_assert_##member##_##off[(offsetof(cls, member) == (off)) ? 1 : -1]

struct VehBlock7 { float f[7]; };   // 28-byte state block (pose/orientation values, provisional)

// This TU's zero vector (0x0068a6e8) is Math3D.h's per-TU kVec3Zero: the `$E` body at
// 0x005278f0 writes it, and methods on both sides of that block read it.
// Legacy address views: 0x005778a8 is zero; 0x005778c8 is Y axis despite its
// provisional name below. Slot 36 now uses the ordinary header-local constants.
extern Vec3 g_VehZeroVec3_005778a8;
extern Vec3 g_VehZeroVec3_005778c8;

// 0x00460b50 FastSqrt / 0x00460c00 FastInvSqrt are declared in math/FastMath.h.

// ---- provisional collaborator types (layout only what the code touches) ----

// The scene node (d3d_field_0x1a0, centerNode, SteeringControl::node) is
// SoultreeObject (../common/SoultreeObject.h).
// Free helpers (cdecl) used by the vehicle code. Retail addresses; names are tier 3.
// 0x005004a0 (slot 4's solver helper) is ContactSolveImpulse, declared in
// ../contact/ContactImpulse.h.
struct VehicleContact;
// 0x0043ad80 / 0x0043aa30 / 0x0043aff0: contact-array helpers used by slot 49 (provisional).
// Parameter names follow SoultreeRefreshContacts / SoultreeMergeContacts (SoulTreePhysics.cpp).
extern int  __cdecl VehContactsA(int enabled, int* activeCount, int count, VehicleContact** contacts,
                                 Terrain* terrain, Vec3* center, int mode, float radius);
extern void __cdecl VehContactsB(int count, VehicleContact** contacts, Vec3* scale, Vec3* angVel,
                                 Vec3* vel, Vec3* center, Vec3* pos, Vec3* outArm,
                                 Vec3* outNormal, Vec3* outVel);
extern void __cdecl VehContactsC(int n, VehicleContact** arr);

// Vehicle+0x468 holds the game's ControlInterface (src/reconstructed/ControlInterface.h):
// BikeRace::CreateRacers passes a ControlInterface* to KrustyBike::Load (0x0048fc80) in this
// argument position, and +0x0c / +0x34 are its activeJoystick and keyboard.  The structs
// below are views of those classes; argument names follow JoystickDevice / KeyboardDevice /
// ControlInterface.
struct VehicleValueSource {          // VehicleInputMap+0x0c: the active JoystickDevice
    virtual void RemoveBindings();
    virtual void DeletingDestructor();  // ~JoystickDevice (0x00489900; PCJoystickDevice 0x004c28b0)
    virtual void IsButtonDown();
    virtual int  GetPovAngle(int index, float* angle);  // GetPovAngle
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
    virtual void ReleaseEffects();   // ReleaseEffects: ~Vehicle (0x00526380) calls slots
    virtual void ResetForceFeedback();   // 15 and 16 (ResetForceFeedback) on it
};
struct VehicleKeyTable {             // VehicleInputMap+0x34: the KeyboardDevice
    virtual void RemoveBindings();
    virtual void DeletingDestructor();  // ~KeyboardDevice (0x00489f00; PCKeyboardDevice 0x004c43e0)
    virtual void CreateDevice();
    virtual void DetectSubtype();
    virtual void IsControlDown();
    virtual int  IsButtonDown(int key, int modifier, int entry);  // IsButtonDown
};
struct VehicleInputMap {             // ControlInterface
    virtual void DeletingDestructor();  // ~ControlInterface (0x0043ce40; PCControlInterface 0x004bf220)
    virtual void CreateDevices();
    virtual int  IsControlDown(int control, int modifier);  // IsControlDown
    virtual int  IsDeviceButtonDown(int control, int kind, int modifier, int device);  // IsDeviceButtonDown
    char pad_0x04[0x8];
    VehicleValueSource* valueSource;  // float query used by slot 77
    char pad_0x10[0x24];
    VehicleKeyTable* keyTable;  // slot 39 asks it to accept the code from slot 68
};

struct VehicleContact {              // elements of Vehicle+0x12c
    char pad_0x00[4];
    int  ownerNode;                    // CollisionPoint::ownerNode (null for unowned points)
    char pad_0x08[0xC];
    Vec3 contactPosition;              // contact position (distance source in slot 7)
    Vec3 impactPosition;              // second contact point (impact position in slot 18)
    char pad_0x2C[0x18];
    Vec3 appliedShare;              // per-contact share of the applied vector
    char pad_0x50[0x50];
    float blendWeight;                // blend weight
    int  contactActive;                 // contact active flag
    int  impactPosted;                 // impact-handled flag (slot 18)
    char pad_0xAC[0x10];
    unsigned char surfaceMaterial;        // surface material id
};
// Object at Vehicle+0x1f0, viewed as the Scene (SceneManager.h): environment points at the
// "Environment" section, whose generateDust/generateDirt bytes are indexed by material id.
struct VehicleMaterialSet {
    char pad_0x00[0xA4];
    char* environment;                        // +0xA4  Scene +0xa4 environment (SceneManager.h SceneEnvironment, byte view): slot 18 tests generateDust (+0x400), slot 19 generateDirt (+0x408) per surface material
};
// Sink at VehicleImpactEvent+0x04 (provisional): fields 0x44/0x50/0x60 are touched by slot 18.
struct VehicleImpactSink {
    char pad_0x00[0x44];
    Vec3 currentVector;  // slots 18-20 commit copies it to previousVector
    Vec3 previousVector;  // latched copy made by VehCommitImpact
    char pad_0x5C[4];
    int updatePending;  // set to 1 by VehCommitImpact
    char pad_0x64[0x10];
    Vec3 scrapeVector;  // slots 19/20 write the clamped scrape vector
    void SetPosition(Vec3 pos, float intensity);   // 0x004b8d90, emitter position setter (src/reconstructed/ParticleEmitters.h)
    void SetPosition(Vec3 pos);                    // 0x004b9dc0, the other emitter class's position setter (ParticleEmitters.h)
};
struct VehicleImpactEvent {          // argument of slots 18..20 (provisional)
    char pad_0x00[4];
    VehicleImpactSink* impactSink;  // slot 18 target
    VehicleImpactSink* slideSink;  // slot 19 target
    VehicleImpactSink* scrapeSink;  // slot 20 target
    char pad_0x10[0x14];
    char resetTrail;                // SoultreeAttachment::resetTrail: VehCommitImpact latches the vector, then clears it
};
// Vehicle+0x480 holds the engine gearbox (EngineGearbox, declared in reconstructed/GearRatios.h;
// VehicleCore.h forward-declares it).
// Exponential smoother objects at Vehicle+0x58c / +0x598 and Bike+0x640 (provisional): f0 is the
// smoothed value.
// 0x14 bytes: LoadVehicle allocates two with `new(__FILE__, 0x19d/0x1a0)` and fills all five
// fields inline (no EH state, so the constructor is inline and calls nothing).
// BikeAI.cpp's file-static smoother at 0x00577ac0 stores the same five fields
// in the same order, with 1 and -1 as the starting minimum and maximum.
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
    // Bike's loader re-arms the two smoothers in place: the value is reset; a given time
    // constant also resets the blend factor (FLT_MAX keeps both; retail stores [+8] only on
    // that branch, 0x00409334).
    void Reset(float tc)
    {
        smoothedValue = 0.0f;
        if (tc != 3.402823466e+38f) {
            timeConstant = tc;
            blendFactor = 1.0f;
        }
    }
    float smoothedValue;  // slot 49 VehSmooth: x += (target-x)*blend
    float timeConstant;                // time constant / cap
    float blendFactor;                // last blend factor
    float minValue;                   // FLT_MAX at construction
    float maxValue;                   // -FLT_MAX at construction
};
struct VehicleContactSet;            // object at SoultreePhysicsCharacter+0x128
// Vehicle+0x47c owns the SteeringControl allocated at 0x00504b60 (0x18 bytes).
// Keep the vehicle-side name as an alias; the five shared call targets and fields
// belong to the canonical declaration in motion/SteeringControl.h.
#include "motion/SteeringControl.h"
typedef SteeringControl VehicleSteerState;
struct VehicleAxisSource {           // object at VehicleAxis+0x00 (provisional)
    char pad_0x00[0xC];
    int kindCode;                  // kind code (2 and 3 are tested by slot 63)
};
struct VehicleAxis {                 // objects at Vehicle+0x4f8/0x4fc/0x500 (provisional)
    VehicleAxisSource* axisSource;  // VehicleAxisSource queried in slot 63
    char pad_0x04[0x20];
    float axisValue;                // axis value (slot 63 reads it)
};
struct VehicleTicker {               // elements of Vehicle+0x554/+0x560: the bike adds its two Shock objects
    virtual void Reset();            // Shock slot 0 (0x004f9ba0); only this slot is called
};
class SoultreeContact;
// Appends a contact to the owner's contact array.  The same function as
// AddExistingCollisionPoint, whose third argument is the float penetration threshold;
// this view passes its bits as an int.
extern void __cdecl VehAddContact(int capacity, SoultreeContact** arr, int threshold, int* count,
                                  void* contact);
class Vehicle;
// The wheel's suspension (VehicleWheel+0x2b0 / +0x2ac): an InlineShock or a RotatingShock,
// declared in src/reconstructed/Suspension.h.  PlaceWheels retracts it by a fraction of the last
// step and clears its forces while the wheel is in contact.
struct VehicleWheel;
class InlineShock;
class RotatingShock;
// VehicleWheel+0x2a8 is Tire.h's engine, the EngineGearbox (GearRatios.h) Bike's loader passes for
// driven wheels.  Vehicle::AddWheel still takes it as the opaque VehicleWheelAux* declared in
// VehicleCore.h: dropping that forward declaration costs BikeRace::CreateRacers 6 bytes (the
// declaration-count window).
class EngineGearbox;
// The wheel's collision point (VehicleWheel+0xb8, the CollisionPoint base of Tire): only its
// virtual slot 1 (friction update) is called here, by ApplyWheelDriveAndFriction.  Provisional view.
struct VehicleContactPoint {
    virtual void DeletingDestructor();  // ~Tire through its CollisionPoint vtable (thunk 0x00515730)
    virtual void ComputeFrictionForce();
};
// Elements of Vehicle+0x53c (provisional: only touched offsets are named).
struct VehicleWheel {
    // 0x00512f10 (ret 0x3c; src/krusty2/tire/Tire.h Tire::Tire): wheel name, model node,
    // twelve tuning values, the steer state of a steered wheel (else 0) and the track
    // (0x2c0 bytes, `new(__FILE__, 0x6b8)` in Bike's loader).
    VehicleWheel(const char* name, SoultreeObject* root, float rollFriction_, float sideFriction_,
                 int field_0x298_, VehicleSteerState* steer, float slipThreshold_,
                 float rollFrictionScale_, float sideFrictionScale_, float driveStrength_,
                 float driveTorqueScale_, float levelRiseRate_, float levelFallRate_, float blendWeight_,
                 Scene* track);
    char pad_0x00[0xB8];
    VehicleContactPoint contactPoint;  // AddWheel registers it in collisionPoints
    char pad_0xBC[0x10];
    Vec3 wheelPosition;              // wheel contact position (slot 7 distance source)
    Vec3 groundPoint;              // (y at +0xdc is read as a height by slot 58)
    Vec3 groundNormal;              // contact normal (averaged by GetAverageGroundNormal)
    Vec3 relativePosition;  // CollisionPoint+0x38 relativePosition (base at +0xb8); crossed with the friction force for the torque
    Vec3 appliedShare;              // per-wheel share of the applied vector
    Vec3 frictionDirection;  // CollisionPoint+0x50 frictionDirection (base at +0xb8)
    Vec3 rotationalVelocity;  // CollisionPoint+0x5c rotationalVelocity (base at +0xb8); UpdateContactPatch writes it, UpdateShock hands it to the shock solve
    Vec3 normalLoadVector;                    // CollisionPoint+0x68 (base at +0xb8); ApplyWheelDriveAndFriction: = groundNormal * normalLoad, zero when appliedShare points away from the ground
    float normalLoad;                         // CollisionPoint+0x74 (named frictionCoefficient in the base); = -(appliedShare . groundNormal) when negative, else 0 (ApplyWheelDriveAndFriction, before the contact point's slot 1)
    Vec3 frictionForce;  // CollisionPoint+0x78 frictionForce (base at +0xb8)
    float frictionMagnitude;                  // CollisionPoint+0x84 frictionMagnitude (base at +0xb8); ApplyWheelDriveAndFriction limits the friction impulse by it
    char pad_0x140[4];
    float contactLoad;  // slot 72 accumulates it over wheels and averages by the contact count
    float tangentSpeed;  // CollisionPoint+0x90 tangentSpeed (base at +0xb8); ApplyWheelDriveAndFriction adds it to spinSpeed for the available load
    float spinSpeed;  // CollisionPoint+0x94 spinSpeed (base at +0xb8)
    float penetration;  // CollisionPoint+0x98 penetration (base at +0xb8); reset to -999
    char pad_0x154[4];
    float loadWeight;               // blend weight
    int pointInContact;  // CollisionPoint+0xa4 inContact (base at +0xb8); Tire's own inContact is +0x260
    int impactPosted;                 // impact-handled flag (slot 18)
    int slidePosted;                 // impact-handled flag (slot 19)
    int scrapePosted;                 // impact-handled flag (slot 20)
    int contactState;  // CollisionPoint+0xb4 contactState (base at +0xb8); AccumulateWheelContacts scales the torque and clears it when it is 2
    char pad_0x170[4];
    unsigned char surfaceMaterial;       // surface material id
    char pad_0x175[0x47];
    SoultreeObject* sceneNode;     // wheel scene node (slot 33 reads its position)
    int ownerRef;  // MovingPart+0x44 ownerRef (Tire ctor arg c; sceneNode +0x1bc is MovingPart+0x40)
    char pad_0x1C4[0x18];
    float levelRiseRate;               // +0x29c ramp-up rate (UpdateWheelRampLevels)
    float levelFallRate;               // +0x29c ramp-down rate
    char pad_0x1E4[4];
    Vec3 slipVector;                 // Tire.h slipVector (UpdateContactPatch)
    char pad_0x1F4[0xC];
    Vec3 wheelCenter;                 // Tire.h wheelCenter: world position of the wheel node (slot 33, UpdateSuspensionProbe)
    char pad_0x20C[0x1C];
    float bodyPositionY;  // y of Tire.h bodyPosition (+0x224, UpdateSuspensionProbe's position argument); SettleBodyToWheels measures the body height from it
    char pad_0x22C[4];
    Vec3 rollDirection;              // Tire.h: normalise(cross(normal, side))
    Vec3 sideAxis;                   // Tire.h: wheel axle direction
    Vec3 driveForce;                          // DriveForce's force output (slot 86); AccumulateWheelContacts adds it and its moment; ResetWheelContacts clears it
    Vec3 field_0x254;
    int inContact;  // selects wheels touching the ground (slots 7, 54, 72, 75-86); count equals Vehicle::wheelsInContact
    int reportContactOutputs;  // (Tire.h name) PlaceWheels sets it on the first in-contact wheel without ownerRef (else on wheel 0)
    int shockEngaged;                         // Tire 0x00513c70 sets it after a shock solve; ApplyShockDamping damps and ApplyShockForces applies the spring only while set
    int shockExtending;                       // Tire 0x00513c70 copies the shock's extending flag here (Tire.h); ResetWheelContacts clears it
    char pad_0x270[8];
    int rollAngle;  // Tire.h rollAngle (float there; only cleared here)
    int slipSpeed;  // Tire.h slipSpeed (float there; only cleared here)
    float driveMagnitude;          // DriveForce's magnitude output (slot 86; Tire.h driveMagnitude)
    float surfaceScaleB;           // Tire.h surfaceScaleB
    float tangentSin;              // Tire.h: sqrt(1 - tangentCos^2); slots 19/20 scale the slide vector by it
    float tangentCos;              // Tire.h: |tangent . rollDirection| clamped to 1
    float driveDistance;                      // Tire 0x005143d0: driveShareComplement * drive magnitude * dt * scale; slots 19/20 turn it into a speed with invStepTime
    float restLoadWeight;                     // Tire ctor argument a14; Bike's loader stores the static weight split (rear = share / wheelBase, front = 1 - rear); loadWeight is reset to it
    char pad_0x298[0x4];
    float rampLevel;               // 0 selects a flag passed to slot 77 (slot 83)
    float driveStrength;           // Tire.h ctor arg a10, read by 0x00514170; ApplyWheelDriveAndFriction counts the in-contact wheels where it is nonzero
    float leanCos;                 // Tire.h leanCos
    EngineGearbox* engine;         // Tire.h engine; set only on driven wheels
    RotatingShock* rotatingShock;  // Tire.h rotatingShock; used when inlineShock is null
    InlineShock* inlineShock;      // Tire.h inlineShock; AddWheel stores it, the shock passes are tried on it first
    char pad_0x2B4[0x4];
    float driveShare;  // UpdateDriveShare (0x00513f90) stores the drive share here (fst [esi+0x2b8]; 1.0 on the other path)
    float driveShareComplement;  // UpdateDriveShare (0x00513f90) stores 1 - driveShare here (0 on the other path)
    // UpdateContactPatch 0x005135f0 and UpdateSuspensionProbe 0x00514550 are called on the
    // real Tire (Vehicle.cpp casts the wheel); the members below are link aliases of the
    // strict-exact Tire members at the same addresses (config/game_build.json).
    void UpdateRoll(float dt, float distanceScale, int locked, int driven, int crashState, float driveScale);
    void UpdateShock(float bias, int flag, int crashState, float speed, Vec3* velocity, Vec3* anchor);   // 0x00513c70 (Tire.h UpdateShock, tier 3 name; sets shockEngaged/shockExtending)
    void UpdateDriveShare(Vehicle* owner);       // 0x00513f90, Tire.h: drive share +0x2b8 from the vehicle speed
    void UpdateAttachment();                    // 0x00515660, called per wheel by Bike slot 41 (0x0040cbd0)
    // 0x00514170 (ret 0x1c): per-wheel drive/brake step called by ApplyWheelDriveAndFriction with the
    // reciprocal of the driven-wheel count, the body's step time, direction flag and mass.
    void ApplyDrive(float share, float stepTime, int movingForward, float bodyMass,
                         float* speed, Vec3* torque, Vec3* force);
};

#include "VehicleCore.h"

// ---- helpers shared by Vehicle.cpp and the out-of-bracket Vehicle inlines (samples) ----

// Cross product as a member of a Vec3 view: VC6 honours source multiplicand order here
// (free-function form canonicalises it).
struct VehV3 : Vec3
{
    Vec3 Cross(const Vec3& b) const
    {
        Vec3 r;
        r.x = y * b.z - z * b.y;
        r.y = z * b.x - x * b.z;
        r.z = x * b.y - b.x * y;
        return r;
    }
    // The plain formula with each first product parenthesised: the parentheses put each
    // fsubp between the load and the store of the previous component's copy, as retail does
    // in the slot 34/35 inlines (docs/VC6_OPERAND_ORDER.md section 3).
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
