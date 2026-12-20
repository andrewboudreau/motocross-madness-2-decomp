# soultree.cpp

`src/krusty2/soultree.cpp`: SoultreeObject, the scene-graph node. Models and
characters are nodes, and each physics body moves one. A node keeps its place
in the hierarchy, its local and world matrices, its bounds and its quadtree
cell, and reads hierarchies from model files and parameter blocks. The layout is
SoultreeObject.h's; the method names come from behaviour (tier 3). Related
pages: [SOULTREE.md](#soultree-transform-candidates) (the matrix and
direction transforms and their behaviour test),
[SOULTREE.md](#rendering-scene-scale) (Scale's behaviour review),
[SOULTREE.md](#soultree-hierarchy-loading-cloning-and-reset-connections) and
[the wave-10 slice](MATCHING.md#wave-10-soultree-and-box-tree-query-slice).

## Unit evidence

- Confirmed: SoultreeObject methods push `D:\aardvark\VC\krusty2\soultree.cpp`
  at four allocations (`analysis/source_xrefs.json`, `config/units.json`).
- The unit starts at the constructor (the first SoultreeObject vptr write),
  right after SkyCube's code ([UNITS.md](UNITS.md#unattributed-text-gap-map-and-attribution)), and ends
  with its vector initializers ([UNITS.md](UNITS.md#dynamic-initializers-e-and-unit-attribution)) and the
  out-of-line transpose; SoultreeMaterial.cpp follows
  ([SOULTREEMATERIAL.md](SOULTREEMATERIAL.md)). SelectiveGravityModel, Shock,
  SkyCube, soultree, SoultreeMaterial is alphabetical order
  ([UNITS.md](UNITS.md#evidence)).
- The node array (`g_soultreeNodes` with its count and capacity) directly
  follows the unit's vectors in `.bss`, and only RegisterNode and
  UnregisterNode write it, so it is defined here (strong inference).

## Status

66 of the unit's 68 targets are strict exact under `vc6_o2_ml`, the vector
initializers and the transpose COMDAT among
them; the two `//! nonmatching` functions, SetMatrixIn and Scale, are the
rest. [NONEXACT.md](NONEXACT.md#soultreecpp) records their scores and
diagnoses, row 45 of [MATCHING.md](MATCHING.md#far-near-miss-triage) SetMatrixIn's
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
  (tier 2); its argument names and keepZ's role are tier 3. SetPositionIn's
  and TranslateIn's behaviour (the 2026-12-20 swap,
  [NAMING](NAMING.md#renames-2026-12-20)) is tier 2.
- Names: tier 3, from the decoded bodies the header comments describe: the
  hierarchy helpers MarkSubtreeDirty through Scale, RegisterNode,
  UnregisterNode, every method from SetPositionInFrame on except TranslateIn, the primary virtual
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
([the wave-10 slice](MATCHING.md#wave-10-soultree-and-box-tree-query-slice)).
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

2026-12-20 (census 0.990, shift-normalised 0.984):
`tools/register_web.py --all-r` puts every register on its own partner (291
of 293 aligned). The early `lea`/`push` above is the whole gap. R confirmed.

### CrossOfYAndZ

SetAxesIn's orthogonalising cross product y x z, written with z's components
as the left factors, the order of retail's loads. Every product is bracketed:
without the brackets VC6 stores the y and z copies before the r.y and r.z
`fsubp`, where retail stores them after
([the cross-product copy](compiler/OPERAND_ORDER.md#31-the-cross-product-copy)).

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
([period 32](compiler/OPERAND_ORDER.md#24-function-local-definitions-and-x87-term-order-period-32);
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

2026-12-20 (census 0.937, shift-normalised 0.933): the local-matrix product
orders have no merged tail and no loop. No rule of
[CROSS_JUMP.md](compiler/CROSS_JUMP.md#the-rule) applies, and the orders
above stay measured inert. It stays.

### LocalToWorldPoint

Exact. x and y accumulate statement by statement, as in LocalToWorldDirection;
z is one expression whose first two products are bracketed. That issues the
result pointer's `mov ecx, eax` before z's last `faddp`, as retail does
([OPERAND_ORDER.md](compiler/OPERAND_ORDER.md#32-effects-on-operand-order-and-other-instructions));
z written as statements keeps the `faddp` first (164/168).

### InvertRigid

Reads the translation into the scalars z, y and x before the products, which
gives retail's term order in the y row and the integer moves of the
transpose's second swap; with m._41.. read in place WorldToLocalPoint scores
273/285. WorldToLocalPoint and WorldToLocalDirection share it; Wrecker's rigid
inverse needs the same form
([OPERAND_ORDER.md](compiler/OPERAND_ORDER.md#levers-from-the-second-2026-10-11-pass)).

### WorldToLocalDirection

Exact. It inverts its copy of the world matrix with InvertRigid, like
WorldToLocalPoint. VC6 deletes the translation row, which nothing reads, but
those products still decide the x row's load order (v.x before m._11), which a
bare transpose does not give ([SOULTREE.md](#soultree-transform-candidates),
[OPERAND_ORDER.md](compiler/OPERAND_ORDER.md#levers-from-session-14)).
RotateDirection takes v by value, as retail copies it to the stack, and groups
the y row's x and y products: the flat sum loads them in the other order.

### AccumulateBounds

Exact. It needs the in-place transforms (FramePointTo and RotateByRowsTo with
one vector as input and output: the x row reads the original, the y and z rows
the by-value copy), hi built through Vec3's out-of-line (x, y, z) constructor,
and MinValue and MaxValue, which keep the loaded corner on the x87 stack and
store it unconditionally. Retail calls that constructor (`0x00404e60`,
thiscall, `ret 0xc`); Vec3Call (Vec3Call.h) declares it out of line so that VC6
emits the call ([BOUNDINGBOXTREE.md](BOUNDINGBOXTREE.md#vec3call)).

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

## Bike rider-node connections

Bike and KrustyBike now call three existing SoultreeObject implementations
through the rider's model pointer. The `BikeA1A0` partial view has since been
retired too (docs/NAMING.md); the calls now go through `D3DIMSoultreeCharacter::modelNode`.
No wrapper, alias implementation, new provider or header change was introduced.

| Retired call view | Existing provider | Evidence status |
| --- | --- | --- |
| `BikeA1A0::FindByName(const char*)` | `SoultreeObject::FindByName`, 0x004fdae0 | Full 84 bytes strict exact |
| `BikeA1A0::GetSubtreeBounds(Vec3*, Vec3*)` | `SoultreeObject::GetSubtreeBounds`, 0x004fe850 | Full 74 bytes strict exact |
| `BikeA1A0::SetMatrixIn(int, Matrix4*)` | `SoultreeObject::SetMatrixIn`, 0x004fb8c0 | Previously admitted reviewed nonexact body; 1096 candidate bytes versus 1096 retail (1075 matching) |

The first two providers belong to the existing soultree.cpp reconstruction.
SetMatrixIn remains in `src/krusty2/soultree.cpp` with its
existing explicit functional-build admission. This connection does not upgrade
its byte-match status or establish its original source layout.

### Receiver, return and parameter evidence

Bike's loader calls the D3DIMSoultreeCharacter constructor at 0x004455b0
(direct call 0x00407c6c), then stores the returned primary pointer at Bike+0x5c4
(0x00407c84). The existing character declaration holds its model node at
+0x1a0 (`D3DIMSoultreeCharacter::modelNode`), the offset the retired `BikeA5C4`
and `BikeA34` views also read. The character's node-building methods allocate a rendered
Soultree model and retain its primary pointer in that field.

Retail D3DIMSoultreeObject RTTI has primary object offset zero and a distinct
GameObject subobject at +0x0c (COLs 0x0055b2b8 and 0x0055b248). The selected
methods require the primary node pointer, not a conversion to GameObject.
Native layout checks preserve the partial view's child pointer at +0x140,
matching `SoultreeObject::firstChild`, and the local matrix at +0xb8.
The casts add no receiver adjustment; complete caller comparisons preserve
the supplying and consuming instructions.

`FindByName` returns a node pointer in EAX, recursively searching siblings
before children. Bike's bone-attachment sequence still carries that pointer
through its existing 32-bit integer parameter to `Wrecker::AddProbe`; an explicit
pointer-to-int cast replaces the old incorrectly integer-typed return. The
native regression requires equal pointer/int widths. No bone-index conversion
or new ownership behavior is introduced.

`GetSubtreeBounds` retains its two writable 12-byte Vec3 outputs, updating the
cached subtree bounds when dirty. SetMatrixIn retains its writable 64-byte
Matrix4 parameter. Every converted call supplies zero for the first parameter;
the canonical declaration identifies this as a null reference-frame pointer,
with the same stack value as the old integer zero. The existing calls' matrix
storage and lifetimes are unchanged. The corresponding KrustyBike near-miss
sample uses the same canonical call and binding.

### Verification

With native `VC6_ROOT` and the hash-pinned private `MCM2_EXE` configured:

```powershell
$env:PYTHONPATH = '.'
python tests/test_bike_connections.py -v
python tests/test_soultree_transform_behavior.py -v
```

The focused connection regression checks actual caller/provider COFF objects,
canonical direct-call imports and absence of the three retired names. It
preserves **189 strict cases** (51 Bike, 76 KrustyBike and 62 soultree), the
exact **41-byte** transpose helper, and complete relocation-resolved hashes of
**15 registered nonexact bodies**: seven Bike methods, six KrustyBike sample
methods and the two existing matrix methods. Partial hashes guard preservation;
they do not claim retail identity. Native layout and compile-only receiver
probes accompany raw retail constructor/RTTI checks.

The existing full standalone transform differential test was rerun and passed
**86,016** state and alias scenarios, including SetMatrixIn. Its existing
limitation remains: node-cache dependencies are scripted and shared retail math
is privately executed for both sides; this is not a whole scene-graph or racing
integration test.

Before the game linked, the isolated real source build compiled **200/200**
translation units and reduced unresolved names **519 to 516**, exactly these
three names, with none added.

### Deferred candidates

The render-specific `SetUseLighting` and `ClearScreenRects` view calls remain
separate pending compatible render/physics declarations. The canonical
Character methods at 0x004a8bf0 and 0x004a8c50 are themselves still missing, so
renaming their rider-view callers would not supply implementations. Scale at
0x004fd340 also lacks an admitted provider; its existing nonexact sample was
not promoted by this slice. QueryGround's known rounding defect is outside
this work and remains unchanged.

## Constraint scene connections

The constraint solver now calls three existing `SoultreeObject` implementations
through its observed primary node pointers, which are typed `SoultreeObject*`
(the former `ConNode` view had no data members). Bodies are `PhysicsBody*` and
vectors the shared `Vec3`.

| Previous call view | Existing provider | Retail extent | Production sites |
| --- | --- | --- | --- |
| `ConNode::GetPositionIn` | `SoultreeObject::GetPositionIn` | `0x4fc9a0`, 134 bytes | 2 |
| `ConNode::SetPositionIn` | `SoultreeObject::SetPositionInFrame` | `0x4fc740`, 265 bytes | 2 |
| `ConNode::LocalToWorldPoint` | `SoultreeObject::LocalToWorldPoint` | `0x4fd660`, 168 bytes | 1 |

These providers are emitted by the actual canonical `soultree.cpp` object and
match their complete retail bodies. The setter deliberately uses
`SetPositionInFrame`: the canonical `TranslateIn` at `0x4fc890` (named
`SetPositionIn` before the [2026-12-20 audit](NAMING.md#naming-audit-2026-12-20))
translates instead of setting the position. Both getter/setter pairs
in the constraint solver pass a null frame. The third call transforms a probe
point and returns a 12-byte vector through the VC6 hidden result pointer.
The temporary is assigned straight into the `Vec3` local.

The receiving pointer has independent producer evidence:

- Bike slot 97 (`0x409420/1516`) finds each of fifteen bones through the rider's
  primary scene node and passes the returned pointer through the existing
  integer argument of `Wrecker::AddProbe`.
- `AddProbe` (`0x532900/210`) forwards that argument unchanged to
  `AddProbePoint` at `0x532924`. The latter stores it into offset `0xc` of a
  32-byte probe record at `0x43c82a`; the solver loads that same field for the
  point-transform receiver at `0x43bb8d`.
- `Wrecker::CreateBodies` (`0x5301c0/995`) passes the character model pointer at
  `+0x1a0` to rigid-body slot 28. The retail `PhysicsBody::SetNode` body
  (`0x4cbdf0/17`) stores the unchanged pointer at `+0x234`, which is the field
  the solver reads for its body-node receiver.

The model RTTI records `SoultreeObject` at primary offset zero and `GameObject`
at secondary offset `0xc`. These scene calls use the former; no secondary-base
adjustment is introduced. The constraint model's own secondary caller pointer
and the remaining provisional body declarations are unchanged.

Before and after the connection, the complete canonical object and its
near-miss aggregate preserve **89 nondebug sections and 271 relocations**:
all bytes, section properties, and relocation destinations match under the
three documented external symbol substitutions. No initializer or storage
section is added. In particular, the full 829-byte solver remains strict.
The aggregate's `ApplyContactImpulse` (now linked as a reviewed near-miss body, see
`docs/BUILDING.md#collision-and-contact-near-miss-bodies`) still calls provisional node
methods of its own, so its bindings retain those mappings alongside the new
canonical names. Its complete 2619-byte body and resolved fingerprint remain
unchanged, with 2515 matching positions; it is not promoted.

`tests/test_collision_connections.py` checks **41 strict caller/producer
bodies**, including both canonical and aggregate copies, and the unchanged
complete partial. It also checks the five direct call destinations, decoded
pointer stores/loads, primary RTTI offsets, and native vector/body/probe
layouts. Nine unchanged node functions plus the existing matrix multiplier
are extracted for execution; each is checked against both its canonical
full-source object and the complete retail extent (**20 strict comparisons**).
The fixture links those actual functions without scripted helper replacements.

The native fixture executes **32,768 cases** over finite integer transforms
with signed orthonormal rotations, root/parent configurations, independent
cache flags, output and input aliases, and guarded storage. It checks all
object and output bytes, ancestor dirty flags, descendant invalidation,
untouched siblings, and setter/getter sequences against independent matrix
arithmetic. The executed getter/setter paths use the caller's null frame;
other frame branches remain covered by complete strict byte proof. Prepared
objects support these bounded method tests, not a claim of full construction,
physics-solver behavior, or working racing.

```powershell
$env:PYTHONPATH='.;tests'
$env:VC6_ROOT=(Resolve-Path work/vc6sp3-disc).Path
$env:MCM2_EXE=(Resolve-Path work/game/mcm2.exe).Path
python -m unittest test_collision_connections -v
```

## Garage scene setter connections

`KrustyUI::BuildGarageScene` uses the existing `SoultreeObject` setters for the
three garage, rider and manufacturer-bike model nodes. Six direct calls now
resolve to two complete source providers. No setter body, wrapper or alternate
node class is added. The remaining provisional character view is unchanged.

| Existing provider in `src/krusty2/soultree.cpp` | Retail VA | Complete extent |
| --- | --- | --- |
| `SoultreeObject::SetPosition(const Vec3&)` | `0x004fc660` | 38 bytes |
| `SoultreeObject::SetAxes(float,float,float,float,float,float,int,int)` | `0x004fbd10` | 82 bytes |

Both providers and the complete 3,114-byte garage caller match retail strictly,
with relocations resolved. `D3DIMSoulTree.h` already exposes the canonical
rendering declaration of `SoultreeObject` to this caller. It now also declares
its nonvirtual `SetAxes` method with the same signature as the physics view;
this does not change the class layout or virtual slots. `Vec3.h` supplies the
value layout without introducing Math3D.h's separate per-unit vector constants.

### Receiver and arguments

The garage's primary character slot 11 loads each model. The model creation
path in `D3DIMSoultreeCharacter::BuildModel` calls the actual
`D3DIMSoultreeObject` constructor at `0x00445b29`, then stores its returned
primary address at character `+0x1a0` (`0x00445b45`). Only the subsequent,
separate `GameObject` attachment adds `0x0c` (`0x00445b74`). Clone construction
also stores the primary model pointer. Retail RTTI confirms
`D3DIMSoultreeObject -> SoultreeObject` at offset zero and its `GameObject`
base at offset `0x0c`. The setter calls retain the primary address loaded from
`+0x1a0`; no secondary-base adjustment belongs at these boundaries.

The three position calls are at `0x00499414`, `0x004995dc`, and `0x00499774`.
`Vector3` and `Vec3` are twelve-byte xyz records with components at `0/4/8`.
The old pointer and canonical reference pass the same address; the explicit
cast does not copy the value or broaden the provisional class identity claim.

The axes calls are at `0x0049943b`, `0x00499603`, and `0x00499795`. The old
view declared seven floats followed by an integer. The actual provider takes
six floats followed by **two integers**, `orthogonalize` and `keepZ`. At all
three callers the seventh old argument was literal `+0.0f`, represented by the
same four zero bytes as canonical integer `0`. The calls now pass `0, 1` for
those two flags. The full eight-word argument sequence and `ret 0x20` remain
unchanged. This evidence does not imply arbitrary float and integer arguments
are interchangeable.

### Validation

Run with the private retail image and authentic VC6 SP3 available:

```powershell
$env:PYTHONPATH = '.;tests'
$env:VC6_ROOT = (Resolve-Path work/vc6sp3-disc).Path
$env:MCM2_EXE = (Resolve-Path work/game/mcm2.exe).Path
python -m unittest test_garage_connections -v
```

The regression checks 202 complete strict caller/provider cases, including
all 26 registered character-model producer methods and `KrustyUI::Create`
(exact in krustyui.cpp). Reconstructed callers
compile without an extra project include directory, as in their normal gate.

The native fixture executes unchanged extracted production definitions of
`SetPosition`, `SetAxes`, `SetAxesPtr`, `InvalidateWorldMatrix`,
`InvalidateSiblingChain`, and `MarkSubtreeDirty`. Each extracted body and its
actual full-production-TU body independently matches its complete retail
extent, making twelve strict checks. Their math dependencies are the actual
production `VectorCalls.cpp`, `CrossProduct.cpp`, and `FastMath.cpp`, including
initialization of the reciprocal-square-root table. No dependency is scripted.

The 8,192 native cases cover external and overlapping position input,
translation preservation, unit and nonunit axes, both flags, independent
numerical rotation checks, and cache invalidation across ancestors, children,
a grandchild and siblings. Full raw node storage is compared, including the
receiver's sibling that must remain untouched. Native declarations check
both scene views' field offsets, the actual provisional character's model
pointer offset, vector layout, and primary versus secondary conversions.
These are bounded setter tests, not an end-to-end garage loading test.

Private baseline/current comparisons also preserve every nondebug section and
relocation destination of `krustyui.cpp` and the then-standalone `KrustyUI::Create` sample:
326 sections and 1,853 relocations, under only the two external name changes.
Generated objects and comparison reports remain private under
`work/game-build/garage-setters32`.

The isolated real link in `work/game-build/build-8rs279x_` removes exactly
these two missing names (344 to 342). The final composition preserves all
224 prior production objects: 10,504 nondebug sections and 45,410 relocations,
under only these two substitutions. This includes every shared-header consumer.

The extra declaration also renumbers thirteen compiler-local labels in the
unadmitted BikeRace aggregate's Tick. An old-header/current-header comparison
preserves its complete 5,980-byte body, all 253 relocation destinations, and
all 206 nondebug aggregate sections with 1,929 relocations. The race-event
regression identifies defined local labels by their COFF section and offset;
label spelling is not destination identity. Bytes, addends and destinations
remain part of the fingerprint. Private evidence is
`work/game-build/garage-setters32/race-header-preservation.json`.

### Remaining boundary

The garage now calls `ProjectedShadow::Init` directly (the `UnknownKrustyUIShadow`
view is retired). That body remains an unadmitted nonexact sample
(src/krusty2/ProjectedShadow.cpp). Its texture/camera allocation,
renderer-state changes and cleanup paths require their own complete review.
Neither these setter connections nor strict neighboring shadow methods prove
that initialization path or complete startup, menus and racing.

## Shadow scene getter connections

`D3DIMSoultreeShadow` now queries its caster through the existing canonical
scene-node getters. The production visibility method and the separate
nonadmitted sample each contain one call to each getter. The changes replace
two unresolved provisional method names without adding bodies or wrappers.

| Existing `SoultreeObject` provider | Retail VA | Full VC6 extent |
| --- | --- | --- |
| `GetMatrixIn(SoultreeObject*, Matrix4*)` | `0x004fca80` | 494 bytes |
| `GetSubtreeBounds(Vec3*, Vec3*)` | `0x004fe850` | 74 bytes |

Both complete providers and the production shadow slot 27 at
`0x004468f0` / 767 bytes match retail strictly with relocations resolved.
Their source ownership remains the existing `soultree.cpp`; the shadow methods
remain in the existing `D3DIMSoultreeShadow.cpp` reconstruction. Semantic method
names are inferred from their behavior, not recovered original declarations.

### Pointer and argument evidence

The garage loads a character's model pointer from `+0x1a0` at `0x00499504`,
passes that unchanged pointer to `D3DIMSoultreeShadow::Attach` at `0x00499511`,
and Attach stores it to the receiver's caster field `+0x2c` at `0x004468db`.
The model producer and RTTI evidence described in
[SOULTREE.md](#garage-scene-setter-connections) identify this as
the primary `D3DIMSoultreeObject` address. Its `SoultreeObject` base is at zero;
its distinct `GameObject` base is at `+0x0c`. These getter calls must retain the
primary address, with no secondary-base adjustment.

Production calls at `0x0044691f` and `0x00446937` pass a null reference frame,
a writable 64-byte matrix buffer, and two writable twelve-byte xyz buffers.
The matrix is an explicit output argument, not a hidden aggregate return.
Native checks compile the actual local matrix/caster declarations extracted
from the production caller and verify matrix size, translation/final-component
offsets, and the caster's `+0x14c` flag. Vector layout and the receiver's
`+0x2c` caster offset are also checked. The casts connect these specific
boundaries; they do not assert complete equivalence of every provisional view.

The source adds only narrow `Vec3`, `Matrix4` and scene-node declarations.
It retains the local matrix product and its operand order, private constants,
other camera/clipper declarations, and the existing caster flag access.

### Preservation and native checks

The private before/after comparison covers both complete objects:
`src/krusty2/D3DIMSoultreeShadow.cpp` and the independently written
`src/krusty2/D3DIMSoultreeShadow.cpp`. All 54 nondebug
sections and 183 relocation records retain their raw bytes and destination
section/offsets under only the two documented external name changes.

The retained regression checks 83 full strict functions, including all
registered source shadow and scene-node methods. Both nonadmitted sample
fingerprints remain identical before/after relocation resolution:

| Sample | Retail extent | Candidate extent | Matching positions |
| --- | --- | --- | --- |
| Slot 29, `0x00446c30` | 771 | 771 | 739 |
| Slot 30, `0x00446f40` | 1,524 | 1,485 | 180 |

Neither sample is promoted or repaired. In particular, slot 30's conversion
behavior and slot 29's matrix scheduling remain separate open work.

**6,144 native cases pass.** The fixture executes unchanged extracted production
getters and their real scene/math dependencies: `UpdateWorldMatrix`,
`LocalToWorldDirection`, `LocalToWorldPoint`, `UpdateSubtreeBounds`,
`AccumulateBounds`, the out-of-line vector constructor and
`CollisionMatrixMultiply`. Each of these nine bodies is independently strict
in its complete production object and its extracted test object (18 checks).
No helper is scripted and no retail machine code is embedded in the fixture.

Tests cover the null-frame matrix path used by the shadow, valid and invalid
world caches, parent/child/grandchild traversal, empty and populated subtree
bounds, cached versus refreshed bounds, matrix output aliasing its source,
and shared center/extent output storage. Independent matrix multiplication
and corner-based bounding-box expectations check the results for bounded
integer translations and signed diagonal rotations. All node and output bytes,
including guards, are compared. The fixture preserves the provider's observed
behavior of leaving `subtreeDirty` set after refresh. It does not claim arbitrary
floating-point coverage or execution of GetMatrixIn's nonnull-frame path.

```powershell
$env:PYTHONPATH='.;tests'
$env:VC6_ROOT=(Resolve-Path work/vc6sp3-disc).Path
$env:MCM2_EXE=(Resolve-Path work/game/mcm2.exe).Path
python -m unittest test_garage_connections -v
```

Private evidence remains under `work/game-build/shadow-getters33`; it is not a
committed game asset or substitute implementation. Shadow initialization,
visibility clipper `TestBox`, and the unfinished shadow update methods remain
unresolved or nonadmitted. These two connections do not establish complete
shadow rendering, menus or racing.

Before the game linked, the isolated real link in
`work/game-build/build-_0ekrczz` compiled 226 translation units and removed
exactly these two missing names: 341 to 339, with no new unresolved symbols.

## Soultree hierarchy loading, cloning and reset connections

The rendering declaration of SoultreeObject now names five primary virtual
methods consistently with the existing soultree.cpp implementations. Its
D3DIMSoultreeObject overrides use the same names, preserving the override
relationships and slot order. These are declaration and call connections;
none of the provider algorithms changes. Semantic names remain inferred.

| Primary slot | Shared method | Base entry / complete bytes | Rendering override / complete bytes |
| ---: | --- | --- | --- |
| 2 | LoadHierarchy | `0x4fdc00` / 433 | `0x43f950` / 1,257 |
| 3 | LoadHierarchyFromParameters | `0x4fddc0` / 605 | `0x43fe40` / 543 |
| 6 | ResetLocalMatrices | `0x4fec70` / 83 | `0x4450c0` / 280 |
| 7 | CloneFrom | `0x4feb10` / 24 | `0x444560` / 1,234 |
| 8 | CopySubtree | `0x4feb30` / 252 | `0x444b60` / 263 |

All ten complete bodies match retail strictly with relocations resolved.
Each override has one direct call to the corresponding base implementation.
Retail primary tables `0x557c18` and `0x5513ec`, emitted table relocations,
constructor layouts and RTTI agree on these slots and the unchanged primary
receiver. GameObject is a separate base at `+0xc`; it is not the receiver for
these hierarchy operations. No adjustor thunk or forwarding wrapper is added.

### Stream boundary and retained behavior

LoadHierarchy now accepts the existing FileStream declaration and
its eleven Read sites call the supplied provider at `0x461640`. The stream
pointer, destination buffers, item sizes and counts remain unchanged. The
private SoultreeFileStream stand-in is removed. This does not make Read exact:
its existing [reviewed nonexact implementation](FILESTREAM.md#functional-build-review)
is in `src/krusty2/FileStream.cpp`, tagged `//! nonmatching`. The separate native stream suite checks
12,390 scenarios, including nested streams, buffering, decoding and failures.

Binary loading retains its 256-entry local node array, virtual node factory,
field reads, parent-index allocation and hierarchy attachment. It still
ignores the Read return values; no new input validation or cleanup is implied.
Parameter loading retains its row order, parent-name matching and saved-parent
restoration. Cloning clears the destination's parent, copies node fields and
recurses through later siblings and children using the same virtual factory.
Reset clears world validity and installs local identity matrices recursively;
the rendering override still rebuilds the LOD vertex positions before invoking
the base reset. The nonadmitted race sample's virtual reset call uses the same
slot and receiver after the name change.

### Verification

Fresh same-path VC6 compilations of published `799f6e9d` and the changed source
preserve all **448 nondebug sections and 2,939 relocations** in the canonical
scene/model units and both D3DIM and BikeRace sample aggregates. Bytes, section
attributes, relocation addends and destinations are unchanged under the
explicit method/stream name substitutions. No instruction or filename
normalization is needed. Private evidence is in
`work/game-build/soultree26/{objects,renames}.json`.

`tests/test_scene_connections.py` checks **116 complete strict
bodies**, all five direct base calls, eleven stream reads, both primary table
slot sets, RTTI and actual header layouts. Separately compiled rendering and
physics views produce identical dispatch code for all five slots and preserve
the `+0xc` GameObject conversion. Two complete nonexact rendering sample bodies
retain their independently captured resolved fingerprints.

Before the game linked, the isolated real build `build-jkbvgguc` compiled
**214/214** translation units and removed exactly six unresolved names, reducing
**393 to 387**, without adding new unresolved names. This establishes source
linkage connections, not integrated scene loading, menus or racing.

```powershell
$env:PYTHONPATH='.'
$env:VC6_ROOT=(Resolve-Path work/vc6sp3-disc).Path
$env:MCM2_EXE=(Resolve-Path work/game/mcm2.exe).Path
python tests/test_scene_connections.py
python tests/test_filestream_behavior.py
python tools/build_game.py -j6
```

## Vehicle camera and audio model connections

The former `UnknownVehiclePart` view in `VehicleCamera.h` duplicated six
existing scene-node providers. VehicleCamera, BikeCamera, KrustyBikeCamera,
AuralScape, RaceSound and TrackOverlay now use `SoultreeObject` pointers.
The pointer-only headers forward-declare the class; the caller implementations
include the render-side declaration in `D3DIMSoulTree.h`.
RaceView retains `UnknownVehiclePart` as a typedef to `SoultreeObject`, not a
second class. Keeping this local compatibility name preserves VC6's code
generation for ProCircuitProcs through TrackGame.h: replacing the race-view
name directly changed nine positions in the 756-byte `AddCircuitRow` body
at `0x004d59a0`. The alias restores its complete strict match and emits the
same canonical scene-node method symbols.

| Existing provider | Retail VA | Complete bytes | Source |
| --- | --- | ---: | --- |
| `SoultreeObject::GetAxes` | `0x004fc4f0` | 71 | `src/krusty2/soultree.cpp` |
| `SoultreeObject::GetPosition` | `0x004fc970` | 33 | same |
| `SoultreeObject::GetPositionIn` | `0x004fc9a0` | 134 | same |
| `SoultreeObject::FindByName` | `0x004fdae0` | 84 | same |
| `SoultreeObject::ClearFlag14c` | `0x004fdb50` | 11 | same |
| `D3DIMSoultreeObject::ClearScreenRects` | `0x004444e0` | 55 | `src/krusty2/D3DIMSoulTree.cpp` |

The identity evidence is the full decoded caller/provider behavior and resolved
direct calls, supported by retail RTTI and layouts. The node's first-child link
is at `+0x140`. Its local/world matrices are at `+0xb8/+0xf8`.
`GetPositionIn` takes a node-relative frame pointer, not an integer index; these
callers pass null for world space. `GetPosition` writes the local translation
to its explicit output buffer and returns that same pointer in EAX. The callers
ignore the return. `GetAxes` writes local matrix rows three and two, accepting
null output pointers independently. Existing `Vector3` locals remain in place
and cross the `Vec3*` interface through explicit casts; both representations
contain the same three consecutive floats.

`ClearScreenRects` is a derived render helper. Only BikeCamera's two model-root
calls cast to `D3DIMSoultreeObject*`; the helper clears the two rectangles at
`+0x298/+0x2a8` and calls `SetFlag14c`. Retail RTTI gives the derived class's
SoultreeObject/QuadTreeObject bases at zero and its GameObject base at `+0x0c`:
COLs `0x0055b2b8/0x0055b248`, vtables `0x005513ec/0x0055137c`. SoultreeObject's
own COLs are `0x0055f030/0x0055eff0`, vtables `0x00557c18/0x00557c40`, with the
same object offsets. The existing render declaration preserves this multiple
inheritance. The separate flat physics declaration in
`src/krusty2/SoultreeObject.h` is not included in these render callers;
unifying the two complete class views remains separate work.

The local containing vehicle, rider and racer views remain provisional. This
connection does not establish their full types or original translation-unit
ownership. Semantic helper names are reconstructed names. The complete node
pointer parameter also rekeys `SoultreeSoundEmitter::CreateFollowing` at
`0x004029f0`; canonical and partial SceneManager sample bindings follow that
same provider. The SceneManager near misses remain samples.

`test_vehicle_connections.py` compiles the six callers, D3DIMSoulTree,
SceneManager, soultree.cpp and layout assertions with authentic VC6 SP3. It
also compiles ProCircuitProcs to cover the indirect header consumer. It
checks 405 complete calibration cases with relocation resolution, all six
provider extents above, real COFF definitions/imports, and independently parsed
retail RTTI. It additionally compiles the partial SceneManager sample to check
its `CreateFollowing` relocation without claiming its bodies exact. No provider
body, object lifetime or runtime fallback is added. Before the game linked,
this removed six missing link names.

```powershell
$env:VC6_ROOT = (Resolve-Path work/vc6sp3-disc).Path
$env:MCM2_EXE = (Resolve-Path work/game/mcm2.exe).Path
python -m unittest discover -s tests -p test_vehicle_connections.py -v
python tools/build_game.py -j6
```

## By-value Soultree position providers

Two existing by-value call views now have complete readable implementations:
`SoultreeObject::SetPositionVec3(Vec3)` in soultree.cpp, after the scalar
SetPosition it spells (`SoultreePositionValue.cpp` until W4 U5; provisional,
the class's unit), and its `SetPositionVec3(Vector3)` overload in
D3DIMPositionValue.cpp (formerly declared on D3DIMSoultreeObject, which
inherits it).
Both match the same complete **38-byte** retail body at `0x004fc630` under
authentic VC6 SP3 `vc6_o2_mt`, with resolved relocations. These are two source
call views of one retail implementation, not two recovered retail functions.
Original overload spelling and translation-unit ownership remain unproven.

Each actual body copies its three argument words to the node's translation at
`+0xe8/+0xec/+0xf0`, then calls the existing InvalidateWorldMatrix provider.
Neither forwards through the other setter. Compiled alone, each body's only
external dependencies are that real cache helper and the compiler's
`__fltused` marker. The existing scalar SetPosition(float,float,float) body at the
same retail address remains unchanged.

All existing callers and bindings remain unchanged. The rendering
SoultreeObject declaration gains only the actual, already-implemented
`InvalidateWorldMatrix()` prototype beside UpdateWorldMatrix. It changes no
virtual slot, inheritance relation or object layout.

### Receiver and value argument

The two production call sites retain their twelve-byte by-value contract:

| Caller | Complete strict extent | Retail call |
|---|---:|---:|
| D3DIMSoultreeCharacter::ApplyPose, `0x00446210` | 235 bytes | `0x00446291` |
| LightEmitter::SetPosition, `0x0049e150` | 141 bytes | `0x0049e1a0` |

The motion controller's nodeNames rows have a 64-byte stride and a primary
node pointer at row `+0x34`. FillNodeNames (`0x00445460`, 321 bytes) stores its
incoming node pointer there at `0x00445479` and follows child/sibling links.
Slot4 reads that row pointer and copies all three words from the pose position
to the outgoing argument area. Its existing SoultreeObject call is untouched.

LightEmitter::Create (`0x0049e230`, complete 348-byte extent including jump-table
data) allocates `0x2d8` bytes, calls the D3DIMSoultreeObject constructor at
`0x0049e29b`, and stores its primary result in LightEmitter `+0x98` at
`0x0049e2af`. SetPosition reloads that same pointer into ECX. The independently
strict 275-byte constructor at `0x0043f160` writes both object tables:

- Primary table `0x005513ec`, COL `0x0055b2b8`, object offset zero.
- GameObject table `0x0055137c`, COL `0x0055b248`, object offset 12.

The raw type name is `.?AVD3DIMSoultreeObject@@`. D3DIMSoultreeObject,
SoultreeObject and QuadTreeObject have PMD `(0,-1,0)`; GameObject and BaseObject
have `(12,-1,0)`. The loading call's separate GameObject result feeds
AppendChild, rather than replacing the stored primary pointer.

Independent compiler layout checks retain both vectors' twelve-byte size and
component offsets `0/4/8`, model size, and node translation/cache offsets.
The complete caller bodies retain argument snapshots and primary receivers.
These checks do not equate every provisional field or establish original
header ownership.

### Complete preservation

Scalar-argument rewrites change the strict motion caller from 235 to 223 bytes
and the light caller from 141 to 133 bytes, so they are rejected. A by-value
base-declaration join preserves those callers but changes the strict Scene
light reader; that join is also rejected. The final implementation retains
both existing call declarations and supplies their actual bodies, sharing only
the genuine cache helper. No caller changes or matching-only declarations are
retained, and no strict target or partial fingerprint is weakened.

The retained same-path before/after proof covers:

| Object | Nondebug sections | Relocations |
|---|---:|---:|
| LightEmitter | 57 | 172 |
| D3DIMSoultreeMotnctrl | 62 | 273 |
| SceneManager | 335 | 1,757 |
| Total | **454** | **2,202** |

Every section payload, relocation location, kind, addend and resolved
destination is preserved with **no symbol substitutions**. SceneManager
retains its complete partial bodies. The BikeRaceNearMisses row was dropped
when that sample's bodies moved into `bikerace.cpp`. Private evidence is in
`work/connections43/final-proof/`.

Portable retained pins recognize only complete source-filename strings and
normalize checkout prefixes. Public RTTI COMDATs are keyed and sorted by
actual exported identity because VC6 can emit them in a different order for a
longer checkout path. Their full bytes and relocation destinations remain
checked; anonymous sections retain kind and ordinal. No instruction or data
payload is omitted. Parent integration separately compares all old production
objects on canonical paths to cover the remaining header consumers.

### Header storage and startup

Until W4 U5 the Vec3 setter had a file of its own, SoultreePositionValue.cpp.
It included Math3D.h for the physics types, so under VC6 it built four more
**private** per-TU vectors (zero, X, Y and Z axis, in 60 bytes of BSS) with
their initializers and `.CRT$XCU` entries: storage that no retail object
holds. The setter now sits in soultree.cpp, which builds that header storage
once, as retail's soultree.cpp does, and the extra set left the build. The
test checks soultree.cpp's eight initializer bodies (four 5-byte jump thunks,
four 60-byte bodies) against their strict retail targets and pins each body's
local destinations and addends. The setter and cache helpers do not read
these vectors. D3DIMPositionValue has only two nondebug sections, compiler
directives and its setter body, with no storage or startup entries.

### Native validation

`test_soultree_position_value` passes **124 strict comparisons**, all five
complete-object pins, and **158,212 native scenarios for each setter**. It
checks all registered LightEmitter, SceneManager and D3DIMSoultreeMotnctrl
strict bodies, both new setters, the unchanged scalar setter, the model
constructor, and these actual cache helpers:

| Helper | Retail address | Complete extent |
|---|---:|---:|
| InvalidateWorldMatrix | `0x004fb850` | 45 bytes |
| InvalidateSiblingChain | `0x004fb880` | 50 bytes |
| MarkSubtreeDirty | `0x004fdab0` | 38 bytes |

Native execution links the rendering setter's object with a copy of the Vec3
setter and the unchanged helper definitions, all extracted from canonical
soultree source. The copy has the complete bytes and relocation records of
soultree.cpp's setter, which matches retail; all three helpers have identical
complete bytes and relocation records to their production-TU counterparts and
independently match retail. A separate validation-only caller
compiled with the actual rendering declaration invokes the rendering setter;
its sole external dependency is that setter. The reference executes the four
unmodified retail bodies. There are no patched dependency calls, scripted
helpers, substituted constants or retail instructions in candidate code.

The matrix comprises:

- **147,456 normal scenarios:** every seven-node cache-valid mask, sixteen
  raw-bit seeds, six independent/exact-overlap/shifted-overlap input views,
  all four x87 rounding modes and all three precision modes.
- **10,752 protected-page scenarios:** receiver, parent, child or sibling at
  21 accessible-tail boundaries, sixteen bit seeds and eight cache masks.
- **Four explicit outcome scenarios:** correct translation and ancestor/child
  invalidation; unchanged target sibling; already-stale subtree rules; and
  first/second components stored before a protected third-component write.

Raw bits include signed zeros, subnormals, finite extremes, infinities, quiet
NaNs and signaling NaNs. For each scenario, both source setters separately
match the retail result. The test compares all seven prepared nodes and guard
bytes, input storage, accessible fault page, exception kind/address and final
FP status/control. Every normal case also independently checks the exact
argument words in the destination and absence of new FP status flags.

These are prepared raw node views, without constructors, model loading or a
running scene. FP exceptions are masked; transient register/stack context,
unmasked traps and arbitrary cyclic or malformed hierarchies are outside the
finite claim. The fixture invokes the setters, not complete LightEmitter or
character-pose playback; those callers have complete strict and whole-object
proofs. Original source grouping and whole-game functionality remain separate
questions.

Before the game linked, this slice gave the two then-unresolved call-view
names actual providers. Rejected declaration experiments are not the admitted
path. These checks do not establish startup or gameplay.

```powershell
$env:PYTHONPATH='.;tests'
$env:VC6_ROOT=(Resolve-Path work/vc6sp3-disc).Path
$env:MCM2_EXE=(Resolve-Path work/game/mcm2.exe).Path
python -m unittest test_soultree_position_value -v
```
