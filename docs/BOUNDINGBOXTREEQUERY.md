# BoundingBoxTree.cpp

`src/krusty2/BoundingBoxTree.cpp` holds the run-time queries against the
bounding-box trees, extent `0x00424690..0x0042ad2f` (strong inference; [Unit](#unit)
gives the evidence). The functions sit in retail order. Five are near misses that moved
in from their sample, each tagged `//! nonmatching`: BoxCapsuleOverlap, BoxTriangleQuery,
SegmentTriangleQuery, TreeTreeQueryNodes and SegmentSegmentDistance
([Functions](#functions) has their status). The other 43 registered targets
(`src/krusty2/targets.json`) are strict exact.

The near misses call retail's out-of-line vector helpers through by-value views
(`Vec3Add`, `Vec3Sub`, `Vec3Scale`, `Vec3LengthRef`, ...), where the exact functions
use the pointer-form providers (`Vec3AddCall`, ...); `config/game_build.json`
`link_aliases` joins each view to its provider.

## Unit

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

## Behaviour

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

## Functions

In retail order. The source shapes below reproduce retail; the original text is
unknown (tier 3). BoxOverlap and, among the near misses, BoxTriangleQuery, the inline
SAT of TreeTreeQueryNodes and SegmentTriangleQuery get retail's mix of expanded and
out-of-line vector helpers from the natural operators and inline helpers (VC6's inline
budget). The out-of-line copies are the COMDATs `0x0042a450`, `0x0042a510`,
`0x0042a5e0` and `0x005087b0` and the Vec3 operators. The scores in the forms tried are
from `tools/run_physics_samples.py` (VC6 SP3, `vc6_o2_ml`).

### Helpers

The header's inline helpers and call views, which BoundingBoxTreeQuery.h tags
`//! codegen`:

- QueryDot and QuerySquareMagnitude: VC6 emits (y + x) + z for this grouping (tier 2:
  PointSegmentDistance `0x0042ac00` and SegmentBoxOverlap `0x004253b0` are exact only
  with it; the out-of-line DotProduct copy `0x0040ae30` sums in the same order, and so
  does Vec3Normalize `0x005087b0`, see Mechanics.cpp). The parentheses around `a.y * b.y`
  are for PointInTriangle `0x004278d0` ([VC6_OPERAND_ORDER.md](VC6_OPERAND_ORDER.md)
  section 3).
- QueryAbs is retail's compare with 0.0f (`0x00550484`) and negation, not fabs.
- InverseTransformPointInline modifies its by-value point in place: that is what makes
  VC6 copy it at the call site (BoxSphereOverlap `0x00425750`).
- Vec3Call is the call view of Vec3's out-of-line constructor, for the sites where
  retail calls it ([VECTOR_CONSTRUCTORS.md](VECTOR_CONSTRUCTORS.md) has the body and its
  ABI). `config/game_build.json` links other units' constructor views to the body this
  unit defines.
- SubtractCtorCall, AddCtorCall and ScaleCtorCall expand the operators while their
  constructor is called out of line: the nested expansion is the first one VC6 gives up
  when the budget runs low.

### SweptBoxOverlap

`0x00424730`, exact. The moved centre and the swept centre are block-scoped locals:
sibling blocks share one frame slot, which then ranks below the delta and extent vectors
as in retail. The centre is read through a pointer for the delta, and the swept centre
is added back component by component (operator+= or a direct read loads the swept
centre first). BoundingBoxTree.cpp tags it `//! codegen`.

### BoxOverlap

`0x00424ab0`, exact. The seven dot products of each axis test call retail's dot
(`0x0040ae30`) through Vec3DotCall: Math3D.h's DotProduct, left out of line there by
the inline budget, would link a COMDAT copy that sums in another order, with the same
bytes here ([GAME_BUILD.md](GAME_BUILD.md#x87-sum-order-sweep)). The inline cross products need
Math3D.h's parenthesised CrossProduct ([VC6_OPERAND_ORDER.md](VC6_OPERAND_ORDER.md)
section 3). BoundingBoxTree.cpp tags it `//! codegen`.

### BoxCapsuleOverlap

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

### LeafNodeQuery

`0x004269e0`, exact. Case 1 reaches the second end point as `ends[1]` through a
`const Vec3* ends = leaf->end` pointer, and the half extents are copied before the
centre.

### BoxTriangleQuery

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

### LeafPairQuery

`0x004275f0`, exact. Case 1 reaches the second end point as in
[LeafNodeQuery](#leafnodequery). Case 2's `segment[2]` is declared at function scope,
where retail gives it its own slots above case 1's locals (the former 12-byte frame
difference). BoundingBoxTree.cpp tags it `//! codegen`.

### SegmentTriangleQuery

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

### TreeTreeQueryNodes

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
([GAME_BUILD.md](GAME_BUILD.md#x87-sum-order-sweep)), where the flat sum came out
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
per-arm, early-return, function-level hit) do not give retail's merge
(`else if (LeafNodeQuery(...))` changes nothing; an early `return 0` for a failed
LeafNodeQuery merges every tail, 557/631). The out-of-line Vec3Call for a[0] (or a[0]
and a[1]) only moves the expansion to the next constructor (472/177, 469/161
bytes/differing; all three give 93/235), so one call stays missing in the s15 reference
diff; its 0x22/0x86 immediates are the jump table after the function's ret
(0x00428914), a false positive.

### GrowBoxByTransformedBox

`0x004290d0`, exact. Its inline transform, TransformPointGB, brackets the y and z terms
of the x and z rows. The loop writes a new local, `mid`, which VC6 homes in the dead
`center` argument slot
([PHYSICS_VALIDATION.md](PHYSICS_VALIDATION.md#wave-10-soultree-and-box-tree-query-slice));
the transformed centre's x is then only read by `d.x` and is not stored.
BoundingBoxTree.cpp tags both `//! codegen`.

### SphereTreeQuery

`0x00429570`, exact. The misses share one `return 0` tail with the inner node's box
test, the first child's nonzero result is returned as is, and the second child's call
is not in tail position: VC6 turns `return SphereTreeQuery(...)` into a loop
([PHYSICS_VALIDATION.md](PHYSICS_VALIDATION.md#wave-10-soultree-and-box-tree-query-slice)).
The point branch's own block lets its locals share the triangle branch's slots, and
`d`, dead once the plane distance is known, holds the scaled normal: retail gives both
one slot. BoundingBoxTree.cpp tags it `//! codegen`.

### CapsuleTreeQuery

`0x004298c0`, exact. Its tails are SphereTreeQuery's. `q` and `e` are declared with the
branch: the operator temporaries then take the two slots retail gives them instead of
q's and e's. The point is copied and transformed in place, and its distance goes to the
length helper by reference. `dist` is declared outside the block that holds its call's
temporary, which keeps the result's storage of the original single call expression.
BoundingBoxTree.cpp tags it `//! codegen`.

### SegmentTreeQuery

`0x00429e90`, exact. `hit = ScaleCtorCall(d, t); hit += p;` (retail adds into the
constructor's temporary), and the box recursion as the `else if` arm, so that both
failures share one `return 0` tail.

### MatrixMultiply

`0x0042a1a0`, exact. Both matrices are passed by value: retail pushes 2 x 64 bytes,
and the callers pop them with `add esp,0x84`.

### SegmentSegmentDistance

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
  differently at 24-bit precision. [GAME_BUILD.md](GAME_BUILD.md#x87-sum-order-sweep) has
  retail's addresses for both sums and the scores before and after.
