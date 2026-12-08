# bikerace.cpp

`src/krusty2/BikeRaceCore.h` (the class), `BikeRace.h` (what the race shares
with the racers, the race events and the replay records), `BikeRaceNode.h`
(the gates) and `bikerace.cpp`. Names are provisional. The source's `//!`
tags link the entries under [Functions](#functions).

Evidence:
- **`__FILE__`:** the bikerace.cpp literal at `0x00567c74`, xrefs
  `0x0041807d..0x004233ab`. The bikerace.h literal at `0x00567de0` is used
  at `0x0041cfd8`, by the inline node-list free in the destructor
  (`FreeGateList`, defined in BikeRace.h).
- **RTTI:** `BikeRace : GraphicsTest : GameObject` (vtable `0x00550d24`).
  Only the constructor `0x00417c30` and destructor `0x0041cf30` write it.
- **The race the events hold:** EventManager::FindRaceView `0x0045d2f0`,
  TrackGame's view owners (+0x34), RaceSound, RaceStatus, TrackOverlay and
  KrustyBikeCamera (+0x3b8) take `BikeRace*` itself. RaceView.h's former
  `EventBikeRaceView` view had the same members at the same offsets.

Extent: `0x00417b00..0x004238bb` (strong inference). The plate-number
painter at `0x00417500..0x00417aff` may also belong here and is
unresolved. Its constructor `0x00417500` (loads BikeNumbers128.tga through
`0x0050a590`, digit widths 19 except 13 for "1"), destructor `0x00417570`,
digit blit `0x00417580` and plate renderer `0x00417670` (to `0x00417af2`) are
strict exact in the provisional unit `src/krusty2/BikeNumberPainter.cpp`
(class name ours, tier 3). The renderer takes a `D3DIMSoultreeObject`: it
clears each material texture named "PROCEDURAL" with a colour-fill Blt,
paints the number centred on x 28 (subtracting the hundreds and tens from
the `number` parameter itself as they are drawn), rebuilds the texture
(slot 15, then `ManagedTexture` `0x00510670` or slot 9), and, when the
digits counted over every plate are fewer than four, rescales the texture
coordinates of the vertices with z >= -0.5 of every surface using that
material (scale 1/0.75/0.65, offsets by digit count). From `0x004238c0` the code is GR_BitString's; BlockAllocator.cpp
starts at `0x00423f70`. The four kVec3 `$E` pairs sit mid-file at
`0x0041cdf0..0x0041cf2b`.

Exact: 42 functions:
- The constructor, the destructor and its deleting wrapper.
- Slots 10, 14, 16, 20, 22, 23 and 24.
- Network, replay, restart, ghost, racer and debug-draw helpers.
- The recorder worker `0x00421d50`, its callback `0x004230e0` and two sort
  helpers.
- KrustyVCR's implicit destructor and its deleting wrapper.
- The eight `$E`.

Not exact: Create, CreateRacers, NextCameraTarget and
WriteRelativePositions, each tagged `//! nonmatching`. They and AimCamera
each have an emu_diff case that runs them against retail (600 runs with 0
mismatches).

Facts the two loaders establish:
- Racers are KrustyBike (constructor `0x0048fa60`, 0x1638 bytes, the
  GameObject virtual base at +0x160c), set up by `0x0048fc80` (25
  arguments; its 12th is a char AI index). KrustyBike slot 45 takes no
  argument and slot 50 three (`ret 0`, `ret 0xc`).
- KrustyVCR `0x0049c070` takes a char second argument and a name (the
  player name, `TrackGameMode+0`) fourth; `0x0049c1e0` reads a record back.
- The track file name comes from `strrchr(path, '.')` (`0x00534a60`).
- `0x00515ed0` is Track's loader (start and finish probes); `new Track`
  inlines a constructor that clears +0.
- A replay played while KrustyUI's `playingDemo` (+0x4a8) is set gets a
  DemoDlg (vtable `0x00550e18`, 0x7f58 bytes, bikerace.cpp line 0x2fb),
  constructed inline as `UIDialog(1, "credits.dtm")` then the vtable write
  at `0x00419329`; otherwise a VCRDlg (line 0x2ff). `Create` uses the
  canonical DemoDlg from DemoDlg.h.

## Functions

In retail order.

### Key codes

bikerace.cpp defines the thirteen DirectInput key codes it tests itself
(DINPUT.H's values; DIKeyCodes.h has them too). Including DIKeyCodes.h
instead changes the object. An earlier trial moved the unit's RTTI COMDAT
order. In W5 S5's second round the include was tried at the end of the
include block and in the third group after DemoDlg.h. Both times the only
difference was CreateRacers' `xor edi, edi` / `mov ebx, 1` at +538, swapped
out of retail's order (objproof CHANGED; the window under
[CreateRacers](#createracers)). The header adds 115 macros and no
declarations. The source tags the defines `//! codegen`.

### Create

`0x00417ed0`, the setup (6768 bytes: 6745 of code, 3 of padding and the
5-entry jump table at `0x0041992c`; ret 0x24; QuarryStuntEvent.cpp's loader
calls it after the constructor): 6758 of 6768 positions (6746 against the
6756 recorded before the extent was corrected). All 166 calls are in retail
order, with EH states 0..0x10 (`new` lines 0x193..0x367) and the 0x4e8-byte
frame with the buffers at retail's offsets; every instruction is retail's.
bikerace.cpp tags it `//! nonmatching`, and the `VectorLength` helper
`//! codegen`.

- **The vector length.** Retail squares x, y and z in that order, stores
  z*z to a stack temporary (`angle`'s dead `[esp+0x34]`, then
  `[esp+0x30]`) and adds it to x*x + y*y (`fstp [t]; faddp; fadd [t]` at
  `0x004188d8` and `0x00418a1c`). The only other copies in the binary are
  EventManager `0x0045d480`'s two squared lengths at `0x0045dc05` and
  `0x0045dc99` (exact with this helper and x*x held in a double, see
  EVENTMANAGER.md). `VectorLength` names the three squares and the x + y
  partial sum (`float xy = xx + yy; float lengthSquared = xy + zz;`). With
  the squares as x87 register locals and the sum in one expression, VC6
  reassociates it, `(y*y + z*z) + x*x` (`fadd st(1); faddp st(2)`) or an
  fxch form; the named partial sum fixes `(x*x + y*y) + z*z`, and VC6 then
  spills z*z as retail does. The 12 bytes this adds were the shift behind
  almost all of the earlier 2800 score. The same codegen comes from a
  double `xx` with a `(float)(xx + yy)` cast. A `(float)((double)xx + yy)`
  cast adds an fxch. Forms that keep z*z on the stack: named squares in any
  subset, declared before or assigned after, with any of the 12 sum orders;
  `+=` accumulation into one variable; `float[3]` or Vector3 squares (VC6
  scalar-replaces both); square, sum and component helpers by value or
  reference; `register`; a by-value Vector3 parameter; /Op (which breaks the
  rest of the unit). `volatile float zz` stores z*z but computes it first.
- **The shared `length` local.** The helper's three extra locals moved
  CreateRacers from 13400 to 13394 (its declaration-count window, below).
  One girl-block `float length` assigned at both sites (the per-site form
  with two locals stays at 13394) puts it back. With 0..12 typedefs
  prepended, the helper alone is in the window at 1, 5, 6 and 10..12
  (HEAD at 0, 4, 8 and 9).
- **The sound's upcast.** The `(GameObject*)` cast in the
  `AppendChild((GameObject*)raceSound, -1)` call stays: VC6 schedules
  CreateRacers differently when an odd number of the casts above it are
  dropped.
- **Left.** The girlOffset.z copy store (`mov [esp+0x58], eax` at +0x98d,
  `0x0041885d`) is scheduled after the box offset's `fadd [1.2f]`; retail
  has it between the `fld` and the `fadd`. Box offset spellings (operand
  order, member-wise, from named scalars, girlOffset plus or minus a
  constant vector), statement orders around `atan2`, the 720 declaration
  orders of the girl block's vectors and 0..12 prepended typedefs leave it
  in place or are worse.

### CreateRacers

`0x00419970`, the racer loader (13428 bytes; ret 0x14; frame 0xab0): 13400
of 13428 bytes; linked 1.0. bikerace.cpp tags it `//! nonmatching`, and the
helpers `GridPlayer`, `EventAi` and `UiBike`/`UiManufacturer`/`UiRider`
`//! codegen`. The body is decoded completely: pro circuit, network,
offline, ghost and AI racers, collision pairing, and the 10 EH states. The
facts that put every buffer and scalar at retail's offset:
- The 0x40-byte own texture names and `ranking` are function-scope.
- The `used` memset (`rep stosd` at `0x0041a456`) sits inside the
  multiplayer block.
- `RandomSkill` takes `const float&` base and range and writes through a
  `float&`. Retail reads them from memory after the `rand()` calls, and
  spills the random offset into the skill's own slot.
- The pro circuit block caches `g_TrackGame` in a local and takes each
  computer racer as `&circuit->racers[n]`.
- The network loops, the grid entries and the event AI records and front
  end tables (`GridPlayer`, `EventAi`, `UiBike`, `UiManufacturer`,
  `UiRider`) read through `g_TrackGame` at each use; for an event AI record
  retail keeps only the byte offset n * 0x50 live. With cached locals, VC6
  merges the failure tails differently.
- The offline player branch comes first in the source: its `new` carries
  line 0x4ea against the network block's 0x53b. The network player's body
  sits inside its search loop before a `break`.
- The replay player and replay AI blocks share one function-scope
  `recordedBike` / `recordedRider` pair. Each network player loop declares
  its own `for (int k`. The network block's `i` is function-scope and is
  reused by the network AI loop.

What remains:
- one prologue store slot (`+0x3d`);
- register choices at `0x00419b0d` and `0x00419b39`;
- a load/store order at `0x00419bf0`;
- the SIB order of one curve copy (`0x0041b124`);
- the own texture pair swapped in the frame (retail has `ownRiderTexture`
  at 0x400 and `ownBikeTexture` at 0x440). The two buffers have five uses
  each and VC6 breaks the tie the other way. Declaration order (16
  combinations), names and array forms do not move it.

`xor edi, edi` / `mov ebx, 1` at +538 depend on the unit's declaration
count, a TU-wide effect that header edits move. The forward declarations
KrustyBikeCore.h gained for `KrustyBike::Load`'s game types put them in the
swapped window (13394); moving `EventAiRacerRecord` into EventManager.h
and retiring the podium views moved them back (13400); typing the scene
model nodes in SceneManager.h swapped them again (13394); replacing the
Scene views with CollisionCharacter, CarProcedural and SoultreePhysicsObject
moved them back (13400); retiring BikeRace.h's own scene views swapped
them again (13394; BIKE_RACE_STATE_CONNECTIONS.md); replacing the
Krusty3DObjects camera views with `Camera` moved them back (13400);
retiring `SoultreeLoadDesc` swapped them again (13394); typing
Scene::Load's particle and texture managers moved them back (13400);
typing BikeRace's particle manager swapped them again (13394); retiring
Bike.h's wrecker rider views and the `UnknownWreckerCharacter` alias moved
them back (13400); replacing the constraint unit's `ConVec3` with `Vec3`
swapped them again (13394); retiring the Krusty3DObjects and TrackOverlay
race views moved them back (13400); merging the duplicate EcoSystem,
CollisionObject, QuadTree and soultree declarations swapped them again (13394);
typing TrackGameViewOwner's event scene as `Scene` moved them back (13400);
replacing five camera views with `Camera` swapped them again (13394);
retiring BikeRace.h's racer view for `KrustyBike` moved them back (13400);
retiring the race camera views for `KrustyBikeCamera` swapped them again
(13394); a later change moved them back (13400); Create's named
vector-length squares swapped them again (13394) and its shared `length`
local moved them back (13400).

### Tick

Slot 10 `0x0041d2b0`, exact: the message buffer is `char[0x100]` (only 0x80
is passed), and `Vector3 position` is declared at the top of the block after
the network-start branch; otherwise VC6 packs the stack differently. Its
prologue schedules a global load between the fs:[0] load and `push -1`;
`mcm2tool/resolved_match.py` recognises that shape.

### AimCamera

`0x0041eb20`, the camera target: exact, 1710 of 1710 bytes (calibration
case). The view's inline `TargetShadowCaster` stores `shadowCaster` before
`isSettled`. With the other order, the scene-object branch's scratch
registers were one rotation step off (1699/1710). VC6 emits the 0x274 store
ahead of the 0x38c one for both orders, so the arm that calls the inline
matched either way; the difference showed only in the next arm, whose
temporaries start one rotation step later when the argument's store is the
inline's first statement.

### NextCameraTarget

`0x0041f1d0`: 313 of 881 bytes (887-byte candidate; linked 0.829).
bikerace.cpp tags it `//! nonmatching`, and its `RacerAtIndex` helper
`//! codegen`. The three branches and the shared tail call of `AimCamera`
with the caster flag are retail's (the flag lives in the dead
third-argument slot). Retail keeps 0 in edx from the first instruction
(`xor edx, edx` +0xa, then `cmp [mem], edx`, re-zeroed after calls); the
candidate tests with `test reg, reg` until the first call. Retail has three
copies of the `AimCamera(caster)` call. The objects scan's found path calls
it and returns (230 -> 266), and the racer-slot helper `RacerAtIndex`
re-reads the player count at each test (266 -> 313): retail tests
`playerCount > 1` again after the `index == 0` miss (`cmp ecx, 1` twice, at
`0x0041f2f6` and `0x0041f304`), which a `players` local lets VC6 thread
away.

The block layout is not retail's:

- The racers loop's exit has its own `AimCamera(caster); return` copy in
  retail (+0x165..+0x175), where the candidate jumps into the shared tail
  call (+0x15b). The candidate has two copies of the call, not three.
- The objects scan's flag tests branch the other way (+0x223..+0x2b1).
  Retail falls through to its found-path call, which pushes the flag from
  `[esp + 0x1c]` (+0x2a1). The candidate places that call after the scan's
  returns and pushes the known 0 (`push 0`, ours +0x2bd).

Tried:

- A third explicit call after the racers loop makes VC6 push a constant
  0, which is worse.
- These leave the zero register unchanged: explicit `!= 0` tests,
  nested-if or `!(a && b)` heads, a `for (;;)` racers loop, and the
  caster flag passed through the `objects` parameter.

### OnControlPress

Slot 23 `0x0041f5e0` (keys; jump tables `0x0041ff40`/`0x0041ff64` and
`0x0042001c`), exact: the 0x22 and 0x30 cases format into `char text[0x80]`
(only the 0x35 case's is 0x100), which gives the 0x494 frame; the overlay
switch tests and queues the message inside each case (`case 2, 0, 1/5, 4`
in that order) and deletes it only when non-null; the three-way value pick
is an if/else chain and the on/off strings are if/else calls, not a switch
or `?:`; the picker scans index `raceScene->field_0xb8/0xb4` directly in
`for` loops (named count/base locals cost the register that retail uses to
keep 0 in `ebx`); the debug page test compares a local copy of
`debugOverlay->shownPage` (+0x26c4) with `lodDebugPage` (+0x0a8), and the
cursor-flag branch is written negated (picker first) with the new picker in
a local.

### WriteRelativePositions

`0x004210f0`, the start grid: 466 of 2981 bytes (2960-byte candidate; linked
0.981). bikerace.cpp tags it `//! nonmatching`, and the call helpers above
it `//! codegen`. The call sequence is retail's: 17 out-of-line Vector3
constructors, six scales, four dots and inverse square roots. Retail calls
the out-of-line `Vector3` constructor `0x00404e60` at most grid sites (its
float arguments round each component), the dot `0x0040ae30` and scale
`0x005015b0` in `Normalize`, and `operator+` / `operator-` (`0x00421cb0` /
`0x00421d00`) for the Tag event (event type 4). The unit declares those as
the helpers above the body, linked to their canonical symbols
(`Vector3Call`, from Vector3Call.h, to Vec3Call's constructor, the same
body; `Vec3ScaleCall`; `BikeRaceAddCall` and `BikeRaceSubtractCall` to
`Vec3AddCall` and `Vec3SubtractCall`). `ScaleCall`, `AddCall` and `SubCall` construct
through `Vector3Call`: the inline forms let VC6 keep a product in a
register where retail rounds it.
- `Normalize`: through the out-of-line dot the length is summed
  (y + x) + z, and the inverse square root is rounded to float as the
  scale's argument. The TU-local `DotProduct` sums (z + y) + x, and an
  inline `Scale` multiplies by the unrounded FastInvSqrt result (emu_diff
  case bikerace_write_relative_positions).
- The inline form (inline constructors and `Scale`) reached masked 0.958
  but expands the mode 2/3 tail where retail calls; VC6's inline budget
  decides which sites expand.
- The side test is `p1.x * p0.z - p0.x * p1.z`, retail's load order and
  p0/p1 slots.
- The Nationals and Supercross slot step is scaled in place through a
  `Vector3&`: retail multiplies each component at `[eax]`, `[eax + 4]` and
  `[eax + 8]` (`0x00421453`).

Left:

- At the four Scale sites (retail +0x15a, +0x43a, +0x6ce, +0x9c3) the
  candidate passes FastInvSqrt's result (`0x00460c00`) in that call's
  spent argument slot (`fstp [esp]`). Retail spills it, reloads it and
  pushes it: two instructions more per site.
- Retail keeps the quotient on the x87 stack for `fcomp st(1)` (+0x7d3)
  and stores it in the arm.

Together these make the whole gap between 875 and 885 instructions; the
rest is register choice and scheduling.

### RecordFrame

`0x00421d50`, the recorder worker, exact: float comparisons with -1.0f
compile to integer compares; the loop index of the message-13 branch is
initialised before the mode test. The replay tick time is the file static
`0x00578e8c`.

## Naming

Field names in `BikeRaceCore.h` and `BikeRace.h` come from the evidence each
declaration's comment records (literal keys such as "RPMLowerLimit" and
"Weight", the callers' data flow, network message fields). The renames
changed no calibration bytes. The tag ball's
state record and fields FollowRacer.cpp (race lane) shares (`timeStep`,
`position`, `runningTime`), the racer's `startPosition` and
`receivedStates` (+0x11c8, each a received `state`) and the ball's
`receivedStates` (+0x4fc, each holding a `record`) were renamed with it;
the inline accessor for the Tag event's ball (TrackGame+0x568, then +0xdc) is
`Ball()`; Wave 13 in NAMING.md renamed the type from UnknownBikeRaceGhost to `TagBall`.
BikeRace's `lodDebugPage` (+0x0a8) is the debug overlay page the
"Soultree LOD" readout gets from `NewPage`, and `chatOverlay` (+0x19c) the
mode's chat overlay (its methods are ChatOverlay's `0x0051dce0`..`0x0051dd70`).
Fields that `GameUiHelpers.cpp` or `KrustyVCR.cpp` also read (the gate
node's centre, direction, half extents and next gate, the model's current
detail level, the camera view's shadow caster and following flag, the VCR
header and its racers) keep their placeholder names until those units are
renamed with them.

Function names (Tier 3, from each declaration's recorded behaviour; the
calibration cases and bindings were rekeyed, bytes unchanged):
`0x00417b00` `PickerHitCallback` (free; the debug picker's hit callback),
`0x00417b30` `SortDescending` (free; sorts keys descending with values),
`0x00417bc0` `RankByPoints`, `0x0041d0d0` `AppendNode`, `0x0041d170`
`BuildNodeList`, `0x0041ea60` `ReplaceMeshId`, `0x0041eb20` `AimCamera`,
`0x00421d50` `RecordFrame` and `0x004230e0` `RecorderCallback` (free; the
RecorderCallbackProc passed to the VCR) and `0x0041f1d0`
`NextCameraTarget` (InGameProcs.cpp keeps its own address-named
declaration), `0x0041d2a0` `SetSceneTime`, `0x0041ea10` `AnyRacerRemote`,
`0x00420650` `RestartRace`, `0x00420bd0` `RestartReplay`, `0x00422ec0`
`ClearRacerParts`, `0x00423040` `ClearAiRacerParts`, `0x00423140`
`DrawTrack` and `0x00423790` `SetDetailLevel`. `0x004210f0`, the start
grid, keeps its earlier name `WriteRelativePositions`; KrustyBikeCamera.cpp
calls it as well. The ground shadow's `0x004dab00`
`AddCaster` and `0x004dab90` `ClearCasters` take the names krusty2 gives
those addresses.
