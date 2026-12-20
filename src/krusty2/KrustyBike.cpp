// KrustyBike.cpp
//
// The racing motorbike: a Bike with the race around it. It runs the rider's tricks and
// their score, turns his head toward the nearest rival, keeps the lap, gate and finish
// records, sends the bike's state to the other players and to the replay and rebuilds a
// remote, replayed or ghost bike from those states, and handles spawn protection, force
// feedback and the bike's page on the debug overlay. The AI bike's physics step and its
// racing line are in BikeAI.cpp.
#include "BikeRaceCore.h"
#include "TrackGameGlobal.h"
#include <float.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "KrustyBike.h"
#include "GearRatios.h"
#include "Net.h"
// Recorder.h needs core Win32 synchronization types here, not OLE headers.
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include "Recorder.h"
#include "EventManager.h"
#include "DebugOverlay.h"
#include "TrackGame.h"
#include "FastMath.h"
#include "FloatToIntFistp.h"
#include "CollisionObject.h"
#include "CollisionOwnerType.h"
#include "Tire.h"
#include "Wrecker.h"
#include "Quadtree.h"
#include "JoystickDevice.h"
#include "Suspension.h"
#include "core/MemTag.h"
#include "SoultreePhysicsObject.h"
#include "GhostMod.h"
#include "MorphBastardModifier.h"
#include "RaceSound.h"
#include "TrackOverlay.h"   // ChatOverlay
#include "KrustyBikeCamera.h"
#include "Krusty3DObjects.h"   // BonusObjectManager (the score board)
#include "SceneManager.h"
#include "CarProcedural.h"
#include "InputModifier.h"
#include "DIKeyCodes.h"
#include "RaceMode.h"
#include "CameraState.h"
#include "NetMessageType.h"

// Passes a float on as an inline getter would.
//! codegen: the identity loads the value on the FPU before it is pushed -> KRUSTYBIKE.md#updatewheeldriveforces
static inline float KbFloat(float v) { return v; }

// A random number in [0, 1).
//! codegen: the local keeps the caller's scale factor out of the constant -> KRUSTYBIKE.md#helpers
static inline float KbRandUnit() { float r = rand() * (1.0f / 32768.0f); return r; }

// |v|, exactly 1 when its square is 1.
//! codegen: the squares added one at a time, the 1.0f returned through the FPU -> KRUSTYBIKE.md#helpers
static inline float KbLength(const Vec3& v)
{
    float lengthSq = v.x * v.x;
    lengthSq += v.y * v.y;
    lengthSq += v.z * v.z;
    if (lengthSq == 1.0f)
        return 1.0f;
    return (float)sqrt(lengthSq);
}

// |v| through FastSqrt, exactly 1 when its square is 1.
//! codegen: the squares summed z*z + (x*x + y*y), as Vec3Normalize does -> KRUSTYBIKE.md#interpolatenetworkstate
static inline float KbMagnitude(const Vec3& v)
{
    float lengthSq = v.z * v.z + (v.x * v.x + v.y * v.y);
    if (lengthSq == 1.0f)
        return 1.0f;
    return FastSqrt(lengthSq);
}

// The network settings InterpolateNetworkState uses (latency hiding, rate limiting,
// warping, extrapolation, interpolation and the stall hold), as the file sets them; Load
// reloads the first ten from the registry.
int g_kbLatencyHiding = 1;
int g_kbRateLimiting = 1;
int g_kbAllowWarping = 1;
int g_kbUseExtrapLimit = 1;
float g_kbExtrapLimit = 0.5f;    // setup's 100 ms default is a later write
float g_kbLatencyThreshold = 0.5f;
float g_kbWarpThreshold = 0.2f;
int g_kbUseTimeReceived = 1;
int g_kbAllowNegative = 1;
int g_kbInterpolate = 1;
float g_kbStallThreshold = 1.0f; // remote-bike interval at which the stall hold starts
float g_kbStallHoldSec = 3.0f;   // length of that hold

// Zero at start: whether the latency threshold applies (Load sets it from the registry
// too), and the force-feedback pad's airborne flag.
int g_kbUseLatencyThreshold;
int g_kbPadActive;

// The wrecker's indexed tumbles, by the rider's clip names; CreateWrecker registers them
// in this order. The two "BackOver" entries are separate records.
struct KrustyTrickName {
    int id;
    char name[32];
};
static KrustyTrickName s_KrustyTricks[6] = {
    {0, "BackOver"}, {1, "Endo"}, {2, "Kahuna"}, {3, "BackOver"}, {4, "LeftOver"}, {5, "RightOver"},
};

// The trick clip lengths in seconds. UpdateRiderPose clamps trickClipTime to them and
// PickTrick sets an AI rider's hold time from them.
static float s_kbTrickLength[16] = {
    1.6111f, 1.3f, 2.2666f, 2.3333f, 1.6667f, 1.5f, 2.3333f, 2.4f,
    1.7222f, 1.8f, 1.7647f, 2.3333f, 2.1333f, 2.1333f, 1.9375f, 1.7222f };

// PickTrick's rows, longest time first: for a jump longer than minTime, the tricks that
// fit (allCount of them; the first firstCount are the first group, the rest the second).
struct KbTrickRow {
    float minTime;
    int allCount;
    int firstCount;
    int secondCount;
    int tricks[16];
};
static KbTrickRow s_kbAiTrickRows[12] = {
    {2.4000001f, 16, 8, 8, {0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15}},
    {2.3333001f, 15, 7, 8, {0, 1, 2, 3, 4, 5, 6, 8, 9, 10, 11, 12, 13, 14, 15, 0}},
    {2.2665999f, 12, 5, 7, {0, 1, 2, 4, 5, 8, 9, 10, 12, 13, 14, 15, 0, 0, 0, 0}},
    {2.1333001f, 11, 4, 7, {0, 1, 4, 5, 8, 9, 10, 12, 13, 14, 15, 0, 0, 0, 0, 0}},
    {1.9375f, 8, 4, 4, {0, 1, 4, 5, 8, 9, 10, 14, 15, 0, 0, 0, 0, 0, 0, 0}},
    {1.8f, 9, 4, 5, {0, 1, 4, 5, 8, 9, 10, 15, 0, 0, 0, 0, 0, 0, 0, 0}},
    {1.7647001f, 7, 4, 3, {0, 1, 4, 5, 8, 10, 15, 0, 0, 0, 0, 0, 0, 0, 0, 0}},
    {1.7222000f, 6, 4, 2, {0, 1, 4, 5, 8, 15, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0}},
    {1.6667000f, 4, 4, 0, {0, 1, 4, 5, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0}},
    {1.6111000f, 3, 3, 0, {0, 1, 5, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0}},
    {1.5f, 2, 2, 0, {1, 5, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0}},
    {1.3f, 1, 1, 0, {1, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0}},
};

// The clip frame after which a trick can be held, for the next two frames (t + 1 and
// t + 2). A chained trick (motionIndex 16 + trick) reads entries 16..31.
//! retail-quirk: chained tricks read past the 16 real entries; these copy what follows -> BUILDING.md#chained-trick-frame-overread
static int s_kbTrickFrame[32] = {
    14, 16, 17, 18, 11, 14, 17, 18, 15, 17, 15, 18, 15, 15, 17, 16,
    1,                                                  // s_kbTimeTo60Armed
    0,                                                  // pad
    0x00558f4c, 0,                                      // the type descriptor: vftable, spare
    0x56413f2e, 0x7375724b, 0x69427974, 0x4040656b,     // ".?AVKrustyBike@@"
    0,                                                  // NUL and pad
    0x65646952, 0x726f4d72, 0x6d2e6870, 0x00006662,     // "RiderMorph.mbf"
    0x65746e49, 0x6c6f7072, 0x00657461 };

// The debug overlay's "TimeTo60" stopwatch (Tick).
static int s_kbTimeTo60Armed = 1;
static float s_kbTimeTo60;
static float s_kbLastTimeTo60;

// The trick an AI rider does in a jump of `t` seconds. The first row whose time is below t
// gives the choice: `group` 0 draws from all its tricks, 1 from the first group, 2 from the
// second (the first when the second is empty). An AI rider also gets a hold time from the
// slack the clip leaves, and the pick fails when that slack is under 0.1 s. Returns 1 with
// *out the trick, else 0.
//! codegen: the random factor parenthesised, hold named, the body nested under row >= 0 -> KRUSTYBIKE.md#picktrick
int KrustyBike::PickTrick(int* out, float t, int group)
{
    int row = -1;
    int i;
    for (i = 0; i < 12; i++) {
        if (t > s_kbAiTrickRows[i].minTime) {
            row = i;
            break;
        }
    }
    if (row >= 0) {
        int first = 0;
        int count;
        switch (group) {
        case 0:
            count = s_kbAiTrickRows[row].allCount;
            break;
        case 1:
            count = s_kbAiTrickRows[row].firstCount;
            break;
        case 2:
            if (s_kbAiTrickRows[row].secondCount == 0) {
                count = s_kbAiTrickRows[row].firstCount;
            } else {
                first = s_kbAiTrickRows[row].firstCount;
                count = s_kbAiTrickRows[row].secondCount;
            }
            break;
        default:
            return 0;
        }
        int index;
        FloatToIntFistp((rand() * (1.0f / 32768.0f)) * count - 0.5f, &index);
        int trick = s_kbAiTrickRows[row].tricks[index + first];
        *out = trick;
        if (aiKind) {
            float slack = t - s_kbTrickLength[trick];
            if (slack < 0.1f)
                return 0;
            float hold = rand() * (1.0f / 32768.0f);
            aiTrickHoldLeft = hold * slack * 0.8f;
        }
        return 1;
    }
    return 0;
}


// Clears the trick in progress: its points, multiplier, times and latches.
void KrustyBike::ResetTrickState()
{
    trickMultiplier = 1.0f;
    trickPoints = 0;
    trickClipTime = 0;
    trickHoldTime = 0;
    chainedTrickTime = 0;
    landingLatched = 0;
    motionCompleted = 0;
    trickLandTimer = 0;
    trickCount = 0;
    field_0x1534 = 0;
    trickPoseHeld = 0;
    trickChained = 0;
    field_0x15e5 = 0;
}

// Starts trick `idx`: the rider and the bike play its clips from riderTrickMotions and
// bikeTrickMotions ("BarKneel" first) from the start.
void KrustyBike::StartTrick(int idx)
{
    EndMotion();
    motionActive = 1;
    motionCompleted = 0;
    motionJustStarted = 1;
    trickClipTime = 0;
    chainedTrickTime = 0;
    trickHoldTime = 0;
    motionIndex = (char)idx;
    riderCharacter->SetMotion(reinterpret_cast<Motion*>(riderTrickMotions[idx]));
    riderCharacter->motionTime = 0;
    D3DIMSoultreeCharacter::SetMotion((Motion*)bikeTrickMotions[idx]);
    motionTime = 0;
}

// Chains trick `idx` into its Alt clips (riderAltTrickMotions and bikeAltTrickMotions),
// banking the clip time so far in chainedTrickTime.
void KrustyBike::StartAltTrick(int idx)
{
    motionActive = 1;
    chainedTrickTime = trickClipTime;
    trickClipTime = 0;
    motionIndex = (char)(idx + 0x10);
    riderCharacter->SetMotion(reinterpret_cast<Motion*>(riderAltTrickMotions[idx]));
    D3DIMSoultreeCharacter::SetMotion((Motion*)bikeAltTrickMotions[idx]);
    trickChained = 1;
}

// Run once by the collision pass after a crash: the rider tumbles (crash reason 9, or
// during a trick or head turn) or plays the animated wreck for the crash direction, and the
// bike collides without him.
void KrustyBike::StartWreck()
{
    if (crashReason == 9 || motionActive) {
        wrecker->StartTumble();
    } else {
        wrecker->StartAnimatedWreck(crashDirection);
    }
    SwitchToBikeCollision();
}

// The collision pass; a ghost has none. In the tag event the local rider who touches the
// followed racer, or the ball when nobody has it, asks to be followed (the host takes the
// ball at once), and a remote bike stops there. A new crash adds random repair and injury
// damage, less for an AI rider.
int KrustyBike::ResolveSubstepCollisions(int steps)
{
    lastCollisionType = 0;
    if (isGhost) return steps;
    if (LpGame->mode.raceSettings.eventType == kEventTag) {
        TrackGameViewOwner* raceMode = LpGame->eventManager->FindRaceMode();
        if (this != raceMode->followedRacer && this == race->localRacer) {
            Vehicle* followed = raceMode->followedRacer;
            if (followed) {
                if (collisionObject->TestMeshBounds(followed->collisionObject))
                    SendFollowedRacer(this, 1);
            } else if (raceMode->ball) {
                // The tag ball is a soultree physics object.
                if (collisionObject->TestMeshBounds(
                        reinterpret_cast<SoultreePhysicsBaseObject*>(raceMode->ball)->collisionObject)) {
                    if (LpGame->LpNetworkInterface->isHost)
                        raceMode->SetFollowedRacer(this, NULL, 1);
                    else
                        SendFollowedRacer(this, 1);
                }
            }
        }
        if (isRemote) return steps;
    }
    int result = Vehicle::ResolveSubstepCollisions(steps);
    if (crashState && !prevCrashState) {
        if (aiKind) {
            repairDamage += KbRandUnit() * 0.15f;
            injuryDamage += KbRandUnit() * 0.15f;
        } else {
            repairDamage += KbRandUnit() * 0.667f;
            injuryDamage += KbRandUnit() * 0.667f;
        }
    }
    return result;
}

void KrustyBike::ApplyStaticContactImpulse(const Vec3* normal, const Vec3* relVel, const Vec3* arm,
                                     const Vec3* angScale, int eventKind, int scaleBits, float* impulseOut)
{
    if (eventKind == kOwnerVegetation) {
        race->raceSound->NotifyContactImpulse(this, 0, eventKind);
        return;
    }
    Bike::ApplyStaticContactImpulse(normal, relVel, arm, angScale, eventKind, scaleBits, impulseOut);
    if (eventKind != kOwnerGround)
        race->raceSound->NotifyContactImpulse(this, *impulseOut, eventKind);
}

void KrustyBike::ApplyBodyContactImpulse(const Vec3* normal, Vec3* velA, const Vec3* worldAngVelA,
                                     const Vec3* armA, int eventKind, float invMassB, int nodeB,
                                     const Vec3* velB, const Vec3* worldAngVelB, const Vec3* armB,
                                     Vec3* invInertiaB, Vec3* angVelB, int velBOrNull,
                                     float* impulseOut, float scale)
{
    Bike::ApplyBodyContactImpulse(normal, velA, worldAngVelA, armA, eventKind, invMassB, nodeB, velB,
                              worldAngVelB, armB, invInertiaB, angVelB, velBOrNull, impulseOut, scale);
    race->raceSound->NotifyContactImpulse(this, *impulseOut, eventKind);
}

// The hit callbacks Load installs on both of the bike's collision objects: the first when
// the bike hits something, the second when something hits it. The first records the other
// party's kind and passes the hit to ApplyCollisionEvent, with a crash test when the bike
// can crash and the kind is not 0x3e8. A spawn-protected or finished bike only takes kinds
// 0x66 and 0x6a; another bike (0x64) that is spawn protected or finished, and a wrecker
// (0x65), are ignored.
void KrustyCollisionCallbackA(CollisionObject* self, CollisionObject* other)
{
    KrustyBike* bike = (KrustyBike*)self->ownerObject;
    int kind = other->ownerType;
    bike->lastCollisionType = kind;
    if ((bike->IsSpawnProtected() || bike->hasFinished) && kind != kOwnerUnknown102 && kind != kOwnerCourseObject)
        return;
    if (kind == kOwnerBike) {
        KrustyBike* otherBike = (KrustyBike*)other->ownerObject;
        if (otherBike->IsSpawnProtected() || otherBike->hasFinished)
            return;
    } else if (kind == kOwnerWrecker) {
        return;
    }
    bike->ApplyCollisionEvent(bike->CanCrash() && kind != kOwnerVegetation, kind, other);
}

// The second ignores hits on a spawn-protected, remote or finished bike and from other
// bikes and wreckers; a character (0x2711) or a car (0x69) first pushes the bike out by
// its contact offset. The rest goes on to the first.
void KrustyCollisionCallbackB(CollisionObject* self, CollisionObject* other)
{
    KrustyBike* bike = (KrustyBike*)self->ownerObject;
    int kind = other->ownerType;
    if (bike->IsSpawnProtected())
        return;
    if (bike->isRemote)
        return;
    if (bike->hasFinished)
        return;
    if (kind == kOwnerBike || kind == kOwnerWrecker)
        return;
    if (kind == kOwnerCharacter) {
        Vec3* pos = &bike->position;
        Vec3* offset = (Vec3*)other->contactRecord;
        pos->x = pos->x + offset->x;
        pos->y = offset->y + pos->y;
        pos->z = offset->z + pos->z;
        bike->modelNode->SetPosition(*pos);
        bike->collisionObject->UpdatePlacement();
    } else if (kind == kOwnerCar) {
        Vec3* pos = &bike->position;
        Vec3* offset = (Vec3*)other->contactRecord;
        pos->x = offset->x + pos->x;
        pos->y = offset->y + pos->y;
        pos->z = offset->z + pos->z;
        bike->modelNode->SetPosition(*pos);
        bike->collisionObject->UpdatePlacement();
    }
    KrustyCollisionCallbackA(self, other);
}

int KrustyBike::ClassifyOutOfBounds(int grounded)
{
    if (grounded && LpGame->mode.raceSettings.eventType != kEventSupercross) {
        float lo = terrainScale * 105.0f;
        if (position.x < lo)
            return 1;
        SceneEnvironment* environment = track->environment;
        if ((environment->terrainWidth * 256.0f - 105.0f) * terrainScale < position.x)
            return 2;
        if (position.z < lo)
            return 3;
        if ((environment->terrainBreadth * 256.0f - 105.0f) * terrainScale < position.z)
            return 4;
    }
    return 0;
}

// Starts the bike's race over: after Vehicle's reset the lap, gate, finish and score
// records, the pose latches and the AI's requests are cleared, and the race status goes
// back to the start (the race's start probe, else the track's start node) with the first
// gate next. The network and replay timers restart.
void KrustyBike::SnapshotRespawnPose()
{
    Vehicle::SnapshotRespawnPose();
    onTrack = 1;
    offTrackTime = 0;
    lapCount = 0;
    prevLapCount = 0;
    gatesPassed = 0;
    lastLapTime = 0;
    lapStartTime = 0;
    timeBehindLeader = 0;
    finishPosition = 0;
    hasFinished = 0;
    fastestLap = 0;
    totalRunningTime = 0;
    largestStuntPoints = 0;
    totalTrickTime = 0;
    bestTagRun = 0;
    totalTagRun = 0;
    field_0x794 = 0;
    field_0x798 = 0;
    score = 0;
    poseParamLatched = 0;
    poseLeanBlendLatched = 0;
    latchedPoseParam = 0;
    latchedPoseLeanBlend = 0;
    aiThrottleRequest = 0;
    aiBrakeRequest = 0;
    lapGate = 0;
    forceGatePass = 0;
    nextLapGate = 1;
    if (statusNode) {
        Track* track = race->raceTrack;
        if (track) {
            if (race->hasStartProbe) {
                statusNode->progressPos.node = race->startProbe.trackPos.node;
                statusNode->progressPos.segment = race->startProbe.trackPos.segment;
                statusNode->progressPos.t = race->startProbe.trackPos.t;
            } else {
                statusNode->progressPos.node = track->startNode;
                statusNode->progressPos.segment = race->raceTrack->startNode->firstSegment;
                statusNode->progressPos.t = 0;
            }
            statusNode->placedPos = statusNode->progressPos;
        }
        statusNode->nextGate = race->gateList;
        statusNode->goalDistance = 0;
        statusNode->gateDistance = 0;
        statusNode->progressStep = 0;
        statusNode->progressTotal = 0;
        statusNode->lapOffset = 0;
        statusNode->previousPosition = Vector3(0.0f, 0.0f, 0.0f);
        statusNode->currentPosition = Vector3(0.0f, 0.0f, 0.0f);
    }
    netState.timer = LpGame->fullNetPacketIntervalSeconds;
    shortMessageTimer = LpGame->shortNetPacketIntervalSeconds;
    stallHoldTimer = 0;
    recordState.timer = 1.7014117e38f;
}

int KrustyBike::ResetToPlacement(const Vec3* newPosition, const Vec3* newForward, const Vec3* newUp,
                                     const Vec3* settleUp, int keepPlacement, float extraWeight)
{
    int result = Bike::ResetToPlacement(newPosition, newForward, newUp, settleUp, keepPlacement, extraWeight);
    lastFramePosition = position;
    wrecker->skipProbeEffects = 1;
    return result;
}

// The nearest other bike still in the race, measured on the ground plane; *outDistance,
// when given, gets the distance.
KrustyBike* KrustyBike::FindNearestRival(float* outDistance)
{
    int cursor = 0;
    KrustyBike* candidate =
        race->NextBike(&cursor);
    while (candidate && candidate->outOfRace)
        candidate = race->NextBike(&cursor);
    KrustyBike* best = NULL;
    float bestSq = 3.4028235e38f;
    while (candidate) {
        if (candidate != this) {
            float dx = candidate->position.x - position.x;
            float dz = candidate->position.z - position.z;
            float sq = dx * dx;
            sq += dz * dz;
            if (sq < bestSq) {
                bestSq = sq;
                best = candidate;
            }
        }
        candidate = race->NextBike(&cursor);
        while (candidate && candidate->outOfRace)
            candidate = race->NextBike(&cursor);
    }
    if (outDistance)
        *outDistance = FastSqrt(bestSq);
    return best;
}

// The rider looks back at the nearest rival. When the rival's bearing from the heading
// (savedYaw), wrapped to +-pi, is more than 0.698 rad off the axis, the head turn starts
// (motionIndex -1, played by UpdateRiderPose), aimed at the bearing clamped to +-2.7.
//! codegen: the bearing's cast takes a parenthesised operand -> KRUSTYBIKE.md#lookbackatnearestrival
void KrustyBike::LookBackAtNearestRival()
{
    nearestRival = FindNearestRival(NULL);
    if (!nearestRival)
        return;
    Vec3 toRival = nearestRival->position - position;
    float angle = (float)(atan2(toRival.x, toRival.z)) - savedYaw;
    if (angle < -3.14159274f)
        angle += 6.28318548f;
    else if (angle > 3.14159274f)
        angle -= 6.28318548f;
    rivalBearing = angle;
    if (angle < 0)
        angle = -angle;
    if (angle <= 0.698f)
        return;
    EndMotion();
    motionCompleted = 0;
    motionActive = 1;
    motionJustStarted = 1;
    headTurningToRival = 1;
    motionIndex = (char)0xff;
    if (rivalBearing > 2.7f) {
        rivalBearing = 2.7f;
        rivalBearingScaled = 0.7f;
    } else if (rivalBearing < -2.7f) {
        rivalBearing = -2.7f;
        rivalBearingScaled = -0.7f;
    } else {
        rivalBearingScaled = (rivalBearing * 0.36963f) * 0.7f;
    }
    headTurnAngle = 0;
    riderCharacter->ApplyMotionAtPhase(riderPoseHandles[RiderPose_LookBack], 0.5f);
    D3DIMSoultreeCharacter::ApplyMotionAtPhase(bikePoseHandles[RiderPose_LookBack], 0.5f);
}

// The pose code's clamps.
//! codegen: these three; KbAtLeast tests x > lo, which branches to the shared lower-bound exit -> KRUSTYBIKE.md#selectriderpose
static inline float KbAtLeast(float x, float lo)
{
    return max(x, lo);
}

static inline float KbAtMost(float x, float hi)
{
    return x >= hi ? hi : x;
}

static inline float KbRange(float x, float lo, float hi)
{
    return KbAtMost(KbAtLeast(x, lo), hi);
}

// Bike's choice of the rider's pose, with KrustyBike's changes. A bike in the fixed steer
// pose takes the first turn pose, with the steering mapped straight to poseParam. A local
// rider in the air, uncrashed, with both wheels more than 2.5 clear of the ground starts a
// trick (control 6 or 7, by the stick's direction) or, during a crossover, looks back at
// the nearest rival (control 9). There is no lean pose: backing up selects the BackUp pose.
// The crossover smoother chases crossupScale times the steering, clamped to [-1, 1].
//! nonmatching -> KRUSTYBIKE.md#selectriderpose
void KrustyBike::SelectRiderPose(float t)
{
    if (IsRiderPoseLocked())
        return;

    int idx;
    if (*(int*)pad_0x5B8) {
        poseBlend = 1.0f;
        poseState = RiderPose_Turn1U;
        poseIndex = RiderPose_Turn1D;
        poseLeanBlend = 0.0f;
        if (controlInput.x < 0.0f) {
            poseParam = KbRange(controlInput.x * -0.25f, 0.0f, 0.25f);
        } else {
            poseParam = KbRange(controlInput.x * 0.25f + 0.5f, 0.5f, 0.75f);
        }
        return;
    }

    if (!aiKind && !isRemote && !isGhost && airborne && !crashState
        && frontWheel->penetration < -2.5f && rearWheel->penetration < -2.5f) {
        if (QueryControlInput(9, 0x3f) && crossoverPose) {
            LookBackAtNearestRival();
            return;
        }
        int first = QueryControlInput(6, 0x3f);
        int second = QueryControlInput(7, 0x3f);
        if (first || second) {
            int direction = ClassifyInputDirection();
            if (direction != -1) {
                StartTrick(direction + (first ? 0 : 8));
                return;
            }
        }
    }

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
        if (rearWheel->slipSpeed > 14.0f) {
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
        } else if (backingUp) {
            poseIndex = RiderPose_BackUpTop;
            poseState = 5;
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
        // advance the smoothed value toward the scaled input, limited by its rate
        float target = KbRange(crossupScale * controlInput.x, -1.0f, 1.0f);
        BikeA644* smoother = poseSmoother;
        float change = target - *(float*)&smoother->smoothedValue;
        if (change < 0.0f)
            change = KbAtLeast(change, smoother->maxFall);
        else
            change = KbAtMost(change, smoother->maxRise);
        float step = KbAtMost(t, smoother->smoothTime);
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
                    poseParam = KbRange(controlInput.x * -0.25f, 0.0f, 0.25f);
                } else {
                    poseParam = KbRange(controlInput.x * -0.25f, 0.0f, 0.25f);
                }
            } else {
                if (controlInput.x > 0.9f) {
                    steerPoseState = 4;
                    poseParam = KbRange(controlInput.x * 0.25f + 0.5f, 0.5f, 0.75f);
                } else {
                    poseParam = KbRange(controlInput.x * 0.25f + 0.5f, 0.5f, 0.75f);
                }
            }
            break;
        case 2:
            if (controlInput.x > prevControlInput.x) {
                steerPoseState = 3;
                poseParam = KbRange(controlInput.x * 0.25f + 0.5f, 0.25f, 0.5f);
            } else {
                poseParam = KbRange(controlInput.x * -0.25f, 0.0f, 0.25f);
            }
            break;
        case 3:
            if (controlInput.x > -0.032f) {
                steerPoseState = 1;
                if (controlInput.x < 0.0f) {
                    poseParam = KbRange(controlInput.x * -0.25f, 0.0f, 0.25f);
                } else {
                    poseParam = KbRange(controlInput.x * 0.25f + 0.5f, 0.5f, 0.75f);
                }
            } else {
                poseParam = KbRange(controlInput.x * 0.25f + 0.5f, 0.25f, 0.5f);
            }
            break;
        case 4:
            if (controlInput.x < prevControlInput.x) {
                steerPoseState = 5;
                poseParam = KbRange((controlInput.x * -0.25f) + 1.0f, 0.75f, 1.0f);
            } else {
                poseParam = KbRange(controlInput.x * 0.25f + 0.5f, 0.5f, 0.75f);
            }
            break;
        case 5:
            if (controlInput.x < 0.032f) {
                steerPoseState = 1;
                if (controlInput.x < 0.0f) {
                    poseParam = KbRange(controlInput.x * 0.25f + 0.5f, 0.5f, 0.75f);
                } else {
                    poseParam = KbRange(controlInput.x * -0.25f, 0.0f, 0.25f);
                }
            } else {
                poseParam = KbRange((controlInput.x * -0.25f) + 1.0f, 0.75f, 1.0f);
            }
            break;
        }
    }
}

// The smaller and the larger of two values.
//! codegen: these two, nested in the crash clamp so that t goes through memory -> KRUSTYBIKE.md#updateriderpose
static inline float KbMinF(float a, float b) { return min(a, b); }
static inline float KbMaxF(float a, float b) { return max(a, b); }

// Plays the rider's and the bike's poses. A crashed bike, or one in the fixed steer pose,
// plays its steer pose (from the steering, unless it is remote or a replay). During a
// motion either a trick clip runs or the rider's head turns toward the nearest rival and
// back. A trick holds in its hold window while its button is down (an AI rider's: while its
// hold time lasts); let go with the stick pushed away from the trick, it chains into its
// Alt clip. At the finish the rider plays the Victory pose. Otherwise it is Bike's
// lean-pose blend with KrustyBike's crossover and back-up poses. The rider's model follows
// the bike's while wreckState is 0 or 1.
//! nonmatching -> KRUSTYBIKE.md#updateriderpose
void KrustyBike::UpdateRiderPose(float dt)
{
    if (crashState || *(int*)pad_0x5B8) {
        if (!isRemote && !LpGame->playingReplay) {
            float t = -(steerState->angle / steerState->maxAngle);
            t = (t + 1.0f) * 0.25f;
            t += 0.25f;
            t = KbMinF(KbMaxF(t, 0.25f), 0.75f);
            poseParam = t;
        }
        D3DIMSoultreeCharacter::ApplyMotionAtPhase(bikePoseHandles[RiderPose_LeanR02], poseParam);
        return;
    }
    if (motionActive) {
        if (motionIndex >= 0) {
            // Trick clip.
            if (motionJustStarted) {
                motionJustStarted = 0;
                riderCharacter->AdvanceMotionInterpolated(0, 0, NULL);
                AdvanceMotionInterpolated(0, 0, NULL);
            } else {
                int remote = isRemote || LpGame->playingReplay;
                int held;
                if (!aiKind && !remote && (QueryControlInput(6, 0x3f) || QueryControlInput(7, 0x3f)))
                    held = 1;
                else
                    held = 0;
                trickClipTime += dt;
                if (motionIndex < 16 && trickClipTime > s_kbTrickLength[motionIndex])
                    trickClipTime = s_kbTrickLength[motionIndex];
                if (!held && aiTrickHoldLeft == 0.0f) {
                    if (remote) {
                        if (!trickPoseHeld) {
                            if (trickPoseHeldPrev && motionIndex > 15)
                                StartAltTrick(motionIndex - 16);
                            riderCharacter->AdvanceMotionInterpolated(dt, 0, NULL);
                            AdvanceMotionInterpolated(dt, 0, NULL);
                        }
                    } else {
                        if (trickPoseHeld && motionIndex < 16 && riderAltTrickMotions[motionIndex]) {
                            trickPoseHeld = 0;
                            int input = ClassifyInputDirection();
                            if (input != -1) {
                                // Chain into the Alt clip unless the input (0..7) is the trick's
                                // own direction or one of its two neighbours in the table.
                                switch (motionIndex % 8) {
                                case 0:
                                    if (input != 0 && input != 4 && input != 5)
                                        StartAltTrick(motionIndex);
                                    break;
                                case 1:
                                    if (input != 1 && input != 5 && input != 6)
                                        StartAltTrick(motionIndex);
                                    break;
                                case 2:
                                    if (input != 2 && input != 6 && input != 7)
                                        StartAltTrick(motionIndex);
                                    break;
                                case 3:
                                    if (input != 3 && input != 4 && input != 7)
                                        StartAltTrick(motionIndex);
                                    break;
                                case 4:
                                    if (input != 4 && input != 0 && input != 3)
                                        StartAltTrick(motionIndex);
                                    break;
                                case 5:
                                    if (input != 5 && input != 0 && input != 1)
                                        StartAltTrick(motionIndex);
                                    break;
                                case 6:
                                    if (input != 6 && input != 1 && input != 2)
                                        StartAltTrick(motionIndex);
                                    break;
                                case 7:
                                    if (input != 7 && input != 2 && input != 3)
                                        StartAltTrick(motionIndex);
                                    break;
                                }
                            }
                            riderCharacter->AdvanceMotionInterpolated(dt, 0, NULL);
                            AdvanceMotionInterpolated(dt, 0, NULL);
                        } else {
                            trickPoseHeld = 0;
                            riderCharacter->AdvanceMotionInterpolated(dt, 0, NULL);
                            AdvanceMotionInterpolated(dt, 0, NULL);
                        }
                    }
                } else {
                    int frame = D3DIMSoultreeCharacter::currentFrame->frameIndex;
                    if (frame > s_kbTrickFrame[motionIndex] && frame < s_kbTrickFrame[motionIndex] + 3) {
                        trickPoseHeld = 1;
                        if (aiKind) {
                            aiTrickHoldLeft -= dt;
                            if (aiTrickHoldLeft < 0.0) {
                                aiTrickHoldLeft = 0;
                                trickPoseHeld = 0;
                            }
                        } else {
                            trickHoldTime += dt;
                            trickClipTime -= dt;
                        }
                    } else {
                        riderCharacter->AdvanceMotionInterpolated(dt, 0, NULL);
                        AdvanceMotionInterpolated(dt, 0, NULL);
                    }
                }
            }
        } else {
            // Head turn towards the nearest rival: headTurnAngle moves toward
            // rivalBearingScaled, rivalBearing scaled into the pose range;
            // headTurningToRival is the turn, headTurningBack the return to straight ahead.
            float look;
            if (headTurningBack) {
                // Turning back to straight ahead.
                if (rivalBearingScaled < 0.0f) {
                    headTurnAngle += dt;
                    if (headTurnAngle > 0.0f) {
                        headTurnAngle = 0;
                        motionActive = 0;
                        motionIndex = 0;
                        headTurningBack = 0;
                    }
                } else {
                    headTurnAngle -= dt;
                    if (headTurnAngle < 0.0f) {
                        headTurnAngle = 0;
                        motionActive = 0;
                        motionIndex = 0;
                        headTurningBack = 0;
                    }
                }
                look = headTurnAngle * 0.71f;
            } else if (headTurningToRival) {
                // Turning towards the target; near it, the rival's bearing is taken again.
                if (rivalBearingScaled > 0.0f) {
                    float head = headTurnAngle + dt;
                    headTurnAngle = head;
                    if (head > rivalBearingScaled) {
                        headTurningToRival = 0;
                        headTurnAngle = 0.24f;
                        look = rivalBearing * 0.1837f;
                    } else if (rivalBearingScaled - 0.1f < head) {
                        Vec3 toRival = nearestRival->position - position;
                        float angle = (float)(atan2(toRival.x, toRival.z)) - savedYaw;
                        if (angle < -3.14159274f)
                            angle += 6.28318548f;
                        else if (angle > 3.14159274f)
                            angle -= 6.28318548f;
                        float target = (angle * 0.36963f) * 0.7f;
                        if (angle < rivalBearing) {
                            if (head > target) {
                                // Passed the new target: hold the head where it is.
                                headTurnAngle = 0.24f;
                                headTurningToRival = 0;
                                rivalBearing = head * 3.864687f;
                            } else {
                                rivalBearing = angle;
                                rivalBearingScaled = target;
                            }
                        } else if (angle > 2.7f) {
                            rivalBearing = 2.7f;
                            rivalBearingScaled = 0.7f;
                        } else {
                            rivalBearing = angle;
                            rivalBearingScaled = target;
                        }
                        look = headTurnAngle * 0.71f;
                    } else {
                        look = head * 0.71f;
                    }
                } else if (rivalBearingScaled < 0.0f) {
                    float head = headTurnAngle - dt;
                    headTurnAngle = head;
                    if (head < rivalBearingScaled) {
                        headTurningToRival = 0;
                        headTurnAngle = 0.24f;
                        look = rivalBearing * 0.1837f;
                    } else if (rivalBearingScaled + 0.1f > head) {
                        Vec3 toRival = nearestRival->position - position;
                        float angle = (float)(atan2(toRival.x, toRival.z)) - savedYaw;
                        if (angle < -3.14159274f)
                            angle += 6.28318548f;
                        else if (angle > 3.14159274f)
                            angle -= 6.28318548f;
                        float target = (angle * 0.36963f) * 0.7f;
                        if (angle > rivalBearing) {
                            if (head < target) {
                                // Passed the new target: hold the head where it is.
                                headTurnAngle = 0.24f;
                                headTurningToRival = 0;
                                rivalBearing = head * 3.864687f;
                            } else {
                                rivalBearing = angle;
                                rivalBearingScaled = target;
                            }
                        } else if (angle < -2.7f) {
                            rivalBearing = -2.7f;
                            rivalBearingScaled = -0.7f;
                        } else {
                            rivalBearing = angle;
                            rivalBearingScaled = target;
                        }
                        look = headTurnAngle * 0.71f;
                    } else {
                        look = head * 0.71f;
                    }
                } else {
                    headTurningToRival = 0;
                    headTurnAngle = 0.24f;
                    look = rivalBearing * 0.1837f;
                }
            } else {
                // Holding: once the hold time runs out, turn back from the current bearing.
                headTurnAngle -= dt;
                if (headTurnAngle < 0.0f) {
                    headTurningBack = 1;
                    rivalBearingScaled = headTurnAngle = (rivalBearing * 0.36963f) * 0.7f;
                    look = headTurnAngle * 0.71f;
                } else {
                    look = rivalBearing * 0.1837f;
                }
            }
            float pose = look + 0.5f;
            riderCharacter->ApplyMotionAtPhase(riderPoseHandles[RiderPose_LookBack], pose);
            D3DIMSoultreeCharacter::ApplyMotionAtPhase(bikePoseHandles[RiderPose_LookBack], pose);
        }
    } else if (hasFinished == 2) {
        // The end pose (riderPoseHandles[RiderPose_Victory]) once the rider character is ready.
        if (riderCharacter->motionStopped) {
            riderCharacter->SetMotion(reinterpret_cast<Motion*>(riderPoseHandles[RiderPose_Victory]));
            riderCharacter->motionTime = 0;
            hasFinished++;
        } else {
            riderCharacter->AdvanceMotionInterpolated(dt, 0, NULL);
        }
        if (hasFinished > 2) {
            if (crossoverPose)
                EndMotion();
            motionCompleted = 0;
        }
    } else {
        int cnt = poseState;
        int idx = poseIndex;
        int next;
        int other;
        int blend;
        if (crossoverPose) {
            next = idx + 1;
            if (next > RiderPose_CrosOv3)
                next = RiderPose_CrosOv3;
            blend = 0;
        } else if (idx > RiderPose_LeanR03) {
            next = idx + 2;
            if (idx == RiderPose_Wheelie) {
                next = idx;
                blend = 0;
            } else {
                other = cnt + 2;
                if (other > RiderPose_Wheelie)
                    other = RiderPose_Wheelie;
                blend = 1;
            }
        } else {
            other = cnt + 2;
            next = idx + 1;
            if (other > RiderPose_Turn3U)
                other = RiderPose_Turn3U;
            blend = 1;
        }
        float inverseBlend = 1.0f - poseBlend;
        if (idx > RiderPose_LeanR03)
            blend = 0;
        if (poseIndex == RiderPose_BackUpTop) {
            if (backUpPhase < 0.45f) {
                float lean = forwardSpeed;
                if (lean < 0.0f)
                    lean = -lean;
                float minimum = dt * 0.55371f;
                float rate = lean * dt * 0.55371f;
                backUpPhaseRate = max(rate, minimum);
            }
            backUpPhase += backUpPhaseRate;
            if (backUpPhase > 1.0f)
                backUpPhase -= 1.0f;
            riderCharacter->ApplyMotionAtPhase(riderPoseHandles[RiderPose_BackUpTop], poseParam);
            riderCharacter->ApplyMotionAtPhase(riderPoseHandles[RiderPose_BackUpBottom], backUpPhase);
        } else if (blend) {
            riderCharacter->ApplyFourMotionBlendAtPhase(riderPoseHandles[idx], riderPoseHandles[next],
                riderPoseHandles[cnt], riderPoseHandles[other], poseParam, inverseBlend, poseLeanBlend);
        } else {
            riderCharacter->ApplyMotionBlendAtPhase(riderPoseHandles[idx], riderPoseHandles[next], poseParam, inverseBlend);
        }
        if (idx >= RiderPose_CrosOv1 && idx <= RiderPose_CrosOv3) {
            D3DIMSoultreeCharacter::ApplyMotionBlendAtPhase(bikePoseHandles[idx], bikePoseHandles[next], poseParam, inverseBlend);
        } else if (poseIndex == RiderPose_BackUpTop) {
            D3DIMSoultreeCharacter::ApplyMotionAtPhase(bikePoseHandles[RiderPose_BackUpTop], poseParam);
        } else if (blend) {
            D3DIMSoultreeCharacter::ApplyFourMotionBlendAtPhase(bikePoseHandles[idx], bikePoseHandles[next],
                bikePoseHandles[cnt], bikePoseHandles[other], poseParam, inverseBlend, poseLeanBlend);
        } else {
            D3DIMSoultreeCharacter::ApplyMotionBlendAtPhase(bikePoseHandles[idx], bikePoseHandles[next], poseParam, inverseBlend);
        }
    }
    int mode = wrecker->wreckState;
    if (mode == 0 || mode == 1) {
        Matrix4 tmp;
        modelNode->GetMatrixIn(NULL, &tmp);
        riderCharacter->modelNode->SetMatrixIn(NULL, &tmp);
    }
}

void KrustyBike::ResetDynamicState(float extraWeight)
{
    Bike::ResetDynamicState(extraWeight);
    ResetTrickState();
    aiTrickHoldLeft = 0;
    headTurningToRival = 0;
    headTurningBack = 0;
    nearestRival = NULL;
    trickLandTimer = 0;
    offTrackTime = 0;
    trickPoseHeldPrev = 0;
    contactTime = 0;
}

// Converts the loader's three millisecond settings to seconds.
//! codegen: the unit's own 0.001f, not the shared constant -> KRUSTYBIKE.md#load
static const float kbSecondsPerMillisecond = 0.001f;

//! codegen: hasFullState and wrecker are set after nextLapGate -> KRUSTYBIKE.md#constructor
KrustyBike::KrustyBike(int flags) : GameObject(1), Bike(flags)
{
    plateNumber = 0x65;
    lastFramePosition = kVec3Zero;
    aiKind = 0;
    isRemote = 0;
    score = 0;
    pingTimer = 0;
    race = NULL;
    lapGate = 0;
    forceGatePass = 0;
    nextLapGate = 1;
    hasFullState = 0;
    wrecker = NULL;
    finishTimeStamp = 0;
    netId = 0;
    trickLandTimer = 0;
    driveForceScale = 1.0f;
    largestStuntPoints = 0;
    totalTrickTime = 0;
    bestTagRun = 0;
    tagRun = 0;
    totalTagRun = 0;
    ghostMod = NULL;
    debugPage = -1;
    spawnProtectForced = 0;
    spawnProtectEndPending = 0;
    isGhost = 0;
    repairDamage = 0;
    injuryDamage = 0;
    stuntEarnings = 0;
    deltaBaseVelocity = kVec3Zero;
    deltaBasePosition = kVec3Zero;
    deltaBaseAngularVelocity = kVec3Zero;
    deltaBaseRoll = 0;
    deltaBasePitch = 0;
    deltaBaseYaw = 0;
    deltaBaseTime = 0;
    rivalBearing = 0;
    aiTrickId = 0;
    lastCollisionType = 0;
    bikeCollision = NULL;
    bikeAndRiderCollision = NULL;
}

// Loads the bike and its rider through LoadBike with the garage set-up, then the trick
// clips, the two collision objects (bike and rider, and bike alone) with their hit
// callbacks, the network settings from the registry, an AI rider's ground probe and line
// offset, and the rider's morph. A ghost (kind -1) stays spawn protected and faded, with
// its collision off.
//! retail-quirk: both arms of an event test set the same aiCrashImpactLimit -> KRUSTYBIKE.md#load
GameObject* KrustyBike::Load(RenderTarget* context, const char* engineName, const char* modelPath, const char* riderModel,
                             LightManager* lights, TextureContext* textures, Vector3 startPosition, Vector3 forward,
                             Vector3 up, Terrain* terrain, ControlInterface* control, char kind,
                             unsigned char remote, BikeRace* race, const char* riderName, int a16, int netId,
                             const KbBikeSetup* setup, int gasGyroOption, int brakeGyroOption, ParticleManager* particles, Scene* scene,
                             KrustyVCR* recorder, float aiSkill, int withRider)
{
    aiAccelScale1 = 1.1f;
    aiAccelScale2 = 1.3f;
    aiAccelScale3 = 1.5f;
    trickDelay1 = 25.0f;
    trickDelay2 = 15.0f;
    trickDelay3 = 5.0f;
    trickTimer = 0;
    inputMap = control;
    this->netId = netId;
    if (kind == -1) {
        isGhost = 1;
        aiKind = 0;
    } else {
        aiKind = kind;
    }
    loaderKind = kind;
    isRemote = remote;
    memset(&netState, 0, sizeof(netState));
    netState.timer = LpGame->fullNetPacketIntervalSeconds;
    shortMessageTimer = LpGame->shortNetPacketIntervalSeconds;
    this->race = race;
    netRecorder = (KbRecorder*)recorder;
    this->aiSkill = aiSkill;
    memset(&recordState, 0, sizeof(recordState));
    recordState.timer = 1.7014117e38f;

    int localFlag;
    Vec3 points[2];
    if (!aiKind && !isRemote && !isGhost) {
        int type = LpGame->controlSetup->assignments[LpGame->controlSetup->currentDevice][4].code;
        if (type == -6 || type == -7 || type == -12 || type == -13)
            localFlag = 1;
        else
            localFlag = 0;
    } else {
        localFlag = 0;
    }

    float setupFloat;
    engineSize = 250;
    setupFloat = 0.0f;
    fourStroke = 0;
    if (setup) {
        KbBikeSetup copy = *setup;
        setupFloat = (float)copy.weight;
        engineSize = copy.engineSize;
        fourStroke = copy.fourStroke;
    }
    if (isGhost) {
        ghostMod = (KbObj128*)new(__FILE__, 1680) GhostMod1(1);
        GameObject::AppendChild((GameObject*)ghostMod, -1);
    }
    statusNode = NULL;
    LoadBike(context, engineName, modelPath, riderModel, lights,
             textures, *(Vec3*)&startPosition, *(Vec3*)&forward, *(Vec3*)&up, terrain,
             control, riderName, a16,
             setup == NULL,
             setup ? (int*)setup->eqBands : NULL,
             setup ? setup->firstBand : 0,
             setup ? setup->lastBand : 0,
             setup ? setup->bandStep : 0,
             setup ? setup->frontComp : 0,
             setup ? setup->frontDecomp : 0,
             setup ? setup->rearComp : 0,
             setup ? setup->rearDecomp : 0,
             setup ? setup->frontDamp : 0,
             setup ? setup->rearDamp : 0,
             gasGyroOption, brakeGyroOption, particles, (void*)localFlag,
             (VehicleAxis*)&LpGame->steerBinding,
             (VehicleAxis*)&LpGame->leanBinding,
             (VehicleAxis*)&LpGame->throttleBinding,
             scene, setupFloat, 0);
    if (isRemote) {
        VehicleSmoother* axis = steerAxis;
        axis->smoothedValue = 0.5f;
        axis->timeConstant = 0.42210004f;
        axis->blendFactor = 1.0f;
    }
    if (aiKind || isGhost) {
        gasGyro = 0;
        brakeGyro = 0;
    }
    airCrashTimerReload = 3.5f;
    trickClipTime = 0;
    chainedTrickTime = 0;
    trickHoldTime = 0;
    rivalBearingScaled = 0;
    headTurnAngle = 0;
    crashTimer = 0;
    states[0] = &stateBuffers[0];
    states[1] = &stateBuffers[1];
    states[2] = &stateBuffers[2];
    states[3] = &stateBuffers[3];
    memset(states[0], 0, sizeof(KbBikeNetState));
    memset(states[1], 0, sizeof(KbBikeNetState));
    memset(states[2], 0, sizeof(KbBikeNetState));
    memset(states[3], 0, sizeof(KbBikeNetState));
    stateBuffers[0].timeReceived = 0;
    stateBuffers[1].timeReceived = 0;
    stateBuffers[2].timeReceived = 0;
    stateBuffers[3].timeReceived = 0;
    interpTarget = states[1];
    interpSource = states[2];
    SnapshotRespawnPose();

    if (LpGame->mode.raceSettings.eventType != kEventStunt && LpGame->mode.raceSettings.eventType != kEventEnduro && LpGame->mode.raceSettings.eventType != kEventBaja) {
        lapStartTimes = (float*)DebugCalloc(100, sizeof(float), __FILE__, 1786);
        if (!lapStartTimes)
            return NULL;
    } else {
        lapStartTimes = NULL;
    }
    if (LpGame->mode.raceSettings.eventType == kEventBaja || LpGame->mode.raceSettings.eventType == kEventEnduro) {
        gateTimes = (float*)DebugCalloc(600, sizeof(float), __FILE__, 1794);
        if (!gateTimes)
            return NULL;
    } else {
        gateTimes = NULL;
    }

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
    crashHeading = Vec3(bodyForward.x, 0.0f, bodyForward.z);

    bikeTrickMotions[0] = (int)FindMotion("bBarKneel", 1);
    bikeTrickMotions[1] = (int)FindMotion("bSplitX", 1);
    bikeTrickMotions[2] = (int)FindMotion("bBKahuna", 1);
    bikeTrickMotions[3] = (int)FindMotion("bCordova", 1);
    bikeTrickMotions[4] = (int)FindMotion("bHeelClicker", 1);
    bikeTrickMotions[5] = (int)FindMotion("bNacNac", 1);
    bikeTrickMotions[6] = (int)FindMotion("bSuperMan", 1);
    bikeTrickMotions[7] = (int)FindMotion("bAirWalk", 1);
    bikeTrickMotions[8] = (int)FindMotion("bBarHop", 1);
    bikeTrickMotions[9] = (int)FindMotion("bSeatGrab", 1);
    bikeTrickMotions[10] = (int)FindMotion("bSaranWrap", 1);
    bikeTrickMotions[11] = (int)FindMotion("bCliffHanger", 1);
    bikeTrickMotions[12] = (int)FindMotion("bHeartAttack", 1);
    bikeTrickMotions[13] = (int)FindMotion("bTailGrab", 1);
    bikeTrickMotions[14] = (int)FindMotion("bLazyBoy", 1);
    bikeTrickMotions[15] = (int)FindMotion("bDCanCan", 1);
    bikeAltTrickMotions[0] = (int)FindMotion("bBarKneelAlt", 1);
    bikeAltTrickMotions[1] = 0;
    bikeAltTrickMotions[2] = 0;
    bikeAltTrickMotions[3] = 0;
    bikeAltTrickMotions[4] = (int)FindMotion("bHeelClickerAlt", 1);
    bikeAltTrickMotions[5] = (int)FindMotion("bNacNacAlt", 1);
    bikeAltTrickMotions[6] = (int)FindMotion("bSuperManAlt", 1);
    bikeAltTrickMotions[7] = 0;
    bikeAltTrickMotions[8] = 0;
    bikeAltTrickMotions[9] = 0;
    bikeAltTrickMotions[10] = (int)FindMotion("bSaranWrapAlt", 1);
    bikeAltTrickMotions[11] = 0;
    bikeAltTrickMotions[12] = 0;
    bikeAltTrickMotions[13] = 0;
    bikeAltTrickMotions[14] = 0;
    bikeAltTrickMotions[15] = (int)FindMotion("bDCanCanAlt", 1);
    riderTrickMotions[0] = (int)riderCharacter->FindMotion("BarKneel", 1);
    riderTrickMotions[1] = (int)riderCharacter->FindMotion("SplitX", 1);
    riderTrickMotions[2] = (int)riderCharacter->FindMotion("BKahuna", 1);
    riderTrickMotions[3] = (int)riderCharacter->FindMotion("Cordova", 1);
    riderTrickMotions[4] = (int)riderCharacter->FindMotion("HeelClicker", 1);
    riderTrickMotions[5] = (int)riderCharacter->FindMotion("NacNac", 1);
    riderTrickMotions[6] = (int)riderCharacter->FindMotion("SuperMan", 1);
    riderTrickMotions[7] = (int)riderCharacter->FindMotion("AirWalk", 1);
    riderTrickMotions[8] = (int)riderCharacter->FindMotion("BarHop", 1);
    riderTrickMotions[9] = (int)riderCharacter->FindMotion("SeatGrab", 1);
    riderTrickMotions[10] = (int)riderCharacter->FindMotion("SaranWrap", 1);
    riderTrickMotions[11] = (int)riderCharacter->FindMotion("CliffHanger", 1);
    riderTrickMotions[12] = (int)riderCharacter->FindMotion("HeartAttack", 1);
    riderTrickMotions[13] = (int)riderCharacter->FindMotion("TailGrab", 1);
    riderTrickMotions[14] = (int)riderCharacter->FindMotion("LazyBoy", 1);
    riderTrickMotions[15] = (int)riderCharacter->FindMotion("DCanCan", 1);
    riderAltTrickMotions[0] = (int)riderCharacter->FindMotion("BarKneelAlt", 1);
    riderAltTrickMotions[1] = 0;
    riderAltTrickMotions[2] = 0;
    riderAltTrickMotions[3] = 0;
    riderAltTrickMotions[4] = (int)riderCharacter->FindMotion("HeelClickerAlt", 1);
    riderAltTrickMotions[5] = (int)riderCharacter->FindMotion("NacNacAlt", 1);
    riderAltTrickMotions[6] = (int)riderCharacter->FindMotion("SuperManAlt", 1);
    riderAltTrickMotions[7] = 0;
    riderAltTrickMotions[8] = 0;
    riderAltTrickMotions[9] = 0;
    riderAltTrickMotions[10] = (int)riderCharacter->FindMotion("SaranWrapAlt", 1);
    riderAltTrickMotions[11] = 0;
    riderAltTrickMotions[12] = 0;
    riderAltTrickMotions[13] = 0;
    riderAltTrickMotions[14] = 0;
    riderAltTrickMotions[15] = (int)riderCharacter->FindMotion("DCanCanAlt", 1);

    bikeAndRiderCollision = new(__FILE__, 1918) CollisionObject(1);
    bikeAndRiderCollision->Configure(context, 1, 1, 1);
    bikeAndRiderCollision->LoadShape(modelNode->firstChild, "BikeAndRider.col");
    GameObject::AppendChild(bikeAndRiderCollision, -1);
    bikeCollision = new(__FILE__, 1924) CollisionObject(1);
    bikeCollision->Configure(context, 1, 1, 1);
    bikeCollision->LoadShape(modelNode->firstChild, "Bike.col");
    GameObject::AppendChild(bikeCollision, -1);
    bikeCollision->Disable();
    bikeAndRiderCollision->ownerType = kOwnerBike;
    bikeCollision->ownerType = kOwnerBike;
    bikeAndRiderCollision->ownerObject = this;
    bikeCollision->ownerObject = this;
    collisionObject = bikeAndRiderCollision;
    collisionObject->SnapPlacement();
    wrecker->AddIgnoredObject(bikeAndRiderCollision);
    wrecker->AddIgnoredObject(bikeCollision);
    ((CollisionHullShape*)collisionObject->shape)->sceneNode = (int)modelNode->firstChild;
    frontWheel->SetUseBroadphase(1);
    rearWheel->SetUseBroadphase(1);
    wrecker->collisionModel->SetUseBroadphase(1);
    if (isRemote) {
        if (LpGame->mode.raceSettings.riderCollision) {
            bikeCollision->onHitCallback = NULL;
            bikeCollision->onHitByCallback = NULL;
            bikeAndRiderCollision->onHitCallback = NULL;
            bikeAndRiderCollision->onHitByCallback = NULL;
        } else {
            collisionObject->Disable();
            bikeCollision->Disable();
            bikeAndRiderCollision->Disable();
        }
    } else if (LpGame->playerCount > 1 && !LpGame->mode.raceSettings.riderCollision) {
        collisionObject->Disable();
        bikeCollision->Disable();
        bikeAndRiderCollision->Disable();
    } else {
        bikeCollision->onHitCallback = KrustyCollisionCallbackA;
        bikeCollision->onHitByCallback = KrustyCollisionCallbackB;
        bikeAndRiderCollision->onHitCallback = KrustyCollisionCallbackA;
        bikeAndRiderCollision->onHitByCallback = KrustyCollisionCallbackB;
    }
    wrecker->EndWreck();
    lastFramePosition = position;
    if (isRemote) {
        VehicleSmoother* axis = steerAxis;
        axis->smoothedValue = 0.5f;
        axis->timeConstant = 0.42210004f;
        axis->blendFactor = 1.0f;
    }
    drawnAtLastPosition = 0;
    field_0x15cc = 0;
    clockOffset = 0;

    g_kbLatencyHiding = LpGame->GetRegistryInt("LatencyHiding", 1);
    g_kbRateLimiting = LpGame->GetRegistryInt("RateLimiting", 1);
    g_kbAllowWarping = LpGame->GetRegistryInt("AllowWarping", 1);
    g_kbUseLatencyThreshold = LpGame->GetRegistryInt("UseLatencyThreshold", 0);
    g_kbUseExtrapLimit = LpGame->GetRegistryInt("UseExtrapLimit", 1);
    g_kbExtrapLimit = (float)LpGame->GetRegistryInt("ExtrapLimit", 100) * kbSecondsPerMillisecond;
    g_kbLatencyThreshold = (float)LpGame->GetRegistryInt("LatencyThreshold", 500) * kbSecondsPerMillisecond;
    g_kbWarpThreshold = (float)LpGame->GetRegistryInt("WarpThreshold", 200) * kbSecondsPerMillisecond;
    g_kbUseTimeReceived = LpGame->GetRegistryInt("UseTimeReceived", 1);
    g_kbAllowNegative = LpGame->GetRegistryInt("AllowNegative", 1);
    g_kbInterpolate = LpGame->GetRegistryInt("Interpolate", 1);
    stateIntervalElapsed = 0;
    stateIntervalLength = 0;
    firstPacketLatch = 1;
    lastTimeReceived = 0;
    if (engineSize <= 125)
        engineClass = 0;
    else if (engineSize < 500)
        engineClass = 1;
    else
        engineClass = 2;

    if (aiKind) {
        aiTricksEnabled = 1;
        field_0x810 = 1;
        if (LpGame->mode.raceSettings.eventType == kEventStunt) {
            switch (LpGame->mode.difficulty) {
            case 3:
            case 4:
                aiStuntChance = this->race->aiSettings[10];
                break;
            case 1:
                aiStuntChance = this->race->aiSettings[8];
                break;
            case 2:
                aiStuntChance = this->race->aiSettings[9];
                break;
            }
        } else {
            aiStuntChance = 2.0f;
        }
        int prevTag = g_MemTagStack->Push("Collision");
        probeSegment = new(__FILE__, 2095) CollisionObject(1);
        probeSegment->Configure(renderContext, 1, 1, 0);
        probeSegment->ignoreVegetation = 1;
        GameObject::AppendChild(probeSegment, -1);
        memset(&points[0], 0, sizeof(Vec3));
        memset(&points[1], 0, sizeof(Vec3));
        points[0].y = 4.0f;
        points[1].y = -1.0f;
        probeSegment->SetMeshShape(1, points);
        probeSegment->SetIgnoreListMode(1);
        probeSegment->AddIgnoredOwner(bikeCollision);
        probeSegment->AddIgnoredOwner(bikeAndRiderCollision);
        probeSegment->AddIgnoredOwner(rearWheel);
        probeSegment->AddIgnoredOwner(frontWheel);
        g_MemTagStack->Pop(prevTag);
        startRunUpTime = 0;
        contactTime = 0;
        roamTarget.x = 3000.0f;
        roamTarget.z = 3000.0f;
        roamTarget.y = 0;
        if (LpGame->mode.raceSettings.eventType != kEventEnduro && LpGame->mode.raceSettings.eventType != kEventBaja)
            aiLineOffset = KbRandUnit() * 14.0f - 7.0f;
        else
            aiLineOffset = KbRandUnit() * 6.0f - 3.0f;
    } else {
        probeSegment = NULL;
        field_0x810 = 0;
        aiTricksEnabled = 0;
    }

    // The stunt event and the others use the same limit.
    if (LpGame->mode.raceSettings.eventType == kEventStunt)
        aiCrashImpactLimit = 100.0f;
    else
        aiCrashImpactLimit = 100.0f;
    lookAheadFrontVelocity = Vec3(0.0f, 0.0f, 0.0f);
    lookAheadRearVelocity = Vec3(0.0f, 0.0f, 0.0f);
    lookAheadFrontTravel = 0;
    lookAheadRearTravel = 0;
    frontWheel->SetIgnoreListMode(1);
    frontWheel->AddIgnoredOwner(bikeCollision);
    frontWheel->AddIgnoredOwner(bikeAndRiderCollision);
    frontWheel->AddIgnoredOwner(rearWheel);
    rearWheel->SetIgnoreListMode(1);
    rearWheel->AddIgnoredOwner(bikeCollision);
    rearWheel->AddIgnoredOwner(bikeAndRiderCollision);
    rearWheel->AddIgnoredOwner(frontWheel);
    bikeCollision->SetIgnoreListMode(1);
    bikeCollision->AddIgnoredOwner(frontWheel);
    bikeCollision->AddIgnoredOwner(rearWheel);
    bikeAndRiderCollision->SetIgnoreListMode(1);
    bikeAndRiderCollision->AddIgnoredOwner(frontWheel);
    bikeAndRiderCollision->AddIgnoredOwner(rearWheel);
    if (this->race->forceHighLod) {
        reinterpret_cast<D3DIMSoultreeObject*>(modelNode)->SetLowestLod(0);
        static_cast<D3DIMSoultreeObject*>(riderCharacter->modelNode)->SetLowestLod(0);
        reinterpret_cast<D3DIMSoultreeObject*>(modelNode)->SetLod(0);
        static_cast<D3DIMSoultreeObject*>(riderCharacter->modelNode)->SetLod(0);
    } else {
        reinterpret_cast<D3DIMSoultreeObject*>(modelNode)->SetLowestLod(1);
        static_cast<D3DIMSoultreeObject*>(riderCharacter->modelNode)->SetLowestLod(1);
        reinterpret_cast<D3DIMSoultreeObject*>(modelNode)->SetLod(1);
        static_cast<D3DIMSoultreeObject*>(riderCharacter->modelNode)->SetLod(1);
    }
    if (isGhost) {
        SetSpawnProtection(1, 0.0f, 1);
        collisionObject->Disable();
    }
    if (withRider) {
        riderCharacter->ApplyRestPose();
        riderCharacter->modelNode->SetPositionIn(NULL, Vec3(0.0f, 0.0f, 0.0f));
        Vec3 axisY(0.0f, 1.0f, 0.0f);
        Vec3 axisZ(0.0f, 0.0f, 1.0f);
        riderCharacter->modelNode->SetAxesIn(NULL, &axisZ, &axisY, 0, 1);
        MorphBastardModifier* morph = new(__FILE__, 2193) MorphBastardModifier(1);
        morph->LoadParameterFile(context, "RiderMorph.mbf", riderCharacter->modelNode);
        GameObject::AppendChild(morph, -1);
        static_cast<D3DIMSoultreeObject*>(riderCharacter->modelNode)->AddSecondModifier(morph);
    }
    UpdateRiderPose(0.001f);
    return this;
}

// Bike's wrecker with the rider's crash clips: four random falls, five hits and the six
// indexed tumbles. It ignores the wheels and pushes with a box around the bike.
void KrustyBike::CreateWrecker()
{
    Bike::CreateWrecker();
    wrecker->AddRandomAnimation((int)riderCharacter->FindMotion("Fall01", 1));
    wrecker->AddRandomAnimation((int)riderCharacter->FindMotion("Fall02", 1));
    wrecker->AddRandomAnimation((int)riderCharacter->FindMotion("Fall03", 1));
    wrecker->AddRandomAnimation((int)riderCharacter->FindMotion("Fall04", 1));
    wrecker->AddContactAnimation((int)riderCharacter->FindMotion("LeftHit", 1));
    wrecker->AddContactAnimation((int)riderCharacter->FindMotion("RightHit", 1));
    wrecker->AddContactAnimation((int)riderCharacter->FindMotion("FeetHitL", 1));
    wrecker->AddContactAnimation((int)riderCharacter->FindMotion("FeetHitR", 1));
    wrecker->AddContactAnimation((int)riderCharacter->FindMotion("HeadHit", 1));
    wrecker->AddIndexedAnimation((int)riderCharacter->FindMotion(s_KrustyTricks[0].name, 1));
    wrecker->AddIndexedAnimation((int)riderCharacter->FindMotion(s_KrustyTricks[1].name, 1));
    wrecker->AddIndexedAnimation((int)riderCharacter->FindMotion(s_KrustyTricks[2].name, 1));
    wrecker->AddIndexedAnimation((int)riderCharacter->FindMotion(s_KrustyTricks[3].name, 1));
    wrecker->AddIndexedAnimation((int)riderCharacter->FindMotion(s_KrustyTricks[4].name, 1));
    wrecker->AddIndexedAnimation((int)riderCharacter->FindMotion(s_KrustyTricks[5].name, 1));
    wrecker->AddIgnoredObject(frontWheel);
    wrecker->AddIgnoredObject(rearWheel);
    wrecker->SetPushBox(modelNode->firstChild, Vector3(0.0f, 2.0f, 0.0f), Vector3(0.5f, 1.5f, 3.0f));
}

// Frees the lap and gate time tables.
KrustyBike::~KrustyBike()
{
    if (lapStartTimes)
        DebugFree(lapStartTimes, __FILE__, 2235);
    if (gateTimes)
        DebugFree(gateTimes, __FILE__, 2238);
}

void KrustyBike::UpdateLocalCenterOfMass()
{
    Bike::UpdateLocalCenterOfMass();
    if (aiKind && frontWheelLifted)
        frontWheelLifted = 0;
}

int KrustyBike::QueryControlInput(int control, int modifier)
{
    if (!aiKind && !isRemote && !isGhost) {
        ChatOverlay* chat = race->chatOverlay;
        if (!chat || !chat->typingEnabled) {
            Bike::QueryControlInput(control, modifier);
            return inputMap->IsControlDown(control, modifier);
        }
    }
    return 0;
}

// KrustyBike's crash tests ahead of Bike's. A grounded bike past the terrain's border
// (outside supercross) is thrown back toward its middle (crash reason 12). Control 8 in
// the air, outside a trick, with both wheels more than 3.5 clear of the ground, bails the
// rider out (direction 2, reason 1). Landing during a trick is a crash (reason 9) whose
// direction depends on the speed, the front wheel and the roll rate. A spawn-protected
// bike does not crash.
int KrustyBike::EvaluateCrash(float dt, float noseOverLimit, int impact, float impulse)
{
    if (crashState) return crashState;
    if (ClassifyOutOfBounds(anyWheelInContact)) {
        SceneEnvironment* environment = track->environment;
        scratchVector = Vec3(environment->terrainWidth * terrainScale * 128.0f, 20.0f,
                             environment->terrainBreadth * terrainScale * 128.0f);
        Vec3 off = scratchVector - position;
        velocity = off * 0.055f;
        velocity.y = 120.0f;
        prevSpeed = linearSpeed = KbLength(velocity);
        float rx = rand() * (1.0f / 32768.0f);
        float ry = rand() * (1.0f / 32768.0f);
        angularVelocity = Vec3(rx, ry, 0.02f);
        crashDirection = 1;
        crashReason = 12;
        return 1;
    }
    if (!motionActive && inputMap && inputMap->IsControlDown(8, kModifierAny)) {
        if (airborne && !crashState && frontWheel->penetration < -3.5f && rearWheel->penetration < -3.5f) {
            crashDirection = 2;
            crashReason = 1;
            return 1;
        }
    }
    if (!airborne && motionActive) {
        if (frontWheel->inContact) {
            if (linearSpeed > 30.0f) crashDirection = 1;
            else if (angularVelocity.z > 0.0f) crashDirection = 4;
            else crashDirection = 5;
        } else crashDirection = 3;
        crashReason = 9;
        ResetTrickState();
        return 1;
    }
    if (IsSpawnProtected()) return 0;
    return Bike::EvaluateCrash(dt, noseOverLimit, impact, impulse);
}

// Whether the speed gained over dt stays below speedGainLimit, scaled by the difficulty
// (and, for an AI rider, by whether the event is supercross).
//! nonmatching -> KRUSTYBIKE.md#isspeedgainbelowlimit
int KrustyBike::IsSpeedGainBelowLimit(float dt)
{
    float b[2][3] = { { 4.0f, 3.25f, 2.5f }, { 3.75f, 3.25f, 2.5f } };
    float a[3] = { 1.15f, 1.05f, 1.0f };
    if (aiKind) {
        float speedGain = linearSpeed - prevSpeed;
        if (speedGain * b[LpGame->mode.raceSettings.eventType != kEventSupercross][LpGame->mode.difficulty - 1] < dt * speedGainLimit)
            return 1;
        return 0;
    }
    if (linearSpeed - prevSpeed < a[LpGame->mode.difficulty - 1] * speedGainLimit * dt)
        return 1;
    return 0;
}

void KrustyBike::ClearCrashState()
{
    UseBikeAndRiderCollision();
    for (int i = 0; i < collisionPointCount; i++) {
        KbChild* point = ((KbChild**)collisionPoints)[i];
        if (point->ownerNode)
            point->inContact = 0;
    }
    crashState = 0;
    crashTimer = 0;
    prevCrashState = 0;
    linkedVehicle = NULL;
    wrecker->EndWreck();
    steerTorque = kVec3Zero;
}

int KrustyBike::ApplyPendingRespawn(float dt)
{
    if (!respawnPending && LpGame->mode.raceSettings.raceMode && offTrackTime > 6.0f) {
        if (crashState)
            ClearCrashState();
        return 1;
    }
    return Bike::ApplyPendingRespawn(dt);
}

// The rear wheel's drive while it touches the ground. During a race the engine drives it,
// backing up with a push that falls from 360 to 0 as the back-up phase runs from 0.12 to
// 0.4762, and at half strength off the track in a race mode. The wheel's share of the
// drive is updated every time.
void KrustyBike::UpdateWheelDriveForces()
{
    Tire* wheel = rearWheel;
    if (!wheel->inContact)
        return;
    if (race->isRacing) {
        float ramp;
        if (backingUp && backUpPhase >= 0.12f && backUpPhase < 0.4762f)
            ramp = (0.4762f - backUpPhase) * (360.0f / 0.3562f);
        else
            ramp = 0;
        if (wheel->engine)
            wheel->engine->DriveForce(
                KbFloat(linearSpeed), reinterpret_cast<const Vector3*>(&wheel->rollDirection),
                KbFloat(driveForceScale), backingUp, ramp, reinterpret_cast<Vector3*>(&wheel->driveForce),
                &wheel->driveMagnitude);
        if (LpGame->mode.raceSettings.raceMode && !onTrack) {
            (Vec3&)rearWheel->driveForce *= 0.5f;
            rearWheel->driveMagnitude *= 0.5f;
        }
    }
    rearWheel->UpdateDriveShare(this);
}

Vec3 KrustyBike::ComputeDriveTorque(const Vec3* arm, const Vec3* force)
{
    if (aiKind)
        return kVec3Zero;
    return Bike::ComputeDriveTorque(arm, force);
}

// PlacementQueries.cpp's; that unit has no header (ObjectPlacement.cpp declares it the
// same way).
int PointInPlacementSquare(const CollisionVec3* point, float x, float z, float size, float scale,
                           float* minX, float* maxX, float* minZ, float* maxZ);

// Where the bike goes back on its wheels, by event. In nationals and supercross it returns
// to its respawn point (a local rider off the track outside race mode stays where he is,
// facing that point); in the stunt event it is placed near where it is, in the tag event
// near the ball or the followed racer, and in baja and enduro at the last gate it passed
// (with a respawn pending, just ahead of its respawn point). The placement query finds
// the spot.
//! nonmatching -> KRUSTYBIKE.md#findplacement
int KrustyBike::FindPlacement(int respawn, Vec3* outPosition, Vec3* outForward, Vec3* outUp, int* outKeepPlacement)
{
    int flag;
    if (LpGame->mode.GetSelectedSeries() == 3 || LpGame->mode.GetSelectedSeries() == 4)
        flag = 1;
    else
        flag = 0;
    int lim;
    if (LpGame->mode.GetSelectedSeries() == 5 || LpGame->mode.GetSelectedSeries() == 4)
        lim = 0x7fffffff;
    else
        lim = 0x66;
    unsigned char hit = 0;
    if (LpGame->mode.GetSelectedSeries() == 5)
        hit = (unsigned char)PointInPlacementSquare((const CollisionVec3*)&position, 2.0f, 2.0f, 2.0f, terrainScale, NULL, NULL, NULL, NULL);
    switch (LpGame->mode.raceSettings.eventType) {
    case kEventNationals:
    case kEventSupercross:
        if (LpGame->mode.raceSettings.raceMode || onTrack || aiKind || isGhost || respawn == 2 ||
            LpGame->mode.wreckResetOnTrack) {
            *outPosition = respawnPosition;
            *outForward = respawnHeading;
            position = *outPosition;
            // No result here: this is the last word the copy left, outPosition->z's bits.
            return *(int*)&outPosition->z;
        } else {
            Vec3 target = respawnPosition;
            *outPosition = position;
            *outForward = Vec3(target.x - outPosition->x, -outPosition->y, target.z - outPosition->z);
            float lengthSq = outForward->x * outForward->x;
            lengthSq += outForward->y * outForward->y;
            lengthSq += outForward->z * outForward->z;
            if (lengthSq == 0.0f) *outForward = kVec3Zero;
            else *outForward *= FastInvSqrt(lengthSq);
            return FindObjectPlacement(collisionObject, terrain, &position, terrainScale, flag, 0x64,
                               0x65, hit, 3.0f, 8, NULL, &respawnPosition, !respawnPending, outPosition, outForward, outUp, outKeepPlacement);
        }
    case kEventStunt: {
        const Vec3* heading = respawnPending ? &respawnHeading : &bodyForward;
        return FindObjectPlacement(collisionObject, terrain, &position, terrainScale, flag, lim, lim,
                           hit, 6.0f, 8, heading, NULL, !respawnPending, outPosition, outForward, outUp, outKeepPlacement);
    }
    case kEventTag: {
        TrackGameViewOwner* tagRacer = LpGame->tagEvent;
        const Vec3* target = NULL;
        const Vec3* heading = NULL;
        // The tag ball is a soultree physics object.
        if (tagRacer->ball) target = &reinterpret_cast<SoultreePhysicsBaseObject*>(tagRacer->ball)->position;
        else if (tagRacer->followedRacer == this) { *outForward = bodyForward; heading = &bodyForward; }
        else target = &tagRacer->followedRacer->position;
        float radius = 9.0f;
        if (LpGame->tagEvent->followedRacer != this)
            radius = 3.0f;
        return FindObjectPlacement(collisionObject, terrain, &position, terrainScale, flag, lim, lim,
                           hit, radius, 8, heading, target, !respawnPending, outPosition, outForward, outUp,
                           outKeepPlacement);
    }
    case kEventBaja:
    case kEventEnduro: {
        if (respawnPending) scratchVector = respawnPosition + respawnHeading;
        else scratchVector = ((KbTrackRec*)LpGame->bajaEnduroEvent)[lapGate + 9].position;
        return FindObjectPlacement(collisionObject, terrain, &position, terrainScale, flag, lim,
                           respawnPending ? 0x64 : 0x7fffffff, respawnPending ? 0x65 : 0x7fffffff,
                           3.0f, 8, NULL, &scratchVector, !respawnPending, outPosition, outForward, outUp, outKeepPlacement);
    }
    default:
        *outPosition = position;
        *outForward = bodyForward;
    }
    // No result here either: this is what the path leaves, outForward.
    return (int)outForward;
}

int Vehicle::UnknownVirtualSlot78()
{
    if (inputMap->IsDeviceButtonDown(3, 2, kModifierAny, 0) && !IsPovHatPressed(1))
        return 1;
    return inputMap->IsDeviceButtonDown(DIK_S, 0, kModifierAny, 0) != 0;
}

int Vehicle::UnknownVirtualSlot79()
{
    if (inputMap->IsDeviceButtonDown(4, 2, kModifierAny, 0) && !IsPovHatPressed(1))
        return 1;
    return inputMap->IsDeviceButtonDown(DIK_X, 0, kModifierAny, 0) != 0;
}

int KrustyBike::IsThrottleRequested()
{
    if (!race->isRacing && !driveDisengaged)
        return 0;
    if (aiThrottleRequest > 0.0f || (inputDevice && throttleInput > 0.33f) ||
        (QueryControlInput(4, 0x3f) && !IsPovHatPressed(engineState->throttleFraction == 0.0f)))
        return 1;
    return 0;
}

int KrustyBike::IsBrakeRequested(VehicleWheel* wheel)
{
    Tire* input = (Tire*)wheel;
    if (aiBrakeRequest > 0.0f ||
        (QueryControlInput(5, 0x3f) && !IsPovHatPressed(input->rampLevel == 0.0f)))
        return 1;
    return 0;
}

int KrustyBike::IsClutchRequested()
{
    if (!aiKind && !isRemote && !isGhost && QueryControlInput(12, 0x3f)) {
        if (!IsPovHatPressed(!driveDisengaged))
            return 1;
    }
    return 0;
}

int KrustyBike::IsReverseRequested()
{
    if (!aiKind && !isRemote && !isGhost) {
        if (forwardSpeed < 6.0f && QueryControlInput(13, 0x3f)) {
            if (!IsPovHatPressed(engineState->throttleFraction == 0.0f))
                return 1;
        }
        backUpPhase = 0;
    }
    return 0;
}

void KrustyBike::ReadControlAxes(float dt)
{
    if (aiKind) {
        UpdateAIRacingLine(dt);
        return;
    }
    aiThrottleRequest = 0;
    aiBrakeRequest = 0;
    Bike::ReadControlAxes(dt);
}

void KrustyBike::UpdateControlInput(float dt)
{
    if (crashState) {
        aiThrottleRequest = 0;
        aiBrakeRequest = 0;
    }
    Bike::UpdateControlInput(dt);
}

void KrustyBike::UpdateAirborneState(int nowAirborne)
{
    if (crashState) {
        trickLandTimer = 0;
    } else if (airborne && !nowAirborne && !landingLatched && motionCompleted && trickLandTimer <= 0.0f) {
        trickLandTimer = 0.3f;
    }
    Bike::UpdateAirborneState(nowAirborne);
}

// Message 0x13 (request: this bike touched the followed racer or ball) or 0x87 (the new followed racer, also recorded; BikeRace sets tagEvent->followedRacer from it).
void KrustyBike::SendFollowedRacer(Vehicle* racer, bool request)
{
    if (LpGame->LpNetworkInterface && !isRemote) {
        KbNetPacket pkt;
        pkt.followedRacerId = racer ? static_cast<KrustyBike*>(racer)->netId : 0;
        pkt.request = request;
        LpGame->LpNetworkInterface->Send((unsigned char)(request ? kNetFollowedRacerRequest : kNetFollowedRacer), &pkt, 12, netId, 0);
        if (!request && netRecorder && LpGame->mode.saveReplay && !LpGame->playingReplay)
            reinterpret_cast<VCRInterface*>(netRecorder)->QueueRecord(0x87, racer ? static_cast<KrustyBike*>(racer)->netId : 0, &pkt, 1);
    }
}

// Sends this bike's state as message 1 (to every peer, or into the recorder when
// `record` is set) and keeps what was sent in `state`; without a recorder, peers also get
// message 10 every two seconds in modes 0 and 4.
void KrustyBike::SendFullState(KbBikeState* state, float dt, int record)
{
    if (!LpGame->LpNetworkInterface && (!record || !netRecorder))
        return;
    KbBikeMessage message;
    message.position = position;
    message.roll = bodyRoll;
    message.pitch = bodyPitch;
    message.yaw = bodyYaw;
    message.velocity = velocity;
    message.angularVelocity = angularVelocity;
    message.angularVelocity.y += turnRate;
    message.lapCount = lapCount;
    message.gatesPassed = gatesPassed;
    message.loaderKind = loaderKind;
    message.lastLapTime = lastLapTime;
    message.fastestLap = fastestLap;
    message.timeBehindLeader = timeBehindLeader;
    message.finishPosition = finishPosition;
    message.poseIndex = poseIndex;
    message.poseState = poseState;
    message.poseParam = poseParam * 255.0f;
    message.poseLeanBlend = poseLeanBlend * 255.0f;
    message.poseBlend = poseBlend * 255.0f;
    if (motionActive) {
        if (motionIndex >= 0)
            message.motion = motionIndex + 1;
        else
            message.motion = 17;
    } else {
        message.motion = 0;
    }
    message.throttleOn = throttleOn;
    message.driveDisengaged = driveDisengaged;
    message.trickPoseHeld = trickPoseHeld;
    message.crashDirection = crashDirection;
    message.crashed = crashState;
    message.spawnProtected = IsSpawnProtected();
    message.finished = hasFinished != 0;
    message.onTrack = onTrack;
    if (LpGame->mode.raceSettings.eventType == kEventNationals || LpGame->mode.raceSettings.eventType == kEventSupercross)
        message.lapGate = (unsigned char)lapCount;
    else
        message.lapGate = lapGate;
    message.time = ReadClock();
    message.elapsedMs = (short)message.time - (short)state->time;
    if (!record) {
        if (LpGame->LpNetworkInterface)
            LpGame->LpNetworkInterface->Send(kNetRacerState, &message, sizeof(message), netId, 0);
    } else if (netRecorder) {
        reinterpret_cast<VCRInterface*>(netRecorder)->QueueRecord(1, netId, &message, sizeof(message));
    }
    state->position = position;
    state->roll = bodyRoll;
    state->pitch = bodyPitch;
    state->yaw = bodyYaw;
    state->velocity = velocity;
    state->angularVelocity = angularVelocity;
    state->angularVelocity.y += turnRate;
    state->time = message.time;
    state->velocityError = kVec3Zero;
    state->positionError = kVec3Zero;
    state->angularVelocityError = kVec3Zero;
    state->rollError = 0;
    state->pitchError = 0;
    state->yawError = 0;
    state->timer = 0;
    if (!record) {
        if (LpGame->LpNetworkInterface &&
            (!LpGame->mode.raceSettings.eventType || (LpGame->mode.raceSettings.eventType == kEventTag && LpGame->mode.raceSettings.stuntMode))) {
            pingTimer -= LpGame->frameTime;
            if (pingTimer < 0.0f) {
                KbBikePing ping;
                ping.score = score;
                ping.loaderKind = loaderKind;
                LpGame->LpNetworkInterface->Send(kNetRacerScore, &ping, sizeof(ping), netId, 0);
                pingTimer = 2.0f;
            }
        }
    } else if (netRecorder && race->scoreRecordDue) {
        KbBikePing ping;
        ping.score = score;
        ping.loaderKind = loaderKind;
        reinterpret_cast<VCRInterface*>(netRecorder)->QueueRecord(10, netId, &ping, sizeof(ping));
    }
}

// |v| < limit, the range a message 13 delta may carry: 30 for velocity and position, 2 pi
// for angular velocity and the three angles.
#define KB_DELTA_FITS(v, limit) (((v) < 0.0f ? -(v) : (v)) < (limit))

// out = a and out = a - b, component by component.
//! codegen: these two, through an out-pointer -> KRUSTYBIKE.md#sendstatedelta
static inline void KbCopy(Vec3* out, const Vec3& a)
{
    out->x = a.x;
    out->y = a.y;
    out->z = a.z;
}

static inline void KbSub(Vec3* out, const Vec3& a, const Vec3& b)
{
    out->x = a.x - b.x;
    out->y = a.y - b.y;
    out->z = a.z - b.z;
}

// Sends (or, with `record`, records) message 13: this bike's change since the last state
// as byte deltas, with the pose and flags; what the bytes lose is carried over to the next
// message. A full message 1 goes instead when a delta does not fit, a second has passed or
// the full interval is due; peers otherwise get one message every short interval.
//! nonmatching -> KRUSTYBIKE.md#sendstatedelta
void KrustyBike::SendStateDelta(float dt, int record)
{
    if (!LpGame->LpNetworkInterface && (!record || !netRecorder))
        return;
    KbBikeState* state;
    if (record) {
        state = &recordState;
        state->timer += LpGame->frameTime;
        if (state->timer > LpGame->fullRecordPacketIntervalSeconds)
            goto sendFull;
    } else {
        state = &netState;
        state->timer += LpGame->frameTime;
        shortMessageTimer += LpGame->frameTime;
        if (shortMessageTimer < LpGame->shortNetPacketIntervalSeconds)
            return;
        shortMessageTimer = 0;
        if (state->timer > LpGame->fullNetPacketIntervalSeconds)
            goto sendFull;
    }
    {
        KbBikeDeltaMessage message;
        KbBikePing ping;
        Vec3 carried;
        Vec3 diff;
        message.loaderKind = loaderKind;
        KbSub(&diff, velocity, state->velocity);
        carried = diff + state->velocityError;
        if (KB_DELTA_FITS(carried.x, 30.0f) &&
            KB_DELTA_FITS(carried.y, 30.0f) && KB_DELTA_FITS(carried.z, 30.0f)) {
            message.velocity[0] = (signed char)(carried.x * 4.2666669f);
            state->velocityError.x = carried.x - message.velocity[0] * 0.234375f;
            message.velocity[1] = (signed char)(carried.y * 4.2666669f);
            state->velocityError.y = carried.y - message.velocity[1] * 0.234375f;
            message.velocity[2] = (signed char)(carried.z * 4.2666669f);
            state->velocityError.z = carried.z - message.velocity[2] * 0.234375f;
            KbSub(&diff, position, state->position);
            carried = diff + state->positionError;
            if (KB_DELTA_FITS(carried.x, 30.0f) &&
                KB_DELTA_FITS(carried.y, 30.0f) && KB_DELTA_FITS(carried.z, 30.0f)) {
                message.position[0] = (signed char)(carried.x * 4.2666669f);
                state->positionError.x = carried.x - message.position[0] * 0.234375f;
                message.position[1] = (signed char)(carried.y * 4.2666669f);
                state->positionError.y = carried.y - message.position[1] * 0.234375f;
                message.position[2] = (signed char)(carried.z * 4.2666669f);
                state->positionError.z = carried.z - message.position[2] * 0.234375f;
                scratchVector = angularVelocity;
                scratchVector[1] += turnRate;
                KbSub(&diff, scratchVector, state->angularVelocity);
                carried = diff + state->angularVelocityError;
                if (KB_DELTA_FITS(carried.x, 6.28318548f) &&
                    KB_DELTA_FITS(carried.y, 6.28318548f) && KB_DELTA_FITS(carried.z, 6.28318548f)) {
                    message.angularVelocity[0] = (signed char)(carried.x * 20.371832f);
                    state->angularVelocityError.x = carried.x - message.angularVelocity[0] * 0.049087387f;
                    message.angularVelocity[1] = (signed char)(carried.y * 20.371832f);
                    state->angularVelocityError.y = carried.y - message.angularVelocity[1] * 0.049087387f;
                    message.angularVelocity[2] = (signed char)(carried.z * 20.371832f);
                    state->angularVelocityError.z = carried.z - message.angularVelocity[2] * 0.049087387f;
                    float angleDelta = bodyYaw - state->yaw + state->yawError;
                    if (KB_DELTA_FITS(angleDelta, 6.28318548f)) {
                        message.yaw = (signed char)(angleDelta * 20.371832f);
                        state->yawError = angleDelta - message.yaw * 0.049087387f;
                        angleDelta = bodyRoll - state->roll + state->rollError;
                        if (KB_DELTA_FITS(angleDelta, 6.28318548f)) {
                            message.roll = (signed char)(angleDelta * 20.371832f);
                            state->rollError = angleDelta - message.roll * 0.049087387f;
                            angleDelta = bodyPitch - state->pitch + state->pitchError;
                            if (KB_DELTA_FITS(angleDelta, 6.28318548f)) {
                                message.pitch = (signed char)(angleDelta * 20.371832f);
                                state->pitchError = angleDelta - message.pitch * 0.049087387f;
                                unsigned int now = ReadClock();
                                unsigned int elapsed = now - state->time;
                                if (elapsed < 1000) {
                                    if (elapsed < 0x80) {
                                        message.coarse = 0;
                                        message.count = elapsed;
                                    } else {
                                        message.coarse = 1;
                                        message.count = elapsed >> 3;
                                    }
                                    message.poseIndex = poseIndex;
                                    message.poseState = poseState;
                                    message.poseParam = poseParam * 255.0f;
                                    message.poseLeanBlend = poseLeanBlend * 255.0f;
                                    message.poseBlend = poseBlend * 255.0f;
                                    if (motionActive) {
                                        if (motionIndex >= 0)
                                            message.motion = motionIndex + 1;
                                        else
                                            message.motion = 17;
                                    } else {
                                        message.motion = 0;
                                    }
                                    message.throttleOn = throttleOn;
                                    message.driveDisengaged = driveDisengaged;
                                    message.trickPoseHeld = trickPoseHeld;
                                    message.crashDirection = crashDirection;
                                    message.crashed = crashState;
                                    message.spawnProtected = IsSpawnProtected();
                                    message.finished = hasFinished != 0;
                                    message.onTrack = onTrack;
                                    if (LpGame->mode.raceSettings.eventType == kEventNationals || LpGame->mode.raceSettings.eventType == kEventSupercross)
                                        message.lapGate = (unsigned char)lapCount;
                                    else
                                        message.lapGate = lapGate;
                                    if (!record) {
                                        if (LpGame->LpNetworkInterface)
                                            LpGame->LpNetworkInterface->Send(kNetRacerDelta, &message, sizeof(message), netId, record);
                                    } else if (netRecorder) {
                                        reinterpret_cast<VCRInterface*>(netRecorder)->QueueRecord(13, netId, &message, sizeof(message));
                                    }
                                    state->position = position;
                                    state->roll = bodyRoll;
                                    state->pitch = bodyPitch;
                                    state->yaw = bodyYaw;
                                    state->velocity = velocity;
                                    KbCopy(&state->angularVelocity, angularVelocity);
                                    state->angularVelocity.y += turnRate;
                                    state->time = now;
                                    if (!record) {
                                        if (LpGame->LpNetworkInterface &&
                                            (!LpGame->mode.raceSettings.eventType || (LpGame->mode.raceSettings.eventType == kEventTag && LpGame->mode.raceSettings.stuntMode))) {
                                            pingTimer -= LpGame->frameTime;
                                            if (pingTimer < 0.0f) {
                                                ping.score = score;
                                                ping.loaderKind = loaderKind;
                                                LpGame->LpNetworkInterface->Send(kNetRacerScore, &ping, sizeof(ping), netId, 0);
                                                pingTimer = 2.0f;
                                            }
                                        }
                                    } else if (netRecorder && race->scoreRecordDue) {
                                        ping.score = score;
                                        ping.loaderKind = loaderKind;
                                        reinterpret_cast<VCRInterface*>(netRecorder)->QueueRecord(10, netId, &ping, sizeof(ping));
                                    }
                                    return;
                                }
                            }
                        }
                    }
                }
                SendFullState(state, LpGame->frameTime, record);
                return;
            }
            SendFullState(state, LpGame->frameTime, record);
            return;
        }
    }
sendFull:
    SendFullState(state, LpGame->frameTime, record);
}

// Adds message 13's byte deltas to the decoded network state (the deltaBase members) and
// copies the result into *state.
void KrustyBike::ApplyStateDelta(const KbNetDelta* delta, KbNetState* state)
{
    Vec3 d0(delta->velocity[0] * 0.234375f, delta->velocity[1] * 0.234375f, delta->velocity[2] * 0.234375f);
    Vec3 d1(delta->position[0] * 0.234375f, delta->position[1] * 0.234375f, delta->position[2] * 0.234375f);
    Vec3 d2(delta->angularVelocity[0] * 0.049087387f, delta->angularVelocity[1] * 0.049087387f, delta->angularVelocity[2] * 0.049087387f);
    deltaBaseVelocity += d0;
    deltaBasePosition += d1;
    deltaBaseAngularVelocity += d2;
    deltaBaseRoll += delta->angles[0] * 0.049087387f;
    deltaBasePitch += delta->angles[1] * 0.049087387f;
    deltaBaseYaw += delta->angles[2] * 0.049087387f;
    int step;
    if (delta->step & 1)
        step = (delta->step >> 1) * 8;
    else
        step = delta->step >> 1;
    state->step = step;
    deltaBaseTime += state->step;
    state->time = deltaBaseTime;
    state->velocity = deltaBaseVelocity;
    state->position = deltaBasePosition;
    state->angularVelocity = deltaBaseAngularVelocity;
    state->roll = deltaBaseRoll;
    state->pitch = deltaBasePitch;
    state->yaw = deltaBaseYaw;
    state->motionFlags = delta->motionFlags;
    state->poseBytes = delta->poseBytes;
}

// Pose values travel as bytes, 0..255.
#define KB_BYTE_SCALE (1.0f / 255.0f)

// |x| for the pose byte deltas.
//! codegen: a conditional negate, not the abs intrinsic -> KRUSTYBIKE.md#interpolatenetworkstate
#define KB_ABS(x) ((x) < 0 ? -(x) : (x))

// Whether a change is rate limited rather than warped: dist2, the squared change in units
// of the rate limit, is more than one frame's worth and below the warp threshold (seconds).
static inline int KbWithinWarpBand(float dist2, float frame, float warp)
{
    return dist2 > frame * frame && dist2 < warp * warp;
}

// The same band for a change against a squared limit.
//! codegen: divides inside, so limitSq is stored before the AllowWarping test -> KRUSTYBIKE.md#interpolatenetworkstate
static inline int KbWithinWarpBandOf(float dist2, float limitSq, float frame, float warp)
{
    return dist2 / limitSq > frame * frame && dist2 / limitSq < warp * warp;
}

// The update of a bike driven by received states (states[0] newest): a remote player's, a
// replay's or a ghost's. It interpolates between the two states around the current time
// (g_kbInterpolate) or extrapolates the newest one, with optional latency hiding, rate
// limiting and warping of the velocity and position; then takes over the state's pose, lap
// and crash flags and does a step's physics bookkeeping. dt is unused. copyRaceProgress
// also takes the laps, gates and finish from the state (a replay or a ghost); without it a
// bike whose states have stopped coming is spawn protected.
//! nonmatching -> KRUSTYBIKE.md#interpolatenetworkstate
void KrustyBike::InterpolateNetworkState(float dt, int copyRaceProgress)
{
    Vec3 step;
    Vec3 delta;
    Vec3 savedPos;
    Vec3 localFwd;
    Vec3 localUp;
    float ratio;
    float dist2;
    float len;
    int reset;

    justLanded = 0;
    justReset = 0;
    reset = 0;
    if (LpGame->frameTime <= 0.0f)
        return;
    // the newest state that is old enough to be complete (3 in a replay)
    int newest = LpGame->playingReplay ? 3 : 2;
    if (states[newest]->position.x != 0.0f && states[newest]->position.y != 0.0f &&
        states[newest]->position.z != 0.0f) {
        if (LpGame->playingReplay == 0 && LpGame->mode.raceSettings.raceMode != kRaceModeGhostRace) {
            if (lastTimeReceived != states[0]->timeReceived) {
                lastTimeReceived = states[0]->timeReceived;
                if (firstPacketLatch == 0) {
                    firstPacketLatch = 1;
                } else {
                    stateIntervalLength = (float)(states[1]->time - states[2]->time) * 0.001f;
                    interpTarget = states[1];
                    interpSource = states[2];
                    while (stateIntervalElapsed > stateIntervalLength && stateIntervalLength > 0.0f)
                        stateIntervalElapsed -= stateIntervalLength;
                    if (stateIntervalElapsed < 0.0f)
                        stateIntervalElapsed = 0.0f;
                }
            }
            if (stateIntervalElapsed > stateIntervalLength) {
                if (firstPacketLatch == 1) {
                    firstPacketLatch = 0;
                    while (stateIntervalElapsed > stateIntervalLength && stateIntervalLength > 0.0f)
                        stateIntervalElapsed -= stateIntervalLength;
                    stateIntervalLength = (float)(states[0]->time - states[1]->time) * 0.001f;
                    interpTarget = states[0];
                    interpSource = states[1];
                } else {
                    stateIntervalElapsed = stateIntervalLength;
                }
            }
        } else {
            // replay: the race clock, less a fixed lag, picks the state interval
            if (LpGame->mode.raceSettings.raceMode == kRaceModeGhostRace) {
                float adj;
                stateIntervalElapsed = (this->race->replayTime - 0.17f) - (float)states[2]->time * 0.001f;
                adj = this->race->replayTime - 0.17f;
                if (adj > (float)states[0]->time * 0.001f && this->race->lastRecordKind == -2) {
                    stateIntervalElapsed = stateIntervalLength;
                } else if (adj > (float)states[1]->time * 0.001f) {
                    stateIntervalLength = (float)(states[0]->time - states[1]->time) * 0.001f;
                    stateIntervalElapsed -= (float)(states[1]->time - states[2]->time) * 0.001f;
                    interpTarget = states[0];
                    interpSource = states[1];
                } else {
                    stateIntervalLength = (float)(states[1]->time - states[2]->time) * 0.001f;
                    interpTarget = states[1];
                    interpSource = states[2];
                }
            } else {
                float adj;
                stateIntervalElapsed = (this->race->replayTime - 0.27f) - (float)states[3]->time * 0.001f;
                adj = this->race->replayTime - 0.27f;
                if (adj > (float)states[0]->time * 0.001f && this->race->lastRecordKind == -2) {
                    stateIntervalElapsed = stateIntervalLength;
                } else if (adj < (float)states[2]->time * 0.001f) {
                    stateIntervalLength = (float)(states[2]->time - states[3]->time) * 0.001f;
                    interpTarget = states[2];
                    interpSource = states[3];
                } else if (adj < (float)states[1]->time * 0.001f) {
                    stateIntervalLength = (float)(states[1]->time - states[2]->time) * 0.001f;
                    stateIntervalElapsed -= (float)(states[2]->time - states[3]->time) * 0.001f;
                    interpTarget = states[1];
                    interpSource = states[2];
                } else {
                    stateIntervalLength = (float)(states[0]->time - states[1]->time) * 0.001f;
                    stateIntervalElapsed -= (float)(states[1]->time - states[3]->time) * 0.001f;
                    if (stateIntervalElapsed > stateIntervalLength)
                        stateIntervalElapsed = stateIntervalLength;
                    interpTarget = states[0];
                    interpSource = states[1];
                }
                if (stateIntervalElapsed < 0.0f)
                    stateIntervalElapsed = 0.0f;
            }
        }
        if (!g_kbInterpolate) {
            unsigned int now = ReadClock();
            if (!g_kbUseTimeReceived)
                stateIntervalElapsed = ((float)now - (float)states[0]->time - clockOffset) * 0.001f;
            else
                stateIntervalElapsed = ((float)now - (float)states[0]->timeReceived) * 0.001f;
            if (!g_kbAllowNegative && stateIntervalElapsed < 0.0f)
                stateIntervalElapsed = 0.0f;
            if (g_kbUseExtrapLimit && stateIntervalElapsed > g_kbExtrapLimit)
                stateIntervalElapsed = g_kbExtrapLimit;
            stateIntervalLength = (float)(states[0]->time - states[1]->time) * 0.001f;
        }
        if (stateIntervalLength > 0.0f)
            ratio = stateIntervalElapsed / stateIntervalLength;
        else
            ratio = 0.0f;

        // velocity
        if (!g_kbInterpolate) {
            if (g_kbLatencyHiding) {
                if (g_kbUseLatencyThreshold && stateIntervalElapsed > g_kbLatencyThreshold)
                    delta = states[0]->velocity - velocity;
                else
                    delta = (states[0]->velocity - states[1]->velocity) * ratio + states[0]->velocity - velocity;
                if (g_kbRateLimiting) {
                    dist2 = delta.x * delta.x + delta.y * delta.y + delta.z * delta.z;
                    // warp when the change (in units of the 100/s rate) is below a frame's
                    // worth or beyond the warp threshold; otherwise move at the rate
                    if (g_kbAllowWarping
                        && !KbWithinWarpBand(dist2 / 10000.0f, LpGame->frameTime, g_kbWarpThreshold)) {
                        velocity += delta;
                    } else {
                        step = delta * 100.0f * LpGame->frameTime;
                        velocity += step * FastInvSqrtEstimate(dist2);
                    }
                } else {
                    velocity += delta;
                }
            } else {
                velocity = states[0]->velocity;
            }
        } else {
            velocity = (interpTarget->velocity - interpSource->velocity) * ratio + interpSource->velocity;
        }
        smoothedVerticalAccel = (velocity.y - prevVelocity.y) / LpGame->frameTime;
        prevSpeed = linearSpeed;
        len = KbLength(velocity);
        linearSpeed = len;

        // position
        if (!g_kbInterpolate) {
            if (g_kbLatencyHiding) {
                if (g_kbUseLatencyThreshold && stateIntervalElapsed > g_kbLatencyThreshold)
                    delta = states[0]->position - position;
                else
                    delta = states[0]->velocity * stateIntervalElapsed + states[0]->position - position;
                if (g_kbRateLimiting) {
                    dist2 = delta.x * delta.x + delta.y * delta.y + delta.z * delta.z;
                    // the position may move at speed + 50 per second
                    float limitSq = (len + 50.0f) * (len + 50.0f);
                    if (g_kbAllowWarping
                        && !KbWithinWarpBandOf(dist2, limitSq, LpGame->frameTime, g_kbWarpThreshold)) {
                        position += delta;
                    } else {
                        float ff = LpGame->frameTime * LpGame->frameTime;
                        float scale = ff * 50.0f + len * LpGame->frameTime;
                        step = delta * scale;
                        position += step * FastInvSqrtEstimate(dist2);
                    }
                } else {
                    position += delta;
                }
            } else {
                position = states[0]->position;
            }
        } else {
            position = (interpTarget->position - interpSource->position) * ratio + interpSource->position;
        }

        // orientation
        if (!g_kbInterpolate) {
            OrientationAxesFromAngles((Vector3*)&bodyForward, (Vector3*)&bodyUp, states[0]->yaw, states[0]->pitch, states[0]->roll);
            OrientationAxesFromAngles((Vector3*)&localFwd, (Vector3*)&localUp, states[1]->yaw, states[1]->pitch, states[1]->roll);
        } else {
            OrientationAxesFromAngles((Vector3*)&bodyForward, (Vector3*)&bodyUp, interpTarget->yaw, interpTarget->pitch, interpTarget->roll);
            OrientationAxesFromAngles((Vector3*)&localFwd, (Vector3*)&localUp, interpSource->yaw, interpSource->pitch, interpSource->roll);
        }
        if (!g_kbInterpolate) {
            if (g_kbLatencyHiding) {
                if (g_kbUseLatencyThreshold && stateIntervalElapsed > g_kbLatencyThreshold) {
                    angularVelocity = states[0]->angularVelocity;
                } else {
                    bodyForward = (bodyForward - localFwd) * ratio + localFwd;
                    bodyUp = (bodyUp - localUp) * ratio + localUp;
                    angularVelocity = (states[0]->angularVelocity - states[1]->angularVelocity) * ratio + states[0]->angularVelocity;
                }
            } else {
                angularVelocity = states[0]->angularVelocity;
            }
        } else {
            bodyForward = (bodyForward - localFwd) * ratio + localFwd;
            bodyUp = (bodyUp - localUp) * ratio + localUp;
            angularVelocity = (interpTarget->angularVelocity - interpSource->angularVelocity) * ratio + interpSource->angularVelocity;
        }

        savedPos = position;
        modelNode->SetPosition(position);
        modelNode->SetAxesPtr(&bodyForward, &bodyUp, 1, 1);
        LoadBodyAxes();
        OrientationAnglesFromVectors(bodyForward, bodyUp, &bodyYaw, &bodyPitch, &bodyRoll,
                                     &bodySinRoll, &bodyCosRoll, &bodyCosPitch, &bodySinPitch);
        if (!crossoverPose && !motionActive) {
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
        riderCharacter->modelNode->SetPosition(position);
        riderCharacter->modelNode->SetAxesPtr(&bodyForward, &bodyUp, 1, 1);
        centerNode->GetPositionIn(NULL, &centerOfMass);
        worldAngularVelocity = modelNode->LocalToWorldDirection(angularVelocity);
        frontWheel->inlineShock->Reset();
        rearWheel->rotatingShock->Reset();
        PlaceWheels();
        allWheelsInContact = wheelsInContact == wheelCount;
        anyWheelInContact = wheelsInContact != 0;
        UpdateWheelsInContact();
        {
            bool nowAirborne = !anyWheelInContact;
            UpdateAirborneState(nowAirborne);
            airborne = nowAirborne;
            if (nowAirborne)
                landingLatched = 0;
        }
        movingForward = 1;

        // wheel roll from the horizontal speed
        if (!(this->race->replayPaused && this->race->lastRecordKind != -2)) {
            scratchVector = velocity;
            scratchVector.y = 0.0f;
            float roll = KbMagnitude(scratchVector);
            frontWheel->SetRollDistance(roll * LpGame->frameTime);
            rearWheel->SetRollDistance(roll * LpGame->frameTime);
        }
        if (!g_kbInterpolate)
            turnRate = states[0]->angularVelocity.y;
        else
            turnRate = (interpTarget->angularVelocity.y - interpSource->angularVelocity.y) * ratio + interpSource->angularVelocity.y;

        // pose parameter; the clamp follows both modes
        if (!g_kbInterpolate) {
            int delta = interpTarget->poseParam - interpSource->poseParam;
            if (KB_ABS(delta) >= 0x40) {
                poseParam = (float)states[0]->poseParam * KB_BYTE_SCALE;
            } else {
                float current = (float)states[0]->poseParam * KB_BYTE_SCALE;
                poseParam = current;
                if (!(g_kbUseLatencyThreshold && stateIntervalElapsed > g_kbLatencyThreshold))
                    poseParam = (current - (float)states[1]->poseParam * KB_BYTE_SCALE) * ratio + current;
            }
        } else {
            int from = interpSource->poseParam;
            unsigned char to = interpTarget->poseParam;
            int delta = to - from;
            if (KB_ABS(delta) >= 0x40 && KB_ABS(delta) <= 0x7c) {
                if (!poseParamLatched) {
                    poseParamLatched = 1;
                    latchedPoseParam = interpSource->poseParam;
                }
                poseParam = (float)latchedPoseParam * KB_BYTE_SCALE;
            } else if (poseParamLatched) {
                if (to <= 3 || (to >= 0x7e && to <= 0x82))
                    poseParamLatched = 0;
                poseParam = (float)latchedPoseParam * KB_BYTE_SCALE;
            } else if (KB_ABS(delta) <= 0x18) {
                poseParam = (float)((int)((float)(to - interpSource->poseParam) * ratio) + from)
                    * KB_BYTE_SCALE;
            } else {
                poseParam = (float)from * KB_BYTE_SCALE;
            }
        }
        if (poseParam > 1.0f)
            poseParam = 1.0f;
        else if (poseParam < 0.0f)
            poseParam = 0.0f;

        // pose lean blend
        if (!g_kbInterpolate) {
            int current = states[0]->poseLeanBlend;
            int delta = current - states[1]->poseLeanBlend;
            float value;
            delta = KB_ABS(delta);
            value = (float)current * KB_BYTE_SCALE;
            if (delta >= 0x40) {
                poseLeanBlend = value;
            } else {
                poseLeanBlend = value;
                if (!(g_kbUseLatencyThreshold && stateIntervalElapsed > g_kbLatencyThreshold))
                    poseLeanBlend = (value - (float)states[1]->poseLeanBlend * KB_BYTE_SCALE) * ratio + value;
            }
        } else {
            int from = interpSource->poseLeanBlend;
            unsigned char to = interpTarget->poseLeanBlend;
            int delta = to - from;
            if (KB_ABS(delta) >= 0x40 && KB_ABS(delta) <= 0x7c) {
                if (!poseLeanBlendLatched) {
                    poseLeanBlendLatched = 1;
                    latchedPoseParam = interpSource->poseLeanBlend;   // the pose param's latch, though the lean latch is read
                }
                poseLeanBlend = (float)latchedPoseLeanBlend * KB_BYTE_SCALE;
            } else if (poseLeanBlendLatched) {
                if (to <= 2 || (to >= 0x7f && to <= 0x81))
                    poseLeanBlendLatched = 0;
                poseLeanBlend = (float)latchedPoseLeanBlend * KB_BYTE_SCALE;
            } else if (KB_ABS(delta) <= 0x20) {
                poseLeanBlend = (float)((int)((float)(to - interpSource->poseLeanBlend) * ratio) + from)
                    * KB_BYTE_SCALE;
            } else {
                poseLeanBlend = (float)from * KB_BYTE_SCALE;
            }
        }
        if (poseLeanBlend > 1.0f)
            poseLeanBlend = 1.0f;
        else if (poseLeanBlend < 0.0f)
            poseLeanBlend = 0.0f;

        // pose blend; only the interpolated value is smoothed through the steer axis
        if (!g_kbInterpolate) {
            int b1 = states[1]->poseBlend;
            int b0 = states[0]->poseBlend;
            int delta = b0 - b1;
            if (KB_ABS(delta) >= 0x40)
                poseBlend = (float)b1 * KB_BYTE_SCALE;
            else
                poseBlend = (float)b0 * KB_BYTE_SCALE;
        } else {
            int from = interpSource->poseBlend;
            int to = interpTarget->poseBlend;
            int delta = to - from;
            float value;
            float lim;
            float step;
            float rate;
            if (KB_ABS(delta) >= 0x40)
                value = (float)from;
            else
                value = (float)((int)((float)(to - from) * ratio) + from);
            value *= KB_BYTE_SCALE;
            VehicleSmoother* axis = steerAxis;
            step = LpGame->frameTime;
            lim = axis->timeConstant;
            if (step >= lim)
                step = lim;
            rate = step / axis->timeConstant;
            axis->blendFactor = rate;
            value = (value - axis->smoothedValue) * rate + axis->smoothedValue;
            axis->smoothedValue = value;
            poseBlend = value;
        }
        if (poseBlend > 1.0f)
            poseBlend = 1.0f;
        else if (poseBlend < 0.0f)
            poseBlend = 0.0f;

        // pose, lap and crash flags; each mode has its own copy, and the two differ only in
        // throttleOn
        if (!g_kbInterpolate) {
            int lean;
            int prevCrash;
            poseIndex = states[0]->poseIndex;
            lean = poseIndex == RiderPose_CrosOv1 || poseIndex == RiderPose_CrosOv2;
            if (crossoverPose && !lean) {
                EndMotion();
                motionCompleted = 0;
            }
            crossoverPose = lean;
            poseState = states[0]->poseState;
            if (LpGame->bajaEnduroEvent) {
                if (lapGate == states[0]->lapGate - 1 || (lapGate == LpGame->bajaEnduroEvent->gateCount - 1 && states[0]->lapGate == 0))
                    forceGatePass = 1;
                else
                    forceGatePass = 0;
                if (copyRaceProgress) {
                    int prev = lapGate;
                    lapGate = states[0]->lapGate;
                    if (prev != lapGate) {
                        if (lapGate == 0)
                            lapCount++;
                        nextLapGate = (lapGate + 1) % LpGame->bajaEnduroEvent->gateCount;
                        if (this == this->race->raceCamera->krustyBike)
                            LpGame->bajaEnduroEvent->SelectLapGates(lapGate, nextLapGate, this);
                    }
                }
            } else {
                if (!states[0]->fullState)
                    states[0]->lapCount = (short)((lapCount & 0xff00) | states[0]->lapGate);
                if ((unsigned short)lapCount == (unsigned short)states[0]->lapCount - 1)
                    forceGatePass = 1;
                else
                    forceGatePass = 0;
                if (copyRaceProgress)
                    lapCount = states[0]->lapCount;
            }
            if (states[0]->fullState) {
                lastLapTime = states[0]->lastLapTime;
                fastestLap = states[0]->fastestLap;
                if (copyRaceProgress) {
                    timeBehindLeader = states[0]->timeBehindLeader;
                    finishPosition = states[0]->finishPosition;
                }
            }
            if (!isGhost) {
                SetSpawnProtection(states[0]->spawnProtected, 5.0f, 0);
                if (spawnProtectEndPending) {
                    ApplySpawnCollisionIgnores(0);
                    spawnProtectEndPending = 0;
                }
            }
            if (states[0]->onTrack)
                onTrack = 1;
            else
                onTrack = 0;
            prevCrash = crashState;
            crashState = states[0]->crashed;
            throttleOn = states[0]->throttleOn;
            driveDisengaged = states[0]->driveDisengaged;
            trickPoseHeld = states[0]->trickPoseHeld;
            if (crashState && !prevCrash) {
                crashHeading = Vec3(bodyForward.x, 0.0f, bodyForward.z);
                crashedUpsideDown = bodyUp.y < 0.0f;
                crashYaw = savedYaw;
                if (motionActive)
                    wrecker->StartTumble();
                else
                    wrecker->StartAnimatedWreck(states[0]->crashDirection);
                motionIndex = 0;
                EndMotion();
                motionCompleted = 0;
                UseBikeCollision();
            } else if (!crashState && prevCrash) {
                wrecker->EndWreck();
                UseBikeAndRiderCollision();
                motionActive = 0;
                motionIndex = 0;
                reset = 1;
            } else if (CheckMotionComplete()) {
                motionActive = 0;
                motionIndex = 0;
            } else if (!motionActive) {
                char motion = states[0]->motion;
                if (motion) {
                    if (motion < 0x11)
                        StartTrick(motion - 1);
                    else if (motion == 0x11)
                        LookBackAtNearestRival();
                }
            } else if (!trickChained) {
                char motion = interpSource->motion;
                if (motion > 0x11 && motion - 0x11 == motionIndex)
                    StartAltTrick(motionIndex);
            }
        } else {
            int lean;
            int prevCrash;
            poseIndex = interpSource->poseIndex;
            lean = poseIndex == RiderPose_CrosOv1 || poseIndex == RiderPose_CrosOv2;
            if (crossoverPose && !lean) {
                EndMotion();
                motionCompleted = 0;
            }
            crossoverPose = lean;
            poseState = interpSource->poseState;
            if (LpGame->bajaEnduroEvent) {
                if (lapGate == interpSource->lapGate - 1 || (lapGate == LpGame->bajaEnduroEvent->gateCount - 1 && interpSource->lapGate == 0))
                    forceGatePass = 1;
                else
                    forceGatePass = 0;
                if (copyRaceProgress) {
                    int prev = lapGate;
                    lapGate = interpSource->lapGate;
                    if (prev != lapGate) {
                        if (lapGate == 0)
                            lapCount++;
                        nextLapGate = (lapGate + 1) % LpGame->bajaEnduroEvent->gateCount;
                        if (this == this->race->raceCamera->krustyBike)
                            LpGame->bajaEnduroEvent->SelectLapGates(lapGate, nextLapGate, this);
                    }
                }
            } else {
                if (!interpSource->fullState)
                    interpSource->lapCount = (short)((lapCount & 0xff00) | interpSource->lapGate);
                if ((unsigned short)lapCount == (unsigned short)interpSource->lapCount - 1)
                    forceGatePass = 1;
                else
                    forceGatePass = 0;
                if (copyRaceProgress)
                    lapCount = interpSource->lapCount;
            }
            if (interpSource->fullState) {
                lastLapTime = interpSource->lastLapTime;
                fastestLap = interpSource->fastestLap;
                if (copyRaceProgress) {
                    timeBehindLeader = interpSource->timeBehindLeader;
                    finishPosition = interpSource->finishPosition;
                }
            }
            if (!isGhost) {
                SetSpawnProtection(interpSource->spawnProtected, 5.0f, 0);
                if (spawnProtectEndPending) {
                    ApplySpawnCollisionIgnores(0);
                    spawnProtectEndPending = 0;
                }
            }
            if (interpSource->onTrack)
                onTrack = 1;
            else
                onTrack = 0;
            prevCrash = crashState;
            crashState = interpSource->crashed;
            if (!this->race->replayPaused && this->race->lastRecordKind != -2)
                throttleOn = interpSource->throttleOn;
            else
                throttleOn = 0;
            driveDisengaged = interpSource->driveDisengaged;
            trickPoseHeld = interpSource->trickPoseHeld;
            if (crashState && !prevCrash) {
                crashHeading = Vec3(bodyForward.x, 0.0f, bodyForward.z);
                crashedUpsideDown = bodyUp.y < 0.0f;
                crashYaw = savedYaw;
                if (motionActive)
                    wrecker->StartTumble();
                else
                    wrecker->StartAnimatedWreck(interpSource->crashDirection);
                motionIndex = 0;
                EndMotion();
                motionCompleted = 0;
                UseBikeCollision();
            } else if (!crashState && prevCrash) {
                wrecker->EndWreck();
                UseBikeAndRiderCollision();
                motionActive = 0;
                motionIndex = 0;
                reset = 1;
            } else if (CheckMotionComplete()) {
                motionActive = 0;
                motionIndex = 0;
            } else if (!motionActive) {
                char motion = interpSource->motion;
                if (motion) {
                    if (motion < 0x11)
                        StartTrick(motion - 1);
                    else if (motion == 0x11)
                        LookBackAtNearestRival();
                }
            } else if (!trickChained) {
                char motion = interpSource->motion;
                if (motion > 0x11 && motion - 0x11 == motionIndex)
                    StartAltTrick(motionIndex);
            }
        }

        ClearContactEffectFlags();
        justReset = reset;
        attachmentResetPending = reset;
        UpdateAttachmentEffects();
        prevCrashState = crashState;
        UpdateRiderPose(LpGame->frameTime);
    } else {
        savedPos = position;
    }

    if (g_kbInterpolate)
        stateIntervalElapsed = LpGame->frameTime + stateIntervalElapsed;
    if (!copyRaceProgress && !hasFinished) {
        if (stateIntervalElapsed >= g_kbStallThreshold) {
            stallHoldTimer = g_kbStallHoldSec;
            SetSpawnProtection(1, 0.0f, 0);
        } else if (stallHoldTimer > 0.0f) {
            stallHoldTimer -= LpGame->frameTime;
            if (stallHoldTimer < 0.0f)
                stallHoldTimer = 0.0f;
        } else if (!isGhost) {
            SetSpawnProtection(0, 0.0f, 0);
        }
    }
    if (!LpGame->playingReplay) {
        collisionObject->UpdatePlacement();
        if (LpGame->mode.raceSettings.eventType == kEventTag)
            ResolveSubstepCollisions(1);
    }
    prevVelocity = velocity;
    position = savedPos;
    lastStepTime = LpGame->frameTime;
}

float KrustyBike::GetSpawnProtectionDuration()
{
    TrackGameViewOwner* tagEvent = LpGame->tagEvent;
    if (tagEvent && tagEvent->followedRacer == this)
        return 0.0f;
    return 3.0f;
}

// Whether a hit may crash the bike: not once it has crashed, and never for a remote bike,
// whose crashes come with its states.
int KrustyBike::CanCrash()
{
    if (crashState || isRemote)
        return 0;
    return 1;
}

int KrustyBike::CheckMotionComplete()
{
    if (!crashState && motionIndex >= 0 && motionActive && riderCharacter->motionStopped) {
        float sum = trickHoldTime + trickClipTime;
        trickClipTime = 0;
        trickCount++;
        trickHoldTime = 0;
        sum += chainedTrickTime;
        chainedTrickTime = 0;
        trickPoints += sum * 2500.0f;
        trickMultiplier = (float)trickCount;
        totalTrickTime += sum;
        return 1;
    }
    return 0;
}

int KrustyBike::ShouldRestartSteamEffect()
{
    if (isRemote) {
        if (prevSpeed < linearSpeed && !crashState && linearSpeed < 22.0f)
            return 1;
        return 0;
    }
    if (prevThrottleFraction < engineState->throttleFraction && !crashState && linearSpeed < 22.0f)
        return 1;
    return 0;
}

int KrustyBike::ShouldBurstSteamEffect()
{
    if (isRemote) {
        if (prevSpeed > linearSpeed && !crashState && linearSpeed < 22.0f)
            return 1;
    } else {
        if (prevThrottleFraction < engineState->throttleFraction && !crashState && linearSpeed < 22.0f)
            return 1;
    }
    return 0;
}

void KrustyBike::ResetCrashTimer()
{
    if (crashDirection == 2) {
        crashTimer = airCrashTimerReload;
        return;
    }
    float reload = crashTimerReload;
    crashTimer = reload;
    if (!LpGame->mode.raceSettings.raceMode && !LpGame->mode.raceSettings.eventType)
        crashTimer = reload + 1.0f;
}

int KrustyBike::GetRespawnKey(int* out)
{
    *out = 15;
    if (LpGame->mode.raceSettings.raceMode && !hasFinished)
        return 0;
    return 1;
}

int KrustyBike::IsRiderPoseLocked()
{
    if (crashState || motionActive)
        return 1;
    return hasFinished != 0 && hasFinished < 3;
}

// The control responses from the Options sliders (a fixed set for an AI rider).
void KrustyBike::InitControlResponses()
{
    if (aiKind)
        controlResponse[0] = 0.675f;
    else
        {
            float pct = LpGame->mode.responseSliders[0] * 0.01f;
            controlResponse[0] = pct * 0.2f + 0.575f;
        }
    if (aiKind)
        crossupScale = 1.0f;
    else
        {
            float pct = LpGame->mode.responseSliders[1] * 0.01f;
            crossupScale = pct * 0.4f + 0.8f;
        }
    if (aiKind)
        controlResponse[1] = 1.0f;
    else
        {
            float pct = LpGame->mode.responseSliders[2] * 0.01f;
            controlResponse[1] = pct * 0.4f + 0.8f;
        }
    if (aiKind)
        controlResponse[2] = 1.0f;
    else
        {
            float pct = LpGame->mode.responseSliders[3] * 0.01f;
            controlResponse[2] = pct * 0.4f + 0.8f;
        }
    if (aiKind)
        controlResponse[3] = 1.0f;
    else
        {
            float pct = LpGame->mode.responseSliders[5] * 0.01f;
            controlResponse[3] = pct * 0.4f + 0.8f;
        }
    if (aiKind)
        controlResponse[4] = 1.0f;
    else
        {
            float pct = LpGame->mode.responseSliders[4] * 0.01f;
            controlResponse[4] = pct * 0.4f + 0.8f;
        }
    if (aiKind)
        controlResponse[5] = 1.0f;
    else
        {
            float pct = LpGame->mode.responseSliders[6] * 0.01f;
            controlResponse[5] = pct * 0.4f + 0.8f;
        }
}

// Whether a remote bike's two newest states, both with a nonzero x and z position, differ
// in their whole-number x or z.
int KrustyBike::ReceivedPositionChanged()
{
    if (isRemote) {
        KbBikeNetState* newest = states[0];
        if (newest->position.x != 0 && newest->position.z != 0) {
            KbBikeNetState* previous = states[1];
            if (previous->position.x != 0 && previous->position.z != 0) {
                if ((int)newest->position.x != (int)previous->position.x
                    || (int)newest->position.z != (int)previous->position.z)
                    return 1;
            }
        }
    }
    return 0;
}

void KrustyBike::RemoveFromRace()
{
    Bike::RemoveFromRace();
}

// The world torque in the body's axes, scaled per axis as LocalTorqueToAngularAcceleration
// does, and added to *angularAccel without starting or reversing a spin.
void KrustyBike::ApplyWorldTorque(const Vec3* worldTorque, Vec3* angularAccel)
{
    Vec3 localAccel;
    Vec3 localTorque = modelNode->WorldToLocalDirection(*worldTorque);
    if (!crashState) {
        localAccel.x = localTorque.x * invInertia.x;
        localAccel.y = localTorque.y * invInertia.y;
        localAccel.z = localTorque.z * invInertia.z;
    } else {
        localAccel.x = localTorque.x * shapeInvInertia.x;
        localAccel.y = localTorque.y * shapeInvInertia.y;
        localAccel.z = localTorque.z * shapeInvInertia.z;
    }
    AddAccelerationWithoutReversal(&angularVelocity.x, &angularAccel->x, &localAccel.x, stepTime, 0);
}

// localTorque scaled per axis by invInertia, or by shapeInvInertia while crashed.
Vec3 KrustyBike::LocalTorqueToAngularAcceleration(const Vec3* localTorque)
{
    Vec3 accel;
    if (!crashState) {
        accel.x = invInertia.x * localTorque->x;
        accel.y = invInertia.y * localTorque->y;
        accel.z = invInertia.z * localTorque->z;
    } else {
        accel.x = shapeInvInertia.x * localTorque->x;
        accel.y = shapeInvInertia.y * localTorque->y;
        accel.z = shapeInvInertia.z * localTorque->z;
    }
    return accel;
}

int KrustyBike::ShouldUpdateShadowLight()
{
    if (staggerCounter == staggerPhase || race->raceCamera->krustyBike == this)
        return 1;
    return 0;
}

int KrustyBike::ShouldEmitMovingEffects()
{
    if (!airborne && forwardSpeed >= 0.2f && race->raceCamera->cameraState != kCameraRider)
        return 1;
    return 0;
}

// Saves the orientation (savedForward, savedUp and their angles): the body's, or during a
// crossover or a motion the pose node's. The rider's model follows the bike's while
// wreckState is 0 or 1. Once a finished trick has landed, its score is awarded when
// trickLandTimer runs out.
void KrustyBike::SaveBodyOrientation(int lastStep)
{
    if (!crossoverPose && !motionActive) {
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
    if (!mode || mode == 1) {
        Matrix4 m;
        modelNode->GetMatrixIn(NULL, &m);
        riderCharacter->modelNode->SetMatrixIn(NULL, &m);
    }
    if (motionCompleted && !hasFinished && landingLatched) {
        if (trickLandTimer < 0.0f) {
            score += AwardTrickScore();
            return;
        }
        trickLandTimer -= stepTime;
    }
}

// Scores a landed trick: its points, rounded down to hundreds, times the multiplier (half
// more for a chained trick); the local rider hears it. In the stunt event, or for the
// followed racer in the tag event's stunt mode, the score is returned and the local
// rider's score board shows it. Otherwise the pro circuit's rules turn it into stunt
// winnings (stuntEarnings) up to the race's limit, announced when the camera follows this
// bike, and the trick scores nothing.
//! codegen: the fmod term in redundant parentheses -> KRUSTYBIKE.md#awardtrickscore
float KrustyBike::AwardTrickScore()
{
    trickPoints -= ((float)fmod(trickPoints, 100.0));
    if (trickChained)
        trickMultiplier += 0.5f;
    float score = trickPoints * trickMultiplier;
    if (race->localRacer == this && race->raceSound)
        race->raceSound->PlayScoreSounds(this, score);
    if (!LpGame->mode.raceSettings.eventType ||
        (LpGame->mode.raceSettings.eventType == kEventTag && LpGame->mode.raceSettings.stuntMode && LpGame->tagEvent->followedRacer == this)) {
        if (race->localRacer == this) {
            if (race->scoreBoard)
                race->scoreBoard->ShowValue(trickPoints, trickMultiplier);
            int points = (int)score;
            if (largestStuntPoints > points)
                points = largestStuntPoints;
            largestStuntPoints = points;
        }
        ResetTrickState();
        return score;
    }
    KbBonusTable* rules = (KbBonusTable*)LpGame->proCircuit;
    if (rules) {
        float step = trickPoints * 0.000016f;
        if (!(step < 1.0f))
            step = 1.0f;
        int base = rules->base[rules->index];
        int points = (int)(base * rules->baseScale);
        float gain = 0.0f;
        float limit = points * rules->limitScale;
        if (stuntEarnings * 400.0f < limit) {
            float total = step + stuntEarnings;
            if (total * 400.0f > limit) {
                stuntEarnings = limit * 0.0025f;
            } else {
                stuntEarnings = total;
                gain = step * 400.0f;
            }
        }
        if (this == race->raceCamera->krustyBike) {
            TextQueueOverlay* sink = LpGame->eventManager->FindTextQueue();
            char text[0x80];
            char line[0x80];
            if (gain > 0.0f) {
                LpGame->LoadResourceString(0x14d8, text, 0x80);
                sprintf(line, "%s %.0f.00", text, gain);
                TextQueueMessage* message = new(__FILE__, 2580) TextQueueMessage(line, 3.25f);
                if (message) {
                    sink->ReplaceHeadMessage(message);
                    delete message;
                }
            } else {
                LpGame->LoadResourceString(0x14d9, text, 0x80);
                sprintf(line, "%s %.0f.00)", text, points * rules->limitScale);
                TextQueueMessage* message = new(__FILE__, 2589) TextQueueMessage(line, 3.25f);
                if (message) {
                    sink->ReplaceHeadMessage(message);
                    delete message;
                }
            }
        }
    }
    ResetTrickState();
    return 0.0f;
}

// With a force-feedback joystick (device kind 3), creates the constant-force effects 1 (full
// strength, endless) and 0 (by the feedback slider, 70 s), and sets forceFeedbackGain from
// the slider.
void KrustyBike::InitForceFeedback()
{
    JoystickDevice* pad = inputMap->activeJoystick;
    if (pad && pad->deviceKind == 3) {
        pad->CreateConstantForce(1, 10000, -1);
        pad = inputMap->activeJoystick;
        pad->CreateConstantForce(0, (int)(LpGame->mode.feedback * 83.333336f), 70000);
        forceFeedbackGain = LpGame->mode.feedback / 25.0f;
    }
}

// Effect 1 pushes with smoothedForwardAccel * forceFeedbackGain * 180, clamped to
// [-10000, 10000], and plays while the throttle is requested (not in crash state 1);
// effect 0 plays again on landing.
void KrustyBike::UpdateForceFeedback()
{
    JoystickDevice* pad = inputMap->activeJoystick;
    if (pad && pad->deviceKind == 3) {
        if (crashState != 1) {
            long direction[2] = { 0x4650, 0 };  // 180 degrees (hundredths), and DIEFF_POLAR's reserved 0
            int force = (int)(smoothedForwardAccel * forceFeedbackGain * 180.0f);
            if (force <= -10000)
                force = -10000;
            else if (force >= 10000)
                force = 10000;
            pad = inputMap->activeJoystick;
            pad->SetConstantForce(1, direction, force);
            if (IsThrottleRequested())
                inputMap->activeJoystick->StartEffect(1, 1, 0);
            else
                inputMap->activeJoystick->StopEffect(1);
        }
        if (airborne) {
            g_kbPadActive = 1;
            return;
        }
        if (g_kbPadActive) {
            inputMap->activeJoystick->StartEffect(0, 1, 0);
            g_kbPadActive = 0;
        }
    }
}

// Outside a race, moves the bike at (velocity * 3 - prevVelocity) * 0.5 for the step and
// clears the rear wheel's drive.
void KrustyBike::AdvancePosition()
{
    if (race->isRacing) {
        Bike::AdvancePosition();
        return;
    }
    Vec3 tripled = velocity * 3.0f;
    Vec3 stepVelocity = (tripled - prevVelocity) * 0.5f;
    position += stepVelocity * stepTime;
    (Vec3&)rearWheel->driveForce = kVec3Zero;
    rearWheel->driveMagnitude = 0;
}

// Outside a race: the step's integration with the force's x and z cleared and the spin
// damped.
//! codegen: acceleration = invMass * *force -> KRUSTYBIKE.md#integratemotion
void KrustyBike::IntegrateMotion(Vec3* force, const Vec3* localTorque, const Vec3* worldTorque)
{
    if (race->isRacing) {
        Bike::IntegrateMotion(force, localTorque, worldTorque);
        return;
    }
    angularAcceleration = LocalTorqueToAngularAcceleration(localTorque);
    ApplyWorldTorque(worldTorque, &angularAcceleration);
    angularVelocity += stepTime * angularAcceleration;
    angularVelocity *= 0.999f;
    force->x = 0;
    force->z = 0;
    acceleration = invMass * *force;
    velocity += stepTime * acceleration;
    linearSpeed = KbLength(velocity);
}

// The bike's frame. In a ghost race the local rider is told when the run starts and after
// the first lap; at the finish he is told his place, and a winner plays the Victory pose
// outside the stunt event. An uncrashed AI bike takes its own physics step, and only during
// the race; the others take Bike's. In the rider's-eye camera the bike is drawn where it
// was last frame.
void KrustyBike::SimulateFrame(float dt)
{
    if (drawnAtLastPosition) {
        modelNode->SetPosition(position);
        riderCharacter->modelNode->SetPosition(position);
    }
    if (race->localRacer == this && LpGame->mode.raceSettings.raceMode == kRaceModeGhostRace) {
        TextQueueOverlay* sink = LpGame->eventManager->FindTextQueue();
        TextQueueMessage* msg = NULL;
        if (sink) {
            char text[0x100];
            if (totalRunningTime == 0) {
                if (race->startBeforeFinish)
                    LpGame->LoadResourceString(0x14d6, text, 0x80);
                else
                    LpGame->LoadResourceString(0x14d7, text, 0x80);
                msg = new(__FILE__, 4550) TextQueueMessage(text, 3.25f);
                if (msg) {
                    sink->ReplaceHeadMessage(msg);
                    delete msg;
                }
            } else if (lapCount != prevLapCount && lapCount == 1 && race->startBeforeFinish) {
                LpGame->LoadResourceString(0x14d7, text, 0x80);
                msg = new(__FILE__, 4560) TextQueueMessage(text, 3.25f);
                if (msg) {
                    sink->ReplaceHeadMessage(msg);
                    delete msg;
                }
            }
        }
    }
    if (hasFinished) {
        if (hasFinished == 1) {
            TextQueueOverlay* sink = LpGame->eventManager->FindTextQueue();
            if (race->localRacer == this && sink) {
                char text[0x100];
                TextQueueMessage* msg = NULL;
                if (LpGame->playerCount == 1) {
                    switch (finishPosition) {
                    case 1: LpGame->LoadResourceString(0x1481, text, 0x80); break;
                    case 2: LpGame->LoadResourceString(0x1482, text, 0x80); break;
                    case 3: LpGame->LoadResourceString(0x1483, text, 0x80); break;
                    case 4: LpGame->LoadResourceString(0x1484, text, 0x80); break;
                    case 5: LpGame->LoadResourceString(0x1485, text, 0x80); break;
                    case 6: LpGame->LoadResourceString(0x1486, text, 0x80); break;
                    case 7: LpGame->LoadResourceString(0x1487, text, 0x80); break;
                    case 8: LpGame->LoadResourceString(0x1488, text, 0x80); break;
                    case 9: LpGame->LoadResourceString(0x1489, text, 0x80); break;
                    case 10: LpGame->LoadResourceString(0x148a, text, 0x80); break;
                    case 11: LpGame->LoadResourceString(0x148b, text, 0x80); break;
                    default: LpGame->LoadResourceString(0x148c, text, 0x80); break;
                    }
                    msg = new(__FILE__, 4614) TextQueueMessage(text, 3.25f);
                    if (msg) {
                        sink->ReplaceHeadMessage(msg);
                        delete msg;
                    }
                } else {
                    LpGame->LoadResourceString(0x14e1, text, 0x80);
                    msg = new(__FILE__, 4621) TextQueueMessage(text, 3.25f);
                    if (msg) {
                        sink->ReplaceHeadMessage(msg);
                        delete msg;
                    }
                }
            }
            if (finishPosition == 1) {
                if (LpGame->mode.raceSettings.eventType) {
                    EndMotion();
                    motionCompleted = 0;
                    riderCharacter->SetMotion(reinterpret_cast<Motion*>(riderPoseHandles[RiderPose_Victory]));
                    riderCharacter->motionTime = 0;
                    hasFinished = 3;
                } else {
                    hasFinished = 3;
                    EndMotion();
                    motionCompleted = 0;
                }
            } else {
                hasFinished = 3;
                EndMotion();
                motionCompleted = 0;
            }
        }
    }
    if (!crashState && (aiKind || race->forceAiStep)) {
        if (race->isRacing)
            SimulateAIFrame(dt);
    } else {
        Bike::SimulateFrame(dt);
    }
    if (race->raceCamera->cameraState == kCameraRider && race->raceCamera->bike == this) {
        modelNode->SetPosition(lastFramePosition);
        riderCharacter->modelNode->SetPosition(lastFramePosition);
        drawnAtLastPosition = 1;
    } else {
        drawnAtLastPosition = 0;
    }
    lastFramePosition = position;
    trickPoseHeldPrev = trickPoseHeld;
    prevLapCount = lapCount;
}

// Switches to the bike-only collision object: the rider has left the bike.
void KrustyBike::SwitchToBikeCollision()
{
    UseBikeCollision();
}

// Makes the bike-only collision object the bike's and takes the bike-and-rider one out of
// the world; in a multiplayer race the bike collides only with rider collision on.
//! codegen: the player-count test nests the rider-collision test, written positively -> KRUSTYBIKE.md#usebikecollision
void KrustyBike::UseBikeCollision()
{
    bikeAndRiderCollision->Disable();
    g_collisionQuadTree->Remove(bikeAndRiderCollision, bikeAndRiderCollision->quadtreeCell);
    collisionObject = bikeCollision;
    if (LpGame->playerCount > 1) {
        if (LpGame->mode.raceSettings.riderCollision)
            collisionObject->Enable();
        else
            collisionObject->Disable();
    } else
        collisionObject->Enable();
    collisionObject->SnapPlacement();
}

// The same for the bike-and-rider collision object, once the rider is back on.
void KrustyBike::UseBikeAndRiderCollision()
{
    bikeCollision->Disable();
    g_collisionQuadTree->Remove(bikeCollision, bikeCollision->quadtreeCell);
    collisionObject = bikeAndRiderCollision;
    if (LpGame->playerCount > 1) {
        if (LpGame->mode.raceSettings.riderCollision)
            collisionObject->Enable();
        else
            collisionObject->Disable();
    } else
        collisionObject->Enable();
    collisionObject->SnapPlacement();
}

void KrustyBike::SetNetRecorder(KbRecorder* recorder)
{
    netRecorder = recorder;
}

// The collision side of spawn protection. With `protect` this bike and every other bike
// ignore each other, and the track's procedural cars stop ignoring the bike's collision
// object; without it the bikes collide again (two remote bikes keep ignoring each other)
// and the cars ignore both of the bike's collision objects. Only a local bike changes the
// cars.
void KrustyBike::ApplySpawnCollisionIgnores(int protect)
{
    int cursor = 0;
    KrustyBike* other;
    if (protect) {
        for (other = race->NextBike(&cursor); other; other = race->NextBike(&cursor)) {
            if (other != this)
                IgnoreCollisionsWith(other);
        }
        if (track->animationTable && !isRemote) {
            for (int i = 0; i < track->animationTable->entryCount; i++) {
                SceneAnimation* animation = track->animationTable->entries + i;
                if (!animation->keyFramed)
                    animation->proceduralObject->bodyCollider->RemoveIgnoredOwner(collisionObject);
            }
        }
    } else {
        for (other = race->NextBike(&cursor); other; other = race->NextBike(&cursor)) {
            if (other != this && (!isRemote || !other->isRemote))
                RestoreCollisionsWith(other);
        }
        if (track->animationTable && !isRemote) {
            for (int i = 0; i < track->animationTable->entryCount; i++) {
                if (!(track->animationTable->entries[i].keyFramed)) {
                    SceneAnimation* animation = track->animationTable->entries + i;
                    CarProcedural* car = animation->proceduralObject;
                    car->bodyCollider->AddIgnoredOwner(bikeCollision);
                    car->bodyCollider->AddIgnoredOwner(bikeAndRiderCollision);
                }
            }
        }
    }
}

// This bike and `other` ignore each other's collision objects, wheels and wreckers. The
// wheels are Tires; the CollisionObject casts let the body compile where Tire is only
// forward-declared (tests/test_followed_racer_collisions.py compiles it alone).
void KrustyBike::IgnoreCollisionsWith(KrustyBike* other)
{
    if (bikeCollision) {
        other->bikeCollision->AddIgnoredOwner(bikeCollision);
        other->bikeCollision->AddIgnoredOwner(bikeAndRiderCollision);
        other->bikeCollision->AddIgnoredOwner(frontWheel);
        other->bikeCollision->AddIgnoredOwner(rearWheel);
        other->bikeCollision->AddIgnoredOwner(wrecker->collisionModel);
        other->bikeAndRiderCollision->AddIgnoredOwner(bikeCollision);
        other->bikeAndRiderCollision->AddIgnoredOwner(bikeAndRiderCollision);
        other->bikeAndRiderCollision->AddIgnoredOwner(frontWheel);
        other->bikeAndRiderCollision->AddIgnoredOwner(rearWheel);
        other->bikeAndRiderCollision->AddIgnoredOwner(wrecker->collisionModel);
        ((CollisionObject*)other->frontWheel)->AddIgnoredOwner(bikeCollision);
        ((CollisionObject*)other->frontWheel)->AddIgnoredOwner(bikeAndRiderCollision);
        ((CollisionObject*)other->frontWheel)->AddIgnoredOwner(frontWheel);
        ((CollisionObject*)other->frontWheel)->AddIgnoredOwner(rearWheel);
        ((CollisionObject*)other->frontWheel)->AddIgnoredOwner(wrecker->collisionModel);
        ((CollisionObject*)other->rearWheel)->AddIgnoredOwner(bikeCollision);
        ((CollisionObject*)other->rearWheel)->AddIgnoredOwner(bikeAndRiderCollision);
        ((CollisionObject*)other->rearWheel)->AddIgnoredOwner(frontWheel);
        ((CollisionObject*)other->rearWheel)->AddIgnoredOwner(rearWheel);
        ((CollisionObject*)other->rearWheel)->AddIgnoredOwner(wrecker->collisionModel);
        other->wrecker->collisionModel->AddIgnoredOwner(bikeCollision);
        other->wrecker->collisionModel->AddIgnoredOwner(bikeAndRiderCollision);
        other->wrecker->collisionModel->AddIgnoredOwner(frontWheel);
        other->wrecker->collisionModel->AddIgnoredOwner(rearWheel);
        other->wrecker->collisionModel->AddIgnoredOwner(wrecker->collisionModel);
        bikeCollision->AddIgnoredOwner(other->bikeCollision);
        bikeCollision->AddIgnoredOwner(other->bikeAndRiderCollision);
        bikeCollision->AddIgnoredOwner(other->frontWheel);
        bikeCollision->AddIgnoredOwner(other->rearWheel);
        bikeCollision->AddIgnoredOwner(other->wrecker->collisionModel);
        bikeAndRiderCollision->AddIgnoredOwner(other->bikeCollision);
        bikeAndRiderCollision->AddIgnoredOwner(other->bikeAndRiderCollision);
        bikeAndRiderCollision->AddIgnoredOwner(other->frontWheel);
        bikeAndRiderCollision->AddIgnoredOwner(other->rearWheel);
        bikeAndRiderCollision->AddIgnoredOwner(other->wrecker->collisionModel);
        ((CollisionObject*)frontWheel)->AddIgnoredOwner(other->bikeCollision);
        ((CollisionObject*)frontWheel)->AddIgnoredOwner(other->bikeAndRiderCollision);
        ((CollisionObject*)frontWheel)->AddIgnoredOwner(other->frontWheel);
        ((CollisionObject*)frontWheel)->AddIgnoredOwner(other->rearWheel);
        ((CollisionObject*)frontWheel)->AddIgnoredOwner(other->wrecker->collisionModel);
        ((CollisionObject*)rearWheel)->AddIgnoredOwner(other->bikeCollision);
        ((CollisionObject*)rearWheel)->AddIgnoredOwner(other->bikeAndRiderCollision);
        ((CollisionObject*)rearWheel)->AddIgnoredOwner(other->frontWheel);
        ((CollisionObject*)rearWheel)->AddIgnoredOwner(other->rearWheel);
        ((CollisionObject*)rearWheel)->AddIgnoredOwner(other->wrecker->collisionModel);
        wrecker->collisionModel->AddIgnoredOwner(other->bikeCollision);
        wrecker->collisionModel->AddIgnoredOwner(other->bikeAndRiderCollision);
        wrecker->collisionModel->AddIgnoredOwner(other->frontWheel);
        wrecker->collisionModel->AddIgnoredOwner(other->rearWheel);
        wrecker->collisionModel->AddIgnoredOwner(other->wrecker->collisionModel);
    }
}

// Undoes IgnoreCollisionsWith for the current collision objects unless one of the two is
// the tag event's followed racer; this bike keeps ignoring `other` while `other` is spawn
// protected.
void KrustyBike::RestoreCollisionsWith(KrustyBike* other)
{
    if (LpGame->tagEvent) {
        void* current = LpGame->tagEvent->followedRacer;
        if (other == current || this == current)
            return;
    }
    other->collisionObject->RemoveIgnoredOwner(collisionObject);
    other->collisionObject->RemoveIgnoredOwner(frontWheel);
    other->collisionObject->RemoveIgnoredOwner(rearWheel);
    other->collisionObject->RemoveIgnoredOwner(wrecker->collisionModel);
    other->frontWheel->RemoveIgnoredOwner(collisionObject);
    other->frontWheel->RemoveIgnoredOwner(frontWheel);
    other->frontWheel->RemoveIgnoredOwner(rearWheel);
    other->frontWheel->RemoveIgnoredOwner(wrecker->collisionModel);
    other->rearWheel->RemoveIgnoredOwner(collisionObject);
    other->rearWheel->RemoveIgnoredOwner(frontWheel);
    other->rearWheel->RemoveIgnoredOwner(rearWheel);
    other->rearWheel->RemoveIgnoredOwner(wrecker->collisionModel);
    other->wrecker->collisionModel->RemoveIgnoredOwner(collisionObject);
    other->wrecker->collisionModel->RemoveIgnoredOwner(frontWheel);
    other->wrecker->collisionModel->RemoveIgnoredOwner(rearWheel);
    other->wrecker->collisionModel->RemoveIgnoredOwner(wrecker->collisionModel);
    if (other->IsSpawnProtected())
        return;
    collisionObject->RemoveIgnoredOwner(other->collisionObject);
    collisionObject->RemoveIgnoredOwner(other->frontWheel);
    collisionObject->RemoveIgnoredOwner(other->rearWheel);
    collisionObject->RemoveIgnoredOwner(other->wrecker->collisionModel);
    frontWheel->RemoveIgnoredOwner(other->collisionObject);
    frontWheel->RemoveIgnoredOwner(other->frontWheel);
    frontWheel->RemoveIgnoredOwner(other->rearWheel);
    frontWheel->RemoveIgnoredOwner(other->wrecker->collisionModel);
    rearWheel->RemoveIgnoredOwner(other->collisionObject);
    rearWheel->RemoveIgnoredOwner(other->frontWheel);
    rearWheel->RemoveIgnoredOwner(other->rearWheel);
    rearWheel->RemoveIgnoredOwner(other->wrecker->collisionModel);
    wrecker->collisionModel->RemoveIgnoredOwner(other->collisionObject);
    wrecker->collisionModel->RemoveIgnoredOwner(other->frontWheel);
    wrecker->collisionModel->RemoveIgnoredOwner(other->rearWheel);
    wrecker->collisionModel->RemoveIgnoredOwner(other->wrecker->collisionModel);
}

// Switches spawn protection (and a ghost's fade) on or off. Only a forced change goes on
// to Vehicle's; otherwise the state is latched here, with duration as spawnProtectTimer.
void KrustyBike::SetSpawnProtection(int protect, float duration, int forced)
{
    if (race->networkStartPending)
        return;
    if (forced) {
        if (protect) {
            if (!spawnProtected) {
                if (isGhost) {
                    static_cast<D3DIMSoultreeObject*>(modelNode)->AddModifier((GameObject*)ghostMod);
                    static_cast<D3DIMSoultreeObject*>(riderCharacter->modelNode)->AddModifier((GameObject*)ghostMod);
                    ((GhostMod1*)ghostMod)->StartFade(0);
                }
                ApplySpawnCollisionIgnores(1);
            }
            spawnProtectForced = 1;
            spawnProtected = 1;
            spawnProtectTimer = 0;
        } else {
            spawnProtectForced = 0;
            if (spawnProtected)
                spawnProtectEndPending = 1;
        }
        Vehicle::SetSpawnProtection(protect, 0, 0);
        return;
    }
    if (spawnProtectForced)
        return;
    if (protect) {
        if (!spawnProtected) {
            if (isGhost) {
                static_cast<D3DIMSoultreeObject*>(modelNode)->AddModifier((GameObject*)ghostMod);
                static_cast<D3DIMSoultreeObject*>(riderCharacter->modelNode)->AddModifier((GameObject*)ghostMod);
                ((GhostMod1*)ghostMod)->StartFade(duration);
            }
            ApplySpawnCollisionIgnores(1);
        }
        spawnProtected = 1;
        spawnProtectTimer = duration;
    } else if (spawnProtected) {
        spawnProtectEndPending = 1;
    }
}

// The bike's frame update, by who drives it: a replay's or a remote player's states, a
// ghost's recording, or the physics (then recorded and, with other players, sent). In the
// tag event the followed racer loses the ball when he crashes. Spawn protection ends once
// no other bike overlaps this one. The local rider's figures, with a 0 to 60 mph
// "TimeTo60" stopwatch, go on the debug overlay.
int KrustyBike::Tick(float dt)
{
    if (LpGame->playerCount == 1 && !race->isRacing)
        return 1;
    if (LpGame->playingReplay) {
        if (race->isRacing) {
            InterpolateNetworkState(dt, 1);
            if (race->replayMode == 4 && race->appliedReplayMode == 4)
                GameObject::Tick(dt);
        }
    } else if (isRemote) {
        InterpolateNetworkState(dt, 0);
        if (race->recorderTickDue)
            SendStateDelta(dt, 1);
        GameObject::Tick(dt);
    } else if (LpGame->mode.raceSettings.raceMode == kRaceModeGhostRace) {
        if (isGhost) {
            InterpolateNetworkState(dt, 1);
            if (ReceivedPositionChanged())
                GameObject::Tick(dt);
        } else {
            Vehicle::Tick(dt);
            if (race->recorderTickDue)
                SendStateDelta(dt, 1);
        }
    } else {
        Vehicle::Tick(dt);
        if (race->recorderTickDue)
            SendStateDelta(dt, 1);
        if (LpGame->playerCount > 1)
            SendStateDelta(dt, 0);
    }
    if (LpGame->mode.raceSettings.eventType == kEventTag) {
        TrackGameViewOwner* raceMode = LpGame->eventManager->FindRaceMode();
        if (raceMode->ball && raceMode->followedRacer == this && crashState) {
            if (LpGame->LpNetworkInterface->isHost)
                raceMode->SetFollowedRacer(NULL, this, 1);
            else
                SendFollowedRacer(NULL, 1);
        }
    }
    if (spawnProtectEndPending && !isRemote && race->isRacing) {
        int cursor = 0;
        int overlap = 0;
        KrustyBike* bike;
        for (bike = race->NextBike(&cursor); bike; bike = race->NextBike(&cursor)) {
            if (!bike->outOfRace && !bike->IsSpawnProtected() && bike != this) {
                overlap = collisionObject->TestMeshBounds(bike->collisionObject);
                if (overlap)
                    break;
            }
        }
        if (!overlap) {
            spawnProtected = 0;
            spawnProtectEndPending = 0;
            if (isGhost) {
                static_cast<D3DIMSoultreeObject*>(modelNode)->RemoveModifier((GameObject*)ghostMod);
                static_cast<D3DIMSoultreeObject*>(riderCharacter->modelNode)->RemoveModifier((GameObject*)ghostMod);
            }
            ApplySpawnCollisionIgnores(0);
        }
    }
    if (LpGame->debugOverlay && race->localRacer == this) {
        if (debugPage < 0) {
            int line = LpGame->debugOverlay->nextPage++;
            debugPage = line;
        }
        LpGame->debugOverlay->Title(debugPage, "KrustyBike");
        LpGame->debugOverlay->Print(debugPage, "Position/Heading=");
        LpGame->debugOverlay->Print(debugPage, "%.2f, %.2f, %.2f / (%.0f)", position.x, position.y,
                                    position.z, bodyYaw * 57.29578f);
        if (s_kbTimeTo60Armed) {
            if (forwardSpeed > 0.2f) {
                if (forwardSpeed < 60.0f * 1.46666f) {   // 60 mph in ft/s: 87.9996f, not 88
                    s_kbTimeTo60 += LpGame->frameTime;
                } else {
                    s_kbLastTimeTo60 = s_kbTimeTo60;
                    s_kbTimeTo60Armed = 0;
                }
            }
        } else if (forwardSpeed < 0.2f) {
            s_kbTimeTo60 = 0;
            s_kbTimeTo60Armed = 1;
        }
        LpGame->debugOverlay->Print(debugPage, "Last TimeTo60 = %.2f  seconds", s_kbLastTimeTo60);
        LpGame->debugOverlay->Print(debugPage, "TimeTo60 = %.2f  seconds", s_kbTimeTo60);
    }
    return 1;
}
