#pragma once

// Canonical Bike declaration, shared without implementation collaborator views.
#include "VehicleCore.h"
#include "../../reconstructed/TextureLoader.h"

class CollisionPoint;
class MovingPart;
struct BikeA644;
class DirtChunkParticleEmitter;
class DustParticleEmitter;
class SteamParticleEmitter;
class Tire;
class Wrecker;

// Indices into riderPoseHandles[] and bikePoseHandles[] (and the values of poseIndex and
// poseState).  Bike::LoadBike fills each slot from FindMotion; the names are the rider clip
// names it looks up (tier 1).  The bike side uses the same index with its own clips:
// "BLeanR02" for 0..2, "BTurn2D"/"BTurn2U" for the turns, "BWheelie", "CrosBik1".."CrosBik3",
// "bLookBack" and "bBackUpTop" (it loads nothing for 15 and 17).  Slot 9 is never loaded.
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
    explicit Bike(int flags);       // 0x00407700, ret 8 = flags + hidden most-derived flag
    virtual ~Bike();              // vbase vtable 0x0055085c slot 0 -> 0x0040ca40

    // overrides of Vehicle slots (signatures: SoultreePhysicsBaseObject.h, Vehicle.h)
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
    virtual float GetDriveShareScale(float arg);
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
    // The shared empty stub 0x00464e90, replacing Vehicle's 0.5 gain.
    virtual void InitForceFeedback();
    virtual void InitControlResponses();

    // slots introduced by Bike
    virtual void CreateWrecker();
    // provisional name: crashState && wrecker->wreckState; no callers found.
    virtual int IsWrecking();
    virtual int EvaluateCrash(float dt, float noseOverLimit, int impact, float impulse);
    virtual int UpdateCrashState(float dt, int impact, float impulse);
    // Primary vtable 0x00550900 slot 101 is CRT _purecall (0x00534cfe).
    // KrustyBike supplies the concrete override at 0x00496d10.
    // provisional name: KrustyBike swaps collisionObject from bikeAndRiderCollision to
    // bikeCollision; its slot 27 calls this after a wreck starts.
    virtual void SwitchToBikeCollision() = 0;
    virtual void UpdateRiderPose(float arg);

    // 0x004079c0 (6745 bytes, `ret 0xa0` = 40 argument dwords): the bike loader.  Runs
    // Vehicle::LoadVehicle, builds the rider character, the handlebar part, the two wheels
    // with their shocks, the three contact points, the particle emitters and the pose handles.
    // Argument names are tier 3 except where a callee's parameter fixes them; a19 is unused.
    GameObject* LoadBike(int context, const char* engineName, const char* modelPath, const char* riderModel,
                         const LightManager* lights, const TextureContext* textures, Vec3 position,
                         Vec3 forward, Vec3 up, void* terrainProbe, VehicleInputMap* map,
                         const char* name, int a19, int defaultEngine, int* torqueTable,
                         int rpmLow, int rpmHigh, int rpmStep, float frontSpring, float frontDamper,
                         float rearSpring, float rearDamper, float frontRatio, float rearRatio,
                         int gasGyroOption, int brakeGyroOption, void* linkedObject, void* device, VehicleAxis* steer,
                         VehicleAxis* lean, VehicleAxis* throttle, Scene* track,
                         float weight, int createCollision);

    // 0x0040a520 (2272 bytes): integrates a steering torque from the angular velocity, the
    // front wheel's contact and the two +0x5f8/+0x5fc contacts, turns it by the steer state
    // and returns the normalised projection (0 when nothing drives it).
    float IntegrateSteerTorque();

    // Inherited members whose canonical types are still generic are viewed through
    // casts at the use site (MIGRATION.md rule 6): collisionPoints as CollisionPoint**,
    // terrain as Terrain*.  Inline accessor
    // functions were tried and cost the exact match of slot 8 (0x00406750): VC6 then
    // loads poseNode before the float arguments instead of after them.

    int gasGyro;  // 0 from the constructor, LoadBike's gasGyroOption: TrackGameMode gasGyro (key 0x22, reset 0)
    int brakeGyro;  // 1 from the constructor, LoadBike's brakeGyroOption: TrackGameMode brakeGyro (key 0x30, reset 1)
    D3DIMSoultreeCharacter* riderCharacter;  // slot 8/89 (0x406ae0): calls ApplyMotionBlendAtPhase(poseA, poseB, poseParam, w) on it and riderCharacter->modelNode scene node; slot 97 passes it with "rider.col" to the 0x604 object
    TextureContext loadTextures;  // copy of LoadBike's textures (when given), which it also passes to LoadVehicle and the rider's LoadCharacter
    char riderName[16];           // ctor strcpy from global 0x00577738 (empty string in the image); tier 3 name
    Tire* frontWheel;            // front wheel (largest config z, see 0x4079c0 loop at 0x408705); a Tire built by the loader (0x00512f10)
    Tire* rearWheel;             // rear wheel (smallest config z, 0x408728); a Tire
    CollisionPoint* leftBarContact;      // cleared in the ctor (0x00407700); LoadBike adds it at (-1.305, 0.225, -0.228) on the "Handlebars" node; IntegrateSteerTorque reads it
    CollisionPoint* rightBarContact;     // cleared in the ctor; the mirror point (+1.305, 0.225, -0.228) on the "Handlebars" node
    CollisionPoint* tailContact;              // the loader's contact point at the tail (0, 3.345, -3.206) on modelNode, beside the handlebar contacts
    Wrecker* wrecker;  // Wrecker (SetupWrecker with rider.col, StartAnimatedWreck); RaceView/BikeRace +0x604 wrecker
    Vehicle* linkedVehicle;  // cleared in ctor and reset (lines near linkedVehicle = 0), set reciprocally in the slot 38 pairing code: linkedVehicle = other; ((Bike*)other)->linkedVehicle = this
    MovingPart* handlebars;        // MovingPart("Handlebars", model, steerState); the steer axis runs from the front wheel to its node; cleared in the ctor; ~Bike calls 0x00464e90 on it, then operator delete
    Vec3 steerTorqueGains;  // per-axis gains of the steering torque integrator (IntegrateSteerTorque)
    Vec3 steerTorque;  // integrated steering torque (IntegrateSteerTorque); decays by 0.99 (or -0.02/-0.1 at the limit) per step
    float driveSlideAngle;                    // slot 61: rear-wheel drive term while all wheels touch and the bike leans, decayed to 0 over 0.75 s; returned to slot 49, which hands it to slot 46 (provisional)
    float driveSlideAngleStep;                // slot 61: per-step decay of driveSlideAngle (-1.333 * fixedStepTime * angle)
    int driveSlideStepsLeft;                  // slot 61: steps left in the 0.75 s decay ((int)(0.75 / fixedStepTime - 0.5))
    int field_0x634;
    int field_0x638;
    float crossupScale;                       // KrustyBike slot 96: CrossupSlider (TrackGame+0xfe4) pct * 0.4 + 0.8, 1.0 for AI bikes
    VehicleSmoother* steerAxis;  // slot 41 region: steer = (smoothedValue - 0.5f) * 4.0f; slot 89 maps (0.75 - smoothedValue)*3.99 to a pose index
    BikeA644* poseSmoother;  // slot 1 and slot 89: object with value/rate/ratio/limits that is advanced toward controlInput (+0x504) each frame with rate limiting (see BikeA644)
    float leanPoseMin;  // slot 89: lean > leanPoseMin selects pose; poseLeanBlend = (lean - leanPoseMin) / (leanPoseMax - leanPoseMin)
    float leanPoseMax;  // slot 89: upper lean bound; divisor (leanPoseMax - leanPoseMin) of the pose lean blend
    int poseIndex;  // slot 89/61: current RiderPose (RiderPose_Wheelie, RiderPose_CrosOv1 + idx, ...); indexes the pose handles, the crossover blend stops at RiderPose_CrosOv3
    float poseBlend;  // slot 89: fractional part of the pose parameter ((0.75-l)*3.99 - idx); slot 61 weight w = 1 - poseBlend
    int poseState;  // slot 89/61: the RiderPose blended with poseIndex by poseLeanBlend (RiderPose_Wheelie on a wheelie, else a Turn pose: idx*2 + RiderPose_Turn1D/Turn1U)
    float poseParam;  // slot 61: passed as time/weight arg to ApplyMotionBlendAtPhase and ApplyMotionAtPhase; slot 89 state machine writes it from the smoothed value (x = t * -0.25)
    float poseLeanBlend;  // slot 89: (lean - min)/(max - min) pose lean blend; slot 61: (speed*0.0310559+1)*0.5
    float backUpPhase;                        // KrustyBike slot 102 advances it mod 1 as the BackUpBottom pose time (riderPoseHandles[RiderPose_BackUpBottom]); slot 86 ramps the back-up push off it
    float backUpPhaseRate;                    // KrustyBike slot 102: per-frame advance of backUpPhase, max(|forwardSpeed|, 1) * dt * 0.55371
    int riderPoseHandles[RiderPose_Count];  // rider Motion handles by RiderPose; slot 61 blends riderPoseHandles[idx] and [next] with riderCharacter->ApplyMotionBlendAtPhase
    int bikePoseHandles[RiderPose_Count];  // bike Motion handles by RiderPose; slot 61 blends [idx] and [next] with D3DIMSoultreeCharacter::ApplyMotionBlendAtPhase
    int crossoverPose;                        // slot 89 sets it while airborne with both wheels clear and picks poses 11..13 (CrosOv1..3); slot 41 clears it when slot 89 leaves that branch (tier 2)
    int frontWheelLifted;                     // = wheelsInContact > 0 and frontWheel->penetration < -2.5 (front wheel clear while another touches); slot 62 returns 2 on it
    float poseSmoothTime;                     // 0.55; the poseSmoother's smoothing time (constructor argument, reloaded when the crossover pose starts)
    float sideLieThreshold;  // slot 38 tail: compared with |dot(kVec3YAxis, savedForward)|; if smaller 'bike is lying on its side' branch
    float field_0x70c;             // loader: 0.85f
    float crashGraceTime;                     // the loader sets crashTimerReload - 0.5; slot 39 clears wrecker +0xac while crashTimer is still above it (provisional)
    float wobbleTime;  // slot 91 wobble: wobbleTime += stepTime each frame, cubed (t*t*t*0.3578) to cap amplitude, halved on sign flip, zeroed by slot 71
    float wobbleSign;  // slot 91 wobble: sign of bodyRoll; compared with new sign to detect flip; set in slot 71 from sign of savedRoll
    float wobbleOffset;  // slot 91 wobble: added into angularVelocity.z, decays *0.9 per frame, reloaded from angularVelocity.z on flip/slot 71
    int wobbleStage;  // slot 91 wobble: cycles 1..2 on each sign flip, loop active only while 1..2; slot 71 sets to 1
    float leanSpeedThreshold;                 // 32.0; slot 57 returns savedRoll as the lean while not crashed and prevSpeed is below it (provisional)
    DustParticleEmitter* dustEmitter;  // built by the loader (Bike.cpp new line 0x70f), attached as type 1 on the rear wheel
    DirtChunkParticleEmitter* dirtChunkEmitter;  // built by the loader (line 0x710), attached as type 2 on the rear wheel
    SteamParticleEmitter* steamEmitter;  // built by the loader (line 0x711), attached as type 4 at (0, 2.5, -2.75); own data ends at 0x734, the compiler places the vtordisp there
};

typedef char bike_assert_sizeof[(sizeof(Bike) == 0x738 + 0x2c) ? 1 : -1];
