# FollowRacer (followed-racer and tag ball helpers)

Canonical reconstruction: `src/krusty2/FollowRacer.*`: all five
functions in retail order, four exact and the switch `0x004a9e80` a near
miss. The unit has no RTTI, vtable or
`__FILE__` literal; the file name and every function name are ours (tier 3).

## Extent

`0x004a9aa0..0x004aa001`, between Motnctrl.cpp (last `__FILE__` xref
`0x004a9a87`) and MSZoneInterface.cpp (first xref `0x004aa36c`). Five
functions, all `thiscall`:

| VA | Size | Owner (object) | State |
| --- | --- | --- | --- |
| `0x004a9aa0` | 617 | tag ball (TrackGameViewOwner+0xdc) | exact |
| `0x004a9d10` | 13 | tag ball | exact |
| `0x004a9d20` | 340 | TrackGameViewOwner | exact |
| `0x004a9e80` | 272 | TrackGameViewOwner | near miss, 259/272 |
| `0x004a9f90` | 113 | TrackGameViewOwner | exact |

Callers (confirmed xrefs): bikerace.cpp `0x00422dec` applies replay deltas
through `0x004a9aa0` and `0x00420a91` hands the recorder to `0x004a9d10`;
dlgprocs.cpp `0x0042062a`/`0x004527ef` call the picker `0x004a9d20`;
KrustyBike.cpp `0x0048db13`/`0x00497986` call the switch `0x004a9e80`, which
calls `0x004a9f90`. The grouping of the two objects into one unit is
provisional (proximity only).

## Behaviour (decoded)

- `0x004a9aa0` (`ApplyReplayDelta`, provisional name) takes a kind-0x10 replay delta (`TagBallStateDelta`:
  a kind byte, four signed byte triples and a step byte) and a received state.
  Two triples scale by 0.234375 (`0x00554714`) into the velocity and
  position at +0x5d4/+0x5e0, two by 3.14159f / 64 = 0.0490873456 (`0x0055534c`,
  slightly below the correctly rounded pi/64 KrustyBike uses) into
  +0x5ec and the three scalars +0x5f8/+0x5fc/+0x600. The step byte is
  halved; an odd step byte means the half is in units of eight. The step is
  stored in the part's `timeStep`, accumulated into +0x604, and the whole
  state is copied into the part. It has the shape of KrustyBike.cpp
  `0x004933e0`.
- `0x004a9d10` stores the `KrustyVCR*` at +0x708.
- `0x004a9d20` runs on the network host only. It counts racers whose +0x4a0
  is clear: none -> the view's own racer (+0x38 of the race view), one ->
  that racer, more -> a `rand()`-picked index skipping flagged racers (at
  most `count` retries). It sends message 0x87 (`VcrFollowRecord`,
  12 bytes, the racer's +0x11bc id) to the local player and, when a replay
  is being recorded, queues the same record.
- `0x004a9e80` switches the followed racer: the previous racer banks its
  run (+0x75c into +0x764, the best of +0x75c/+0x760 into +0x760), both
  racers receive their own virtual slot 50 call `(1, 5.0f, 0)`, every other
  racer hears about the change (`0x004a9f90`), the ball's +0x10a flag is
  cleared, +0xac restarts at 5.0 and the view's own racer taking over from
  someone else scores 2500 through the score board at race view +0xbc.
- `0x004a9f90` loops the race view's racer iterator (`0x004204e0`) and
  calls `0x00496f90` on the new racer for each other racer, on each other
  racer for the previous one (unless it is that racer) and for the new one.

## Functions

In source order. Exact unless the entry says otherwise.

### TagBall::ApplyReplayDelta

The delta scaling multiplies each signed byte by the float constant and
builds a `Vector3` with the three products; the step halving is an
`if`/`else` on `step & 1`, and the part's step is written before the
accumulation reads it back from the part. The angle step `GHOST_ANGLE_STEP`
is written `3.14159f / 64.0f`: retail holds 0.0490873456f (`0x0055534c`),
which is that quotient exactly, not the correctly rounded pi / 64 that
KrustyBike::ApplyStateDelta (`0x004933e0`) uses. The spelling is inferred
from the bits.

### TrackGameViewOwner::PickFollowedRacer

`0x004a9d20` (exact, 340/340); MPFollow.cpp tags it `//! codegen`.
`tries` is declared at the top of the random-pick branch, ahead of
`rand()`. Declared at the top of the function with the other counters, VC6
coalesces `last` with the zero register instead of `tries` (67/342, with
`mov ecx, [eax + 0x4a0]; test ecx, ecx` in the count loop); initialised
after the index computation it scores 147. The 0x87 record stores its id
before its request byte (329/340 the other way round). The random index
is `(int)((rand() * (1.0f / 32768.0f)) * count)`: with the parentheses VC6
applies the 1/32768 scale first, as retail does at `0x004a9db2`; without
them it multiplies by the count first (330/340). The sample spelled this as
a macro whose expansion carried the parentheses. All three are inferred
from the bytes. It uses the canonical iterator and keeps the race view
across `rand()` (`selectionView`), then reads its slot array, as retail
does ([the picker review](#followed-racer-selection)).

### TrackGameViewOwner::SetFollowedRacer

`0x004a9e80` (272 bytes), near miss: 259/272 strict, 272 bytes compiled, 77
of 78 instructions aligned, 1 instruction difference (re-measured
2026-12-07). MPFollow.cpp tags it `//! nonmatching`. One scheduling
difference: after the best-run ternary retail pushes the three arguments of
the first slot-50 call before the `fstp` into +0x760; VC6 here stores after
the first push. The best-of compare is the EventManager.cpp idiom (two
locals compared, the fields in the ternary arms; retail's `fld best; fld
run; fcompp` at `0x004a9e9f`). Retail reads `raceView` from `+0x34` afresh
at every use (`0x004a9f0d`, `0x004a9f1f`, `0x004a9f46`, `0x004a9f68`).
Forms tried, all leaving the `fstp` after the first push or moving the
compare or the stores instead:

- if/else, max-helper, local-result, int-zero, double-literal and
  statement-order forms; const-reference and by-value inline max helpers;
  the ternary on the locals, on const-reference aliases of the fields, or
  on the fields read directly; a `keep` local for the selected value;
  block-scoping the two locals; the /G6 and /ML profiles.
- An inline StartRole wrapper, a slots pointer local, a by-pointer BankRun
  helper, a reference alias of the racer, the zero store folded into an
  argument or as an int store, and bool/char/short/pointer/float types for
  the slot 50 arguments.
- Not a count effect: 64 extra file-scope typedefs, and 0..39 extra
  statements (diagnostic only) at the top, before the best-run locals,
  after the announcement or as dead locals. Statements between the call and
  the ball test, or removing the zero store, the ball test or the tail, move
  `previous` to another register.
- 2026-12-07: 1..11 dead stores in the join block (before or after the zero
  store) put the `fstp` first and every push after it, the wrong direction;
  216 spellings (the total as `+=` or either sum order, both local orders,
  four compare/arm spellings, zero as 0.0f/0/0.0, duration as 5.0f/5/5.0)
  stay at 259 or lower.
- Moving the picker into the unit (2026-12-07) left it at 259 with the same
  resolved digest.

2026-12-20 (R): `tools/register_web.py` finds every register on its own
partner (76 of 78 aligned); shift-normalised 0.978, all 10 jumps on
target. The 2 differing instructions are the join block's order, which the
forms above do not move. Confirmed.

### TrackGameViewOwner::AnnounceFollowedRacer

`0x004a9f90` is a `for` loop whose increment is the iterator call, with a
`continue` for the new racer itself.

## Reproduction

```bash
PYTHONPATH=. python tools/run_calibration.py --exe work/game/mcm2.exe --compiler vc6 --vc6-root "$VC6_ROOT"
```

The five cases are the `MPFollow.cpp` entries. Shared headers touched for this unit: `RaceView.h`
(`SendFollowedRacer`/`IgnoreCollisionsWith`, `EventKbScoreBoardView` (since
retired for `BonusObjectManager`), race
view +0xbc), `TrackGame.h` (ball fields +0x10a/+0x708, the method
declarations, view owner +0xac as an int/float union) and `BikeRace.h`
(`TagBallStateDelta`, `VcrFollowRecord`, the ball state's
float fields). The racer's slot 50 is KrustyBike::SetSpawnProtection
(KrustyBikeCore.h). An earlier view of it as 50 placeholder slots in `RaceView.h` flipped a register
choice in TrackGame slot 1 (`0x00520ab0`, header-content chaos; removing
`EventKbScoreBoardView` flipped it too), and the +0xac float on its own turned
the StatsOverlay race panel's `%d` (`0x0051a560`) into a float load.

## Followed-racer selection

`TrackGameViewOwner::PickFollowedRacer` selects the host's followed racer and
sends the selection to the network and optional replay recorder. It is strict
exact and lives in its unit,
[MPFollow.cpp](../src/krusty2/MPFollow.cpp), between `0x004a9d10`
and `0x004a9e80` as in retail. Original TU ownership and the semantic
class/method names remain provisional.

### Retail extent and callers

The hash-pinned retail body occupies **0x004a9d20 through 0x004a9e73**, inclusive:
**340 bytes**. All decoded branches stay within this extent; the sole `ret` is
at 0x004a9e73, followed by twelve alignment NOPs before 0x004a9e80. There is no
EH setup or indirect call in this function. The test independently checks all
six direct call sites:

| Site | Target | Boundary |
| --- | --- | --- |
| 0x004a9d54, 0x004a9d70 | 0x004204e0 | `BikeRace::NextBike(int*)` |
| 0x004a9da5 | 0x00534c1b | CRT `rand` |
| 0x004a9dbc | 0x00534a88 | CRT floating-to-integer conversion |
| 0x004a9e23 | 0x004ac830 | `NetworkInterface::Send` |
| 0x004a9e69 | 0x004e8720 | `VCRInterface::QueueRecord` |

The two existing production callers are `BikeRace::HandlePlayerLeft`
(0x00420590, 189 bytes; call at 0x0042062a) and `HandleMenuCancel`
(0x004526b0, 632 bytes including its switch tables; call at 0x004527ef).
The former replaces a departed followed racer; the menu exit path marks the
local racer out of the race before selecting a replacement. Both complete
emitted callers remain strict matches in the focused test.

### Iterator connection and dependencies

The picker's two iterator invocations call the canonical `BikeRace`
provider (the provisional `EventBikeRaceView` view they used to name has been
retired). This uses the same boundary already established in canonical
`MPFollow.cpp`; it does not establish complete equivalence between the
partial race/racer types. The [iterator evidence](BIKERACE.md#race-iterator-connections)
includes lifecycle, raw RTTI, layouts, full callers and returned-pointer
checks, including KrustyBike's separate secondary and virtual bases.

The focused test compiles the actual canonical TUs and requires full strict
matches for the 162-byte iterator, 145-byte `Send`, and 240-byte `QueueRecord`.
The new object imports these three methods, the existing `LpGame`, and
normal CRT `rand`, `_ftol` and `_fltused` symbols. It also emits the existing
42-byte compiler vector-constructor helper from the included declarations;
there is no new game implementation hidden in that helper, no initializer or
EH data, and no new storage provider. The standalone does not include the
canonical `MPFollow.cpp` implementation.

### Source correction and aggregate preservation

The original picker candidate was **346 bytes**, with **69** matching resolved
positions. It reloaded `owner->raceView` after `rand()`. Retail instead caches
that pointer and its racer count before `rand()`, then reads the slot array
through the cached pointer afterward. A scripted mutation at that boundary
demonstrated different selected racers. The corrected readable source uses a
local `selectionView`, preserving that read order. It is **342 bytes**, with
**67** matching resolved positions; this is a behavior correction, not a byte
match improvement. Ordinary CRT `rand()` is not claimed to mutate a race.

Since 2026-12-07 the picker is **strict exact (340/340)**. `tries` is declared
at the top of the random-pick branch, ahead of `rand()`, instead of with the
other counters at the top of the function, where VC6 coalesced `last` with
the zero register; the 0x87 record stores its id before its request byte.
Both forms are inferred from the bytes.

The recorded relocation-resolved picker fingerprints changed from
`a9d4a6f4f3770e957a5efa00ca26dcaffe88bbd5dd8cf8011f1f50d942f0f303` to
`458488750e4bac7e802c4cfedbd485c6a2abb98a503c88e044ab31a9f57a78fc` with the
saved-view correction, and to retail's own
`5c70a9181f293a0ff004748827a8f0a7adc07755374b4ec3e812573fadb3efe2` with the
exact match. `test_race_connections.py` documents both and preserves all
other partial fingerprints and its existing strict cases.

The private aggregate proof uses baseline `146bd261`. Before the saved-view
correction, all **six emitted functions and eleven nondebug sections** were
unchanged under the two iterator relocation-name replacements. After the
correction, only the picker function and its containing text section change;
the other **five functions and ten sections**, including their complete bytes,
flags and named relocations, remain identical. No filename-storage exception,
extent truncation, initializer suppression or EH omission is used. Reports
and reproducible scripts are in ignored `work/picker28/source-preservation.json`,
`check_extraction.py`, `correction-proof.json` and `check_correction.py`.
The extraction-only script documents the intermediate uncorrected extraction;
the correction script verifies the current source against the original baseline.

### Functional build review

Until it matched, the picker was a standalone sample admitted as
`reviewed-nonexact` in `config/game_build.json`; it now builds in its unit, and
the entry is gone. Before the game linked, the isolated authentic source link in
`build-w50v7g1v` compiled 217/217 translation units and reduced unresolved
names from 373 to 372: the picker name disappeared with no new missing symbol.
All 216 previously included production objects preserved their bytes and
relocation destinations under the separate contact/event connections.

The source is still a sample (strict exact since 2026-12-07). The native differential test compares
the complete separately compiled `/O2` candidate against the complete pinned
retail body in a private validation executable. The only patched instructions
are the six decoded direct-call operands; each original opcode and destination
is checked before replacement. The executable uses an unchanged extraction of
the canonical iterator, independently proved strict over all 162 bytes both
as a helper and in its real source TU, and the actual linked VC6 CRT conversion.
Random values, network send and replay queue behavior are scripted. The
production source never maps or dispatches into retail code.

**4,270 scenarios** compare complete initialized object/array storage, callback
order and arguments, racer and receiver identities, cursor outputs, masked FP
status, completion, C++ exceptions and native access violations. Coverage
includes zero/single/multiple players, AI and mode-4 iteration, blocked UI,
null slots/AI arrays, duplicate entries, host and replay gates, all four FP
rounding modes, and random values from 0 through 32767 including index edges.
The counting loop accepts only `outOfRace == 0`; the random retry loop skips
only `outOfRace == 1`. Values 2 and -1 are deliberately tested. Array storage
also accommodates the real iterator's load before its end-of-range check.

Mutation and exception cases cover every scripted boundary on representative
paths. They include changing the owner view across `rand()`, changing the saved
view's slots/count, setting all racer flags during random selection to exercise
the bounded retry, changing global/network/recorder pointers, and changing the
followed racer or replay flags during `Send`. The old chosen ID in the packet
and the newly read ID in `QueueRecord` are checked separately. Independent
outcome assertions cover zero/one/multiple-racer selection, wraparound, irregular
flags, ignored send/queue results, gates and the saved-view correction.

#### Packet initialization boundary

The packet is twelve bytes, but retail initializes only byte **+4** to zero
and DWORD **+8** to the followed racer's network ID. The other seven bytes are
unspecified stack contents. Production does not initialize them merely to
make a comparison pass. The initial `Send` observation reads only those five
defined bytes, while also checking the twelve-byte length and other arguments.
Ordinary replay observations apply the same mask. Additional cases make the
scripted `Send` initialize all twelve bytes to a distinct pattern and require
`QueueRecord` to observe that complete pattern through the same packet pointer.

These are finite dependency-boundary tests, not live network or replay-file
integration. They do not prove arbitrary corrupt counts/arrays safe, actual
concurrent races, real packet delivery, or equality of the seven unspecified
bytes. Deliberate invalid-pointer cases compare observed faults rather than
introducing recovery or cleanup absent from retail. Link, startup and racing
are separate completion gates.

With native `VC6_ROOT` and private `MCM2_EXE` configured:

```powershell
$env:PYTHONPATH = '.'
python -m unittest discover -s tests -p test_followed_racer_picker_behavior.py -v
python -m unittest discover -s tests -p test_race_connections.py -v
```
