# BoundingBoxTreeBuild.cpp and GR_BitString

**BoundingBoxTreeBuild.cpp** (`0x0042ad30..0x0042e2a3`,
`src/krusty2/BoundingBoxTreeBuild.*`; [evidence and layouts](#box-tree-builder-evidence-and-layouts)
below). Exact: 28 calibration cases. These are the six
split and bounds helpers, the three split choosers, the triangle, point
and box node and tree builders, BuildModelPointTree `0x0042d390`, AxisAngleMatrix, the three readers and
the eight `$E`. Its bindings were read back from the retail relocation
sites after a masked match. Each float constant was checked against its
stored value, and the kVec3 addresses against the `$E` bodies. The stream
stand-in is now the shared `FileStream`. Near miss, in the unit in retail
order and tagged `//! nonmatching`: GatherModelTriangles `0x0042c260`
([its entry](#gathermodeltriangles)). It replaced the game build's bring-up
copy. The source's other `//!` tags point at the entries under
[Functions](#functions); the header's at [Header](#header).

The code before `0x0042ad30` is a separate, unattested unit. It has its
own kVec3 `$E` set (`0x00429400`), its own bss, and the five empty `$E`
pairs at `0x00424690`. The `.CRT$XCU` order is bikerace.cpp, `0x00429400`,
`0x00424690`, then `0x0042d250`. That unit is now
`src/krusty2/BoundingBoxTree.cpp` (its name is ours); see
[MATCHING](MATCHING.md#physics-reconstruction-and-verification).

**GR_BitString** (`0x004238c0..0x00423f6d`, `src/krusty2/BitString.cpp`;
file name not recovered). This is a separate unit (strong inference):
- It has no `__FILE__` and no `$E`.
- Its `.data` block (`0x00567f90..0x00568227`) holds byte masks, the
  bit-reverse table and mask tables used only by this code, followed by the
  GR_PixelString and GR_BitString type descriptors. It sits between
  bikerace.cpp's and BlockAllocator.cpp's literals.
- Its `.bss` is used only here.

GR_PixelString, the base, has no vtable or constructor in retail; only its
four virtual functions are known, which GR_BitString overrides.

BlockAllocator.cpp and bmpfile.cpp, which follow it, were already fully
matched.

Exact: 9 calibration cases. These are the constructor, the destructor and
its deleting wrapper, slots 0-3, and the whole-word shifts `0x004238c0`
(`ShiftTowardFront`) and `0x00423940` (`ShiftTowardBack`; provisional names). In `0x004238c0` the fill-only branch counts a separate
`remaining = words` down (counting `words` itself swaps esi and edi). GR_BitString.h drops the inline `~GR_PixelString`. With it,
VC6 gives `~GR_BitString` an EH frame that retail lacks. The two sub-word
helpers are not exact; see [the shifts](BITSTRING.md#bit-string-sub-word-shifts). The complete
125-byte reader at `0x00423ef0` sits last in the same file and is strict exact
as inline assembly; see [reader and source LZW validation](BITSTRING.md)
and [INLINE_ASM.md](compiler/INLINE_ASM.md).

## Box-tree builder evidence and layouts

- Its `__FILE__` string is at `0x005682bc` (confirmed). The xrefs
  `0x0042b75e..0x0042e257` are DebugMalloc and debug-delete calls with lines
  `0x24d..0x59e`.
- The partition and bounds helpers `0x0042ad30..0x0042b5eb` open the unit
  (strong inference): they push no `__FILE__`, and every direct call to them
  comes from this file's functions.
- After `0x0042e2a3` come the out-of-line rigid inverse `0x0042e2b0`
  ([BOUNDINGBOXTREE.md](#collision-transform-providers)) and then Camera.cpp
  `0x0042e340`; the code before the unit is BoundingBoxTree.cpp (above).
- No RTTI: the file has no classes, only free functions over plain structs,
  so its names are ours ([NAMING.md](NAMING.md#name-evidence-from-source-comments)).
- Layouts (decoded accesses, names tier 3; `tools/layout_report.py` gives the
  compiled ones): an interior node is 0x24 bytes,
  `{volume, center, halfExtents, child[2]}`, and `volume >= 0` marks it
  (DebugMalloc(0x24) at lines 0x24f, 0x255, 0x4cc, 0x4d2, 0x52c and 0x582).
  Leaves start with the marker -1.0f: triangle 0x1c (`ushort vertex[3]`,
  normal, planeOffset; lines 0x24d, 0x253 and 0x548), box 0x1c (lines 0x4ca
  and 0x4d0), point 0x10 (line 0x59e). A build record is 0x2c bytes, sorted
  with `rep movsd` (ecx = 0xb); the leaf copies its normal (+0x0c) and
  planeOffset (+0x28). The render-model types are in [Header](#header).
- The readers read every field with its own FileStream::Read `0x00461640`
  call (buffer, size, count: the fread order).

## Header

`BoundingBoxTreeBuild.h` declares the builder's own vector and matrix, the
nodes and the render-model types the builder reads.

- TreeVec3 is three floats; a copy is three dword moves. Its operators are
  d3dvec.inl's, like Math3D.h's Vec3, and the bounds helpers' centre and
  half-size code goes through by-value temporaries. It is a type of its own
  because Math3D.h's Vec3 brings that header's four per-file vector constants,
  whose `$E` initializers would open the unit; this unit has its own four,
  midway ([the vector constants](#the-vector-constants)). The header tags it
  `//! codegen`.
- The builder's matrices are Matrix4 (its own TreeMatrix4 until W6 T6), row-major for row vectors (v' = v * M, translation in row 3),
  tier 2 from ComputePointBounds `0x0042aff0`: x' = x*_11 + y*_21 + z*_31 + _41.
- The model types are the builder's views of the render model
  ([NAMING.md](NAMING.md#terrain-collision-soultree-and-shadow-group-b2)): TreeModelSource
  is a D3DIMSoultreeObject (its SoultreeObject part is 0x1a4 bytes),
  TreeModelLod (8 bytes) one level of detail, TreeModelMesh (0x38) a
  SoultreeSurface, TreeModelPart (0x14) a SoultreeVertexGroup, TreeModelTriangle
  three 16-bit indices (6 bytes) and TreeModelVertex a D3DVERTEX (0x20): the
  parts' vertex ranges are byte offsets divided by its size. The strides are
  BuildModelPointTree's `0x0042d390` and GatherModelTriangles' `0x0042c260`;
  TransformVertexGroups `0x00440d40` stores its argument in currentLod.
- The header's TriangleNormal for TreeVec3 is not called: the builder calls
  MatrixUtil.h's `0x004a11e0` (cdecl, outside this unit) through Vector3
  casts.

## Functions

In retail order. The forms below reproduce retail; the original text is
unknown (tier 3).

### Helpers

TransformPoint and InvertRigid (BoundingBoxTreeBuild.h). The matrix code
matches only through these pointer-taking inline helpers (`InvertRigid(&m)`,
`TransformPoint(&out, v, &m)`): the same statements written on the local
matrix make VC6 order the x87 operands differently. TransformPoint is
Vec3TransformPoint `0x0042a510` written out inline, with the same signature.
BuildModelBoxTree `0x0042dc90` inlines exactly InvertRigid's body; the
out-of-line copy `0x0042e2b0` is BoxTransform.cpp's
InvertRigidTransform. The header tags both `//! codegen`.

### ChooseTriangleSplit

Exact. Each cut is written `(extent / 20) * (step + 1)`: that grouping keeps
retail's `fmul 0.05` / `fimul` order; without it VC6 reassociates the product
(and folds `0.05 * 4` in the first cut). Tagged `//! codegen`.

### GatherModelTriangles

Not exact: 1626/1627, aligned 494/495 (re-measured 2026-12-07 with
`tools/match_one.py`, unchanged). One SIB byte: in the remap pass retail
addresses `keep[corners[k]]` as `[offset + keep]` (`cmp [eax + esi], 0`, eax
the scaled corner) and VC6 as `[keep + offset]`; the record below names the
two the other way round. `remap = 0;` at the top of the function gives
retail's reload order before the 0x348 allocation; the cleared value is never
read. The forms tried are [below](#gathermodeltriangles-0x0042c260-forms-tried).

2026-12-20: a typedef-prefix scan (k = 0..63 typedefs ahead of the unit,
`tools/sweep_variants.py`, 64 compiles) is flat at 1626/1627 except k = 48
(1618). `tools/register_web.py`: one point swap (eax/esi at +0x5bc, the SIB
order above). Stays R.

### The vector constants

The four `$E` initializers `0x0042d250..0x0042d38b` (a jmp thunk and a body
each) build (0,0,0), (1,0,0), (0,1,0) and (0,0,1) in a stack temporary and copy
them into the 12-byte globals zero `0x00579680`, X `0x00579690`, Y
`0x005796a0` and Z `0x00579670`: the copy-initialised shape that opens about 73
other retail units ([MECHANICS.md](MECHANICS.md#the-vector-constants)).
Here they sit in the middle of the file, after BuildPointNode (last line
0x43a) and before BuildModelPointTree (first line 0x44f), and VC6 emits `$E`
code where the object is defined. GatherModelTriangles (line 0x2fc) uses three
of them earlier, so BoundingBoxTreeBuild.h declares them `extern`, which makes
these definitions external (tier 3; the image does not show linkage). The
names are ours. The four definitions share one `//! codegen` tag.

### BuildModelPointTree

Exact. The `TreeVec3* point = &points[count]` locals of both vertex loops give
retail's operand order: written as `points[count]`, the frame==0 loop's y row
comes out z-term first and the frame loop reads `[vertices+offset]` for
retail's `[offset+vertices]` (1601/1608); the local in only one loop gives
1604 or 1601. Tagged `//! codegen`.

### BuildBoxNode

Exact. Retail copies only the partitioned centres back, not the box corners,
and reads the right half's centres from `rightCenters[leftCount + i]`, so below
the root the subtrees work on boxes that were never reordered. Both are kept as
decoded; tagged `//! retail-quirk`.

## GatherModelTriangles `0x0042c260`: forms tried

Carried over from the header of the former near-miss sample when the body
moved into BoundingBoxTreeBuild.cpp.

```text
PARTIAL 1626/1627: same size and instructions apart from one ModRM/SIB byte: the remap pass
reads keep[corners[k]] as [keep + offset] where VC6 gives [offset + keep].  The loop-variable
names of the merge passes (j outer, k inner, i for the copy) are the ones that put every local
in retail's stack slot; other choices only move slots.
Round 9: `remap = 0;` at the top of the function is what gives retail's reload order before
the 0x348 allocation (numCorners, then remap; without it VC6 reloads remap first, 1622).
Inferred from that order (the cleared value is never read), kept because only remap works.
Clearing any other single local there is inert or worse (keep 1614, k/i 1622, the rest
1618), and clearing keep as well, or numCorners before remap, loses it again (1622).  With it,
for the remaining byte: any second local cleared after remap, the remap pass on i/j/n/t/
first/end/inside/numTaken, a while loop, keep declared before remap, `!= 0`, `*(keep + c)`,
`corners[k][keep]`, `*&keep[...]` and an `int* slot = &keep[corners[k]]` local are all 1626;
`== 1` is 1624, `> 0` 1625, the negated test 1609, `n = remap[...]; if (!keep[...]) n =
remap[n];` 1481, a ternary 1472 and a descending loop 1378.
The earlier passes below were measured without `remap = 0;`.
For the remap read, *(keep + c), corners[k][keep], != 0, a corner local (t, n, i
or first), a ternary and the negated test leave [offset + keep] or reshape the pass (57+ lines).
For the reload order, numCorners set just before the 0x348 allocation (from numTris, n or
numTaken) or numTris * 3 as the size reshape the function (300+); declaration order does not
matter.  Both spots look like register-allocation choices with no source lever found.
Walking the corners with a pointer local (`int* corner = corners; ...
keep[*corner]`) in the remap pass keeps [offset + keep] and reshapes the pass (1370/1623).
Moving `numCorners = numTris * 3` after the corners, remap or positions allocation or
after `n = 0` is worse (1591, 1568, 1523, 401).
Remap-pass index casts ((unsigned), (unsigned long), (long), (int)) and keep/remap declared as
unsigned int*, long* or unsigned long* are inert (1622); (unsigned short) is 1467.  An inline
remap helper is 1622 as a for loop, 1470 with a corner local and 1370 as a pointer walk.
Round 15, with `remap = 0;` (all 1626 unless noted): keep/remap/corners pointer aliases taken
before the loop; each of the other 18 locals cleared before `remap = 0` or after `numTris = 0`
(keep, or numCorners before remap, 1622); `numTris = 0` first; a late-folded flag test at
four positions (inert, scratch only); inline TreeIsKept accessors in either parameter order,
int or bool; `0 !=`, `!!`, `!(== 0)`, `!= false` (`>= 1`/`== true` 1624, `& 1` 1623, `< 1`
1483); a corner local used in one of the three reads (with the test and another read 1478);
an `int* corner = &corners[k]` local in four use patterns; the else arm first 1609, a
two-step remap 1583, the remap read first 1485.
2026-11-28 ruler: one to four dead global probe stores after `remap = 0;`,
before `numUnique = 0;`, before the unique allocation, before the DebugFree
block or before SetMatrixIn leave the SIB byte (1 differing instruction with
the probe stores stripped); before the remap pass they reshape it (7+).
```

## BoundingBoxTree.cpp

`src/krusty2/BoundingBoxTree.cpp` holds the run-time queries against the
bounding-box trees, extent `0x00424690..0x0042ad2f` (strong inference; [Unit](#unit)
gives the evidence). The functions sit in retail order. Five are near misses that moved
in from their sample, each tagged `//! nonmatching`: BoxCapsuleOverlap, BoxTriangleQuery,
SegmentTriangleQuery, TreeTreeQueryNodes and SegmentSegmentDistance
([Functions](#functions-1) has their status). The other 43 registered targets
(`src/krusty2/targets.json`) are strict exact.

The near misses call retail's out-of-line vector helpers through by-value views
(`Vec3Add`, `Vec3Sub`, `Vec3Scale`, `Vec3LengthRef`, ...), where the exact functions
use the pointer-form providers (`Vec3AddCall`, ...); `config/game_build.json`
`link_aliases` joins each view to its provider.

### Unit

The unit has no `__FILE__` string and no RTTI, so its file name is not attested; the
header and source names are ours (tier 3). U4 renamed the source from
`BoundingBoxTreeQuery.cpp`, which sorted after BoundingBoxTreeBuild.cpp, so that it
sorts where its code lies, after bmpfile.cpp. The extent rests on:

- Before it: bmpfile.cpp, whose last function ends at `0x00424689`. After it:
  BoundingBoxTreeBuild.cpp (`0x0042ad30`, its partition helpers; own `__FILE__` xrefs
  from `0x0042b75e`).
- `.CRT$XCU` lists, between bikerace.cpp's set and BoundingBoxTreeBuild.cpp's
  (`0x0042d250`), this unit's kVec3 set (`0x00429400..0x0042953b`, Math3D.h's four
  constants) followed by its five empty initializers (`0x00424690..0x0042472f`). The
  empty ones are the file statics with empty user constructors (three Matrix4, two Vec3
  arrays); they are indistinguishable from each other in the image.
- `.bss` `0x00578ea0..0x00579070` is read only by this code (the kVec3 set is
  interleaved with the statics), except g_CollisionScratchPoints/Count and
  g_CollisionBoxResult, which the collision code also uses. The never-written flag
  `0x00579668` that SegmentTriangleQuery reads lies outside that range, owner unknown;
  the unit defines it for the link.
- Every function is called from here or from the collision code (CollisionObject.cpp,
  `0x004335cb..0x00439cb8`); MatrixMultiply and the Vec3Transform* helpers also from the
  scene graph and LightEmitter.
- `0x00428060` and `0x00428090` (Vec3 operator+= and operator*(float, const Vec3&)) sit
  in the range but are COMDAT copies of Math3D.h inlines shared with other units
  (`samples/physics/helpers/VectorOps.cpp`).

### Behaviour

Differential review against retail (`tools/emu_diff.py CASE`):
`segment_segment_distance` 0x42a640, `segment_triangle_query` 0x427c10,
`box_capsule_overlap` 0x425900, `box_triangle_query` 0x426be0, `tree_tree_query`
0x4280e0 and `box_overlap` 0x424ab0 show no differing run (counts in the commit that
moved the bodies here).

```bash
python tools/run_physics_samples.py --strict \
  --source src/krusty2/BoundingBoxTree.cpp \
  --vc6-root "$VC6_ROOT" --exe "$MCM2_EXE"
```

The run reports `43/48 strict exact`; the five near misses are registered as partial.

### Functions

In retail order. The source shapes below reproduce retail; the original text is
unknown (tier 3). BoxOverlap and, among the near misses, BoxTriangleQuery, the inline
SAT of TreeTreeQueryNodes and SegmentTriangleQuery get retail's mix of expanded and
out-of-line vector helpers from the natural operators and inline helpers (VC6's inline
budget). The out-of-line copies are the COMDATs `0x0042a450`, `0x0042a510`,
`0x0042a5e0` and `0x005087b0` and the Vec3 operators. The scores in the forms tried are
from `tools/run_physics_samples.py` (VC6 SP3, `vc6_o2_ml`).

#### Helpers

The header's inline helpers and call views, which BoundingBoxTreeQuery.h tags
`//! codegen`:

- QueryDot and QuerySquareMagnitude: VC6 emits (y + x) + z for this grouping (tier 2:
  PointSegmentDistance `0x0042ac00` and SegmentBoxOverlap `0x004253b0` are exact only
  with it; the out-of-line DotProduct copy `0x0040ae30` sums in the same order, and so
  does Vec3Normalize `0x005087b0`, see Mechanics.cpp). The parentheses around `a.y * b.y`
  are for PointInTriangle `0x004278d0` ([OPERAND_ORDER.md](compiler/OPERAND_ORDER.md)
  section 3).
- QueryAbs is retail's compare with 0.0f (`0x00550484`) and negation, not fabs.
- InverseTransformPointInline modifies its by-value point in place: that is what makes
  VC6 copy it at the call site (BoxSphereOverlap `0x00425750`).
- Vec3Call is the call view of Vec3's out-of-line constructor, for the sites where
  retail calls it ([BOUNDINGBOXTREE.md](#out-of-line-vector-constructors) has the body and its
  ABI). `config/game_build.json` links other units' constructor views to the body this
  unit defines.
- SubtractCtorCall, AddCtorCall and ScaleCtorCall expand the operators while their
  constructor is called out of line: the nested expansion is the first one VC6 gives up
  when the budget runs low.

#### SweptBoxOverlap

`0x00424730`, exact. The moved centre and the swept centre are block-scoped locals:
sibling blocks share one frame slot, which then ranks below the delta and extent vectors
as in retail. The centre is read through a pointer for the delta, and the swept centre
is added back component by component (operator+= or a direct read loads the swept
centre first). BoundingBoxTree.cpp tags it `//! codegen`.

#### BoxOverlap

`0x00424ab0`, exact. The seven dot products of each axis test call retail's dot
(`0x0040ae30`) through Vec3DotCall: Math3D.h's DotProduct, left out of line there by
the inline budget, would link a COMDAT copy that sums in another order, with the same
bytes here ([BUILDING.md](BUILDING.md#x87-sum-order-sweep)). The inline cross products need
Math3D.h's parenthesised CrossProduct ([OPERAND_ORDER.md](compiler/OPERAND_ORDER.md)
section 3). BoundingBoxTree.cpp tags it `//! codegen`.

#### BoxCapsuleOverlap

`0x00425900`, near miss: strict 2450 of 4314 bytes, 1283 of 1300 instructions aligned,
4321 bytes compiled (re-measured 2026-12-07). BoundingBoxTree.cpp tags it
`//! nonmatching`, and its two normalisation helpers `//! codegen`.

The source follows the decoded structure (box axes, axes crossed with the segment
direction, three corner directions). Shape points that moved it from 734 strict / 1140
aligned:

- six float corner distances squared through QuerySquares and the corner signs through
  QuerySigned spend the inline budget retail spent (squared-corner constructors and most
  normalisation DotProducts are calls as in retail); QuerySigned written as if/return
  (not ?:) is one step cheaper again (1273 -> 1277 equal instructions).
- one `axis` written component by component and normalised in place
  (axis = Vec3NormalizeInline(axis), named result r): retail keeps the input and the axis
  in one slot. `axis = Vec3(...)` copies through a temporary (1142); a by-value or
  in-place QueryNormalize(Vec3&) helper gives 1136/1219.
- each separating-axis test as named `dist` and `ra` (three QueryDot projections) plus
  the z-first half-segment projection: retail's fadd st(1)/faddp st(2)/fstp st(0) sum,
  the (0 + 0) + z*hz order and the out-of-line DotProduct in the sixth normalisation.
- the box tests read a named |halfSegment| extent first (separate floats per axis).
- the first six normalisations take |v|^2 from retail's dot (0x0040ae30, (y + x) + z)
  through Vec3Dot (Vec3NormalizeInline); with DotProduct they linked Math3D.h's
  out-of-line COMDAT copy, which sums (z + y) + x (same instructions, a different result
  at 24-bit precision). The seventh keeps the inline DotProduct (Vec3NormalizeDotInline):
  its x is 0, so the expanded y*y + z*z equals retail's call. Vec3Dot there too makes all
  seven calls as in retail but leaves that site's v * inv inline (2432 strict, 1293
  aligned), scaling by the unrounded inverse: 6 of 500 emu runs differ at 53-bit
  precision.

Left (17 instructions): the seventh normalisation's DotProduct stays inline (retail
calls it), two fxch in the fifth/sixth tests, c1z's slot (retail 0x48 beside c1x/c1y)
and a permuted frame. Ruled out (equal instructions of 1300): QueryDot for only
boxAxes[2] (1089) or an explicit z-first boxAxes[2] (1171); QueryDot/DotProduct/a
z-first helper for the half-segment too (inlines go out of line); `!(... >= ...)`, `<`,
if/else and parenthesised box tests (1263-1264); a QueryGap corner helper, c1 as a
Vec3, the squares (the rest of this list was cut when the notes moved here).

W7 round 7 (2026-12-07, none kept). Call letters: C constructor `0x00404e60`, D dot
`0x0040ae30`, I FastInvSqrt, M operator* `0x005015b0`; retail is CCCC DIM DIM DIM DIM CC
DIM DIM DIM, the source ends DIM IM (seventh dot expanded), and the same
Vec3NormalizeInline at all seven sites ends DIM DI C (the seventh scale expanded, its
constructor called; 2432 strict, 1293 aligned).

- Budget ruler (probe only): never-taken `if (0) s_mode = n;` statements spend budget
  without code. With the same helper everywhere, 4 of them in QuerySquares (two
  expansions) leave DI C, 5 to 8 give retail's DIM; 1 per normalisation (seven
  expansions) is too little, 2 or 4 are enough; 6 more in the caller's own body undo 2
  per normalisation (the budget grows with the caller). The original spent at least
  about ten such statements' worth more budget before the seventh normalisation's
  nested calls were considered.
- A named result in the projection dot (`float d = ...; return d;`, 24 expansions here)
  is the one natural form found in that window: retail's call letters and every one of
  retail's 1300 instructions (2448 strict; two extra fxch in the fifth and sixth tests
  and the permuted frame remain). Not kept: in the shared QueryDot it turns
  PointSegmentDistance `0x0042ac00` from exact to 89 of 289, and a second dot helper with
  a named result for this function alone is not a plausible source (the ruler's window
  is wide, so the bytes do not single that helper out).
- No change of the call letters (same helper everywhere; strict, aligned): a named
  result in QueryAbs (2471, 1289) or QuerySquares (2432, 1293), QueryAbs as if/return
  (2484, 1289), named box axes (2479-2508, 1285), the normalise helper with an early
  return (2451, 1293), without the named inverse (1006) or starting from `r = v` (662),
  QuerySigned as `?:`, with a named or modified result or testing `p >= 0` first
  (2449-2599, 1089-1289). QuerySigned as if/else on a named result with the early-return
  normalise gives retail's letters but 1079 aligned; a helper for the half-segment
  projection calls the projections out of line.

2026-12-20: a typedef-prefix scan (k = 0..63 typedefs ahead of the unit,
`tools/sweep_variants.py`, 64 compiles) is flat at 2450/4314 (with the bound
`?BoxCapsuleOverlap@@YAHPBUVec3@@...` symbol; the census's CollisionVec3 name
is not in the /Z7 object, which is why shift_score skips this row). The
DotProduct call retail keeps out of line for the seventh axis is an
inline-budget boundary; nothing new.

#### LeafNodeQuery

`0x004269e0`, exact. Case 1 reaches the second end point as `ends[1]` through a
`const Vec3* ends = leaf->end` pointer, and the half extents are copied before the
centre.

#### BoxTriangleQuery

`0x00426be0`, near miss: strict 1542 of 2576 bytes, 636 of 642 instructions aligned,
2576 bytes compiled (re-measured 2026-12-07). BoundingBoxTree.cpp tags it
`//! nonmatching`, and QueryMinBFirst/QueryMaxBFirst `//! codegen`. The third edge,
which repeats the second one's direction (the comment at the function), is
retail's: a quirk the source keeps.

The 13-axis box/triangle SAT (2576 bytes here; linked masked 1.000, strict 0.709).
Every instruction aligns with retail in the masked comparison, and the frame (0x164)
matches. Left: stack-slot assignment only (the transformed vertices sit at esp+0x38..
here, esp+0x50.. in retail, and case 1..3 temporaries differ), so run_physics_samples'
positional byte score is 64% (66% for the 2572-byte shape before). The seven dots of
each axis call retail's `0x0040ae30` through Vec3Dot (see [BoxOverlap](#boxoverlap)).

Edge projections: retail computes p2 = p0 - Dot(e1) first and keeps it on the x87 stack
(`fsubr [p0] ; fst [esp+0x80]`), then p1 = p0 - d1 (`fst` twice), and the inner min/max
compares p1 against the unrounded p2 (`fcomp st(1)`). The old named `float p2` was
stored with `fstp` and reloaded, rounded to binary32, so at 53-bit precision (FPCW
0x027f) the separating test could flip by one ulp (2 of 2250 runs at -n 1500; 0 at
24-bit). QueryMinBFirst/QueryMaxBFirst with (p0 - d2, p0 - d1) give retail's order: 0 of
2250 at both 0x027f and 0x007f. They test the second operand first because VC6 expands
an inline's arguments left to right: the first difference stays on the x87 stack
(stored to its CSE slot with fst) while the second is stored and compared against it.

Ruled out for this: p1 assigned inside the call (copy-propagated; the inline budget
moves, 2532 bytes); p1 or p2 named with the other an expression (2528 bytes, or p1
evaluated first); d1 reused as p1; the min/max split into statements; a p[3] array; the
plain QueryMin/QueryMax on expressions (p1 first, or a reversed test that differs at
equality); `a > b ? b : a` forms; the BFirst helpers for the outer min/max too, or with
swapped outer operands (16..20 differing instructions). Earlier rounds (by value, by
const reference, if/return bodies, macros, three-argument inlines, other argument
orders) are in Git.

2026-12-19: `tools/frame_search.py` (budget 6) finds no use-count change
that gives retail's frame; `tools/frame_layout.py` wants seven more uses of
`e2` and two of `boxRadius`, more than any plausible spelling adds.
`tools/mutation_search.py` (all kinds) raises nothing.

2026-12-20: a typedef-prefix scan (k = 0..63 typedefs ahead of the unit,
`tools/sweep_variants.py`, 64 compiles) is flat at 1542/2576.
`tools/frame_search.py` (budget 6) finds no edit set within 6;
`tools/register_web.py` finds every register on its own partner. Stays R
(frame slots only).

#### LeafPairQuery

`0x004275f0`, exact. Case 1 reaches the second end point as in
[LeafNodeQuery](#leafnodequery). Case 2's `segment[2]` is declared at function scope,
where retail gives it its own slots above case 1's locals (the former 12-byte frame
difference). BoundingBoxTree.cpp tags it `//! codegen`.

#### SegmentTriangleQuery

`0x00427c10`, near miss: strict 943 of 1101 bytes, 344 of 352 instructions aligned,
1101 bytes compiled, retail's length (re-measured 2026-12-07). BoundingBoxTree.cpp
tags it `//! nonmatching`, and the helpers of its shape `//! codegen`.

The natural operator form gives retail's exact sequence of inline and out-of-line
helpers (five constructor calls, operator*(float, Vec3), three Vec3::operator+= calls).
The segment is moved into the triangle's frame relative to the sweep record's offset,
clipped against the face plane, and on a hit inside the triangle the record's offset,
contact, scale, count and the contact normal list (0x00579068/0x00579014, deduplicated
through 0x005299e0 unless 0x00579668 is set) are updated; the two flag branches are
literal (the set-flag branch adds the push vector a second time and replaces the
contact). Differences: retail keeps the constant 1 in ebp (count, scratch count and
result), so its register plan and the copy of segment[1] at entry differ.

The helpers of its shape:

- `g_SweepRecord` is a macro: retail reloads the record pointer at every use, and a
  macro keeps that without spending inline budget.
- QueryDotZFirst: a z-first push dot in the clear-flag arm moves the arm to retail's
  load order and gives 374 (349 with DotProduct in both arms); the same helper in the
  set-flag arm loses (332 alone, 357 in both).
- QueryDotZKept: retail's set-flag arm computes the z product first, keeps it on the
  x87 stack and adds it to x + y last (`0x00427f0d..0x00427f23`, popped at
  `0x00427f2b`): 424, and retail's (x + y) + z sum. The flat DotProduct gave
  (z + y) + x, an ulp apart at 24-bit precision.
- TransformPointYZX: retail copies segment[1] at entry and sums the second point's y row
  (y + z) + x; the natural TransformPointInline gives (x + z) + y there, which rounds
  differently at 24-bit precision (`tools/emu_cases/segment_triangle_query.py`).

The two flag arms as one if/else followed by a single `return 1`, and the dedupe loop
setting a `found` flag before its `break`, give 943 at retail's length: VC6 then hoists
`mov ebp,1` above the flag test and duplicates the epilogue, and the threaded flag leaves
one exit test where `if (i >= count)` after the loop added a cmp/jcc (10 conditional
jumps against retail's 9). The shared return alone gives 783; the flag alone 437. An
`isNew` flag or a `goto` past the append give the same 943; `isNew` in the loop
condition 736. What remains is the entry copy of segment[1] (20 instructions): retail
interleaves its stores with the segment[0] copy and pushes edi at 0x4f. Explicit
`p0`/`p1` copies and in-place copies do not move it (943); transforming the end point
first gives 917, both transforms before the subtraction 159.

2026-12-20: a typedef-prefix scan (k = 0..63 typedefs ahead of the unit,
`tools/sweep_variants.py`, 64 compiles) is flat at 943/1101.
`tools/register_web.py`: one web swap of eax (edx 3 of 95) and a point swap at
+0x18. Stays R.

#### TreeTreeQueryNodes

`0x004280e0`, near miss: strict 450 of 2160 bytes, 589 of 631 instructions aligned,
2228 bytes compiled (re-measured 2026-12-07). BoundingBoxTree.cpp tags it
`//! nonmatching`, and BoxOverlapInline `//! codegen`.

It expands the SAT of BoxOverlap inline with every helper called out of line except
QueryAbs, which this source reproduces through an inline copy of the BoxOverlap body
(BoxOverlapInline; BoxOverlap itself is not expanded in SweptBoxOverlap or
TreeBoxOverlap, so it cannot be the inline function). BoxOverlapInline declares its
arrays first, which keeps their constructors expanded at the low budget left there, and
its dots call retail's `0x0040ae30` through Vec3Dot (see [BoxOverlap](#boxoverlap)). A's
radius is grouped |a0| + (|a1| + |a2|) for retail's order
([BUILDING.md](BUILDING.md#x87-sum-order-sweep)), where the flat sum came out
(|a2| + |a0|) + |a1|.

Differences: VC6 here still expands the first a[] constructor, and the recursion tails
are cross-jumped differently (retail's leaf branches jump into the b-children tail of
the box branch). Budget: one more accessor expansion anywhere after the box test (a
QueryIsLeaf/volume/child accessor; the same ones in the leaf-pair test before it change
nothing) makes the a[0] constructor a call as in retail, but the second array's default
construction then goes through the vector constructor iterator (??_H), which retail
never calls; dearer QueryAbs forms, named sums, an axis reference, moving or merging the
array declarations and aggregate-initialised arrays do not give retail's pattern either.
Tails: `int hit = 0` inside each leaf arm gives retail's leaf code (useMotion pushed per
arm, hit cleared after the pushes), but VC6 then merges the box a-children call into the
b-children one and the leaf arms into each other; 24 hit/return layouts (shared,
per-arm, early-return, function-level hit) do not give retail's merge. On 2026-12-19
([compiler/CROSS_JUMP.md](compiler/CROSS_JUMP.md#the-rule)) the leaf test was written first
(`if (a->volume < 0.0f || b->volume < 0.0f)`), which gives the same code (450). One
function-level `hit` gives 239, and early `return 0`s with one `return hit` give 192
(`else if (LeafNodeQuery(...))` changes nothing; an early `return 0` for a failed
LeafNodeQuery merges every tail, 557/631). The out-of-line Vec3Call for a[0] (or a[0]
and a[1]) only moves the expansion to the next constructor (472/177, 469/161
bytes/differing; all three give 93/235), so one call stays missing in the s15 reference
diff; its 0x22/0x86 immediates are the jump table after the function's ret
(0x00428914), a false positive.

2026-12-20: a typedef-prefix scan (k = 0..63 typedefs ahead of the unit,
`tools/sweep_variants.py`, 64 compiles) is flat at 450/2160; shift score 0.735
(census 0.908). The [CROSS_JUMP](compiler/CROSS_JUMP.md) forms recorded on
2026-12-19 stand; the k-scan shows the leaf arms' merge is no
declaration-count tie.

#### GrowBoxByTransformedBox

`0x004290d0`, exact. Its inline transform, TransformPointGB, brackets the y and z terms
of the x and z rows. The loop writes a new local, `mid`, which VC6 homes in the dead
`center` argument slot
([MATCHING.md](MATCHING.md#wave-10-soultree-and-box-tree-query-slice));
the transformed centre's x is then only read by `d.x` and is not stored.
BoundingBoxTree.cpp tags both `//! codegen`.

#### SphereTreeQuery

`0x00429570`, exact. The misses share one `return 0` tail with the inner node's box
test, the first child's nonzero result is returned as is, and the second child's call
is not in tail position: VC6 turns `return SphereTreeQuery(...)` into a loop
([MATCHING.md](MATCHING.md#wave-10-soultree-and-box-tree-query-slice)).
The point branch's own block lets its locals share the triangle branch's slots, and
`d`, dead once the plane distance is known, holds the scaled normal: retail gives both
one slot. BoundingBoxTree.cpp tags it `//! codegen`.

#### CapsuleTreeQuery

`0x004298c0`, exact. Its tails are SphereTreeQuery's. `q` and `e` are declared with the
branch: the operator temporaries then take the two slots retail gives them instead of
q's and e's. The point is copied and transformed in place, and its distance goes to the
length helper by reference. `dist` is declared outside the block that holds its call's
temporary, which keeps the result's storage of the original single call expression.
BoundingBoxTree.cpp tags it `//! codegen`.

#### SegmentTreeQuery

`0x00429e90`, exact. `hit = ScaleCtorCall(d, t); hit += p;` (retail adds into the
constructor's temporary), and the box recursion as the `else if` arm, so that both
failures share one `return 0` tail.

#### MatrixMultiply

`0x0042a1a0`, exact. Both matrices are passed by value: retail pushes 2 x 64 bytes,
and the callers pop them with `add esp,0x84`.

#### SegmentSegmentDistance

`0x0042a640`, near miss: strict 73 of 1471 bytes, 434 of 468 instructions aligned, 1458
bytes compiled (re-measured 2026-12-07). BoundingBoxTree.cpp tags it
`//! nonmatching`, and its helpers `//! codegen`.

Written with explicit call views. Retail homes the plane parameters, clamps and the
first length in the dead d0/d1 argument slots (frame 0x60); VC6 here keeps them in a
0x80 frame, and the inline cross products load a's components first in the x term.
Retail also copies the `0x005015b0` product twice, to `[esp + 0x1c]` and again to
`[esp + 0x34]` (the second copy at +0x168..+0x179), where VC6 copies it once. Before the
first DotProduct call (+0x2e5) retail sums the offset dot as (x + y) + z with z loaded
first (+0x292..+0x2e3), where VC6 loads z last (ours +0x2ab).

- SegCross, SegNormalize and SegLength are written against the call views: the natural
  operator form expands more helpers than retail (VC6 there keeps DotProduct(n, n), the
  in-range operators and the second plane's denominator inline where retail calls them).
- SegClamp01 takes the min, then the max: retail loads 1.0 through the FPU in the upper
  arm and skips the zero test there (the `v < 1 ? max(v, 0) : 1` form stores the
  immediates; 76 -> 56 differing).
- t0's denominator is spelled out: with DotProduct VC6 sums it (y + z) + x once t1 takes
  retail's shape, where retail sums (x + y) + z.
- The t1 numerator sums (off + xy) + z as retail does, the z product computed first and
  kept; without the z temporary VC6 compiled ((x + y) + z) + off, which rounds
  differently at 24-bit precision. [BUILDING.md](BUILDING.md#x87-sum-order-sweep) has
  retail's addresses for both sums and the scores before and after.

2026-12-20: a typedef-prefix scan (k = 0..63 typedefs ahead of the unit,
`tools/sweep_variants.py`, 64 compiles) is flat at 73/1471; shift score 0.462
(census 0.622). The 0x60 against 0x80 frame (retail homes values in the dead
argument slots) is unchanged by the scan.

## Collision shape construction connections

Related [ownership and scene-traversal connections](COLLISIONOBJECT.md#collision-ownership-and-scene-traversal)
cover tree destruction, model enumeration and class-name logging.

CollisionObject's hull, model and mesh setup now calls five existing source
providers: IdentityMatrix (`0x4a1410`, 71 bytes), BuildModelTriangleTree
(`0x42c8c0`, 928 bytes), BuildTriangleMeshTree (`0x42cc60`, 831 bytes),
BuildModelPointTree (`0x42d390`, 1,608 bytes) and BuildModelBoxTree
(`0x42dc90`, 501 bytes). All five complete provider bodies match retail with
relocations resolved. No implementation body changed.

`BoundingBoxTreeFunctions.h` shares those declarations between the provider
and physics caller using forward-declared pointer types. The full tree header
contains a different TU's vector constants; importing it into CollisionObject
would conflate those constants with the physics TU's existing initializer set.
This interface header does not introduce another class definition or wrapper.

### Boundary evidence

The six affected caller bodies are complete strict matches:

| Caller | Retail entry | Bytes | Connected calls |
| --- | --- | ---: | --- |
| SetModelShape | `0x4324b0` | 615 | identity, model triangles, model points |
| SetHullShape | `0x432720` | 214 | identity, model triangles, model points |
| SetTriangleMeshHullShape | `0x4328b0` | 231 | identity, mesh triangles |
| SetMeshShape | `0x432ab0` | 122 | model boxes |
| ReadShape | `0x439e10` | 178 | identity |
| ReadModelShape | `0x43a050` | 387 | identity |

Each root still uses the original `0x24` allocation. BoxTreeNode and the
collision bounds view have their center at `+4`, half-extents at `+0x10` and
children at `+0x1c/+0x20`. Hull local and relative matrices remain at `+0x88`
and `+0x148`; triangle roots, point roots and vertex arrays remain at
`+0x188/+0x18c/+0x190`. Vectors are 12 bytes and matrices 64 bytes with the
translation row at byte 48.

Model and frame pointers retain their primary scene addresses. Retail RTTI for
D3DIMSoultreeObject places SoultreeObject at zero and GameObject at `+0xc`;
no secondary-base adjustment belongs on these calls. The builder's model fields
at `+0x1a4/+0x27c/+0x28c` agree with the corresponding canonical model fields.
These selected accesses do not establish whole-class equivalence for the
remaining provisional views.

Model triangle construction returns its allocated vertices through the same
pointer-to-pointer argument. Mesh triangle construction receives the same
writable copied vertex array and integer indices. Point-tree construction keeps
the optional frame pointer. Box-tree construction intentionally transforms
`2 * count` consecutive corner vectors in place, using a copied inverse of the
const input matrix; its mutable vector pointer preserves this contract.

The five IdentityMatrix calls now express the canonical by-value Matrix4
return. VC6 supplies the same hidden output pointer and copies the same sixteen
DWORDs from the returned address. Complete caller identity covers the allocation,
argument order, calls and exception metadata around these operations.

### Verification

The point-tree builder also uses the supplied TransformVertexGroups
(`0x440d40`, 486 bytes) and GetMatrixIn (`0x4fca80`, 494 bytes) methods.
Both complete providers and the 1,608-byte caller match strictly. Its three
direct calls preserve the primary scene pointer and the 64-byte matrix output.
The isolated real link removes these two obsolete names, reducing 423 to 421
unresolved symbols without additions. All 40 production tree sections and
268 relocations remain identical under these two verified name substitutions.

The same declarations update the nonadmitted GatherModelTriangles sample.
Its complete 1,627-byte body improves from 1,618 to 1,622 matching positions:
two independent stack-local MOV reloads exchange order at offsets 1257–1264,
now matching retail. All other bytes and relocation records are unchanged;
neither reload changes flags or memory, and no branch or symbol targets the
interior of that window. This remains a partial match outside the game build.

`tests/test_collision_connections.py` checks the thirteen complete
caller/provider bodies, fourteen direct call sites, primary/secondary model RTTI
and both independently compiled layout views, plus the complete partial sample.
The private before/after audit
preserves all 199 nondebug sections and 1,044 relocations across CollisionObject,
BoundingBoxTreeBuild and MatrixUtil under the five verified external renames.
No bytes or relocation addends are normalized, and no extent is shortened.

Before the game linked, the isolated real build compiled 211/211 translation
units and reduced missing symbols from 434 to 429, removing exactly these five
names with no additions. This supplied the real collision constructors'
dependencies; it does not establish scene loading or racing.

```powershell
$env:PYTHONPATH='.'
$env:VC6_ROOT=(Resolve-Path work/vc6sp3-disc).Path
$env:MCM2_EXE=(Resolve-Path work/game/mcm2.exe).Path
python tests/test_collision_connections.py
python tools/build_game.py -j6
```

## Collision query connections

CollisionObject now calls eleven existing source providers through their canonical
declarations. The declarations live in
`src/krusty2/BoundingBoxTreeQueryFunctions.h`; it imports no query implementation,
inline arithmetic, vector constants or alternative class definition. The query
provider header shares those declarations. Collision payloads retain their
existing provisional types and layouts, with explicit casts at the call boundary.

| Provider | Retail VA | Complete bytes | Production call sites |
| --- | --- | ---: | ---: |
| TreeTreeQuery | `0x00428950` | 708 | 5 |
| TreeBoxOverlap | `0x00428c20` | 395 | 4 |
| SphereTreeQuery | `0x00429570` | 789 | 2 |
| SphereTreeQueryWithVertices | `0x00429540` | 48 | 2 |
| CapsuleTreeQueryWithVertices | `0x00429890` | 48 | 4 |
| SoultreeObject::GetPositionIn | `0x004fc9a0` | 134 | 3 |
| SweptBoxOverlap | `0x00424730` | 891 | 6 |
| BoxSphereOverlap | `0x00425750` | 419 | 2 |
| GrowBoxByTransformedBox | `0x004290d0` | 805 | 2 |
| Vec3TransformNormal | `0x0042a450` | 91 | 5 |
| Vec3TransformPoint | `0x0042a510` | 100 | 3 |

All eleven providers already exist in `BoundingBoxTree.cpp` or
`soultree.cpp` and match their complete retail extents with resolved relocations.
The 38 emitted calls belong to 18 CollisionObject methods, including two
in the capsule query `0x00439600` (moved from a sample aggregate into
`CollisionObject.cpp`); its complete 532-byte body remains strict with the
canonical CollisionObject bindings.

### Boundary evidence

The query's interior node and collision bounds view both place the center at
`+4`, half extents at `+0x10`, and children at `+0x1c/+0x20`, with size `0x24`.
Point and segment leaves are shorter (`0x10` and `0x1c`); the query discriminates
them using the marker at zero. This is a boundary/layout observation, not proof
that every provisional payload represents one original C++ class.
`TreeBoxOverlap` reads only center/half extents from its two node arguments.
Consequently, the existing stack bounds whose marker/children are uninitialized
remain valid for that specific call.

`TreeTreeQuery` receives two tree pointers, two 64-byte input matrices, a mode,
a vertex-array pointer and an optional **input motion matrix**. Its last argument
was previously named `out`; the provider copies it and selects motion traversal.
The collision callers retain the exact addresses: hull `+8`, relative frame
`+0x148`, or null. Vertex pointers retain their original addresses and mutability.
Capsule calls still pass two consecutive 12-byte endpoints. No arrays become
pointer storage, and no temporary geometry is substituted.

Vectors passed by value remain three stack DWORDs. Reference casts expose those
same bits to the existing by-value parameters; they do not change those
parameters into references or perform floating-point conversion. This also
preserves negated temporaries and the in-place normal/point transforms.
`GrowBoxByTransformedBox` reads the existing center and half extents before
updating their union with the transformed box. The connection retains this
input/output behavior, including alias relationships.

The three node-position calls retain the primary scene pointer, null frame and
12-byte destination. Retail primary D3DIMSoultreeObject RTTI places SoultreeObject
at zero and its separate GameObject base at `+0xc`; no GameObject adjustment is
introduced. Direct caller bytes and the complete `ret 8` provider establish the
specific call boundary. Whole provisional-class identity is not claimed.

### Preservation and native checks

Both the six pointer-only connections and the subsequent five by-value
connections were compiled privately against `799f6e9d` before production changes.
Across CollisionObject, the query provider, CollisionCharacter and the two BVH
sample aggregates, all **315 nondebug sections and 2,116 relocation destinations**
remain identical under the eleven named external substitutions. The collision
sample aggregate that then held the capsule query preserved all **136 sections and
732 relocations**; that is now the canonical CollisionObject.cpp object.
Comparisons use defined destination section/offset identity for local symbols;
there are no instruction, extent, filename or other data exceptions.

The isolated authentic source build compiled **214/214 TUs**, reducing unresolved
names **404 → 393**: exactly those eleven imports disappeared and none appeared.
All **214 pre-existing production objects, 10,460 nondebug sections and 45,294
relocations** are preserved under the same substitutions.
This connects supplied implementations; it does not complete the collision
subsystem or the game link.

`tests/test_collision_connections.py` checks **195 strict cases**, **17
complete partial fingerprints**, all eleven providers and the 38 retail direct
call boundaries. Partial fingerprints come from the published
baseline; no partial result is promoted to exactness. Registered target windows
can contain jump-table data after code and are not asserted to be new CFG proofs.

The native fixture checks both actual header layouts and executes four unchanged
production helper bodies extracted into a temporary test TU. Both the original
production object and the extracted object must match each complete retail body
before execution. **10,535 cases** cover overlapping inputs/outputs, by-value
snapshots, negated temporaries, in-place transforms, signed zero, subnormal and
nonfinite input bits, and existing bounds that participate in a union. Independent
finite geometry checks distinguish points from directions, compare unions against
eight transformed corners, and verify the sphere test's exclusion of tangency.
No helper implementation is replaced by a mock.

The native checks cover these helpers and call boundaries, not recursive tree
traversal, complete collision behavior or gameplay. Other dependencies, including
`TreeTreeQueryNodes`, `BoxCapsuleOverlap` and provisional shared-global views,
remain unresolved as matches (the game build links their near-miss bodies; see
`docs/BUILDING.md#collision-and-contact-near-miss-bodies`).
Query TU attribution remains the documented inference in
`BoundingBoxTree.cpp`.

```powershell
$env:PYTHONPATH = '.;tests'
$env:VC6_ROOT = (Resolve-Path work/vc6sp3-disc).Path
$env:MCM2_EXE = (Resolve-Path work/game/mcm2.exe).Path
python -m unittest test_collision_connections
```

## Collision query state and scene matrices

Three provisional CollisionObject imports now connect to existing source
definitions. No provider algorithm or storage allocation changes.

| Previous boundary | Existing provider | Evidence |
| --- | --- | --- |
| `CollisionSceneNode::GetMatrixIn` | `SoultreeObject::GetMatrixIn` | `0x4fca80`, complete 494 bytes; four direct calls |
| `SegmentTreeQueryWithVertices` with `void*` node | Same function with `QueryTreeNode*` | `0x429e60`, complete 33 bytes; two direct calls |
| `g_CollisionBoxResult` as `CollisionBoxResult*` | Existing `QueryHit*` global | Writable pointer at `0x579058`; setter and query producer agree on record fields |

The scene calls retain the primary receiver, null frame and 64-byte destination.
The hull/model/mesh payload offsets and the model-element destination remain
unchanged. The canonical scene provider updates/copies its world matrix; these
calls introduce no GameObject secondary-base adjustment. The existing primary
RTTI and caller evidence described in [the query connections](#collision-query-connections)
applies to this same SoultreeObject boundary.

The segment entry receives two contiguous 12-byte endpoints, the unchanged tree
pointer, the caller's inverse matrix and its mutable vertex array. Its complete
body stores that array for the leaf tests and calls the existing segment query.
The two calls remain inside the complete nonexact SegmentTouchesObject candidate;
their connection does not promote that candidate to exactness.

### Shared hit record

`BoundingBoxTreeQueryState.h` contains the existing `QueryHit` declaration moved
verbatim from the query header. It declares the existing shared pointer and
scratch count. Their definitions remain in `BoundingBoxTree.cpp`.

The pointer occupies four bytes of writable zero-initialized storage. Retail's
complete ten-byte setter writes the unchanged argument address to `0x579058`;
the source setter now casts the existing provisional record pointer to `QueryHit*`
before that same store. The global remains a pointer, not inline record storage.

Both record views are 20 bytes: fraction at `+0`, point pointer at `+4`, and three
normal components at `+8/+0xc/+0x10`. The query updates the fraction, endpoint
pointer and face normal after accepting a closer hit. Collision retains its
existing stack/contact records and casts only when storing the pointer or
accessing its provisional normal field. No object is copied, constructed or
replaced at this boundary. These field and access facts do not establish complete
original class identity.

The separate `g_CollisionScratchPoints` array connection remains deferred.
Changing its provisional element view altered a partial caller's inline decisions
and complete body. This slice preserves that array's declaration and accesses;
it supplies no alias or substitute array.

### Verification

Same-path VC6 compilations of published `eb470e53` and this change preserve all
**451 nondebug sections and 2,848 relocations** across CollisionObject, the query
provider, CollisionCharacter and all three collision/BVH sample aggregates.
Only the three external decorated names change. All raw bytes, relocation
addends and defined destination identities remain unchanged; no instruction,
filename or data normalization is needed.

The isolated real source build compiles **215/215 TUs** and reduces unresolved
names **386 → 383**, with exactly three removals and no additions. All **215 old
objects, 10,465 nondebug sections and 45,316 relocations** are identical under
those three substitutions. Private evidence is retained in
`work/game-build/collision27/{objects,renames,all-production-objects}.json`.

The existing query connection regression retains **193 strict cases and 31
complete partial fingerprints**, including the canonical bodies emitted again
inside the collision sample aggregate. The new state test checks the provider
storage, four-byte setter write, actual record layouts, canonical imports and
complete scene/query bodies.

Its native test executes the unchanged production setter and five query/helper
bodies in separate temporary objects. Both the production and extracted objects
must match their complete retail bodies before execution. Actual canonical
CrossProduct and VectorCalls objects supply the remaining math dependencies.
There are no scripted query workers or replacement helper implementations.

**56,448 native cases** compare against independent triangle/segment expectations:
front/back faces, translated coordinates, scaled normals, boundary points, misses,
pre-existing closest fractions, both child orders, repeated leaf pointers and
separate vertex arrays. They verify the complete guarded destination record,
untouched alternate record, shared pointer identity and unchanged geometry,
matrices and endpoints. Null setter calls and alternating caller-owned records
exercise pointer storage independently from query execution.

These tests establish the bounded source connections and hit-record behavior.
They do not establish complete collision handling or gameplay. Other query
workers, scratch-array imports and segment math dependencies still prevent the
complete game link.

```powershell
$env:PYTHONPATH = '.;tests'
$env:VC6_ROOT = (Resolve-Path work/vc6sp3-disc).Path
$env:MCM2_EXE = (Resolve-Path work/game/mcm2.exe).Path
python -m unittest test_collision_connections test_collision_connections
```

## Out-of-line vector constructors

Retail has one out-of-line three-float vector constructor, the 25-byte body at
`0x00404e60` (seven `mov`s and `ret 0xc`), between BackgroundImage.cpp and
BaseObject.cpp; many units call it where the constructor would otherwise be
expanded. The source has two definitions of it:

| Type | Declared in | Body |
|---|---|---|
| `CollisionVec3` | `src/krusty2/CollisionTypes.h` | `src/krusty2/CollisionVectorConstructor.cpp` |
| `Vec3Call` | `src/krusty2/Vec3Call.h` | `src/krusty2/BoundingBoxTree.cpp` |

`Vector3Call` (below) is its Vector3 spelling, declared only and linked to
Vec3Call's body. Authentic VC6 SP3 emits the complete retail body for each
definition. Which unit's copy retail kept is not known: the linker keeps the
first of identical pick-any copies, and the slot between the two units gives
no owner. CollisionVec3 stays its own type
([NAMING.md](NAMING.md#vector-folds)).

### Vec3Call

`Vec3Call.h` declares `Vec3Call`, a Vec3 whose three-float constructor is
declared only. Bike.cpp (IntegrateSteerTorque), BikeAI.cpp, CollisionObject.cpp
(SegmentTouchesObject), ConstraintMethodCollisionModel.cpp (ApplyContactImpulse's
helpers), Vehicle.cpp (ApplyShockForces), soultree.cpp (AccumulateBounds) and
BoundingBoxTreeQuery.h's helpers construct through it where retail calls
`0x00404e60`. Until W5 S7 (2026-12-15) six of those units declared a view of
their own (BikeVec3Call, BikeAIVec3Call, CollisionVec3Call, ConstraintVec3Call,
VehVec3Call, SoultreeOolVec3), and four defined its body again. Each now
includes the header where its own declaration stood; objproof finds the
objects unchanged but for the removed copies and the renamed call targets.

### Vector3Call

`Vector3Call.h` declares `Vector3Call`, a Vector3 whose three-float
constructor is declared only. bikerace.cpp, D3DIMSoulTree.cpp and
LightEmitter.cpp construct through it where retail calls `0x00404e60`
instead of expanding the constructor: the call rounds each float argument to
binary32, where the expanded constructor can keep a product on the x87 stack
([BIKERACE.md](BIKERACE.md#writerelativepositions),
[D3DIMSOULTREE.md](D3DIMSOULTREE.md#drawcurrentlod),
[LIGHTEMITTER.md](LIGHTEMITTER.md#helpers)). Camera.cpp (LookAt) and wrecker.cpp (SprayContactParticles and
PushProbesOutOfBox) use it too, where they had CameraVec3Call and
WreckerVec3Call until W5 S7. `config/game_build.json` links
`??0Vector3Call@@QAE@MMM@Z` to Vec3Call's constructor, the same body. Each
unit includes the header just above its first use, so the declarations
before each function are what they were with a local copy: objproof finds
the three objects IDENTICAL.

### Retail and ABI evidence

The retail body comprises seven integer `mov` instructions and `ret 0xc`.
It receives the object in ECX, copies three stack argument words to offsets
zero, four and eight, and returns the original receiver in EAX. There is no
floating-point arithmetic or conversion. Seven NOPs separate its end at
`0x00404e79` from the next entry at `0x00404e80`.

Native layout checks confirm that both declarations occupy 12 bytes, with the same three field offsets. Actual production COFF function
auxiliary records independently report the complete 25-byte extent; every
provider has no body relocations. Caller relocation checks retain the expected
constructor imports/calls. The new shared object defines only its constructor
and has only the compiler's `__fltused` undefined marker, with no new game
dependency. These facts establish each narrow value-construction boundary,
without asserting equivalence of surrounding game classes.

### Validation

`tests/test_vector_constructors.py` pins the private retail image, checks the
complete decoded extent and padding, compiles the actual sources with VC6 SP3,
and verifies **375 strict comparisons**. It also preserves **30 complete
resolved partial-body fingerprints**, including candidate sizes and matching
positions; these partial functions are not claimed as retail matches.

The native fixture runs **20,640 cases** across both types. It checks the
entire backing storage and placement result for independent inputs, exact
overlap and shifted overlap. Inputs include deterministic arbitrary bit
patterns, signed zeros, infinities, normal/subnormal boundaries and NaN payloads.
Expected values are copied as words, with no floating-point arithmetic.

The shared CollisionVec3 production object executes directly. BoundingBoxTree.cpp
still depends on unfinished game functions, so the test extracts Vec3Call's
declaration and constructor definition into a temporary execution unit. The
callers (Bike.cpp, CollisionObject.cpp, soultree.cpp, Vehicle.cpp and
Camera.cpp) must call the shared constructor and define none of their own. Both the actual production objects and the extracted
execution object must independently match every retail byte and full extent
before execution. This does not substitute extracted test code in the game.

The private baseline comparison in
`work/game-build/vector-constructors-round18/` preserves all 376 pre-existing
comparisons: 348 strict and 28 partial. Before the game linked, the isolated
real build `build-3bhn75px` compiled **203/203 translation units** and changed
unresolved symbols from **500 to 493**, removing exactly these seven
constructors with none added. This slice establishes these value providers and
caller preservation, not startup or racing readiness.

```powershell
$env:PYTHONPATH = '.'
$env:VC6_ROOT = (Resolve-Path work/vc6sp3-disc).Path
$env:MCM2_EXE = (Resolve-Path work/game/mcm2.exe).Path
python tests/test_vector_constructors.py -v
```

## Collision transform providers

Two complete readable C++ bodies: `InvertRigidTransform` in
`src/krusty2/BoxTransform.cpp`, whose filename does not claim
original translation-unit identity (U4 renamed `CollisionTransforms.cpp` to
sort between BoundingBoxTreeBuild.cpp and Camera.cpp, whose code brackets
the inverse), and `MoveBox`, which U4 moved into
`src/krusty2/BoundingBoxTree.cpp`: retail places it between that
unit's TreeBoxOverlap `0x00428c20` and GrowBoxByTransformedBox `0x004290d0`,
inside the object whose two initializer sets (`0x00424690..` and
`0x00429400..`) share one `.CRT$XCU` run, entries 36 to 44 (strong
inference; [UNITS.md](UNITS.md#status)).

| Provider | Retail extent | Direct retail callers |
|---|---|---|
| `MoveBox` | `0x00428db0`, 789 bytes | `0x00426b92`, `0x004335cb`, `0x00435b9c`, `0x00435d68` |
| `InvertRigidTransform` | `0x0042e2b0`, 144 bytes | `0x004399be`, `0x00439a47` |

Both match the full compiler-reported extent under authentic VC6 SP3
`/O2 /GR /GX /MT /Z7`. MoveBox has thirteen resolved literal relocations
(zero at `0x00550484`, half at `0x005507f4`); the inverse has none.
CollisionObject imports MoveBox, and the query unit, which defines it, calls
it from LeafNodeQuery. CollisionObject's
former `CollisionInvertRigidCall` now imports `InvertRigidTransform(Matrix4*)`.
The calling convention, pointer layout and caller instructions are preserved.
These supply two previously missing linker names, with no new game dependency:
BoxTransform.cpp's object's only undefined symbol is the CRT
`__fltused` marker.

MoveBox expands a center/half-extents box to contain both its original and
transformed bounds. All matrix reads and bound calculations precede the final
output writes. It first adds the computed midpoint to the center, then writes
the grown half-extents. Thus identical center/half pointers retain the final
half-extents store; that existing behavior is preserved, not generalized into
an arbitrary overlap guarantee.

The inverse transposes the upper-left 3-by-3 block in place, computes all three
negative rotated translation components before storing any, and leaves the
fourth column untouched. It assumes a rigid transform; it is not a general
matrix inverse. The builder retains its own inline helper, InvertRigid, on Matrix4.
The promoted entry uses the already-shared Matrix4 layout through the identical
query-header inline; changing the pointer type introduces no body difference.

The inverse sits between ReadPointNode and Camera.cpp, without its own literal
source reference. Similarity to the builder inline is supporting context, not
proof of original TU ownership. MoveBox's name remains inferred; its
query-unit attribution rests on the code and initializer order above. Neither
promotion relies on a shared tiny-address alias.

The Math3D header naturally emits four private vector constants and four
initializer entries in BoxTransform.cpp's object. Their storage remains
local to the object; retail has no initializer set between BoundingBoxTreeBuild's
(`.CRT$XCU` 45 to 48) and Camera's (49 to 52), so this set is ours, and no
original TU identity is claimed.
The test verifies local storage and closure as well as function bytes.

`tests/test_collision_transform_providers.py` verifies the pinned private image,
all six direct calls, both provider extents, the affected strict caller targets,
and actual COFF imports. On native Windows it also links the inverse's object
and MoveBox, compiled from BoundingBoxTree.cpp's own text and checked
byte for byte against that unit's MoveBox, into a source-only executable and
checks 229 finite geometry/alias cases:
affine box unions against an independent eight-corner oracle, identical output
pointers, matrix translation overlapping the output center, rigid inverse
composition/double inversion, and preservation of the fourth column on a
non-rigid diagnostic input. No retail code is loaded by that executable.

```powershell
$env:VC6_ROOT = (Resolve-Path work/vc6sp3-disc).Path
$env:MCM2_EXE = (Resolve-Path work/game/mcm2.exe).Path
python -m unittest discover -s tests -p test_collision_transform_providers.py -v
python tools/run_physics_samples.py --compiler vc6 --vc6-root work/vc6sp3-disc --profile vc6_o2_mt --source src/krusty2/BoxTransform.cpp --source src/krusty2/CollisionObject.cpp --source src/krusty2/BoundingBoxTree.cpp --strict
```

These proofs supply collision helpers; they do not establish a linked game or
working racing behavior. Remaining near-miss query bodies stay in samples.

### Functions

#### MoveBox

TransformPointPtrInline, MoveBox's point transform, sums the x and z rows
z, y, x, which also gives retail's frame slots for `d` and `half`; the x row's
first two products are grouped. With the point passed through a local pointer,
that makes both rows load the point's component before the matrix element.
`grown` is assigned after the last rotation: VC6 hoists the x and y copies but
keeps the z copy after the last read of `hz.z`, whose slot it shares.
BoundingBoxTree.cpp tags MoveBox and the helper `//! codegen`.
