// KrustyBikeRecords.h
//
// Records KrustyBike holds by value: the AI's racing line, and the network
// message, received states and sent state of a bike.
#ifndef KRUSTY_BIKE_RECORDS_H
#define KRUSTY_BIKE_RECORDS_H
#include "Vec3.h"

struct BikeAIRacingLine {
    int count;
    int index;          // current segment
    float t;            // parameter along the current segment
    Vec3 points[200];
    float targetSpeed;  // UpdateAIRacingLine sets 40 or 1000, PredictPathMotion the
                        //        takeoff speed (at least 40)
    float accelLimitScale;  // SimulateLookAhead caps the rear wheel's acceleration at it x speedTable[speed] (1.5 when there is no path)
    float lookAhead;
};

// A bike's state as SendFullState sends it to the other players and records
// it; most fields copy the KrustyBike member of the same name.
struct KbBikeMessage {
    char type;                           // SendRaw writes the message type here
    unsigned char finishPosition;
    short elapsedMs;                     // ms since the state's last send (time - state->time)
    short lapCount;
    short gatesPassed;
    Vec3 position;
    float roll, pitch, yaw;
    float lastLapTime;
    int field_0x24;
    float fastestLap;
    float timeBehindLeader;
    Vec3 angularVelocity;                // (y plus the turn rate)
    Vec3 velocity;
    unsigned char poseIndex : 4;
    unsigned char poseState : 4;
    unsigned char poseParam;             // x 255
    unsigned char poseBlend;             // x 255
    unsigned char poseLeanBlend;         // x 255
    unsigned int time;
    unsigned char motion : 6;            // crash motion (17 without one)
    unsigned char pad_0x50 : 2;
    unsigned char crashDirection : 3;
    unsigned char crashed : 1;
    unsigned char spawnProtected : 1;    // IsSpawnProtected
    unsigned char finished : 1;          // hasFinished
    unsigned char onTrack : 1;
    unsigned char throttleOn : 1;
    unsigned char driveDisengaged : 1;
    unsigned char trickPoseHeld : 1;
    unsigned char lapGate;  // lapCount in the Nationals and Supercross events
    unsigned char loaderKind;
};

struct KbBikeNetState : KbBikeMessage {
    unsigned int timeReceived;           // local clock when it arrived
    int fullState;                       // 1 for a full state (message 1), 0 after a delta (13): the lap/race fields are valid
};

struct KbBikeState {
    Vec3 position;
    float roll, pitch, yaw;
    Vec3 angularVelocity;
    Vec3 velocity;
    int field_0x30;
    unsigned int time;
    // What message 13's byte deltas could not carry (SendStateDelta), per value.
    Vec3 velocityError;
    Vec3 positionError;
    Vec3 angularVelocityError;
    float rollError;
    float pitchError;
    float yawError;
    float timer;                         // seconds since the last full message
};

#endif
