# racesnd.cpp

`src/krusty2/racesnd.cpp` (class declaration in `RaceSound.h`). Evidence: the `__FILE__`
literal `D:\aardvark\VC\krusty2\racesnd.cpp` (`0x005726b8`; DebugMalloc line
77, deletes at lines 128–156 and 177, `new` at 1630/1678, DebugMalloc 1652)
and RTTI `RaceSound : GameObject` (vtable `0x00557710`, 27 slots, COL
`0x0055eb78`, overriding slots 0, 10, 18 and 23). Slot 18, `OnActivate`, is
one body with KrustyUI's and BaseQuarryEvent's (`0x00499af0`, an
identical-code fold), so it has no place of its own in the file; racesnd.cpp
defines it first and tags it `//! order`. bikerace.cpp allocates 0x12b0 bytes for it
(`0x004195e4`) and passes 1 to the constructor. The file's code runs from
`0x004e1fb0` (constructor) to the qsort callback `0x004e5880`; the code before
it belongs to BaseQuarryEvent (vtable `0x0055766c`) and RaceStatus.cpp
follows. Names are provisional. The source's `//!` tags link the entries
under [Functions](#functions).

The object plays the race audio. Eleven 0x54-byte channels (+0x98), one per
racer, each own a 44100-byte buffer; every frame they are sorted by ground
distance from the camera (`0x004e4460`, clamped at 500) and the nearest four
get the four engine voices (+0x43c, in-use flags +0x44c). Engine samples
come in eight sets of three engines by ten samples (data +0x840.., byte
counts +0xc00.., loaded counts +0x1128..), streamed into the channel's
Sound in two halves (`0x004e4a30` starts, `0x004e4d10` refills). Other
sounds: idle effects (+0x11b8, +0x11d0), position/lap cues (+0x11ec..
+0x1204), the crash sound (`0x004e57d0`) and keyboard toggles in slot 23
(Ctrl+S sound, Ctrl+C music volume, Ctrl+V the EAX 1.0 environment). The
listener is the race's `KrustyBikeCamera` (its eye position and axes, the
followed bike's velocity and the followed racer).

Exact (26 calibration cases): constructor, destructor and deleting
wrapper, the loader `0x004e23f0`, the channel reset `0x004e3430`, slots
10 and 23, the per-racer update `0x004e39b0`, `0x004e42e0`, `0x004e43a0`,
`0x004e4460`, `0x004e4a30`, the Audio.res loaders `0x004e5500` and
`0x004e5660`, the play helper `0x004e5780`, `0x004e57d0`, `0x004e5860`,
the qsort callback `0x004e5880` and the eight vector initializers
`0x004e48f0..0x004e4a2b`, which follow slot 23 (`OnControlPress`) in the
code, before `StartStream`. Changing PCSoundInterface's listener setters
(`0x004bec00/50/90`) to take `Vector3` by value keeps PCAudio.cpp exact
and matches these callers.

The loader (thiscall, `ret 0x10`, called only from bikerace.cpp
`0x00419628`) creates the stream and four SoundGroups (`new` lines 0xcb
and 0xd5-0xd8). It reads `audio_16.ini` or `audio_08.ini` (16-bit when
TrackGame+0xfc0 is set, which also sets +0x1298 to 2) and, for each
engine section `125`/`250`/`400`, the `Total*` counts, the `*_%d` sample
names and the `*MaxSpeed` limits (20/55/100 by default). It loads the
crowd sounds only in network games (+0x291c).

Field names come from the loader's literals: the sample tables are named
after their audio_*.ini keys (`idle_%d` .. `Rev_%d`, the `Total*` counts,
the `*MaxSpeed` limits) and the Sound members after the file each one
loads (`+0x83c` is `LandHard01.wav`, played when a racer that was airborne
last frame lands, so it is `landHardSound`, not an engine). Channel fields
follow their use in `0x004e39b0`/`0x004e4d10` (voice index, engine, sample
kind 1..6, byte count and offset, half being filled, next kind, distance).
`racerWreckSound`/`racerFallSound` (+0x1238/+0x1264, one per racer) hold
the index `PlayWreckSound` `0x004e42e0` / `PlayFallSound` `0x004e43a0`
returned (a random free sound of six, played at the racer); a new sound is
picked only when that one has stopped.
`crashHandled` (+0x120c) is set once the one-shot sounds of a racer's crash
(racer +0x444) have been started and cleared when the crash ends; `ohClock`,
`applauseClock` and `stuntApplauseClock` (+0x12a4..+0x12ac) count the
seconds since `oh_01.wav`, applause01/02 and the applause `0x004e57d0` plays,
each compared against 30 or 15 seconds. `PlayScoreSounds` `0x004e57d0` and `PlayItSound`
`0x004e5860` are named after the sounds they play.

## Functions

In retail order.

### Disable and Enable

Overrides that only call GameObject's. Retail's RaceSound vtable holds
`0x00499ad0` (`jmp GameObject::Disable`, `0x004690a0`) in slot 4 and
`0x00499ac0` (`jmp GameObject::Enable`, `0x004690b0`) in slot 5, where the
base table holds GameObject's own functions. That the source had the overrides
is strong inference from those vtable words. Camera, six other cameras and
KrustyUI share the Disable stub and KrustyUI the Enable one: identical-code
folding kept one copy, in krustyui.cpp's code, so their place in this file is
not known. They were held until W4 U6 (2026-12-14), because RaceSound.h's two
declarations move `BikeRace::CreateRacers`'s declaration-count window on their
own ([UNITS](UNITS.md#header-arrangement)).

### UpdateRacerSounds

`0x004e39b0`, exact, with two source forms worth knowing. Both "state 6"
resets (the rev started in the air and on the ground) are written
`if (sampleKind != 6) ... else ...` with identical arms, which reproduces
retail's dead `cmp ecx, 6`: retail compares the old state with 6 and then
restarts the sample either way. racesnd.cpp tags the function
`//! retail-quirk`. The wreck and fall cues use
`if (!index) f(); else if (!playing) f();`.

### RefillStream

`0x004e4d10`, the complete half-buffer refill, is in the unit in retail
order (after `StartStream`), tagged `//! nonmatching`: 806 of 2032 bytes in
place, every block but two matches. Its unchanged 2,038-byte candidate is
independently reviewed against the complete 2,032-byte retail body using
actual strict Sound helpers and 4,782 bounded native scenarios; behaviour
agrees with retail in the native and the emulated differential tests
(`race_sound_refill_stream`). The two blocks:
1. First half, next-sample path: retail reloads the remainder from its
   stack slot for the final `sampleOffset = rest`, so that store is
   cross-jumped with the other two arms; VC6 here keeps it in eax.
2. Second half, looping path: retail keeps half in ebp and the remainder in
   edx; VC6 here spills a temporary and computes the remainder in ebp.

[RACESOUND.md](#racesound-stream-refill) has the forms tried and
[the functional review](#functional-build-review): the
preservation evidence, independent buffer oracles, scripted COM/random
boundaries and the excluded unwritten-cursor paths.

2026-12-20 (census 0.940, shift-normalised 0.939): the 2026-12-19 cross-jump
record ([forms tried](#forms-tried)) stands. The un-merged
`sampleOffset = rest` store is a register choice, so there is no survivor to
pick. The function has no loop, so PlaceNear's lever does not apply. It
stays.

## RaceSound stream refill

`RaceSound::RefillStream` (`0x004e4d10`) is defined in its original unit,
`src/krusty2/racesnd.cpp`, between `StartStream` and `ReadSample` as in
retail. It fills the engine stream's previously played half from the current
sample, looping that sample or choosing the next idle, power-band or sputter
sample. Ownership is confirmed by layout: the function lies between
`racesnd.cpp` `__FILE__` references (`StartStream` at `0x004e4a30` and
`ReadSample` at `0x004e5500` are in the same retail span).

The body is not exact. Its complete VC6 `/O2 /GR /GX /MT` function is
**2,038 bytes**, with **806 matching positions** against the complete
**2,032-byte** retail function. No additional compiler flag is required.

### Identity, extent and dependencies

The complete decoded body ends at `0x004e54ff`; it also returns at
`0x004e50c3`. The next function starts at `0x004e5500`. All branch targets remain
inside the function. There are eleven direct calls, no indirect calls, no local
EH registration and no floating-point instructions. The full extent includes
both half-buffer paths and all three random-selection arms in each path.

The primary RaceSound table is `0x00557710`, with COL `0x0055eb78`, object
offset zero and the literal RTTI name `.?AVRaceSound@@`. Its slot 10 is the
632-byte `Tick` at `0x004e3730`. That strict function calls the strict
2,348-byte `UpdateRacerSounds` (`0x004e39b0`) at call site `0x004e3808`;
the latter calls this refill
operation at `0x004e4013`. The operation name is inferred from its behavior and
caller. The literal `racesnd.cpp` source context is documented above.

| Dependency | Retail address | Complete size | Evidence |
| --- | --- | --- | --- |
| `Sound::GetBufferPosition` | `0x004bcd40` | 57 | Strict canonical PCAudio source |
| `Sound::LockBuffer` | `0x004bd020` | 85 | Strict canonical PCAudio source |
| `Sound::UnlockBuffer` | `0x004bd080` | 56 | Strict canonical PCAudio source |
| `rand` | `0x00534c1b` | CRT boundary | Existing CRT import; scripted in the native comparison |

The candidate imports only these four names. There is one position query, two
lock sites, two unlock sites and six `rand` sites. Copies are inline machine
instructions generated from the unchanged `memcpy` expressions; the fixture
does not replace the copies.

The channel pointer is at RaceSound `+0x434`, and the sample width is at
`+0x1298`. A channel is `0x54` bytes. Its current sample pointer, byte count and
consumed offset determine whether a half can be copied directly or must wrap.
The source preserves the retail asymmetry: both paths upload
`22050 * bytesPerSample`, but the first-half path passes only
`11025 * bytesPerSample` as the first region's unlock length. The second-half
path passes the full upload length. Return values from position, lock and unlock
are ignored by the caller, as in retail.

### Preservation

Merging the body into the unit left every calibrated racesnd.cpp function
strict (all 26, including the 4,153-byte `Create`) and the refill's complete
body and relocations unchanged (the race-event fingerprint is the same as the
former near-miss aggregate's). The unit object has **107 nondebug sections and
580 relocations**.

The retained regression pins that complete unit object. For portability, its
fingerprint replaces only the checkout prefix of the recognized
`src/krusty2/racesnd.cpp` filename literal; it does not normalize code or
other payload. All 26 calibration functions are checked strict in it. A compile
through `tools.build_game.compile_source`, using the game profile and include
inventory, must produce the same nondebug sections.

### Forms tried

2026-11-29: a `rest` local in the second half's looping path (as the
other three wrap paths have) gives 802/2046. Writing `half - avail` in
place of `rest` in the first half's looping path gives 230/2036, alone
or with that change in the second half (237/2044).

2026-12-19, by the [cross-jump rule](compiler/CROSS_JUMP.md#the-rule):
block 1 is not a choice of surviving copy. Retail's first half has one
`half <= avail` block for both sample kinds (both `jle` to it) and its
`sampleOffset += half` store is the home that the two wrapping paths'
`sampleOffset = rest` stores jump into (`mov eax, channel; mov ecx, [rest];
jmp`). Both wrapping copies exist in VC6's code too; only the
next-sample path's register choice differs (rest kept in eax after the
second copy's count load, channel in edi), so its store is not identical
and is not merged. In that path: `half - avail` for the count or the store
799/2038; for both 1231 of 2032 bytes (a 0x1c frame, not retail's); the
store before the last copy 809/2038 (statement order with no evidence);
a `default: break;` 806.

### Functional build review

`tests/test_race_sound_refill.py` extracts the definition from the unit
(`tools/unit_source.py`: the unit's includes plus that one definition) into a
private validation unit, requires its function and relocations to equal the
unit object's, and executes it against the hash-pinned retail function. The
fixture is `tests/fixtures/race_sound_refill_compare.cpp`. The three Sound
methods are extracted verbatim from canonical source into a temporary validation
translation unit; each complete body is strict against retail and identical to
its canonical object's body and relocations. Both executions call those actual
methods. Their DirectSound virtual calls are scripted at slots 4, 11 and 19.
`GetBufferPosition` also follows the actual `LpGame->soundInterface` chain.

The test checks all eleven original retail call sites and all six candidate
`rand` relocations before the private runtime redirects. Only those dependency
operands change. The complete refill logic, inline copies and state writes run
intact. No retail mapping or dependency replacement is part of the game source.

The retained test passes **58 strict checks and 4,782 native scenarios**:

- 3,780 combinations of sample widths 1/2, both halves and unsupported half
  values, six next-sample kinds, seven availability cases, and each of the
  `5512`, `11025` and `16537` cursor thresholds times the sample width, including
  the byte immediately below and above each threshold.
- 224 COM-result and buffer-alias combinations, including failure results with
  defined output values and safe bounded overlaps.
- 288 callback-mutation scenarios and 32 scripted boundary exceptions. Changes
  include channel replacement, sample width, sample kind, offset, engine/count,
  Sound/buffer identity and sample pointers. A requested boundary that is not
  reached makes no mutation or exception; these counts are scenarios, not a
  claim that every requested action occurred.
- 48 invalid-pointer scenarios, six zero-count signed-division faults, and 72
  progressive access faults at source, working-buffer or upload-buffer page
  boundaries. The latter vary valid prefixes from zero through 127 bytes.
- 256 further deterministic combinations with varied initial bytes, random
  results, engine/count selections, statuses and aliases.
- Four independently calculated ordinary/wrap byte oracles and 72 independently
  calculated random-selection oracles. These assert no exception, exact sample
  pointer/count/offset/kind transitions, buffer contents, lock state and the
  differing unlock lengths. The selection oracles also exercise ignored COM
  failures.

Every run compares all bytes of the prepared RaceSound, channel, Sound, audio,
game-prefix, source, working and upload storage, including guards. Every scripted
boundary records arguments, receiver identity, the full prepared world and
lock accounting. Fault comparisons retain the access kind/address and partial
memory changes. Divide-by-zero and progressive-copy faults must retain the
scripted acquired lock, with no invented cleanup. The method has no local
cleanup to run when a boundary exception propagates.

The reference image SHA-256 is
`31fde4cc686a5ee89ef9095b90235325b195596867ecacefe511263e1509b874`.

Before the game linked, the isolated actual source build
`work/game-build/build-puygm1gk` compiled all 241 translation units and reduced
unresolved symbols from 278 to 277. Only `RaceSound::RefillStream` was removed;
no new unresolved names appeared. The 240 prior production objects preserved all
10,603 nondebug sections and 45,556 relocations under the four separately
reviewed motion-name connections. This addition closed the refill provider.

#### Limits

This is a finite comparison of compiled behavior over prepared raw storage;
constructors, object lifetime, real DirectSound playback and scheduling are not
exercised. `rand` results and COM behavior are scripted, including failure cases
whose output values remain defined. The lock accounting describes that script,
not all behavior of an actual device on error.

Initial inactive audio or a null DirectSound buffer can make the actual position
helper return without writing the cursor. The caller then reads uninitialized
stack storage. Those unwritten-output paths are excluded from deterministic
behavior claims; production locals are not initialized to conceal this fact.
Changing the buffer to null after a successful cursor callback is covered.

Sample widths are bounded to 1 and 2, arrays/counts and copies are prepared to
fit the fixture except for the intentional faults, and observed overlap behavior
does not establish a portable C++ `memcpy` overlap contract. The fixture starts
with masked floating-point exceptions and compares post-call control/status;
there is no floating-point arithmetic in the decoded refill. Full register
contexts, arbitrary memory, resumable exceptions, universal behavior and a
running source-built game are not claimed.

```powershell
$env:PYTHONPATH = '.'
$env:VC6_ROOT = (Resolve-Path work/vc6sp3-disc).Path
$env:MCM2_EXE = (Resolve-Path work/game/mcm2.exe).Path
python -m unittest discover -s tests -p test_race_sound_refill.py -v
```
