# CarProcedural.cpp and Grid1.cpp

`src/krusty2/CarProcedural.*` and `Grid1.*`. Names are provisional
unless RTTI gives them. Model and grid-terrain boundary views remain local.
CarProcedural's two owned colliders use the shared `CollisionObject`
declaration: size `0xb8`, with the GraphicsTest/GameObject base at `+0xc`.
The constructor, setup, shape, placement and ignore-list calls consequently
use the existing collision implementations. Shape/contact payload casts
retain their observed offsets without claiming their complete original types.

**CarProcedural.cpp** (`0x0042f390..0x00430feb`). Evidence: the `__FILE__`
literal at `0x005683e4` (xrefs `0x0042f657..0x0042fb52`) and RTTI
`CarProcedural : GraphicsTest : GameObject` (vtable `0x00551000`, 28
slots; overrides 0 and 10 and adds 27). Its four kVec3 `$E` pairs at
`0x00430eb0..0x00430feb` are listed in `.CRT$XCU` right after Camera.cpp's.
Camera.cpp ends at `0x0042f38b` (its last functions are exact; see
[OVERLAY.md](OVERLAY.md)). `0x00430ff0` is the TextureMap.h inline copy,
which is already covered.

Exact (15): the constructor, the destructor and its deleting wrapper,
slot 27 (1020 bytes), the path-file parser `0x0042fa00`, the path distance
search `0x004308e0`, the Hermite weights `0x00430e60` (`HermiteWeights`) and the eight `$E`.
Source forms needed:
- Slot 27 looks up "Body" through a named local, and its clamp is written
  `n > 0xff ? 0xff : n`.
- The parser keeps its sscanf buffers block-scoped.
- The distance search writes `z*z + (x*x + y*y)`.

Near misses (in the unit in retail order, each with a `// Not exact` status
comment; they moved in from a sample and a bring-up copy): the path evaluation
`0x00430b10` (671/843, 257 of 266 instructions aligned; 299 before
2026-12-07). Retail inlines all 14 vector operators (the chord included),
but VC6 runs out of inline budget ([VC6_INLINE_BUDGET](VC6_INLINE_BUDGET.md)).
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
  `operator-` is written): with it the function compiles exact (843/843)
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
2842/2909). Left (9 instructions): the last `operator+` loads `t1 * time`
before the other sum for y and z, and the four pops are scheduled into the
final products instead of after the last stores. Slot 10 `0x0042fd80` (2909 bytes) is the
other (2840/2909 strict, 2909 bytes compiled, 771 of 782 instructions aligned,
frame 0xdc and every slot as retail's): the first update sets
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
`0x00438e70` in CarProcedural.h; the first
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
  writes the same basis (forward = Z, up = Y with its dead store, side =
  Y x Z from the globals), with that unit's d3dvec.inl `operator[]` cross
  spelling (Z.x loaded before Y.z/Y.y as retail). The by-value inline helper
  scheduled the axis copies one to three instructions early (2692 -> 2838).
- `target` per component (retail moves `ground.y` through an integer
  register) and `CarLength` through `CarDot(v, v)`.
Left (11 instructions, all positional): operand order of the `back`
normalisation's x*x/y*y and x product, the blend's y product and the flat
axis dot's x product, one store of the `back` copy and the `placement` copy
scheduled earlier. These flip with unrelated edits (the blend's spelling,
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
leave it. The bytes single out none of them, so none is kept.

**Grid1.cpp** (`0x0047c880..0x0047db5f`). Evidence: the `__FILE__` literal
at `0x0056c0a0` (xrefs `0x0047c97a`, `0x0047d49b`) and RTTI
`DrawableGridNodeSharedTextures : DrawableGridNode` (vtable `0x00553e54`,
9 slots). It follows GraphicsTest's `$E` pairs and has no `.CRT$XCU` entries
of its own; Gridbase.cpp starts at `0x0047db60`. `0x0047d780` is called only
from Grid1's slot 3, so it belongs here.

Exact (11): the constructor, the destructor and its deleting wrapper, slots
2, 4, 6, 7 and 8, the two eviction callbacks that slot 3 registers with
AgeManager, and the node texture fill `0x0047d470`
([GRID1.md](GRID1.md#buildnodetexture-0x0047d470-exact)). Slot 7 reads the block record's index and own bits (one word)
through `x->blocks[block]` each time, which gives retail's single load and
its esi/edi/ebp assignment. Near misses, in the unit in retail order
([GRID1.md](GRID1.md) has the forms tried): slot 3 `0x0047caa0` (the stage
switch with retries) and the block texture fill `0x0047d780`. Both keep
retail's control flow and calls and differ in register allocation. Slot 3
gets retail's ebp arrangement only when `block` is left uninitialised;
that source is rejected.

TextureMap.h gained `FileStream::ReadLine`, which
reads a line.

The path-file parser `0x0042fa00` is named `ReadPath` and the bisection
search `0x004308e0` `FindOffsetAtDistance` (the position at a time,
`0x00430b10`, is `PositionAtTime`), from the behaviour their comments
record (provisional names).
