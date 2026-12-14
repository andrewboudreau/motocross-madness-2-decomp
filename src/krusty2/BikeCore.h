// BikeCore.h
//
// The motorbike: a Vehicle with two wheels and handlebars, a rider with his poses, and the
// wrecker that takes the rider in a crash.
#ifndef BIKE_CORE_H
#define BIKE_CORE_H

#include "VehicleCore.h"
#include "TextureLoader.h"

class CollisionPoint;
class MovingPart;
struct BikeA644;
class DirtChunkParticleEmitter;
class DustParticleEmitter;
class SteamParticleEmitter;
class Tire;
class Wrecker;

// Indices into riderPoseHandles and bikePoseHandles, and the values of poseIndex and
// poseState, named for the rider clips LoadBike loads into them. The bike side uses its own
// clips at the same index: "BLeanR02" for 0 to 2, "BTurn2D" and "BTurn2U" for the turns,
// "BWheelie", "CrosBik1" to "CrosBik3", "bLookBack" and "bBackUpTop" (none for 15 and 17).
// Index 9 is never loaded.
enum RiderPose {
    RiderPose_LeanR01 = 0,
    RiderPose_LeanR02 = 1,
    RiderPose_LeanR03 = 2,
    RiderPose_Turn1D = 3,
    RiderPose_Turn1U = 4,
    RiderPose_Turn2D = 5,
    RiderPose_Turn2U = 6,
    RiderPose_Turn3D = 7,
    RiderPose_Turn3U = 8,
    RiderPose_Wheelie = 10,
    RiderPose_CrosOv1 = 11,
    RiderPose_CrosOv2 = 12,
    RiderPose_CrosOv3 = 13,
    RiderPose_LookBack = 14,
    RiderPose_Victory = 15,
    RiderPose_BackUpTop = 16,
    RiderPose_BackUpBottom = 17,
    RiderPose_Count = 18
};

class Bike : public Vehicle {
public:
    explicit Bike(int flags);
    virtual ~Bike();

    // The vehicle's methods the bike replaces.
    virtual void ResetDynamicState(float extraWeight);
    virtual int ShouldRefreshContacts(int value);
    virtual void DistributeContactForce(const Vec3* force);
    virtual void UpdateLocalCenterOfMass();
    virtual Vec3 LocalTorqueToAngularAcceleration(const Vec3* localTorque);
    virtual void SaveBodyOrientation(int lastStep);
    virtual float EffectiveLoadWeight();
    virtual int ResetToPlacement(const Vec3* newPosition, const Vec3* newForward, const Vec3* newUp,
                                     const Vec3* settleUp, int keepPlacement, float extraWeight);
    virtual void ApplyCollisionEvent(int notify, int eventKind, void* event);
    virtual int ApplyPendingRespawn(float dt);
    virtual void EndMotion();
    virtual int CheckMotionComplete();
    virtual void RemoveFromRace();
    virtual Vec3* ComputeRotationPivot(Vec3* out, float slideAngle);
    virtual float GetDriveShareScale(Tire* wheel);
    virtual void SimulateFrame(float dt);
    virtual float ApplySteerRate();
    virtual Vec3* GetContactGroundNormal(Vec3* out);
    virtual Vec3* GetPivotAndForwardAxis(Vec3* out, Vec3* pos);
    virtual void UpdateLeanFromNormal(Vec3* forward, int updateLeanCos, Vec3* up);
    virtual float GetLeanAngle();
    virtual float GetMaxSteerAngle();
    virtual float ComputeSlideAngle(float threshold);
    virtual int ClassifyGroundContact(float slideAngle);
    virtual void ApplyLaunchImpulse(float dt);
    virtual int IsRiderPoseLocked();
    virtual void ClearCrashState();
    virtual void UpdateAirborneState(int nowAirborne);
    virtual void ComputeGroundNormalAndTurn(Vec3* out, VehicleWheel* wheel);
    virtual float GetTurnRadius(const Vec3* point, const Vec3* dir);
    virtual float ComputeWheelForwardAlignment();
    virtual Vec3 ComputeDriveTorque(const Vec3* arm, const Vec3* force);
    virtual void SelectRiderPose(float frame);
    virtual void ClampSubStepsOnCrash(int* steps, float frame);
    virtual void ApplyAirControl();
    virtual void ApplyLeanCorrection(const Vec3* worldDir, const Vec3* point);
    virtual void InitForceFeedback();
    virtual void InitControlResponses();

    // The bike's own.
    virtual void CreateWrecker();
    // Crashed, with the wrecker at work.
    virtual int IsWrecking();
    virtual int EvaluateCrash(float dt, float noseOverLimit, int impact, float impulse);
    virtual int UpdateCrashState(float dt, int impact, float impulse);
    // Pure. KrustyBike's switches to the collision shape of the bike without the rider when
    // a wreck starts.
    virtual void SwitchToBikeCollision() = 0;
    virtual void UpdateRiderPose(float arg);

    // Loads the bike: LoadVehicle, then the rider, the handlebars, the two wheels with their
    // shocks, the three contact points, the particle emitters and the pose handles. a19 is
    // unused.
    GameObject* LoadBike(RenderTarget* context, const char* engineName, const char* modelPath, const char* riderModel,
                         const LightManager* lights, const TextureContext* textures, Vec3 position,
                         Vec3 forward, Vec3 up, void* terrainProbe, ControlInterface* map,
                         const char* name, int a19, int defaultEngine, int* torqueTable,
                         int rpmLow, int rpmHigh, int rpmStep, float frontSpring, float frontDamper,
                         float rearSpring, float rearDamper, float frontRatio, float rearRatio,
                         int gasGyroOption, int brakeGyroOption, void* linkedObject, void* device, VehicleAxis* steer,
                         VehicleAxis* lean, VehicleAxis* throttle, Scene* track,
                         float weight, int createCollision);

    // Turns the steering by the torque the ground puts on the front wheel and the
    // handlebars.
    float IntegrateSteerTorque();

    int gasGyro;  // the gas gyro option (TrackGameMode): in a crossover the throttle pitches the bike
    int brakeGyro;  // the brake gyro option: in a crossover the brake pitches it the other way
    D3DIMSoultreeCharacter* riderCharacter;  // the rider; UpdateRiderPose plays his poses, CreateWrecker builds the wrecker on him
    TextureContext loadTextures;  // copy of LoadBike's textures (when given), which it also passes to LoadVehicle and the rider's LoadCharacter
    char riderName[16];           // the rider's name, cut to 15 characters
    Tire* frontWheel;            // the wheel furthest forward in the model
    Tire* rearWheel;             // the wheel furthest back
    CollisionPoint* leftBarContact;      // the left handlebar end's contact point; IntegrateSteerTorque reads it
    CollisionPoint* rightBarContact;     // the right handlebar end's
    CollisionPoint* tailContact;              // the tail's contact point
    Wrecker* wrecker;  // built by CreateWrecker on the rider; EvaluateCrash reads its probes' hits
    Vehicle* linkedVehicle;  // the vehicle that was more than 1.5 above this one when they hit; EvaluateCrash then throws the rider
    MovingPart* handlebars;        // the handlebars part; the steering axis runs from the front wheel to its node
    Vec3 steerTorqueGains;  // per-axis gains of the steering torque integrator (IntegrateSteerTorque)
    Vec3 steerTorque;  // integrated steering torque (IntegrateSteerTorque); decays by 0.99 (or -0.02/-0.1 at the limit) per step
    float driveSlideAngle;                    // ComputeSlideAngle's drive slide: under power with both wheels down while the bike leans; it decays to 0 over 0.75 s
    float driveSlideAngleStep;                // its decay per step: -1.333 * fixedStepTime * the angle
    int driveSlideStepsLeft;                  // the steps left of that decay
    int field_0x634;
    int field_0x638;
    float crossupScale;                       // KrustyBike's crossover input scale: the crossup slider's fraction * 0.4 + 0.8, 1 for AI bikes
    VehicleSmoother* steerAxis;  // the rider's fore-aft lean, smoothed toward controlInput.y / 4 + 0.5; it shifts the centre of mass and picks the lean pose
    BikeA644* poseSmoother;  // the crossover's steering, rate-limited toward controlInput.x
    float leanPoseMin;  // the front wheel's lift where the wheelie pose starts to blend in
    float leanPoseMax;  // and where it takes over
    int poseIndex;  // the current RiderPose; UpdateRiderPose blends it with the next one
    float poseBlend;  // how far toward the next pose; UpdateRiderPose blends by 1 - poseBlend
    int poseState;  // the RiderPose blended with poseIndex by poseLeanBlend: RiderPose_Wheelie on a wheelie, else a turn pose
    float poseParam;  // the poses' phase: SelectRiderPose sets it from the steering, UpdateRiderPose plays the poses at it
    float poseLeanBlend;  // poseState's weight: from the front wheel's lift or the rear wheel's slip, or in a turn from the vertical acceleration
    float backUpPhase;                        // the back-up pose's phase: KrustyBike's UpdateRiderPose advances it mod 1, its UpdateWheelDriveForces ramps the back-up push off it
    float backUpPhaseRate;                    // its advance per frame: the larger of |forwardSpeed| and 1, times dt * 0.55371
    int riderPoseHandles[RiderPose_Count];  // the rider's motions by RiderPose
    int bikePoseHandles[RiderPose_Count];  // the bike's
    int crossoverPose;                        // set in the air with both wheels clear, for the crossover poses; EndMotion clears it
    int frontWheelLifted;                     // the front wheel is clear while another touches; ClassifyGroundContact answers 2
    float poseSmoothTime;                     // 0.55; the poseSmoother's smoothing time (constructor argument, reloaded when the crossover pose starts)
    float sideLieThreshold;  // cos 5 degrees: a forward axis nearer vertical throws the rider
    float field_0x70c;             // LoadBike sets 0.85
    float crashGraceTime;                     // crashTimerReload - 0.5: while crashTimer is above it, ApplyPendingRespawn clears the wrecker's hadContact
    float wobbleTime;  // the wobble's clock: its cube caps the swing, each swing halves it, landing zeroes it
    float wobbleSign;  // the side of the last swing; set from savedRoll at takeoff
    float wobbleOffset;  // added to the roll rate and decayed by 0.9 a step; reloaded on each swing and at takeoff
    int wobbleStage;  // 1 or 2 while the wobble runs, flipping on each swing; takeoff starts it at 1
    float leanSpeedThreshold;                 // 32: below this speed GetLeanAngle answers the saved roll
    DustParticleEmitter* dustEmitter;  // LoadBike attaches it to the rear wheel
    DirtChunkParticleEmitter* dirtChunkEmitter;  // and this one
    SteamParticleEmitter* steamEmitter;  // LoadBike attaches it at (0, 2.5, -2.75)
};

typedef char bike_assert_sizeof[(sizeof(Bike) == 0x738 + 0x2c) ? 1 : -1];

#endif
