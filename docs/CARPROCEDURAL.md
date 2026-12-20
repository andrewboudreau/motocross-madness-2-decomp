# CarProcedural.cpp and Grid1.cpp

`src/krusty2/CarProcedural.*` and `Grid1.*`. Names are provisional
unless RTTI gives them. Model and grid-terrain boundary views remain local.

## CarProcedural.cpp

A scene vehicle that drives itself along a keyframed path
(`0x0042f390..0x00430feb`). Evidence: the `__FILE__` literal at `0x005683e4`
(xrefs `0x0042f657..0x0042fb52`: Create's four allocations and ReadPath's
two) and RTTI `CarProcedural : GraphicsTest : GameObject` (vtable
`0x00551000`, 28 slots; overrides 0 and 10 and adds 27). Its four kVec3 `$E`
pairs at `0x00430eb0..0x00430feb`, the per-file vector constants of
[LZW.md](LZW.md), are listed in `.CRT$XCU` (`0x005660d8..0x005660e4`) right
after Camera.cpp's. Camera.cpp ends at `0x0042f38b` (its last functions are
exact; see [OVERLAY.md](OVERLAY.md)). `0x00430ff0` is the TextureMap.h inline
copy, which is already covered.

Exact (15): the constructor, the destructor and its deleting wrapper,
slot 27 (1020 bytes), the path-file parser `0x0042fa00`, the path distance
search `0x004308e0`, the Hermite weights `0x00430e60` (`HermiteWeights`)
and the eight `$E`.
Source forms needed:
- Slot 27 looks up "Body" through a named local, and its clamp is written
  `n > 0xff ? 0xff : n`.
- The parser keeps its sscanf buffers block-scoped.
- The distance search writes `z*z + (x*x + y*y)` ([Helpers](#helpers)).

The two near misses, slot 10 [Tick](#carproceduraltick) and the path
evaluation [PositionAtTime](#carproceduralpositionattime), are in the unit in
retail order, tagged `//! nonmatching`.

The path-file parser `0x0042fa00` is named `ReadPath` and the bisection
search `0x004308e0` `FindOffsetAtDistance` (the position at a time,
`0x00430b10`, is `PositionAtTime`), from the behaviour their comments
record (provisional names).

## CarProcedural class

- CarProcedural's two owned colliders use the shared `CollisionObject`
  declaration: size `0xb8`, with the GraphicsTest/GameObject base at `+0xc`.
  The constructor, setup, shape, placement and ignore-list calls consequently
  use the existing collision implementations. Shape/contact payload casts
  retain their observed offsets without claiming their complete original
  types: CarProceduralBody views the body collider's hull payload,
  CarProceduralContact a collider's contact record (CollisionObject's
  `contactRecord`, a `void*`) and CarProceduralSensorContact the sensor
  collider's. Tick reads the body collider's push-out at the record's +0 and,
  from the sensor collider, the float at +0 and the normal at +0x08. These
  roles are tier 3, and so are the ones CarProcedural.h's comments give the
  members, unless [NAMING.md](NAMING.md) gives another tier.
- CarProcedural.h keeps `CarProceduralCollision`, a typedef of
  CollisionObject, for the bytes: bikerace.cpp sees it, and one typedef
  fewer puts BikeRace::CreateRacers (`0x00419970`) at k = 19, where 6 of
  its bytes differ (from +0x21a). The other three such aliases went in W6
  T2, which put it at 20; taken out with KrustyUI.h's two (k = 17) it
  holds, but the `edit_box_draw_compare` fixture changes
  ([KRUSTYUI.md](KRUSTYUI.md#header-shapes)).
- Create's `a11` is unused. Scene's loader passes it 1.0f (`push 0x3f800000`
  at `0x004ee7a9`), so it is a float.

## CarProcedural functions

In source order. Exact unless the entry says otherwise.

### Helpers

The file's inline vector helpers. CarProcedural.cpp tags each `//! codegen`.

- `operator-` is written in the constructor form and `Length` sums
  `z*z + (x*x + y*y)`: the inlined shapes in FindOffsetAtDistance
  (`0x004308e0`), whose instruction order they reproduce (tier 2).
- `operator+` writes the three sums into a named local; see
  [PositionAtTime](#carproceduralpositionattime).
- `CarCrossCall` and `CarNormalizeCall` are declared, not defined: the
  orthonormalisation of the sensor collider's frame in Tick calls the
  out-of-line cross product `0x00515600` and normalisation `0x005087b0`, as
  retail does ([INLINE_BUDGET.md](compiler/INLINE_BUDGET.md)), and the
  bindings map them to the retail copies.
- `CarCross` is d3dvec.inl's CrossProduct spelling (components through
  `operator[]`), as ObjectPlacement.cpp's PlacementCross: with the axis
  globals VC6 then loads Z.x before Y.z and Y.y in the y and z components, as
  retail does at `0x0042fd80` + 0x5e4 and + 0x629; the member-name spelling
  loads Y first.
- `CarLength` is |v| as `0x005087b0` reads its components (y, x, z), exact
  for unit vectors. The squared length goes through `CarDot`: with named
  component copies VC6 squares y before x in Tick (retail squares x first).
  `CarNormalizeInPlace` takes its squared length the same way (2026-12-19).
- `CarDot` puts each product in parentheses, `(a.z * b.z) + ((a.x * b.x) +
  (a.y * b.y))` ([OPERAND_ORDER](compiler/OPERAND_ORDER.md#3-redundant-parentheses-around-a-product)),
  inferred from the bytes: see [Tick](#carproceduraltick).
- `CarMin` and `CarMax` give the steering clamp of [Tick](#carproceduraltick),
  `CarMin(CarMax(angle, lo), hi)`, inferred from the bytes: the inner result
  is homed in memory (`fst`, then `fld`; `fld` for the outer compare) and the
  lower-bound arm is cross-jumped out of line (`0x0042fd80` + 0x873, `fld lo;
  jmp`). A single `v > lo ? (v < hi ? v : hi) : lo` keeps v on the x87 stack
  instead.

### CarProcedural::Tick

Slot 10 `0x0042fd80` (2909 bytes), near miss: 2893/2909 strict, 2909 bytes
compiled, 776 of 782 instructions aligned, 6 instruction differences
(2026-12-19; 2840, 771 and 11 before, census 0.983 -> 0.990), frame 0xdc
and every slot as retail's.
CarProcedural.cpp tags it `//! nonmatching`. The first update sets
a two-point mesh on the sensor collider and the wheel height; each frame it
wraps `pathTime` with `fmod`, evaluates the path at the look-ahead
(result named before the subtraction), behind (`-1.0f`) and steering
(`-frontWheelZ`) distances through `0x004308e0`/`0x00430b10` (the last two
subtract `pathPosition` straight from the call result and keep the offset
on the x87 stack, `fld t; fsub st(1)` ... `fstp st(0)`), spins the wheels
(`fmod` by 2 pi), clamps the steering angle to +-30 degrees, queries the
ground (`0x00507c10`), builds the sensor collider's transform (`0x00435830`
`SetTransform`, krusty2's CollisionObject name, as are `SetMeshShape`
`0x00432ab0`, `UpdatePlacement` `0x00435fb0` and `QueryCollisions`
`0x00438e70`, which CarProcedural.cpp calls; the first
cross product expanded, the rest through `0x00515600`/`0x005087b0`),
blends the surface normal (the sensor contact's normal is at +0x08,
retail's `add ecx, 8`), orients the body (`0x004fbd70`) with a target
built per component and the `0x004fd5c0` offset as a named copy, sets the
wheels (`0x004b5d00` or sin/cos of the spin) and pushes the body
collider's hit into its rigid body per component (`* 1.005f`).
Source forms the bytes single out (2026-12-02, 604 -> 2840):
- The steering clamp is `CarMin(CarMax(angle, lo), hi)`, the
  min(max()) idiom of KrustyBike::UpdateRiderPose's crash clamp: the inner
  result gets a memory home (`fst`, then `fld; fld`) that shares `t`'s slot,
  and the lower-bound arm is cross-jumped out of line (+0x873). Every
  single-expression clamp keeps the angle on the x87 stack (603..605;
  `const float&` parameters give 664 but re-read `[esi + 0x190]`).
- One `axisZ, axisY` pair at function scope serves the body's
  `SetAxesPtr` (the flattened back vector) and the wheel loop: retail keeps
  the body's look axis and the wheels' in one slot and the wheels' up axis
  alone. A separate `flat` local or block-scoped wheel axes give other slot
  groups (strict 238..639).
- The sensor frame is written out in a block, as ObjectPlacement.cpp
  (FindObjectPlacement `0x004b0df0`) writes the same basis (forward = Z,
  up = Y with its dead store, side = Y x Z from the globals), with that
  unit's d3dvec.inl `operator[]` cross spelling (Z.x loaded before Y.z/Y.y as
  retail). The block lets its vectors share the slots of the earlier
  temporaries, as retail's do. The by-value inline helper scheduled the axis
  copies one to three instructions early (2692 -> 2838).
- `target` per component (retail moves `ground.y` through an integer
  register) and `CarLength` through `CarDot(v, v)`.

Left (11 instructions, all positional):

- The order of the `back` normalisation's x*x and y*y (+0x35d), and the
  flat axis dot's x product taking its two operands the other way round
  (+0x900).
- Two products in the other x87 operand form. After the FastInvSqrt call
  the normalisation's x product takes the dup form in ours
  (`fld st(0); fmul [esp + 0x20]`) where retail loads
  (`fld [esp + 0x20]; fmul st(1)`, +0x3bb). The blend's y product is the
  other way round: retail's dup form against our load form (+0x421).
- One store of the `back` copy and the `placement` copy scheduled earlier
  (+0x371, +0x9ca..+0x9fa).

These flip with unrelated edits (the blend's spelling,
the target's form, CarLength's body) without a form that fixes them all;
the squared-sum order, a pointer or `*=` normalise, the blend's operand
order and 0..19 unused locals are flat (a 0..63 typedef prefix was flat at
2692); writing the y product first gains one byte but computes the products
out of retail's order, so it is not kept.

W7 round 7 (2026-12-07, about 30 forms, none kept; strict / aligned of 782 /
instruction diffs, start 2840 / 771 / 11): the squared length as `CarDot(v, v)`,
as ObjectPlacement's `z*z + (x*x + y*y)` or as `x*x + y*y + z*z` (2840..2841,
the squares stay y first and the x product scalar first); the zero test
reversed 2771, an early return 2840, `v = v * inv` 886; a by-value
`CarNormalized` on `back` or on the difference 1046; a named `behindPosition`
975; the blend as `(1.0f - backBlend) * back` 2840, with a named weight
2823..2829; `back` declared before its assignment 2840. The flat-axis dot's x
operand order is a numbering lottery: it turns to retail's (2842 / 773 / 9)
with any one of a named `float along = CarDot(...)`, `Vector3 placement;`
declared before its assignment, a named `spin = -wheelSpinAngle` in the wheel
loop or an unused `int` local at the top (dead code), each far from or
unrelated to the dot, while a named weight in the normal blend or a named lift
leave it. The bytes single out none of them, so none is kept. The mutation
sweep's named steering result (`double atan2Value = atan2(steer.x,
steer.z)`, 2026-12-07) is one more: 2842 / 773 / 9, and with registers
masked 18 instructions differ, as in the base (W7 check, 2026-12-08).

2026-12-19 (2840 -> 2893, taken): a sweep that puts one product or partial
sum of Tick or its helpers in parentheses at a time found the gains in
`CarDot` and `CarNormalizeInPlace`. `CarDot` with every product in
parentheses gives 2883 alone (the x and y pair before z the same, the
flat sum of bracketed products 2834); `CarNormalizeInPlace` through `CarDot(v, v)` then
2893, as do its sum with every square in parentheses, in either order of x
and y; the unbracketed `v.z * v.z + (v.x * v.x + v.y * v.y)` gives 2883.
Brackets change no rounding here. Not taken: `v.z * v.z + (v.y * v.y +
(v.x * v.x))` with the bracketed CarDot gives 2897, the one form that squares
x first (+0x35d), but a lone pair around the last square is no plausible
spelling. Left (2893): y squared before x (+0x35d), the dup and load forms
after FastInvSqrt (+0x3bb) and
in the blend (+0x421), and the flat-axis dot's x operands (+0x900). A further
bracket anywhere (13 sites) is flat.

2026-12-20: a typedef-prefix scan (k = 0..63 typedefs ahead of the unit,
`tools/sweep_variants.py`, 64 compiles) is flat at 2893/2909; shift score
0.952 (census 0.990). The dup/load forms after the 0x460c00 call are x87
operand form; nothing new.

### CarProcedural::PositionAtTime

`0x00430b10`, near miss: 671/843 strict, 843 bytes compiled, 257 of 266
instructions aligned, 9 instruction differences (re-measured 2026-12-07).
CarProcedural.cpp tags it `//! nonmatching`.
Retail inlines all 14 vector operators (the chord included),
but VC6 runs out of inline budget ([INLINE_BUDGET](compiler/INLINE_BUDGET.md)).
Retail's final sum evaluates `t1 * time` first, then `t0 * h2`, `h1 * b`,
`h0 * a` (VC6's right-to-left argument order through the nested
`operator+`). Inferred from the code (2026-12-07, 299 -> 671):
- The chord is an inlined `operator-` with reference parameters: retail
  loads `to.x` from `[edi + edx + 4]`, keeps `lea ecx, [edi + edx + 4]` and
  reads `to.y`/`to.z` and every later `toKey->position` through it. Within
  VC6's budget here the same code comes from the chord per component
  through references (`const Vector3& to = toKey->position`). Per component
  through `toKey->position.y` keeps the base plus index, which gives that web
  two more uses and moves `this` from esi to edi.
- The second tangent's spacing and chord index `pathKeys[next + 1]`: retail
  computes `inc ebx; shl ebx, 4` for the time, so `next` stays live into that
  block and `pop ebx` moves to the final block.
- `operator+` was the constructor form (`return Vector3(a.x + b.x, ...)`, as
  `operator-` is written): in that form this function calls the Vector3
  constructor out of line, and it compiles exact (843/843)
  once VC6 expands every operator, which takes twelve dead `if (0)
  field_0x68 = k;` statements with `Vector3 chord = toKey->position -
  fromKey->position;` (eight are not enough), or two with the chord per
  component through references. So the original caller was larger in
  front-end nodes than this source, or its helpers cheaper.

Natural additions do not get there: expanded compound assignments (`t = t *
pathSpeed`), a named weight argument, an `else` around `return kVec3Zero`,
named tangent chords, a separate fourth weight `h3`, and `pathKeys` and
`pathKeyCount` read in place of `keys` and `count` reach at most 571/844
(the last `operator+` calls the constructor out of line), alone or
together; braces on `t += period` and a `(float)` on `fmod` change nothing.
No padded source is kept. The source keeps the chord per component through
references and the named `operator+` (671/843 without padding, against
605/890 with the constructor form, which gives Tick `0x0042fd80` 2 bytes,
2842/2909); CarProcedural.cpp tags that `operator+` `//! codegen`. Left (9
instructions): the last `operator+` loads `t1 * time` before the other sum
for y and z, and the four pops are scheduled into the final products instead
of after the last stores.

2026-12-20: a typedef-prefix scan (k = 0..63 typedefs ahead of the unit,
`tools/sweep_variants.py`, 64 compiles) is flat at 671/843; shift score 0.731
(census 0.778). The inline-budget reading above (retail's caller larger in
front-end nodes) stands; no padding is applied.

## Grid1.cpp

**Grid1.cpp** (`0x0047c880..0x0047db5f`). Evidence: the `__FILE__` literal
at `0x0056c0a0` (xrefs `0x0047c97a`, `0x0047d49b`) and RTTI
`DrawableGridNodeSharedTextures : DrawableGridNode` (vtable `0x00553e54`,
9 slots). It follows GraphicsTest's `$E` pairs and has no `.CRT$XCU` entries
of its own; Gridbase.cpp starts at `0x0047db60`. `0x0047d780` is called only
from Grid1's slot 3, so it belongs here.

Exact (11): the constructor, the destructor and its deleting wrapper, slots
2, 4, 6, 7 and 8, the two eviction callbacks that slot 3 registers with
AgeManager, and the node texture fill `0x0047d470`
([GRID1.md](GRID1.md#buildnodetexture)). Slot 7 reads the block record's index and own bits (one word)
through `x->blocks[block]` each time, which gives retail's single load and
its esi/edi/ebp assignment. Near misses, in the unit in retail order
([GRID1.md](GRID1.md) has the forms tried): slot 3 `0x0047caa0` (the stage
switch with retries) and the block texture fill `0x0047d780`. Both keep
retail's control flow and calls and differ in register allocation. Slot 3
gets retail's ebp arrangement only when `block` is left uninitialised;
that source is rejected.
