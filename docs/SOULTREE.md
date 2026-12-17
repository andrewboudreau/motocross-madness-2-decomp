# soultree.cpp

`src/krusty2/soultree.cpp`: SoultreeObject, the scene-graph node. Models and
characters are nodes, and each physics body moves one. A node keeps its place
in the hierarchy, its local and world matrices, its bounds and its quadtree
cell, and reads hierarchies from model files and parameter blocks. The layout is
SoultreeObject.h's; the method names come from behaviour (tier 3). Related
pages: [SOULTREE.md](#soultree-transform-candidates) (the matrix and
direction transforms and their behaviour test),
[SOULTREE.md](#rendering-scene-scale) (Scale's behaviour review),
[SOULTREE_HIERARCHY_CONNECTIONS.md](SOULTREE_HIERARCHY_CONNECTIONS.md) and
[the wave-10 slice](PHYSICS_VALIDATION.md#wave-10-soultree-and-box-tree-query-slice).

## Unit evidence

- Confirmed: SoultreeObject methods push `D:\aardvark\VC\krusty2\soultree.cpp`
  at four allocations (`analysis/source_xrefs.json`, `config/units.json`).
- The unit starts at the constructor (the first SoultreeObject vptr write),
  right after SkyCube's code ([UNATTRIBUTED.md](UNATTRIBUTED.md)), and ends
  with its vector initializers ([INITIALIZERS.md](INITIALIZERS.md)) and the
  out-of-line transpose; SoultreeMaterial.cpp follows
  ([SOULTREEMATERIAL.md](SOULTREEMATERIAL.md)). SelectiveGravityModel, Shock,
  SkyCube, soultree, SoultreeMaterial is alphabetical order
  ([ORIGINAL_UNITS.md](ORIGINAL_UNITS.md#evidence)).
- The node array (`g_soultreeNodes` with its count and capacity) directly
  follows the unit's vectors in `.bss`, and only RegisterNode and
  UnregisterNode write it, so it is defined here (strong inference).

## Status

66 of the unit's 68 targets are strict exact under `vc6_o2_ml`, the vector
initializers and the transpose COMDAT among
them; the two `//! nonmatching` functions, SetMatrixIn and Scale, are the
rest. [NONEXACT.md](NONEXACT.md#soultreecpp) records their scores and
diagnoses, row 45 of [FAR_MISS_TRIAGE.md](FAR_MISS_TRIAGE.md) SetMatrixIn's
triage. The `//!` tags
in the source point at the entries under [Functions](#functions), and
SoultreeObject.h's at [Header](#header).

```bash
python tools/run_physics_samples.py --strict --source src/krusty2/soultree.cpp \
  --vc6-root "$VC6_ROOT" --exe "$MCM2_EXE"
```

## Header

`src/krusty2/SoultreeObject.h` is the one declaration of the node that
soultree.cpp, the physics code (through Math3D.h) and the rendering code
(D3DIMSoulTree.h, whose D3DIMSoultreeObject derives from it) share; the views
it replaced agreed with it on every member offset. The rendering code spells
vectors as Vector3 (MatrixUtil.h) where the header uses Vec3: both stand for
one 12-byte vector type. The Vector3 overloads name the same retail
functions; the build links the Vector3 LocalToWorldPoint to the Vec3
definition (`config/game_build.json` `link_aliases`).

- Class: RTTI `.?AVSoultreeObject@@` with the bases QuadTreeObject (+0) and
  GameObject (+12). The constructor `0x004fb2b0` writes both vptrs
  (`0x00557c18` at +0, `0x00557c40` at +12) and sets the transform members
  (offsets tier 1). The non-virtual methods belong to the class because each
  begins with UpdateWorldMatrix (`0x004fb4f0`), which reads worldValid and
  parent (+0x138, +0x13c), members the constructor sets, and they lie beside
  the soultree.cpp `__FILE__` references (tier 2).
- Size 0x1a4: InitializePhysics (SoultreePhysicsBaseObject slot 2) allocates a
  node with `operator new` of 0x1a4 bytes (tier 1).
- Node record: the constructor zeroes +0x14c..+0x188 (hidden through
  subtreeBoundsHalfExtent). LoadHierarchy (`0x004fdc00`) reads +0x14c, then
  +0x154..+0x18b, in this order; CopySubtree copies +0x14c and clears +0x154
  (offsets tier 1, roles tier 3). `name` fills the space up to localMatrix;
  its declared size is not known.
- Signatures: SetAxes (`0x004fbd10`) copies its seventh and eighth arguments
  into SetAxesPtr's `orthogonalize` and `keepZ` unchanged (`mov`/`push`, no
  conversion), so both are ints (tier 1). SetAxesPtr's signature is tier 2,
  its role tier 3. AccumulateBounds' signature comes from its caller
  UpdateSubtreeBounds (tier 2). SetAxesIn's data flow is read from the code
  (tier 2); its argument names and keepZ's role are tier 3. TranslateIn's
  behaviour is tier 2.
- Names: tier 3, from the decoded bodies the header comments describe: the
  hierarchy helpers MarkSubtreeDirty through Scale, RegisterNode,
  UnregisterNode, every method from SetPositionInFrame on, the primary virtual
  methods, the axis names of GetAxesIn and GetAxes, and the members.
  [NAMING.md](NAMING.md) has the member rows (hidden, boundsFound,
  drawsItself, prevSibling, inQuadtree and the two after it).

### GetPosition

`0x004fc970` writes the local translation to `*out` and returns out in eax
(tier 1). Its callers (`0x00501c20`, `0x005040f0`) pass the address of the
member they fill directly, which a by-value return does not reproduce under
VC6, so the declaration has the explicit out pointer (tier 2).

### SetPositionVec3

`0x004fc630`, the float SetPosition, spelled with the position as one Vec3.
The pose callers in D3DIMSoultreeMotnctrl (slots 4 and 6) copy a Vec3 into
the argument area word by word (tier 2); the declaration exists so that they
keep that call shape. Its two spellings are defined in soultree.cpp (Vec3,
after SetPosition; `SoultreePositionValue.cpp` until W4 U5) and
`D3DIMPositionValue.cpp` (Vector3).

## Functions

### MatrixProduct

MatrixMultiply's body (BoundingBoxTree.cpp, `0x0042a1a0`), the same
text, as a file-static inline with const-reference operands.
UpdateWorldMatrix and SetMatrixIn's frame branch use it where retail has the
4x4 product inline; SetAxesIn, RotateAbout and Rotate call MatrixMultiply,
as retail does.

### RotateByRowsTo

Takes v by value. GetMatrixIn, SetAxesIn and AccumulateBounds pass the vector
they rotate as both v and `*r`, so VC6 copies it first, as retail does: the x
row reads the original, the y and z rows the copy
([the wave-10 slice](PHYSICS_VALIDATION.md#wave-10-soultree-and-box-tree-query-slice)).
Returning a Vec3 instead (a named result, `Vec3(...)`, or a by-value result
assigned back) leaves the copy out: GetMatrixIn 308/494.

### SetMatrixIn

Not exact: 1075/1096; size, frame, calls and slot order as retail. The
`lea`/`push` of the first transpose's argument comes two x87 instructions
early: before the delta.y store, where retail has it before the delta.z
store. Building delta with the Vec3 constructor makes VC6 call
TransposeRotation3x3's out-of-line copy for both transposes and puts the two
matrices in retail's slots; that and the main forms tried are in
[SOULTREE.md](#soultree-transform-candidates) (passing `&localMatrix`
without the `local` pointer also keeps `this` in ebp). Also worse: delta taken
from `*m` before the copy (224), parentWorld declared after transposed (107).
With three component stores (262) these change nothing: `operator-` on
`*(Vec3*)&transposed._41`, `else if (frame)`, const& casts on MatrixProduct's
arguments, one to eight empty blocks before the transpose.

### CrossOfYAndZ

SetAxesIn's orthogonalising cross product y x z, written with z's components
as the left factors, the order of retail's loads. Every product is bracketed:
without the brackets VC6 stores the y and z copies before the r.y and r.z
`fsubp`, where retail stores them after
([the cross-product copy](VC6_OPERAND_ORDER.md#31-the-cross-product-copy)).

### SetAxesIn

Exact with one `Vec3 x` for the orthogonalising cross product and row 0
([SOULTREE.md](#soultree-transform-candidates)). Retail's frame, from esp:
z, y, the slot x has, one slot for all five call results and the inline
cross's result, then pos. With a separate `normal` in the orthogonalize block
VC6 colours normal with the later call results, and the slots come out as
temporaries, pos, normal (1137, the same instructions).

Also needed: the row-0 cross product through a named Vec3; in the
frame == this product, localMatrix as a and axes as b (retail copies axes into
the last argument first); localMatrix through a pointer held across the parent
branch; the delta rotated into itself (RotateByRowsTo); CrossOfYAndZ's
brackets.

While `normal` was a second local these did not regroup the slots: dropping
the z/y block, braces around x, normal at block scope or no named normal, a
constructor-form CrossOfYAndZ, inline helpers for the orthogonalise step and
the row stores (1129), the pos, axes and end stores as Vec3 copies. x
initialised from the cross ahead of the orthogonalize test (177) and z, y and
x at function scope (475) are worse.

### RotateAboutPoint

Exact with each row one expression. The first block's rows and the second
block's x row group the z and y products, which VC6 emits before the x
product. Accumulating the first block one term per statement puts the second
SetPosition's `&p` push before the y row's store instead of after the z row's
products.

### Scale

Not exact: 618/630, size exact; [SOULTREE.md](#rendering-scene-scale) is the
behaviour review. Retail writes localMatrix = diag(x, y, z, 1) * localMatrix
in place from a copy, 13 of the 16 elements (the translation stays), then
invalidates the world matrix. The prologue, the frame, the copy through
ScaleProduct's by-value parameter and rows 2 and 3 match.

Retail's term order per element (decoded): row 1 k = 2, 3, 4, 1 (m loaded
first in the k = 3 and 4 products, s._12 loaded before the copy), row 2
k = 4, 3, 1, 2, row 3 k = 4, 2, 1, 3, and _44 k = 2, 1, 3, 4; the diagonal term
comes last each time, folded to the parameter or to m._44. Writing _11.._13 as
k = 1, 3, 2, 4 and _14 as k = 3, 1, 2, 4 (a greedy per-row search of all 24 term
orders) lifts 596 to 618. Left: the k = 3 product of _11.._14 loads s._13 first
where retail loads m._3j first, and two _44 products.

The s._13 operand order does not move with factor order, parameter order,
`const&` for either operand, no `local` pointer, regrouping (four groupings) or
the local count. The local count moves the term order
([period 32](VC6_OPERAND_ORDER.md#24-function-local-definitions-and-x87-term-order-period-32);
the counts in Scale and ScaleProduct add up), with windows at 6-7 (_44), 9-10
(row 3), 12-13 (row 2) and 15 (row 1): seven extra locals reach 620/630 with
_14 back in written order. With the present form every count 0..31 stays at
618, and the written k order is no better at any count. Locals of any type
count one each; unused uninitialised ones and extra statements count nothing.

Earlier forms: a full 16-element product with the translation restored, a
temporary result, SetIdentity or reversed diagonal stores, and accumulation
(`t += ...`); with both operands by value, as MatrixMultiply takes them, VC6
reads the unmodified `s` in place. The 13 products written out in Scale on a
`Matrix4 m = localMatrix` copy, in written or k = 1, 3, 2, 4 order: 45-52 (661
bytes) stored to the member, 580-586 through the `local` pointer, s._13 still
first. Row 1 written literally in retail's order: 550; with its three
off-diagonal terms parenthesised 591 or 547; m._3j first in the present order
606; the diagonal stores in reverse order 618; no `local` pointer 38.

### LocalToWorldPoint

Exact. x and y accumulate statement by statement, as in LocalToWorldDirection;
z is one expression whose first two products are bracketed. That issues the
result pointer's `mov ecx, eax` before z's last `faddp`, as retail does
([VC6_OPERAND_ORDER.md](VC6_OPERAND_ORDER.md#32-effects-on-operand-order-and-other-instructions));
z written as statements keeps the `faddp` first (164/168).

### InvertRigid

Reads the translation into the scalars z, y and x before the products, which
gives retail's term order in the y row and the integer moves of the
transpose's second swap; with m._41.. read in place WorldToLocalPoint scores
273/285. WorldToLocalPoint and WorldToLocalDirection share it; Wrecker's rigid
inverse needs the same form
([VC6_OPERAND_ORDER.md](VC6_OPERAND_ORDER.md#levers-from-the-second-2026-10-11-pass)).

### WorldToLocalDirection

Exact. It inverts its copy of the world matrix with InvertRigid, like
WorldToLocalPoint. VC6 deletes the translation row, which nothing reads, but
those products still decide the x row's load order (v.x before m._11), which a
bare transpose does not give ([SOULTREE.md](#soultree-transform-candidates),
[VC6_OPERAND_ORDER.md](VC6_OPERAND_ORDER.md#levers-from-session-14)).
RotateDirection takes v by value, as retail copies it to the stack, and groups
the y row's x and y products: the flat sum loads them in the other order.

### AccumulateBounds

Exact. It needs the in-place transforms (FramePointTo and RotateByRowsTo with
one vector as input and output: the x row reads the original, the y and z rows
the by-value copy), hi built through Vec3's out-of-line (x, y, z) constructor,
and MinValue and MaxValue, which keep the loaded corner on the x87 stack and
store it unconditionally. Retail calls that constructor (`0x00404e60`,
thiscall, `ret 0xc`); Vec3Call (Vec3Call.h) declares it out of line so that VC6
emits the call ([VECTOR_CONSTRUCTORS.md](VECTOR_CONSTRUCTORS.md#vec3call)).

### GetWorldBounds

Exact. The row groupings of w are in
[SOULTREE.md](#soultree-transform-candidates). The rest: the Math3D Vec3
axis locals (their zero stores are dead) give retail's frame (c, the axes, w,
a); w built with the Vec3 constructor makes VC6 consume w in the hi adds and
pop ext at the end; the nine |a| terms as float locals avoid the `fxch` pairs
of plain sums.

## Other notes

- TransposeRotation (by reference) and TransposeRotation3x3 (by pointer) are
  the same transpose. GetMatrixIn, SetAxesIn and InvertRigid have it inline;
  SetMatrixIn calls TransposeRotation3x3's out-of-line copy, the COMDAT VC6
  places after the unit's vector initializers (`0x004fefb0`, exact). Whether
  one helper gives every site is not measured.
- UpdateLocalBounds is empty in the base node, and the linker folded it into
  a shared empty body (`0x00464e90`, /OPT:ICF), so its place in the unit is
  unknown; it follows CreateNode, the slot before it.

## Rendering scene scale

### Functional build review

`src/krusty2/soultree.cpp` supplies the existing rendering call view of
the complete scale operation at `0x004fd340`. VC6 SP3 `vc6_o2_mt` emits 630
bytes, with 618 resolved matching positions. It remains reviewed nonexact:
floating-point operand ordering differs in twelve byte positions. No flags,
link aliases, wrappers, or reference patches compensate for that difference.

The body uses the thirteen-store matrix product `ScaleProduct`, a file-static
inline in soultree.cpp next to `Scale`. The test cuts the method and its inline out of the unit into a standalone object
for the console harness; that object's body and relocations equal the unit's.
Original TU ownership and the semantic naming of shared layout fields remain
inferred.

### Receiver and operation

The two unchanged real callers construct a D3DIM model through `0x0043f160`
and retain its primary pointer: Arcade stores it at `+0x2c`, LightSource at
`+0x98`. Their calls at `0x0040146c` and `0x0049e2eb` pass that pointer directly
to scale. The complete 275-byte constructor and both complete caller target
sets remain strict. Raw model RTTI confirms primary object offset zero and a
distinct GameObject view at offset twelve; no secondary-pointer adjustment is
introduced. The retained regression checks the constructor, stores, reloads,
argument preparation and direct call instructions.

The method snapshots all 64 matrix bytes, forms a diagonal scale matrix, then
writes offsets 0 through 44 and offset 60 in the observed order. Translation
bytes at offsets 48 through 59 remain untouched. Zero products remain explicit
because removing them would change exceptional floating-point behavior.
The method invokes the actual cache invalidation operation at `0x004fb850`.

### Validation and limits

`tests/test_soultree_scale.py` passes 43 strict caller/helper comparisons and
99,827 native comparisons against the hash-pinned retail operation. Both sides
execute their own actual invalidation, sibling and subtree helpers. Extracted
helpers are independently strict and equal their complete canonical emissions.
The test also independently recompiles the candidate with the game command
and compares every nondebug section and relocation.

The native cases include ordinary and finite edge inputs, selected infinities
and NaNs, deterministic raw finite values, all four rounding modes and three
precision modes, cache masks, matrix-derived arguments, protected node/storage
pages, and individually unmasked exception classes. It compares prepared
node/guard bytes, cache state, floating-point control/status, and fault kind,
address and observable memory. Independent oracles check diagonal scaling,
cache propagation, a progressive write fault, and the null-receiver read fault.

These finite cases do not prove all floating-point inputs equivalent. Fault
instruction addresses, the saved x87 register stack/TOP, and exception resumption
are outside the comparison. Prepared raw storage does not exercise construction,
destruction, scene loading or gameplay. The game still must link before startup,
menus and racing can be tested.

```powershell
$env:PYTHONPATH='.;tests'
$env:VC6_ROOT=(Resolve-Path work/vc6sp3-disc).Path
$env:MCM2_EXE=(Resolve-Path work/game/mcm2.exe).Path
python -m unittest test_soultree_scale -v
```

## Soultree transform candidates

SetMatrixIn, SetAxesIn, WorldToLocalDirection and GetWorldBounds are in
`src/krusty2/soultree.cpp`. SetMatrixIn is a
reviewed nonexact candidate; the others are strict exact.

| Method | Retail VA | Retail / VC6 bytes | Remaining difference |
| --- | --- | ---: | --- |
| WorldToLocalDirection | `0x004fd710` | 209 / 209 | Strict exact in `soultree.cpp` |
| SetMatrixIn | `0x004fb8c0` | 1096 / 1096 | 1075/1096: one lea/push of the first transpose argument scheduled two x87 instructions early |
| SetAxesIn | `0x004fc050` | 1171 / 1171 | Strict exact in `soultree.cpp` (one `x` local for both cross products) |
| TransposeRotation3x3 | `0x004fefb0` | 41 / 41 | Strict exact helper, unchanged |
| GetWorldBounds | `0x004fe8a0` | 618 / 618 | Strict exact in `soultree.cpp` (per-row sum shapes, below) |

The class is confirmed by SoultreeObject RTTI, its two vtable writes and the
`+0/+0xc` base offsets. Attribution of these nonvirtual methods follows the
decoded field offsets and calls to UpdateWorldMatrix within the unit bracket
([SOULTREE.md](#unit-evidence)). Method names remain inferred.
The existing physics view receives the complete node pointer without a base
adjustment. Local and world matrices are at `+0xb8/+0xf8`, world validity at
`+0x138` and the parent pointer at `+0x13c`.

WorldToLocalDirection updates the world matrix, copies it, inverts the copy
with the same InvertRigid as WorldToLocalPoint and returns the rotated direction
through the x86 hidden result buffer. VC6 removes the inverse's translation row,
which nothing reads, so the code is a transpose of the rotation. The removed
products still decide retail's x87 load order: the `m._11` leaf is created before
`v` is copied, so the x row loads `v.x` first. The y row groups its x and y
products (`v.z * m._32 + (v.x * m._12 + v.y * m._22)`, the best of the twelve
order-and-grouping shapes of a three-term sum).

GetWorldBounds writes the centre's x row flat (`c.x * _11 + c.y * _21 + c.z *
_31 + _41`) while the y and z rows group their last two products; that moves
`pop esi` before the a[2][2] store as in retail. Grouping all three rows alike
does not; a per-row sweep of the twelve sum shapes found the mixed form. The
other source shapes it needs are in [SOULTREE.md](#getworldbounds).

SetMatrixIn delegates to SetLocalMatrix when the frame is the node itself.
Otherwise it converts the caller's matrix in place through a nonnull frame,
then expresses that matrix relative to the parent and invalidates the node's
world matrix. Both the caller's input matrix and the node's local matrix may
change. The collision-area matrix product now uses its existing canonical
`CollisionMatrixMultiply` spelling and definition at `0x00436500`; no adapter
or additional matrix implementation is supplied.

SetMatrixIn builds the parent-relative translation with the Vec3 constructor
(`Vec3 delta(transposed._41 - parentWorld._41, ...)`). With three component
stores instead, VC6 expands the first transpose inline and gives the two
matrices the opposite stack slots (262/1096, 1134 bytes); the constructor form
calls `0x004fefb0` twice like retail and reaches 1075/1096 at retail size. The
one remaining difference is the scheduling of the first transpose's
`lea ecx,[esp+0x50]; push ecx` (two x87 instructions early). Assigning
`Vec3(...)` (255, frame 0x9c), `TranslationOf(transposed) - TranslationOf(parentWorld)`
(870, three extra calls) and passing `&localMatrix` without the `local` pointer (122:
the tail is duplicated) are worse. `emu_diff.py soultree_set_matrix_in` runs 800
cases with 0 mismatches.

SetAxesIn constructs the rotation from the supplied axes, optionally rebuilds
one axis through cross products and normalizes both. The initial cross product
is axisY cross axisZ. For `frame == this`, it multiplies by the previous local
matrix and returns after invalidation. Other frame/parent paths restore the
saved local translation before invalidating. This distinction and the mutation
order are retained from the full decoded retail body.
One `Vec3 x` at the block's scope holds the orthogonalising cross product and
later row 0, where an earlier candidate had a separate `normal` in the
orthogonalize block (1137/1171 with the same instructions). Retail keeps the
two in one 12-byte slot and every call result in another; blocks, inline
helpers and scope changes did not make VC6 colour two locals that way, the
reused variable does. BikeAI `0x0040e510` needed the same lever
([BIKEAI](BIKEAI.md)).

### Functional build review

`tests/test_soultree_transform_behavior.py` links the actual standalone VC6
candidate objects and executes all three complete methods against the
hash-pinned retail image. It checks their COFF function extents independently,
the strict 41-byte transpose, the strict WorldToLocalDirection (cut out of
`soultree.cpp` with its inline helpers), all external direct-call destinations and the
nine node-cache call sites instrumented by the private fixture. No production
instructions or production linker behavior are changed for the test.

The 86,016 scenarios compare every byte of four node objects, external matrix
and vector storage, result storage, and ordered cache-call events. They vary
null/self/other frames, null/self/other parents, cache-valid flags, rigid and
general matrices, finite fractional values with varied exponents, zero and
parallel axes, and all orthogonalization flag combinations. The hidden return
buffer must also be returned in EAX. Vector results include exact input/output
aliasing and four/eight-byte overlap in both directions; axis inputs include
identical, overlapping and independently selected buffers. Matrix inputs can
overlap local/world storage in each participating node.

UpdateWorldMatrix, InvalidateWorldMatrix and SetLocalMatrix are scripted in
this differential test. The arithmetic dependencies execute the same retail
bodies in both runs; their actual canonical source providers remain covered
by the separate strict physics checks and the real game link. This establishes
the candidate callers' behavior under the tested cache actions and finite
inputs. It does not prove recursive scene-cache integration, universal NaN
payload behavior, or running gameplay. The reference mapping and dependency
substitution exist only in the private test fixture.

```powershell
$env:PYTHONPATH = '.'
$env:VC6_ROOT = (Resolve-Path work/vc6sp3-disc).Path
$env:MCM2_EXE = (Resolve-Path work/game/mcm2.exe).Path
python -m unittest discover -s tests -p test_soultree_transform_behavior.py -v
python tools/run_physics_samples.py --compiler vc6 --vc6-root $env:VC6_ROOT --profile vc6_o2_mt --strict --source src/krusty2/soultree.cpp --root src/krusty2
python tools/build_game.py -j6
```
