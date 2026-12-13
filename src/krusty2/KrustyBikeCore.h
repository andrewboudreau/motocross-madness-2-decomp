// KrustyBikeCore.h
//
// The racing motorbike: a Bike with the rider's tricks and their score, the race records,
// the states it sends to the other players and the replay and rebuilds a remote bike from,
// and the AI rider's settings. Units that only need the class include this file;
// KrustyBike.h adds the records and views the bike's own code uses.
#ifndef KRUSTY_BIKE_CORE_H
#define KRUSTY_BIKE_CORE_H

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
    explicit KrustyBike(int flags);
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
    // Bike's choice of the rider's pose, with the trick and head-turn starts and the back-up
    // pose.
    virtual void SelectRiderPose(float t);

    // Rebuilds aiPath, the AI rider's racing line, for this frame; 0 when a track query
    // fails. It and SimulateAIFrame are BikeAI.cpp's.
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
    // The AI bike's physics step: the two-point look-ahead model in place of the Vehicle
    // step. Returns 1.
    int SimulateAIFrame(float dt);
    // The trick an AI rider does in a jump of maxTime seconds; UpdateAIRacingLine asks.
    int PickTrick(int* outTrick, float maxTime, int group);
    // Drives a remote, replayed or ghost bike from the states it receives or plays back.
    void InterpolateNetworkState(float dt, int copyRaceProgress);
    // Sends message 13's deltas, or the full message 1 when they will not do.
    void SendStateDelta(float dt, int record);
    // Sends (or records) message 1 with this bike's state and keeps a copy in `state`; dt is
    // not used.
    void SendFullState(KbBikeState* state, float dt, int record);
    // The bike loader: Bike's loader, then the trick clips, the collision objects, the
    // network settings and the rider's morph. Returns the GameObject base. kind -1 is a ghost.
    GameObject* Load(RenderTarget* context, const char* engineName, const char* modelPath, const char* riderModel,
                     LightManager* lights, TextureContext* textures, Vector3 startPosition, Vector3 forward,
                     Vector3 up, Terrain* terrain, ControlInterface* control, char kind,
                     unsigned char remote, BikeRace* race, const char* riderName, int a16, int netId,
                     const KbBikeSetup* setup, int gasGyroOption, int brakeGyroOption, ParticleManager* particles, Scene* scene,
                     KrustyVCR* recorder, float aiSkill, int withRider);

public:
    char aiKind;  // the loader's kind: nonzero for an AI rider, 0 for a player's bike or a ghost
    //! codegen: unsigned: RaceStatus zero-extends it where it passes it on -> KRUSTYBIKE.md#fields
    unsigned char isRemote;  // another player's bike; RaceStatus skips its gate test
    char isGhost;  // a ghost bike (loader kind -1), with its ghost modifier
    char fourStroke;  // from the garage set-up; racesnd.cpp picks the engine sound by it
    int engineSize;  // from the set-up (250 without one); racesnd.cpp plays engine 0 below 250
    int plateNumber;  // the number BikeRace paints on the bike (0x65 from the constructor)
    BikeRace* race;  // the race that loads it
    RaceStatusNode* statusNode;  // the bike's race status; its progressPos starts at the start probe
    int finishTimeStamp;  // the clock at the finish; 0x7ffffffe until finished
    float lastLapTime;  // the last lap's time
    float fastestLap;  // the fastest lap; the zone report's "FastestLap"
    float totalRunningTime;  // FLT_MAX until finished; the zone report's "TotalrunningTime"
    float totalTrickTime;                     // seconds of the tricks finished this race; sent in message 0x86
    float tagRun;  // the current run as the followed racer in tag (mode 4)
    float bestTagRun;  // the best banked tag run
    float totalTagRun;  // the sum of the banked tag runs
    float score;  // the race score; message 10 carries it
    float offTrackTime;  // time off the track; outside practice the bike is put back after 6 s
    float timeBehindLeader;  // time behind the leader (RaceStatus)
    float lapStartTime;  // when the lap started
    float aiCrashImpactLimit; // an AI bike crashes on a harder impact
    float* lapStartTimes; // lap start times by lap % 100 (not for event types 0, 1 and 5)
    float* gateTimes;     // gate times by gate count % 600 (event types 1 and 5)
    int finishPosition;  // the finishing position, from 1
    int largestStuntPoints;  // the zone report's "LargestSingleStuntPoints"
    int onTrack;  // RaceStatus placed the racer on the track; the AI follows the track only then
    int gatesPassed;  // gates passed
    int field_0x794;
    int field_0x798;
    int engineClass;  // 0 up to 125 cc, 1 below 500, else 2; the AI's speeds go by it
    //! codegen: unsigned: RaceStatus, racesnd and NationalRace zero-extend it -> KRUSTYBIKE.md#fields
    unsigned short lapCount;  // laps
    unsigned short prevLapCount;                    // lapCount of the previous frame, for the first-lap check
    char hasFinished;  // the racer has finished
    char spawnProtectEndPending;              // spawn protection ends once no other bike overlaps this one
    char pad_0x07A6[0x2];
    float airCrashTimerReload;  // the crash timer's start for a crash in the air (3.5)
    float repairDamage;                       // repair damage from the crashes; the pro circuit charges for it
    float injuryDamage;                       // injury damage from the crashes; the pro circuit charges for it
    float stuntEarnings;                      // the pro circuit's trick money, capped at a share of the purse
    int lapGate;  // the lap's gate (AdvanceGate's gateIndex)
    int nextLapGate;  // lapGate + 1, wrapped by the gate count
    int forceGatePass;  // RaceStatus counts a remote bike's gate or lap only when set
    float aiAccelScale1;  // the AI's acceleration limit scale at difficulty 1 (1.1)
    float aiAccelScale2;  // at difficulty 2 (1.3)
    float aiAccelScale3;  // at difficulty 3, and by default (1.5)
    float trickDelay1;  // seconds between AI tricks at difficulty 1 (25)
    float trickDelay2;  // at difficulty 2 (15)
    float trickDelay3;  // at difficulty 3 (5)
    float trickTimer;  // time since the last AI trick; at the delay the AI rolls for one
    Vec3 lookAheadFrontVelocity;  // the AI look-ahead's front wheel point velocity
    Vec3 lookAheadRearVelocity;  // its rear wheel point velocity
    float lookAheadFrontTravel;  // its front suspension travel
    float lookAheadRearTravel;  // its rear suspension travel
    char pad_0x0800[0x4];
    float aiThrottleRequest;  // 1 on the ground below the racing line's speed
    float aiBrakeRequest;  // 1 when 20 over the racing line's speed
    float startRunUpTime;  // seconds of the start-gate run-up
    char field_0x810; // set with aiTricksEnabled for an AI bike, cleared otherwise
    char pad_0x0811[0x3];
    float contactTime;  // seconds the collision object has been in contact (the AI step)
    Vec3 roamTarget;  // the AI's free-ride target
    float aiLineOffset;  // the AI's sideways offset from its path
    Vec3 predictedLandingNormal;  // the ground normal under the predicted landing
    float predictedLandingTime;  // the time to the predicted landing
    BikeAIRacingLine aiPath; // the AI's racing line, rebuilt each frame
    int avoidNearOnly;  // the look-ahead counts only obstacles within 10
    float aiOffTrackTime;  // seconds an AI bike is off the track in practice; at 5 it is put back
    char hasFullState;  // a message 1 state has arrived; message 13 deltas wait for it
    char pad_0x11B9[0x3];
    int netId;  // the id sent with every message and recording
    //! codegen: signed: EventManager sign-extends it -> KRUSTYBIKE.md#fields
    char loaderKind;  // the loader's kind (-1 for a ghost), sent in messages 1 and 10
    char pad_0x11C1[0x3];
    float clockOffset;  // the racer's lowest message delay; without UseTimeReceived it comes off a state's time
    KbBikeNetState* states[4]; // received states, newest first
    KbBikeNetState stateBuffers[4]; // the buffers states points at
    Vec3 deltaBaseVelocity;  // message 13's delta base, set from message 1
    Vec3 deltaBasePosition;  // likewise
    Vec3 deltaBaseAngularVelocity;  // likewise
    float deltaBaseRoll;  // likewise
    float deltaBasePitch;  // likewise
    float deltaBaseYaw;  // likewise
    int deltaBaseTime;  // the delta base's time in ms
    float stallHoldTimer;                     // how long spawn protection holds after a remote bike's states stall
    KbBikeState recordState; // the last state recorded
    KbRecorder* netRecorder;
    int poseParamLatched;                     // set when the received poseParam jumps; holds latchedPoseParam until it settles
    int poseLeanBlendLatched;                 // the same latch for poseLeanBlend
    int latchedPoseParam;                     // the poseParam the latch holds; the lean latch stores its byte here too
    int latchedPoseLeanBlend;                 // read as the poseLeanBlend the latch holds; only the reset writes it
    int debugPage; // the bike's page on the debug overlay; -1 until it has one
    CollisionObject* bikeAndRiderCollision;  // "BikeAndRider.col": the default collision object
    CollisionObject* bikeCollision;          // "Bike.col": the collision object once the rider is off
    float trickLandTimer;                     // runs 0.3 s from a landing with a trick pending; then the trick scores
    int riderTrickMotions[16]; // the rider's trick clips, "BarKneel", "SplitX" .. "DCanCan"
    int bikeTrickMotions[16]; // the bike's, "bBarKneel" .. "bDCanCan"
    int riderAltTrickMotions[16]; // the rider's Alt clips, "BarKneelAlt", "HeelClickerAlt" ... (0 where a trick has none)
    int bikeAltTrickMotions[16]; // the bike's, "bBarKneelAlt", "bHeelClickerAlt" ... (0 where none)
    float trickClipTime;                      // seconds into the trick clip
    float chainedTrickTime;                   // clip time banked when the trick chains
    float trickHoldTime;                      // seconds the player holds the trick pose
    float aiTrickHoldLeft;                    // an AI rider's time left in the trick pose
    float trickPoints;                        // 2500 a second of trick
    float field_0x1534;
    float trickMultiplier;                    // the trick count, plus 0.5 for a chain
    char trickPoseHeld;                       // the trick pose is held; the other players see it
    unsigned char trickCount;                 // tricks finished since the last score
    char trickPoseHeldPrev;                   // trickPoseHeld of the previous frame
    char trickChained;                        // the trick chained into its Alt clip
    Vec3 lastFramePosition;                   // the position at the end of the frame; the rider's-eye camera draws the bike there
    char drawnAtLastPosition;                 // the model was moved to lastFramePosition
    char headTurningToRival;                  // the head turns toward the rival until it gets there
    char headTurningBack;                     // the head turns back once the hold runs out
    char pad_0x154F[0x1];
    float rivalBearingScaled;  // the bearing to the rival, clamped and scaled
    float headTurnAngle;  // the head's angle in the turn toward the rival
    float rivalBearing;  // the bearing to the rival from the heading, clamped to +-2.7
    KrustyBike* nearestRival; // the closest other bike of the race
    KbBikeState netState; // the last state sent to the other players
    int field_0x15cc;
    float shortMessageTimer;  // seconds since the last short message
    int aiTrickId; // the trick PickTrick chose for the AI rider
    float aiSkill; // the racer's skill from BikeRace (0 for players); never read
    float aiStuntChance;  // percent chance of an AI trick: the race's setting for the difficulty, 2 outside the stunt event
    CollisionObject* probeSegment;  // an AI bike's vertical ground probe
    char aiTricksEnabled;  // set for an AI bike; the AI rolls for tricks only then
    char field_0x15e5;
    char spawnProtectForced;  // forced spawn protection is on; unforced calls leave it alone
    char pad_0x15E7[0x1];
    KbObj128* ghostMod;  // a ghost's GhostMod1
    float stateIntervalElapsed;  // seconds into the current state interval
    float stateIntervalLength;  // the length of the current state interval in seconds
    int firstPacketLatch;  // first-packet latch (1 from the loader)
    unsigned int lastTimeReceived;  // timeReceived of the last newest state seen
    KbBikeNetState* interpTarget;  // the state interpolated to
    KbBikeNetState* interpSource;  // the state interpolated from
    float pingTimer;  // seconds to the next message 10, sent every 2 s
};

typedef char kb_assert_sizeof[(sizeof(KrustyBike) == 0x160c + 0x2c) ? 1 : -1];

#endif
