// VehicleCore.h
//
// The vehicle: a physics character on wheels, with an engine, steering, the
// player's controls and the crash and respawn state. Units that only need the
// class include this file; Vehicle.h adds the types the vehicle's own code uses.
#ifndef VEHICLE_CORE_H
#define VEHICLE_CORE_H

#include <stddef.h>
#include "SoultreePhysicsCharacterCore.h"
#define VEH_CHECK_OFFSET(cls, member, off) \
    typedef char veh_assert_##member##_##off[(offsetof(cls, member) == (off)) ? 1 : -1]

class SparkParticleEmitter;
struct VehicleAxis;
class ControlInterface;
//! codegen: kept; without it BikeRace::CreateRacers moves -> VEHICLE.md#header-shapes
typedef ControlInterface VehicleInputMap;
struct VehicleSmoother;
class EngineGearbox;
class Shock;
struct VehicleWheel;
//! codegen: AddWheel's engine type; removing it changes BikeRace::CreateRacers -> VEHICLE.md#header-shapes
struct VehicleWheelAux;
class SteeringControl;
class Tire;

class Vehicle : public SoultreePhysicsCharacter {
public:
    Vehicle();
    explicit Vehicle(int flags);
    virtual ~Vehicle();
    virtual int Tick(float dt);

    // The physics character's virtuals the vehicle overrides.
    virtual void UpdateMass(float extraWeight);
    virtual void ResetDynamicState(float extraWeight);
    virtual void ApplyStaticContactImpulse(const Vec3* normal, const Vec3* relVel, const Vec3* arm,
                                     const Vec3* angScale, int eventKind, int scaleBits,
                                     float* impulseOut);
    virtual void ApplyBodyContactImpulse(const Vec3* normal, Vec3* velA, const Vec3* worldAngVelA,
                                     const Vec3* armA, int eventKind, float invMassB, int nodeB,
                                     const Vec3* velB, const Vec3* worldAngVelB,
                                     const Vec3* armB, Vec3* invInertiaB, Vec3* angVelB,
                                     int velBOrNull, float* impulseOut, float scale);
    virtual void DistributeContactForce(const Vec3* force);
    // The three effect updates read their attachment as a VehicleImpactEvent.
    virtual void UpdateContactEffect(SoultreeAttachment* attachment);
    virtual void UpdateSlideEffect(SoultreeAttachment* attachment);
    virtual void UpdateScrapeEffect(SoultreeAttachment* attachment);
    virtual void UpdateAttachmentEffects();
    virtual int  ShouldEmitMovingEffects();
    virtual int  ShouldRestartSteamEffect();
    virtual int  ShouldBurstSteamEffect();
    virtual int  ResolveSubstepCollisions(int steps);
    virtual int  ResetToPlacement(const Vec3* newPosition, const Vec3* newForward, const Vec3* newUp,
                                      const Vec3* settleUp, int keepPlacement, float extraWeight);
    virtual void LoadBodyAxes();
    virtual void StoreBodyAxes(int orthogonalize, int keepZ);
    virtual void ResetBodyOrientation();
    virtual void ApplyCollisionEvent(int notify, int eventKind, void* event);
    virtual int  ApplyPendingRespawn(float dt);
    virtual int  CheckMotionComplete();

    // The vehicle's own virtuals.
    virtual void SnapshotRespawnPose();
    virtual void RemoveFromRace();
    virtual float GetSpawnProtectionDuration();
    virtual Vec3* ComputeRotationPivot(Vec3* out, float slideAngle);
    // Scale of a wheel's share of the drive; the bike's follows the pitch input.
    virtual float GetDriveShareScale(Tire* wheel) = 0;
    virtual void AdvancePosition();
    // One frame of the simulation, in fixed sub-steps.
    virtual void SimulateFrame(float dt);
    virtual void SetSpawnProtection(int protect, float duration, int forced);
    virtual int IsSpawnProtected();
    virtual int CanCrash();
    virtual float ApplySteerRate();
    virtual Vec3* GetContactGroundNormal(Vec3* out);
    virtual Vec3* GetPivotAndForwardAxis(Vec3* out, Vec3* pos);
    virtual void UpdateLeanFromNormal(Vec3* forward, int updateLeanCos, Vec3* up);
    virtual float GetLeanAngle();
    virtual void SettleBodyToWheels(Vec3* settleUp, int keepPlacement);
    virtual float GetMaxSteerAngle();
    virtual void ComputeSteerRate(float steerAxis, float maxAngle, int steps);
    virtual float ComputeSlideAngle(float threshold);
    virtual int ClassifyGroundContact(float slideAngle);
    virtual void ReadControlAxes(float dt);
    // Reads the controls, or zeroes them while crashed.
    virtual void UpdateControlInput(float dt);
    // The bike's pull-back launch, and whether the rider's pose is held (crashed or
    // in a motion).
    virtual void ApplyLaunchImpulse(float dt);
    virtual int IsRiderPoseLocked() = 0;
    virtual void ClearCrashState();
    virtual int GetRespawnKey(int* out);
    virtual void ResetCrashTimer();
    virtual int IsSpeedGainBelowLimit(float dt);
    virtual void UpdateAirborneState(int nowAirborne);
    virtual void ComputeGroundNormalAndTurn(Vec3* out, VehicleWheel* wheel);
    virtual float GetTurnRadius(const Vec3* point, const Vec3* dir);
    virtual float DeflectVelocity(Vec3* point, Vec3* dir, float c, float d);
    virtual float ComputeWheelForwardAlignment();
    // arm x force: the torque of a wheel's drive about the centre of mass.
    virtual Vec3 ComputeDriveTorque(const Vec3* arm, const Vec3* force);
    virtual int IsPovHatPressed(int arg);
    virtual int UnknownVirtualSlot78();
    virtual int UnknownVirtualSlot79();
    virtual int IsThrottleRequested();
    // The clutch: while it is held the engine drives no wheel.
    virtual int IsClutchRequested();
    virtual int IsReverseRequested();
    virtual int IsBrakeRequested(VehicleWheel* wheel);
    // Whether a control is down, from the input map.
    virtual int QueryControlInput(int control, int modifier);
    virtual void UpdateWheelRolls();
    virtual void UpdateWheelDriveForces();
    // Each step runs ApplyCrashedControl while crashed and ApplyAirControl in the air.
    virtual void ApplyCrashedControl();
    virtual int ClassifyInputDirection();
    virtual void SelectRiderPose(float frame);
    virtual void ClampSubStepsOnCrash(int* steps, float frame);
    virtual void ApplyAirControl();
    virtual void ApplyLeanCorrection(const Vec3* worldDir, const Vec3* point);
    virtual void InitForceFeedback();
    virtual void UpdateForceFeedback();
    virtual void RotateByAngularVelocity();
    virtual void InitControlResponses();

    // Stores the crash answer in crashState; on a crash stops the motion and
    // records the heading. Returns the answer.
    int CheckCrash();
    // Loads the model and sets the vehicle up: the wheel and ticker arrays, the
    // smoothers, the engine, the spark emitter and the steering.
    GameObject* LoadVehicle(RenderTarget* context, const char* engineName, const char* modelPath,
                            const LightManager* lights, const TextureContext* textures, Vec3 startPosition, Vec3 startForward,
                            Vec3 startUp, void* terrainProbe, VehicleInputMap* map, void* linkedObject,
                            float weight, float suspensionScale, float steerScale, void* device, int wheelCap,
                            int extraContacts, int attachmentSlots, int earlyCap, int lateCap, int defaultEngine,
                            int* torqueTable, int rpmLow, int rpmHigh, int rpmStep, float gearArg,
                            VehicleAxis* steer, VehicleAxis* lean, VehicleAxis* throttle,
                            Scene* trackObject, int createCollision);
    int DetectCrash();      // the vehicle's own crash test
    int AddEarlyTicker(Shock* ticker);                  // append to earlyTickers
    int AddLateTicker(Shock* ticker);                   // append to lateTickers
    int AddWheel(VehicleWheel* wheel, int contactThreshold, int primaryAux, int secondaryAux, VehicleWheelAux* aux); // appends a wheel and registers its contact point
    // Normalized average of the wheels' contact normals; returns out.
    Vec3* GetAverageGroundNormal(Vec3* out);
    int   UpdateWheelRampLevels();       // ramps each wheel's rampLevel by its brake request
    void  PlaceWheels();                 // retracts the shocks and probes each wheel against the ground
    void  UpdateWheelsInContact();       // updates the wheels in contact, resets the shocks of the others
    void  ApplyWheelDriveAndFriction(float* speed, Vec3* worldTorque, Vec3* force);
    void  ApplyShockDamping(float* speed);
    void  ApplyShockForces(Vec3* force, Vec3* localTorque);
    void  AccumulateWheelContacts(Vec3* force, Vec3* localTorque, float torqueScale);  // folds in-contact wheel vectors into the accumulators
    // Resets the early tickers, then the late ones.
    void RunTickers();
    void ResetWheelContacts();           // resets every wheel's contact state and vectors

    float forwardSpeed;  // speed along the body's forward axis, in ft/s
    float referenceSpeed;                     // the speed the bike's steering limit and its cameras scale by
    float turnRate;  // turnAngle per second; 0 when no wheel turns the vehicle
    int movingForward;  // 0 while rolling backwards: the wheels roll the other way
    int crashState;  // nonzero while crashed: no control input, and contacts use the crash response
    int crashDirection;          // the crash's direction code
    float impactAccelLimit;                   // an impact that changes the speed faster than this crashes the bike
    float speedGainLimit;  // IsSpeedGainBelowLimit compares the speed gain per second with it
    float crashTimer;  // counts down from the crash to the respawn
    float crashTimerReload;  // ResetCrashTimer's start value
    float crashYaw;  // the yaw at the crash, for the vehicle camera
    int crashReason;  // why the bike crashed
    int crashedUpsideDown;  // set when the vehicle crashed upside down; the camera turns by pi
    VehicleInputMap* inputMap;  // the player's control bindings
    void* inputDevice;  // without one the throttle reads -1
    float throttleInput;  // the throttle axis, 0 inside its dead zone
    float steerInput;  // the steering axis, negated
    bool throttleOn;  // the engine sound and the gas gyro follow it
    bool driveDisengaged;                     // the engine drives no wheel: clutch held, or backing up
    //! codegen: a char; SimulateFrame stores IsReverseRequested's int as a byte -> VEHICLE.md#header-shapes
    char backingUp;                           // the rider pushes the bike backwards
    char pad_0x47B[0x1];
    SteeringControl* steerState;    // the steering: handlebar node and steer angle
    EngineGearbox* engineState;  // the engine and gearbox
    int justLanded;  // set for the frame the vehicle lands
    Vec3 takeoffPosition;  // where the vehicle left the ground
    Vec3 takeoffVelocity;  // and its velocity then
    int outOfRace;  // the racer has left the race
    float driveForceScale;                    // scales the engine's drive force
    int wheelsInContact;  // wheels touching the ground
    float leanAngle;  // lean of the body against the ground normal
    float leanCos;  // cos(leanAngle)
    float wheelForwardAlignment;              // how well the wheels roll along the heading (1: straight)
    float turnAngle;  // signed angle the wheels turned the velocity this step
    float steerRate;  // steer angle change per second toward the input
    Vec3 tiltAxisLocal;  // the axis the body tilts about, in body space
    Vec3 sideAxis;  // bodyForward x bodyUp
    float suspensionWeightScale;              // share of the weight the suspension carries
    float suspensionMass;                     // sprung mass in slugs; the shocks' damping uses it
    float targetLeanAngle;  // the lean the rider steers toward
    float leanError;        // how far the lean is from targetLeanAngle
    float scaledTurnRadius; // DeflectVelocity's turn radius times its scale
    float wheelBase;  // distance between the axles; turn radius = wheelBase / sin(steer angle)
    int spawnProtected;  // set while the spawn protection lasts
    float spawnProtectTimer;   // time left of the spawn protection
    VehicleAxis* steerAxis;  // the steering control
    VehicleAxis* leanAxis;  // the lean control
    VehicleAxis* throttleAxis;  // the throttle control
    Vec3 controlInput;  // x steer, y lean; zero while crashed
    Vec3 prevControlInput;  // controlInput of the last frame
    float forceFeedbackGain;                  // strength of the pad's force feedback
    int steerPoseState;                       // steering pose: centre, partial or hard, by side
    float controlResponse[6];                 // the control response options: steering, pitch, throttle press and release, brake press and release
    VehicleWheel** wheelList;  // the wheels
    int wheelCapacity;               // AddWheel's limit
    int wheelCount;  // wheels in wheelList
    VehicleWheel* primaryWheel;  // the first wheel in contact, the lead wheel
    VehicleWheel* secondaryWheel;  // the second wheel in contact
    int ownedWheelsInContact;  // wheels in contact that have an owner (the steered ones)
    Shock** lateTickers;   // reset after the early ones (RunTickers)
    int lateTickerCapacity;               // capacity of lateTickers
    int lateTickerCount;               // count of lateTickers
    Shock** earlyTickers;  // reset first by RunTickers
    int earlyTickerCapacity;               // capacity of earlyTickers
    int earlyTickerCount;               // count of earlyTickers
    int drivenWheelCount;            // wheels added with an engine (AddWheel)
    int contactTotal;  // body contacts plus wheels in contact
    Vec3 crashHeading;     // horizontal heading at the crash
    float maxLeanAngle;  // limit of targetLeanAngle
    float maxLeanRate;  // fastest lean change per second
    float smoothedVerticalAccel;  // smoothed vertical acceleration
    VehicleSmoother* verticalAccelSmoother;  // smooths the change of velocity.y
    float smoothedForwardAccel;  // smoothed forward acceleration
    float prevLocalForwardVelocity;  // forward velocity of the last step, in body space
    VehicleSmoother* forwardAccelSmoother;  // smooths the change of the forward velocity
    int landingLatched;  // set on landing, cleared in the air
    int wheelPointInContact;  // a wheel's contact point touches
    int anyWheelInContact;  // wheelsInContact != 0
    int allWheelsInContact;  // wheelsInContact == wheelCount
    SparkParticleEmitter* sparkEmitter;  // sparks of the impact effects
    float prevThrottleFraction;               // the engine's throttle fraction of the last frame
    int prevCrashState;  // crashState of the last step
    char pad_0x5B8[0x4];      // the last own member; the vtordisp follows
};

VEH_CHECK_OFFSET(Vehicle, forwardSpeed, 0x434);
VEH_CHECK_OFFSET(Vehicle, turnRate, 0x43C);
VEH_CHECK_OFFSET(Vehicle, movingForward, 0x440);
VEH_CHECK_OFFSET(Vehicle, crashState, 0x444);
VEH_CHECK_OFFSET(Vehicle, speedGainLimit, 0x450);
VEH_CHECK_OFFSET(Vehicle, crashTimer, 0x454);
VEH_CHECK_OFFSET(Vehicle, crashTimerReload, 0x458);
VEH_CHECK_OFFSET(Vehicle, inputMap, 0x468);
VEH_CHECK_OFFSET(Vehicle, inputDevice, 0x46C);
VEH_CHECK_OFFSET(Vehicle, throttleInput, 0x470);
VEH_CHECK_OFFSET(Vehicle, steerInput, 0x474);
VEH_CHECK_OFFSET(Vehicle, throttleOn, 0x478);
VEH_CHECK_OFFSET(Vehicle, driveDisengaged, 0x479);
VEH_CHECK_OFFSET(Vehicle, backingUp, 0x47A);
VEH_CHECK_OFFSET(Vehicle, steerState, 0x47C);
VEH_CHECK_OFFSET(Vehicle, engineState, 0x480);
VEH_CHECK_OFFSET(Vehicle, justLanded, 0x484);
VEH_CHECK_OFFSET(Vehicle, takeoffPosition, 0x488);
VEH_CHECK_OFFSET(Vehicle, takeoffVelocity, 0x494);
VEH_CHECK_OFFSET(Vehicle, driveForceScale, 0x4A4);
VEH_CHECK_OFFSET(Vehicle, wheelsInContact, 0x4A8);
VEH_CHECK_OFFSET(Vehicle, leanAngle, 0x4AC);
VEH_CHECK_OFFSET(Vehicle, leanCos, 0x4B0);
VEH_CHECK_OFFSET(Vehicle, wheelForwardAlignment, 0x4B4);
VEH_CHECK_OFFSET(Vehicle, turnAngle, 0x4B8);
VEH_CHECK_OFFSET(Vehicle, steerRate, 0x4BC);
VEH_CHECK_OFFSET(Vehicle, tiltAxisLocal, 0x4C0);
VEH_CHECK_OFFSET(Vehicle, sideAxis, 0x4CC);
VEH_CHECK_OFFSET(Vehicle, suspensionWeightScale, 0x4D8);
VEH_CHECK_OFFSET(Vehicle, suspensionMass, 0x4DC);
VEH_CHECK_OFFSET(Vehicle, targetLeanAngle, 0x4E0);
VEH_CHECK_OFFSET(Vehicle, leanError, 0x4E4);
VEH_CHECK_OFFSET(Vehicle, scaledTurnRadius, 0x4E8);
VEH_CHECK_OFFSET(Vehicle, wheelBase, 0x4EC);
VEH_CHECK_OFFSET(Vehicle, spawnProtected, 0x4F0);
VEH_CHECK_OFFSET(Vehicle, spawnProtectTimer, 0x4F4);
VEH_CHECK_OFFSET(Vehicle, steerAxis, 0x4F8);
VEH_CHECK_OFFSET(Vehicle, leanAxis, 0x4FC);
VEH_CHECK_OFFSET(Vehicle, throttleAxis, 0x500);
VEH_CHECK_OFFSET(Vehicle, controlInput, 0x504);
VEH_CHECK_OFFSET(Vehicle, prevControlInput, 0x510);
VEH_CHECK_OFFSET(Vehicle, forceFeedbackGain, 0x51C);
VEH_CHECK_OFFSET(Vehicle, steerPoseState, 0x520);
VEH_CHECK_OFFSET(Vehicle, controlResponse, 0x524);
VEH_CHECK_OFFSET(Vehicle, wheelList, 0x53C);
VEH_CHECK_OFFSET(Vehicle, wheelCount, 0x544);
VEH_CHECK_OFFSET(Vehicle, primaryWheel, 0x548);
VEH_CHECK_OFFSET(Vehicle, secondaryWheel, 0x54C);
VEH_CHECK_OFFSET(Vehicle, contactTotal, 0x570);
VEH_CHECK_OFFSET(Vehicle, smoothedVerticalAccel, 0x588);
VEH_CHECK_OFFSET(Vehicle, verticalAccelSmoother, 0x58C);
VEH_CHECK_OFFSET(Vehicle, smoothedForwardAccel, 0x590);
VEH_CHECK_OFFSET(Vehicle, prevLocalForwardVelocity, 0x594);
VEH_CHECK_OFFSET(Vehicle, forwardAccelSmoother, 0x598);
VEH_CHECK_OFFSET(Vehicle, landingLatched, 0x59C);
VEH_CHECK_OFFSET(Vehicle, wheelPointInContact, 0x5A0);
VEH_CHECK_OFFSET(Vehicle, anyWheelInContact, 0x5A4);
VEH_CHECK_OFFSET(Vehicle, allWheelsInContact, 0x5A8);
VEH_CHECK_OFFSET(Vehicle, sparkEmitter, 0x5AC);
VEH_CHECK_OFFSET(Vehicle, prevThrottleFraction, 0x5B0);
VEH_CHECK_OFFSET(Vehicle, prevCrashState, 0x5B4);
typedef char veh_assert_sizeof[(sizeof(Vehicle) == 0x5ec) ? 1 : -1];

#endif
