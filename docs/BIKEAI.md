# BikeAI.cpp

`src/krusty2/BikeAI.cpp` reconstructs `D:\aardvark\VC\krusty2\BikeAI.cpp`
(`__FILE__` string `0x005678d4`; xrefs `0x00414847`, `0x0041486f`, `0x00416c36`).
Every function sits in retail order. Extent (strong inference):
`0x0040d070..0x00416e1f`, with the bounds summarised in
[MATCHING.md](MATCHING.md#wave-9-bikeai-slice):

* Bike.cpp's last function is Bike's slot 96 at `0x0040d030` (it ends at
  `0x0040d063`), and bikerace.cpp's first xref is `0x0041807d`. No other source
  path sorts between Bike.cpp and BikeAI.cpp.
* The `__FILE__` xrefs are the two `DebugCalloc` calls in `0x00414370` and the
  iterator's debug `new` in `0x00415640`, whose EH funclet is `0x00549916`.
* The file-static filter `0x00577ac0`, initialised by `0x0040d080`, is read and
  written only by `0x00413200`, a KrustyBike method that KrustyBike.cpp calls
  (`0x00496c27`). So the `$E` group at `0x0040d070` opens this unit.
* One Math3D.h constant set (`0x00414210..0x0041435b`) sits in the range. The next
  set (`0x00417350`) belongs to the unit that holds BikeCamera, so BikeCamera
  (`0x00416e20..`) is outside this file.

| Address | Function | Status |
| --- | --- | --- |
| `0x0040d070..0x0040d1f0` | static constructors, filter, `SafeNormalize` | exact |
| `0x0040d200` | `PredictPathMotion` (jump prediction along the path) | exact |
| `0x0040e370` | `PredictLanding` (ballistic landing) | exact |
| `0x0040e510` | `PathSteeringDirection` | exact (1935 of 1935 code bytes) |
| `0x0040eca0` | `SimulateLookAhead` (two-wheel look-ahead) | 1763 of 17585 |
| `0x00413160` | `Vec3::operator-=` (COMDAT emitted after `0x0040eca0`) | exact |
| `0x00413190` | `Vec3Magnitude` | exact |
| `0x00413200` | `KrustyBike::SimulateAIFrame` | 4073 of 4112 |
| `0x00414210..0x00414360` | Math3D vector constants and their atexit stubs | exact |
| `0x00414370` | `KrustyBike::UpdateAIRacingLine` | 792 of 4802 |
| `0x00415640` | `QuerySegmentObstacles` | 6063 of 6112 |

`0x00413200` and `0x00414370` are KrustyBike members placed in this unit's code:
the first reads and writes the file-static filter `0x00577ac0`, the second holds the
unit's `__FILE__` xrefs, and the two bracket the unit's Math3D vector set.
KrustyBike.cpp calls them from slot 49 (`0x00496c27`) and slot 63 (`0x004924c0`).
Names are provisional (tier 3); the arithmetic of PredictPathMotion, PredictLanding
and SimulateLookAhead is decoded from the bytes (tier 1).

## Behaviour before bytes

Where a better-scoring form rounds differently from retail, the unit keeps the
form that follows retail behaviour. "The sample" below is the earlier
matching copy of the four near misses, which used the other forms:

* `0x0040eca0`: every dot product is `BikeAILookDot`, retail's `(x + y) + z`
  grouping. The sample's Math3D `DotProduct` sums `(x + z) + y`, which rounds
  differently when every add rounds to 24 bits (`tools/emu_cases/kb_look_ahead.py` at
  control word `0x007f`: 139 of 200 runs differed). The sample form scored 1542 strict;
  the unit's form scored 1479 with the same arithmetic (1742 since the drag and `up` forms below). `BikeAILookDot` is an `inline` function: its two
  out-of-line calls are retail's `0x0040ae30` (same body as `Vec3DotCall`).
* `0x00413200`: the force smoother takes `(smoother, target, dt)` and reads the time
  constant first, so the target is spilled to a float slot as retail does. With
  `(dt, target)` it stayed in a register and `smoothedForwardAccel` was one ulp off
  (`tools/emu_cases/kb_ai_step.py`: 20 of 100 cases at `0x027f`). This form also scores
  higher (2153 against 2044). The frame-layout forms under
  [SimulateAIFrame](#simulateaiframe) (the lean
  as `aiInput.y`, the named suspension scale, the placement vectors in the hit block,
  `ClampSubStepsOnCrash` in both arms) take it to 4073.
* `0x00414370`: the linked copy's body. It declares the trick delay as a plain
  uninitialised `float` next to `int difficulty`; VC6 gives both the same frame slot,
  so outside free roam the delay reads the difficulty's bits as retail does
  (`kb_ai_racing_line`). The sample spelled that out with a union, which behaves the
  same but scores 775 in this body; the plain locals score 782 and are the more
  likely original (an uninitialised read, not a deliberate pun). The kind 1/5 stores go
  through a `path` pointer, and the point loops are `for` loops with a leading count
  break. The sample's body scored 645.

The vegetation patches in `0x00415640` are called through `Vegetation`
(`src/krusty2/Vegetation.h`, `0x00457080`/`0x004570a0`) directly; the
quadtree object is the vegetation's first base. The call views of the out-of-line
Vec3 constructor (`Vec3Call`, Vec3Call.h, `0x00404e60`) and of `operator*(const Vec3&,
float)` (`BikeAIVec3Scale`, `0x005015b0`) stay declarations; `config/game_build.json`
links them to the real definitions, and the five obstacle debug segments to
`BikeRaceDebugState.cpp`'s `Vector3` arrays.

Emu cases, all against the unit (`tools/emu_diff.py CASE`, 400 runs each):
`kb_ai_racing_line`, `kb_ai_step`, `kb_look_ahead`, `kb_path_steering` and
`kb_query_segment_obstacles` 0 mismatches; `kb_simulate_look_ahead` 1, case 130 at
0x27f, which retail and the candidate both run to the 20M instruction limit with the
shorter call log a prefix of the longer (emu_diff counts that run as the summary's one
retail fault; the former bring-up gave the same).

```bash
python tools/run_physics_samples.py --strict   --source src/krusty2/BikeAI.cpp   --vc6-root "$VC6_ROOT" --exe "$MCM2_EXE"
```

## Functions

### File statics

Five statics with an empty constructor: their `$E` initializers are a jmp to a
bare ret (`0x0040d0c0`, `0x0040d0e0` and `0x0040d100` before SafeNormalize,
`0x0040d1e0` after it, and `0x00414350` after the Math3D set). Their addresses never
appear in the code, so their type and identity are unknown; `Vec3`, whose user
constructor is empty, gives the same initializers. The speed table
`g_BikeAISpeedTable_00566f74` holds the three initialised rows of retail's .data
(tier 1).

### PredictPathMotion

`0x0040d200` (4464 bytes) is exact. Its frame needed `normal` at function scope
(inside the loop body VC6 packs it into `dir`'s slot) and the done-block flat speed
reusing `flatSpeed`. Three source forms place the last instructions
([OPERAND_ORDER.md](compiler/OPERAND_ORDER.md#3-redundant-parentheses-around-a-product)):

* BikeAISegmentLength brackets x*x and y*y. With the x*x pair VC6 emits the store
  before the length (`seg.y = 0` here, the named copy's z in PathSteeringDirection)
  after the x*x product, as retail does at all four segment sites. The y*y pair is
  for PathSteeringDirection's walk (below); here seg.y is 0 and VC6 folds the y*y
  term. The takeoff-speed and nearest-point sites need BikeAILength's plain form;
  one helper for all sites loses the frame slot of the takeoff-speed site.
* BikeAIDotZ sums (y + x) + z with y*y bracketed, which puts the ground-branch
  `simPos.y = ground.y` store after the z*z product, as retail does; without the
  bracket the store is issued before the first faddp.
* Before the loop the segment (single-point path) and the direction are taken from
  `simPos` rather than from `pos` (the loop does the same), which gives simPos.z an
  earlier leaf so `simPos += dt * simVel` loads the product's z first
  (`fld t.z; fadd simPos.z`).

Tried without effect on those spots: the parentheses on BikeAILength at the other
sites, by-value/pointer helpers with the plain body, the declaration and
constructor forms of simPos, ground and target, and 96 forms of `simPos += dt *
simVel; simPos.y += gravity * halfDtSq; simVel.y += gravity * dt` (operator order,
parentheses, written-out sums).

When the takeoff has no flat speed, `sinA` and `secA` stay unset and the jump's
target speed is computed from them anyway, as in retail.

### Call views

`Vec3Call` and `BikeAIVec3Scale` are declared, not defined (see
[Behaviour before bytes](#behaviour-before-bytes)), so VC6 calls the out-of-line
constructor `0x00404e60` and `operator*` `0x005015b0` where retail does. The inline
length and normalise helpers call them, and the dot product `0x0040ae30`
(`Vec3DotCall`), the same way: `BikeAINormalize` (Vec3Normalize `0x005087b0` written
inline) in PredictPathMotion, `BikeAILengthCall` in SimulateLookAhead and
QuerySegmentObstacles, and `BikeAINormalizeSV`, `BikeAINormalizeVS` and
`BikeAINormalizeScaleCall` in QuerySegmentObstacles. The SV and VS forms differ
only in the order of the products (`invLen * v.x`, `v.x * invLen`).

### PathSteeringDirection

0x0040e510 (AI path steering direction): EXACT, 1935/1935 code bytes.  Retail's
1936th byte (0x0040ec9f) is the nop that aligns 0x0040eca0, not part of the function.
The fourth argument is the bike's speed, which SimulateLookAhead pushes as a float;
the function never reads it.
What it took, in the order found:
 * The walk along the path uses its own index (`index = best`): with one variable
   for the nearest search and the walk, VC6 swaps esi/edi against retail (path in
   esi, index in edi).
 * The three perpendiculars are built component-wise (`perp.x = seg.z; perp.y = 0;
   perp.z = -seg.x; perp = SafeNormalize(perp)`) as in 0x0040d200, and one `perp` at
   the enclosing scope serves both intersection blocks and the final shift (retail's
   +0x14; block-local perps 1865, hoisting one 1872).
 * The final step is written per component with the parameter assigned in the first
   product (`step.x = (t = ahead / len + bestT) * seg.x; step.y = t * seg.y; ...`):
   retail keeps the sum on the FPU stack for x (`fst t; fmul x`) and reloads t for y
   and z.  `t = ahead / len + bestT; target = path->points[index] + seg * t;`
   compiles to the same bytes; `seg * (t = ...)` keeps t on the stack for all three.
 * ONE segment vector for the whole function (1884 -> 1925).  Retail keeps the
   single-point tail's flattened direction (0x0040ebdc..) in the slot of the walk's
   segment (+0x20) and the operator- temporaries in the next one (+0x2c); a separate
   `Vec3 toFirst` in the tail is packed into the dead `pos` argument instead and
   leaves `seg` three references short, so VC6's use-density sort swaps the two
   slots.  Declaring `seg` at function scope and reusing it in the tail gives
   retail's frame everywhere.  This is the same lever as SoultreeObject::SetAxesIn
   (0x004fc050): two named struct values with disjoint lives in one retail slot are
   one reused variable.  Diagnostic that pointed at it: three extra reads of `seg`
   after the walk flip the layout to retail's, one does not.
 * The walk's segment length sums `((x*x) + (y*y)) + z*z` (BikeAISegmentLength,
   1925 -> 1933): with the frame right, the redundant parentheses around y*y make
   VC6 load the y product before the x product, as retail does at both walk sites
   (`(x*x + (y*y)) + z*z` does the same; `((x*x) + y*y) + z*z` loads x first, the
   flat sum and BikeAILength lose 13-31 bytes).  0x0040d200 is unaffected (its
   seg.y is 0 and the term folds) and stays exact.
 * `seg.y = 0.0f` after each neighbour-segment difference (1933 -> 1935): the
   segment is flattened before the 2D perpendicular and intersection, as the tail
   and 0x0040d200 do.  The store is dead (IntersectLines reads x and z only) and
   emits nothing, but it creates seg.y's x87 leaf before `t`'s (first referenced as
   `&t` in the same block), so the step's y product loads t first like its z product
   (docs/compiler/OPERAND_ORDER.md 1.2).  The first block's store alone is enough; the
   second is kept for symmetry.  `perp.y = seg.y * 0.0f` (VC6 folds the product) and
   `seg.y = 0.0f; perp.y = seg.y;` give the same bytes.  Evidence tier: the store
   is an inference from the leaf order, not something retail's bytes show directly.
Forms that did not move the y product or the frame before these (all 1884): operand
order and store order of the step rows, the step declaration's position, a dead
`seg.y = 0` after the walk's differences, component-wise differences (worse), walk
lengths written out in the body, by-value or by-pointer length helpers, `seg` read
through a reference, member operators, a separate walk `dir`, block-local segments,
all 24 declaration orders of the Vec3 locals, the nearest-point loop reusing `seg`
(identical code), `Vec3 seg(0.0f, 0.0f, 0.0f)`; block-scoped `t` locals lose 630
bytes; the single-point tail written first lays the code out differently (120).
`perp * side` through an inline with a named result gives the final sum's slots but
swaps its operands (1888 before the reuse).  Declaring bestT before best fixed the
immediate store of bestT = 0.

### SimulateLookAhead

0x0040eca0 (17585 bytes, look-ahead simulation of the two wheels): the whole
function is reconstructed; 1751 strict, aligned 3658 of 3966, census score 0.532, frame
0x954 vs 0x93c (see the frame notes below). It makes retail's 132 calls, in retail's order
but for the end site's two (2026-12-07).

The lean step (2026-12-07): the side axis's lean names the scaled
acceleration, `Vec3 step = acc * dt;`, and adds it last, `Vec3 lean = sideV * 4.0f *
maxTime + step;`.  Retail writes that product to a 12-byte slot of its own
(0x0041299a..0x004129bc), not back over acc (where SafeNormalize's result went,
0x0041292b), and at 0x00412a44 loads step.z before the product's z, the order VC6 gives
when step is the right operand.  With the extra declaration the inline budget runs out
where retail's does up to the end site: the sum expands at 0x00412a9c with the
constructor called and the component-wise scale calls the constructor at 0x00412b08.
The end site `sideF * frontS + front` still differs: retail expands it with two
constructor calls (0x00412e23/0x00412e79), and the candidate calls `operator*`
0x005015b0 and `operator+` 0x00421cb0 there (+0x4154/+0x4165).
Census 0.522 -> 0.532, aligned 3613 -> 3658, strict 1763 -> 1751; step's slot grows the
frame 0x948 -> 0x954.  Emu kb_look_ahead and kb_simulate_look_ahead (800 runs at each of
0x27f and 0x7f): 1 of 1600 differs in each, the same input as in the base build (cases
482 and 130 at 0x27f), where both bodies stop at the 20M instruction limit and the
candidate's call log (48680 and 33345 calls) is a prefix of retail's (48713 and 33346)
([MATCHING.md](MATCHING.md#nonexact-behaviour-proof)); that limit run is each summary's one "retail
fault", since emu_diff counts every run that does not return.  Measured and not kept: `step + sideV * 4.0f *
maxTime` (0.532, aligned 3655: VC6 loads the product first; naming the turn term as
well gives the same bytes), `acc = acc * dt` kept with the turn named (0.522, retail's
calls but the product stored back over acc), a
copy of acc scaled in place (0.500), the single statement `acc * dt + sideV * 4.0f *
maxTime` (0.499: the budget moves from call 33), and the sum built component-wise in a
constructed Vec3 (0.518 with acc scaled in place, 130 calls; 0.506 with step named).

Earlier state: the TerrainVec3 -> Vec3 fold (2026-11-30) moved it from 1742
(aligned 3655, 132 calls) to 1763 with 131 calls: Terrain.h no longer declares its own
operator set, which moves where the inline budget runs out, and the call sequence now
differs at indices 104 and 115 (retail calls the constructor twice at each; the build
calls `operator+`, and `operator*` then `operator+`).  The reciprocal `operator/` is not
the cause (the plain-division form gives the same 1763).  The 0x00411dbc site is written
`vF += shared - fwd * aF` (`vF = vF + (shared - fwd * aF)` makes one more call, frame 0x944, the
same 1479 strict; emu kb_look_ahead 0/400).  Before the lean step above, the build made 131
calls against retail's 132, and the sequence differed at two sites.  At index 104
(0x00412a9c/0x00412b08) retail calls the out-of-line constructor twice where the build called
operator+; the lean step closed that site.  At index 115 (0x00412e23/0x00412e79) retail inlines
`sideF * frontS + front` with two out-of-line constructor calls, and the candidate still calls
0x005015b0 and operator+.  Tried at that site before the lean step, and worse or no better:
`front + sideF * frontS` (1466), `frontS * sideF + front` (1480, same calls), `contact = front;
contact += ...` (1405), a named product temporary (1479) and no named `contact` (1508 but 131
calls: an earlier site changes); writing vR or fwd component-wise moves earlier sites, so the
budget is not consumed in source order.  This function exhausts VC6's per-function inline
budget: the first part expands every Vec3 operator, from 0x00410d00 the operators
are expanded but their constructor is the out-of-line 0x00404e60, and in the
epilogue whole operators are called (0x00428090, 0x00421cb0, 0x00421d00,
0x005015b0, 0x00413160).  Natural Math3D operators reproduce that pattern; the
budget is consumed per inline expansion, so `right` and the start-up cross product
are written out component-wise (a CrossProduct call there moves the switch-over
points too early).  The loop's `right` cross is built in the named copy `rearCross`
and assigned whole (aligned 3737 -> 3760 of 3966 retail instructions); `right = Vec3(...)`
(3723), a constructed named copy (3722) and `right = CrossProduct(fwd, normalR)`
(3686) do not.  Every dot product is BikeAILookDot, retail's (x + y) + z grouping
(behaviour at 24-bit; it also raised the linked masked score 0.954 -> 0.957); swapping
its arguments is inert at every site.  The same
named copy at dir2's double cross, the loop's flat right, both dir2 rebuilds and sideV's
inner cross loses (3485..3728).  Written-out dots at sideDotF: 3737 (inline budget).  The loop-head drag (2026-11-29, 1479 -> 1511 strict, aligned 3647 -> 3667): retail
subtracts zeros at 0x0040f5fb (`fld 0.0 ; fld force.x ; fsub st(1)` for x, an immediate
zero stored to a slot and read back by `fsub` for y and z, rear slots 0x524..0x52c and
front 0x554..0x55c).  That is what VC6 emits for `accR -= vR * drag` with a
`float drag = 0.0f` local: the zero propagates only after the products are formed, so
the subtractions stay.  A literal `vR * 0.0f`, a `Vec3(0, 0, 0)` drag (the old form) and
named zero temporaries fold completely; `Vec3(0, 0, 0) * dt` keeps y and z as x87
stores and loses three calls (1436); a named `rearDrag = vR * drag` (1366) or a
component-wise `Vec3(vR.x * drag, ...)` (1615, frame 0x948, aligned 3679) keep the
pattern but move the budget or the frame; `rearDrag = vR; rearDrag *= drag` scores 2281
strict but stores the dead copy that retail does not.  The forces are cleared
`frontForce.x = frontForce.y = frontForce.z = 0.0f` then the rear (retail's z, y, x
stores, front first); constructing them costs constructor expansions and moves the
call sequence at index 104.
The start-up `up` (1511 -> 1742): with the drag fixed, `up` set up inside the `!side`
arm (`if (!side) { Vec3 up; up = Vec3(0, 0, 0); up.y = 1; sideV = ...; } else sideV
= *side;`) gives retail's call sequence up to the one end site (before the drag fix
the same arm lost 111 aligned instructions).  Retail still loads up.x/up.z from an
integer copy of the zero temporary (0x0040edf1..0x0040ee42) where VC6 folds them;
`Vec3(0.0f)` (1785 strict, a call moves at index 105), a named zero copied into `up`
(1742), an inline zero-returning helper (1742 or 1873 with one call fewer), `up[1]`
indexing, either branch order and `CrossProduct(up, fwd)` through the inline
reference helpers (1559..1597: three to four more constructor calls; still folded) do
not reproduce it.
Remaining differences: those two `up` components, the order of a few temporaries and
stores (0x00412883) and the frame (0x954 vs 0x93c since the lean step; 0x948 before).

The game reads (race kind, tree collision, object root, difficulty, race mode) go
through the complete TrackGame class, with no view cast: aligned 3731 of 3966, frame
0x968 vs 0x93c (the cast views gave 3402); 3740 with dir2's double cross in the
BikeAICrossCtor form, 3739 (1542 strict) with x + (y + z) penetration dots.  The read's member-path depth moves the
inline switch-over although the global loads are identical: a flat member of a plain
struct pointer gives 3760, a one-level nested member 3402 (frame 0x978), the complete
two-level TrackGame path 3731 (the 0x00410d00 `aim = fwd +- right` site inlines one more
constructor and the end site 0x00412e79 then calls operator+).

Frame (tools/frame_layout.py after aba3ceb7; the earlier 0x95c reading is superseded):
retail's 0x93c holds xf as a full Matrix4 at +0x568 (identity written in the prologue)
and, just above it, the end site's single-use return buffers (CrossProduct at
0x00412b37, operator- at 0x00412eb2).  Declaring the four post-loop ground/normal
vectors at function scope gives 0x938 with every temporary region at retail's offset
except that 12-byte slot, but the loop's copy-initialisations become assignments and
the inline switch-over moves (aligned 3631).  A bare block around the post-loop
section (groundF..`back -= pen * normalR`) gives 0x92c, or 0x938 with groundF at
function scope, with identical code; neither gains a strict byte because the ~100
locals still sort in a different use-count order (front +0x54 vs +0x50, normalF +0x80
vs +0x70, ...), so neither is kept.  A typedef-prefix scan (k = 0..63 extra
declarations) is inert (3731 throughout).

Other details. Both PredictPathMotion calls pass 0.05f as the sixth argument
(retail pushes `0x3d4ccccd` at +0x5cd and +0x3951). With no side axis given, the
start-up side axis crosses with fwd a second time before SafeNormalize
(`0x0040ee7c`). The side axis's lean scales component-wise with the unrounded
reciprocal (`0x00412aa1`). The `(x + y) + z` dot sites are sideDotF (`0x0040fc3f`),
the penetration (`0x0040fcf0`), vn (`0x0040fd22`) and the lateral dots
(`0x0041116c`); where a dot is itself a term of a sum, VC6 merges BikeAILookDot's
top-level add into that sum, so the call site brackets the dot (lateralAccel).
dir2's double cross is BikeAICrossCtor at both levels, the `Vec3(x, y, z)`
constructor form with every product bracketed: 1479 strict and aligned 3740
against 1432 / 3731 for Math3D CrossProduct at both levels; either level alone
gives 1472 / 3665.

Not taken (W7 check, 2026-12-08; base 1751 strict, census 0.532, aligned 3658):
`Vec3 sideF = sideV;` before `right = SafeNormalize(right);` (the first sweep's
SWAP213) gives 1569 strict and 0.5338, the side test inverted to `if (side)`
(INVE499) 1600 and 0.5321, both 1569 and 0.5343; the order and shape checks find
nothing to anchor at retail's bytes, and the calls stay retail's 132 (130 in retail's
order, the end site's two apart). A 200-variant sweep (`tools/mutation_search.py
0x0040eca0 --kinds declplace,swap,fold,introduce --budget 200 --max-sites 80 -j 2`,
the 80 sites nearest the divergences, lines 612..866) finds 0.5338 at best (aligned
3668, 1576 strict) from the same swap and four other unanchored copies and products,
and no edit that keeps the strict bytes and raises the score; 125 of its variants are
contradicted at retail's bytes.

2026-12-20: a typedef-prefix scan (k = 0..63 typedefs ahead of the unit,
`tools/sweep_variants.py`, 64 compiles) is flat at 1751/17585; shift score
0.390 (census 0.532), so no code shift hides a gain. The inline boundary at
the end site (two out-of-line Vec3 constructor calls) stays the first
structural difference. A loop-close scan finds one backward branch fewer in
ours: retail closes the step loop with `jne` straight to its top
(+0x3f5f), where ours reloads ebx on the back edge (`mov ebx, [esp + 0x990]`
+0x3f46) and so needs `je` past a `jmp` back. That is a register carried
round the loop, not a loop form, so no loop spelling was compiled.

### Vec3Magnitude

`0x00413190` (106 bytes) is exact, matched as a plain function. BikeAILength, used in
PredictPathMotion, PathSteeringDirection, SimulateAIFrame and QuerySegmentObstacles,
has the same body. Retail's `0x00413190` sits after `0x0040eca0`, which is where VC6
emitted the COMDAT when that 17 KB function ran out of inline budget, so in the
original source it is very likely one inline function used in both places.

### SimulateAIFrame

`0x00413200` (4112 bytes): 4073 strict and the same size, 1115 of 1120
instructions aligned. Every call, constant and branch matches, and so do the 0x74
frame and every slot. Left: the ground-branch lean clamp keeps the lean on the FPU
stack (`fld st(0)` ... `fstp st(0)`) where retail stores it and reloads it for the
-1 test; the angular-velocity sum scales the cross's y and z rows with the scalar
loaded second (retail first); and the rear lever's x row loads `[edi+8]` first
(retail `[ebp+4]`).

Shapes that give retail's code (654 -> 2044 strict, with a 4114-byte candidate at
the time):

* the crash flag +0x464 as a `?:` (retail `mov eax, 1` / `xor eax, eax` and one
  store);
* airborneOut as an unsigned char (retail zero-extends it with `and ecx, 0xff` for
  slot 71);
* the travel argument written as `-lookAheadFrontTravel` twice (retail keeps the
  negated value with `fst` and scales with `fld st(0); fmul mem`);
* `if (!airborne)` first for +0x5a4 (retail's branch layout);
* the ground-branch lean clamp written on the assignment `(aiInput.y = pitch) > 1.0f`;
* `float height = position.y;` before BIKEAI_ABS (retail loads it once and fchs's
  it);
* the value-returning smoother BikeAISmoothValue: retail reads the time constant
  before the step is clamped and stores the result straight from the smoother. With
  the target before dt, retail loads dt first and spills the target to a float
  slot, so at 53-bit precision the target is rounded to float
  ([Behaviour before bytes](#behaviour-before-bytes));
* `up` assigned before `fwd`, and the lever cross products naming one operand as the
  member and one through the pointer: VC6 loads the newer leaf first
  ([OPERAND_ORDER.md](compiler/OPERAND_ORDER.md#12-the-leaf-age-rule));
* the gearbox timer as an inline taking dt (`fld dt; fsubr`, BikeAITickGearTimer);
* the lean filter's step as `step = tc; if (dt < step) step = dt` (tc loaded first,
  BikeAIFilterStep);
* the gearbox's one-byte drive-cut argument (retail pushes eax unmasked; the
  unsigned char declaration keeps the former bool call's complete emission);
* BikeAIDot with the x/y pair grouped (retail sums y*y' + x*x' first, then z*z');
* `(controlInput.y + 1) + 1` through a named temporary (one expression folds to
  + 2.0).

Frame layout (2153 -> 4073, all inferred from the bytes):

* The lean is the y of a Vec3 (aiInput) that the AI branch zeroes and copies into
  steer: retail stores the lean at +4 of the 12-byte slot whose zeros are copied
  into steer, so it is most likely not a lone float. aiInput = Vec3(0.0f) (retail
  copies z, y, x) with the two landing dot products as BikeAIDot(bodyForward,
  predictedLandingNormal) (2321 / 4045).
* The suspension scale is a named ShockVec3 passed to ClampAndStep (retail builds it
  in its own 12-byte slot; the temporary went elsewhere), and the hit block declares
  all three placement vectors with `Vec3 start = position;` at function scope.
  These remove the disp32 of the old slot-11 address that shifted everything from
  +0x167 (3990).
* `Vec3 moved; moved = position - start;` (3928 -> 3990 with the previous item) and
  the rear lever's cross as Math3D CrossProduct (4031), member operands
  bodyForward/bodyUp in the angular-velocity sum (4039).
* ClampSubStepsOnCrash written in both non-crashed arms (VC6 tail-merges the two
  calls, no code change): the extra use of `steps` gives retail's scalar slot order
  steps, impact, steerDiff, airborneOut (4045 -> 4073). A probe showed exactly one
  more static use of `steps` is needed; `steps = ResolveSubstepCollisions(steps)`
  (the Vehicle step's form) also fixes the order but stores the result (3297).

Ruled out at 4039..4073: other clamp spellings (`aiInput.y = pitch;` then an
if-chain, BikeAIClampUnit, the assignment in both tests, no `else`: 1245..4073, the
size changes to 4110 for most; also a braced else, `!(aiInput.y >= -1.0f)` and
`aiInput[1]` in the tests 4073, `aiInput[1]` in the assignment 3983, a `float&` or
`float*` alias of the lean 3973, `-1.0f > aiInput.y` 1293, `pitch > 1.0f` 1245,
`double pitch` worse); the 256 pointer/member combinations of the four crosses and
the 64 product groupings at each (max reached); a named side vector, `-=`, a named
roll scalar, `angularVelocity.x * Cross` or `+ Cross(up, fwd)` for the sum
(286..4039); the aiInput zero as component stores, chained or
`steer = aiInput = ...` (3908..3961); travel or moved at the top,
`float travel = -lookAheadFrontTravel` (3911..3918); end forms
`+= position - start` and `start = position - start` (3108, 3635); `int steps = 0;`
early clears, `if (steps > 0)` around the collision call (574..4039); declaration
order of steps, impact, start, the placement vectors and airborneOut (no change);
testing `airborne` instead of airborneOut after the store (no change).

2026-12-20: a typedef-prefix scan (k = 0..63 typedefs ahead of the unit,
`tools/sweep_variants.py`, 64 compiles) is flat at 4073/4112; shift score
0.982 (census 0.992). The one-instruction gap (the lean kept on the x87 stack)
is operand form; nothing new.

### UpdateAIRacingLine

`0x00414370` (4802 bytes): 792 strict, candidate 4765 bytes. VC6 reloads the
terrain after the roam target's x store and keeps `statusNode->nextGate` in edi
where retail reloads it. The other differences are listed below and in
[NONEXACT.md](NONEXACT.md#bikeaicpp).

Shapes:

* Retail's race-kind test lays out the default (free-roam) block first, then kinds
  1/5, then 2/3, which the nested `kind != 3 && kind != 2` form reproduces (a switch
  builds a jump table).
* The trick search needs the `for` form (a do/while is rotated, with the first
  division folded to `* 0.2`). BikeAIRandUnit returns a float so that a later scale
  factor is not folded into the 1/32768 (KrustyBike.cpp's KbRandUnit has the same
  body).
* roamTarget is a Vec3: retail copies it into the racing line with one struct copy
  and builds `roamTarget - position` as a vector temporary (component-wise floats:
  1052 aligned, Vec3: 1076).
* The random roam direction is written x, z, then y (retail's zero store follows the
  second rand call; 1049 -> 1052 aligned of 1302).
* The roam offset is the function-scope `dir` that the finished-bike branch later
  fills through SegmentDirection: retail keeps the offset's stores because that slot
  (esp+0x34) is address-taken (505 -> 662 strict, 1076 -> 1082 aligned; a separate
  roamOffset at function scope 505, reusing `a` 629, `c` 624).
* The off-track (kinds 2/3) loop measures `aiPath.points[0]`, not `points[i]`:
  retail reads the fixed +0x844/+0x848/+0x84c fields, and the loop runs once, so the
  behaviour is the same. The length is BikeAISquareMagnitude's (x + y) + z.
* The trick delay that outside free roam is read unset holds the difficulty's bits
  ([Behaviour before bytes](#behaviour-before-bytes)); retail loads them with
  `fld [esp+0x20]`: 0.0 for difficulty 0, else a denormal just above 0, which keeps
  a trick timer of exactly 0 counting up for a frame.

Left besides the terrain reload (ours +0x1f5):

* In the kinds 2/3 arms VC6 clears ebp (ours +0xad2) for the zero tests and
  stores and folds the count to immediates. Retail tests with `test`, stores
  immediate zeros and holds the count 1 in ebp (`mov ebp, 1`, retail +0xc67).
* Retail re-reads statusNode after the point stores (+0x667, +0x7e8, +0x8a4),
  where VC6 keeps it in a register.

The inline normalise's `invLen * dir.y` (+0x153) and the avoidNearOnly store
from the zero register after the loop (retail +0x96c) are retail's. Writing
the gate tail after the loop with gotos compiles to identical code: the block
order comes from the flow graph.

Tried in earlier states: declaring difficulty with the other locals, or kind as
well, or splitting kind's declaration leaves edi and 394 strict; reading difficulty
after kind gives 237; a switch for the free-roam trick delay loses 2 aligned
instructions and the edi piece stays.

2026-12-07 (`tools/match_one.py`: strict bytes, aligned instructions of
1302, instruction diffs). Start 782 / 1190 / 112, now 792 / 1192 / 110 with two forms:

* The re-picked roam target is stored x, z, then y = 0, the order the same branch
  writes `dir` in (782 -> 792 strict). Retail's y store sits inside the z product.
* The finished bike's run-up arm stores `aiPath.count = 1` directly, as the free-roam
  arm does; the gate lines keep `path->count`. Through the pointer the store may alias
  `bodyForward`, so VC6 loads it after the count and y stores; stored directly, the
  load moves above them and the arm is retail's instruction for instruction
  (1190 -> 1192 aligned).

Not kept:

* `Terrain* ground = terrain;` for the roam target: 1493 strict but 1179 aligned
  (123 diffs). The strict gain is only the 6-byte reload below going away; VC6 loads
  the terrain into edi at +0xe9 (retail: eax at +0x18b) and the gate tail's `gate`
  then shares edi. `const float& cell = terrain->gridCellSize` 1416 / 1414 strict,
  `float cell` 502 / 505 (either y order).
* The gate tail's dot through `GateCenter(statusNode->nextGate)`: 706..710 strict,
  about 1163 aligned (difficulty moves into ebp, zero into edi); with the
  `path->points[0]` form below 330.
* `path->points[0]` for the 3-point line's first point (both gate directions): 834
  strict, 139 diffs.
* A union of `difficulty` and `trickDelay`: 785 (inert or worse in every combination).
* `aiPath.points[0].x = roamTarget.x; ...` for the kept roam target: 829 strict,
  1182 aligned. Run-up arm stores in y, x, z, count order: 826 / 1191 (the count store
  moves). A 384-variant sweep over the roam order, the kept-target copy, the run-up
  order, the count spelling and the dot spelling found nothing above 1192 aligned.

Diagnosis (strong inference): the first size difference is at +0x1f5, where the
candidate reloads `terrain` (`mov eax, [esi+0x1f4]`) after the roam target's x store
and retail keeps eax. Small probes with the same members, the inline normalise, the
memset of `aiPath` and a `path` pointer all keep eax. In the function, cutting either
the kind 2/3 code or the kind 1/5 code alone keeps the reload; cutting both removes it.
The reload is a whole-function register-pressure decision, not the roam block's
spelling.

2026-12-20: a typedef-prefix scan (k = 0..63 typedefs ahead of the unit,
`tools/sweep_variants.py`, 64 compiles) is flat at 792/4802; shift score 0.908
(census 0.922). The constant-register difference (ebp cleared against retail's
`mov ebp, 1`) is the ZERO_REGISTER choice; nothing new.

### QuerySegmentObstacles

0x00415640 (6111 bytes plus one byte of nop padding, obstacle query along a
segment): 6063/6112 strict positions.  Control flow, calls, constants, every
instruction's schedule and the 0x1ec frame size match.  Left: the order of the
one-use operator temporaries above +0x100 in the frame (offset, the dn * k / dn * 10
/ dn * push temporaries of both owner branches, the segment-length temporaries, the
vegetation position and the outPoint temporary): retail keeps the vegetation `p`
alone and lets the outPoint temporary share the step / normalise slots; here `p`
shares the early normalise temporaries.  The start-up zero vectors are a local
cleared with a chained `zero.x = zero.y = zero.z = 0.0f` (stores z, y, x like
retail; 6059 -> 6063 over `Vec3(0, 0, 0)`, which stores x first).
Tried without effect on those: `k * d` / `10.0f * d` / `push * d` in each of the
six update statements (64 combinations, identical code), parenthesised, integer,
named-local, per-block local and negated zero vectors; `p` and the outPoint
temporary at function scope instead of block scope, a named `v` in the segment-
length blocks and an inline `*outPush += Vec3Call(...)` instead of the named
step (32-variant sweep: function-scope `p` 6051, function-scope outPoint
temporary worse, the others identical).
0..17 dead initialised int locals at the top change nothing; nor do the single-value
`Vec3(0.0f)` zero (same z, y, x stores as the chained form) or block versus function
scope for the `p` and the operator temporaries' named copies.
Frame symbols (/FAs): retail orders the address-taken block locals `tmp`, `v`, `v`,
`p` where VC6 gives `p`, `v`, `v`, `tmp`, and the six one-use `d * k`/`d * 10`/`d * push`
results plus `offset` come out in another permutation.  One at a time (after
RunSteps): `p` in the vegetation loop body, its hit block, the vegetation block,
the quadtree block or before the object loop, the outPush step or one `zero` at
function scope, and either `v` there, all leave 6063; both `v`s at function scope give
5919, both `zero`s 5924, `tmp` at function or quadtree-block scope 6005.
Seventh pass: `*outPoint = acc - offset` through the inline Math3D operator 5727
(inline budget moves early code); a declared-only by-value `Vec3 BikeAIVec3Sub(const
Vec3&, const Vec3&)` bound to 0x00421d00, with or without the block, gives identical
bytes (6063): the outPoint temporary's slot is not a spelling effect of the call.
Source forms that mattered: unsigned char type-id statics with an unsigned compare
(`mov bl, 0xff`); the max/min helpers with by-value arguments, BikeAIMax and the
reversed compares BikeAIMaxR and BikeAIMinR (retail's four bounds of the query box,
`0x00415c8f..0x00415cb5`, need the two comparison spellings, with the arguments
swapped in the call); the squared distance and k dot product grouped z + ((x) + y)
(BikeAISquareMagnitude, BikeAIDot3: retail sums (x + y) + z and pushes the dot
call's arguments after the z*z term, where Math3D's flat SquareMagnitude and
DotProduct give (x + z) + y with the pushes before it, 72 bytes; both helpers need
the bracketed x product); SquareMagnitude for the unnormalised distance; hoisting
s/u, d, distSq and normal out of the owner branches (shared slots); a named `step`
for the vegetation push; and the [call views](#call-views) for the dot product, the
constructor and operator*(Vec3, float) that retail calls even in this function's
first lines.

The obstacle owners' members are read at `0x00415db6` and `0x00416732` (tier 1):
BikeAISegmentObstacle's start (+0x0c) and direction (+0x64), and
BikeAIDirectionObstacle's direction (+0x40). [NAMING.md](NAMING.md) has their
roles (tier 3).

2026-12-20: a typedef-prefix scan (k = 0..63 typedefs ahead of the unit,
`tools/sweep_variants.py`, 64 compiles) is flat at 6063/6112 except k = 37
(2100). `tools/frame_search.py` (budget 6) now reports `found` at cost 4 (one
use fewer of `p`, one more of `v` and `tmp`, the second `v` last used after
the first) but only after a 4-edit calibration of its own model, so the model
does not reproduce our order unaided; the edits are extra or removed
references with no source meaning, so nothing is applied.
