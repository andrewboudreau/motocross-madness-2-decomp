# BoundingBoxTreeBuild.cpp and GR_BitString

**BoundingBoxTreeBuild.cpp** (`0x0042ad30..0x0042e2a3`,
`src/krusty2/BoundingBoxTreeBuild.*`; [evidence and layouts](#box-tree-builder-evidence-and-layouts)
below). It moved from `samples/physics/bvh`; the old
sample copies were removed. Exact: 28 calibration cases. These are the six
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
`src/krusty2/BoundingBoxTreeQuery.cpp` (its name is ours); see
[PHYSICS_VALIDATION](PHYSICS_VALIDATION.md).

**GR_BitString** (`0x004238c0..0x00423f6d`, `src/krusty2/GR_BitString.cpp`;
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
helpers are not exact; see [the shifts](BITSTRING_SHIFTS.md). The complete
125-byte reader at `0x00423ef0` sits last in the same file and is strict exact
as inline assembly; see [reader and source LZW validation](BITSTRING_READ.md)
and [INLINE_ASM.md](INLINE_ASM.md).

## Box-tree builder evidence and layouts

- Its `__FILE__` string is at `0x005682bc` (confirmed). The xrefs
  `0x0042b75e..0x0042e257` are DebugMalloc and debug-delete calls with lines
  `0x24d..0x59e`.
- The partition and bounds helpers `0x0042ad30..0x0042b5eb` open the unit
  (strong inference): they push no `__FILE__`, and every direct call to them
  comes from this file's functions.
- After `0x0042e2a3` come the out-of-line rigid inverse `0x0042e2b0`
  ([COLLISION_TRANSFORMS.md](COLLISION_TRANSFORMS.md)) and then Camera.cpp
  `0x0042e340`; the code before the unit is BoundingBoxTreeQuery.cpp (above).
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
- TreeMatrix4 is row-major for row vectors (v' = v * M, translation in row 3),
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
out-of-line copy `0x0042e2b0` is CollisionTransforms.cpp's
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

### The vector constants

The four `$E` initializers `0x0042d250..0x0042d38b` (a jmp thunk and a body
each) build (0,0,0), (1,0,0), (0,1,0) and (0,0,1) in a stack temporary and copy
them into the 12-byte globals zero `0x00579680`, X `0x00579690`, Y
`0x005796a0` and Z `0x00579670`: the copy-initialised shape that opens about 73
other retail units ([PHYSICS_MATH.md](PHYSICS_MATH.md#the-vector-constants)).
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
The older sessions below were measured without `remap = 0;`.
Session 14: for the remap read, *(keep + c), corners[k][keep], != 0, a corner local (t, n, i
or first), a ternary and the negated test leave [offset + keep] or reshape the pass (57+ lines).
For the reload order, numCorners set just before the 0x348 allocation (from numTris, n or
numTaken) or numTris * 3 as the size reshape the function (300+); declaration order does not
matter.  Both spots look like register-allocation choices with no source lever found.
Session 15: walking the corners with a pointer local (`int* corner = corners; ...
keep[*corner]`) in the remap pass keeps [offset + keep] and reshapes the pass (1370/1623).
Session 22: `numCorners = numTris * 3` moved after the corners, remap or positions allocation or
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
