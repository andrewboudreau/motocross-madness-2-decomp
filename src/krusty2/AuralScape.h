// AuralScape.h
//
// The sound scape of a race: the sound emitters placed in the scene, the
// listeners, and the choice of which emitters get a sound to play. SoundGroup
// is declared in PCAudio.h and SoundInterface in SoundInterface.h.
#ifndef AURAL_SCAPE_H
#define AURAL_SCAPE_H

#include "GameObject.h"
#include "MatrixUtil.h"
#include "PCAudio.h"
#include "SoundInterface.h"

class AuralScape;
class SoultreeObject;
class Terrain;

// A listener, of which AuralScape keeps two: the owner and a DirectSound 3D
// listener. Every setter is deferred (apply 1) and returns whether the call
// succeeded.
class AuralScapeListener {
public:
    AuralScapeListener();
    ~AuralScapeListener(); // releases the listener
    // Queries a listener and sets its doppler and rolloff
    // factors and a distance factor of 0.3048 (feet).
    int Initialize(AuralScape* owner, float doppler, float rolloff);
    int CommitDeferredSettings();
    int SetDistanceFactor(float factor);
    int SetDopplerFactor(float factor);
    int SetRolloffFactor(float factor);
    int SetOrientation(Vector3 front, Vector3 top);
    int GetPosition(Vector3* position);
    int SetPosition(Vector3 position);
    int SetVelocity(Vector3 velocity);

    AuralScape* ownerScape;
    IDirectSound3DListener* soundListener;
};

// A named sound placed in the scene; AuralScape decides which emitters get
// a Sound.
class SoundEmitter : public GameObject {
public:
    SoundEmitter(AuralScape* scape, SoundGroup* group, int type, int flags);
    virtual ~SoundEmitter();
    // Derives the velocity from the last move.
    virtual int Tick(float frameTime);

    // Records the settings, checks `name` exists in the Res
    // archive and joins the scape; releases itself and returns 0 on failure.
    SoundEmitter* Create(RenderTarget* target, const char* name, DS3DBuffer params,
                                        unsigned long flags, float oneShotDistance,
                                        float randomTriggerPercent, int is2D, int force2D);
    void SetSoundParameters(DS3DBuffer params);
    void SetPositionAndVelocity(Vector3* position, Vector3* velocity); // either may be null
    // The distance to the nearest listener; sets bit 1 when
    // the emitter can be heard.
    void UpdateListenerDistance(int count, AuralScapeListener** listeners);
    int IsPlaying();
    int SetVolume(long volume);
    int SetPan(long pan);
    int Stop();
    int LoadSound(unsigned long flags);
    void ReleaseSound();
    int Play();

    AuralScape* ownerScape;
    SoundGroup* emitterGroup;
    Sound* loadedSound;
    float oneShotRange;                       // one-shot distance
    float triggerPercent;                     // random trigger percent (100)
    short emitterType;
    int serialNumber;                         // numbered in creation order
    char fileName[0x104];
    unsigned long emitterFlags;               // flags: 1 one-shot, 2 3D, 4, 8 loop, 0x10/0x20 buffer kind
    DS3DBuffer soundParameters;
    Vector3 previousPosition;
    float listenerDistance;                   // distance to the nearest listener
    unsigned char oneShotFired : 1;
    unsigned char audible : 1;
    unsigned char field_0x1a0_bit2 : 1;
    unsigned char forced2D : 1;               // Create's force2D argument; LoadSound then selects buffer kind 0x20
    unsigned char started : 1;
};

// An emitter that follows a model part.
class SoultreeSoundEmitter : public SoundEmitter {
public:
    SoultreeSoundEmitter(AuralScape* scape, SoundGroup* group, int type, int flags);
    virtual int Tick(float frameTime);

    // SoundEmitter's loader, then the part (and its child
    // `partName`) to follow.
    SoultreeSoundEmitter* CreateFollowing(RenderTarget* target, const char* name, const char* partName,
                                                SoultreeObject* part, DS3DBuffer params,
                                                unsigned long flags, float oneShotDistance,
                                                float randomTriggerPercent, int is2D, int force2D);

    SoultreeObject* followedPart;
    SoultreeObject* childPart;
};

class Scene;  // SceneManager.h

// The scape itself, which QuarryStuntEvent.cpp creates.
class AuralScape : public GameObject {
public:
    explicit AuralScape(int flags);
    // Updates the emitters, the reverb and the listeners, and
    // fills the "Audio" debug page.
    virtual int Tick(float frameTime);

    AuralScape* Create(RenderTarget* target, int sounds);
    int NextListenerNumber();
    int AddListener(int index, float doppler, float rolloff);
    void SetListener(int index, Vector3* position, Vector3* front, Vector3* top,
                               Vector3* velocity);
    void PickEmittersToPlay();
    void UpdateListenerDistances();                // each emitter's nearest listener
    int AddEmitter(SoundEmitter* emitter);
    int RemoveEmitter(SoundEmitter* emitter);

    int listenerNumber;
    int soundBudget;
    int soundsLoaded;
    int listenerCount;
    AuralScapeListener* listeners[2];
    ContainerList<SoundEmitter*> allEmitters;
    ContainerList<SoundEmitter*> audibleEmitters;
    ContainerList<SoundEmitter*> playingEmitters;
    ContainerList<SoundEmitter*> waitingEmitters; // waiting for a sound
    Scene* reverbOwner;                       // the event scene; its environment->enviroID[zone] picks the reverb
    Terrain* groundSubject;
    int debugPage;
    unsigned char reverbEnabled : 1;
};

// Volume (and pan, always 0) for a sound `distance` from the
// listener: 0 inside `minDistance`, -2500 at `maxDistance` and beyond.
void VolumeForDistance(Vector3* listener, Vector3* position, float distance, float minDistance,
                           float maxDistance, long* volume, long* pan);

#endif
