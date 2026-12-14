// RaceSound.h
//
// The race's sound: an engine channel per racer, streamed from the sample
// sets of audio_16.ini or audio_08.ini, the listener at the race camera, and
// the crowd, crash, score and lap sounds.
#ifndef RACE_SOUND_H
#define RACE_SOUND_H

#include "GameObject.h"
#include "MatrixUtil.h"
#include "PCAudio.h"

class KrustyBike;
class BikeRace;

class KrustyBikeCamera;

// An engine channel, one per racer (RaceSound has eleven). Each owns a
// 44100-byte sample buffer; RaceSound's streamChannel is streamed into its
// Sound in two halves (StartStream, RefillStream).
struct EngineSoundChannel {
    KrustyBike* channelRacer;        // racer
    Sound* channelSound;
    int voiceIndex;                        // -1 when reset
    int engine;                            // engine (125/250/400 section) indexing the sample sets
    int sampleKind;                        // sample playing: 1 idle, 2 low/mid/high torque, 3 power band,
                                           // 4 sputter, 5 decel, 6 rev
    int sampleBytes;                       // bytes in streamSample
    int sampleOffset;                      // bytes of streamSample consumed
    int fillHalf;                          // half being filled (1 or 2)
    int nextSampleKind;                    // kind to stream after this one (0: loop it)
    int wasThrottleOn;                     // racer throttle last frame (written by UpdateRacerSounds)
    int wasDriveEngaged;                   // driveEngaged last frame (a throttle after the drive drops out plays a rev)
    int wasAirborne;                       // racer airborne last frame (the LandHard cue)
    int airRevArmed;                       // throttle released after 0.2 s airborne: the next throttle plays a rev
    int groundRevArmed;                    // throttle released on the ground: the next throttle plays a rev (when driveEngaged is clear)
    void* streamSample;                     // sample being streamed
    float airborneTime;                     // seconds airborne
    int field_0x40;
    int speed;                             // racer prevSpeed * 0.68182, against the *MaxSpeed limits
    int driveEngaged;                      // 1 unless the racer's driveDisengaged is set (UpdateRacerSounds, every frame)
    int cameraDistance;                    // GroundDistance from the camera; 1000000 when reset
    void* sampleBuffer;                     // 44100-byte buffer
};

// The EAX 1.0 listener settings for PCSoundInterface's
// SetEAXListenerParameters: an environment index, its volume, decay time and
// damping.
struct EaxReverbProperties {
    unsigned long environment;
    float volume;
    float decayTime;
    float damping;
};

class RaceSound : public GameObject {
public:
    explicit RaceSound(int flags);
    virtual ~RaceSound();
    virtual void Disable();
    virtual void Enable();
    virtual int Tick(float frameTime);
    virtual int OnControlPress(ControlEvent* event, InputButtonState* entry);
    virtual int OnActivate();

    // Creates the sound groups and loads every sample; returns this.
    // BikeRace's Create passes its renderContext, itself, its raceCamera
    // and 6.
    RaceSound* Create(RenderTarget* owner, BikeRace* view, KrustyBikeCamera* camera,
                                     int racers);
    // Assigns the racers to channels and resets the listener and
    // the 3D distances.
    void AssignChannels();
    int UpdateRacerSounds(float frameTime); // per-racer sounds
    // Plays a random "wreck%02d.wav" (wreckSounds) or "fall%02d.wav"
    // (fallSounds) sound at `racer`; the index, or 0 after ten busy tries.
    int PlayWreckSound(KrustyBike* racer);
    int PlayFallSound(KrustyBike* racer);
    // The ground distance between two points, 500 when either
    // axis is further apart than that.
    float GroundDistance(Vector3* a, Vector3* b);
    void StartStream();         // starts the stream
    void RefillStream();         // refills a half
    // Reads the raw sample `name` from Audio.res into a new
    // buffer; its size goes to *size (both 0 on failure).
    void ReadSample(const char* name, void** data, int* size);
    // Loads `name` from Audio.res into `sound`.
    int LoadSound(Sound* sound, const char* name, int flags, int controls);
    // Plays `sound` while sound is on (`network` sounds only in
    // network games); `stop` rewinds it first.
    void PlayIfEnabled(Sound* sound, int network, int stop, int loop, int unused);
    void PlayScoreSounds(KrustyBike* racer, float score);
    // KrustyBike's contact callbacks report each impulse to the race sound;
    // the body is empty.
    void NotifyContactImpulse(void* racer, float impulse, int eventKind);
    void PlayItSound();         // plays itSound
    // The qsort callback that orders channels by cameraDistance.
    static int CompareChannels(const void* a, const void* b);

    KrustyBike* listenerRacer;        // listener's racer
    int field_0x30;
    BikeRace* raceView;
    KrustyBikeCamera* listenerCamera;
    SoundGroup* engineGroup;               // engine voices and LandHard01
    SoundGroup* field_0x40;
    SoundGroup* effectsGroup;              // launch, bonus, wreck/fall and waypoint sounds
    SoundGroup* field_0x48;
    SoundGroup* crowdSounds;               // crowd sounds (network games); OnControlPress sets its volume
    long musicVolume;                      // music volume: 0, -500 or -10000
    int eaxEnabled;                       // EAX environment on
    int field_0x58;
    int field_0x5c;
    int field_0x60;
    int field_0x64;
    WaveFileHeader waveHeader;         // the header ReadSample reads
    int channelsInUse;                       // channels in use
    EngineSoundChannel engineChannels[11];
    EngineSoundChannel* streamChannel; // streamed channel
    KrustyBike* currentRacer;       // racer being updated
    Sound* engineVoices[4];                // the four engine voices
    int engineVoiceInUse[4];                   // voice in use
    // Engines present in the race (audio_*.ini sections "125", "250", "400",
    // chosen by the racers' engineSize and fourStroke), the divisor applied
    // to each engine's sample counts, the listener's engine and the number of
    // engines present (Create).
    int enginePresent[3];
    int sampleDivisor[3];
    int listenerEngine;
    int engineCount;
    // Engine speeds that select the next sample set, per engine.
    int lowTorqueMaxSpeed[3];              // "LowTorqueMaxSpeed" (20)
    int midTorqueMaxSpeed[3];              // "MidTorqueMaxSpeed" (55)
    int highTorqueMaxSpeed[3];             // "HighTorqueMaxSpeed" (100)
    unsigned char field_0x4a0[0x83c - 0x4a0];
    Sound* landHardSound;                   // "LandHard01.wav" (played on landing)
    // Eight sample sets of three engines by ten samples (data, then byte
    // counts, then the number loaded per engine).
    void* idleSamples[3][10];              // "idle_%d"
    void* lowTorqueSamples[3][10];         // "LowTorque_%d"
    void* midTorqueSamples[3][10];         // "MidTorque_%d"
    void* highTorqueSamples[3][10];        // "HighTorque_%d"
    void* powerBandSamples[3][10];         // "PowerBand_%d"
    void* decelSamples[3][10];             // "Decel_%d"
    void* sputterSamples[3][10];           // "Sputter_%d"
    void* revSamples[3][10];               // "Rev_%d"
    int idleSampleBytes[3][10];
    int lowTorqueSampleBytes[3][10];
    int midTorqueSampleBytes[3][10];
    int highTorqueSampleBytes[3][10];
    int powerBandSampleBytes[3][10];
    int decelSampleBytes[3][10];
    int sputterSampleBytes[3][10];
    int revSampleBytes[3][10];
    unsigned char field_0xfc0[0x1128 - 0xfc0];
    int idleCount[3];                      // "TotalIdle" / divisor
    int lowTorqueCount[3];                 // "TotalLowTorque"
    int midTorqueCount[3];                 // "TotalMidTorque"
    int highTorqueCount[3];                // "TotalHighTorque"
    int powerBandCount[3];                 // "TotalPowerBand"
    int decelCount[3];                     // "TotalDecel"
    int sputterCount[3];                   // "TotalSputter"
    int revCount[3];                       // "TotalRev"
    unsigned char field_0x1188[0x11ac - 0x1188];
    Sound* bonusSound;                     // "bonus.wav"
    Sound* itSound;                        // "It.wav"
    Sound* launchSound;                    // "launch.wav"
    Sound* wreckSounds[6];                 // "wreck01.wav".."wreck06.wav"
    Sound* fallSounds[6];                  // "fall01.wav".."fall06.wav"
    Sound* crowdLoop;                      // "CrowdLoop.wav" (network games)
    Sound* applause1;                      // "applause01.wav"
    Sound* applause2;                      // "applause02.wav"
    Sound* applause3;                      // "applause03.wav"
    Sound* booSound;                       // "boo_01.wav"
    Sound* ohSound;                        // "oh_01.wav"
    int field_0x1200;
    Sound* waypointSound;                  // "Waypoint.wav"
    int assignChannelsPending;            // set by the constructor; Tick assigns the channels and clears it
    int crashHandled[11];                     // set once the sounds of a racer's crash (crashState) started
    int racerWreckSound[11];
    int racerFallSound[11];
    int lastListenerLap;                  // listener's lap count last frame (the waypoint cue)
    int lastListenerGate;                 // listener's lapGate last frame
    int bytesPerSample;                    // 2 with audio_16.ini, 1 with audio_08.ini
    int lastListenerPosition;                 // listener's last position (99 initially)
    KrustyBike* lastListenerRacer;     // listener's racer last frame
    float ohClock;                            // seconds since oh_01.wav
    float applauseClock;                      // seconds since applause01/02
    float stuntApplauseClock;                 // seconds since PlayScoreSounds' applause
};

#endif
