# CollisionObject.cpp

`src/krusty2/CollisionObject.cpp` with `CollisionObject.h` and
`CollisionShapeTests.h` (the shape tests and the helpers they share, over
the payloads of `CollisionShapeBodies.h`): the collision object and its shapes, the shape tests,
the broad-phase query and the debug overlay. The unit's `__FILE__` evidence and
bracket are in
[UNITS.md](UNITS.md#physics-unit-evidence), its `.col`
loaders' stream and scene-finder connections in
[FILESTREAM.md](FILESTREAM.md). The definitions follow
retail order ([UNITS.md](UNITS.md#definition-order)).

The `//!` tags in the source point at the entries below, which hold the
evidence, the status and the forms tried. Scores are strict, relocations
resolved, as the command below measures them;
[NONEXACT.md](NONEXACT.md#collisionobjectcpp) has the linked census's diagnosis
of each function not yet exact. Reproduce:

```bash
python tools/run_physics_samples.py --strict --source src/krusty2/CollisionObject.cpp \
  --vc6-root "$VC6_ROOT" --exe "$MCM2_EXE"
```

## Class layout

- RTTI, vtables and vptr writes: `python3 tools/find_class.py CollisionObject`.
- `sizeof(CollisionObject)` is 0xb8 (confirmed): CollisionCharacter.cpp
  allocates one with `operator new(0xb8, "CollisionCharacter.cpp", 27)` at
  `0x00431a1d`. The header asserts the size.
- Overrides in the secondary (GraphicsTest) vtable are compiled with `this` at
  the GraphicsTest subobject. VC6 does that for any override of a second base
  (checked with a scratch class with two bases), so the plain declarations give
  retail's code.
- The payload sizes are the setters' allocation sizes (confirmed): hull 0x198,
  model 0x120, static mesh 0x48, capsule 0x68, sphere 0x5c. Several payloads
  have more than one view; [NAMING.md](NAMING.md) records how the views agree.
- The payload views in CollisionShapeBodies.h are tier 3 shapes; the decoded
  accesses confirm their offsets. A model's hulls are 0x198 bytes apart
  (`add edi, 0x198` at `0x0043898a`); the last word of a hull, `field_0x194`,
  is not read by the tests.
- Member names are provisional (tier 3) unless NAMING.md gives another tier. The
  name evidence that sat in the source is in
  [NAMING.md](NAMING.md#name-evidence-from-source-comments).

## Owner types

`ownerType` (+0x64) is a `CollisionOwnerType`, declared in its own header,
CollisionOwnerType.h. The values are decimal series, 100-106, 1000-1002 and
10001, which the source spells as enumerators (W6 T5, 2026-12-13;
[NAMING.md](NAMING.md#collision-owner-types)). The field stays an `int`, as
does SetOwner's `tag`, so no mangled name changes.

- The enum stays out of CollisionObject.h: bikerace.cpp includes that header,
  and the enum's twelve declarations move BikeRace::CreateRacers 6 bytes at
  +0x21a through its declaration-count window. bikerace.cpp's two
  BuildCollision calls (the arches and boxes, at Create) therefore keep
  `0x6a`, with a `//! codegen` tag naming `kOwnerCourseObject`.
- Retail calls SetOwner `0x004394d0` from four places: ArcadeObject's
  BuildCollision (the tag it is given, 106 at both its callers `0x0041881c`
  and `0x00418d15`), CollisionCharacter (10001), QuarryStuntEvent's physics
  casters (104) and its car (105). KrustyBike (100), Bike's wrecker (101) and
  the vegetation (1000, 1001) store the field directly.
- No instruction stores 102 or 1002, and neither is pushed to SetOwner or
  BuildCollision; the hit callbacks and contact impulses still test for both.
  103 is never stored either: SimulateFrame passes it to
  ApplyStaticContactImpulse for the merged ground contacts.

## How a query runs (tier 3)

From the call graph and the decoded bodies.

- Shape types (`shapeType`, an `int` holding a `CollisionShapeType`):
  kShapeHull 0 (an oriented box tree over triangles), kShapeModel 1 (an
  array of hulls with shared bounds), kShapeStaticMesh 2 (a polyline tree),
  kShapeCapsule 3 and kShapeSphere 4. The setters store them; the names'
  evidence is in [NAMING.md](NAMING.md#collision-shape-types).
- QueryCollisions `0x00438e70` collects candidates from the collision quadtree
  or from the game-object tree. TestAgainst `0x00436430` filters each one and
  calls TestHullAgainst `0x00438b90`, TestModelAgainst `0x00438c10` or
  TestMeshAgainst `0x00438c90`. The first two jump (tables `0x00438bf0` and
  `0x00438c70`: 0 hull, 1 model, 2 none, 3 capsule, 4 sphere) to HullVsHull
  `0x00436720`, HullVsModel `0x00436e50`, HullVsSphere `0x004379c0` and
  HullVsCapsule `0x00437aa0`, or ModelVsHull `0x00437c20`, ModelVsModel
  `0x00438280`, ModelVsSphere `0x00438860` and ModelVsCapsule `0x004389b0`.
  Type 2 returns 0 there, so a static mesh is only ever the querying side.
  The swept flag picks HullVsHullSwept `0x00436af0`, HullVsModelSwept
  `0x004376f0`, ModelVsHullSwept `0x00437ef0` or ModelVsModelSwept
  `0x00438550`.
- The hull tests move the query into the other body's frame, call the box test
  TreeTreeQuery `0x00428950` (SphereTreeQuery `0x00429570` and
  CapsuleTreeQueryWithVertices `0x00429890` for spheres and capsules), average
  the contacts and move them back. GetWorldBounds `0x00436100` is Arvo's
  transformed box.
- SoultreePhysics passes its contacts on to CollisionPoint.cpp.
  CollisionPoint::UpdateRelativeMotion `0x0043a640` builds a contact from the
  position delta, the separating direction and a tangent frame (cross
  products), normalises it (`0x005087b0`), computes the penetration and length
  and registers the points with AddCollisionPoint `0x0043a330`.
  SoultreeMergeContacts `0x0043aa30` merges the penetrating contacts (mean
  position, summed and normalised normal, deepest penetration, response terms)
  and `0x0043ad80` refreshes them. The broad-phase helpers SphereContainsPointXZ
  `0x0043a1e0` (a point in a circle in XZ) and BoundingSpheresOverlap
  `0x0043a270` (both take CollisionObjects and read `boundCenter` and
  `boundRadius`), and the vector helpers CollisionRejectFrom `0x0043b190` (a minus
  its projection on b), CollisionLength `0x00435ec0` and CollisionDivide
  `0x0043c890`, serve both units.

## Debug drawing

Render3D (slot 14) draws a hull's or a model's trees in the view
`debugDrawMode` picks; DrawHull `0x00432d30` and DrawModel `0x00432b30`
dispatch on it. Evidence, confirmed unless noted:

- The draw functions are thiscall members of CollisionObject. Every draw call
  goes through `lea reg, [ecx+0xc]`, the GraphicsTest base.
- A tree node is 0x24 bytes: a float at +0 compared with 0.0f (0 or more: an
  interior node; negative: a leaf), a centre and half extents at +4 and +0x10
  (passed to the box draw `0x0047c270`), and two children at +0x1c and +0x20,
  both recursed into. A triangle leaf has three unsigned short vertex indices at
  +4, +6 and +8 into a 12-byte vertex array and a normal at +0xc. A point leaf
  keeps its point at +4, a polyline leaf its two end points at +4 and +0x10.
- The trees are CollisionHullBody::triangleTree and pointTree
  (CollisionShapeBodies.h), so CollisionBoxBounds is the node's box view, and
  CollisionTreeTriangle is the BVH's BoxTreeTriangleLeaf seen from here. The
  type and member names are provisional (tier 3).
- Every caller of the box test `0x00424730` reads a CollisionBoxBounds the same
  way (centre at +4, half extents at +0x10), and GetWorldBounds `0x00436100`
  scales the second by |M|, which makes it the half size. TestMeshBounds
  `0x004392c0` keeps two model bounds of 0x24 bytes each, a node's size.
- Retail turns each draw's second recursive call into a loop (VC6's
  tail-recursion elimination); the source recurses into both children.
- The draws use the Math3D Vec3, whose constructor and operator+ are the
  out-of-line COMDATs `0x00404e60` and `0x00421cb0` that DrawTreeNormals calls.
  CollisionVec3 has no operator that constructs through that constructor.

## Functions

In source order. Exact unless the entry says otherwise.

### CollisionHullElement

A model's elements are allocated with array new. Retail's code keeps the
leftover count of the construction loop, which only a class with a constructor
produces, so the element type has an empty constructor.

### CollisionModelShape_Free

Indexing through the `model` reference instead of `shapeData->hulls[i]` makes
VC6 rebuild each hull address as ebx + edx from a fresh `hulls` load, as retail
does.

### Destructor

FreeShape clears `shape`, so the shape switch after it never runs. Retail has
the switch: the destructor only matches with it.

### CollisionRelativeFrame

`0x00432260`. Not exact: 441/458. t1 = m1 * inverse(m2) and t2 = m1 *
inverse(m3); the result is t2 * inverse(t1) from CollisionRelativeTransform
`0x00432180`. Which temporary is the "from" side is read from the push order of
that last call (tier 2); what the frames mean geometrically is tier 3. Retail
expands the first two relative transforms (two copies of the inverse, then
CollisionMatrixMultiply `0x00436500`) and calls CollisionRelativeTransform only
for the last, so the first two are written out.

Left: one store (`mov [esp+0x30], eax`) of the second inverse copy is scheduled
later. No gain from an inline CollisionRelativeTransform (it inlines all three),
three calls, swapped inverse variants, two inverse locals, block scopes,
declaration orders, t2 first or reordered rows in the second copy; nor (18
forms) from a separate helper for the second copy with reversed or reordered
swaps, split swap temporaries, a `Matrix4&` alias, scalar or direct translation
stores, or a by-value return.

2026-12-20: a typedef-prefix scan (k = 0..63 typedefs ahead of the unit,
`tools/sweep_variants.py`, 64 compiles) is flat at 441/458.
`tools/register_web.py`: every register on its own partner; the one late store
is scheduling. Stays R.

### DrawHull

Mode 4 draws the triangle tree under localTransform * prevBodyTransform.
Retail's term order comes out only with that product written in DrawHull,
through reference locals declared after `m`; an inline helper, or `m` declared
last, gives another x87 order.

### DebugTransformPoint

v * m plus the translation, with the signature and result of the out-of-line
copy at `0x0042a510` (out, v by value, m). DrawTreeNormals calls that copy for
its fourth transform: the inline budget runs out there
([INLINE_BUDGET.md](compiler/INLINE_BUDGET.md)). The `_RC` member names matter:
`m[r][c]` costs more of the budget, and then DrawTreeNormals' later
`operator*` is not inlined either.

### DrawTreeMotion

DebugTransformPointQ reads the components into scalars and brackets the z row's
last two products, which gives retail's operand order in every row of
q[0..2]. Reading `v.x`, `v.y`, `v.z` directly with the same bracketing leaves
q[0].z x first (1120/1130). It takes `v` by reference because q reads p in
place, with no stack copy. The general lever (components read into scalars) is
in [OPERAND_ORDER.md](compiler/OPERAND_ORDER.md#source-form-levers-measured-on-the-2026-10-11-near-miss-pass).

### DrawPointTree

The first transform reads the leaf's point in place, with no stack copy, so it
goes through DebugTransformPointRef (v by reference); the others take v by
value.

### DrawTreeNormals

The tip of the normal line is stored back into `normal`: retail reuses the
normal's stack slot for it. It also needs DebugTransformPoint's `_RC` names.

### Render3D

- The capsule's end points go through two transforms with different x87
  operand orders. The start point's rows load the x, y, z products as written
  (read through reference locals); the far end's y and z rows are bracketed
  x + (y + z) and its source comes in by pointer (with it by reference, the x
  row's `m->_11` loads after `p1.x`). One transform shared by both ends stays
  at 1054 to 1058.
- DebugNormalized sums (y*y + x*x) + z*z, returns a unit vector as it is, and
  builds its result through CollisionVec3's out-of-line constructor
  `0x00404e60`.
- The ring step is `span / 10.0f`. VC6 turns it into a multiply by the
  reciprocal constant `0x005511cc`, a pool entry separate from the literal 0.1f
  at `0x005507d0`, so `* 0.1f` changes the constant.

### StoreHitResult

StoreHitNormal shares both shapes. ContactNormalized reads the components into
scalars y, x, z (retail's load order) and sums z*z + (x*x + y*y), which gives
retail's x, y, z multiply order; the plain `v.x*v.x + v.y*v.y + v.z*v.z` loads
z, y, x. A length of exactly 1.0f skips the reciprocal square root. The scratch
normals are summed with Vec3's `+=`, which gives retail's p.x + sum.x and
p.y + sum.y but sum.z + p.z.

### CollisionVec3Min

CollisionVec3Min `0x00435610` and CollisionVec3Max are cdecl and return the
vector through the hidden first argument. Their result type,
CollisionInlineVec3, has an inline constructor: retail evaluates the arguments
z, y, x and stores x, y, z, so the values stay on the x87 stack until the
stores. Max is written `a > b` (retail's `test ah, 0x41` form). Both sit before
UpdateModelBounds, which calls them out of line and needs their declarations;
retail has them after it. They lie in the unit's bracket without a `__FILE__`
reference of their own.

### Inline copies

Some helpers are written-out copies of functions that also exist out of line.
Retail expands them at some call sites and calls them at others, as the inline
budget allows ([INLINE_BUDGET.md](compiler/INLINE_BUDGET.md)).

- CollisionInvertRigidInPlace: UpdateModelBounds and SegmentTouchesObject's
  hull case expand the rigid inverse on a stack copy (the transpose, then the
  negated translation dot products in CollisionInvertRigidRelFrame's order).
  SegmentTouchesObject's model case calls the out-of-line InvertRigidTransform
  `0x0042e2b0` (cdecl, one argument).
- CollisionRotateInline and DebugTransformPoint: the bounds refit's v * m and
  v * m plus translation; `0x0042a510` is the out-of-line point form.
- CollisionRotateRowsTo, CollisionRotateColsTo and CollisionTransformPointTo:
  the hull tests expand the helpers whose out-of-line copies are `0x0042a4b0`
  (m * v), `0x0042a450` (v * m) and `0x0042a510` (v * m plus translation),
  written as BoundingBoxTree.cpp writes them. CollisionRotateRows,
  CollisionRotateCols and CollisionTransformPoint (CollisionShapeTests.h)
  compute the same as those three copies; the first two have no caller.
- CollisionInvertRigid (CollisionShapeTests.h): the rigid inverse on a copy
  (the transpose in place, then the negated translation dot products), which
  retail expands wherever a model is moved into another frame, as in ModelVsHull
  `0x00437c20`. CollisionInvertRigidRelFrame sums p.y in the order
  CollisionRelativeFrame `0x00432260` needs; HullVsModel uses it too.
- CollisionMatrixMultiplyInline, CollisionTransformPointInline and
  CollisionLengthInline: [SetTransform](#settransform).
- MatrixMultiplyInline: [HullVsModel](#hullvsmodel).

### CollisionAbs

Retail takes an absolute value with a compare against 0 (the constant
`0x00550484`) and an `fchs` when it is below, which is the code of this `?:`.
UpdateModelBounds and GetWorldBounds use it.

### UpdateModelBounds

`0x00434eb0`. Not exact: 1666/1885. The call pattern, size and frame match:
retail expands the Min argument's `operator-` but calls its Vec3 constructor
(`0x00404e60`), and calls `operator+` (`0x00421cb0`) for the Max argument,
because the inline budget runs out there. The named `lo`, the `continue`, the
`toModel` pointer and the guarded do-while spend retail's budget; the
measurements are in
[INLINE_BUDGET.md](compiler/INLINE_BUDGET.md#how-to-read-a-near-miss).

Left: retail clears i before the loop guard (+0x93; ours after it, +0x103),
which a for loop gives, but a for loop compiles its entry test as
`cmp [ebx], 0` where retail loads the count. The rest is slot offsets and
retail's `test eax, eax` before `fstp st(0)` (+0xfb)
([NONEXACT.md](NONEXACT.md#collisionobjectcpp)).

2026-12-19 (census 0.695, strict 1666/1885): `int i = 0` above the loop
guard, or `i = 0;` there, 473 (1884 bytes); the three axis rotations
interleaved 0.674; grouped by matrix 0.743 (448 aligned); z rotated first
0.814 but 464 aligned and 1884 bytes, an order nothing in the source
motivates, not kept; the six orders of the extent initialisers 0.672-0.702,
separate declarations or function-scope declarations 0.630.
`tools/frame_search.py`: four more uses of `ax` would give retail's slot
order (ax 0, ay 0xc, az 0x18); the instructions are otherwise retail's, so
the rest is the frame. `tools/mutation_search.py` (all kinds) raises
nothing.

2026-12-20: a typedef-prefix scan (k = 0..63 typedefs ahead of the unit,
`tools/sweep_variants.py`, 64 compiles) is flat at 1666/1885; shift score
0.589 (census 0.695). The `i` clear above the guard stays: the for loop that
gives it compiles retail's count load as `cmp [ebx], 0`.

### SetTransform

`0x00435830`. Not exact: 890/1684; row 56 of
[MATCHING.md](MATCHING.md#far-near-miss-triage) has the emulation check.

- Only the hull case expands the point transform (CollisionTransformPointInline)
  and the length (CollisionLengthInline, whose dot product `0x0040ae30` is a
  call at both expanded sites). The other cases call `0x0042a510` and
  CollisionLength `0x00435ec0`: the inline budget.
- The hull case writes its 4x4 product out (CollisionMatrixMultiplyInline)
  where the model case calls CollisionMatrixMultiply `0x00436500`. The
  bracketing is the decoded addition order: flat sums let VC6 reassociate
  terms, which changes finite results (a retained native control differs by
  one ULP). The parentheses model the arithmetic, not a recovered spelling.
  The per-element load order still differs (retail 3,2,1,4 / 1,3,4,2 / ...;
  [OPERAND_ORDER.md](compiler/OPERAND_ORDER.md#32-effects-on-operand-order-and-other-instructions)).
  The term-order dead end (about 40 forms): retail's rows 1-3 share one
  per-element order and row 0 has its own, consistent with leaf ages fixed in
  row 0. Element pointers (float views of out, a and b), references, swapped
  operands or terms, direct expansion in SetTransform, a hull-body helper,
  reassigned row pointers and the five bracketings with or without
  parenthesised products leave every row different; `m[i][j]` indexing or
  per-row pointers are dearer and make the point transform a call (per-row
  pointers reproduce row 1 only).
- The hull case names the previous and current body matrices (`prev`, `body`):
  retail keeps `&prev` in edx across the product for CollisionRelativeTransform's
  argument and spills `&body` (163 to 902 when they were named).
- The model loop (about 25 forms): retail holds `model` in ebx at the loop head
  (copied in the latch, so the empty-loop exit needs no copy). Reading
  `model->elements` into a block local first gives the ebx base and the
  stack-kept 0x198 offset, but enters the loop with a jmp and copies after it
  (863, d192; `e = model->elements; e += i` 882, d180). `e++`, char* or
  byte-offset strides, while and do forms and named prev and body element
  pointers score lower.

2026-12-20: a typedef-prefix scan (k = 0..63 typedefs ahead of the unit,
`tools/sweep_variants.py`, 64 compiles) is flat at 890/1676; shift score 0.710
(census 0.749). The hull case's 4x4 product sums in VC6's arena order
(OPERAND_ORDER 3.2), which a prefix does not move.

### CollisionLength

`0x00435ec0`. The squares are written out, `(x*x + y*y) + z*z`, instead of
CollisionDot of v with itself: the inline dot schedules z*z first. A length of
exactly 1 skips the square root.

### GetWorldBounds

`0x00436100`. For a shape type other than 0, 1 or 2 retail falls through with
uninitialised locals; the source leaves c, h and m unset the same way. Two
shapes give retail's code:

- diag(half) is three Vec3 row assignments from Math3D temporaries
  ([OPERAND_ORDER.md](compiler/OPERAND_ORDER.md#levers-from-session-14));
  element-wise stores trade two of the zero temporaries' stack slots
  (798/804), and inside an inline helper the assignments give a longer body.
- The centre is one sum per component, written x, y, z, translation
  (CollisionTransformPoint), which VC6 emits z product first
  ([OPERAND_ORDER.md](compiler/OPERAND_ORDER.md#source-shapes-measured-on-the-physics-class-c-near-misses));
  one term per statement schedules the diagonal's zero stores and the
  `pop edi/esi` pair elsewhere (727).

### TestAgainst

`0x00436430`. The filter, decoded: `other` must be another object with
`collidable` set and bit 0 of the byte at +0x31 (`isEnabled`). Then each side's
ignore list (pointer array +0x78, count +0x7c, mode +0x74) is consulted: a
listed partner is rejected when the mode is 1, an unlisted one when it is 0.
The survivor dispatches on `shapeType`. The list pointer is read inside the
loop (retail loads +0x78 after the count test), and a found flag rather than an
index test decides the mode check.

### HullVsHull

`0x00436720` (962 bytes). All three forward rotations are the one inline
CollisionRotateRowsTo reading `&b->worldTransform` directly. The named copy of
the contact normal decides the product orders (retail z, y, x for the two query
vectors and x, z, y in the scratch loop): passing `q->contactNormal` straight
to the by-value parameter sums the x row x, z, y (436/962), and a written-out
rotation through an `xf` pointer with a grouped loop helper stopped at 936
(stores through edi instead of retail's ebx, the loop's x and z products
swapped). With the copy named, VC6 keeps `&q->contactNormal` in ebx and starts
the copy before the first rotation's stores, as retail does
([OPERAND_ORDER.md](compiler/OPERAND_ORDER.md#levers-from-the-second-2026-10-11-pass)).

CollisionScaledProducts makes the three products before it fills the result;
VC6 then spills the z product and stores x and y after it, as retail does
([OPERAND_ORDER.md 1.3](compiler/OPERAND_ORDER.md#13-a-scalar-on-the-x87-stack-times-a-vector)).

### HullVsHullSwept

`0x00436af0`. Not exact: 844/852, with retail's size, frame (0x18) and
registers. As in HullVsHull, each rotation's product order follows whether it
reads the matrix through `xf` or directly. `contactCount` is cleared before the
relative-frame call; VC6 then puts the store between the call's pushes and the
call, as retail does, but only with the grouped rows of
CollisionRotateRowsNegated
([OPERAND_ORDER.md](compiler/OPERAND_ORDER.md#levers-from-the-second-2026-10-11-pass)).
Without the grouping the store is hoisted above the push setup (805), and
clearing it after the call gives 809. A `(float)` cast or outer parentheses on
each row also give 844; the grouping is used because the inverse helpers in
this file are written that way. It only helps on both helper uses (rows
grouped on one use only: 825). The negations and the scale go through
`operator-` and CollisionScaled, whose results come from CollisionVec3's
out-of-line constructor `0x00404e60`, as in retail.

Left (2 instructions): retail stores `zero.z` after the first rotation's x-row
`faddp`, the candidate one instruction before it. Inert at 844: all six orders
of the zero member stores at four positions, chained
`zero.x = zero.y = zero.z = 0.0f`, a Vec3 temporary or constructor, double, int
or `(float)` zero literals, a pointer to `q->contact`, the `xf` local removed or
not const, reference parameters or swapped parameter order for the helper, and
per-row grouping and cast combinations (64 for both uses, 64 for the first use
only). Dead probe stores after `xf`, either rotation, the call or
`contactCount` (k = 1..10) never align.

2026-12-20: a typedef-prefix scan (k = 0..63 typedefs ahead of the unit,
`tools/sweep_variants.py`, 64 compiles) is flat at 844/852;
`tools/register_web.py` every register on its own partner. Stays R
(CollisionObject's block-length interleave).

### HullVsModel

`0x00436e50`. Not exact: 2109/2205, with retail's instructions. rel is b's body
transform times the inverse of a's, through MatrixMultiplyInline:
MatrixMultiply `0x0042a1a0` expanded with its by-value operands, the operand
that aliases the output copied first. After the bounding boxes, each enabled
element of b gets HullVsHull's steps through the out-of-line vector helpers
(`0x0042a4b0` in, `0x0042a510` contact back, `0x0042a450` vectors back,
`0x0043c890` divide, `0x00428060` accumulate). Retail makes the node-position
calls (`0x004fc9a0`) and never reads their results.

Scheduling probe (2026-11-14, scratch only): the candidate differs from retail
in 11 instruction positions, all in where the integer call setup of
SweptBoxOverlap is interleaved with the last x87 terms of the product (retail
starts it six x87 instructions later). k stores of distinct constants to an
external int array, placed after `int hit = 0;`, move that interleave step by
step, and k = 80 gives the k = 0 pattern again; k = 74..78 give retail's
F/int/push pattern for the 70 instructions before the call (those counts also
grow the frame, so the function is still not exact). `x++` and `x = y * z` on
the array count about three each; stores before `if (a->swept)` do nothing. So
the interleave depends on how many instructions the block holds before the
tail, modulo 80, and retail's block behaves as if it held two to six fewer than
this source produces before scheduling. No source form with fewer was found:
`hit = 0` or the tree read at every other position (11..22), three swap
temporaries or a swap helper (26/237), float or constructor translation
temporaries (241/15), the inverse written out in the body (486), the product
taking references or a pointer (218..384), a named inverse (233/303), a
wrapper inline for both steps (521), block scopes (11), `/Zd`, `/Z7` or `/Zi`
(the same).

2026-12-20: a typedef-prefix scan (k = 0..63 typedefs ahead of the unit,
`tools/sweep_variants.py`, 64 compiles) is flat at 2109/2205;
`tools/register_web.py` every register on its own partner. Stays R.

### HullVsModelSwept

`0x004376f0`. Not exact: 695/707;
[NONEXACT.md](NONEXACT.md#collisionobjectcpp) has the diagnosis. rel is
the inverse of a's body transform times b's. The bounding boxes (a's box tree
root against the model bounds) come first, then HullVsHullSwept for every
enabled element of b, the contacts averaged into `q->contact`. Retail makes the
node-position call (`0x004fc9a0`) and never reads its result.

2026-12-20: a typedef-prefix scan (k = 0..63 typedefs ahead of the unit,
`tools/sweep_variants.py`, 64 compiles) is flat at 695/707;
`tools/register_web.py` every register on its own partner. Stays R.

### ModelVsHull

`0x00437c20`. Not exact: 712/716 (the push schedule of `add eax, 4` only). The
mean is written per component with the scale assigned inside the x product:
retail loads the scale first for x (`fld st(0); fmul sum.x`) and the component
first for y and z, while `sum * (1.0f / count)`, a Vec3 constructor, member
operators and a by-value helper all load the component first for x too
([OPERAND_ORDER.md](compiler/OPERAND_ORDER.md#source-form-levers-measured-on-the-2026-10-11-near-miss-pass)).

Session 19 (712 kept): a tree local before the call, `(const Vec3*)` casts and
an int overlap local give 712; the tree local at the top of the function 144.
2026-11-28, also 712: all 256 cast spellings of the SweptBoxOverlap arguments,
the hit and rel declaration orders, rel copy-initialised or assigned and then
inverted in place; worse: the element count read at the top (82), hit declared
late (204). This one, ModelVsModel, HullVsModelSwept and CollisionRelativeFrame
are each one scheduled instruction off and do not share a cause.

2026-12-20: a typedef-prefix scan (k = 0..63 typedefs ahead of the unit,
`tools/sweep_variants.py`, 64 compiles) is flat at 712/716;
`tools/register_web.py` every register on its own partner. Stays R.

### ModelVsHullSwept

`0x00437ef0`. Not exact: 857/906;
[NONEXACT.md](NONEXACT.md#collisionobjectcpp) has the diagnosis. Like
ModelVsHull, but rel uses the hull's body transform, a copy of the model box
(centre, half extents) is grown in place by GrowBoxByTransformedBox
`0x004290d0` and kept in sweptCenter and sweptHalfExtents, and each enabled
element is tested with HullVsHullSwept.

2026-12-20: a typedef-prefix scan (k = 0..63 typedefs ahead of the unit,
`tools/sweep_variants.py`, 64 compiles) is flat at 857/906;
`tools/register_web.py` one point swap (esi at +0x195). Stays R.

### ModelVsModel

`0x00438280`. Not exact: 705/710;
[NONEXACT.md](NONEXACT.md#collisionobjectcpp) has the diagnosis. rel is the
inverse of a's body transform times b's; after the two model bounds, every
element of b is tested against the whole model a with ModelVsHull.

2026-12-20: a typedef-prefix scan (k = 0..63 typedefs ahead of the unit,
`tools/sweep_variants.py`, 64 compiles) is flat at 705/710;
`tools/register_web.py` every register on its own partner. Stays R.

### ModelVsModelSwept

`0x00438550`. Not exact: 734/783;
[NONEXACT.md](NONEXACT.md#collisionobjectcpp) has the diagnosis. As
ModelVsModel with a's swept bounds (GrowBoxByTransformedBox) and
ModelVsHullSwept for each element of b, but the result is the last hit's
contact (copied out on each hit and back at the end), not the mean. Its rigid
inverse is expanded with its own term order (CollisionInvertRigidModel): the x
translation term pairs differ from CollisionInvertRigid, and y follows
CollisionInvertRigidRelFrame.

2026-12-20: a typedef-prefix scan (k = 0..63 typedefs ahead of the unit,
`tools/sweep_variants.py`, 64 compiles) is flat at 734/783;
`tools/register_web.py` one point swap (esi at +0x168). Stays R.

### TestMeshAgainst

`0x00438c90`. The mesh's box tree (+4) and matrix (+8) go through
TreeTreeQuery with mode 1; on a hit the normal in the box result is turned by
the hull's world transform (v * m). For a model, TestMeshBounds `0x004392c0`
rejects first and every enabled element is tested. Retail forms the element
address before it reads the enabled flag. CollisionRotateColsInPlace: retail
copies the vector to the stack before the three rows, and emits the x row's
terms x, y, z.

### QueryCollisions

`0x00438e70`. Two things look like mistakes and stay. In the vegetation branch
retail calls GetRadius twice and drops the first result (the source keeps the
unused `radius`). In the game-object branch retail null-checks Next's result as
a CollisionObject* and then as a GameObject* again (three tests per step),
which the round trip through the derived pointer type gives.

### TestMeshBounds

`0x004392c0`. The second model case sets `boundsB` before it reads
`other->shape`; reading the shape first swaps ecx and eax for `other` and its
shape type across the second switch.

### SphereTouchesObject

`0x004394f0` (cdecl; ObjectPicker.cpp calls it at `0x004b0a46`). Shape 2 and
any other shape report no contact, but retail keeps an empty case 2 in the
dispatch (the second `dec ecx`), so the source does too.

### CapsuleTouchesObject

`0x00439600` (cdecl, 532 bytes; BikeAI.cpp calls it at `0x00416105`,
`0x00416a9c` and `0x00416ccf`). The segment-parameter numerator and the
distance go through CapsuleSegmentDot, a by-reference inline dot grouped
(x + y) + z: retail multiplies v.y*d.y and v.x*d.x before v.z*d.z and consumes
v.z in place. The same grouping written in the expression
((v.y*d.y + v.x*d.x) + v.z*d.z, with or without parenthesised products) keeps
v.z on the x87 stack and pops it after the divide (four bytes longer); the
flat sum in any order, CollisionDot and by-value helpers emit v.z*d.z first
([OPERAND_ORDER.md](compiler/OPERAND_ORDER.md#source-form-levers-measured-on-the-2026-10-11-near-miss-pass)).
The denominator stays written out as (d.y*d.y + d.x*d.x) + d.z*d.z: the helper
with d twice is 2 bytes shorter.

### SegmentTouchesObject

`0x00439820` (cdecl). Not exact: 1309/1493, with retail's size and
instructions; [NONEXACT.md](NONEXACT.md#collisionobjectcpp) has the diagnosis.

- The closest-point pre-test is the inline helper SegmentPointDistance.
  Retail's frame (0xa8, each operator result in its own slot) comes from that
  helper being inlined. Binding each returned temporary to a const reference
  keeps it alive through the full expression while the dot product and the
  length go to the out-of-line Vec3DotCall and CollisionLength.
- The operators the pre-test calls are by-value views of the out-of-line Vec3
  operators: subtract `0x00421d00`, add `0x00421cb0`, dot `0x0040ae30`, length
  `0x00435ec0`. The arithmetic after a hit goes through Vec3Call (Vec3Call.h), a
  Vec3 whose constructor is the out-of-line `0x00404e60`, because retail calls
  that constructor inside the expanded operators.
- The hull case expands the rigid inverse (CollisionInvertRigidInPlace); the
  model case calls InvertRigidTransform `0x0042e2b0`, the bounds test
  SegmentBoxOverlap `0x004253b0` and, for each element, SegmentTreeQueryWithVertices
  `0x00429e60`. The model case tests every element; it does not read
  elementEnabled.
- The empty case 2 stays: retail tests it (the lone `dec eax`) and falls into
  the return 0.

2026-12-20: a typedef-prefix scan (k = 0..63 typedefs ahead of the unit,
`tools/sweep_variants.py`, 64 compiles) is flat at 1309/1493;
`tools/register_web.py` every register on its own partner. Stays R.

## Collision tick forwarding

`src/krusty2/CollisionObject.cpp` defines `CollisionObject::Tick(float)`
(`CollisionObjectTick.cpp` until W4 U5). Authentic VC6 SP3
`/O2 /GR /GX /MT /Z7` emits all 13 bytes at retail `0x00499ae0` exactly after
resolving its one call to `GameObject::Tick` (`0x004693d0`). No padding is
substituted for function bytes.

The unit is provisional, the class's unit: `0x00499ae0` is an identical-code
fold (with Overlay::Tick) inside krustyui.cpp's span, so it places no owner
and the method's place in the file is unknown (an `//! order` tag; it precedes
Render3D). CollisionObject.cpp holds every other out-of-line CollisionObject
method and emits its tables.

### Identity and receiver

CollisionObject's RTTI identifies the nonvirtual GameObject base at offset
12. Its secondary table `0x00551148` has slot 10 pointing to `0x00499ae0`.
The table's complete-object locator independently confirms the offset and
CollisionObject type. The primary QuadTreeObject base remains at offset zero.
The shared address used by other forwarding methods does not establish their
class identities.

The retail body copies the four-byte argument, calls `GameObject::Tick`, and
returns with `ret 4`. It performs no additional receiver adjustment: it is
entered on the secondary GameObject subobject. VC6 emits this convention from
the ordinary multiple-inheritance declaration. The natural qualified call in
the native fixture adjusts a complete CollisionObject pointer by 12 bytes.

ConstraintMethodCollisionModel's secondary table `0x005511f0` independently
identifies its override at `0x0043ba40`. That complete 37-byte body remains
strict: it conditionally invokes slot 11, then forwards the same secondary
receiver and float argument to CollisionObject::Tick. The existing complete
94-byte GameObject::Tick provider remains strict too. The collision object's
emitted table relocation uses the newly supplied method name at slot 10.

### Validation and limits

`tests/test_collision_tick.py` verifies both RTTI/base relations and table
identities directly from the hash-pinned retail image, decodes the complete
forwarder and caller, checks all three bodies strictly, and inspects the
compiled table relocation. The method's one call is GameObject::Tick's.

The native fixture links a copy of the method compiled from CollisionObject.cpp's
text, since that object does not link on its own; the copy is strict too and
imports only GameObject::Tick and the ordinary CRT floating-point marker.

That fixture executes the copy in 4,096 cases with complete
guarded object storage. A scripted GameObject::Tick boundary checks the exact
secondary receiver and raw argument bits, mutates both base regions, returns
varying signed values or throws after mutation. Inputs include signed zero,
finite values, infinities, quiet NaN and signaling NaN bit patterns. The
forwarder preserves these bits because it performs no floating-point work.
These are forwarding and exception-propagation checks; they do not establish
integrated collision scheduling or a running race.

Before the game linked, the isolated real link
`work/game-build/build-07vzkgwm/report.json` compiled 233 translation units and
reduced unresolved names from **310 to 309**. Only
`?Tick@CollisionObject@@UAEHM@Z` disappeared; no new missing name appeared.

```powershell
$env:PYTHONPATH='.'
$env:VC6_ROOT=(Resolve-Path work/vc6sp3-disc).Path
$env:MCM2_EXE=(Resolve-Path work/game/mcm2.exe).Path
python -m unittest discover -s tests -p test_collision_tick.py -v
python tools/build_game.py -j6
```

## CollisionObject initialized zero-vector connection

The constructor's two reads of retail `0x005797b0` now use the existing TU-local
`kVec3Zero` emitted by `Math3D.h`. `CollisionVec3` remains a provisional 12-byte
field view, expressed explicitly at these two assignments. This creates no new
storage or initializer and makes no claim of complete C++ type identity.

### Storage and constructor evidence

The three DWORDs at `0x005797b0..0x005797bc` occupy writable PE zero-fill storage.
Each component has exactly three encoded references: one initialization write
and two constructor reads. This scan does not exclude indirect accesses.
The CRT entry at `0x005660ec` points to the complete five-byte wrapper at
`0x004356f0`, which jumps to the complete 60-byte initializer at `0x00435700`.
That initializer stores three zero components in the same storage.

The complete 346-byte constructor at `0x00431e70` copies those components to
`hitPoint` at `+0xa0` and `hitNormal` at `+0xac`. Its primary vptr and secondary
GraphicsTest subobject at `+0xc` are unchanged. Authentic VC6 layout checks
establish the two 12-byte vector layouts, component offsets `0/4/8`, the two
destination offsets, and `sizeof(CollisionObject)==0xb8`.

### Preservation and limits

Both the canonical source and its then near-miss sample retained every
nondebug section, raw byte, flag, relocation addend and destination under exactly
one connection: the old external zero-vector name now resolves to the existing
private `_kVec3Zero` at BSS offset zero. The sample's capsule query has since moved
into the canonical source, whose complete object now has 136 sections/732
relocations. The same 60-byte
BSS and four `.CRT$XCU` entries remain; no other vector initializer changes.
The private before/after comparison excludes no filename sections. Retained
portable pins normalize only recognized source-path roots.

`tests/test_collision_object_zero.py` checks 9 complete strict bodies in the
canonical object: the constructor and all four vector initializers and their wrappers.
It checks the full objects, raw storage/reference evidence, CRT order and the
nine relocations to the local zero vector. Existing collision query, query-state
and point-storage suites also pass, including all 31 partial-body fingerprints.

This is complete byte, storage and ABI evidence for these reads and initialization;
it does not execute the entire CollisionObject constructor or prove integrated
collision behavior. The unused legacy declaration in `CollisionTypes.h` remains
outside this narrow change. Its obsolete canonical binding is removed.

Before the game linked, a real link attempt compiled all 258 translation units
and removed exactly the zero-vector import, reducing unresolved names from 228
to 227 with none added.

```powershell
$env:PYTHONPATH='.;tests'
$env:VC6_ROOT=(Resolve-Path work/vc6sp3-disc).Path
$env:MCM2_EXE=(Resolve-Path work/game/mcm2.exe).Path
python -m unittest test_collision_object_zero test_collision_connections test_collision_connections test_collision_point_storage -v
```

## Collision segment scalar calls

The complete `SegmentTouchesObject` candidate at `0x00439820` now uses the
existing `Vec3DotCall` twice and `CollisionLength` once for its bounding-sphere
pretest. The old `SegmentDot` and `SegmentLength` declarations referred to the
same retail destinations through const-reference signatures. The new calls
pass the same addresses through the existing pointer signatures.

| Provider | Retail VA | Complete strict body |
| --- | --- | ---: |
| Vec3DotCall | `0x0040ae30` | 29 bytes |
| CollisionLength | `0x00435ec0` | 74 bytes |

The numerator and final distance receive vectors returned by the unchanged
by-value addition/subtraction calls. Binding each returned vector to a const
reference and taking its address retains that temporary until the end of the
full expression. No vector copy, arithmetic operation, wrapper or lifetime
extension beyond the call is added. The length call views the same three float
words through `CollisionVec3`; both layouts retain offsets 0, 4 and 8.
`CollisionLength` is already defined in the same production translation unit.

Authentic VC6 comparison preserves every byte of the **1,493-byte caller**, its
stack slots, call argument order, cleanup and return handling. It remains a
nonexact candidate with **1,309 matching positions** against retail. All **135
nondebug sections and 722 relocations** of `CollisionObject.cpp` are unchanged
under only the two named provider substitutions. The old external length
reference resolves to the already-defined canonical section and offset.
Compiler-local label spellings are compared by their actual destinations.

`tests/test_collision_connections.py` proves both complete providers
strict, verifies the three actual caller relocations and corresponding retail
call counts, and retains 193 strict cases and all 31 complete partial
fingerprints, including the aggregate that includes `CollisionObject.cpp`.
The existing native query fixture still passes 10,535 boundary cases; these
are query-helper tests, not a new end-to-end segment simulation. The scalar
connections are established by complete caller preservation and strict
provider bytes. Addition/subtraction call views remain unresolved.

The isolated real link `work/game-build/build-n263_9t1` compiles 228 translation
units and removes exactly the two old scalar names: **323 to 321 unresolved
symbols**, with no added missing names. The final composition preserves all
227 old objects, 10,512 nondebug sections and 45,428 relocations under these
two substitutions. Private proof is in `work/game-build/round34-all-objects.json`
and `work/game-build/collision-vector34/independent-review.json`.

```powershell
$env:PYTHONPATH='.'
$env:VC6_ROOT=(Resolve-Path work/vc6sp3-disc).Path
$env:MCM2_EXE=(Resolve-Path work/game/mcm2.exe).Path
python -m unittest discover -s tests -p test_collision_connections.py -v
```

This preserves an existing incomplete collision candidate. It does not prove
complete collision behavior, source ownership, startup, menus or racing.

## Collision ownership and scene traversal

CollisionObject now calls five existing source implementations through their
canonical declarations. No provider body changes and no forwarding wrappers
are introduced.

| Provider | Retail entry | Complete bytes | Direct caller sites |
| --- | --- | ---: | ---: |
| FreeBoxTree(QueryTreeNode*) | `0x42a160` | 52 | 3 |
| GameObject::AppendClassName(GameObject*) | `0x469ce0` | 201 | 1 |
| SoultreeObject::CountNodes | `0x4fda30` | 46 | 2 |
| SoultreeObject::CollectDescendants | `0x4fda60` | 76 | 2 |
| D3DIMSoultreeObject::NodeMovesVertices | `0x445060` | 91 | 2 |

All complete providers and their five affected caller bodies match strictly
with relocations resolved: hull cleanup (`0x431da0`, 71 bytes), mesh cleanup
(`0x431e50`, 32), CollisionObject construction (`0x431e70`, 346), model shape
construction (`0x4324b0`, 615) and model shape reading (`0x43a050`, 387).

### Boundaries and retained behavior

Tree destruction receives the unchanged allocated root address. Its marker at
offset zero determines whether to recurse through the children at `+0x1c/+0x20`
before deleting the node. Leaf storage can be shorter than the 36-byte interior
node; the negative marker prevents those child accesses. The caller retains
its null checks. The declaration in BoundingBoxTreeQueryFunctions.h avoids
importing the query TU's unrelated inline helpers and vector constants. Keeping
this interface separate from the builder header also preserves VC6's existing
instruction scheduling in the tree-builder sample.

The removed GraphicsTest declaration hid the existing inherited GameObject
method. CollisionObject's receiver and explicit owner argument both still
point at the GameObject subobject at `+0xc`. Retail RTTI places GraphicsTest
and GameObject there, and the complete constructor preserves both adjustments.
The supplied method reads RTTI and updates GameObject's class-name buffer at
`+0x28`; treating the complete CollisionObject address as that receiver would
be wrong.

Scene traversal retains primary Soultree addresses and the same mutable output
array. CountNodes includes the receiver, its sibling chain and descendants;
CollectDescendants appends children before recursively visiting their children.
The caller continues to seed element zero and initialize the count to one.
ReadModelShape still climbs the parent field at `+0x13c` before counting.
No change is made to these traversal or array-allocation semantics.

The former Accepts call names now resolve to NodeMovesVertices. Its decoded
body indexes the selected model LOD, walks surface vertex groups and tests
whether a group has the supplied scene node and a positive vertex count.
The caller's existing integer argument is passed unchanged as that LOD index;
the semantic names remain inferred. Model receivers retain their primary
address, independently of the model's GameObject secondary base.

### Verification

The private same-path before/after comparison covers CollisionObject,
BoundingBoxTreeQuery, soultree, GameObject and D3DIMSoulTree: all **463 nondebug
sections and 2,239 relocations** preserve bytes, attributes and destinations
under only these five verified external-name substitutions. No instruction
bytes, relocation addends or function extents are excluded.

An independent fresh compilation against published `7dd638b8` also preserves
the complete tree-builder sample: all 42 nondebug sections and 294 relocation
destinations, with no name or filename normalization. GatherModelTriangles
retains its full 1,627 emitted bytes and 26 relocations; its 1,622 matching
positions remain explicitly nonexact. The separate query interface is included
in this final proof (`work/game-build/tree25-review/proof.json`).

The inherited-member cleanup changes one nonadmitted CreateRacers sample's
instruction scheduling. Within its complete 13,428-byte body, offsets 538–544
exchange `MOV EBX,1` and `XOR EDI,EDI`. These independent register writes have
the same final registers and flags, no memory effects, and no interior branch,
symbol or relocation destination. All other body bytes and all 1,929 relocations
across the sample's 206 nondebug sections are preserved. Matching positions
improve from 13,390 to 13,396; this remains explicitly nonexact.

`tests/test_collision_connections.py` verifies all ten complete bodies,
ten direct call sites, retail CollisionObject RTTI, the compiler's `+0xc`
GameObject conversion and separately compiled actual scene/query layout views.
The fixture includes the real local CollisionSourceNode declaration.

Before the game linked, the isolated real build `build-3fd68y1r` compiled
212/212 translation units and removed exactly five unresolved names, reducing
420 to 415 without additions. This establishes source connections, not
integrated shape loading, collision or racing.

```powershell
$env:PYTHONPATH='.'
$env:VC6_ROOT=(Resolve-Path work/vc6sp3-disc).Path
$env:MCM2_EXE=(Resolve-Path work/game/mcm2.exe).Path
python tests/test_collision_connections.py
python tools/build_game.py -j6
```

## Bike collision placement connection

Bike primary slot 33 (`0x00406a50`, 135 bytes) now calls the existing
`CollisionObject::SnapPlacement` instead of the provisional
`BikeA38::SnapPlacement` declaration. The receiving expression uses the
already shared collision base of `Wrecker::collisionModel`; no wrapper,
class layout change, or new provider is introduced. Other BikeA38 fields and
the old declaration remain to avoid unrelated header changes.

The complete caller loads Bike's Wrecker pointer at `+0x604`, loads its
collision model at `+0x38`, and calls `0x00435fe0` at `0x00406ac8`. Independent
producer evidence comes from `Wrecker::CreateBodies` (`0x005301c0`, 995 bytes):
the allocation is `0x10c`, the constructor call at `0x00530304` targets
`ConstraintMethodCollisionModel` at `0x0043b8d0`, and the unadjusted returned
pointer is stored at `Wrecker+0x38` by `0x00530313`. A separate `+0xc` address
is formed for GameObject dispatch; it is not the stored primary pointer.

The full 121-byte constructor calls CollisionObject's constructor with its
original primary receiver and writes the primary/secondary vtables at offsets
zero and twelve. RTTI independently records CollisionObject at zero and
GameObject at twelve. Native pointer conversions check the same offsets.
The semantic placement names are reconstructed; the target identities and
offsets come from these instructions, complete byte matches and RTTI.

`SnapPlacement` is the existing strict 17-byte body at `0x00435fe0`. It calls
the strict 36-byte `UpdatePlacement` at `0x00435fb0` twice. The latter first
synchronizes the transform, then reloads the global quadtree and this object's
broadphase flag before deciding whether to update its cell.

A same-path VC6 comparison preserves all **242 nondebug sections and 1,089
relocations** of Bike.cpp under only the documented external-name substitution.
There is no Bike source aggregate. The seven complete nonexact Bike functions
retain their resolved fingerprints and scores; none is promoted by this change.
Private comparison evidence is in `work/game-build/bike-snap36/proof.json`.

`tests/test_bike_snap_placement.py` checks all 52 strict Bike target rows, the
seven complete partial fingerprints, the full producer/constructor bodies,
the actual caller relocation, and both placement functions in their complete
canonical object and in the isolated native execution object. There is no
retail dispatch in the production build or this native fixture.

The native fixture runs **10,240 cases** through the actual two placement
functions. Transform synchronization and quadtree-cell updates are explicit
scripted boundaries. An independently planned byte-state oracle checks the
primary receiver, both pass orders, post-callback global/flag reloads, every
byte of the prepared collision object and guards, and exceptions after each
reached boundary. Positive and negative nonzero flags, null/non-null trees,
and mutations between passes are covered. This does not execute transform
math or quadtree insertion and does not establish integrated vehicle physics.

Before the game linked, the isolated real link `work/game-build/build-ca3o0osm`
compiled 231 translation units and removed exactly the obsolete BikeA38 method
name: **315 to 314 unresolved symbols**, with no newly missing names. This does
not establish startup, menus or racing.

```powershell
$env:PYTHONPATH='.'
$env:VC6_ROOT=(Resolve-Path work/vc6sp3-disc).Path
$env:MCM2_EXE=(Resolve-Path work/game/mcm2.exe).Path
python -m unittest discover -s tests -p test_bike_snap_placement.py -v
```
