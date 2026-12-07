# BikeAI.cpp

`src/krusty2/BikeAI.cpp` reconstructs `D:\aardvark\VC\krusty2\BikeAI.cpp`
(`__FILE__` string `0x005678d4`; xrefs `0x00414847`, `0x0041486f`, `0x00416c36`).
Extent (strong inference): `0x0040d070..0x00416e1f`; the unit's header comment gives
the evidence. Every function sits in retail order.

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
unit's `__FILE__` xrefs. Names are provisional (tier 3).

## Behaviour before bytes

The four near misses were kept in two copies until now: a matching sample
(`samples/physics/bikeai/BikeAINearMisses.cpp`) and the game build's linked copy
(`src/bringup/Group3_KrustyBikeAI.cpp`), whose bodies follow retail behaviour. The unit
takes the linked copy's forms where the two disagreed in behaviour:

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
  higher (2153 against 2044). The frame-layout forms in its status comment (the lean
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
Vec3 constructor (`BikeAIVec3Call`, `0x00404e60`) and of `operator*(const Vec3&,
float)` (`BikeAIVec3Scale`, `0x005015b0`) stay declarations; `config/game_build.json`
links them to the real definitions, and the five obstacle debug segments to
`BikeRaceDebugState.cpp`'s `Vector3` arrays.

Emu cases, all against the unit (`tools/emu_diff.py CASE`, 400 runs each):
`kb_ai_racing_line`, `kb_ai_step`, `kb_look_ahead`, `kb_path_steering` and
`kb_query_segment_obstacles` 0 mismatches; `kb_simulate_look_ahead` 1, the one run in
which retail itself faults (the former bring-up gave the same).

```bash
python tools/run_physics_samples.py --strict   --source src/krusty2/BikeAI.cpp   --vc6-root "$VC6_ROOT" --exe "$MCM2_EXE"
```

## Forms tried

### 0x0040e510 (exact)

0x0040e510 (AI path steering direction): EXACT, 1935/1935 code bytes.  Retail's
1936th byte (0x0040ec9f) is the nop that aligns 0x0040eca0, not part of the function.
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
   (docs/VC6_OPERAND_ORDER.md 1.2).  The first block's store alone is enough; the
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

The inline length helper used here has the same body as the out-of-line copy at
0x00413190 (matched in the canonical file as a plain function).  Retail's
0x00413190 sits after 0x0040eca0, which is where VC6 emitted the COMDAT when that
17 KB function ran out of inline budget, so in the original source it is very
likely one inline function used in both places.

### 0x00415640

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
length blocks and an inline `*outPush += BikeAIVec3Call(...)` instead of the named
step (32-variant sweep: function-scope `p` 6051, function-scope outPoint
temporary worse, the others identical).
0..17 dead initialised int locals at the top change nothing; nor do the single-value
`Vec3(0.0f)` zero (same z, y, x stores as the chained form) or block versus function
scope for the `p` and the operator temporaries' named copies (session 14).
Frame symbols (/FAs): retail orders the address-taken block locals `tmp`, `v`, `v`,
`p` where VC6 gives `p`, `v`, `v`, `tmp`, and the six one-use `d * k`/`d * 10`/`d * push`
results plus `offset` come out in another permutation.  One at a time (session 14,
after RunSteps): `p` in the vegetation loop body, its hit block, the vegetation block,
the quadtree block or before the object loop, the outPush step or one `zero` at
function scope, and either `v` there, all leave 6063; both `v`s at function scope give
5919, both `zero`s 5924, `tmp` at function or quadtree-block scope 6005.
Seventh pass: `*outPoint = acc - offset` through the inline Math3D operator 5727
(inline budget moves early code); a declared-only by-value `Vec3 BikeAIVec3Sub(const
Vec3&, const Vec3&)` bound to 0x00421d00, with or without the block, gives identical
bytes (6063): the outPoint temporary's slot is not a spelling effect of the call.
Source forms that mattered: unsigned char type-id statics with an unsigned compare
(`mov bl, 0xff`), the max/min helpers with by-value arguments (two spellings,
see BikeAIMaxR), the squared distance and k dot product grouped z + ((x) + y)
(BikeAISquareMagnitude, BikeAIDot3), SquareMagnitude for the unnormalised distance, hoisting s/u, d,
distSq and normal out of the owner branches (shared slots), a named `step` for the
vegetation push, and the call views below for the dot product, the constructor
and operator*(Vec3, float) that retail calls even in this function's first lines.

### 0x0040eca0

0x0040eca0 (17585 bytes, look-ahead simulation of the two wheels): the whole
function is reconstructed; 1763 strict, aligned 3613 of 3966, frame 0x948 vs 0x93c (see
the frame notes below).  The TerrainVec3 -> Vec3 fold (2026-11-30) moved it from 1742
(aligned 3655, 132 calls) to 1763 with 131 calls: Terrain.h no longer declares its own
operator set, which moves where the inline budget runs out, and the call sequence now
differs at indices 104 and 115 (retail calls the constructor twice at each; the build
calls `operator+`, and `operator*` then `operator+`).  The reciprocal `operator/` is not
the cause (the plain-division form gives the same 1763).  The call count is retail's (132) since
the 0x00411dbc site is written `vF += shared - fwd * aF` (was `vF = vF + (shared - fwd * aF)`: one more
call, frame 0x944, the same 1479 strict; emu kb_look_ahead 0/400).  The sequence differs at one
site (0x00412e23/0x00412e79: retail inlines `sideF * frontS + front` with two out-of-line constructor
calls, the candidate calls 0x005015b0 and operator+).  Tried there and worse or no better:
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
stores (0x00412883), the frame (0x948 vs 0x93c) and the end site above.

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

### 0x00414370

W7 round 7 (2026-12-07; `tools/match_one.py`: strict bytes, aligned instructions of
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

The notes above `SimulateLookAhead`, `SimulateAIFrame` and `UpdateAIRacingLine` in the
unit record the remaining per-site forms.
