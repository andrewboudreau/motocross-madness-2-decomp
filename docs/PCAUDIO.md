# PCAudio.cpp: PCSoundInterface and Sound

`src/krusty2/PCAudio.cpp` with `SoundInterface.h` and `PCAudio.h`; the
file runs from `0x004bb630` to `0x004bed40`.
Literal evidence: `D:\aardvark\VC\krusty2\PCAudio.cpp` (`0x0056fa28`, the
`__FILE__` of the allocations at lines 2367, 2574 and 2575), the option names
`AllowSoundHardware`, `AllowSoundEnumeration` and `AllowEAXExtension`, the
"Sound Card reports" format string (`0x0056fac8`), RTTI for
`PCSoundInterface : SoundInterface` (vtable `0x00555d9c`, whose only slot is
the deleting destructor `0x004be490`; strict exact, as is Sound's `0x004bbb40`), `Sound` (`0x00555d88`) and
`SoundGroup` (`0x00550500`).

The DirectSound identities are strong inference, not RTTI: the listener is
queried from the primary buffer with the bytes of IID_IDirectSound3DListener
(`0x00556c90`, {279AFA84-4981-11CE-A521-0020AF0BE560}), the primary buffer
description is 0x24 bytes with flags 0x91 (primary, 3D, volume), the caps
are 0x60 bytes, and the imports are DSOUND.dll ordinals 1 and 2
(`0x005330a0`, `0x005330a6`). The interface method names follow these
interfaces and the call shapes, as do those of the interfaces Sound
queries (below). `0x00556d20` holds the EAX 1.0 listener property set GUID.
PCAudio.cpp takes its `dsound.h` values from `src/sdk/SdkCompat.h`. Three of
them, `DSBCAPS_LOCDEFER`, `DSBPLAY_LOCHARDWARE` and `DSBPLAY_LOCSOFTWARE`, are
DirectX 7's: VC98's DirectX 5 DSOUND.H predates them, and their values are
those of the Windows SDK's dsound.h (tier 2). The unit writes DirectSound
values by name where the API fixes them: InitializeSound's DSERR_ALLOCATED,
ProbeEAXSupport's DSBCAPS_CTRL3D buffer, and the WAIT_OBJECT_0 results of the
refill and loader threads. Semantic method names such as
`InitializeSound`, `CreatePrimaryBuffer`, `SetListenerPosition` and
`SetEAXEnvironment` describe decoded behavior; they are provisional
reconstruction names, not recovered symbols.

PCVideoCard.cpp's GUID block defines the buffer algorithm identifier
`DS3DALG_NO_VIRTUALIZATION` at `0x00556cf0` and the listener property set
`DSPROPSETID_EAX_ReverbProperties` (EAX 1.0's name) at `0x00556d20`
([PCVIDEOCARD](PCVIDEOCARD.md#the-guid-block)). CreateBuffer
copies all 16 algorithm bytes when constructing a 3D buffer; ProbeEAXSupport,
SetEAXEnvironment and SetEAXListenerParameters pass the property-set address.
Their complete 342/301/61/61-byte bodies remain strict exact.
`tests/test_directx_guids.py` checks the actual native data symbols, complete
readonly storage and all six audio/network consumers. Before the game linked,
the four added constants reduced the real build from 438 to 434 unresolved
names, with no additions and 211/211 units compiled. This supplies data
dependencies; hardware EAX support and live network services remain
unestablished.

The same naming convention covers Sound's playback, buffer, streaming and
3D helpers (`Play`, `LoadWave`, `LockBuffer`, `Set3DDistanceRange`) and the
loader's queue and eviction helpers. Device and interface members in
`SoundInterface.h` retain their offsets in comments. Callers, near-miss
samples and COFF bindings use the same names and retail addresses.

Layout (0x478 bytes, the size Game's initialiser allocates): SoundInterface's
two `ContainerList`s (+0x04, +0x18) and started bit (+0x2c); the device count and chosen device (+0x30, +0x34);
four 0xf0-byte device records (+0x38: GUID, 128-byte description, caps); the
start-up primary volume (+0x3f8); the caps (+0x3fc); option bits (+0x45c);
DirectSound, listener and primary buffer (+0x460..+0x468); the 0x54-byte
thread helper (+0x46c); the EAX probe's SoundGroup and Sound (+0x470,
+0x474).

Exact (24 calibration cases): the helper's constructor and destructor
(`0x004bddf0`, `0x004bde40`), the device record's constructor and probe
(`0x004be280`, `0x004be2d0`), PCSoundInterface's constructor and destructor
(`0x004be370`, `0x004be4b0`), the start-up `0x004be5a0`, the enumeration
callback `0x004be7b0`, `0x004be800`–`0x004be8b0`, `0x004be9b0`, the EAX
probe `0x004be9e0`, the primary buffer `0x004beb10`, the listener setters
`0x004beb80`–`0x004becd0` and the EAX property setters `0x004bed00` and
`0x004bed40`.

Source shapes:

- `0x004bddf0` must be defined in this file: with its body visible VC6 emits
  no EH frame around `new SoundMemoryManager` in `0x004be5a0`, as retail.
- The constructor `0x004be370` stores the options with VC6's bitfield code,
  so they are bitfields.
- `0x004be2d0` and `0x004be5a0` share failure exits through `goto`; in
  `0x004be5a0` the result stays in edi and every DirectSound failure returns
  it through one exit. The start-up clears "AllowSoundEnumeration" before
  testing it, so the enumeration branch is dead (retail behaviour).
- `0x004beb10` declares the buffer pointer before the description, which is
  both `= {0}`-initialised and `memset`, as retail clears it twice.

Not exact, in retail order: `0x004be910`, which sets the primary format
([below](#pcsoundinterfacesetprimaryformat)).

## Sound and its helpers

`Sound : BaseObject` (0x1f8 bytes) wraps one DirectSound buffer: +0x0c the
buffer and +0x10 its 3D interface (IID_IDirectSound3DBuffer bytes at
`0x00556ca0`), +0x14 its property set (IID_IKsPropertySet, `0x00556ce0`),
+0x18/+0x1c the buffer a streamed sound is being loaded into, +0x20/+0x24
duplicate buffers, +0x28 the sound a duplicate shares, a fade (+0x2c..+0x38),
the notifier (+0x3c), the stream (+0x40), a critical section (+0x48), the
name (+0x60), the time last played (+0x164), the 44-byte RIFF header
(+0x16a, so the PCM format sits at +0x17e), the buffer size, frequency,
volume and pan (+0x198..+0x1a4), the cached DS3DBUFFER (+0x1a8, 0x40 bytes)
and flag words (+0x1e8..+0x1f5). The 0x1c-byte notifier refills a streamed
buffer's halves from a thread woken through IDirectSoundNotify
(`0x00556cd0`). PCSoundInterface's +0x46c helper, which has no RTTI, is a
sound memory manager: its thread creates and fills queued streamed sounds,
evicting the least recently played idle ones to stay within the budget.

Member names (PCAudio.h) follow these roles: `dsBuffer`, `dsBuffer3D`,
`propertySet`, `pendingBuffer`, `duplicateBuffers`/`duplicateCount`,
`duplicateSource`, `fade`/`fadeVolume`, `notifier`, `sourceStream`,
`filledHalf` (the half the notifier thread last refilled), `bufferLock`,
`soundName`, `lastPlayTime`, `waveHeader`, `bufferBytes`, the cached
`currentFrequency`/`currentVolume`/`currentPan`, `parameters3D`,
`soundFlags`, `controlsSet` and `lastPlayFlags`; the notifier's
`firstHalfEvent`/`secondHalfEvent`/`stopEvent`/`refillThread`; the memory
manager's `loaderThread`, `queuedEvent`, `queueLock`, `byteBudget`,
`loadedBytes`, `queuedSounds` and `loadedSounds`. SoundInterface's +0x2c
bit is `audioStarted`. The names are ours (tier 3); the roles come from the
DirectSound calls and the sample's flow.

Exact (42 more calibration cases): the WAV loader `0x004bbef0` (reads the
44-byte header, creates the buffer with a hardware-then-software retry for
looping sounds, registers the sound, fills it and makes duplicates) and the
streaming copy `0x004bd260`; also the notifier's thread, constructor,
start and destructor (`0x004bb630`–`0x004bb810`); Sound's constructor,
destructor, play, settings, control flags, property set, stop, playing test,
positions, restore, pause, fade, release, lock/unlock, buffer creation and
duplication and the 3D setters (`0x004bba10`–`0x004bdb60`); the qsort
comparison `0x004bdbd0`; the archive-entry sound factory `0x004bb890`
(384 bytes); and the manager's start, queue, record, eviction
and unload (`0x004bdef0`–`0x004be220`).

Source shapes:

- `goto failed` gives the shared failure exit of play, stop and the 3D
  buffer query.
- `ContainerList::Init` returns whether it allocated: the manager's start
  returns the second list's result from the fresh pointer, not a reload.
- The notifier thread dispatches on the wait result with a `switch`.
- In the buffer creator the flags are or-ed before the algorithm GUID is
  copied.
- The streaming copy inlines FileStream's end-of-stream test
  (out-of-line copy `0x00430ff0`, now an inline member in TextureMap.h),
  tests the locked sizes as `> 0` (unsigned, `jbe`) and jumps into the
  silence block from the first half.

Exact (6 more): the frequency, volume and pan setters
(`0x004bcb30`/`0x004bcbe0`/`0x004bcca0`), the loader `0x004bc320`, the
duplicator `0x004bc4c0` and the streamed buffer creator `0x004bd4b0`.
Their source shapes:

- The duplicate loops are guarded do-whiles (`int i = 0; if (duplicateCount >
  0) do { ... } while (++i ...)`): VC6 leaves a do-while unrotated, which
  gives retail's `jge store; jmp top` exit with the shared `return 0`
  between the loop and the final store. `for`, `while`, `break` with a later
  test and gotos all rotate the loop.
- The volume clamp is `if (volume >= -10000) { if (volume > 0) volume = 0; }
  else volume = -10000;` (the `volume = -10000` block last).
- The 0x103-character name copy is a macro, not an inline function
  (`CopySoundName`, like Net.cpp's NET_ERROR_TEXT, with a `count` ternary):
  the inline version keeps the destination address in a register and swaps
  `this` and the source pointer in 0x004bc4c0 and 0x004bc320.
- The streamed buffer creator computes `stereo` into a local before `is3D`.

Exact (1 more): the refill `0x004bd0c0` (412 bytes; see
[Sound::FillBufferFromFile](#soundfillbufferfromfile)).

Exact (1 more): the start-up `0x004bc6b0` (656 bytes). Every failure goes
to the shared `failed` return with `goto`, the streamed branch's `Play()`
failure included. As `return 0` there, VC6 cross-jumped it with the `& 5`
branch's `Play()` failure; with `goto failed` the streamed failure keeps its
own epilogue (returning Play's zero from eax) and the `& 5` one falls into
`failed`, like retail. It needs PCAudio.cpp's notifier constructor to drop
the EH frame of `new SoundRefillNotifier`.

Not exact, in retail order in PCAudio.cpp: `0x004be910`
([below](#pcsoundinterfacesetprimaryformat)) and the manager's thread
`0x004bdc00` ([PCAUDIO.md](#forms-tried)).
The manager's complete
loader-thread review and native boundary tests are documented in
[PCAUDIO.md](#functional-build-review-1).

Every function of PCAudio.cpp (`0x004bb630`–`0x004bed40`) is now either
exact or a documented near miss. `0x004be330` is not a function start: it is
mid-instruction (`lea eax, [esi + 0x90]` at `0x004be32d`) inside
`0x004be2d0`.

## Functions

### g_EnumeratedSoundDeviceCount

The enumeration callback's device count is a file-level global rather than
a class static: declaring a static data member in SoundInterface.h shifts
the compiler-generated `$E` names in every file that includes it, which
breaks Game.cpp's initializer matches. PCAudio.cpp tags it `//! codegen`.

### SoundSystem

`SoundSystem()` is a macro for
`(PCSoundInterface*)LpGame->soundInterface`; as an inline function
VC6 allocates the two loads to other registers (tagged `//! codegen`).

### LoadEntrySound

`0x004bb890`, exact. The factory sends its three load failures with `goto`
to one `delete sound; return 0;` block inside the last (fresh load)
branch, where retail lays it out; the two early failures keep their own
epilogues. A shared tail after the if/else, or a delete in every branch,
changes the layout. PCAudio.cpp tags it `//! codegen`.

### Sound::FillBufferFromFile

`0x004bd0c0`, exact (412 bytes, with the EH frame of `new FileStream`).
The archive and file branches are an if/else with one `return 1` after
it; the file branch deletes the stream in each failure's own block and
once more before falling out. Retail places that `return 1` after the
file branch's delete, and the archive branch's success jumps to it, while
the archive Fill failure keeps its own epilogue (eax is already zero).
Returning from inside each branch lets VC6 fold the archive result into
`neg/sbb` and put the file success tail first. PCAudio.cpp tags it
`//! codegen`.

### PCSoundInterface::SetPrimaryFormat

`0x004be910`, not exact: 108/158 strict bytes, 43/51 aligned
instructions, 158 bytes compiled (re-measured 2026-12-07); the
[functional build review](#functional-build-review) below covers its
behaviour. The 0x14-byte frame (a WAVEFORMATEX-sized local with only the
first 16 bytes cleared), the arithmetic and the call match; only the
scheduling of the zeroing stores against the argument loads differs.
Retail clears all 16 bytes first, keeps `rate` in esi from the entry and
loads `stereo` late into edx; VC6 here does the reverse.

Forms tried: every order of the four field assignments, a channel
temporary, `?:` and an if/else body leave VC6 loading `stereo` into esi
first; so do all 24 assignment orders x five channel-count spellings,
memset sizes 16 and sizeof - 4, a derived struct clearing in its
constructor, unsigned/short parameter types (bool or unsigned char
`stereo`: 38) and blockAlign first; avgBytesPerSec from `rate` or as a
product scores lower. Also unchanged or worse: all 24 orders of the four
computed stores, 0..7 dead initialised locals, `samples`/`channels`
locals and the byte rate from `(unsigned long)rate` (1536 forms).

No gain either: `1 + (stereo != 0)`, `!!stereo + 1` and
`(stereo ? 1 : 0) + 1` give the same 108; `channels = 1; if (stereo)
channels = 2;` (34), an inline SetPcmFormat(format*, channels, rate,
bits) helper (51) and rate first with (unsigned short) casts (68) are
worse.

2026-12-20: `tools/decl_shift_scan.py` 108 at every k = 0..63;
`tools/register_web.py --all-r` finds one web swap (esi, 4 operands against 3
on edx: `stereo` in esi where retail keeps `rate` there) and two edx point
swaps, the load order described above; `tools/shift_score.py` 0.785. Stays R.

## Functional build review

`PCSoundInterface::SetPrimaryFormat` at `0x004be910` sits between `0x004be8b0`
and `SetPrimaryVolume` `0x004be9b0`; its test links a validation unit holding
only that definition. The full retail extent is 158 bytes, ending
with `ret 12` at `0x004be9ab`, followed by two padding bytes. The candidate
also emits 158 bytes, with 108 matching positions; it is not exact.

The method returns zero when the audio-started bit is clear. Otherwise it
initializes the first 16 bytes of a PCM format, truncates sample bits to
16 bits, computes channels from the stereo argument, and calculates byte
rate and alignment with the retail integer wrapping and division behavior.
It calls the primary buffer's COM `SetFormat` slot at vtable offset `0x38`
and returns whether its signed HRESULT is nonnegative. The final four bytes
of the 20-byte format storage remain uninitialized; the review does not
claim values for them. No new dependency provider is needed.

`tests/test_primary_sound_format_behavior.py` checks the hash-pinned retail
extent and virtual call, then builds the complete candidate and native fixture
with VC6 SP3. **172,032 cases** compare complete interface/buffer state,
the first 16 initialized format bytes, callback state and return values.
They cover every 16-bit sample-size value in mono and stereo, varied rates,
HRESULT signs, audio flags, callback mutations and C++ exceptions. The
started/null-buffer path retains the observed read access violation at zero.
Independent assertions check disabled-audio behavior, PCM tag/channels and
result handling. These are finite tests against a scripted COM buffer;
real sound-device initialization and playback remain untested.

Retail mapping exists only in the private validation fixture. Production
build admission uses ordinary C++ and is explicitly marked reviewed-nonexact
in `config/game_build.json`.

```powershell
$env:VC6_ROOT = (Resolve-Path work/vc6sp3-disc).Path
$env:MCM2_EXE = (Resolve-Path work/game/mcm2.exe).Path
python -m unittest discover -s tests -p test_primary_sound_format_behavior.py -v
```

## Streamed audio loader thread

[PCAudio.cpp](../src/krusty2/PCAudio.cpp) (retail `PCAudio.cpp`) holds the
complete `SoundMemoryManager::LoaderThreadProc(void*)` body at `0x004bdc00`,
after `CompareSounds` `0x004bdbd0` as in retail; it is not exact. The test
links a validation unit holding only this definition. This method is the callback passed by the canonical manager's
`StartLoaderThread` to `_beginthreadex`; it is distinct from the notification
helper's refill thread. The class name remains provisional.

The hash-pinned retail function starts at `0x004bdc00`. Complete decoding reaches
`ret 4` at `0x004bdde0`, ending at `0x004bdde3`: **483 bytes**, followed by 13
alignment NOPs before the manager constructor at `0x004bddf0`. Every conditional
and unconditional branch stays within this body. Its six direct calls reach
the five game helpers below and `_endthreadex`; indirect calls use only the
three synchronization imports. There is no local EH registration or cleanup
funclet.

| Existing canonical dependency | Retail address |
|---|---:|
| `SoundMemoryManager::MakeRoomForSound` | `0x004be130` |
| `Sound::CreatePendingBuffer` | `0x004bd4b0` |
| `Sound::FillBufferFromFile` | `0x004bd0c0` |
| `Sound::Play` | `0x004bbcd0` |
| `SoundMemoryManager::RecordLoadedSound` | `0x004be0a0` |

All five definitions are present in `src/krusty2/PCAudio.cpp`. Remaining
dependencies are the existing `WaitForMultipleObjects`, `EnterCriticalSection`,
`LeaveCriticalSection` imports and the VC6 CRT `_endthreadex` provider. The
standalone object defines just this method, with no static initializer or new
game dependency.

### Forms tried

Not exact: 91/483 strict bytes, 120/155 aligned instructions, 478 bytes
compiled (re-measured 2026-12-07). Retail keeps `audio` in ebp (it reloads
the context parameter only after the success block, where ebp holds
`&sound->pendingBuffer`), the second
`&audio->queueLock` and then `loaded` in ebx, and `ready` and `bytes` in
one spilled slot. The candidate gives ebx to a cached
`EnterCriticalSection` pointer, `ready` and `bytes`, and spills the lock
address. 2026-11-29, all 91/483 unless noted:

- The locals at function or loop-body scope; `loaded` declared before
  the lock; a block around the ready test.
- The nested `if (flags & 4)` / `if (!ready)` shape of `QueueSoundLoad`
  `0x004bdfc0`, for either test or both.
- Static inline locked readers for the ready flag and the byte count.
- `bool ready = ... != 0` (89/483, 476 bytes, 28 differing instructions):
  `audio` stays in ebp and `loaded` takes ebx as in retail, but `ready`
  is a byte register where retail spills an int.
- `if (sound->bufferReady)` tested under the lock: 64/483.
- `for (;;)` for the drain loop: 95/491.
- 2026-12-19, `tools/mutation_search.py` (19 variants, every kind): two
  statement swaps in the queue loop raise the census score 0.761 to 0.796
  and aligned 120 to 126 with strict flat at 91; no retail operation
  anchors either order (`inert` and `mixed`), so neither is kept. The
  `tail` kind's goto form for the loop exit is flat.

Earlier: spelling the inner queue loop `while (1)` instead of `for (;;)`
keeps it top-tested like retail (155 instructions, as retail, in 478
bytes; `for (;;)` is rotated, 162 instructions and 491 bytes, though it
scores 95 strict bytes against 91). Retail also keeps
edi = &sound->bufferLock, and its frame is 0xc against the candidate's 8.
Tried without gain: a context macro instead of the `audio` local,
`loaded = 0` before the lock, function-scope ready/bytes/loaded, one
shared variable for ready and bytes, a CRITICAL_SECTION* local, inline
Lock/Unlock helpers, `loaded = 1` after Play (same strict score),
swapped bitfield stores, `if (!loaded) continue;`, if-wrapping instead
of `continue`, the ready test inline in the if.

Not taken (2026-12-07): the mutation sweep paired the last two, `bufferReady
= 1` before `loadQueued = 0` and `loaded = 1` after the Play test (census
score 0.761 -> 0.831, strict 83/483). Retail sets `loaded` before the test
(`mov ebx, 1` +0x152, ahead of `test al, 2` +0x157), as the source does;
the swapped stores alone give 90/483 and 123 aligned, and neither order
gives retail's sequence (it works on byte 0x1f5 first and stores 0x1f4
first).

2026-12-20 (census 0.761): `tools/decl_shift_scan.py` (k = 0..63 typedefs
prepended) gives 91 strict bytes at every k, so the import pointer cached in
ebx is no declaration-count tie-break; `tools/shift_score.py` 0.694; no merged
tail differs, so [CROSS_JUMP](compiler/CROSS_JUMP.md) has no row for it.
Stays.

### Functional build review

Authentic VC6 SP3 emits **478 bytes**, retaining 91 matching positions against
the full 483-byte retail extent. This remains explicitly reviewed-nonexact;
it is not a strict reconstruction or evidence of original TU ownership.
Both aggregate bodies retain their pre-extraction complete bytes and relocation
sites, types, targets and addends: 158 bytes for `SetPrimaryFormat`, 478 for the
loader. The private extraction report is
`work/game-build/audio-loader-extraction-proof.json`, reproducible with
`work/game-build/check_audio_loader_extraction.py` against `3fc0a9b8`.
The persistent native test also requires standalone and aggregate loader
objects to agree on those complete bytes and relocations.

The loader snapshots its two event handles, waits indefinitely, drains the
queue on result zero, and exits on result one or `WAIT_FAILED`. Other wait
results repeat the wait. Removal replaces the removed element with the last
queue element; it does not preserve order. A sound without the streamed flag
or with `bufferReady` already set is skipped. The buffer-byte count is captured
under the sound lock before the manager makes room, then reused when recording
the loaded sound.

A successful `CreatePendingBuffer` leads to `FillBufferFromFile`. Its result is
ignored: the loader clears bit 7 at `Sound+0x1f4`, sets the ready bit, moves both
pending buffer pointers into their active fields, and clears both pending
fields. It calls `Play` unless the stopped bit is set, ignores that result too,
then records the sound. These potentially surprising behaviors are retained.
There is no invented lock cleanup when a dependency throws; the locks held at
that boundary remain held.

`tests/test_audio_loader_thread_behavior.py` builds the actual standalone
candidate and a separate native fixture with VC6 SP3. **37,387 scenarios**
compare the full manager, five full sound objects, queue and loaded-list
backing storage, ordered dependency calls, callback-entry state, held-lock
state, return/exit observations, and exception/fault information. They cover:

- Every five-sound streamed/ready/create-failure mask combination, stopped
  states, negative and empty counts, duplicate entries, and repeated batches.
- Zero, one, signed-boundary and maximum unsigned buffer-byte values; cached
  handles and bytes under callback mutations; ignored fill/play results.
- Timeout, abandoned and unexpected wait results; immediate stop and wait
  failure; both nonreturning thread-exit observation and the emitted return
  tail if a diagnostic exit hook returns.
- Mutation and C++ propagation at every reachable callback boundary in the
  selected complete-drain traces; enqueue/removal during unlocked
  create/fill/play boundaries; precise null context, queue-data and entry
  access violations, including the lock left held by the queue-data fault.

Independent outcome assertions require a three-sound success path to create,
fill, transfer, play and record each sound once, and a failed-create path to
remove each sound without filling, playing or recording it. Additional checks
require balanced locks on normal termination and reuse of the captured byte
count.

The fixture maps retail code only for private validation. Python checks every
retail direct-call site/target and complete branch extent. Runtime checks the
original direct-call opcode/displacement before redirecting the six calls.
The production candidate object remains unchanged: validation redirects only
its synchronization import operands to private pointer cells and its single
CRT exit call. Shared CRT import cells are not replaced. The complete source
body and inline queue operations execute on both sides.

The five game helpers and synchronization APIs are scripted dependencies.
Nonreturning `_endthreadex` is observed with a private exception; real CRT
thread teardown is not exercised. Deterministic callback interleavings do not
establish Windows scheduling, races, the memory model, real DirectSound buffer
creation, or audible playback. This finite behavioral evidence supports the
explicit candidate admission, not end-to-end audio or game readiness.

```powershell
$env:VC6_ROOT = (Resolve-Path work/vc6sp3-disc).Path
$env:MCM2_EXE = (Resolve-Path work/game/mcm2.exe).Path
python -m unittest discover -s tests -p test_audio_loader_thread_behavior.py -v
```
