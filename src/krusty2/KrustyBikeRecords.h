#ifndef KRUSTY_BIKE_RECORDS_H
#define KRUSTY_BIKE_RECORDS_H
#include "Vec3.h"

// Value records embedded in the canonical KrustyBike class.
struct BikeAIRacingLine {
    int count;
    int index;          // current segment
    float t;            // parameter along the current segment
    Vec3 points[200];
    float targetSpeed;  // 0x00414370 writes 40 or 1000, 0x0040d200 the
                        //        takeoff speed (clamped to >= 40.0f)
    float accelLimitScale;  // 0x0040eca0 caps the rear wheel's acceleration at it x speedTable[speed] (1.5f when there is no path)
    float lookAhead;
};

struct KbBikeMessage {
    char type;                           // SendRaw (0x004ad280) writes the type byte here
    unsigned char finishPosition;  // KrustyBike+0x784 finishPosition (0x0049276c)
    short elapsedMs;                     // ms since the state's last send (time - state->time)
    short lapCount;  // KrustyBike+0x7a0 lapCount (0x004926f5)
    short gatesPassed;  // KrustyBike+0x790 gatesPassed (0x00492700)
    Vec3 position;
    float roll, pitch, yaw;
    float lastLapTime;  // KrustyBike+0x74c lastLapTime (0x00492746)
    int field_0x24;
    float fastestLap;  // KrustyBike+0x750 fastestLap (0x00492719)
    float timeBehindLeader;  // KrustyBike+0x770 timeBehindLeader (0x00492737)
    Vec3 angularVelocity;                // (y plus the turn rate)
    Vec3 velocity;
    unsigned char poseIndex : 4;
    unsigned char poseState : 4;
    unsigned char poseParam;             // x 100
    unsigned char poseBlend;             // x 100
    unsigned char poseLeanBlend;         // x 100
    unsigned int time;
    unsigned char motion : 6;            // crash motion (17 without one)
    unsigned char pad_0x50 : 2;
    unsigned char crashDirection : 3;
    unsigned char crashed : 1;
    unsigned char spawnProtected : 1;    // vehicle slot 51
    unsigned char finished : 1;          // +0x7a4
    unsigned char onTrack : 1;           // +0x78c
    unsigned char throttleOn : 1;        // +0x478
    unsigned char driveDisengaged : 1;   // +0x479
    unsigned char trickPoseHeld : 1;     //       +0x153c
    unsigned char lapGate;  // KrustyBike+0x7b8 lapGate (0x00492892; +0x7a0 in modes 2 and 3)
    unsigned char loaderKind;  // KrustyBike+0x11c0 loaderKind (0x00492723)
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
    // What message 13's byte deltas could not carry (0x00492ad0), per value.
    Vec3 velocityError;
    Vec3 positionError;
    Vec3 angularVelocityError;
    float rollError;
    float pitchError;
    float yawError;
    float timer;                         // seconds since the last full message
};

#endif
