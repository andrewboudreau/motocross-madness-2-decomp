#include <stdio.h>
#include <string.h>

#include "PCAudio.h"
#include "SoundInterface.h"

#include <process.h>

#include "DebugAlloc.h"
#include "MemTag.h"
#include "TextureMap.h"
#include "TrackGame.h"
#include "ResourceEntry.h"
#include "EAXProperties.h"

// PCAudio.cpp: the DirectSound sound interface. Names are provisional; the
// literal option names, the listener IID and the caps report's format string
// are the evidence for the roles described here.

// 0x00689938: devices recorded by the enumeration callback. A file-level
// global rather than a class static: declaring a static data member in
// SoundInterface.h shifts the compiler-generated `$E` names in every file
// that includes it, which breaks Game.cpp's initializer matches.
int g_EnumeratedSoundDeviceCount;

// The started sound interface (Game+0x04). A macro: as an inline function
// VC6 allocates the two loads to different registers than retail.
#define SoundSystem() ((PCSoundInterface*)g_TrackGame->soundInterface)

// dsound.h values; this unit declares the DirectSound interfaces itself.
#define DSSCL_PRIORITY              0x00000002
#define DSBCAPS_PRIMARYBUFFER       0x00000001
#define DSBCAPS_STATIC              0x00000002
#define DSBCAPS_LOCHARDWARE         0x00000004
#define DSBCAPS_LOCSOFTWARE         0x00000008
#define DSBCAPS_CTRL3D              0x00000010
#define DSBCAPS_CTRLFREQUENCY       0x00000020
#define DSBCAPS_CTRLPAN             0x00000040
#define DSBCAPS_CTRLVOLUME          0x00000080
#define DSBCAPS_CTRLPOSITIONNOTIFY  0x00000100
#define DSBCAPS_GETCURRENTPOSITION2 0x00010000
#define DSBCAPS_MUTE3DATMAXDISTANCE 0x00020000
#define DSBPLAY_LOOPING             0x00000001
// DirectX 7 dsound.h values, which the DirectX 5 VC98 DSOUND.H predates
// (from memory: tier 2). The unit also uses DirectX 7's
// DS3DALG_NO_VIRTUALIZATION.
#define DSBCAPS_LOCDEFER            0x00040000
#define DSBPLAY_LOCHARDWARE         0x00000002
#define DSBPLAY_LOCSOFTWARE         0x00000004
#define DSBSTATUS_PLAYING           0x00000001
#define DSBSTATUS_BUFFERLOST        0x00000002
#define DS3D_DEFERRED               0x00000001
#define DS3DMODE_DISABLE            0x00000002
#define KSPROPERTY_SUPPORT_GET      0x00000001
#define KSPROPERTY_SUPPORT_SET      0x00000002

// Copies at most 0x103 characters of `name` to `to` and terminates them.
#define CopySoundName(to, name)                          \
    {                                                    \
        int length = strlen(name);                       \
        int count = length > 0x103 ? 0x103 : length;     \
        strncpy(to, name, count);                        \
        to[count] = 0;                                   \
    }

// 0x004bb630: waits for the half-played events and refills the half that
// just finished playing, until the stop event.
unsigned __stdcall SoundRefillNotifier::RefillThreadProc(void* context) {
    Sound* sound = (Sound*)context;
    HANDLE events[3];
    unsigned long result;

    events[0] = sound->notifier->firstHalfEvent;
    events[1] = sound->notifier->secondHalfEvent;
    events[2] = sound->notifier->stopEvent;
    while ((result = WaitForMultipleObjects(3, events, FALSE, INFINITE)) != WAIT_FAILED) {
        switch (result) {
        case 0:
        case 1:
            if (sound && sound->dsBuffer) {
                if (!sound->notifier->skipNotification) {
                    unsigned long play;
                    unsigned long write;
                    EnterCriticalSection(&sound->bufferLock);
                    if (sound->dsBuffer->GetCurrentPosition(&play, &write) >= 0) {
                        unsigned long half = sound->bufferBytes / 2;
                        unsigned long offset = half < play ? 0 : half;
                        if (offset != sound->filledHalf) {
                            sound->FillBufferFromStream(&sound->dsBuffer, sound->sourceStream, offset, half);
                            sound->filledHalf = offset;
                        }
                    }
                    LeaveCriticalSection(&sound->bufferLock);
                } else {
                    sound->notifier->skipNotification = 0;
                }
            }
            break;
        case 2:
            goto stopped;
        }
    }
stopped:
    _endthreadex(0);
    return 0;
}

// 0x004bb720
SoundRefillNotifier::SoundRefillNotifier() {
    ownerSound = 0;
    notify = 0;
    firstHalfEvent = 0;
    secondHalfEvent = 0;
    stopEvent = 0;
    refillThread = 0;
    skipNotification = 1;
}

// 0x004bb740: creates the events and thread and asks for notifications at
// the start of each half of the buffer.
int SoundRefillNotifier::StartRefillThread(Sound* sound) {
    DSBPositionNotify positions[2];
    unsigned threadId;

    ownerSound = sound;
    firstHalfEvent = CreateEventA(0, FALSE, FALSE, 0);
    secondHalfEvent = CreateEventA(0, FALSE, FALSE, 0);
    stopEvent = CreateEventA(0, FALSE, FALSE, 0);
    refillThread = (HANDLE)_beginthreadex(0, 0, RefillThreadProc, sound, 0, &threadId);
    if (!firstHalfEvent || !secondHalfEvent || !stopEvent || !refillThread)
        return 0;
    if (sound->dsBuffer->QueryInterface(IID_IDirectSoundNotify, (void**)&notify) < 0)
        return 0;
    positions[0].offset = 0;
    positions[0].event = firstHalfEvent;
    positions[1].offset = sound->bufferBytes / 2;
    positions[1].event = secondHalfEvent;
    notify->SetNotificationPositions(2, positions);
    return 1;
}

// 0x004bb810: stops the thread and closes the handles.
SoundRefillNotifier::~SoundRefillNotifier() {
    if (ownerSound) {
        if (refillThread) {
            SetEvent(stopEvent);
            WaitForSingleObject(refillThread, INFINITE);
            if (refillThread) {
                CloseHandle(refillThread);
                refillThread = 0;
            }
        }
        if (stopEvent) {
            CloseHandle(stopEvent);
            stopEvent = 0;
        }
        if (firstHalfEvent) {
            CloseHandle(firstHalfEvent);
            firstHalfEvent = 0;
        }
        if (secondHalfEvent) {
            CloseHandle(secondHalfEvent);
            secondHalfEvent = 0;
        }
        if (notify) {
            notify->Release();
            notify = 0;
        }
    }
}

// 0x004bb890: a new sound for the archive entry `name`. When a sound was
// already loaded from that entry, the new one duplicates its buffer, or
// re-reads the entry if that sound is streamed (flag 4). Otherwise the
// sound is loaded from the entry's stream and recorded on the entry. All
// three load failures share one delete-and-fail tail, which retail lays
// out inside the last branch; the two early failures keep their own
// epilogues.
Sound* LoadEntrySound(SoundGroup* group, const char* name, int flags, int controls, int duplicates,
                      int streamBytes) {
    ResourceItem* entry = g_ResourceManager->FindItem(name, 0);
    if (!entry)
        return 0;
    Sound* sound = new (__FILE__, 186) Sound(group, 1);
    if (!sound)
        return 0;
    Sound* loaded = (Sound*)entry->object;
    if (loaded) {
        if (loaded->soundFlags & 4) {
            entry->archive->Seek(entry->offset, 0, 0);
            if (!sound->LoadWave(entry->archive, flags, controls, duplicates, streamBytes))
                goto failed;
        } else if (!sound->DuplicateFrom(loaded)) {
            goto failed;
        }
    } else {
        entry->archive->Seek(entry->offset, 0, 0);
        if (!sound->LoadWave(entry->archive, flags, controls, duplicates, streamBytes)) {
failed:
            delete sound;
            return 0;
        }
        g_ResourceManager->SetItemObject(entry, sound);
    }
    strncpy(sound->soundName, name, 0x103);
    sound->isPacked = 1;
    return sound;
}

// 0x004bba10: an empty sound of `type` in `group`.
Sound::Sound(SoundGroup* group, int type) {
    soundGroup = group;
    group->AddMember(this);
    dsBuffer = 0;
    dsBuffer3D = 0;
    pendingBuffer = 0;
    pendingBuffer3D = 0;
    propertySet = 0;
    duplicateBuffers = 0;
    duplicateCount = 0;
    duplicateSource = 0;
    memset(&fade, 0, sizeof(fade));
    fadeVolume = 0;
    notifier = 0;
    sourceStream = 0;
    filledHalf = 0;
    InitializeCriticalSection(&bufferLock);
    strcpy(soundName, "");
    soundType = type;
    lastPlayTime = 0;
    memset(&waveHeader, 0, sizeof(waveHeader));
    bufferBytes = 0;
    currentFrequency = 0;
    currentVolume = 0;
    currentPan = 0;
    memset(&parameters3D, 0, sizeof(parameters3D));
    bufferReady = 0;
    isStopped = 0;
    isFilling = 0;
    isPaused = 0;
    soundFlags = 0;
    controlsSet = 0;
    lastPlayFlags = 0;
    isPacked = 0;
    isDuplicate = 0;
    field_0x1f4_bit2 = 0;
    isLooping = 0;
    pausedWhilePlaying = 0;
    isFading = 0;
    hardwarePreferred = 0;
    loadQueued = 0;
}

// 0x004bbb60: unloads the sound and unregisters it everywhere.
Sound::~Sound() {
    if (notifier)
        delete notifier;
    if (sourceStream && !sourceStream->innerStream)
        delete sourceStream;
    soundGroup->RemoveMember(this);
    if (soundFlags & 4) {
        if (bufferReady)
            SoundSystem()->soundMemoryManager->UnloadSound(this);
    } else {
        ReleaseBuffers();
    }
    DeleteCriticalSection(&bufferLock);
    if (duplicateSource) {
        duplicateSource->Release();
        duplicateSource = 0;
    }
    void* entry = g_ResourceManager->FindItemByObject(this);
    if (entry)
        g_ResourceManager->SetItemObject(entry, 0);
    if (dsBuffer3D)
        SoundSystem()->loaded3DSounds.Remove(this);
    SoundSystem()->loadedSounds.Remove(this);
}

// 0x004bbcd0: plays the sound (with its play flags; DSBPLAY_LOCHARDWARE
// asks for a hardware voice, retried in software).
int Sound::Play() {
    if (SoundSystem()->audioStarted && dsBuffer) {
        lastPlayTime = ReadClock();
        ApplyCachedSettings();
        isLooping = lastPlayFlags & DSBPLAY_LOOPING;
        if ((soundFlags & 0x20) && dsBuffer->Play(0, 0, lastPlayFlags) < 0)
            goto failed;
        if (lastPlayFlags & DSBPLAY_LOCHARDWARE) {
            if (dsBuffer->Play(0, soundType, lastPlayFlags) < 0) {
                lastPlayFlags = (lastPlayFlags & ~DSBPLAY_LOCHARDWARE) | DSBPLAY_LOCSOFTWARE;
                if (dsBuffer->Play(0, soundType, lastPlayFlags) < 0)
                    goto failed;
            }
        } else if (dsBuffer->Play(0, 0, lastPlayFlags) < 0) {
            goto failed;
        }
        SoundSystem()->RefreshSoundCaps();
    }
    return 1;
failed:
    return 0;
}

// 0x004bbdc0: applies the cached frequency, volume, pan and 3D settings.
int Sound::ApplyCachedSettings() {
    if ((controlsSet & DSBCAPS_CTRLFREQUENCY) && !SetFrequency(currentFrequency, 1))
        return 0;
    if ((controlsSet & DSBCAPS_CTRLVOLUME) && !SetVolume(currentVolume, 1))
        return 0;
    if ((controlsSet & DSBCAPS_CTRLPAN) && !SetPan(currentPan, 1))
        return 0;
    if (soundFlags & 8) {
        Set3DPosition(parameters3D.position, 1);
        Set3DVelocity(parameters3D.velocity, 1);
        Set3DDistanceRange(parameters3D.minDistance, parameters3D.maxDistance, 1);
        if (soundFlags & 0x10) {
            Set3DConeAngles(parameters3D.insideConeAngle, parameters3D.outsideConeAngle, 1);
            Set3DConeOrientation(parameters3D.coneOrientation, 1);
            Set3DConeOutsideVolume(parameters3D.coneOutsideVolume, 1);
        }
    }
    return 1;
}

// 0x004bbef0: loads a PCM .wav from `stream`: reads the 44-byte header,
// creates the buffer (looping sounds try hardware first), registers the
// sound with the interface, fills static ones and makes `duplicates`
// copies of a one-shot static sound. Streamed sounds (flag 2) get a buffer
// of `streamBytes` (default 128000); deferred ones (flag 4) stop after the
// header.
int Sound::LoadWave(FileStream* stream, unsigned long flags, unsigned long controls,
    int duplicates, int streamBytes) {
    if (!stream || !SoundSystem() || !SoundSystem()->audioStarted)
        return 0;
    int is3D = (flags >> 3) & 1;
    controlsSet = GetBufferControlFlags(controls);
    soundFlags = flags;
    bufferReady = 0;
    ReleaseBuffers();
    strcpy(soundName, "");
    if (stream->innerStream)
        stream->Seek(stream->sliceOffset, 0, 1);
    if (stream->Read(&waveHeader, 0x2c, 1) != 1)
        return 0;
    int stereo = waveHeader.channels > 1;
    bufferBytes = waveHeader.dataSize;
    if (controlsSet & DSBCAPS_CTRLVOLUME)
        SetVolume(soundGroup->memberVolume, 0);
    if (soundFlags & 2) {
        if (streamBytes == -1)
            bufferBytes = 0x1f400;
        else
            bufferBytes = streamBytes;
        filledHalf = bufferBytes / 2;
    } else if (soundFlags & 4) {
        return 1;
    }
    int isStatic = soundFlags & 1;
    if (soundFlags & 0x20) {
        if (!CreateBuffer(&dsBuffer, bufferBytes, waveHeader.samplesPerSec, waveHeader.bitsPerSample,
                                   waveHeader.blockAlign, stereo, is3D, isStatic, controlsSet, 1) &&
            !CreateBuffer(&dsBuffer, bufferBytes, waveHeader.samplesPerSec, waveHeader.bitsPerSample,
                                   waveHeader.blockAlign, stereo, is3D, isStatic, controlsSet, 0))
            goto failed;
    } else if (!CreateBuffer(&dsBuffer, bufferBytes, waveHeader.samplesPerSec,
                                      waveHeader.bitsPerSample, waveHeader.blockAlign, stereo, is3D, isStatic,
                                      controlsSet, 0)) {
        goto failed;
    }
    if (is3D) {
        if (!Query3DBuffer(dsBuffer, &dsBuffer3D))
            goto failed;
        SoundSystem()->loaded3DSounds.Add(this);
    }
    SoundSystem()->loadedSounds.Add(this);
    if (!is3D)
        Set3DMode(DS3DMODE_DISABLE);
    if (soundFlags & 3) {
        if (!FillBufferFromStream(&dsBuffer, stream, 0, bufferBytes))
            goto failed;
        bufferReady = 1;
    }
    if ((soundFlags & 1) && duplicates > 0) {
        duplicateBuffers = new (__FILE__, 496) DirectSoundBuffer*[duplicates];
        duplicateCount = duplicates;
        for (int i = 0; i < duplicateCount; i++) {
            if (SoundSystem()->directSound->DuplicateSoundBuffer(dsBuffer, &duplicateBuffers[i]) != 0)
                goto failed;
        }
    }
    return 1;
failed:
    for (int j = 0; j < duplicateCount; j++) {
        if (duplicateBuffers[j]) {
            duplicateBuffers[j]->Release();
            duplicateBuffers[j] = 0;
        }
    }
    if (dsBuffer) {
        dsBuffer->Release();
        dsBuffer = 0;
    }
    if (dsBuffer3D) {
        dsBuffer3D->Release();
        dsBuffer3D = 0;
    }
    return 0;
}

// 0x004bc320: loads the sound from `stream`, or from the file `name`.
// Static sounds (flags 1 and 4) are read completely; streamed sounds
// (flag 2) keep the stream.
int Sound::Load(const char* name, FileStream* stream, int flags, int controls, int duplicates,
                int streamBytes) {
    FileStream* file;

    if (!SoundSystem() || !SoundSystem()->audioStarted)
        return 0;
    if (!stream) {
        file = new (__FILE__, 544) FileStream(g_ResourceManager);
        if (!file->Open(name, "rb", 0)) {
            delete file;
            return 0;
        }
    } else {
        file = stream;
    }
    if (flags & 5) {
        if (!LoadWave(file, flags, controls, duplicates, -1))
            goto failed;
        if (!stream)
            delete file;
    } else if (flags & 2) {
        sourceStream = file;
        if (!LoadWave(file, flags, controls, duplicates, streamBytes))
            goto failed;
    }
    CopySoundName(soundName, name);
    return 1;
failed:
    if (!stream)
        delete file;
    sourceStream = 0;
    return 0;
}

// 0x004bc490: buffer control flags for sound flags 1 (volume), 2 (pan) and
// 4 (frequency).
unsigned long Sound::GetBufferControlFlags(unsigned long flags) {
    unsigned long controls = 0;
    if (flags & 1)
        controls = DSBCAPS_CTRLVOLUME;
    if (flags & 2)
        controls |= DSBCAPS_CTRLPAN;
    if (flags & 4)
        controls |= DSBCAPS_CTRLFREQUENCY;
    return controls;
}

// 0x004bc4c0: shares `source`'s buffer.
int Sound::DuplicateFrom(Sound* source) {
    if (!source || !SoundSystem() || !SoundSystem()->audioStarted)
        return 0;
    ReleaseBuffers();
    strcpy(soundName, "");
    DirectSoundBuffer* duplicate = 0;
    if (!DuplicateBuffer(&duplicate, source))
        return 0;
    dsBuffer = duplicate;
    if (source->dsBuffer3D) {
        if (dsBuffer3D) {
            dsBuffer3D->Release();
            dsBuffer3D = 0;
        }
        if (!Query3DBuffer(dsBuffer, &dsBuffer3D))
            return 0;
    }
    duplicateSource = source;
    isDuplicate = 1;
    source->AddRef();
    CopySoundName(soundName, duplicateSource->soundName);
    if (controlsSet & DSBCAPS_CTRLVOLUME)
        SetVolume(soundGroup->memberVolume, 0);
    return 1;
}

// 0x004bc5f0: whether the buffer's property set supports `support` for
// property `id` of `set`.
int Sound::SupportsProperty(const Guid* set, unsigned long id, unsigned long support) {
    unsigned long supported;
    if ((propertySet || QueryPropertySet()) && propertySet->QuerySupport(set, id, &supported) >= 0 &&
        (supported & support) == support)
        return 1;
    return 0;
}

// 0x004bc640: sets a property through the buffer's property set.
int Sound::SetProperty(const Guid* set, unsigned long id, void* instance,
    unsigned long instanceSize, void* data, unsigned long dataSize) {
    if (!SoundSystem() || !SoundSystem()->audioStarted)
        return 0;
    if (!propertySet && !QueryPropertySet())
        return 0;
    return propertySet->Set(set, id, instance, instanceSize, data, dataSize) >= 0;
}

// 0x004bc6b0: starts the sound. A sound already playing in the same loop
// mode starts a free duplicate instead (when `restart`); static sounds
// play directly, streamed ones get a new notifier first; deferred ones are
// queued for the loader. Failures after the lock leave the critical section
// held (retail behaviour).
int Sound::PlayWithOptions(int restart, unsigned long playFlags, int preferHardware) {
    if (!SoundSystem()->audioStarted || !soundGroup || !soundGroup->playEnabled ||
        soundGroup->isPaused)
        return 1;
    int looping = playFlags & DSBPLAY_LOOPING;
    lastPlayFlags = playFlags;
    hardwarePreferred = preferHardware;
    if (soundFlags & 2) {
        lastPlayFlags = DSBPLAY_LOOPING;
    } else if (!(soundFlags & 0x20)) {
        if (hardwarePreferred && SoundSystem()->allowSoundHardware &&
            (long)SoundSystem()->soundCaps.freeHw3DAllBuffers > 0)
            lastPlayFlags = playFlags | DSBPLAY_LOCHARDWARE;
        else
            lastPlayFlags = playFlags | DSBPLAY_LOCSOFTWARE;
    }
    if (soundFlags & 4)
        EnterCriticalSection(&bufferLock);
    if (dsBuffer) {
        unsigned long status;
        int i = 0;
        if (dsBuffer->GetStatus(&status) < 0)
            goto failed;
        if ((status & DSBSTATUS_PLAYING) == DSBSTATUS_PLAYING && looping == isLooping) {
            if (!restart)
                goto done;
            if (duplicateCount > 0) {
                do {
                    if (duplicateBuffers[i]) {
                        if (duplicateBuffers[i]->GetStatus(&status) < 0)
                            goto failed;
                        if ((status & DSBSTATUS_PLAYING) != DSBSTATUS_PLAYING) {
                            if (duplicateBuffers[i]->Play(0, 0, playFlags) < 0)
                                goto failed;
                            return 1;
                        }
                    }
                    i++;
                } while (i < duplicateCount);
            }
            goto failed;
        }
        if (!(soundFlags & 5)) {
            if (soundFlags & 2) {
                if (notifier)
                    delete notifier;
                notifier = new (__FILE__, 816) SoundRefillNotifier;
                if (!notifier || !notifier->StartRefillThread(this))
                    goto failed;
                filledHalf = bufferBytes / 2;
                if (!Play())
                    goto failed;
            }
        } else if (!Play()) {
            goto failed;
        }
    }
done:
    if (soundFlags & 4)
        LeaveCriticalSection(&bufferLock);
    if (soundFlags & 4) {
        EnterCriticalSection(&bufferLock);
        int queue = 0;
        if (!bufferReady && !loadQueued) {
            loadQueued = 1;
            queue = 1;
        }
        LeaveCriticalSection(&bufferLock);
        if (queue)
            SoundSystem()->soundMemoryManager->QueueSoundLoad(this);
        EnterCriticalSection(&bufferLock);
        isStopped = 0;
        LeaveCriticalSection(&bufferLock);
    }
    return 1;
failed:
    return 0;
}

// 0x004bc940: stops a playing sound (a streamed one is refilled from its
// start); `rewind` also moves the play position back to 0.
int Sound::Stop(int rewind) {
    if (!SoundSystem()->audioStarted)
        return 1;
    if (dsBuffer && bufferReady) {
        unsigned long status;
        if (dsBuffer->GetStatus(&status) < 0)
            goto failed;
        if ((status & DSBSTATUS_PLAYING) == DSBSTATUS_PLAYING) {
            if (notifier)
                delete notifier;
            notifier = 0;
            if (dsBuffer->Stop() < 0)
                goto failed;
            if (sourceStream && rewind) {
                sourceStream->Seek(sourceStream->sliceOffset + 0x2c, 0, 1);
                EnterCriticalSection(&bufferLock);
                FillBufferFromStream(&dsBuffer, sourceStream, 0, bufferBytes);
                LeaveCriticalSection(&bufferLock);
                filledHalf = bufferBytes / 2;
                SetBufferPosition(0);
            }
            if (rewind && !SetBufferPosition(0))
                goto failed;
        }
    }
    if (soundFlags & 4)
        EnterCriticalSection(&bufferLock);
    isStopped = 1;
    if (soundFlags & 4)
        LeaveCriticalSection(&bufferLock);
    return 1;
failed:
    return 0;
}

// 0x004bca80: whether the sound is playing (or, streamed, waiting to).
int Sound::IsPlaying() {
    if (!SoundSystem()->audioStarted)
        return 0;
    if (soundFlags & 4) {
        EnterCriticalSection(&bufferLock);
        if (!bufferReady && loadQueued) {
            LeaveCriticalSection(&bufferLock);
            return 1;
        }
    }
    if (dsBuffer && bufferReady) {
        unsigned long status;
        if (dsBuffer->GetStatus(&status) >= 0 && (status & DSBSTATUS_PLAYING) == DSBSTATUS_PLAYING) {
            if (soundFlags & 4)
                LeaveCriticalSection(&bufferLock);
            return 1;
        }
    }
    if (soundFlags & 4)
        LeaveCriticalSection(&bufferLock);
    return 0;
}

// 0x004bcb30: sets the frequency (100..100000 Hz) of the sound and its
// duplicates; unless `force`, only while playing and when it changes.
int Sound::SetFrequency(unsigned long frequency, int force) {
    if (!SoundSystem()->audioStarted)
        return 1;
    if (dsBuffer && bufferReady &&
        (force || (currentFrequency != frequency && IsPlaying()))) {
        if (frequency < 100 || frequency > 100000)
            goto failed;
        if (dsBuffer->SetFrequency(frequency) < 0)
            goto failed;
        int i = 0;
        if (duplicateCount > 0) {
            do {
                if (duplicateBuffers[i] && duplicateBuffers[i]->SetFrequency(frequency) < 0)
                    goto failed;
                i++;
            } while (i < duplicateCount);
        }
    }
    currentFrequency = frequency;
    return 1;
failed:
    return 0;
}

// 0x004bcbe0: sets the volume (-10000..0) of a 2D sound and its duplicates.
int Sound::SetVolume(long volume, int force) {
    if (!SoundSystem()->audioStarted)
        return 1;
    if (dsBuffer && !dsBuffer3D && bufferReady &&
        (force || (currentVolume != volume && IsPlaying()))) {
        if (volume >= -10000) {
            if (volume > 0)
                volume = 0;
        } else {
            volume = -10000;
        }
        if (dsBuffer->SetVolume(volume) < 0)
            goto failed;
        int i = 0;
        if (duplicateCount > 0) {
            do {
                if (duplicateBuffers[i] && duplicateBuffers[i]->SetVolume(volume) < 0)
                    goto failed;
                i++;
            } while (i < duplicateCount);
        }
    }
    currentVolume = volume;
    return 1;
failed:
    return 0;
}

// 0x004bcca0: sets the pan of a 2D sound and its duplicates.
int Sound::SetPan(long pan, int force) {
    if (!SoundSystem()->audioStarted)
        return 1;
    if (dsBuffer && !dsBuffer3D && bufferReady &&
        (force || (currentPan != pan && IsPlaying()))) {
        if (dsBuffer->SetPan(pan) < 0)
            goto failed;
        int i = 0;
        if (duplicateCount > 0) {
            do {
                if (duplicateBuffers[i] && duplicateBuffers[i]->SetPan(pan) < 0)
                    goto failed;
                i++;
            } while (i < duplicateCount);
        }
    }
    currentPan = pan;
    return 1;
failed:
    return 0;
}

// 0x004bcd40
int Sound::GetBufferPosition(unsigned long* play, unsigned long* write) {
    if (!SoundSystem()->audioStarted || !dsBuffer)
        return 1;
    return dsBuffer->GetCurrentPosition(play, write) >= 0;
}

// 0x004bcd80
int Sound::SetBufferPosition(unsigned long position) {
    if (!SoundSystem()->audioStarted || !dsBuffer)
        return 1;
    return dsBuffer->SetCurrentPosition(position) >= 0;
}

// 0x004bcdc0: restores a lost buffer and refills a static or archived one.
int Sound::RestoreBuffer() {
    unsigned long status;
    if (dsBuffer) {
        dsBuffer->GetStatus(&status);
        if (status == DSBSTATUS_BUFFERLOST) {
            if (dsBuffer->Restore() < 0)
                return 0;
            if ((soundFlags & 5) && dsBuffer)
                FillBufferFromFile(&dsBuffer);
        }
    }
    return 1;
}

// 0x004bce20: pauses (stopping a playing sound) or resumes it.
int Sound::SetPaused(int paused) {
    if (paused) {
        if (!isPaused) {
            pausedWhilePlaying = IsPlaying();
            if (pausedWhilePlaying)
                Stop(0);
        }
    } else if (isPaused && pausedWhilePlaying) {
        Play();
        pausedWhilePlaying = 0;
    }
    isPaused = paused;
    return 1;
}

// 0x004bcea0: advances a fade by `elapsed` seconds; a fade-out stops the
// sound at its target volume, a fade-in ends at full volume.
int Sound::UpdateFade(float elapsed) {
    if (isFading) {
        int step = 0;
        if (fade.length)
            step = (int)(elapsed * 1000.0f / fade.length * 10000.0f);
        if (fade.flags & 2) {
            fadeVolume -= step;
            if (fadeVolume < fade.target) {
                Stop(fade.flags & 1);
                fadeVolume = 0;
                isFading = 0;
            }
        } else {
            fadeVolume += step;
            if (fadeVolume > 0) {
                fadeVolume = 0;
                isFading = 0;
            }
        }
        SetVolume(fadeVolume, 0);
    }
    return 1;
}

// 0x004bcf50: releases the buffers. A streamed sound being filled spins
// until the fill ends (retail reads the flag once, so it never ends).
void Sound::ReleaseBuffers() {
    EnterCriticalSection(&bufferLock);
    if (soundFlags & 4) {
        while (isFilling) {
        }
    }
    for (int i = 0; i < duplicateCount; i++) {
        if (duplicateBuffers[i]) {
            duplicateBuffers[i]->Release();
            duplicateBuffers[i] = 0;
        }
    }
    if (duplicateBuffers) {
        delete duplicateBuffers;
        duplicateBuffers = 0;
    }
    if (propertySet) {
        propertySet->Release();
        propertySet = 0;
    }
    if (dsBuffer3D) {
        dsBuffer3D->Release();
        dsBuffer3D = 0;
    }
    if (dsBuffer) {
        dsBuffer->Release();
        dsBuffer = 0;
    }
    g_MemTagStack->SubtractDirectXBytes(bufferBytes);
    bufferReady = 0;
    hardwarePreferred = 0;
    LeaveCriticalSection(&bufferLock);
}

// 0x004bd020: locks part of the buffer.
int Sound::LockBuffer(unsigned long offset, unsigned long bytes, void** first,
    unsigned long* firstBytes, void** second, unsigned long* secondBytes,
    unsigned long flags) {
    if (!dsBuffer) {
        *first = 0;
        *second = 0;
        return 0;
    }
    return dsBuffer->Lock(offset, bytes, first, firstBytes, second, secondBytes, flags) >= 0;
}

// 0x004bd080
int Sound::UnlockBuffer(void* first, unsigned long firstBytes, void* second, unsigned long secondBytes) {
    if (dsBuffer && first)
        return dsBuffer->Unlock(first, firstBytes, second, secondBytes) >= 0;
    return 0;
}

// 0x004bd0c0: refills `buffer` from the sound's archive entry or its file,
// skipping the 44-byte header. Both branches end at one `return 1`, which
// retail places after the file branch's delete, so the archive branch's
// success jumps there; each file failure deletes the stream on its own path.
int Sound::FillBufferFromFile(DirectSoundBuffer** buffer) {
    if (!buffer)
        return 0;
    if (isPacked) {
        ResourceItem* entry = g_ResourceManager->FindItem(soundName, 0);
        if (!entry)
            return 0;
        entry->archive->Seek(entry->offset, 0, 0);
        WaveFileHeader header;
        if (entry->archive->Read(&header, 0x2c, 1) != 1)
            return 0;
        if (!FillBufferFromStream(buffer, entry->archive, 0, bufferBytes))
            return 0;
    } else {
        FileStream* file = new (__FILE__, 1368) FileStream(g_ResourceManager);
        if (!file->Open(soundName, "rb", 0)) {
            delete file;
            return 0;
        }
        if (file->innerStream)
            file->Seek(file->sliceOffset, 0, 0);
        WaveFileHeader header;
        if (file->Read(&header, 0x2c, 1) != 1) {
            delete file;
            return 0;
        }
        if (!FillBufferFromStream(buffer, file, 0, bufferBytes)) {
            delete file;
            return 0;
        }
        delete file;
    }
    return 1;
}

// 0x004bd260: copies `bytes` of the stream into `buffer` at `offset`. At the
// end of the data a looping sound rewinds to the data start; any other is
// silenced and stopped.
int Sound::FillBufferFromStream(DirectSoundBuffer** buffer, FileStream* stream, unsigned long offset,
    unsigned long bytes) {
    void* first;
    unsigned long firstBytes;
    void* second;
    unsigned long secondBytes;

    if (!stream || !buffer)
        return 0;
    isFilling = 1;
    if ((*buffer)->Lock(offset, bytes, &first, &firstBytes, &second, &secondBytes, 0) != 0)
        return 0;
    if (firstBytes > 0) {
        if (stream->AtEnd()) {
            stream->Seek(stream->sliceOffset + 0x2c, 0, 1);
            if (!isLooping)
                goto ended;
        }
        stream->Read(first, firstBytes, 1);
    }
    if (secondBytes > 0) {
        if (stream->AtEnd()) {
            stream->Seek(stream->sliceOffset + 0x2c, 0, 1);
            if (!isLooping) {
            ended:
                memset(first, 0, firstBytes);
                memset(second, 0, secondBytes);
                filledHalf = 0;
                (*buffer)->SetCurrentPosition(0);
                (*buffer)->Stop();
            }
            (*buffer)->Unlock(first, firstBytes, second, secondBytes);
            isFilling = 0;
            return 1;
        }
        stream->Read(second, secondBytes, 1);
    }
    long result = (*buffer)->Unlock(first, firstBytes, second, secondBytes);
    isFilling = 0;
    if (result != 0)
        return 0;
    bufferReady = 1;
    return 1;
}

// 0x004bd4b0: creates the buffer a streamed sound is loaded into.
int Sound::CreatePendingBuffer() {
    ReleaseBuffers();
    int stereo = waveHeader.channels > 1;
    int is3D = (soundFlags >> 3) & 1;
    if (!CreateBuffer(&pendingBuffer, bufferBytes, waveHeader.samplesPerSec, waveHeader.bitsPerSample,
                               waveHeader.blockAlign, stereo, is3D, 1, controlsSet, 0))
        goto failed;
    if (is3D && !Query3DBuffer(pendingBuffer, &pendingBuffer3D))
        goto failed;
    return 1;
failed:
    return 0;
}

// 0x004bd540: creates a PCM buffer: static ones in software, others in
// hardware or deferred, 3D ones with the 3D algorithm.
int Sound::CreateBuffer(DirectSoundBuffer** buffer, unsigned long bytes, unsigned long rate,
    int bits, int blockAlign, int stereo, int is3D,
    int isStatic, unsigned long flags, int hardware) {
    PcmWaveFormat format;
    DirectSoundBufferDesc desc;

    memset(&format, 0, sizeof(format));
    format.formatTag = WAVE_FORMAT_PCM;
    format.channels = (stereo != 0) + 1;
    format.samplesPerSec = rate;
    format.blockAlign = blockAlign;
    format.avgBytesPerSec = format.blockAlign * rate;
    currentFrequency = rate;
    format.bitsPerSample = bits;
    memset(&desc, 0, sizeof(desc));
    desc.size = sizeof(desc);
    if (soundFlags & 2)
        desc.flags = flags | DSBCAPS_GETCURRENTPOSITION2 | DSBCAPS_CTRLPOSITIONNOTIFY | DSBCAPS_LOCSOFTWARE;
    else if (hardware)
        desc.flags = flags | DSBCAPS_GETCURRENTPOSITION2 | DSBCAPS_LOCHARDWARE;
    else
        desc.flags = flags | DSBCAPS_GETCURRENTPOSITION2 | DSBCAPS_LOCDEFER;
    if (is3D) {
        desc.flags |= DSBCAPS_MUTE3DATMAXDISTANCE | DSBCAPS_CTRL3D;
        desc.algorithm3D = DS3DALG_NO_VIRTUALIZATION;
    }
    if (isStatic)
        desc.flags |= DSBCAPS_STATIC;
    desc.bufferBytes = bytes;
    desc.format = (WaveFormatEx*)&format;
    if (SoundSystem()->directSound->CreateSoundBuffer(&desc, buffer, 0) < 0)
        return 0;
    g_MemTagStack->AddDirectXBytes(bytes);
    bufferBytes = bytes;
    SoundSystem()->RefreshSoundCaps();
    return 1;
}

// 0x004bd6a0
int Sound::DuplicateBuffer(DirectSoundBuffer** duplicate, Sound* source) {
    if (!source || !source->dsBuffer)
        return 0;
    return SoundSystem()->directSound->DuplicateSoundBuffer(source->dsBuffer, duplicate) >= 0;
}

// 0x004bd6e0
int Sound::Query3DBuffer(DirectSoundBuffer* buffer, DirectSound3DBuffer** buffer3D) {
    if (!buffer)
        goto failed;
    if (buffer->QueryInterface(IID_IDirectSound3DBuffer, (void**)buffer3D) < 0)
        goto failed;
    return 1;
failed:
    return 0;
}

// 0x004bd710
int Sound::QueryPropertySet() {
    if (!dsBuffer)
        return 0;
    if (dsBuffer->QueryInterface(IID_IKsPropertySet, (void**)&propertySet) < 0)
        return 0;
    return propertySet != 0;
}

// 0x004bd740
int Sound::Set3DParameters(DS3DBuffer* parameters) {
    if (SoundSystem()->audioStarted && dsBuffer && dsBuffer3D && bufferReady) {
        parameters->size = sizeof(*parameters);
        if (dsBuffer3D->SetAllParameters(parameters, DS3D_DEFERRED) < 0)
            return 0;
    }
    return 1;
}

// 0x004bd790
int Sound::Set3DMode(unsigned long mode) {
    if (SoundSystem()->audioStarted && dsBuffer && dsBuffer3D && bufferReady) {
        if (dsBuffer3D->SetMode(mode, DS3D_DEFERRED) < 0)
            return 0;
    }
    return 1;
}

// 0x004bd7e0-0x004bdb60: cache a 3D setting and, when forced or changed
// while playing, apply it (deferred).
int Sound::Set3DPosition(Vector3 position, int force) {
    if (SoundSystem()->audioStarted) {
        if (dsBuffer && dsBuffer3D && bufferReady &&
            (force || ((parameters3D.position.x != position.x || parameters3D.position.y != position.y ||
                        parameters3D.position.z != position.z) &&
                       IsPlaying()))) {
            if (dsBuffer3D->SetPosition(position.x, position.y, position.z, DS3D_DEFERRED) < 0)
                return 0;
        }
        parameters3D.position = position;
    }
    return 1;
}

int Sound::Set3DVelocity(Vector3 velocity, int force) {
    if (SoundSystem()->audioStarted) {
        if (dsBuffer && dsBuffer3D && bufferReady &&
            (force || ((parameters3D.velocity.x != velocity.x || parameters3D.velocity.y != velocity.y ||
                        parameters3D.velocity.z != velocity.z) &&
                       IsPlaying()))) {
            if (dsBuffer3D->SetVelocity(velocity.x, velocity.y, velocity.z, DS3D_DEFERRED) < 0)
                return 0;
        }
        parameters3D.velocity = velocity;
    }
    return 1;
}

int Sound::Set3DDistanceRange(float minDistance, float maxDistance, int force) {
    if (SoundSystem()->audioStarted) {
        if (dsBuffer && dsBuffer3D && bufferReady &&
            (force || ((parameters3D.minDistance != minDistance || parameters3D.maxDistance != maxDistance) &&
                       IsPlaying()))) {
            if (dsBuffer3D->SetMinDistance(minDistance, DS3D_DEFERRED) < 0 || dsBuffer3D->SetMaxDistance(maxDistance, DS3D_DEFERRED) < 0)
                return 0;
        }
        parameters3D.minDistance = minDistance;
        parameters3D.maxDistance = maxDistance;
    }
    return 1;
}

int Sound::Set3DConeAngles(unsigned long insideConeAngle, unsigned long outsideConeAngle, int force) {
    if (SoundSystem()->audioStarted) {
        if (dsBuffer && dsBuffer3D && bufferReady &&
            (force || ((parameters3D.insideConeAngle != insideConeAngle ||
                        parameters3D.outsideConeAngle != outsideConeAngle) &&
                       IsPlaying()))) {
            if (dsBuffer3D->SetConeAngles(insideConeAngle, outsideConeAngle, DS3D_DEFERRED) < 0)
                return 0;
        }
        parameters3D.insideConeAngle = insideConeAngle;
        parameters3D.outsideConeAngle = outsideConeAngle;
    }
    return 1;
}

int Sound::Set3DConeOrientation(Vector3 orientation, int force) {
    if (SoundSystem()->audioStarted) {
        if (dsBuffer && dsBuffer3D && bufferReady &&
            (force || ((parameters3D.coneOrientation.x != orientation.x ||
                        parameters3D.coneOrientation.y != orientation.y ||
                        parameters3D.coneOrientation.z != orientation.z) &&
                       IsPlaying()))) {
            if (dsBuffer3D->SetConeOrientation(orientation.x, orientation.y, orientation.z, DS3D_DEFERRED) < 0)
                return 0;
        }
        parameters3D.coneOrientation = orientation;
    }
    return 1;
}

int Sound::Set3DConeOutsideVolume(long volume, int force) {
    if (SoundSystem()->audioStarted) {
        if (dsBuffer && dsBuffer3D && bufferReady &&
            (force || (parameters3D.coneOutsideVolume != volume && IsPlaying()))) {
            if (dsBuffer3D->SetConeOutsideVolume(volume, DS3D_DEFERRED) < 0)
                return 0;
        }
        parameters3D.coneOutsideVolume = volume;
    }
    return 1;
}

// 0x004bdbd0: qsort order of sounds, least recently played first.
static int __cdecl CompareSounds(const void* a, const void* b) {
    Sound* first = *(Sound**)a;
    Sound* second = *(Sound**)b;
    if (first->lastPlayTime < second->lastPlayTime)
        return -1;
    return first->lastPlayTime != second->lastPlayTime;
}

// 0x004bdc00: loads queued streamed sounds until the stop event: makes room
// within the budget, creates and fills the buffer, and plays the sound
// unless it was stopped meanwhile.
// Not exact (91 of 483 bytes, 478 compiled: retail keeps `audio` in ebp and
// the queue lock then `loaded` in ebx; docs/AUDIO_LOADER_THREAD.md).
unsigned __stdcall SoundMemoryManager::LoaderThreadProc(void* context) {
    SoundMemoryManager* audio = (SoundMemoryManager*)context;
    HANDLE events[2];
    unsigned long result;

    events[0] = audio->queuedEvent;
    events[1] = audio->stopEvent;
    while ((result = WaitForMultipleObjects(2, events, FALSE, INFINITE)) != WAIT_FAILED) {
        switch (result) {
        case 0:
            while (1) {
                EnterCriticalSection(&audio->queueLock);
                if (audio->queuedSounds.m_count <= 0) {
                    LeaveCriticalSection(&audio->queueLock);
                    break;
                }
                Sound* sound = audio->queuedSounds.Get(0);
                audio->queuedSounds.Remove(sound);
                LeaveCriticalSection(&audio->queueLock);
                if (!(sound->soundFlags & 4))
                    continue;
                EnterCriticalSection(&sound->bufferLock);
                int ready = sound->bufferReady;
                LeaveCriticalSection(&sound->bufferLock);
                if (ready)
                    continue;
                EnterCriticalSection(&sound->bufferLock);
                unsigned long bytes = sound->bufferBytes;
                LeaveCriticalSection(&sound->bufferLock);
                EnterCriticalSection(&audio->queueLock);
                audio->MakeRoomForSound(bytes);
                LeaveCriticalSection(&audio->queueLock);
                EnterCriticalSection(&sound->bufferLock);
                int loaded = 0;
                if (sound->CreatePendingBuffer()) {
                    sound->FillBufferFromFile(&sound->pendingBuffer);
                    sound->loadQueued = 0;
                    sound->bufferReady = 1;
                    sound->dsBuffer = sound->pendingBuffer;
                    sound->dsBuffer3D = sound->pendingBuffer3D;
                    sound->pendingBuffer = 0;
                    sound->pendingBuffer3D = 0;
                    loaded = 1;
                    if (!sound->isStopped)
                        sound->Play();
                }
                LeaveCriticalSection(&sound->bufferLock);
                if (loaded) {
                    EnterCriticalSection(&audio->queueLock);
                    audio->RecordLoadedSound(sound, bytes);
                    LeaveCriticalSection(&audio->queueLock);
                }
            }
            break;
        case 1:
            goto stopped;
        }
    }
stopped:
    _endthreadex(0);
    return 0;
}

// 0x004bddf0
SoundMemoryManager::SoundMemoryManager() {
    loaderThread = 0;
    stopEvent = 0;
    queuedEvent = 0;
    InitializeCriticalSection(&queueLock);
    loadedBytes = 0;
    byteBudget = 0;
}

// 0x004bde40: signals the thread to stop and waits for it.
SoundMemoryManager::~SoundMemoryManager() {
    if (loaderThread) {
        SetEvent(stopEvent);
        WaitForSingleObject(loaderThread, INFINITE);
        if (loaderThread) {
            CloseHandle(loaderThread);
            loaderThread = 0;
        }
    }
    if (stopEvent) {
        CloseHandle(stopEvent);
        stopEvent = 0;
    }
    if (queuedEvent) {
        CloseHandle(queuedEvent);
        queuedEvent = 0;
    }
    DeleteCriticalSection(&queueLock);
}

// 0x004bdef0: starts the loader thread with a budget of `budget` bytes.
int SoundMemoryManager::StartLoaderThread(int budget) {
    unsigned threadId;

    byteBudget = budget;
    queuedEvent = CreateEventA(0, FALSE, FALSE, 0);
    stopEvent = CreateEventA(0, FALSE, FALSE, 0);
    loaderThread = (HANDLE)_beginthreadex(0, 0, LoaderThreadProc, this, 0, &threadId);
    if (!queuedEvent || !stopEvent || !loaderThread)
        return 0;
    SetThreadPriority(loaderThread, THREAD_PRIORITY_BELOW_NORMAL);
    if (!queuedSounds.Init(8, 16))
        return 0;
    return loadedSounds.Init(8, 16);
}

// 0x004bdfc0: queues a streamed sound whose buffer is not ready.
void SoundMemoryManager::QueueSoundLoad(Sound* sound) {
    if (sound && (sound->soundFlags & 4)) {
        EnterCriticalSection(&sound->bufferLock);
        int ready = sound->bufferReady;
        LeaveCriticalSection(&sound->bufferLock);
        if (!ready) {
            EnterCriticalSection(&queueLock);
            queuedSounds.Add(sound);
            LeaveCriticalSection(&queueLock);
            SetEvent(queuedEvent);
        }
    }
}

// 0x004be0a0
void SoundMemoryManager::RecordLoadedSound(Sound* sound, int bytes) {
    loadedBytes += bytes;
    loadedSounds.Add(sound);
}

// 0x004be130: unloads the least recently played idle sounds until `bytes`
// more fit in the budget.
void SoundMemoryManager::MakeRoomForSound(int bytes) {
    unsigned long total = loadedBytes + bytes;
    if (total < byteBudget)
        return;
    qsort(loadedSounds.m_data, loadedSounds.m_count, sizeof(Sound*), CompareSounds);
    for (int i = 0; i < loadedSounds.m_count; i++) {
        Sound* sound = loadedSounds.Get(i);
        if (sound) {
            int queued = 0;
            for (int j = 0; j < queuedSounds.m_count; j++) {
                if (loadedSounds.Get(j) == sound)
                    queued = 1;
            }
            if (!sound->IsPlaying() && !queued) {
                UnloadSound(sound);
                total -= sound->bufferBytes;
                i--;
            }
            if (total < byteBudget)
                return;
        }
    }
}

// 0x004be220: releases a sound's buffers and forgets it.
void SoundMemoryManager::UnloadSound(Sound* sound) {
    sound->IsPlaying();
    sound->ReleaseBuffers();
    loadedBytes -= sound->bufferBytes;
    loadedSounds.Remove(sound);
}

// 0x004be280: an empty device record.
SoundDeviceRecord::SoundDeviceRecord() {
    memset(&guid, 0, sizeof(guid));
    strcpy(description, "");
    memset(&caps, 0, sizeof(caps));
}

// 0x004be2d0: records the device and its caps. The probe object is only
// released on success (retail behaviour).
int SoundDeviceRecord::ProbeSoundDevice(Guid* deviceGuid, const char* text) {
    if (!deviceGuid)
        return 0;
    guid = *deviceGuid;
    strncpy(description, text, 0x7f);
    DirectSound* sound = 0;
    if (DirectSoundCreate(deviceGuid, &sound, 0) < 0)
        goto failed;
    caps.size = sizeof(caps);
    if (sound->GetCaps(&caps) < 0)
        goto failed;
    if (sound)
        sound->Release();
    return 1;
failed:
    return 0;
}

// 0x004be370: reads the sound options; the bitfield stores are VC6's
// bitfield code shape.
PCSoundInterface::PCSoundInterface() {
    allowSoundHardware = g_TrackGame->GetRegistryFlag("AllowSoundHardware", 1);
    allowSoundEnumeration = g_TrackGame->GetRegistryFlag("AllowSoundEnumeration", 1);
    soundDeviceCount = 0;
    selectedSoundDevice = 0;
    directSound = 0;
    listener = 0;
    primaryBuffer = 0;
    soundMemoryManager = 0;
    startupPrimaryVolume = 0;
    memset(&soundCaps, 0, sizeof(soundCaps));
    eaxAvailable = 0;
    allowEAXExtension = g_TrackGame->GetRegistryFlag("AllowEAXExtension", 0);
    eaxProbeSound = 0;
    eaxProbeGroup = 0;
}

// 0x004be4b0: releases the helpers and DirectSound objects, restoring the
// primary buffer's start-up volume first.
PCSoundInterface::~PCSoundInterface() {
    if (soundMemoryManager)
        delete soundMemoryManager;
    if (eaxProbeSound) {
        eaxProbeSound->Release();
        eaxProbeSound = 0;
    }
    if (eaxProbeGroup) {
        eaxProbeGroup->Release();
        eaxProbeGroup = 0;
    }
    if (listener) {
        listener->Release();
        listener = 0;
    }
    if (primaryBuffer)
        primaryBuffer->SetVolume(startupPrimaryVolume);
    if (primaryBuffer) {
        primaryBuffer->Release();
        primaryBuffer = 0;
    }
    if (directSound) {
        directSound->Release();
        directSound = 0;
    }
}

// 0x004be5a0: creates DirectSound (on the enumerated device with the most
// hardware mixing buffers when enumeration is allowed; the start-up clears
// that option first, so it never is), the primary buffer and the helper,
// sets the format and queries the listener. 0x8878000a is returned when
// already started or without a primary buffer.
long PCSoundInterface::InitializeSound(int rate, int stereo, int bits, int budget, int allowEax) {
    long result;

    if (audioStarted)
        return 0x8878000a;
    audioStarted = 0;
    allowSoundEnumeration = 0;
    allowEAXExtension = allowEax;
    if (allowSoundEnumeration) {
        g_EnumeratedSoundDeviceCount = 0;
        DirectSoundEnumerateA(EnumSoundDeviceCallback, this);
        soundDeviceCount = g_EnumeratedSoundDeviceCount;
        unsigned long best = soundDevices[0].caps.maxHwMixingAllBuffers;
        selectedSoundDevice = soundDevices;
        for (int i = 0; i < g_EnumeratedSoundDeviceCount; i++) {
            if (soundDevices[i].caps.maxHwMixingAllBuffers > best) {
                best = soundDevices[i].caps.maxHwMixingAllBuffers;
                selectedSoundDevice = &soundDevices[i];
            }
        }
        g_EnumeratedSoundDeviceCount = 0;
        if ((result = DirectSoundCreate(&selectedSoundDevice->guid, &directSound, 0)) != 0)
            goto done;
    } else if ((result = DirectSoundCreate(0, &directSound, 0)) != 0) {
        goto done;
    }
    if ((result = directSound->SetCooperativeLevel(g_TrackGame->windowHandle, DSSCL_PRIORITY)) != 0)
        goto done;
    primaryBuffer = CreatePrimaryBuffer();
    if (!primaryBuffer)
        return 0x8878000a;
    soundMemoryManager = new (__FILE__, 2367) SoundMemoryManager;
    if (!soundMemoryManager || !soundMemoryManager->StartLoaderThread(budget))
        return 0;
    audioStarted = 1;
    RefreshSoundCaps();
    loadedSounds.Init(8, 8);
    loaded3DSounds.Init(8, 8);
    primaryBuffer->GetVolume(&startupPrimaryVolume);
    SetPrimaryFormat(rate, stereo, bits);
    result = primaryBuffer->QueryInterface(IID_IDirectSound3DListener, (void**)&listener);
    if (result == 0)
        ProbeEAXSupport();
done:
    return result;
}

// 0x004be7b0: DirectSoundEnumerate callback; `context` is the interface.
int __stdcall PCSoundInterface::EnumSoundDeviceCallback(Guid* guid, const char* description,
    const char* module, void* context) {
    if (g_EnumeratedSoundDeviceCount >= 4)
        return 0;
    PCSoundInterface* sound = (PCSoundInterface*)context;
    if (sound->soundDevices[g_EnumeratedSoundDeviceCount].ProbeSoundDevice(guid, description))
        g_EnumeratedSoundDeviceCount++;
    return 1;
}

// 0x004be800: a new listener interface from the primary buffer, or 0.
DirectSound3DListener* PCSoundInterface::QueryListener() {
    if (!audioStarted && !primaryBuffer)
        return 0;
    DirectSound3DListener* listener = 0;
    long result = primaryBuffer->QueryInterface(IID_IDirectSound3DListener, (void**)&listener);
    return result < 0 ? 0 : listener;
}

// 0x004be850
int PCSoundInterface::RefreshSoundCaps() {
    return GetSoundCaps(&soundCaps);
}

// 0x004be860: fills `caps` from DirectSound.
int PCSoundInterface::GetSoundCaps(DirectSoundCaps* caps) {
    if (!audioStarted)
        return 0;
    if (caps && directSound) {
        caps->size = sizeof(*caps);
        if (directSound->GetCaps(caps) < 0)
            return 0;
    }
    return 1;
}

// 0x004be8b0: formats the free hardware resources into a local buffer that
// is never output.
void PCSoundInterface::FormatSoundCapsReport() {
    DirectSoundCaps caps;
    char text[512];

    if (audioStarted) {
        GetSoundCaps(&caps);
        sprintf(text,
                "\nSound Card reports:\n"
                "\tdwFreeHwMixingStaticBuffers %d (%d Currently Allocated)\n"
                "\tdwFreeHw3DStaticBuffers %d (%d Currently Allocated)\n"
                "\tdwFreeHwMemBytes %d (%d Currently Allocated)\n\n",
                caps.freeHwMixingStaticBuffers, caps.maxHwMixingStaticBuffers - caps.freeHwMixingStaticBuffers,
                caps.freeHw3DStaticBuffers, caps.maxHw3DStaticBuffers - caps.freeHw3DStaticBuffers,
                caps.freeHwMemBytes, caps.totalHwMemBytes - caps.freeHwMemBytes);
    }
}

// 0x004be910: sets the primary buffer's PCM format.
// Not exact (108 of 158 bytes: retail keeps `rate` in esi from the entry and
// loads `stereo` late into edx; docs/PCAUDIO.md lists the forms tried).
int PCSoundInterface::SetPrimaryFormat(int rate, int stereo, int bits) {
    if (!audioStarted)
        return 0;
    WaveFormatEx format;
    memset(&format, 0, 16); // the PCM part only; extraSize is left as is
    format.formatTag = WAVE_FORMAT_PCM;
    format.bitsPerSample = bits;
    format.channels = (stereo != 0) + 1;
    format.samplesPerSec = rate;
    format.avgBytesPerSec = format.channels * format.bitsPerSample * format.samplesPerSec / 8;
    format.blockAlign = format.channels * format.bitsPerSample / 8;
    return primaryBuffer->SetFormat(&format) >= 0;
}

// 0x004be9b0: sets the primary buffer's volume.
int PCSoundInterface::SetPrimaryVolume(long volume) {
    if (audioStarted && primaryBuffer)
        return primaryBuffer->SetVolume(volume) >= 0;
    return 0;
}

// 0x004be9e0: creates a sound group and a probe sound; with hardware sound
// allowed and mixing buffers available, a small 3D buffer that supports the
// EAX listener properties enables them with the arena environment.
void PCSoundInterface::ProbeEAXSupport() {
    if (!audioStarted)
        return;
    eaxProbeGroup = new (__FILE__, 2574) SoundGroup(1);
    eaxProbeSound = new (__FILE__, 2575) Sound(eaxProbeGroup, 1);
    if (eaxProbeGroup && eaxProbeSound && allowSoundHardware && soundCaps.maxHwMixingAllBuffers >= 1 &&
        eaxProbeSound->CreateBuffer(&eaxProbeSound->dsBuffer, 0x400, 11025, 16, 2, 0, 1, 1, 16, 1) &&
        eaxProbeSound->SupportsProperty(&DSPROPSETID_EAX_ListenerProperties, DSPROPERTY_EAX_ALL,
                                        KSPROPERTY_SUPPORT_GET | KSPROPERTY_SUPPORT_SET)) {
        eaxAvailable = 1;
        SetEAXEnvironment(EAX_ENVIRONMENT_ARENA);
    }
}

// 0x004beb10: creates the primary buffer (3D and volume control), or 0.
DirectSoundBuffer* PCSoundInterface::CreatePrimaryBuffer() {
    DirectSoundBuffer* buffer = 0;
    DirectSoundBufferDesc desc = {0};

    memset(&desc, 0, sizeof(desc));
    desc.size = sizeof(desc);
    desc.flags = DSBCAPS_PRIMARYBUFFER | DSBCAPS_CTRL3D | DSBCAPS_CTRLVOLUME;
    desc.bufferBytes = 0;
    long result = directSound->CreateSoundBuffer(&desc, &buffer, 0);
    return result < 0 ? 0 : buffer;
}

// 0x004beb80-0x004becd0: listener settings, deferred (flag 1) until
// 0x004beb80 commits them.
int PCSoundInterface::CommitListenerSettings() {
    if (!audioStarted)
        return 0;
    return listener->CommitDeferredSettings() >= 0;
}

int PCSoundInterface::SetListenerDistanceFactor(float factor) {
    if (!audioStarted)
        return 0;
    return listener->SetDistanceFactor(factor, DS3D_DEFERRED) >= 0;
}

int PCSoundInterface::SetListenerDopplerFactor(float factor) {
    if (!audioStarted)
        return 0;
    return listener->SetDopplerFactor(factor, DS3D_DEFERRED) >= 0;
}

int PCSoundInterface::SetListenerOrientation(Vector3 front, Vector3 top) {
    if (!audioStarted)
        return 0;
    return listener->SetOrientation(front.x, front.y, front.z, top.x, top.y, top.z, DS3D_DEFERRED) >= 0;
}

int PCSoundInterface::SetListenerPosition(Vector3 position) {
    if (!audioStarted)
        return 0;
    return listener->SetPosition(position.x, position.y, position.z, DS3D_DEFERRED) >= 0;
}

int PCSoundInterface::SetListenerVelocity(Vector3 velocity) {
    if (!audioStarted)
        return 0;
    return listener->SetVelocity(velocity.x, velocity.y, velocity.z, DS3D_DEFERRED) >= 0;
}

int PCSoundInterface::SetListenerRolloffFactor(float factor) {
    if (!audioStarted)
        return 0;
    return listener->SetRolloffFactor(factor, DS3D_DEFERRED) >= 0;
}

// 0x004bed00: sets the EAX listener environment when EAX is available and
// allowed.
int PCSoundInterface::SetEAXEnvironment(unsigned long value) {
    if (audioStarted && eaxAvailable && eaxProbeSound && allowEAXExtension)
        return eaxProbeSound->SetProperty(&DSPROPSETID_EAX_ListenerProperties, DSPROPERTY_EAX_ENVIRONMENT,
                                          0, 0, &value, sizeof(value));
    return 0;
}

// 0x004bed40: sets all four EAX listener values (16 bytes) at once.
int PCSoundInterface::SetEAXListenerParameters(void* parameters) {
    if (audioStarted && eaxAvailable && eaxProbeSound && allowEAXExtension)
        return eaxProbeSound->SetProperty(&DSPROPSETID_EAX_ListenerProperties, DSPROPERTY_EAX_ALL, 0, 0,
                                          parameters, 16);
    return 0;
}
