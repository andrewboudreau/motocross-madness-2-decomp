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

`0x004a9d20` (exact, 340/340); FollowRacer.cpp tags it `//! codegen`.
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
does ([the picker review](FOLLOWED_RACER_PICKER.md)).

### TrackGameViewOwner::SetFollowedRacer

`0x004a9e80` (272 bytes), near miss: 259/272 strict, 272 bytes compiled, 77
of 78 instructions aligned, 1 instruction difference (re-measured
2026-12-07). FollowRacer.cpp tags it `//! nonmatching`. One scheduling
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

### TrackGameViewOwner::AnnounceFollowedRacer

`0x004a9f90` is a `for` loop whose increment is the iterator call, with a
`continue` for the new racer itself.

## Reproduction

```bash
PYTHONPATH=. python tools/run_calibration.py --exe work/game/mcm2.exe --compiler vc6 --vc6-root "$VC6_ROOT"
```

The five cases are the `FollowRacer.cpp` entries. Shared headers touched for this unit: `RaceView.h`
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
