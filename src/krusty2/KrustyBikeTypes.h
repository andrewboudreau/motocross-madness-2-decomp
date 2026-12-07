// KrustyBikeTypes.h
//
// The records and views the racing motorbike's own code uses: its network messages, the
// garage set-up it loads with, and views of objects it reaches through inherited members,
// which it casts to where it uses them.
#ifndef KRUSTY_BIKE_TYPES_H
#define KRUSTY_BIKE_TYPES_H

struct KbBody;
struct KbSink;
struct KbChild;
struct KbObj128;
struct KbBonusTable;
class KrustyBike;

// Vectors are the shared Vec3.
#include "TrackGameGlobal.h"
#include "Bike.h"
#include "ObjectPlacement.h"

class Terrain;

#include "KrustyBikeRecords.h"

// A gate record of the Baja and Enduro events; bajaEnduroEvent's gates start nine records in.
struct KbTrackRec { Vec3 position; char pad_0x0C[0xC]; };
// The replay or ghost recorder behind netRecorder; QueueRecord appends a record.
struct KbRecorder { int QueueRecord(int type, int id, void* data, int flag); };
// Any bike, seen for its netId.
struct KbNetBike {
    char pad_0x0000[0x11bc];
    int netId;  // KrustyBike::netId
};
// Message 13 as BikeRace's handlers pass it to ApplyStateDelta: signed byte deltas of the
// position, angles, angular velocity and velocity (the fields KbBikeDeltaMessage encodes),
// then KbBikeDeltaMessage's motion and flag bits and its pose bytes, read as two ints.
#pragma pack(push, 1)
struct KbNetDelta {
    char type;                   // the message type byte; SendRaw writes it
    signed char position[3];     // x 15/64, added to deltaBasePosition
    unsigned char step;          // bit 0: in units of 8; bits 1-7: the count
    signed char angles[3];       // roll, pitch, yaw x pi/64, added to deltaBaseRoll .. deltaBaseYaw
    signed char angularVelocity[3];  // x pi/64, added to deltaBaseAngularVelocity
    signed char velocity[3];     // x 15/64, added to deltaBaseVelocity
    int motionFlags;             // motion, crash and flag bits
    int poseBytes;               // pose index and state, param, blend and lean blend
};
#pragma pack(pop)

// The state a message is decoded into (BikeRace.h's RacerStateMessage), with the names of
// that view and of the delta bases ApplyStateDelta copies in.
struct KbNetState {
    char type;                   // KbBikeMessage type (the message's type byte)
    unsigned char finishPosition;  // KbBikeMessage finishPosition
    unsigned short step;
    short lapCount;              // KbBikeMessage lapCount
    short gatesPassed;           // KbBikeMessage gatesPassed
    Vec3 position;               // deltaBasePosition
    float roll;                  // deltaBaseRoll
    float pitch;                 // deltaBasePitch
    float yaw;                   // deltaBaseYaw
    char pad_0x20[0x10];
    Vec3 angularVelocity;        // deltaBaseAngularVelocity
    Vec3 velocity;               // deltaBaseVelocity
    int poseBytes;               // KbBikeMessage's pose bytes (KbNetDelta::poseBytes)
    int time;                    // running step total (deltaBaseTime)
    int motionFlags;             // KbBikeMessage's motion and flag bits (KbNetDelta::motionFlags)
};

// Message 10: the bike's loaderKind and score.
struct KbBikePing {
    char type;                   // SendRaw writes the type byte here
    unsigned char loaderKind;            // KrustyBike::loaderKind
    char pad_0x02[2];
    float score;                 // KrustyBike::score
};

// Message 13, which SendStateDelta sends or records: byte deltas against the last state
// (ApplyStateDelta reads them as KbNetDelta), the time step and message 1's pose and flag
// bytes.
#pragma pack(push, 1)
struct KbBikeDeltaMessage {
    char type;                           // SendRaw writes the type byte here
    signed char position[3];             // x 64/15
    unsigned char coarse : 1;            // the count is in units of 8 ms
    unsigned char count : 7;             // ms since the last state
    signed char roll, pitch, yaw;        // x 64/pi
    signed char angularVelocity[3];      // x 64/pi
    signed char velocity[3];             // x 64/15
    unsigned char motion : 6;
    unsigned char pad_0x0e : 2;
    unsigned char crashDirection : 3;
    unsigned char crashed : 1;
    unsigned char spawnProtected : 1;
    unsigned char finished : 1;
    unsigned char onTrack : 1;
    unsigned char throttleOn : 1;
    unsigned char driveDisengaged : 1;
    unsigned char trickPoseHeld : 1;
    unsigned char lapGate;               // lapGate (lapCount in event types 2 and 3)
    unsigned char poseIndex : 4;
    unsigned char poseState : 4;
    unsigned char poseParam;             // x 255
    unsigned char poseBlend;             // x 255
    unsigned char poseLeanBlend;         // x 255
    unsigned char loaderKind;            // KrustyBike::loaderKind
};
#pragma pack(pop)

// The followed-racer message SendFollowedRacer builds; its header word is never written.
// request: 1 for message 0x13 (this bike touched the followed racer), 0 for 0x87;
// followedRacerId: the racer's netId.
struct KbNetPacket { int header; char request; char pad_0x5[3]; int followedRacerId; };
// An on-screen message: its text and how many seconds it shows.
struct KbMessage { char data[0x8C]; KbMessage(const char* text, float seconds); };
// The millisecond clock (timeGetTime).
unsigned int ReadClock();
// The forward and up axes from yaw, pitch and roll.
int OrientationAxesFromAngles(Vector3* forward, Vector3* up, float yaw, float pitch, float roll);
// An estimate of one over the square root of v.
float FastInvSqrtEstimate(float v);
// The network smoothing settings InterpolateNetworkState uses; Load reads them from the
// registry.
extern int g_kbLatencyHiding;
extern int g_kbRateLimiting;
extern int g_kbAllowWarping;
extern int g_kbUseLatencyThreshold;
extern int g_kbUseExtrapLimit;
extern float g_kbExtrapLimit;
extern float g_kbLatencyThreshold;
extern float g_kbWarpThreshold;
extern int g_kbUseTimeReceived;
extern int g_kbAllowNegative;
extern int g_kbInterpolate;
extern float g_kbStallThreshold;     // a remote bike's state interval at which spawn protection holds
extern float g_kbStallHoldSec;       // how long that hold lasts

// The pro circuit's bonus rules (TrackGame's proCircuit), packed: its ints sit at odd
// offsets.
#pragma pack(push, 1)
struct KbBonusTable {
    char pad_0x0000[0x40];
    int index;                   // selects base[]
    char pad_0x0044[0x1229 - 0x44];
    int base[6];
    float baseScale;
    char pad_0x1245[0x124d - 0x1245];
    float limitScale;
};
#pragma pack(pop)


struct KbSink {                    // a view of the wheel's Shock (Suspension.h)
    virtual void Reset();
    virtual void ClearForces();
};

// A collision point, as the collisionPoints array holds them.
struct KbChild {
    int pad_0[1];
    int ownerNode;   // CollisionPoint ownerNode
    char pad_8[0x9c];
    int inContact;   // CollisionPoint inContact
};
// The ghost modifier as the bike keeps it; it is created and used as a GhostMod1.
struct KbObj128 {
};


// SetConstantForce's direction: the angle in hundredths of a degree (0x4650 is 180) and an
// element that DirectInput reserves with DIEFF_POLAR, which must be 0.
struct KbEffectParams { int angle; int reserved; };
// The player's joystick (the ControlInterface's activeJoystick, see Vehicle.h) as the force
// feedback drives it.
struct KbPad {
    virtual void RemoveBindings();
    virtual void DeletingDestructor();  // ~JoystickDevice
    virtual void IsButtonDown();
    virtual void GetPovAngle();
    virtual void GetPovDirection();
    virtual void SetAutoCenter();
    virtual void CreateConstantForce(int effect, int magnitude, int duration);
    virtual void SetConstantForce(int effect, KbEffectParams* direction, int magnitude);
    virtual void SetDirection();
    virtual void CreateEnvelopedForce();
    virtual void CreateSquareWave();
    virtual void StopEffect(int effect);
    virtual void StartEffect(int effect, int iterations, int flags);
    char pad_0x04[0x8];
    int deviceKind;  // InputDevice's deviceKind: 3 when force feedback is driven
};
extern int g_kbPadActive;

// A view of the rider's animation objects, riderCharacter and wrecker.
struct KbAnim;


class Vehicle;
// The vehicle's collisionObject, seen for its mesh bounds test (CollisionObject::TestMeshBounds).
struct KbBody { int TestMeshBounds(KbBody* other); };

// The garage set-up the loader copies and forwards field by field: the engine fields to the
// bike, the rest to LoadBike (weight as a float, eqBands by address). Its layout is the
// garage options record (TrackGame.h's TrackGameGarageOptions), and the names follow it.
struct KbBikeSetup {
    int engineSize;              // -> KrustyBike::engineSize
    char fourStroke;             // -> KrustyBike::fourStroke
    char pad_0x05[0x3];
    int weight;                  // KrustyUI "Weight"; LoadBike's weight (as float)
    //! codegen: these six are floats: the loader's zero arguments for them take immediates -> KRUSTYBIKE.md#load
    float frontComp;             // SldFrontComp   -> LoadBike frontSpring
    float frontDecomp;           // SldFrontDecomp -> frontDamper
    float rearComp;              // SldRearComp    -> rearSpring
    float rearDecomp;            // SldRearDecomp  -> rearDamper
    float frontDamp;             // SldFrontDamp   -> frontRatio
    float rearDamp;              // SldRearDamp    -> rearRatio
    int eqBands[11];             // SldEQ1..11; passed by address as LoadBike's torqueTable
    int firstBand;               // -> LoadBike rpmLow
    int lastBand;                // KrustyUI "RPMUpperLimit" -> rpmHigh
    int bandStep;                // -> rpmStep
};
// A zeroed debug-heap allocation of count x size bytes, tagged with the source line.
void* DebugCalloc(unsigned int count, unsigned int size, const char* file, int line);

#endif
