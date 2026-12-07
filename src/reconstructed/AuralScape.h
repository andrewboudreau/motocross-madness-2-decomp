#pragma once

// AuralScape.h -- the reconstructed D:\aardvark\VC\krusty2\AuralScape.cpp
// (literal __FILE__ at 0x005667e8, lines 130 and 717). Code
// 0x00401a30..0x00403d4b, between Arrow.cpp and BackgroundImage.cpp; see
// AuralScape.cpp for the extent evidence.
//
// Confirmed (tier 1) by RTTI: SoundGroup : GameObject (vtable 0x00550500),
// SoundInterface (root, vtable 0x00550570, one slot), SoundEmitter :
// GameObject (0x0055057c), SoultreeSoundEmitter : SoundEmitter (0x005505f8)
// and AuralScape : GameObject (0x00550668), all with 27-slot GameObject
// vtables except SoundInterface. SoundGroup is declared in PCAudio.h and
// SoundInterface in SoundInterface.h. Allocation sizes: SoundEmitter 0x1a4
// and SoultreeSoundEmitter 0x1ac (SceneManager.cpp). Member and method names
// are provisional (tier 3); DirectSound roles follow the interface slots.

#include "GameObject.h"
#include "MatrixUtil.h"
#include "PCAudio.h"
#include "SoundInterface.h"

class AuralScape;
class SoultreeObject;
class Terrain;

// 8-byte listener record AuralScape keeps two of (not RTTI-typed): the
// owner and a DirectSound 3D listener. Every setter is deferred (apply 1)
// and returns whether the call succeeded.
class AuralScapeListener {
public:
    AuralScapeListener();  // folded body 0x004676a0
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

    AuralScape* ownerScape;                   // +0x00
    DirectSound3DListener* soundListener;      // +0x04
};

// RTTI: SoundEmitter : GameObject (0x1a4 bytes). A named sound placed in
// the scene; AuralScape decides which emitters get a Sound.
class SoundEmitter : public GameObject {
public:
    SoundEmitter(AuralScape* scape, SoundGroup* group, int type, int flags);
    virtual ~SoundEmitter(); // 0x00402200 (deleting wrapper 0x004021e0)
    // Derives the velocity from the last move.
    virtual int Tick(float frameTime);

    // Records the settings, checks `name` exists in the Res
    // archive and joins the scape; releases itself and returns 0 on failure.
    SoundEmitter* Create(void* target, const char* name, DS3DBuffer params,
                                        unsigned long flags, float oneShotDistance,
                                        float randomTriggerPercent, int is2D, int force2D);
    void SetSoundParameters(DS3DBuffer params);
    void SetPositionAndVelocity(Vector3* position, Vector3* velocity); // either may be null
    // The distance to the nearest listener; sets bit 1 when
    // the emitter can be heard.
    void UpdateListenerDistance(int count, AuralScapeListener** listeners);
    int IsPlaying();             // whether playing
    int SetVolume(long volume);
    int SetPan(long pan);
    int Stop();             // stops
    int LoadSound(unsigned long flags); // loads the sound
    void ReleaseSound();            // releases the sound
    int Play();             // starts playing

    AuralScape* ownerScape;                   // +0x2c
    SoundGroup* emitterGroup;                 // +0x30
    Sound* loadedSound;                       // +0x34
    float oneShotRange;                       // +0x38 one-shot distance
    float triggerPercent;                     // +0x3c random trigger percent (100)
    short emitterType;                        // +0x40 type
    int serialNumber;                         // +0x44 serial number (0x00577734)
    char fileName[0x104];                     // +0x48 file name
    unsigned long emitterFlags;               // +0x14c flags: 1 one-shot, 2 3D, 4, 8 loop, 0x10/0x20 buffer kind
    DS3DBuffer soundParameters; // +0x150
    Vector3 previousPosition;                 // +0x190 previous position
    float listenerDistance;                   // +0x19c distance to the nearest listener
    unsigned char oneShotFired : 1;           // +0x1a0 one-shot fired
    unsigned char audible : 1;                // +0x1a0 audible
    unsigned char field_0x1a0_bit2 : 1;
    unsigned char forced2D : 1;               // +0x1a0 Create's force2D argument; LoadSound then selects buffer kind 0x20
    unsigned char started : 1;                // +0x1a0 started
};

// RTTI: SoultreeSoundEmitter : SoundEmitter (0x1ac bytes): an emitter that
// follows a model part.
class SoultreeSoundEmitter : public SoundEmitter {
public:
    SoultreeSoundEmitter(AuralScape* scape, SoundGroup* group, int type, int flags);
    // Implicit destructor 0x004029e0 (deleting wrapper 0x004029c0): a tail
    // jump to ~SoundEmitter without a vptr store.
    virtual int Tick(float frameTime);

    // SoundEmitter's loader, then the part (and its child
    // `partName`) to follow.
    SoultreeSoundEmitter* CreateFollowing(void* target, const char* name, const char* partName,
                                                SoultreeObject* part, DS3DBuffer params,
                                                unsigned long flags, float oneShotDistance,
                                                float randomTriggerPercent, int is2D, int force2D);

    SoultreeObject* followedPart;         // +0x1a4
    SoultreeObject* childPart;            // +0x1a8
};

class Scene;  // SceneManager.h

// RTTI: AuralScape : GameObject. Created by QuarryStuntEvent.cpp
// (0x004dee5c..0x004deec4).
class AuralScape : public GameObject {
public:
    explicit AuralScape(int flags);
    // Implicit destructor 0x00402e80 (deleting wrapper 0x00402e60): no vptr
    // store, then the four lists and ~GameObject.
    // Updates the emitters, the reverb and the listeners, and
    // fills the "Audio" debug page.
    virtual int Tick(float frameTime);

    AuralScape* Create(void* target, int sounds);
    int NextListenerNumber();                  // next number
    int AddListener(int index, float doppler, float rolloff);
    void SetListener(int index, Vector3* position, Vector3* front, Vector3* top,
                               Vector3* velocity);
    void PickEmittersToPlay();                 // picks the emitters to play
    void UpdateListenerDistances();                // inline: each emitter's nearest listener
    int AddEmitter(SoundEmitter* emitter);
    int RemoveEmitter(SoundEmitter* emitter);

    int listenerNumber;                       // +0x2c
    int soundBudget;                          // +0x30 sound budget
    int soundsLoaded;                         // +0x34 sounds loaded
    int listenerCount;                        // +0x38 listener count
    AuralScapeListener* listeners[2];         // +0x3c
    ContainerList<SoundEmitter*> allEmitters; // +0x44 all
    ContainerList<SoundEmitter*> audibleEmitters; // +0x58 audible
    ContainerList<SoundEmitter*> playingEmitters; // +0x6c playing
    ContainerList<SoundEmitter*> waitingEmitters; // +0x80 waiting for a sound
    Scene* reverbOwner;                       // +0x94 the event scene; its environment->enviroID[zone] picks the reverb
    Terrain* groundSubject;                   // +0x98
    int debugPage;                            // +0x9c debug page
    unsigned char reverbEnabled : 1;          // +0xa0 reverb enabled
};

// volume (and pan, always 0) for a sound `distance` from the
// listener: 0 inside `minDistance`, -2500 at `maxDistance` and beyond.
void VolumeForDistance(Vector3* listener, Vector3* position, float distance, float minDistance,
                           float maxDistance, long* volume, long* pan);
