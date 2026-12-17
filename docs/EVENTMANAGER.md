# EventManager

RTTI: `EventManager : GameObject : BaseObject` (vtable `0x0055259c`;
0xd08 bytes, the size TrackGame slot 4 allocates). Its constructor
`0x0045c9e0` writes the vtable. Canonical source is
`src/krusty2/EventManager.h` / `EventManager.cpp`. Names are
provisional. Its `new` calls pass
`D:\aardvark\VC\krusty2\EventManager.cpp` as `__FILE__` (`0x0056a940`),
which confirms the original translation unit's name. The TU runs from
`0x0045c830` to `0x0045ff7b` (strong inference: EcoSystem.cpp code precedes
it; it closes with its own per-file vector set, the four `$E` pairs
`0x0045fe40..0x0045ff7b` that build (0,0,0), (1,0,0), (0,1,0) and (0,0,1)
at `0x0059af28`, `0x0059af38`, `0x0059af48` and `0x0059af18`; the podium
scene reads the last two; the next TU starts at `0x0045ff80`). The eight
`$E` bodies are exact.

TrackGame keeps it at +0x570 (it was the placeholder `TrackGameList`).
The `//!` tags in the source point at the entries under
[Functions](#functions).

## Fields

Member names follow their only writers and readers: `waitingForRacers`
(+0x34, set after `StartKeepAlive`, drives `WaitForRemoteRacers`),
`keepAliveStarted` (+0x38), `endNetworkGamePending` (+0x3c, slot 10 calls
`EndNetworkGame` once), `anyRacerFinished`/`allRacersFinished` (+0x40/+0x44,
0x0045eef0's racer scan) and `resumeArmed` (+0x440, slot 23 arms it, slot 22
consumes it). `RankRacers` names the result block: `racesRun` (+0x48, a
byte it increments in mode 2; the dialogs show it as "%d/%d" against the
series length), `resultCount` (+0x4c) and `results` (+0x50, the 11 entries it
fills). +0x3c0 is `endTimer`, the "End Timer" row of TrackOverlay.cpp's
debug overlay. In each `results` entry (`RacerResult`), `CopyFromRacer`
names `playerId` (+0x00, racer +0x11bc), `position` (+0x04, 99 for a racer
with +0x4a0 set), `finished` (+0x20, racer +0x7a4) and `name` (+0x40, racer
+0x5e0); `points` (+0x28) is what `AddChampionshipPoints` adds to. The copy
moves every field as a dword, so the int and float types of the others come
from other readers (`fastestLap`'s under Status below); `totalTrickTime` is
copied and never converted. `aiIndex` (+0x30, racer +0x11c0) is nonzero for
an AI racer: `RemovePlayer` counts such an entry in TrackGame+0x3424 rather
than Game+0x18.

## Status

Exact (32 calibration cases):
- the constructor (11 0x50-byte entries at +0x50; -1000 in each component
  of +0x3c4) and both destructors;
- slot 8, which reads "KeepAliveTimeout" (default 20) into +0x2c. With
  +0x30 (1.0) it goes to NetworkInterface 0x004ac8d0 (+0x7c, +0x80): the
  keep-alive thread 0x004af6a0 sends 0xcc and drops a player not heard from
  for +0x7c seconds, and `Sleep`s +0x80 * 1000 ms between 0x4b sends;
- `FindRaceMode` `0x0045d2b0`, `FindRaceView` `0x0045d2f0` and
  `FindTextQueue` `0x0045d340`: the first race-mode object of
  TrackGame+0x558..+0x568 present, its +0x34 view and its +0x6c
  TextQueueOverlay;
- `0x0045d390`: whether any is present;
- `0x0045d270`: slot 5 on all three;
- slot 10, the per-frame update: while UI interaction is blocked
  (TrackGame+0x3430) it advances the block timer, calls primary slot 7 of
  the +0x424 podium characters, and pans the camera at +0x3d4 by
  `frameTime * speed / 7`; after 7 seconds it lifts the block;
- slots 22 and 23: a press of control 1, 0x1c or 0x39, or any joystick
  button, ends the block once slot 23 has armed it;
- `ResetEntries` `0x0045e520`: resets the 11 entries;
- `0x0045e550`: the race-start wait; it scans TrackGame's racer slots
  (+0x2228, 0xf8 apart) for readiness and drives the network object;
- `0x0045e600`: finishes an event. Retail keeps a redundant
  `blocked && !pending` early return between the two main branches; the
  source keeps it because the branch layout depends on it;
- `0x0045f180`: awards points from a table by position;
- slot 24, the network messages: see
  [OnNetworkMessage](#onnetworkmessage);
- `0x0045cb70`: resets the event, loads the track's "env" and "scn" data
  and creates the race object for mode 0 (`BaseQuarryEvent`, retail
  `__LINE__` 252) or 2 (`NationalRace`, line 270). It clears three character
  slots in a loop that VC6 fully unrolls (a fresh zero register), and
  returns whether a race-mode object exists;
- `0x0045f9a0`: sends the local racer's state and each AI racer's (type
  0x86, 0x24 bytes), then starts the network wait;
- `0x0045eef0`: the per-frame race-end check; see
  [CheckRaceOver](#checkraceover);
- `0x0045cdc0`: ends the race. With 1 it only calls slot 4 on the race
  objects and racers. Otherwise it saves the replay as
  `Record\<scene>_<racer>_<yyyyMMdd>_<HHmm>.vcr`, keeping only file-name
  characters and adding a "M/d/yyyy h:mm tt" description. In mode 4 it
  saves the `.gho` ghost through the view's `0x00524d00`. Then it releases
  the first race-mode object. The racers' slot 4 goes through their virtual
  GameObject base (vbptr at +0x04, matching KrustyBike's RTTI);
- `0x0045e9d0`: ranks the racers; see [RankRacers](#rankracers);
- `0x0045fbd0`: removes a player, moving the last entry (and, with a
  race-mode object, TrackGame's last 0xf8-byte record) into its place, then
  qsorts the entries with the unsigned comparator `0x0045fbb0`;
- the cdecl comparators CompareRankings `0x0045e930` (race times: the
  shorter time first, then more laps, more gates passed and the shorter
  distance to the next gate) and CompareStandings `0x0045d3d0` (points, two
  tie-break values and the racer names, through the inline `strcmp`
  intrinsic);
- `0x0045fce0` and `0x0045fdc0` (both called by the podium scene with a
  rectangle, `0x0045fce0` also by `0x00418d5e` through TrackGame+0x570):
  they query the collision quadtree (`0x0068aba4`). The first
  `dynamic_cast`s each object to `Vegetation`, collects up to 1000 with
  their codes (Vegetation slot 1, `0x00456720`) in a 0x1f40-byte local
  array (`__chkstk`) and removes them after the query; the second calls
  GameObject slot 4 on the GraphicsTest base (+0xc) of each
  `CollisionObject`. They use the krusty2 `QuadTree`, `QuadTreeObject` and
  `CollisionObject` (reached through ArcadeObject.h's Wrecker.h) and
  Vegetation.h's `Vegetation` (RTTI `Vegetation : QuadTreeObject`, vtable
  `0x005524f8`), whose `ComputeQuadTreeCode` override (`0x00456720`, ret 4)
  gives the object's quadtree code;
- `RacerResult`'s constructor `0x0045c830`, reset `0x0045c840`
  (position 1, empty name from the shared `""` literal `0x00577738`) and
  racer copy `0x0045c8b0` (id, name truncated to 15 characters, the fields
  the header lists; with racer +0x4a0 set it clears them and sets position
  99; the finished flag is 1 when TrackGame+0x2d74 is 0 or 4). The three
  +0x34 dwords are written as separate statements: a 3-iteration loop is
  not unrolled here. Racer +0x750 is declared `float` because the copy
  moves it unchanged into entry +0x08, which TrackRecord.cpp `0x0051f3c0`
  loads with `fld`.

GameObject's slot 10 takes a float frame time. EventManager adds and scales
it, and retyping the declaration leaves GameObject's and KrustyBikeCamera's
code unchanged.

The race-mode objects are `BaseQuarryEvent`s. 0x0045cb70 stores a new
`BaseQuarryEvent` at TrackGame+0x55c and a `NationalRace` (RTTI
`NationalRace : BaseQuarryEvent`) at +0x564. Both are declared in
`src/krusty2/QuarryEvent.h`. Their views and targets are treated as
GameObjects.
That is inference from their use (slots 4 and 5, the +0x25 flag bits), and
it fits KrustyBike's primary base chain for the views. Their classes are not
established; `src/krusty2/RaceView.h` declares them.

Slot 24's message layouts live in `EventManager.cpp`, and the GUI page and
control classes in the near-miss sample. Declaring either in a shared
header changed VC6's register choice in TrackGame slot 1 (an unrelated
`availPhys + availPageFile` sum): header-only type additions can disturb
other translation units, so re-run the full calibration after header edits.

GameObject slot 24 (`0x00469620`, passing all five arguments to the
children in order), Game slot 17 (`0x00468ba0`, forwarding them to +0x2f4's
slot 24) and KrustyUI slot 24 (`0x00499a70`) take
`(int type, void* data, int from, int to, int flags)`, the NetMessage
fields NetworkInterface `0x004aced0` passes. KrustyUI sets the network
object's +0x10 for type 0x101 (`DPSYS_HOST`). The DirectPlay system message
constants are shared in `src/sdk/DirectPlayMessages.h`.
The view's +0x38 and +0x3c are racers (`KrustyBike`, in
`krusty2/KrustyBikeCore.h`); TrackGame's 0xf8-byte racer records start at +0x215c, after their count.

## Functions

The functions with a `//!` tag, in retail order.

### LoadProgressCallback

The cdecl progress callback `0x0045cb20` (67 bytes, exact) adds `*step` to
the "ProgressBar" control of the page at KrustyUI+0x490, or resets the UI
(`0x0049b530`) when called without a step. LoadEvent passes it to the
race-mode object's Create in both of its cases (`0x0045cca7` and
`0x0045cd54`, the only references to it). It reads the Game pointer at each
use: holding the KrustyUI in a local swaps the two registers of its final
add.

### CreatePodiumScene

`0x0045d480` (4247 bytes, exact since 2026-12-07, a calibration case): the
podium scene. It calls `0x0045cdc0(1)`, creates a `PCCamera` (constructor
`0x004bed80`) at +0x3d4 and, for places 1 to min(+0x4c, 3), a
`D3DIMSoultreeCharacter` (0x240 bytes, constructor `0x004455b0`) at +0x424
from "%s\Winner.mcf" (or "Winnerd.mcf") with a "Podium3/4/5_%02d" motion kept
at +0x430; it also uses "CrowdLoop.wav" and clears the podium area with
`0x0045fce0` / `0x0045fdc0`. A nonzero result makes `0x0045e600` block UI
interaction for slot 10. It sits in EventManager.cpp in retail order:
PodiumLength holds x*x in a double, which gives retail's spilled z square
(the forms below). Retail's buffers are a
0x80-byte name, a 0x104-byte path, a 0x184-byte message and a separate
0x80-byte buffer for the CrowdLoop error. `EventManager.h` gives the
podium characters' slot 11 and motion calls, +0x3d0 as the podium
`ArcadeObject` and +0x3f0 as the camera's look target. The podium calls
`Terrain::QueryGround`, `SoultreeObject`, `ArcadeObject`,
`D3DIMSoultreeObject` and `Sound` directly. The race mode it reads is the
`BaseQuarryEvent` (eventScene, raceView, lightManager, texture groups), the
podium position, direction, environment and crowd sound group are `Scene`
members, the race is a `BikeRace` (raceTerrain, startGate) and its racers
`KrustyBike`s (finishPosition, riderCharacter). EventManager.cpp includes
`<windows.h>` and `<imm.h>` for its date, time and IME calls, so its
`.drectve` names `uuid.lib`.

PodiumLength (tagged `//! codegen`) returns 1.0 for a unit vector without a
square root. Retail squares x, y and z in that order, rounds z*z to a stack
temporary and adds it to x*x + y*y (`0x0045dc05`, `0x0045dc99`); without the
named squares and the partial sum VC6 keeps z*z on the x87 stack (4198).

Forms. Closed 2026-12-07 (4198 -> 4247/4247). PodiumLength is bikerace.cpp's
VectorLength (the three squares and the x + y partial sum named) with x*x
in a double: `double xx = v.x * v.x; float yy = ...; float zz = ...;
float xy = (float)(xx + yy); float squared = xy + zz;`. With every local a
float the z square spills as retail's, but VC6 keeps y*y live across the
x + y add (`fxch; fadd st(1); fxch; fstp st(0)` for retail's `faddp`, 4264
bytes, and a later operand order flips). Of the 32 float/double typings of
xx, yy, zz, the partial sum and the result, only a double xx with float y
and z squares and a float result matches; the partial sum's type and its
cast are free (4 equivalent spellings). `xx + yy + zz` in one expression
with a double xx scores 2065, a double y or z square 2031/2058, a double
result 1827..3687, and component locals, `+=` accumulation, `xy` declared
before `zz` and `(xx + yy) + zz` 2032..3056. BikeRace::Create gives the same
code (6758) with this helper, so one helper shape fits both retail sites;
bikerace.cpp keeps its float form because the double moves CreateRacers
(13400 -> 13394) through that unit's declaration window.

The rest of this section is the record from before the fix.


The notes from when the function was compiled on its own:

EventManager::CreatePodiumScene (0x0045d480, 4247 bytes): the podium
scene; 4198 of 4247 bytes (bindings: EventManagerNearMisses.bindings.json,
with the EH handler 0x0054ab22 the prologue pushes). Control flow, calls,
strings, `new` lines, EH states and the frame size (0x460) follow retail.
Shapes found: the last-race test assigned to `ok` (retail materialises the
sete), separate `column`/`row` products, the zero direction test through
an inline helper (it places the copy branch first), PodiumLength over a
reference (no by-value copy) with `xx` and `yy` locals and `v.z * v.z`
left in the sum (retail's `fld; fld st(0); fmulp` per component in the
offsets/facings loop and the plain camera sites; plain, all-local,
component-local, Square-helper, dot-product and three-float-helper forms
load all three components first, and a lone `zz` local is 6 bytes longer),
the nested InProCircuitCareer test (three Winner sprintf copies) with the
career in a `ProCircuit* circuit` local inside it (a named value takes no
scratch-register turn: read as LpGame->proCircuit->careerFlags the
branch and the OpenArchiveFile arguments ran one register behind, 4139;
an inline accessor returning the career scores the same 4167; the racer
compare with its operands reversed loses a byte; the two tests as nested
ifs duplicate an arm, 2618), and the
buffers name[0x80], path[0x104], message[0x184] plus the crowd message's
own [0x80] buffer at +0x168. Left: retail spills the z square to the
temporary [esp+0x1c] (`fstp [t]; fstp st(0); faddp; fadd [t]`, as BikeRace
0x00417ed0 does) where VC6 here keeps it on the stack (`faddp st(3); fxch;
fadd st(1); fxch` and two pops; the 11 sum, bracket, order and
declaration forms of 2026-10-19 do not spill), so the scalar homes at
+0x1c/+0x20 swap (the only diffs left). PodiumLength forms re-tried
2026-11-28 against the current body (zz assigned in the sum, `+=`, x/y/z
locals, a `sum` local, zz first, a lone `xx`/`yy`, `yy + zz` grouped,
`(xx + yy) + zz`, a double sum, operator[] reads, a length local at the
call site, the length taken before the rotate, `length * rotated`): none
spills, best 4198. The place loop is a 0-based `slot` loop (`slot + 1` for
the finish place and motion names) with `Vector3 position` declared at the
top of the body: that puts the counter store after the count test, the
loop-end increments and the `podiumPosition + offsets[slot]` load order
where retail has them (4167 -> 4198). With `position` declared at its
assignment the sum's loads run in the other order (4252 bytes); the old
`place - 1 < count` loop leaves the counter store ahead of the test
(an extra `if (count > 0)` guard fixes that alone, 4187, but is a no-op);
`offsets[slot] + podiumPosition`, a reference/pointer to the offset, a
copied offset (934), `+=` (3044/3088), the counter declared ahead,
`int place = slot + 1` in the body (2378) and the position declared at
function scope (3044) are no better. Earlier place-loop forms: ++place,
place = place + 1, a while loop or the increment at the end of the body
change nothing; reversed test operands 4165, place++ < count from 0 3666,
place <= count 3256.

### LeaveRaceForMenu

`0x0045e710` (531 bytes, exact in `EventManager.cpp`) leaves the race for a
menu: it restores the UI and 640x480x16 and shows a `TransDlg` ("Trans.dtm",
retail line 1064). The tool tip option is stored through an inline setter,
`EnableToolTips`, whose parameter is a named local, so the option read takes
no turn in VC6's eax/ecx/edx rotation of expression temporaries. With a plain
assignment the read lands in edx, and every scratch register after it was
one step off retail's (454 of 533 bytes). Its
[functional build review](#functional-build-review)
records the full extent, constructor unwind proof and native comparisons.

### RankRacers

`0x0045e9d0` ranks the racers into positions (+0x784), by +0x754 with
`0x0045e930` in modes 1, 2, 3 and 5 online, else by +0x768 or +0x764
with TrackOverlay's float comparator `0x005199f0`. It copies them into
the entries and awards points (`0x0045f180`). In mode 2 it also qsorts
the standings (`0x0045d3d0`) and stores each racer's place in its
player's entry. The block-scoped arrays share one frame slot. The `== 2`
test is a one-case switch (`sub eax, 2; jne`), and the source writes it as
a `switch` with one case.

### CheckRaceOver

`0x0045eef0`, the per-frame race-end check. It always finishes after 315
seconds (a float global at `0x0059af54` that advances while no GUI item is
open); otherwise it finishes by mode: the event object's +0x70 against
TrackGame+0x2eb0 (modes 0 and 4), all network racers done or a 30/120
second grace (1, 2, 3, 5 online), or the local racer's finish (offline).
The online branch ends the race with its own SendRacerResults and EndRace
calls, which VC6 tail-merges with the shared pair after the switch. The tag
branch compares the best run through two float locals, as OnNetworkMessage
does. The frame time argument is unused: Game+0x2f0 is read instead.

### OnNetworkMessage

Slot 24, the network messages (`type`, `data`, `from`, `to`, `flags`: the
NetMessage fields NetworkInterface 0x004aced0 passes): type 5
(`DPSYS_DESTROYPLAYERORGROUP`, whose `dpId` is at +0x08) and 0x89 mark a
player done (and in mode 2 without a race-mode object call `0x0045fbd0`);
0x86 copies a remote racer's state into the view's racer array; 0xcc shows
"<name> <text>" (string 0x13d7) and drops the player; 0x8e, from the local
player id, shows string 0x13d1 or resets the entries. The buffers are
function-scope (0x8e reuses the 260-byte one with a 128-byte limit), and the
best-lap update compares through two float locals (`fld; fld; fcompp`).

Retail quirk: for a racer whose 0x86 message says it has finished, the
handler copies the running time and then stamps `finishTimeStamp` only if
the racer has not finished, a test that is never true there. Retail keeps
the test, and so does the source (the function is exact).

## Race-to-menu transition

`EventManager::LeaveRaceForMenu(int)` is byte-exact in
`src/krusty2/EventManager.cpp` (strict calibration case
`EventManager ?LeaveRaceForMenu@`). Its semantic name remains provisional.
The differential test below compiles that body alone, taken from the
canonical unit, so the harness links without the rest of the event manager.

### Complete extent and identity

The retail function is **531 bytes**, `0x0045e710..0x0045e923`, ending with
`ret 4` at `0x0045e920`. Thirteen NOPs precede the next function. All direct
branches target decoded instructions in the body. A single constructor
unwind state has its 23-byte action at `0x0054ab30` and 10-byte handler at
`0x0054ab47`; FuncInfo `0x00560c80` points to the one-entry unwind map at
`0x00560ca0`. The test checks the complete bodies and all external calls,
including the EH handler's jump to the actual linked VC6 CRT handler.

The sole virtual call is Game slot 19, `SwitchDisplayMode`. Retail loads
the old game vptr before calling `FindDisplayMode`, then reloads the global
game for ECX. The test preserves this distinction and checks an independent
case where the lookup callback changes the global game.

The inline `TransDlg` constructor writes the primary vptr at
`0x0045e8c7`. RTTI identifies `TransDlg`, COL `0x0055c008` has object offset
zero, and all 32 entries of table `0x00552624` agree with the emitted table.
Its 30-byte deleting wrapper and five-byte destructor match strictly.
The table, constructor store and wrapper's direct destructor call support
that role; shared short-function addresses alone do not identify the class.
The 0x7f64 allocation and `Trans.dtm` resource string are checked independently.

Authentic VC6 SP3 `/O2` emits the retail **531 bytes** for the operation,
after resolving every relocation. The tool tip option is stored through an
inline setter (`EnableToolTips`): its parameter keeps the option read out of
VC6's eax/ecx/edx rotation of expression temporaries, which a plain
assignment left one step off retail's from that store to the end (533 bytes,
454 matching positions). The standalone body emits only the operation
and its two generated destructor helpers, with no CRT initializer. Existing
source-built objects provide its game dependencies. All thirteen directly
called game methods and both debug allocation/deallocation functions remain
strict, as does the concrete PCGame display-switch method (sixteen complete
provider bodies checked in `build-5u6vd8ni`). The function does not rely
on a partial helper. Its scripted test still does not execute these actual
providers. The remaining external runtime imports are the normal CRT and
IMM32 dependencies.

### Functional build review

The function returns immediately without a UI. Otherwise it ends the active
input dialog, restores the saved input-method context and clipping when
enabled, clears transition flags, conditionally stops CD audio, and requests
640x480x16 if the current mode differs. It recreates the background, applies
the tooltip setting, conditionally records race results, shows cursors,
creates and shows a transition dialog, assigns its destination menu, and
sets primary sound volume to zero. Callback return values are retained or
ignored exactly where the instructions do.

`tests/test_leave_race_menu_behavior.py` runs **9,437 native scenarios**
against the complete hash-pinned retail function and the canonical body
compiled alone with `/O2`; the independent fixture uses
`/Od`. Only audited external calls in the private reference mapping are
redirected. The candidate's complete machine code runs without patches.
No copied reference code, retail dispatch or test-only implementation enters
the production build.

The fixture snapshots all storage for two games, UIs, GUI managers, users,
tooltips, display and sound views, input dialogs, mode arrays and the
transition dialog at every dependency boundary and after execution. It
compares ordered calls, receiver identity, values, live allocation state,
normal completion, exceptions and access-violation details. The only
normalizations are the independently checked transition vptr and diagnostic
filename identity. The native constructor/vptr/EH machinery executes; GUI
constructor behavior itself is a scripted dependency.

Coverage includes all 1,024 combinations of the UI/dialog/IME/CD/replay/demo
and width/height/depth gates, nine race modes including signed extremes,
three valid mode-array indexes, and varied menu IDs and callback returns.
Every boundary in three representative traces is tested with an exception
and four mutation families: global-game replacement, flag/settings changes,
UI/display/sound replacement, and GUI/tooltip/input-context replacement.

Independent expected outcomes check the successful transition, absent-UI
return, already-correct display/no-results path, and cached-vptr behavior.
Allocator failure reaches the retained null-dialog write fault at `0x7f60`;
constructor failure runs the placement-delete cleanup, while a later
ShowDialog exception leaves the allocated dialog live. Null user, tooltip,
game and display faults are compared. The function does not invent recovery
or cleanup absent from retail.

This is finite evidence with scripted GUI, display, input-method, CD/audio,
result-recording and allocation boundaries. It does not exercise real
windows, mode switches, dialog loading, result-file writes, audio devices
or live menu rendering. Invalid arbitrary pointers and out-of-range mode
array indexes are outside the supplied storage contract. Original source
identity and whole-game behavior are not established by these comparisons.

The build takes the function from `src/krusty2/EventManager.cpp`; the
former reviewed-nonexact sample entry in `config/game_build.json` is gone.

```powershell
$env:VC6_ROOT = (Resolve-Path work/vc6sp3-disc).Path
$env:MCM2_EXE = (Resolve-Path work/game/mcm2.exe).Path
python -m unittest discover -s tests -p test_leave_race_menu_behavior.py -v
```
