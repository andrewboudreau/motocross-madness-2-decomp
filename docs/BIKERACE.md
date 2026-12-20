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

Exact: 43 functions:
- Create, the setup.
- The constructor, the destructor and its deleting wrapper.
- Slots 10, 14, 16, 20, 22, 23 and 24.
- Network, replay, restart, ghost, racer and debug-draw helpers.
- The recorder worker `0x00421d50`, its callback `0x004230e0` and two sort
  helpers.
- KrustyVCR's implicit destructor and its deleting wrapper.
- The eight `$E`.

Not exact: CreateRacers, NextCameraTarget and
WriteRelativePositions, each tagged `//! nonmatching`. They, Create and
AimCamera each have an emu_diff case that runs them against retail (600 runs with 0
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
calls it after the constructor): exact, all 6768 bytes (2026-12-19; 6758
before, 2805 before the length helper). All 166 calls are in retail
order, with EH states 0..0x10 (`new` lines 0x193..0x367) and the 0x4e8-byte
frame with the buffers at retail's offsets. bikerace.cpp tags it and the
`VectorLength` helper `//! codegen`.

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
- **The arch scale.** `scale = (finishProbe.width / arch->modelWidth) *
  1.111f`, the width ratio in parentheses (inferred from the bytes). Written
  `finishProbe.width / arch->modelWidth * 1.111f`, VC6 scheduled the
  girlOffset.z copy store (`mov [esp+0x58], eax` at +0x98d, `0x0041885d`),
  which reads the girl block's `scale * -1.8f`, after the box offset's
  `fadd [1.2f]`; retail has it between the `fld` and the `fadd`. The
  bracket is a node of its own
  ([OPERAND_ORDER.md](compiler/OPERAND_ORDER.md#3-redundant-parentheses-around-a-product));
  `1.111f * (finishProbe.width / arch->modelWidth)` gives the same code,
  and `1.111f * finishProbe.width / arch->modelWidth` or `finishProbe.width
  * 1.111f / arch->modelWidth` 6747. `tools/mutation_search.py` (120
  variants) found the commuted form. Before it, box offset spellings
  (operand order, member-wise, from named scalars, girlOffset plus or minus
  a constant vector), statement orders around `atan2`, the 720 declaration
  orders of the girl block's vectors and 0..12 prepended typedefs left the
  store in place or were worse.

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
- The pro circuit block caches `LpGame` in a local and takes each
  computer racer as `&circuit->racers[n]`.
- The network loops, the grid entries and the event AI records and front
  end tables (`GridPlayer`, `EventAi`, `UiBike`, `UiManufacturer`,
  `UiRider`) read through `LpGame` at each use; for an event AI record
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
them again (13394; KRUSTYBIKE.md#bikerace-received-state-and-recorder-connections); replacing the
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

2026-12-20 (census 0.995): `tools/register_web.py --all-r` finds point swaps
only (eax, ecx and edx at +0x19d, +0x1c9, +0x280, +0x17b4), and this row is
a declaration-count sentinel (13400/13428, unchanged). R confirmed.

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

2026-12-19 (census 0.633, strict 313/887): retail pushes `caster` from
memory at all three AimCamera sites. `break` out of the objects scan in
place of `AimCamera(caster); return;` scores 0.642 but has 266 instructions
for retail's 276 (one call copy fewer), not kept; an explicit
`AimCamera(...); return;` at the racers exit 0.570. `tools/mutation_search.py`
(all kinds) raises nothing.

2026-12-20 (strict 313 of 887): the loop-close scan finds ours closing both
do-while scans `je`/`jmp` (+0x15b, +0x232) where retail closes the racers
loop with `jne` and falls into its own AimCamera copy. PlaceNear's while
lever needs a test at the loop top, and these loops test at the bottom.
Writing both as `for (;;)`/`while (1)` with a closing `break` gives the same
code (313). Retail keeps `caster` in the third argument slot and pushes it
from memory at all three call sites. The `objects` parameter as the flag (in
place of `caster`) is unchanged at 313. That with an explicit
`AimCamera(objects); return;` after the racers loop gives 114 of 893.
`int caster = 0;` at the top gives 313. An explicit
`AimCamera(caster); return;` after the racers loop gives retail's `jne`
close and its own copy, but VC6 pushes the known 0 (114 of 893). The flag
computed once before the branches is worse, with or without that call:
`caster = !racers && !objects;` gives 121 or 100, and `== 0` tests give 100.
So does `int caster = 0;` with only the else arm setting 1 (54 of 915).
Retail's memory push means its compiler did not know the flag there; no
form found reproduces that. It stays.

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

`0x004210f0`, the start grid: 2979 of 3008 bytes (2981 of code and the jump
table at `0x00421c98`), 884 of 885 instructions aligned; linked 0.998. bikerace.cpp tags it `//! nonmatching`, and the call helpers above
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
- `Normalize` names the inverse square root (`float inv =
  FastInvSqrt(length);`), as Terrain.cpp's TerrainNormalize does: retail
  spills the result, reloads it and pushes it at the four Scale sites
  (+0x15a, +0x43a, +0x6ce, +0x9c3). Passed straight to the scale, VC6
  stored it in that call's spent argument slot (`fstp [esp]`), two
  instructions fewer per site (466 strict, 875 of 885 aligned).
- The Baja/Enduro spacing is clamped with the unit's `MaxFloat`
  (`MaxFloat(3.4f, width / (racerCount + 1))`, as Tick clamps the LOD
  distances): retail keeps the quotient on the x87 stack for `fcomp st(1)`
  (+0x7d3) and stores it in each arm. The if-statement clamp stored it
  first and reloaded it. With both changes: 2979/3008, 884/885 aligned.
- The inline form (inline constructors and `Scale`) reached masked 0.958
  but expands the mode 2/3 tail where retail calls; VC6's inline budget
  decides which sites expand.
- The side test is `p1.x * p0.z - p0.x * p1.z`, retail's load order and
  p0/p1 slots.
- The Nationals and Supercross slot step is scaled in place through a
  `Vector3&`: retail multiplies each component at `[eax]`, `[eax + 4]` and
  `[eax + 8]` (`0x00421453`).

Left: one swap. After the `Vector3Call` (`0x00404e60`) of the Baja/Enduro
slot step, `ScaleCall(Vector3(b->z, 0.0f, -b->x), spacing)`, retail copies
the result with `mov ecx, [eax]; mov edx, ebp` (+0x8e2, `0x004219d2`); the
build issues `mov edx, ebp` first. The same pair at +0x5ce (`0x004216be`)
already matches.

Tried for the swap (2026-12-19), none above 2979:
- clamp spellings: the `max` macro, `__max`, `(float)` casts, an int slot
  count local, the spacing declared and clamped apart, if or `?:` helper
  bodies, MaxFloat's arguments reversed (2027), the clamp in place on a
  named spacing (2042, 2052);
- statement order in the block: `gridDirection = *b` before the width or
  the clamp (2807..2902), the slot step before the width (388, 389);
  `Vector3Call(spacing * b->z, 0, spacing * -b->x)` (396); `return` for
  `break` (2281); a named `width * 0.48f` offset (2979); `a->y` read after
  (2410);
- a dead-store ruler: one or two extern stores at the head of the block
  after the clamp fix the swap, so retail's block holds one or two more IL
  tuples before that point (diagnostic, not source);
- `tools/decl_shift_scan.py` k = 0..63: flat, never exact, so it is not a
  declaration-count tie;
- `tools/mutation_search.py` (300 variants, 64 sites): no gain.

2026-12-20 (census 0.998, shift-normalised 0.999):
`tools/register_web.py --all-r` puts every register on its own partner (849
of 885 aligned). The two scheduling differences above remain. R confirmed.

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
state record and fields MPFollow.cpp (race lane) shares (`timeStep`,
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

## Race iterator connections

Seven production callers now call the existing `BikeRace::NextBike(int*)`
provider at **0x004204e0, 162 bytes**. The callers are EventManager, FollowRacer,
RaceSound, RaceStatus, TrackOverlay, Krusty3DObjects and KrustyBike. Each now
holds the race as `BikeRace*`, and the results are `KrustyBike*`, so no call
needs a cast. There is no forwarding implementation or linker alias.

| Retired production method name | Existing caller view |
| --- | --- |
| `EventBikeRaceView::NextBike` | EventManager, FollowRacer, RaceSound, RaceStatus, TrackOverlay |
| `VisualCueBikeRaceView::NextBike` | Krusty3DObjects (VisualCue's race is now `BikeRace*`, its racers `KrustyBike*`) |
| `KbRace::NextBike` | KrustyBike (its race is now `BikeRace*`) |

StatsOverlay's stats source and ChatOverlay's race are now typed `BikeRace*`
(the `StatsBikeRaceView` and `ChatBikeRaceView` views are retired), so those
calls need no cast.

### Receiver and result evidence

Confirmed retail instructions use ECX for the receiver, a stack pointer to the
integer cursor, EAX for the returned pointer, and `ret 4`. The complete provider
reads the race's local racer at +0x38, slot array at +0x3c and AI array at +0x40.
It returns their pointer values directly, without a base adjustment. Complete
caller byte comparisons preserve the instructions supplying ECX and consuming
EAX, including the callers' virtual-base accesses.

BikeRace's primary COL at 0x0055ac68 and its hierarchy at 0x0055ac58 identify
BikeRace, GraphicsTest, GameObject and BaseObject at displacement zero. This
confirms BikeRace's own inheritance; it does not independently identify every
provisional receiver view. That connection also uses the callers and lifecycle:
EventManager's `FindRaceView` at 0x0045d2f0 returns the event's race pointer;
QuarryStuntEvent's loader constructs that object with 0x00417c30 and supplies it
to VisualCue and the statistics overlay. `StatsOverlay::SetStatsSource` at
0x00519880 stores the same pointer. KrustyBike's loader stores its race argument
at +0x740. The accessed receiver fields agree with the canonical race layout.

The returned racer boundary remains deliberately narrow. BikeRace's racer
creation uses the KrustyBike constructor at 0x0048fa60 and the 0x1638-byte
allocation. KrustyBike has a primary subobject at zero, a character subobject
at +0x21c and a virtual GameObject at +0x160c (retail COLs 0x0055d078,
0x0055d008 and 0x0055cff0). These secondary pointers must not replace the
primary pointer returned by the iterator. KrustyBike's position at +0x0c and
race pointer at +0x740, and VisualCue's race (+0xa8) and racer array (+0xcc),
are checked under native VC6. BikeRace itself returns the canonical
`KrustyBike*`; the racer views EventManager and VisualCue used are retired for
it.

### Shared declaration

`BikeRaceCore.h` contains the existing complete canonical BikeRace declaration;
`BikeRaceNode.h` contains its existing 0x3c-byte embedded gate/probe declaration.
`BikeRace.h` includes both and continues to expose the original helper types.
The extraction preserves the 0x400-byte race, fields, virtual slots and method
signatures. Pointer-only helper dependencies are forward-declared in the core.
`FreeGateList` remains inline in `BikeRace.h`, including the
original `__FILE__` diagnostic context.

This split lets callers include the actual class without importing unrelated
collision, input and platform helper declarations from the broad header.
It is a source dependency change, not evidence that these were separate
original retail headers. Existing source attribution to bikerace.cpp and
bikerace.h is unchanged.

### Verification

With native `VC6_ROOT` and the hash-pinned private `MCM2_EXE` configured:

```powershell
$env:PYTHONPATH = '.'
python tests/test_race_connections.py -v
```

The regression checks:

- All **338** registered strict cases in the seven caller TUs and BikeRace.
- The complete relocation-resolved hashes of **eight** existing partial bodies
  in FollowRacerNearMisses and KrustyBike.cpp (then KrustyBikeNearMisses), without claiming those
  partial bodies match retail. The picker's fingerprint now records its
  separately demonstrated [saved-view correction](FOLLOWRACER.md#followed-racer-selection);
  the other seven retain their original fingerprints.
- Actual COFF direct-call imports of the canonical provider and absence of the
  four retired imports; the provider's full 162-byte COFF function extent and
  strict relocation-resolved bytes. Its only referenced external is the
  existing `LpGame` pointer.
- Native layouts for the receiver/result boundaries and raw retail RTTI
  displacement evidence.
- **14,400** iterator cases using the unchanged function extracted from
  canonical bikerace.cpp. Both that execution object and the actual full
  production TU independently match all 162 retail bytes. The fixture covers
  zero/single/multiple players, blocked state, mode 4, AI counts, null AI arrays,
  null racer slots, cursor termination/reset and repeated calls, comparing
  returned identity, cursor and complete race/game storage. The blocked path
  also accepts a null cursor. The executable constructs no game or racer
  objects and makes no whole-game claim.

Retail loads a slot before testing whether the advanced cursor exceeds the
limit; the fixture allocates valid storage for these sentinel reads. It does
not claim that arbitrary invalid cursor or array pointers are safe.

Before the game linked, the isolated real source build compiled **195/195**
translation units and reduced unresolved names **558 to 554**, exactly the four
names above, with none added. This does not establish startup, menus or racing.

## Race control calls

Five race-control calls reach the `BikeRace` implementations. The callers
used to hold a provisional `EventBikeRaceView` and cast it; that view has been
retired, and FindRaceView now returns `BikeRace*`, so the calls need no cast.

| Canonical provider | Retail VA | Complete strict bytes | Callers |
|---|---:|---:|---|
| `HandlePlayerLeft(int)` | `0x00420590` | 189 | EventManager, QuarryStuntEvent |
| `ToggleReplayPause(int)` | `0x0041f550` | 60 | InGameProcs |
| `RestartRace(int, char*, char*)` | `0x00420650` | 1,194 | InGameProcs |
| `SaveReplay(char*, char*)` | `0x00420b00` | 207 | EventManager |
| `ResetStartCountdown()` | `0x00421050` | 158 | DlgProcs |

All five providers already reside in `src/krusty2/bikerace.cpp` and
match their complete retail extents with relocations resolved. Their emitted
COFF function extents agree with the retail extents. This slice adds no
implementations, forwarding wrappers, linker aliases or candidate admissions.
Consumers use the existing complete declaration in `BikeRaceCore.h`.

### Receiver and argument evidence

The retail event loader calls the BikeRace constructor `0x00417c30` at
`0x004df9ff` and stores its returned pointer at event+`0x34` at `0x004dfa08`.
It loads that field into ECX at `0x004dfabb`, calls BikeRace's setup at
`0x004dfabf`, and stores its returned pointer back at `0x004dfac6`.
EventManager's complete 78-byte `FindRaceView` at `0x0045d2f0` chooses the
first present mode event among TrackGame+`0x558/0x55c/0x560/0x564/0x568` and
returns event+`0x34` unchanged. A present event with a null race pointer
returns null; it does not continue searching.

BikeRace's COL `0x0055ac68` and hierarchy `0x0055ac58` identify its own
BikeRace/GraphicsTest/GameObject/BaseObject chain at displacement zero.
That inheritance record does not establish the complete identity of the
provisional race declaration. The constructor/setup stores, getter, actual
direct callers and shared field offsets supply the narrower receiver proof.
Native VC6 checks the canonical size `0x400`, provisional size `0x3fc`,
local racer offset `0x38`, and replay-paused offset `0x3f8`. The different
sizes remain explicit; complete type equivalence is not claimed.

Fifteen retail direct call sites are checked. The methods use the same ECX
receiver and ordinary 32-bit stack arguments. In particular, ExitDlg's only
`RestartRace` call at `0x004888b5` pushes `0`, `0`, `1` and moves the original
pointer from EAX to ECX. The old three-int declaration was a provisional
description of those bits. The canonical signature retains the mode integer
and gives the two literal nulls their actual pointer types. The provider
passes those pointers to `SaveReplay`; that method treats them as a path
and optional description. EventManager's save call already supplies two
character buffers. No nonzero integer is reinterpreted as a string pointer.

### Verification and remaining scope

`tests/test_race_connections.py` compiles the actual five production
translation units without an extra physics include directory and checks all
206 registered comparisons. All remain strict. It also checks the consumers'
actual COFF calls/imports against the five unique existing provider symbols.

The native fixture executes the unchanged `FindRaceView` and
`ToggleReplayPause` bodies, extracted only to avoid linking unrelated missing
game functions. Both execution objects independently match the full retail
bytes, as do their original production objects. Its 993 cases exercise all
event-presence combinations, first-event precedence, null race pointers,
pause/toggle values, and full race/game storage. In particular, an already
paused race with a nonzero pause-only argument returns without synchronizing
the global pause field; the test retains that behavior. No game constructors
or uninitialized virtual methods execute.

`DlgProcsNearMisses.cpp` (since merged into dlgprocs.cpp) included the changed
canonical DlgProcs file. Before this work it failed compilation because one
`ShowDialog` parent argument still used `(int)this` despite the canonical
`UIDialog*` parameter. Only that cast is repaired to `(UIDialog*)this`.
MainDlg directly derives from UIDialog; retail saves the receiver in EBP at
`0x0044b226` and pushes that unchanged pointer as the parent at `0x0044b360`.
The four sample bodies' complete resolved hashes remain identical to a private
baseline with this mandatory type correction applied **before** the
race-control changes. This is not byte-preservation evidence for the
unmodified, uncompilable old sample. The four bodies remain nonexact; they
now build in dlgprocs.cpp with the same resolved hashes.

These connections resolve declaration mismatches; they do not establish
working race restarts, replay files, network play or game startup.

Before the game linked, the isolated authentic source build `build-wjtz79k7`
compiled all 201 translation units. Compared with `build-ev5772um`, unresolved
symbols fell from 509 to 504: exactly the five provisional methods above
disappeared, with no added unresolved names.

```powershell
$env:PYTHONPATH = '.'
$env:VC6_ROOT = (Resolve-Path work/vc6sp3-disc).Path
$env:MCM2_EXE = (Resolve-Path work/game/mcm2.exe).Path
python tests/test_race_connections.py -v
```

## Race detail connection

The two detail-key branches in `BaseQuarryEvent::OnControlPress` now call the
existing `BikeRace::SetDetailLevel(int)` definition through an explicit primary
pointer cast. The existing `BikeRaceCore.h` include supplies the declaration.
No class layout, provider body, allocation, shared header or table changes.
(The provisional `EventBikeRaceView` was later retired; the event's race
view is `BikeRace*`.)

### Receiver and ABI evidence

The complete 7,952-byte retail loader at `0x4de590` is decoded from its actual
entry. Its allocation at `0x4df9db` requests `0x400` bytes; the result is the
unchanged ECX receiver of the constructor call at `0x4df9ff`. The primary result
is stored at event `+0x34`, reloaded for `BikeRace::Create` at `0x4dfabf`, and its
returned primary pointer is stored back at `0x4dfac6`. The constructor's complete
632-byte source body is strict and writes vtable `0x550d24`. Its raw COL at
`0x55ac68` names BikeRace and records offset zero. The setup's raw entry saves
ECX in EBP and its successful return moves EBP to EAX. Setup is not promoted or
claimed strict by this change.

Both direct calls (`0x4e128e`, `0x4e139f`) reload event `+0x34` into ECX and push
the existing EDI integer. The complete 1,980-byte caller remains strict. The
240-byte provider at `0x423790` reads that stack integer and returns with
`RET 4`. No secondary GameObject conversion occurs at either boundary.

The provider reaches the bike model through racer `+0x3bc`, and its rider model
through racer `+0x5c4` then rider `+0x1a0`. These existing layout views remain
bounded declarations. Actual-header layout assertions and full provider bytes
protect their offsets. Local racer processing always occurs; race mode 4 skips
AI models, while network models follow the network-player byte count.

### Complete preservation

The canonical object preserves all 86 nondebug sections and 393 relocations
under exactly one external name replacement:

```
?SetDetailLevel@EventBikeRaceView@@QAEXH@Z
?SetDetailLevel@BikeRace@@QAEXH@Z
```

The standalone `QuarryStuntEventNearMisses.cpp` sample, pinned here until its
slot 12 body moved into `QuarryStuntEvent.cpp`, had no changed calls; its pin
is gone and the unit's pin was renewed for the merge. No filename regions are
excluded. The retained whole-object pin enumerates only the unit's source
filename spelling. The caller is compiled without project include paths in the
retained test, as required by standalone calibration.

The existing Eco light test's canonical QuarryStuntEvent pin is updated only
after reproducing the published old pin and applying the exact method-name
mapping. Its other records, including the standalone sample, are unchanged.
The six existing race-event partial/default fingerprints are independently
reproduced before and after without any changes to their pins.

### Native validation

`test_race_connections.py` makes 35 strict comparisons: all 26 canonical
caller cases, the constructor, and both canonical and extracted copies of the
four complete runtime bodies. The executable uses actual extracted source for
SetDetailLevel and the three real model helpers: ApplyLodSettings (81 bytes),
SetLodThreshold (19), and SetUseLighting (23). Extraction preserves every body
byte and named relocation. It links the actual `GraphicsState.cpp`; both
160-byte writable preset tables match retail initialized data, and the active
pointer is actual zero-filled shared storage. No model helper is scripted.

Native execution compares source behavior with independent state and fault
oracles; it does not execute a mapped retail graph. Full strict comparisons
supply the separate retail-byte evidence. The 4,320 successful cases cover all
ten valid levels, both renderer selections, three race modes, four AI counts
(including a negative count), three network counts, separate and shared model
pointers, and three initial byte patterns. The oracle uses independently pinned
reciprocal result bits and expected fields rather than repeating provider calls.
It compares complete prepared race, game, racer, rider, model and pointer-array
storage with guards. Unselected models and both tables must remain unchanged.

Another 200 cases place the first model-field store on a protected page, once
at each of ten visit positions for each level and renderer. Independent oracles
require a write access violation at that exact address, the selected active
pointer, all prior completed model updates, and no later updates. The accessible
guard page is compared completely. Ordinary cases must not fault.

These are prepared-storage tests, not constructed object lifetimes or complete
keyboard/event execution. Level inputs are restricted to the real table range
0..9, with bounded valid arrays and counts. Floating-point exceptions are masked,
rounding is nearest and precision is 64-bit. Each isolated case resets x87 state:
a write access violation can leave a temporary on the register stack. Control
bits are checked, but TOP, saved exception context, unmasked traps and resumption
are not claimed equivalent. No rendering or full race session is simulated.

Run with authentic VC6 and the hash-pinned private image:

```
python -m unittest test_race_connections -v
```

Before the game linked, build `work/game-build/build-vnogj0uu` compiled 274/274
translation units and removed exactly the provisional detail method spelling:
**178 -> 177**, none added. All 274 production objects preserved their complete
10,868 nondebug sections and 46,268 relocations under this single name
replacement, without filename exclusions. Source/header hashes and compiler
inputs were checked; no translation unit, layout or dependency was added. Every
prior calibration and physics score, full extent and strict result remained
unchanged. Actual-path race-detail, Eco light and race-event tests passed. This
does not establish startup, menus or racing.
