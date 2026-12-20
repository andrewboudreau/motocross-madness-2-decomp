# Tire.cpp

`src/krusty2/Tire.cpp` with `Tire.h`: the wheel, its contact with the ground
and with other objects, its friction, drive and roll, and the shock it hangs
from. The unit's evidence is in
[UNITS.md](UNITS.md#physics-unit-evidence) (the name is
ours), the bindings in
[MATCHING.md](MATCHING.md#krustybike-and-tire-with-bindings),
and UpdateAttachment's identity and checks in
[VEHICLEWHEELATTACHMENT.md](VEHICLEWHEELATTACHMENT.md).

The `//!` tags in the source point at the entries below. Reproduce:

```bash
python tools/run_physics_samples.py --strict --source src/krusty2/Tire.cpp \
  --vc6-root "$VC6_ROOT" --exe "$MCM2_EXE"
```

## Class layout

- RTTI, vtables, thunks and vptr writes: `python3 tools/find_class.py Tire`.
  VEHICLEWHEELATTACHMENT.md decodes the constructor's table writes and the base
  offsets.
- The direct bases, in declaration order, are CollisionObject, MovingPart and
  CollisionPoint, all non-virtual (tier 1). VC6 lays the polymorphic
  CollisionPoint out (at 0xb8) before the non-polymorphic MovingPart (at
  0x17c) although MovingPart is declared first, so the order of those two
  declarations does not change the layout. The destructor core `0x005133d0`,
  the deleting destructor `0x005133a0` and the table at Tire+184 prove the
  base offsets (tier 1/2).
- The CollisionPoint-side table has two slots. Slot 0 is the adjustor thunk
  `0x00515730` (`sub ecx, 0xac; jmp 0x005133a0`), the deleting destructor seen
  from that subobject. Slot 1 is ComputeFrictionForce `0x00515b50`, which
  overrides CollisionPoint's without a thunk: it is compiled with `this` at the
  CollisionPoint subobject, so its displacements for Tire's own members (from
  0x230 on) are 0xb8 lower than the Tire offsets.
- The constructor `0x00512f10` takes 15 argument dwords (`ret 0x3c`). The
  argument roles come from the stores in its body; the types follow the
  destination fields (tier 3). The name and root are the `const char*` and
  `SoultreeObject*` MovingPart's constructor takes (Bike's loader passes the
  part name and its model node); steer and track stay `int`s, the types
  MovingPart's ownerRef and CollisionPoint's owner store. Its caller `0x004084d7` allocates
  `operator new(0x2c0, __FILE__, 0x6b8)`, which gives the size.
- MovingPart (MovingPart.h, shared with the shocks and Bike) is
  non-polymorphic. Its size is only known to be at least 0x4c, the end of what
  its constructor writes (tier 2); Tire's own data starts at 0x1c8, which the
  Tire constructor writes.
- Member names are tier 3 unless [NAMING.md](NAMING.md) gives another tier;
  wave 6 there names most of them. The float types of slipSpeed and
  surfaceScaleB are tier 2. The names UpdateSuspensionProbe,
  UpdateContactPatch, UpdateShock and TireBuildFrame, and the descriptions of
  what UpdateSuspensionProbe, UpdateContactPatch, SetRenderContext and
  ComputeFrictionForce compute, are tier 3 readings of the decoded code.

### Views

- UpdateDriveShare takes the Vehicle (KrustyBike passes `this`); the
  TireVehicle view is retired ([NAMING.md](NAMING.md#remaining-views-w6-t4)).
- TireContactOwner holds the only layout facts known about the hit object's
  owner: three velocities (tier 3).
- The attachments are the real InlineShock and RotatingShock (Suspension.h).
  UpdateShock reads Shock::extending (+0x54), ratio (+0x70) and
  stepDisplacement (+0x80) around InlineShock::SolveContact `0x004fa400` and
  RotatingShock::SolveContact `0x004fac60`.

### TireNode

UpdateSuspensionProbe calls SoultreeObject::LocalToWorldDirection
`0x004fd5c0` with a named local as the hidden result buffer and copies from
the returned pointer. Spelled by value
(`Vec3 SoultreeObject::LocalToWorldDirection(const Vec3&)`), the call moves
its frame slots and operand order, so this one call keeps the view, which a
link alias in `config/game_build.json` maps to SoultreeObject's. The node's
other calls go to SoultreeObject directly.

## Functions

Exact except UpdateContactPatch and UpdateSuspensionProbe.

### Helpers

- TireVec3: CollisionVec3's (x, y, z) constructor is out of line, so the four
  vector constants are built through this inline helper; it gives the same
  initialiser code as Math3D.h's.
- TireDotInline is TireDot (`0x0040ae30`, cdecl, the result in st(0)) written
  inline.
- TireScaled and TireSum compute the three products or sums before the
  stores: retail stores the x component before the z product is spilled
  (ComputeFrictionForce, UpdateContactPatch), where CollisionTypes.h's
  `operator*` stores x and y after it.
- TireDivide takes the reciprocal of the loaded length (`fld len; fdivr 1.0`)
  before it scales through the out-of-line constructor.
- TireScaleCopy multiplies through local copies of v.x and v.y: the copies are
  newer leaves, so VC6 loads each component first and multiplies by the held s
  (`fld mem; fmul st(1)`)
  ([OPERAND_ORDER.md](compiler/OPERAND_ORDER.md#13-a-scalar-on-the-x87-stack-times-a-vector)).
  TireScaledCtorCopyYZ does the same for y and z through the constructor,
  whose arguments are evaluated z, y, x: VC6 loads z and y first and
  multiplies by the held s, with x as `fmul mem`, as retail does for the
  refined probe.
- TireCrossCtor builds a x b as a Math3D Vec3 temporary through its
  constructor, each first product grouped: retail's frame slots and copy
  schedule for both of UpdateContactPatch's crosses.
- TireSurfaceByte: retail writes CollisionPoint::surfaceType as an unsigned
  byte and indexes the per-surface tables with it.
- TireNormalizeInPlace reads the components into locals y, x, z and sums
  z^2 + (x^2 + y^2): retail loads them in that order and squares them from the
  x87 stack.
- TireNormalizeOr scales its copy in place and returns it once, as retail
  keeps the result in it.
- TireSameVec compares y, x, z, as retail does. TireNormalSame goes through
  the tire pointer, which keeps the member addressed directly off esi instead
  of through a reference register.
- TireNegateInPlace multiplies each component by -1, as retail does.
- TireCrossGrouped parenthesises the first product of the y and z components:
  the extra node places each fsubp between the load and the store of the
  previous component's integer copy, as retail does in ApplyDrive's moment and
  in the probe's crosses. TireCrossGroupedXY parenthesises the x component's
  first product too: retail loads a's component first in both x products of
  the lateral axis, which the plain form commutes.
- TireDotGroupedLast parenthesises the last product: the extra node holds the
  integer copy of the cross's z into the destination until after the first
  faddp, as retail does for the probe's sign and length tests.
- TireSumGroupedZ parenthesises the z sum: the extra node stores z before the
  y copy, as retail does for the first probe position.

### HandleContact

Each case copies its own vector: VC6 merges the three copies into one tail and
keeps the source in edx, as retail does. Selecting a source pointer first gives
a different register plan.

### CollisionPoint constructor

CollisionPoint.h only declares the constructor, so Tire.cpp defines it inline
for the Tire constructor `0x00512f10`, with CollisionPoint.cpp's body and this
file's vector constants: retail's stores read `0x0068a3d0` and `0x0068a3f0`,
this unit's zero and y vectors, not the collision globals (tier 2).

### SetRenderContext

The zero vector is assigned from a Math3D Vec3 temporary: VC6 then keeps its
three components in registers across the loop with retail's allocation (x in
edi, y in edx, z in ebx).

### UpdateContactPatch

`0x005135f0`. Not exact: 1630 of 1664 bytes (strict, full length). The shapes
kept:

- `tangent` is a local, so VC6 homes it (and the projection) in the dead
  `angularVelocity` argument slot, like retail.
- `(-c) * x` keeps retail's `fchs` before the `fmul`; `-c * x` lets VC6 hoist
  `c * x` above the branch.
- The slip vector is scaled through TireScaleCopy (retail's
  `fld mem; fmul st(1)`), and summed and normalised through TireSum and
  TireScaled (retail's copy-store schedule).
- Both crosses as Math3D Vec3 constructor temporaries (TireCrossCtor) and the
  projection as a named local give retail's cross frame slots and the rollCos
  operand order (1588 to 1630). The rotationalVelocity cross needs every first
  product grouped; the lever cross is insensitive to grouping.
- The d-path dot is written
  `velocity.z * tangent.z + velocity.x * tangent.x + velocity.y * tangent.y`:
  VC6 emits a three-term chain in reverse source order with each product's
  operands swapped, which gives retail's `tangent.y * velocity.y`,
  `tangent.x * velocity.x`, `tangent.z * velocity.z` (1584 to 1588).

What still differs: retail forms the lever's `lea edi` and loads its first
component during the z product (VC6: after it), and the second TireDot push
comes before the y product instead of after it.

Forms tried:

- With CollisionVec3 crosses, none gained: a products-first cross or
  projection for the lever (1571), a named lever or projection local
  (1575), a pointer or reference alias of the lever member (767), a
  TireScaleCopy that copies all three components or none (1548 to 1555), the
  d-path dot through a helper with copied or swapped x operands (1575 to
  1582), a named scaled vector or the TireSum operands swapped, and every
  parenthesisation of the six products of either cross (64 forms each through
  a local helper; only the unparenthesised form kept 1588).
- With the Vec3 crosses, the 64 groupings, an unnamed or Vec3-view copy and a
  Vec3 projection stay at 1623 to 1630.
- Moving any body statement by one to three lines keeps 1630 at best.

2026-12-20 (census 0.990, shift-normalised 0.975):
`tools/register_web.py --all-r` puts every register on its own partner (458
of 492 aligned), so the 6 differing instructions are in-block order only. No
new lever; R confirmed.

### UpdateShock

`0x00513c70`, 797 bytes. The shapes that give retail's code:

- The inline and the rotating shock get the same follow-up, written out twice:
  retail keeps two copies.
- The outputs live in the dead `dt` and `velocity` argument slots, as in
  retail.
- Each attachment clears shockExtending and inContact on its own failure path,
  and VC6 merges the two tails into retail's single block. With the clears
  written once after the if/else chain, VC6 has too few zero stores to keep
  retail's zero register (ebx) across the solve call and compiles every null
  test as `test` (96 of 805 bytes).
- The surface position is summed through TireSum (sums into float locals, then
  stored), which stages z in the dead y slot like retail (769 to 793).
- The inline path adds the attachment offset component by component in the
  body (the attachment's x loaded first, as retail); the rotating path adds it
  through TireAddIn, after which the contact's x loads first like retail (793
  to 797). Written in the body (`+=`, `w = w + d`, `w = d + w`, the hinge
  local, a reference or copy of stepDisplacement, a reference to
  worldPosition), the attachment's x loads first; TireAddIn in the inline path
  as well costs 8 differing lines.

### UpdateDriveShare

Retail keeps `boost` in the dead argument slot. With a single `&&` condition
boost has one IR store fewer than `minimum` and loses the slot. The nested if
(the outer test on savedForwardY, the inner on the product, a `boost = 1.0f`
store in each else) gives boost four references like minimum, the tie goes to
the earlier last reference, and VC6 tail-merges the duplicate stores, so only
the frame moves.

### ApplyDrive

`0x00514170`. The shapes that give retail's code:

- Clamping as `*speed < amount` gives retail's `fcom`.
- TireRatioTimes gives the scaled push's x87 operand order: the x product uses
  the quotient expression, and y and z multiply copies of their components by
  a named quotient. VC6 then keeps the fresh quotient for x
  (`fld st(0); fmul mem`) and loads y and z first (`fld mem; fmul st(1)`), as
  retail does.
- The scaled push is a named local copied into `push` after
  `*speed -= amount`, which schedules the push.y copy after the speed store;
  assigned straight to `push`, VC6 copies y right after its product.
- TireCrossGrouped places the cross product's fsubp/mov pairs, and scaling it
  component by component through a local copy of driveTorqueScale gives
  retail's moment.

### UpdateSuspensionProbe

`0x00514550`. Not exact: 2566 of 4258 bytes.
[NONEXACT.md](NONEXACT.md#tirecpp) has the diagnosis, and row 12 of
[MATCHING.md](MATCHING.md#far-near-miss-triage) the instruction comparison and the
next step. The shapes kept:

- `rolled` is declared at function scope: retail gives it its own slot (frame
  0xc0).
- The score is a statement before the n3 test, with delta assigned inside it:
  retail keeps delta with `fst` and the score on the x87 stack for the
  penetration store, and compares with `fcom`. Assigned inside the test, VC6
  copies it with `fld st(0)` and compares with `fcomp`.
- The lateral2 negation reads x from probeLateral and y and z from lateral2,
  as retail does; an in-place negate helper gives the same reads but computes
  the scaled x argument early.
- D3DRMVectorRotate (import thunk `0x0053304c`) is declared stdcall
  ([OPERAND_ORDER.md](compiler/OPERAND_ORDER.md#levers-from-session-14)).
- The [helpers](#helpers) it calls carry the rest.

2026-12-20 (census 0.985, shift-normalised 0.952): the one differing block
is the inlined cross's first component. No merged tail, and the loop-close
scan (a `jcc` out of a loop then a `jmp` back, PlaceNear's do-while shape)
finds retail's loop bottoms in ours (1 each). It stays.

### TireBuildFrame

`0x00515880` (cdecl, 703 bytes); UpdateSuspensionProbe is its only caller.
y's components are read into scalars before the cross c = y x z: their leaves
are then older than z's, and every c product loads its z operand first as
retail does ([OPERAND_ORDER.md](compiler/OPERAND_ORDER.md#1-operand-order)).
Without the copies the two y.z products load y.z first (699/703); a dead read
of y.z alone before c also gives 703, so it is the age of the y leaves that
matters (strong inference: the Vec3 arguments seem to be generated right to
left, which creates y.z after z.x and z.y). c is a Math3D Vec3 temporary with
its first product grouped: retail tests keepZ after the second product.

TireNormalizeY (the inline dot and the out-of-line constructor) and
TireNormalizeZ (TireDot and `operator*`) follow retail's y-axis and z-axis
paths.

### NormalizedCross

`0x00515c90`, 292 bytes. The source shapes that give retail's leaf ages
([OPERAND_ORDER.md](compiler/OPERAND_ORDER.md#12-the-leaf-age-rule)):

- The reference `av` for a.y in the first product puts the y and z products'
  b components first.
- Assigning n after its declaration, instead of initialising it, gives
  retail's esi/ecx/edx result registers.
- Testing n's components for zero makes y and z older than the FastInvSqrt
  result, so their scales load the scalar first and the last one consumes it.
- The x scale reads its component through a local stored after the call
  (`nx`), a leaf newer than the scalar, so it loads the component first
  (`fld c.x; fmul st(1)`) like retail. Every spelling of `n.x * inv`, inline
  float helpers by value or reference and helper-based zero tests kept
  `fld st(0); fmul c.x` (287).
