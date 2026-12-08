// SoundInterface.h
//
// The game's sound interface and PCSoundInterface, the DirectSound one the
// game starts: the sound devices, the primary buffer, the 3D listener and
// the EAX settings. PCSoundInterface's methods are in PCAudio.cpp.
#ifndef SOUND_INTERFACE_H
#define SOUND_INTERFACE_H

#include "ContainerList.h"
#include "Guid.h"
#include "MatrixUtil.h"

class Sound;

class SoundInterface {
public:
    SoundInterface();
    virtual ~SoundInterface();

    // Two Sound lists; PCSoundInterface's start-up Inits both to 8 entries
    // growing by 8. LoadWave adds every sound, and 3D ones to the second too.
    ContainerList<void*> loadedSounds;
    ContainerList<void*> loaded3DSounds;
    unsigned char audioStarted : 1; // set once the audio has started
};

// The DirectSound interfaces the sound interface calls: DirectSound, its
// buffers and the 3D listener it queries from the primary buffer.
struct DirectSoundCaps;
struct DirectSoundBufferDesc;
struct IDirectSoundBuffer;

struct IDirectSound {
    virtual long __stdcall QueryInterface(const Guid& iid, void** result);
    virtual unsigned long __stdcall AddRef();
    virtual unsigned long __stdcall Release();
    virtual long __stdcall CreateSoundBuffer(const DirectSoundBufferDesc* desc, IDirectSoundBuffer** buffer,
                                             void* outer);
    virtual long __stdcall GetCaps(DirectSoundCaps* caps);
    virtual long __stdcall DuplicateSoundBuffer(IDirectSoundBuffer* original, IDirectSoundBuffer** duplicate);
    virtual long __stdcall SetCooperativeLevel(void* window, unsigned long level);
};

struct IDirectSoundBuffer {
    virtual long __stdcall QueryInterface(const Guid& iid, void** result);
    virtual unsigned long __stdcall AddRef();
    virtual unsigned long __stdcall Release();
    virtual long __stdcall GetCaps();
    virtual long __stdcall GetCurrentPosition(unsigned long* play, unsigned long* write);
    virtual long __stdcall GetFormat();
    virtual long __stdcall GetVolume(long* volume);
    virtual long __stdcall GetPan();
    virtual long __stdcall GetFrequency();
    virtual long __stdcall GetStatus(unsigned long* status);
    virtual long __stdcall Initialize();
    virtual long __stdcall Lock(unsigned long offset, unsigned long bytes, void** first, unsigned long* firstBytes,
                                void** second, unsigned long* secondBytes, unsigned long flags);
    virtual long __stdcall Play(unsigned long reserved, unsigned long priority, unsigned long flags);
    virtual long __stdcall SetCurrentPosition(unsigned long position);
    virtual long __stdcall SetFormat(const struct WaveFormatEx* format);
    virtual long __stdcall SetVolume(long volume);
    virtual long __stdcall SetPan(long pan);
    virtual long __stdcall SetFrequency(unsigned long frequency);
    virtual long __stdcall Stop();
    virtual long __stdcall Unlock(void* first, unsigned long firstBytes, void* second, unsigned long secondBytes);
    virtual long __stdcall Restore();
};

struct IDirectSound3DListener {
    virtual long __stdcall QueryInterface(const Guid& iid, void** result);
    virtual unsigned long __stdcall AddRef();
    virtual unsigned long __stdcall Release();
    virtual long __stdcall GetAllParameters();
    virtual long __stdcall GetDistanceFactor();
    virtual long __stdcall GetDopplerFactor();
    virtual long __stdcall GetOrientation();
    virtual long __stdcall GetPosition(Vector3* position);
    virtual long __stdcall GetRolloffFactor();
    virtual long __stdcall GetVelocity();
    virtual long __stdcall SetAllParameters();
    virtual long __stdcall SetDistanceFactor(float factor, unsigned long apply);
    virtual long __stdcall SetDopplerFactor(float factor, unsigned long apply);
    virtual long __stdcall SetOrientation(float frontX, float frontY, float frontZ, float topX, float topY,
                                          float topZ, unsigned long apply);
    virtual long __stdcall SetPosition(float x, float y, float z, unsigned long apply);
    virtual long __stdcall SetRolloffFactor(float factor, unsigned long apply);
    virtual long __stdcall SetVelocity(float x, float y, float z, unsigned long apply);
    virtual long __stdcall CommitDeferredSettings();
};

// Device capabilities (DSCAPS layout; the field names follow the caps
// report's format string).
struct DirectSoundCaps {
    unsigned long size;
    unsigned long flags;
    unsigned long minSecondarySampleRate;
    unsigned long maxSecondarySampleRate;
    unsigned long primaryBuffers;
    unsigned long maxHwMixingAllBuffers;
    unsigned long maxHwMixingStaticBuffers;
    unsigned long maxHwMixingStreamingBuffers;
    unsigned long freeHwMixingAllBuffers;
    unsigned long freeHwMixingStaticBuffers;
    unsigned long freeHwMixingStreamingBuffers;
    unsigned long maxHw3DAllBuffers;
    unsigned long maxHw3DStaticBuffers;
    unsigned long maxHw3DStreamingBuffers;
    unsigned long freeHw3DAllBuffers;
    unsigned long freeHw3DStaticBuffers;
    unsigned long freeHw3DStreamingBuffers;
    unsigned long totalHwMemBytes;
    unsigned long freeHwMemBytes;
    unsigned long maxContigFreeHwMemBytes;
    unsigned long unlockTransferRateHwBuffers;
    unsigned long playCpuOverheadSwBuffers;
    unsigned long reserved1;
    unsigned long reserved2;
};

// Buffer description (the DirectX 7 DSBUFFERDESC size).
struct DirectSoundBufferDesc {
    unsigned long size;
    unsigned long flags;
    unsigned long bufferBytes;
    unsigned long reserved;
    struct WaveFormatEx* format;
    Guid algorithm3D;
};

// Sample format (WAVEFORMATEX layout; the first 16 bytes are PCMWAVEFORMAT).
struct WaveFormatEx {
    unsigned short formatTag;
    unsigned short channels;
    unsigned long samplesPerSec;
    unsigned long avgBytesPerSec;
    unsigned short blockAlign;
    unsigned short bitsPerSample;
    unsigned short extraSize;
};

// dsound.dll imports.
extern "C" long __stdcall DirectSoundCreate(const Guid* device, IDirectSound** result, void* outer);
extern "C" long __stdcall DirectSoundEnumerateA(int(__stdcall* callback)(Guid*, const char*, const char*,
                                                                         void*),
                                                void* context);
extern "C" const Guid IID_IDirectSound3DListener;
// {4A4E6FC1-C341-11D1-B73A-444553540000}, the EAX 1.0 listener
// property set.
extern "C" const Guid DSPROPSETID_EAX_ListenerProperties;

// Record of one enumerated sound device.
struct SoundDeviceRecord {
    SoundDeviceRecord();
    // Records `guid` and `description` and the device's caps;
    // 0 when `guid` is null or the device cannot be created.
    int ProbeSoundDevice(Guid* guid, const char* description);

    Guid guid;
    char description[0x80];
    DirectSoundCaps caps;
};

// Defined in PCAudio.h.
class SoundGroup;
class SoundMemoryManager;

class PCSoundInterface : public SoundInterface {
public:
    PCSoundInterface();
    virtual ~PCSoundInterface();

    // Starts the audio (TrackGame::CreateGameObjects passes 22050, 1, 8 or
    // 16, a 4000000 budget and a mode value); 0 or a DirectSound-style error.
    long InitializeSound(int rate, int stereo, int bits, int budget, int allowEax);
    // Device enumeration callback; records up to four devices.
    static int __stdcall EnumSoundDeviceCallback(Guid* guid, const char* description, const char* module,
        void* context);
    IDirectSound3DListener* QueryListener();
    int RefreshSoundCaps();
    int GetSoundCaps(DirectSoundCaps* caps);
    void FormatSoundCapsReport();
    int SetPrimaryFormat(int rate, int stereo, int bits);
    int SetPrimaryVolume(long volume);
    void ProbeEAXSupport();
    IDirectSoundBuffer* CreatePrimaryBuffer();
    // The listener's settings, deferred until CommitListenerSettings.
    int CommitListenerSettings();
    int SetListenerDistanceFactor(float factor);
    int SetListenerDopplerFactor(float factor);
    int SetListenerOrientation(Vector3 front, Vector3 top);
    int SetListenerPosition(Vector3 position);
    int SetListenerVelocity(Vector3 velocity);
    int SetListenerRolloffFactor(float factor);
    // EAX listener properties 1 (the environment) and 0 (all four
    // parameters, 16 bytes).
    int SetEAXEnvironment(unsigned long value);
    int SetEAXListenerParameters(void* parameters);

    int soundDeviceCount;                      // enumerated device count
    SoundDeviceRecord* selectedSoundDevice;
    SoundDeviceRecord soundDevices[4];
    long startupPrimaryVolume;                 // restored when the audio shuts down
    DirectSoundCaps soundCaps;
    unsigned char allowSoundHardware : 1;      // the "AllowSoundHardware" option
    unsigned char allowSoundEnumeration : 1;   // the "AllowSoundEnumeration" option
    unsigned char eaxAvailable : 1;            // EAX listener available
    unsigned char allowEAXExtension : 1;       // the "AllowEAXExtension" option
    IDirectSound* directSound;
    IDirectSound3DListener* listener;
    IDirectSoundBuffer* primaryBuffer;
    SoundMemoryManager* soundMemoryManager;
    SoundGroup* eaxProbeGroup;
    Sound* eaxProbeSound;
};

#endif
