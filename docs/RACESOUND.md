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
own ([ORIGINAL_UNITS](ORIGINAL_UNITS.md#header-arrangement)).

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

[RACE_SOUND_REFILL.md](RACE_SOUND_REFILL.md) has the forms tried and
[the functional review](RACE_SOUND_REFILL.md#functional-build-review): the
preservation evidence, independent buffer oracles, scripted COM/random
boundaries and the excluded unwritten-cursor paths.
