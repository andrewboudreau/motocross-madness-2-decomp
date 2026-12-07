// KrustyBike.h -- provisional class shape for KrustyBike (RTTI '.?AVKrustyBike@@').
//
// Confirmed (tier 1): RTTI base Bike; three vtables: +0 0x00554548 (103 slots),
// +540 0x00554514, +5644 0x005544a4 (rtti_classes vtable_records / COLs).
// Bases are canonical (vehicle/Bike.h -> vehicle/Vehicle.h), so the
// +540 (D3DIMSoultreeCharacter) and +5644 (virtual GameObject, vtordisp at +0x1608)
// subobjects are real.  KrustyBike's own data is 0x734..0x1608.  Overrides use the
// canonical slot signatures.
#ifndef KRUSTYBIKE_H_CORE
#define KRUSTYBIKE_H_CORE

#include "BikeCore.h"
#include "KrustyBikeRecords.h"

struct KbBikeNetState;
struct KbBikePing;
struct KbBikeSetup;
struct KbBikeState;
struct RaceStatusNode;
struct KbGhostMod;
struct KbNetDelta;
struct KbNetState;
struct KbObj128;
class BikeRace;
struct KbRecorder;
class BikeRace;
class ControlInterface;
class KrustyVCR;
class LightManager;
class ParticleManager;
class Scene;
class Terrain;
struct TextureContext;
struct Vector3;


class KrustyBike : public Bike {
public:
    explicit KrustyBike(int flags);   // 0x0048fa60, ret 8 = flags + hidden most-derived flag
    virtual ~KrustyBike();
    virtual int Tick(float dt);

    virtual void ResetDynamicState(float extraWeight);
    virtual void ApplyStaticContactImpulse(const Vec3* normal, const Vec3* relVel, const Vec3* arm,
                                     const Vec3* angScale, int eventKind, int scaleBits,
                                     float* impulseOut);
    virtual void ApplyBodyContactImpulse(const Vec3* normal, Vec3* velA, const Vec3* worldAngVelA,
                                     const Vec3* armA, int eventKind, float invMassB, int nodeB,
                                     const Vec3* velB, const Vec3* worldAngVelB,
                                     const Vec3* armB, Vec3* invInertiaB, Vec3* angVelB,
                                     int velBOrNull, float* impulseOut, float scale);
    virtual void UpdateLocalCenterOfMass();
    virtual int FindPlacement(int respawn, Vec3* outPosition, Vec3* outForward, Vec3* outUp, int* outKeepPlacement);
    virtual int ClassifyOutOfBounds(int grounded);
    virtual void IntegrateMotion(Vec3* force, const Vec3* localTorque, const Vec3* worldTorque);
    virtual void ApplyWorldTorque(const Vec3* worldTorque, Vec3* angularAccel);
    virtual Vec3 LocalTorqueToAngularAcceleration(const Vec3* localTorque);
    virtual int ShouldUpdateShadowLight();
    virtual int ShouldEmitMovingEffects();
    virtual int ShouldRestartSteamEffect();
    virtual int ShouldBurstSteamEffect();
    virtual void StartWreck();
    virtual void SnapshotRespawnPose();
    virtual void SaveBodyOrientation(int lastStep);
    virtual void SimulateFrame(float dt);
    virtual void SetSpawnProtection(int protect, float duration, int forced);
    virtual int ResolveSubstepCollisions(int steps);
    virtual int ResetToPlacement(const Vec3* newPosition, const Vec3* newForward, const Vec3* newUp,
                                     const Vec3* settleUp, int keepPlacement, float extraWeight);
    virtual int ApplyPendingRespawn(float dt);
    virtual int CheckMotionComplete();
    virtual void RemoveFromRace();
    virtual float GetSpawnProtectionDuration();
    virtual void AdvancePosition();
    virtual int CanCrash();
    virtual void ReadControlAxes(float dt);
    virtual void UpdateControlInput(float dt);
    virtual int IsRiderPoseLocked();
    virtual void ClearCrashState();
    virtual int GetRespawnKey(int* out);
    virtual void ResetCrashTimer();
    virtual int IsSpeedGainBelowLimit(float dt);
    virtual void UpdateAirborneState(int nowAirborne);
    virtual Vec3 ComputeDriveTorque(const Vec3* arm, const Vec3* force);
    virtual int IsThrottleRequested();
    virtual int IsClutchRequested();
    virtual int IsReverseRequested();
    virtual int IsBrakeRequested(VehicleWheel* wheel);
    virtual void UpdateWheelDriveForces();
    virtual int QueryControlInput(int control, int modifier);
    virtual void InitForceFeedback();
    virtual void CreateWrecker();
    virtual void UpdateForceFeedback();
    virtual void InitControlResponses();
    virtual int EvaluateCrash(float dt, float noseOverLimit, int impact, float impulse);
    virtual void SwitchToBikeCollision();
    virtual void UpdateRiderPose(float dt);   // rider/bike pose update (trick clips, head turn)
    // 0x0048e3e0, slot 89 (overrides Bike 0x00406ae0): Bike's rider pose selection with the
    // KrustyBike trick/head-turn starts and the back-up pose (tier 2 shape, tier 3 names).
    virtual void SelectRiderPose(float t);

    // 0x00414370 (in BikeAI.cpp; called by slot 63 0x004924c0, which ignores the result):
    // rebuilds the AI racing line aiPath for this frame; 0 when a track query fails.
    int UpdateAIRacingLine(float dt);
    void ResetTrickState();
    void StartTrick(int trick);      // riderTrickMotions/bikeTrickMotions[trick]
    void StartAltTrick(int trick);   // the Alt clips, chained (motionIndex trick + 16)
    KrustyBike* FindNearestRival(float* outDistance);
    void LookBackAtNearestRival();
    void SendFollowedRacer(Vehicle* racer, bool request);   // message 0x13 (request) or 0x87
    void SetNetRecorder(KbRecorder* recorder);              // stores netRecorder
    int ReceivedPositionChanged();                          // remote; newest two states differ in (int)x or z
    void UseBikeAndRiderCollision();
    void UseBikeCollision();
    void IgnoreCollisionsWith(KrustyBike* other);
    void RestoreCollisionsWith(KrustyBike* other);
    float AwardTrickScore();
    // Adds message 13's deltas to the decoded network state and copies it out.
    void ApplyStateDelta(const KbNetDelta* delta, KbNetState* state);
    void ApplySpawnCollisionIgnores(int protect);
    // 0x00413200 (in BikeAI.cpp; called by slot 49 for AI bikes): one physics step of the
    // two-point look-ahead model 0x0040eca0 instead of the Vehicle step; returns 1.
    int SimulateAIFrame(float dt);
    // 0x0048d780 (the AI trick pick, KrustyBike.cpp): called by 0x00414370.
    int PickTrick(int* outTrick, float maxTime, int group);
    // 0x00493660 (8.5 KB): interpolates the received/recorded states (slot 10 for remote, replay
    // and ghost bikes); 0x00492ad0: sends message 13 deltas or the full message 1 (ret 8 each).
    void InterpolateNetworkState(float dt, int copyRaceProgress);
    void SendStateDelta(float dt, int record);
    // 0x00492670 (ret 0xc; called three times by 0x00492ad0): sends (or records) message 1
    // with this bike's state and keeps a copy in `state`; `dt` is unused.
    void SendFullState(KbBikeState* state, float dt, int record);
    // 0x0048fc80 (ret 0x7c = 31 argument dwords; not a vtable entry, like Vehicle::LoadVehicle):
    // the bike loader.  Runs Bike's loader 0x004079c0, then builds the collision bodies, the
    // trick animation tables, the network settings and the optional rider morph.  Returns the
    // GameObject base.  Parameter names are tier 3; `kind` -1 marks a ghost bike (BikeRace's
    // ghost passes -1, and its sign-extended pushes of the AI index need a signed char).  The
    // forwarded ones take Bike::LoadBike's name in the same position (riderName is its
    // `name`, copied to Bike::riderName; a16 is its unused a19).  The types are those
    // BikeRace::CreateRacers declares for the values it passes (provisional, like its own:
    // the skill is a float, never read here).  Where Bike::LoadBike and this class's fields
    // view an argument through another provisional type, Load
    // casts at the use.
    GameObject* Load(void* context, const char* engineName, const char* modelPath, const char* riderModel,
                     LightManager* lights, TextureContext* textures, Vector3 startPosition, Vector3 forward,
                     Vector3 up, Terrain* terrain, ControlInterface* control, char kind,
                     unsigned char remote, BikeRace* race, const char* riderName, int a16, int netId,
                     const KbBikeSetup* setup, int gasGyroOption, int brakeGyroOption, ParticleManager* particles, Scene* scene,
                     KrustyVCR* recorder, float aiSkill, int withRider);

public:
    char aiKind;  // loader kind (0 for a ghost); nonzero bikes take the BikeAI step 0x00413200 and racing line 0x00414370
    unsigned char isRemote;  // (zero-extended where RaceStatus 0x004e63e0 passes it on)  Load's remote: BikeRace's loader passes 1 for network/remote racers, 0 for the local player; RaceStatus skips the gate test
    char isGhost;  // set for loader kind 0xff (a ghost); the loader then creates the KbGhostMod at +0x15e8
    char fourStroke;  // KbBikeSetup+4; racesnd.cpp selects engine 2 over 1 by it (RaceView +0x737)
    int engineSize;  // KbBikeSetup+0 (250 without a setup); +0x79c classes it (<=125, <500); racesnd below 250 uses engine 0
    int plateNumber;  // 0x65 from the constructor; BikeRace racer +0x73c plate number (the setup paints it)
    BikeRace* race;  // the race that loads it (BikeRace::CreateRacers passes `this`)
    RaceStatusNode* statusNode;  // race status node (RaceView/BikeRace +0x744); its progressPos (+0x44) is seeded from the start probe
    int finishTimeStamp;  // RaceView +0x748 time stamp; 0x7ffffffe until finished
    float lastLapTime;  // RaceView/BikeRace +0x74c last lap time; FormatLapTime (0x00518690) takes it as a float
    float fastestLap;  // RaceView/BikeRace +0x750; EventManager copies it to ZoneReport "FastestLap"; FormatLapTime float
    float totalRunningTime;  // RaceView +0x754: FLT_MAX until finished; ZoneReport "TotalrunningTime"
    float totalTrickTime;                     // slot 42 adds each finished trick's seconds; slot 43 clears it per race; sent in message 0x86 (tier 3)
    float tagRun;  // RaceView +0x75c: current run as the followed racer in tag (mode 4)
    float bestTagRun;  // RaceView +0x760 best banked tag run
    float totalTagRun;  // RaceView +0x764 sum of the banked tag runs
    float score;  // RaceView/BikeRace +0x768 score; message 10 (KbBikePing+0x04) carries it
    float offTrackTime;  // RaceStatus time off the track (RaceView +0x76c); slot 39 respawns past 6 s when raceMode is set
    float timeBehindLeader;  // RaceView +0x770 time behind the leader (RaceStatus 0x004e6210)
    float lapStartTime;  // RaceView +0x774 lap start time; CountLap (0x004e58c0) subtracts it with fsub dword
    float aiCrashImpactLimit; // 100.0f from the loader; the AI step 0x00413200 crashes the bike when |impact| exceeds it (fcomp 0x00413f3a)
    float* lapStartTimes; // lap start times by lap % 100 (100 floats; not for event types 0, 1, 5)
    float* gateTimes;     // gate times by gate count % 600 (600 floats; event types 1 and 5)
    int finishPosition;  // RaceView +0x784 finishing position (1-based)
    int largestStuntPoints;  // RaceView +0x788 ZoneReport "LargestSingleStuntPoints"
    int onTrack;  // RaceView +0x78c: Track::PlaceNear placed the racer (RaceStatus); BikeAI follows the track only when set
    int gatesPassed;  // RaceView +0x790 gates passed
    int field_0x794;
    int field_0x798;
    int engineClass;  // loader: 0 for engineSize <= 125, 1 below 500, else 2; BikeAI indexes its speed table (0x00566f74) with it
    unsigned short lapCount;  // laps; RaceStatus, racesnd and NationalRace zero-extend it
    unsigned short prevLapCount;                    // lapCount of the previous frame (slot 49); compared for the first-lap check (tier 3)
    char hasFinished;  // RaceView +0x7a4 finished (BikeRace racer +0x7a4 finished)
    char spawnProtectEndPending;              // slot 50 sets it on an off request while spawnProtected; cleared with ApplySpawnCollisionIgnores(0) once the bike is clear (tier 3)
    char pad_0x07A6[0x2];
    float airCrashTimerReload;  // the loader sets 3.5; slot 69 reloads crashTimer from it for crashDirection 2 (input action 8 with both wheels > 3.5 off the ground) (tier 3)
    float repairDamage;                       // slot 28 adds rand x 0.667 (AI 0.15) per new crash; PayOutRace reads it via the result +0x34 as repairs x 500 (tier 3)
    float injuryDamage;                       // slot 28 adds rand x 0.667 (AI 0.15) per new crash; result +0x38, medical x 250 (tier 3)
    float stuntEarnings;                      // 0x00495ff0 adds the pro-circuit trick step, capped at purse x StuntCapPct / 400; result +0x3c, stunts x 400 (tier 3)
    int lapGate;  // RaceView/BikeRace +0x7b8 gate of the lap (AdvanceGate's gateIndex)
    int nextLapGate;  // RaceView/BikeRace +0x7bc lapGate + 1 wrapped by the gate count
    int forceGatePass;  // RaceStatus passes it as CountLap/AdvanceGate `forced`: with isRemote the gate/lap counts only when set
    float aiAccelScale1;  // loader 1.1; BikeAI copies it to aiPath.accelLimitScale at difficulty 1
    float aiAccelScale2;  // loader 1.3; the same at difficulty 2
    float aiAccelScale3;  // loader 1.5; the same at difficulty 3 and BikeAI's default
    float trickDelay1;  // loader 25.0; BikeAI's delay between AI tricks at difficulty 1
    float trickDelay2;  // loader 15.0; BikeAI's delay between AI tricks at difficulty 2
    float trickDelay3;  // loader 5.0; BikeAI's delay between AI tricks at difficulty 3
    float trickTimer;  // time since the last AI trick: BikeAI adds dt, clears it on a trick, and rolls for one once it reaches the delay
    Vec3 lookAheadFrontVelocity;  // front wheel point velocity (centre + forward * 3.5) passed to and returned by the look-ahead 0x0040eca0
    Vec3 lookAheadRearVelocity;  // rear wheel point velocity, likewise
    float lookAheadFrontTravel;  // front suspension travel of the look-ahead model (0x00413200)
    float lookAheadRearTravel;  // rear suspension travel of the look-ahead model
    char pad_0x0800[0x4];
    float aiThrottleRequest;  // BikeAI 0x00414370 sets 1 on the ground below the racing-line speed, else 0; slot 80 reports throttle while > 0 (tier 3)
    float aiBrakeRequest;  // BikeAI 0x00414370 sets 1 when 20 over the racing-line speed, else 0; slot 83 reports brake while > 0 (tier 3)
    float startRunUpTime;  // seconds of the start-gate run-up (0x00414370)
    char field_0x810; // set with aiTricksEnabled for an AI (aiKind) bike, cleared otherwise
    char pad_0x0811[0x3];
    float contactTime;  // seconds with the collision object in contact (0x00413200)
    Vec3 roamTarget;  // BikeAI's free-ride target; x and z 3000.0 from the loader for an AI bike, re-picked at random within 50 units (y 0); 0x00414370 copies it whole into the racing line
    float aiLineOffset;  // random in [-7,7) (or [-3,3) in event types 1/5); the look-ahead's sideways shift from the AI path (0x0040e510 `side`)
    Vec3 predictedLandingNormal;  // ground normal under the predicted landing (0x00413200)
    float predictedLandingTime;  // predicted time to landing (PredictLanding 0x0040e370)
    BikeAIRacingLine aiPath; // racing line rebuilt by 0x00414370 each frame
    int avoidNearOnly;  // last argument of the look-ahead 0x0040eca0, forwarded to the obstacle query: when set only hits within 10 count
    float aiOffTrackTime;  // BikeAI: seconds the AI bike is off the track (onTrack clear) while raceMode is 0; at 5 it is put back
    char hasFullState;  // BikeRace racer +0x11b8: set when a message 1 state arrives; message 13 deltas wait for it
    char pad_0x11B9[0x3];
    int netId;  // loader netId; the id passed with every Send/recorder message
    char loaderKind;  // (sign-extended by EventManager 0x0045e9d0)  raw loader kind (0xff for a ghost), sent in messages 1 and 10
    char pad_0x11C1[0x3];
    float clockOffset;  // clock offset subtracted by 0x00493660 (not UseTimeReceived)
    KbBikeNetState* states[4]; // received states, newest first (buffers at 0x11d8..)
    KbBikeNetState stateBuffers[4]; // the four 0x60-byte buffers states[] points at
    Vec3 deltaBaseVelocity;  // message 13 delta base, set from message 1 velocity (BikeRace racer +0x1358)
    Vec3 deltaBasePosition;  // message 13 delta base, set from message 1 position
    Vec3 deltaBaseAngularVelocity;  // message 13 delta base, set from message 1 angular velocity
    float deltaBaseRoll;  // message 13 delta base, set from message 1 roll
    float deltaBasePitch;  // message 13 delta base, set from message 1 pitch
    float deltaBaseYaw;  // message 13 delta base, set from message 1 yaw
    int deltaBaseTime;  // message 13 delta base ms time (message 1 +0x4c)
    float stallHoldTimer;                     // set to g_kbStallHoldSec with slot 50(1) when stateIntervalElapsed reaches g_kbStallThreshold; counts down by frameTime (tier 3)
    KbBikeState recordState; // last state recorded (0x00492ad0 with record set)
    KbRecorder* netRecorder;
    int poseParamLatched;                     // set when the received poseParam jumps by 0x40..0x7c; holds poseParam at latchedPoseParam until the target is near 0 or the centre (tier 3)
    int poseLeanBlendLatched;                 // the same latch for poseLeanBlend (tier 3)
    int latchedPoseParam;                     // poseParam byte frozen by poseParamLatched; retail also stores the lean byte here (tier 3)
    int latchedPoseLeanBlend;                 // read as the frozen poseLeanBlend byte; retail stores that byte at +0x1408, so only the reset writes it (tier 3)
    int debugPage; // -1 from the constructor; the "KrustyBike" debug-overlay page (Tick 0x004977a0 takes the next line)
    CollisionObject* bikeAndRiderCollision;  // Load: CollisionObject(1) with "BikeAndRider.col"; the default collisionObject (UseBikeAndRiderCollision swaps back to it)
    CollisionObject* bikeCollision;          // Load: CollisionObject(1) with "Bike.col", disabled at load; UseBikeCollision swaps collisionObject to it
    float trickLandTimer;                     // slot 71 sets 0.3 on landing with a trick pending; slot 29 scores via 0x00495ff0 when it runs out (tier 3)
    int riderTrickMotions[16]; // Load: riderCharacter->FindMotion("BarKneel", "SplitX" .. "DCanCan"); StartTrick indexes it (tier 1 strings)
    int bikeTrickMotions[16]; // Load: FindMotion("bBarKneel" .. "bDCanCan") on the D3DIMSoultreeCharacter base; StartTrick
    int riderAltTrickMotions[16]; // Load: "BarKneelAlt", "HeelClickerAlt" ... (0 where a trick has no Alt clip); StartAltTrick
    int bikeAltTrickMotions[16]; // Load: "bBarKneelAlt", "bHeelClickerAlt" ... (0 where none); StartAltTrick
    float trickClipTime;                      // seconds into the trick clip; slot 102 adds dt up to s_kbTrickLength[trick]; summed by slot 42 (tier 3)
    float chainedTrickTime;                   // clip time banked by the chain start 0x0048d990; summed by slot 42 (tier 3)
    float trickHoldTime;                      // seconds the player holds the pose in the s_kbTrickFrame window; summed by slot 42 (tier 3)
    float aiTrickHoldLeft;                    // AI bike: seconds left in the trick pose; the clip tick counts it down in the s_kbTrickFrame window and releases trickPoseHeld at 0; slot 1 clears it (no setter decoded) (tier 3)
    float trickPoints;                        // slot 42 adds 2500 per trick second; 0x00495ff0 rounds it to 100 and shows it with the multiplier (tier 3)
    float field_0x1534;
    float trickMultiplier;                    // slot 42 sets it to trickCount, +0.5 when chained; multiplies trickPoints (tier 3)
    char trickPoseHeld;                       // set while the trick pose is held in the s_kbTrickFrame window; sent as message trickPoseHeld (tier 3)
    unsigned char trickCount;                 // tricks finished since the last score (slot 42 increments it) (tier 3)
    char trickPoseHeldPrev;                   // trickPoseHeld of the previous frame (slot 49) (tier 3)
    char trickChained;                        // set by the chain start 0x0048d990; +0.5 multiplier in 0x00495ff0 (tier 3)
    Vec3 lastFramePosition;                   // position copied at the end of slot 49; the followed bike is drawn there in camera state 3 (tier 3)
    char drawnAtLastPosition;                 // slot 49 sets it when the model was moved to lastFramePosition (tier 3)
    char headTurningToRival;                  // set by 0x0048e280; slot 102 turns headTurnAngle towards the rival and clears it on arrival (tier 3)
    char headTurningBack;                     // set when the head-turn hold runs out; cleared back at 0 (tier 3)
    char pad_0x154F[0x1];
    float rivalBearingScaled;  // LookBackAtNearestRival stores a clamped, scaled bearing to the nearest rival
    float headTurnAngle;  // head angle of the turn towards the rival (slot 102); LookBackAtNearestRival clears it
    float rivalBearing;  // LookBackAtNearestRival: wrapped bearing to the rival relative to heading +0x50, clamped to +-2.7
    KrustyBike* nearestRival; // FindNearestRival result (closest other bike of the race; tier 3 name)
    KbBikeState netState; // last state sent to the peers (0x00492ad0)
    int field_0x15cc;
    float shortMessageTimer;  // seconds since the last short message (0x00492ad0); starts at shortNetPacketIntervalSec
    int aiTrickId; // trick id PickTrick chose for the AI (UpdateAIRacingLine 0x00414370), then passed to StartTrick
    float aiSkill; // loader argument 30: BikeRace passes the racer's skill (0 for players); never read
    float aiStuntChance;  // BikeRace aiSettings[8..10] by difficulty (2.0 outside event type 0) for an AI bike; BikeAI tricks when rand*100 <= it
    CollisionObject* probeSegment;  // AI bike's vertical probe segment (0,4,0)-(0,-1,0)
    char aiTricksEnabled;  // the loader sets it for an AI bike (aiKind) and clears it otherwise; gates BikeAI's trick roll
    char field_0x15e5;
    char spawnProtectForced;  // slot 50's forced path sets/clears it; unforced slot 50 calls return early while it is set (tier 3)
    char pad_0x15E7[0x1];
    KbObj128* ghostMod;  // GhostMod1 the loader creates for a ghost (isGhost)
    float stateIntervalElapsed;  // seconds into the current state interval (0x00493660)
    float stateIntervalLength;  // length of the current state interval in seconds
    int firstPacketLatch;  // first-packet latch (1 from the loader)
    unsigned int lastTimeReceived;  // timeReceived of the last newest state seen
    KbBikeNetState* interpTarget;  // interpolation target state
    KbBikeNetState* interpSource;  // interpolation source state
    float pingTimer;  // seconds to the next message 10 (KbBikePing, every 2 s) (0x00492670)
    // own data ends at 0x1608; the compiler places the vtordisp there
};

typedef char kb_assert_sizeof[(sizeof(KrustyBike) == 0x160c + 0x2c) ? 1 : -1];

#endif
