# QuarryStuntEvent.cpp

`src/krusty2/QuarryStuntEvent.cpp`, with the class in `BaseQuarryEvent.h`
(included through `QuarryEvent.h`). Names are provisional. The source's `//!`
tags link the entries under [Functions](#functions).

Evidence:
- **`__FILE__`:** the literal at `0x00572154`; its first xref is at
  `0x004de2cd`.
- **RTTI:** the `BaseQuarryEvent` vtable at `0x0055766c` points into the
  range for slots 0, 10, 12, 14, 23, 24, 27, 29, 30 and 34.
- **MemTag strings:** "entering/exiting BaseQuarryEvent::Create" confirm
  the class name.
- **`.CRT$XCU`:** its four kVec3 `$E` are entries `0x005663e4..0x005663f0`.

Extent: `0x004de2a0..0x004e1fa7`. Quantize.cpp ends at `0x004de29f` and
RaceSound's constructor starts at `0x004e1fb0`.

The vtable's other overrides are identical-code folds whose surviving
copies lie outside the range: slot 18 (`OnActivate`, the body KrustyUI's
and RaceSound's slot 18 share at `0x00499af0`), slot 28 (empty,
`0x00464e90`), slot 31 (`return 1`, `0x00467ae0`), slot 32 (empty,
`0x00464e80`), slot 33 (empty) and slot 35 (`return 1`). The unit defines
the six after the destructor and tags them `//! order`.

Exact: 27 calibration cases:
- The constructor, the destructor and its deleting wrapper.
- `Create` `0x004de3b0`.
- Slots 10, 12, 14, 23, 24, 27, 29, 30 and 34. Slots 14 and 34 are bodies that
  Wrecker's and Scene's vtables also use.
- The three memory-estimate helpers, the race memory estimate `0x004e0560`,
  the message toggle `0x004e0c30` and the clock reset `0x004e1f00`.
- The eight `$E`.

Source forms needed (the tagged ones are under [Functions](#functions)):
- The render target is read through direct casts; an inline accessor
  changes the destructor's registers.

The follow block is the same inline as BikeRace.h's `StartFollowing`
(three times in `0x0041eb20`). The unit keeps its own copy:
including BikeRace.h changes the tail duplication of the constructor
`0x004de2a0` (218 bytes against retail's 237).

FogOn's `Create` (`0x00486a10`, folded with ToolTip::Create) is defined
in Fog.cpp.

QuarryEvent.h now types BaseQuarryEvent's fields (size still 0xa4).
TrackOverlay.h, SceneManager.h, RaceView.h and TrackGame.h gained members.
SceneManager.h names CollisionCharacter +0x210 and CarProcedural
+0x38/+0x3c for the loader's collision links.

## Functions

In retail order.

### LoadEventObjects

The loader `0x004de590` (7952 bytes) is in the unit in retail order, a near
miss that QuarryStuntEvent.cpp tags `//! nonmatching`. It allocates and
calls the
canonical classes directly: BikeRace, KrustyBikeCamera (`SetupFlyby`,
FollowCamera's `SetSubject`), Fog/FogOff/FogOn, SkyCube, Terrain,
TerrainShadow, ProjectedShadow, ParticleManager, VisibilityQuadTree,
EcoSystem, SoultreeQuadTreeRenderer, the overlays and VisualCue. Its
TU-local views cover only members that other headers leave unnamed or
protected: the physics casters, the terrain's scale, the car's ground
provider, the racers' collision objects and the camera's follow block.
The memory estimate weighs each ecosystem texture PreloadEcosystem
preloaded (the EcoSystem.cpp counter `g_UnknownGlobal59af10`) at 0x2aaaa
bytes.

Strict 6140 of 7952 (5876 before 2026-12-07, 2044 before 2026-12-04);
2160 of retail's 2209 instructions align and the body is 7947 bytes
against 7952. These match:
- the call sequence;
- the allocation sizes and `__FILE__` lines (252..1251);
- the EH states, the error paths, the 0x650 frame and the spill homes;
- everything up to the car arm's inner loop at `+0x17d8`, apart from one
  register in the `needed` sum, and from that loop to `+0x1ad6`.

Source forms the bytes single out (2026-12-04):
- The free video memory reads `((PCRenderTarget*)renderContext)->` for
  every target field, as KrustyUI's exact garage builder `0x00498cf0`
  does. VC6 keeps that CSE in esi across PixelFormatBytesPerPixel and
  copies it to eax for the first read (`mov eax, esi`). A `target` local
  or an inline FrameBufferBytes helper gives `mov eax, [esi + 0x28]`
  (2 bytes short) and a different platform-test schedule.
- The race estimate is called inside the `needed` sum (no `raceBytes`
  local).
- The minimum margin is read in KBytes and scaled in the test
  (`margin < minimumKBytes * 1024`): retail's `shl ecx, 0xa` comes after
  the division.
- The sky test reads `eventScene->environment->cubeFile` twice instead of
  through a `cubeFile` local: retail tests the pointer explicitly after
  `add eax, 0x208`, where the local lets VC6 reuse the add's flags.
- The texture-context fields are chained terrain = sky = model, so the
  model record is stored first, as in retail.
- The key-framed arm of the animation loop declares the racer `iterator`
  at its top (after `character`) and sets it to 0 in the inner block
  (2026-12-07, 5876 -> 6140). An address-taken local declared in the arm
  makes VC6 reload the entry table through the address it keeps from the
  loop test at the top of each pass (retail's `mov eax, [eax]` before the
  arm test) and enter the rotated loop with a jmp; that also gives retail's
  spill homes and the character in esi, the racer in edi. The same lever
  as the race-info dialogs' block-scoped buffers ([DIALOGPROCS](DIALOGPROCS.md)).
  Declared in the inner block (as before) 5876; at the top of the loop
  body 5862; in the collision-object block 5895; with its `= 0` at the arm
  top 6093. The car arm's own iterator is inert (in the arm or at its top).
  That the reload is retail's is inferred from the bytes.

What is left is one expression shape and register allocation:
- one register in the `needed` sum (`add edx, eax` where retail has `add
  ecx, eax`); the order of its terms is inert;
- an expression shape, not a register choice: the car arm's inner `j` loop
  reads through a `SceneAnimation* entry` formed once (`add eax, ebx; test
  byte [eax], 8`, 4 bytes short of retail), where retail forms the entry
  address from the full path each time (`lea eax, [ecx + ebx]` +0x17ed,
  `mov cl, [ecx + ebx]; test cl, 8` +0x17f0). Full paths, as in
  Scene::SetDetailLevel `0x004eff30`, give retail's shape with its
  registers one step rotated, and disturb the car arm's racer loop (one
  store moves past a push) and the registers after the animation loop:
  6599 strict but 97 instruction diffs against 49, not adopted. A ternary argument gives 7080
  strict but loses the loop head (101 diffs); the strict gains are
  positional. An entry reference is the same as the pointer; a full-path
  test with the entry pointer (`&entries[j]` or `entries + j`) in the arms
  is the same as full paths, and so is `j` or the arm's iterator declared
  at the arm's top; a collider local gives 6052;
- from `+0x1ad6` (the overlays and shadow set-up) registers differ, and
  the two AddCaster calls load `projectedShadow` after their argument,
  where retail loads it before.

Inert in the animation loop: `for` against `while`, `i` reused from the
light loop, the racer declaration moved, the character or car declared
before the test, an inline key-framed helper.

2026-12-07 (none kept, 6140 and 49 instruction diffs
throughout): that day's leads (the entry table through the member path in
both arms, the jmp entry, the homes) were already in. Inert: the `needed`
sum with the three estimates parenthesised, split into `needed = ... +
EstimateRaceBytes(); needed += ...;`, the estimates or the constant first;
`terrainBytes`, `forced` or `needed` initialised at their declarations
(`textureBytes` initialised gives 1085, with `terrainBytes` 1155); the car
arm's entry pointer declared at the arm's top. A table local for the car
arm's inner loop gives 5760 (it drops the per-pass reloads).

Tried on 2026-12-07 (none kept), measured with the census's strict
instruction score as well (base 0.978, strict 6140, 2160 of 2208 aligned).
Retail's inner loop forms the entry address (`lea eax, [ecx + ebx]`) before
it loads the flags byte through the full path (`mov cl, [ecx + ebx]`), and
its loop test and latch load the scene into eax; ours loads it into ecx at
the loop entry only, and the latch already matches. Every form that gives
retail's body moves the scratch registers one step (entries in edx, the
arms in eax/ecx for retail's edx/eax) through the loop, the car arm's racer
loop and the blocks after the animation loop up to `+0x19f0`; from `+0x1ade`
both builds differ alike:
- full paths in the test and both arms: 0.956, strict 6599, aligned 2112;
- the entry pointer or a `SceneAnimation&` with a full-path test: the same;
- a typed local per arm (`CollisionCharacter* other`, `CarProcedural*
  other`) with a full-path test: 0.963, 6490, 2132;
- one `CollisionObject* owner` chosen in the arms and passed once: 0.936;
- the car's `SetIgnoreListMode(1)` before the `groundProvider` store, with
  the entry pointer or full paths: 0.977 and 0.955 (worse by a few bytes).

`tools/emu_cases/quarry_load_event_objects.py` replays it against retail:
0 of 1600 runs differ (2026-12-07, fpcw 0x27f and 0x7f).

Facts the loader establishes:
- The three 0x18-byte `TextureContext` records hold the
  terrain, model and sky texture settings: +0x14 is the halving level, set
  from total/available memory, the `DriverInfo\<driver>\VideoMemoryMB`
  registry value and the "MarginPercentage"/"MinMarginKBytes" settings.
- The model record goes to Scene `0x004ea7e0`/`0x004efb20`, the race
  `0x00417ed0`, slot 27 and the podium; the terrain record to `0x005059d0`;
  the sky record to SkyCube `0x004fb230`.
- The visibility quadtree `0x0052d460` returns its GameObject base at
  +0x874.

2026-12-20: a declaration-count scan (k = 0..63, scored with
`sweep_variants.score_target`) gives 5119 matching positions and 2075 aligned
at every k; `tools/shift_score.py` 0.972. Stays.

### EstimateRaceBytes

`0x004e0560`, the race memory estimate, exact: it sums into a local and
picks the bajaEnduroEvent constant with an if/else assignment; VC6 still
emits the branchless neg/sbb/and/add last. With the ternary inside the
return VC6 keeps LpGame in a register across the first loop and spills
a count (frame 0xc against retail's `push ecx`, 22 of 331).
QuarryStuntEvent.cpp tags it `//! codegen`.

### CreateOverlays

Slot 29, exact; QuarryStuntEvent.cpp tags it `//! codegen`. Retail loads
the target's height and width once each, and each load feeds two copies:
`height`/`width` for the cue's size, `screen` for its position and the
overlays. For the text queue's rectangle retail reads the height and loads
10 and 256 before the TextQueueOverlay allocation and computes the top
after it; the source's statement order gives that.

### PrepareGeometry

Slot 12 `0x004e14a0` (the "Atmosphere" debug page) reads its guard
through `TrackGame* game = LpGame;` (`game->testKey &&
game->debugOverlay`) and keeps `LpGame->` everywhere else; the source
tags it `//! codegen`. With the global in the guard, VC6 keeps the overlay
from the null test in ecx for NewPage and puts the page in edx. In retail
the overlay value dies at the test, the page takes ecx and NewPage reloads
the overlay (166 of 1756 before). The body is 1760 bytes: the 11-entry
jump table ends at `0x004e1b80`, where the first kVec3 `$E` starts, so the
1756-byte extent used elsewhere drops its last entry. The forms that left
it unchanged (comparison order, page and overlay locals, inline NewPage
and accessor spellings, early returns, the `Game*` cast, dead locals) are
in this file's Git history.

### The vector constants

The kVec3 statics are defined between slot 12 and slot 24, where their
`$E` code sits (`0x004e1b80..0x004e1cbb`), and tagged `//! codegen`.
Defining them at the top changes the constructor.

## Race event clock and message providers

Race restarts, the loading dialog and sound-option controls now call the
existing `BaseQuarryEvent` implementations. This retires two unresolved method
names, with six unchanged direct call instructions.

| Method | Complete retail body | Callers |
|---|---|---|
| ResetClock | `0x004e1f00`, 9 bytes | BikeRace::RestartRace and LoadingDlg::HandleEvent, two calls each |
| ShowOnOffMessage | `0x004e0c30`, 175 bytes | RaceSound::OnControlPress, two calls |

Both providers are complete strict matches with resolved relocations. ResetClock
writes zero DWORDs only at receiver `+0x70` and `+0x74`. ShowOnOffMessage loads
the string identifier and on/off text, creates a temporary message, and passes
it to the text queue at `+0x6c`. The original calling convention, receiver
address, arguments and cleanup remain unchanged.

### Receiver evidence and declaration scope

`TrackGameViewOwner` remains a provisional view spanning several race modes.
The connection uses the verified common prefix; it does not claim that every
possible owner has one recovered original class. Its message queue and clock
fields agree with BaseQuarryEvent at `+0x6c/+0x70/+0x74`.

EventManager's mode-zero construction stores the result of
`BaseQuarryEvent::Create` into `quarryEvent`; mode two stores NationalRace into
`nationalEvent`. Hash-pinned RTTI independently identifies BaseQuarryEvent's
GameObject base and NationalRace's BaseQuarryEvent base at offset zero with no
virtual-base displacement. FindRaceMode returns the selected stored owner
pointer directly. The tag and other provisional views are not reclassified.
Full retail caller bytes, decoded direct destinations and field-layout checks
establish these invocations independently of the tiny clock body's address.

The complete BaseQuarryEvent declaration and progress-callback typedef move
verbatim into `BaseQuarryEvent.h`. `QuarryEvent.h` includes that header at the
original declaration location. This lets callers use the actual provider
without importing the unrelated provisional VisualCue definition, which
conflicts with the canonical VisualCue used by the BikeRace sample aggregate.
No class fields, virtual slots, inheritance or provider bodies change.

The two unused method declarations in TrackGameViewOwner remain with that
provisional view. Removing them changed the order of independent MOV/XOR
instructions in the existing CreateRacers partial. Keeping the view intact and
connecting only the actual call sites preserves the entire emission. No old
method symbol is emitted by the affected caller or sample objects; no aliases,
forwarding bodies or link substitutions supply those names.

### Validation

Private same-path baseline/current builds from `146bd261` cover all three
callers, the provider, EventManager, TrackGame and all three affected sample
aggregates. All 1,773 nondebug sections and 12,442 relocation destinations are
preserved under exactly the two documented method renames, including bytes,
flags and sizes.
There are no data or filename exceptions. Evidence is in
`work/game-build/race-event28/{objects,renames}.json`.

`tests/test_race_connections.py` checks **397 strict bodies**, **25 full
partial COFF fingerprints**, six independently decoded retail call boundaries,
the known RTTI bases and eleven overlapping field offsets. Partial fingerprints
preserve whole function emissions and relocation identities; they do not claim
complete retail matching or promote unresolved sample bindings to strict proof.
Only recognized physical source-path suffixes are normalized in portable test
fingerprints; the separate whole-object comparison needs no normalization.

The native test executes the unchanged source ResetClock body after requiring
both original and extracted emissions to match all nine retail bytes. **256
full-storage cases** check both writes, repeated calls, and every surrounding
byte of a guarded provisional owner. It does not script or replace the provider.
Message-display integration is not exercised by this clock fixture.

The isolated real link in `build-fidfd7u5` compiles **216/216 translation units**
and changes unresolved names **377 → 375**, with exactly those two removals and
no additions. At this slice the game was still unlinked (it has linked and raced since; see [BUILDING](BUILDING.md#building-the-game-from-c)); loading-screen completion, menus and
racing still require integrated runtime verification.

```powershell
$env:PYTHONPATH = '.'
$env:VC6_ROOT = (Resolve-Path work/vc6sp3-disc).Path
$env:MCM2_EXE = (Resolve-Path work/game/mcm2.exe).Path
python -m unittest discover -s tests -p test_race_connections.py -v
python tools/build_game.py -j6
```
