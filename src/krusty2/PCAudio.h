// PCAudio.h
//
// Sounds and sound groups. A Sound plays one DirectSound buffer, static or
// streamed, 2D or 3D; a SoundGroup pauses, fades and sets the volume of its
// members; the sound memory manager loads streamed sounds on its own thread
// within a memory budget.
#ifndef PC_AUDIO_H
#define PC_AUDIO_H

#include <windows.h>

#include "BaseObject.h"
#include "ContainerList.h"
#include "GameObject.h"
#include "MatrixUtil.h"
#include "SoundInterface.h"

class Sound;
class FileStream;

// The interfaces Sound queries its buffers for: the 3D buffer, the position
// notifier and the property set.
struct IDirectSound3DBuffer {
    virtual long __stdcall QueryInterface(const Guid& iid, void** result);
    virtual unsigned long __stdcall AddRef();
    virtual unsigned long __stdcall Release();
    virtual long __stdcall GetAllParameters();
    virtual long __stdcall GetConeAngles();
    virtual long __stdcall GetConeOrientation();
    virtual long __stdcall GetConeOutsideVolume();
    virtual long __stdcall GetMaxDistance();
    virtual long __stdcall GetMinDistance();
    virtual long __stdcall GetMode();
    virtual long __stdcall GetPosition();
    virtual long __stdcall GetVelocity();
    virtual long __stdcall SetAllParameters(const struct DS3DBuffer* parameters,
                                            unsigned long apply);
    virtual long __stdcall SetConeAngles(unsigned long inside, unsigned long outside, unsigned long apply);
    virtual long __stdcall SetConeOrientation(float x, float y, float z, unsigned long apply);
    virtual long __stdcall SetConeOutsideVolume(long volume, unsigned long apply);
    virtual long __stdcall SetMaxDistance(float distance, unsigned long apply);
    virtual long __stdcall SetMinDistance(float distance, unsigned long apply);
    virtual long __stdcall SetMode(unsigned long mode, unsigned long apply);
    virtual long __stdcall SetPosition(float x, float y, float z, unsigned long apply);
    virtual long __stdcall SetVelocity(float x, float y, float z, unsigned long apply);
};

struct IDirectSoundNotify {
    virtual long __stdcall QueryInterface(const Guid& iid, void** result);
    virtual unsigned long __stdcall AddRef();
    virtual unsigned long __stdcall Release();
    virtual long __stdcall SetNotificationPositions(unsigned long count, const struct DSBPositionNotify* positions);
};

struct IKsPropertySet {
    virtual long __stdcall QueryInterface(const Guid& iid, void** result);
    virtual unsigned long __stdcall AddRef();
    virtual unsigned long __stdcall Release();
    virtual long __stdcall Get();
    virtual long __stdcall Set(const Guid* set, unsigned long id, void* instance, unsigned long instanceSize,
                               void* data, unsigned long dataSize);
    virtual long __stdcall QuerySupport(const Guid* set, unsigned long id, unsigned long* support);
};

// DSBPOSITIONNOTIFY layout.
struct DSBPositionNotify {
    unsigned long offset;
    HANDLE event;
};

// 16-byte PCM format (PCMWAVEFORMAT layout).
struct PcmWaveFormat {
    unsigned short formatTag;
    unsigned short channels;
    unsigned long samplesPerSec;
    unsigned long avgBytesPerSec;
    unsigned short blockAlign;
    unsigned short bitsPerSample;
};

// DS3DBUFFER layout.
struct DS3DBuffer {
    unsigned long size;
    Vector3 position;
    Vector3 velocity;
    unsigned long insideConeAngle;
    unsigned long outsideConeAngle;
    Vector3 coneOrientation;
    long coneOutsideVolume;
    float minDistance;
    float maxDistance;
    unsigned long mode;
};

// The 44-byte RIFF header of a PCM .wav file: "RIFF", size, "WAVE", "fmt ",
// the format chunk's size, the PCM format and the "data" chunk header.
#pragma pack(push, 1)
struct WaveFileHeader {
    char riff[4];
    unsigned long riffSize;
    char wave[4];
    char fmt[4];
    unsigned long fmtSize;
    unsigned short formatTag;
    unsigned short channels;
    unsigned long samplesPerSec;
    unsigned long avgBytesPerSec;
    unsigned short blockAlign;
    unsigned short bitsPerSample;
    char data[4];
    unsigned long dataSize;
};
#pragma pack(pop)

extern "C" const Guid IID_IDirectSound3DBuffer;
extern "C" const Guid IID_IDirectSoundNotify;
extern "C" const Guid IID_IKsPropertySet;
// The 3D algorithm GUID new 3D buffers request; its value
// {C241333F-1C1B-11D2-94F5-00C04FC28ACA} is dsound.h's DS3DALG_NO_VIRTUALIZATION.
extern "C" const Guid DS3DALG_NO_VIRTUALIZATION;

// Sounds that pause, fade and take a volume together; the methods are in
// AuralScape.cpp.
class SoundGroup : public GameObject {
public:
    explicit SoundGroup(int flags);
    virtual ~SoundGroup();
    // Each calls GameObject's, then pauses (Disable, OnDisable) or resumes
    // (Enable, OnEnable) the members.
    virtual void Disable();
    virtual void Enable();
    virtual void OnDisable();
    virtual void OnEnable();
    virtual int Tick(float frameTime);                 // fades the members
    virtual int SetPaused(int value);                  // pauses the members
    virtual int OnActivate();                          // restores the members
    int AddMember(Sound* sound);
    int RemoveMember(Sound* sound);
    void ReleaseMembers();
    void SetMemberVolume(long volume);

    unsigned char playEnabled : 1; // members may play
    long memberVolume; // volume applied to members
    ContainerList<Sound*> members;
};

// The notifier a streamed Sound owns: a thread that refills the buffer's
// halves when DirectSound signals them.
class SoundRefillNotifier {
public:
    SoundRefillNotifier();
    ~SoundRefillNotifier();
    int StartRefillThread(Sound* sound);
    static unsigned __stdcall RefillThreadProc(void* context);

    Sound* ownerSound;
    IDirectSoundNotify* notify;
    HANDLE firstHalfEvent;             // first half played
    HANDLE secondHalfEvent;            // second half played
    HANDLE stopEvent;
    HANDLE refillThread;
    unsigned char skipNotification : 1; // set at construction, cleared by the next notification instead of a refill
};

// A volume fade: its length in milliseconds, the volume a fade-out stops
// at, and flags (1 rewind when stopped, 2 fade out).
struct SoundFade {
    int length;
    int target;
    unsigned char flags;
};

// One sound: a DirectSound buffer, static or streamed, 2D or 3D, with its
// duplicates for overlapping plays, its fade and its cached settings.
class Sound : public BaseObject {
public:
    Sound(SoundGroup* group, int type);
    virtual ~Sound();

    int Play();
    int ApplyCachedSettings();
    int LoadWave(FileStream* stream, unsigned long flags, unsigned long controls,
        int duplicates, int streamBytes);
    int Load(const char* name, FileStream* stream, int flags, int controls, int duplicates,
             int streamBytes);
    unsigned long GetBufferControlFlags(unsigned long flags);
    int DuplicateFrom(Sound* source);
    int SupportsProperty(const Guid* set, unsigned long id, unsigned long support);
    int SetProperty(const Guid* set, unsigned long id, void* instance,
        unsigned long instanceSize, void* data, unsigned long dataSize);
    int PlayWithOptions(int restart, unsigned long playFlags, int preferHardware);
    int Stop(int rewind);
    int IsPlaying();
    int SetFrequency(unsigned long frequency, int force);
    int SetVolume(long volume, int force);
    int SetPan(long pan, int force);
    int GetBufferPosition(unsigned long* play, unsigned long* write);
    int SetBufferPosition(unsigned long position);
    int RestoreBuffer();                                // restores a lost buffer
    int SetPaused(int paused);
    int UpdateFade(float elapsed);
    void ReleaseBuffers();
    int LockBuffer(unsigned long offset, unsigned long bytes, void** first, unsigned long* firstBytes,
        void** second, unsigned long* secondBytes, unsigned long flags);
    int UnlockBuffer(void* first, unsigned long firstBytes, void* second, unsigned long secondBytes);
    int FillBufferFromFile(IDirectSoundBuffer** buffer);
    int FillBufferFromStream(IDirectSoundBuffer** buffer, FileStream* stream, unsigned long offset,
        unsigned long bytes);
    int CreatePendingBuffer();
    int CreateBuffer(IDirectSoundBuffer** buffer, unsigned long bytes, unsigned long rate,
        int bits, int blockAlign, int stereo, int is3D, int isStatic,
        unsigned long flags, int hardware);
    int DuplicateBuffer(IDirectSoundBuffer** duplicate, Sound* source);
    int Query3DBuffer(IDirectSoundBuffer* buffer, IDirectSound3DBuffer** buffer3D);
    int QueryPropertySet();
    int Set3DParameters(DS3DBuffer* parameters);
    int Set3DMode(unsigned long mode);
    int Set3DPosition(Vector3 position, int force);
    int Set3DVelocity(Vector3 velocity, int force);
    int Set3DDistanceRange(float minDistance, float maxDistance, int force);
    int Set3DConeAngles(unsigned long insideConeAngle, unsigned long outsideConeAngle, int force);
    int Set3DConeOrientation(Vector3 orientation, int force);
    int Set3DConeOutsideVolume(long volume, int force);

    SoundGroup* soundGroup;
    IDirectSoundBuffer* dsBuffer;
    IDirectSound3DBuffer* dsBuffer3D;        // the buffer's 3D interface
    IKsPropertySet* propertySet;
    IDirectSoundBuffer* pendingBuffer;      // buffer being loaded (streaming)
    IDirectSound3DBuffer* pendingBuffer3D;
    IDirectSoundBuffer** duplicateBuffers;
    int duplicateCount;
    Sound* duplicateSource;                  // source of a duplicate
    SoundFade fade;
    int fadeVolume;
    SoundRefillNotifier* notifier;
    FileStream* sourceStream;           // stream of a streamed sound
    unsigned long filledHalf;                // offset of the half last refilled
    CRITICAL_SECTION bufferLock;
    char soundName[0x104];
    int lastPlayTime;                        // time last played (ReadClock, in ms)
    short soundType;
    WaveFileHeader waveHeader;
    unsigned long bufferBytes;
    unsigned long currentFrequency;
    long currentVolume;
    long currentPan;
    DS3DBuffer parameters3D;
    unsigned long soundFlags;                    // 2 static, 4 streamed, 8 3D, 0x10 cone, 0x20 loop
    unsigned long controlsSet;               // 0x20 frequency, 0x40 pan, 0x80 volume
    unsigned long lastPlayFlags;
    unsigned char isPacked : 1;              // packed in an archive
    unsigned char isDuplicate : 1;
    unsigned char field_0x1f4_bit2 : 1;
    unsigned char isLooping : 1;
    unsigned char pausedWhilePlaying : 1;
    unsigned char isFading : 1;
    unsigned char hardwarePreferred : 1;
    unsigned char loadQueued : 1;
    unsigned char bufferReady : 1;
    unsigned char isStopped : 1;
    unsigned char isFilling : 1;             // FillBufferFromStream running
    unsigned char isPaused : 1;
};

// A new sound for the archive entry `name`, loaded or sharing the buffer of
// one already loaded from it.
Sound* LoadEntrySound(SoundGroup* group, const char* name, int flags, int controls, int duplicates,
                      int streamBytes);

// The sound memory manager PCSoundInterface owns: streamed sounds are queued
// for its thread, which creates and fills their buffers, evicting idle
// sounds to stay within the budget.
class SoundMemoryManager {
public:
    SoundMemoryManager();
    ~SoundMemoryManager(); // stops the thread, closes the handles
    static unsigned __stdcall LoaderThreadProc(void* context);
    int StartLoaderThread(int budget);
    void QueueSoundLoad(Sound* sound);
    void RecordLoadedSound(Sound* sound, int bytes);
    void MakeRoomForSound(int bytes);                   // evicts to make room
    void UnloadSound(Sound* sound);

    HANDLE loaderThread;
    HANDLE stopEvent;                  // signalled to stop the thread
    HANDLE queuedEvent;                // signalled when a load is queued
    CRITICAL_SECTION queueLock;
    unsigned long byteBudget;
    unsigned long loadedBytes;
    ContainerList<Sound*> queuedSounds;
    ContainerList<Sound*> loadedSounds;
};

#endif
