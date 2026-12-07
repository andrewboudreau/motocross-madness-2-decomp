// BikeRace.h
//
// The race and what it shares with the racers, the race events and the
// replay recorder: the network messages and replay records, the Tag event's
// ball, KrustyUI's bike records, the AI's debug lines and the recorder's
// callback. The BikeRace class itself is in BikeRaceCore.h.
#ifndef BIKE_RACE_H
#define BIKE_RACE_H

#include <float.h>

#include "FollowCamera.h"
#include "KrustyBikeCamera.h"
#include "D3DIMSoulTree.h"
#include "DebugAlloc.h"
#include "DebugOverlay.h"
#include "ObjectPicker.h"
#include "InGameProcs.h"
#include "JoystickDevice.h"
#include "KeyboardDevice.h"
#include "MatrixUtil.h"
#include "RaceStatus.h"
#include "KrustyVCR.h"
#include "Recorder.h"
#include "SceneManager.h"
#include "Track.h"
#include "TrackGame.h"
#include "Wrecker.h"

class CollisionObject;  // CollisionObject.h
class KrustyBike;  // KrustyBikeCore.h
class ProjectedShadow;  // ProjectedShadow.h
class Terrain;  // Terrain.h
class LightManager;
struct TextureContext;
struct BikeEngineSetup;
struct ReceivedRacerState;
struct RacerDeltaMessage;


// The chat overlay the race (chatOverlay) shares with the race events.
class ChatOverlay;

class BikeRace;

// A bike's engine setup: CreateRacers copies TrackGameMode's garageOptions
// into it and fills it from KrustyUI's garage tables for the bike class of the
// engine size.
struct BikeEngineSetup {
    int engineSize;                           // as the racer's engineSize
    int fourStroke;                           // KrustyUI "BikeFourStroke_%02d"; as the racer's fourStroke
    int weight;                               // KrustyUI "Weight"
    unsigned char suspension[0x24 - 0x0c];    // the garage record's six suspension floats (KbBikeSetup frontComp to rearDamp)
    int presetCurve[11];                      // KrustyUI's preset 0 curve
    int rpmLowerLimit;                        // "RPMLowerLimit"
    int rpmUpperLimit;                        // "RPMUpperLimit"
    int rpmStep;                              // a tenth of their range
};

// A racer's network state (network message 1). Its fields are KbBikeMessage's,
// the layout the sending racer builds.
struct RacerStateMessage {
    char type;                                // SendRaw writes the message type here
    char finishPosition;
    short elapsedMs;
    short lapCount;
    short gatesPassed;
    Vector3 position;  // copied to the racer's deltaBasePosition
    int roll;  // copied raw to the racer's deltaBaseRoll
    int pitch;  // copied raw to the racer's deltaBasePitch
    int yaw;  // copied raw to the racer's deltaBaseYaw
    float lastLapTime;
    unsigned char field_0x24[0x28 - 0x24];
    float fastestLap;  // RecordFrame copies it to the racer's fastestLap
    int timeBehindLeader;  // replayed into the racer's timeBehindLeader
    Vector3 angularVelocity;  // copied to the racer's deltaBaseAngularVelocity
    Vector3 velocity;  // copied to the racer's deltaBaseVelocity
    unsigned char poseBytes[0x4c - 0x48];     // pose index and state, param, blend and lean blend (KbNetState::poseBytes)
    int time;  // in milliseconds; RecordFrame overwrites it with the replay time
    // KbNetState::motionFlags: KbBikeMessage's motion, crash and flag bits,
    // then lapGate.
    //! codegen: the placeholder name keeps BikeRace.obj's COMDAT order -> NAMING.md#held-back-racerstatemessage-field_0x50
    unsigned char field_0x50[0x54 - 0x50];
    char racerIndex;
    unsigned char pad_0x55[0x58 - 0x55];      // tail padding: the message's ints round its size up to a multiple of four
};

// Network message 13; KrustyBike::ApplyStateDelta applies it.
struct RacerDeltaMessage {
    unsigned char field_0x00[0x16];
    char racerIndex;
};

// Network message 10: a racer's score.
struct RacerScoreMessage {
    char type;                                // SendRaw writes the message type here
    char racerIndex;
    unsigned char pad_0x02[0x04 - 0x02];      // KbBikePing's padding before the float
    float racerScore;  // the sending racer's score (KbBikePing); copied to the racer's score
};

// Network messages 0x84 (a time stamp) and 0x85 (text in place of the time
// stamp).
struct TimeStampMessage {
    int header;                               // SendRaw writes the message type in its first byte and the sequence in its last two
    unsigned int timeStamp;                   // sender's time stamp
};

// One of a racer's received states (KrustyBike::states, newest first).
struct ReceivedRacerState {
    RacerStateMessage state;
    int messageFlags;                         // the message's flags
    int fresh;
};



#include "BikeRaceNode.h"

#include "RaceGateEvent.h"

// The replay recorder's record kind -1 (a tick): the time played and the
// tick count.
struct VcrTickRecord {
    float time;                               // recorded length at the tick
    int tickCount;                            // ticks recorded so far
};

// Record kind 0x11: the tag ball's state, field for field the ball's own.
// Kind 0x10's deltas (TagBallStateDelta) accumulate into the ball's copy of
// it.
struct TagBallState {
    short header;                             // SendRaw writes the message type here
    unsigned short timeStep;                  // the delta's step; the ball's runningTime advances by it
    Vector3 position;
    float roll;
    float pitch;
    float yaw;
    Vector3 angularVelocity;
    Vector3 velocity;
    int runningTime;
    int field_0x38;
};

// Record kind 0x10: byte deltas of the ball's state, 0.234375 per unit for
// position and velocity and pi/64 for the rest (the layout of network
// message 13, which KrustyBike::ApplyStateDelta applies).
struct TagBallStateDelta {
    char type;                                // the message type (as KbNetDelta::type)
    signed char position[3];                  // x 0.234375
    unsigned char step;                       // bit 0: units of 8, bits 1-7: count
    signed char angles[3];                    // roll, pitch, yaw x pi/64
    signed char angularVelocity[3];           // x pi/64
    signed char velocity[3];                  // x 0.234375
};

// One of the ball's four received states (newest first).
struct TagBallReceivedState {
    TagBallState record;                      // the kind 0x11 record
    int recordTime;                           // the record's time
    int fresh;
};

// Record kind 0x87: the racer the view follows, by its netId.
struct VcrFollowRecord {
    int header;                               // SendRaw writes the message type in its first byte and the sequence in its last two
    char request;                             // KbNetPacket::request; PickFollowedRacer clears it for message 0x87
    unsigned char pad_0x05[0x08 - 0x05];      // KbNetPacket's padding before the int
    int followedRacerId;  // the followed racer's netId; RecordFrame finds the racer by it
};

// The Tag event's ball (TrackGame's tagEvent->ball). FollowRacer.cpp
// implements both methods.
class TagBall {
public:
    // Adds a kind 0x10 delta to the ball's state and stores the result in
    // `part`, as KrustyBike::ApplyStateDelta applies message 13.
    void ApplyReplayDelta(const TagBallStateDelta* delta, TagBallReceivedState* part);
    void SetRecorder(KrustyVCR* vcr); // keeps it in recorder

    unsigned char field_0x000[0x10a];
    unsigned char asleep;                     // SoultreePhysicsBaseObject::asleep; SetFollowedRacer clears it
    unsigned char field_0x10b[0x21c - 0x10b];
    // The ball's D3DIMSoultreeObject (SoultreePhysicsObject layout); VisualCue's
    // Tick turns the cue toward its position (SoultreeObject::GetPosition).
    unsigned char sceneObject[0x4f8 - 0x21c];
    int hasState;
    TagBallReceivedState* receivedStates[4];  // newest first; RecordFrame rotates them
    unsigned char field_0x50c[0x5d4 - 0x50c];
    Vector3 velocity;
    Vector3 position;
    Vector3 angularVelocity;
    float roll;
    float pitch;
    float yaw;
    int runningTime;
    unsigned char field_0x608[0x708 - 0x608];
    KrustyVCR* recorder;
};

// KrustyUI's manufacturer records (manufacturers; Tick's debug page names the
// player's bike model from modelFile) and its bike records (bikes), whose
// manufacturer indexes them.
struct BikeRaceManufacturerRecord {
    unsigned char displayName[0x40];          // KrustyUIModelRecord::displayName, "Name" (SelectGamePicProcs.h)
    char modelFile[0xc8 - 0x40];  // KrustyUI entry "ModelFile"/"File" (KrustyUIModelRecord::modelFile)
};

struct BikeRaceBikeRecord {
    int manufacturer;  // index into KrustyUI's manufacturers
    unsigned char displayName[0x48 - 0x04]; // KrustyUIBikeRecord::displayName, "BikeName_%02d"
    char texture[0x40];                       // KrustyUIBikeRecord texture ("BikeTexture_%02d"); CreateRacers resolves it to the AI bike's texture
    int engineSizeSelectable;                 // KrustyUIBikeRecord engineSizeSelectable
    int engineSize;
    int fourStroke;                           // KrustyUI "BikeFourStroke_%02d"
};

// The highlighted row of the "Soultree LOD (%s)" debug page: SetRowHighlight
// marks row + 1, the arrow keys act on it and Enter advances it, wrapping
// back to 2.
extern int g_LodDebugSelectedRow;

#include "BikeRaceCore.h"

inline void BikeRace::FreeGateList()
{
    if (gateList != NULL) {
        while (gateList != NULL) {
            RaceGate* node = gateList;
            gateList = node->nextGate;
            DebugFree(node, __FILE__, 211);
        }
        gateList = NULL;
    }
}

// The debug picker's hit callback (OnControlPress hands it to
// ObjectPicker::Create): stores what was hit in the current race's picker.
void PickerHitCallback(CollisionObject* self, CollisionObject* other);
// Debug line end points and their flags, which Render3D draws (red when the
// flag is set, else green). BikeAI's obstacle query, QuerySegmentObstacles,
// stores its segment and four copies of it, clears the five flags and sets
// each one when that segment touches an object; RaceStatus's AdvanceGate
// writes the gate lines and BikeAI's path look-ahead, PredictPathMotion, the
// target line.
extern int g_ObstacleDebugUpperHit;
extern int g_ObstacleDebugHit;
extern int g_ObstacleDebugLowerHit;
extern int g_ObstacleDebugLeftHit;
extern int g_ObstacleDebugRightHit;
extern Vector3 g_ObstacleDebugUpperLine[2]; // the segment raised by 3
extern Vector3 g_ObstacleDebugLine[2];      // the segment
extern Vector3 g_ObstacleDebugLowerLine[2]; // the segment lowered by 1.5
extern Vector3 g_ObstacleDebugLeftLine[2];  // the segment moved 3 against its side vector
extern Vector3 g_ObstacleDebugRightLine[2]; // the segment moved 3 along it
extern Vector3 g_GateDebugBoxLine[2];
extern Vector3 g_GateDebugDirectionLine[2];
extern Vector3 g_PathTargetDebugLine[2];    // position to path target, both raised by 3

// The callback the race gives the replay recorder (a RecorderCallbackProc):
// it stores the replay time in milliseconds, then hands the record to
// RecordFrame.
int RecorderCallback(int kind, void* data, int flag, int recorderId, int* keep, int time,
                     int* milliseconds);
// Sorts `keys` in descending order, moving `values` along with them.
void SortDescending(int* keys, int* values, int count);

#endif
