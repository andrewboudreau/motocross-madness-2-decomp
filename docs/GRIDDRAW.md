# Griddraw.cpp and Gridbase.cpp: the terrain height-field nodes

`src/krusty2/Griddraw.cpp` with `Griddraw.h`, and
`src/krusty2/Gridbase.cpp` with `Gridbase.h`. Griddraw.cpp holds every
function of the unit in retail order; four are near misses, tagged
`//! nonmatching`. The `//!` tags in Griddraw.cpp point at the entries under
[Data](#data) and [Functions](#functions).

Terrain's surface loader now writes the existing `g_gridSize` and `g_gridLevels`
definitions from Griddraw.cpp. The decoded stores target `0x0067a684` and
`0x0056c200`: the final surface width and its bit length. Griddraw initializes
the latter to 9 and computes the former as `1 << (g_gridLevels - 1)`.
The former terrain-only names described the same mutable integer storage;
no additional globals or initializers are introduced.

## Ownership

- Confirmed: `D:\aardvark\VC\krusty2\Gridbase.cpp` (`0x0056c150`) is used
  once, at `0x0047dc36`, by the line-136 allocation in `0x0047dc20`.
  `D:\aardvark\VC\krusty2\Griddraw.cpp` (`0x0056c288`) is used 19 times
  between `0x0047e773` and `0x004825b0`.
- Strong inference, Gridbase.cpp is `0x0047db60..0x0047dd9b`. `0x0047db60`
  owns the `.bss` just before the constructor's buffer pointer `0x006754a8`
  (`0x006652a4..0x006754a4`). `0x0047d780`, called only from Grid1.cpp code
  (`0x0047cd4e`), is Grid1.cpp's
  [BuildBlockTexture](GRID1.md#buildblocktexture).
- Strong inference, Griddraw.cpp is `0x0047dda0..0x0048389f`. The TU's
  `.CRT$XCU` entries are `0x00566224..0x00566238`: the four per-TU vector
  initializers (code at `0x004807c0`), then `0x0047dda0` and `0x0047ddd0`.
  Its `.bss` (`0x006754b0..0x0067b424`) holds both groups of globals. The
  code from `0x0047de90` to `0x004835c0` reads the copy of the shared row
  tables at `0x0056c174`/`0x0056c1b8`. `0x00483910` and later read the
  next copy (`0x0056c2ac`), and GUIManager.cpp's initializers start at
  `0x00484dd0`. Read that way, each Grid*.cpp TU's `.data` ends
  with its `__FILE__` string, so `0x0056c174..0x0056c2ab`
  belongs to Griddraw.cpp, including the levels word `0x0056c200` (9), the
  normal scale `0x0056c204` (1/12) and the 4 x 4 order tables
  `0x0056c208`/`0x0056c248`.
- Tier 1 RTTI: `GridNode` (COL `0x0055cb08`, vtable `0x00553ec0`, 2 slots)
  and `DrawableGridNode : GridNode` (COL `0x0055cad8`, vtable `0x00553e98`,
  9 slots). The vptr writes are at `0x0047e562` (constructor) and
  `0x0047ec7d` (destructor). Grid1.cpp's
  `DrawableGridNodeSharedTextures` derives from it. The GridNode destructor
  `0x004838a0` and slot 1 `0x00483d40` are in the next TU. Terrain's
  `heightField` is the root node, typed `GridNode*` (`0x0047edb0`,
  `DrawableGridNode::ReleaseVertexBuffers(1)`, runs before its delete).

## What the code does (names tier 3)

- Gridbase: `GridBaseBlock` (0xd50 bytes, made by Terrain's loader with
  `new(0xd50)`) holds 17 x 17 eight-byte samples and two more arrays. Each
  array is stored as (packed, unpacked) sizes and LZW-decoded
  (`0x004a03d0`) when packed is smaller. `0x0047db60` builds once the
  curve `(i + 1)^(1 + i*i/255^2) - 1` (`_CIpow`) and its inverse byte table.
- The vertex cache `g_gridVertexCache` (`0x00677910`, 0x2d74 bytes) turns
  (x, z) grid vertices of the current node into 32-byte vertices and
  indices. Each 8-byte slot holds a frame stamp and an index.
- `g_gridEdges` (`0x006754e0`, 289 x 32 bytes) records, for every vertex
  of the 17 x 17 grid, the two vertices it depends on at its subdivision
  level and their direction bits. `0x0047e340`, `0x0047e430` and
  `0x0047e4d0` build it on the first node construction.
- DrawableGridNode loads its header and draw data from the stream
  (`0x0047e600`), walks its quadrants and child nodes (`0x0047ef80`,
  `0x00480940`, `0x00481180`), re-tests vertices against the screen-space
  error (`0x00481cc0`, `0x00482a40`, `0x00482b40`, `0x00482f00`) and
  propagates pinned vertices to neighbours and parents (`0x00482c90`,
  `0x00482dd0`, `0x004835c0`). It also frustum-tests 4 x 4 blocks
  (`0x00481a20`), and frees its vertex buffers when the AgeManager evicts
  them (`0x0047ecc0`, `0x0047edb0`).

## Exact

Gridbase.cpp: `0x0047db60` and the `GridBaseBlock` constructor `0x0047dc20`.

Griddraw.cpp: the ten initializer stubs and bodies (`0x0047dda0..0x0047de10`
and `0x004807c0..0x004808fb`), `GridVertexCache::Reset` `0x0047de20`, the
edge builders `0x0047e340` and `0x0047e4d0`, and the DrawableGridNode
constructor, scalar deleting destructor and destructor (`0x0047e540`,
`0x0047e5e0`, `0x0047ec60`). Also exact: the eviction callback
`0x0047ecc0`, the buffer release `0x0047edb0` and the quadrant walks
`0x0047ef70`/`0x0047ef80`, `0x00480900`/`0x00480920`/`0x00480940` and
`0x00481170`/`0x00481180`. Then the triangle emitter `0x00480700`, the slot 2
stub `0x004806e0` and slot 3 `0x004806f0` (identical-code folded with
RenderTarget's slot 18), and `0x00481580`, `0x00481a20`, `0x00481cc0` and
`0x00481db0`. The rest are `0x004824c0`, `0x004826d0`, `0x00482a40`,
`0x00482ae0`, `0x00482c90`, `0x00482f00`, `0x00483040` and `0x00483100`.

Also exact: `0x004813e0` (415 bytes), the consistency pass
[CountEdgeDifferences](#drawablegridnodecountedgedifferences).

Also exact (8 more calibration cases): the buffer
rebuild `0x0047f840`, the index builders `0x0047fce0`, `0x0047fe70` and
`0x00480200`, the draw submissions `0x00480c90` and `0x00480fb0`, the
detail-band re-test `0x00482760` and the border hand-off `0x004835c0`.
Then the block distance `0x00481b30` and the direction-bit update
`0x00482dd0`.

## Data

### The vector constants

`kVec3Zero`, `kVec3XAxis`, `kVec3YAxis` and `kVec3ZAxis` are the constants
that open about 73 retail files ([LZW.md](LZW.md#evidence)). Here four dynamic
initializers (`0x004807c0..0x004808fb`, the first four of the unit's
`.CRT$XCU` entries, `0x00566224..0x00566230`) each build (0,0,0), (1,0,0),
(0,1,0) or (0,0,1) in a stack temporary and copy it into `0x006754c0`,
`0x006754d0`, `0x00677900` and `0x006754b0`. Nothing in Griddraw.cpp reads
them. The header that supplied them is not identified; the unit declares
them as Vec3s (Vec3.h), and copy-initialisation gives the temporary.

The row tables `g_gridRow16` and `g_gridRow17` precede the data of each
Grid*.cpp unit (Grid1.cpp `0x0056bfa8`, Gridbase.cpp `0x0056c0c4`,
Griddraw.cpp `0x0056c174`, GridNode.cpp `0x0056c2ac`), so each unit has them
as file statics, from a header that is not identified either. Gridbase.cpp
does not define its copy ([Not reconstructed](#not-reconstructed)).
`g_gridIndices` runs from `0x0067a68c` to the next known global, 0xd8c
bytes, so it holds at most 578 triangles. `g_gridVertexCache`'s constructor
is inlined in its dynamic initializer `0x0047dde0` (the stamp set to -1, then
Reset with no node); its destructor `0x0047de10` is empty.

## Header

Unsigned shorts: the draw data's error limits (`lowerErrorLimit` ..
`previousUpperErrorLimit`, stored as 0xffff), `GridNode::maxError` (compared
with `ja`) and the sample height.

Gridbase.h (tier 2; the names are tier 3): Griddraw's vertex cache
`0x0047de90` reads the halfword at +2 (`height`) and the signed bytes at
+4..+6 (`normal`) of sample i; `flipDiagonal` is +7 bit 0, which only
EmitLeafEdgeFan `0x0047fe70` reads (NAMING.md). Terrain's loader
(`0x00505e73`) allocates each `GridBaseBlock`, 0xd50 bytes, with
`new(size, "Terrain.cpp", 0x1ab)`, constructs it with `0x0047dc20(stream)`
and stores the pointer in Terrain+0xc14[]. `baseHeight` is at +0xd4c;
RetestChangedVertices `0x00482760` walks the bands that `firstVertexByError`
marks in `verticesByError`, and GetCellCorners `0x00483910` applies the
height formula.

## Functions

In retail order. Gridbase.cpp's BuildCurveTables comes first.

### BuildCurveTables

Casts the loop counter to `double` inline. A named `double` local makes VC6
align the frame (`and esp,-8`).

### GridVertexCache::GetVertex

GridVertexCache::GetVertex (0x0047de90, 1194 bytes; 1069 of 1187): control
flow, the x87 sequences and all stores match. VC6 keeps x in esi, z in ebp
and the slot index in edi; retail keeps x in ebp, z in edi and the index
in esi, and computes the packed (dx << 16) + dz word as
((gx * 0xffff + x) << 16) - gz + z. Index expression forms, a split
declaration and seven spellings of the packed word leave both unchanged. Also
unchanged or worse: `* 65536`/`* 0x10000` of the x difference, the shifts
distributed over x and the origin, unsigned short casts, and `|` instead of
`+` (the `|` form gives z retail's edi but not the x/index registers, 1084).
dx/dz locals shared by the u, ny and packed terms give 744; the operand
order of the index and origin sums, and ten more packed-word spellings
(`* 65536` distributed or not, `- gz + z`, `x + -gx`), leave 1069.

2026-12-20: shift-normalised 0.886 against the census 0.867, the largest
rise of any registry row (+0.019): retail's three extra key instructions
shift the tail. Retail builds the key as `((gx << 16) - gx + x) << 16`,
a multiply of gx by 0xffff that equals `(x - gx) << 16` modulo 2^32; no
spelling measured gives VC6 a 0xffff product, and none a person would
write. Stays.

### FindEdgeNeighbours

Writes each link as x0, z0, x1, dir0, z1, dir1. Other orders, or
`z0 = z1 = z`, change VC6's store schedule.

### BuildEdgeLevel

Retail loads the row offset before x (`mov edx, [ebp]; add edx, esi`), which
only a copy of x as the inner loop variable (`n`) reproduces.

### BuildEdgeTable

Keeps three counters and doubles them with `<<= 1`. With `*= 2` VC6 emits
`add`.

### DrawableGridNode::ReadNode

DrawableGridNode 0x0047e600 (node loader) is exact and lives in
src/krusty2/Griddraw.cpp. Its last difference was the operand order
of the extent.x/extent.y products (`fld cell; fmul min` against retail's
`fld min; fmul cell`, 1605 of 1617). Copying the two minimums into float
locals just before the products makes them the newer leaves (1617; one
local alone gives 1613 for x, 1609 for y). Forms that did not move it:
either operand order, the sum order of the centre terms, a `cell` local,
inline multiply helpers, a GridVec3 constructor for the centre, 432
centre/extent spellings, references or pointer aliases to either operand
(216 forms), 0..33 dead locals and 0..63 prepended typedefs.

The minimums go into float locals just before the products because, as the
newer leaves, they then load first (`fld min; fmul cell`), where the members
written in place load the cell size first
([OPERAND_ORDER.md](compiler/OPERAND_ORDER.md) section 1.2). The extent test
reads through GridExtentBelow's const reference, so the components are
reloaded after their stores (retail's `fstp extent.y` followed by a reload); a
direct test keeps extent.y on the x87 stack. A too small extent becomes
`Vec3(0.1f, 0.1f, 0.1f)`, a temporary that is then copied, as retail sets it
through a stack copy.

### DrawableGridNode::WalkVisibleQuadrants

Halves `size` in place, and the 8-cell branch sets it back to 16. Retail
jumps from that branch straight into the top-level rebuild, which the later
`size == 16` test reaches only that way. A separate `half` local gives a
different function (41 of 626 bytes).

### DrawableGridNode::RebuildBlockBuffers

DrawableGridNode 0x0047f210 (per-block buffer rebuild, 1576 bytes; 426 of
1586): the calls, reallocations, copies and the bookkeeping after the loops
match in shape. VC6 here gives x edi and the triangle-count copy esi
(retail: esi and edi), swaps the frame slots of z and indexTotal and of bx
and the two strength-reduced block offsets, loads minY before maxY for the
box centre, re-reads indexTotal for the index byte count and stores a dead
vertexStart * 32 (10 bytes longer). Tried: all 24 declaration orders of
x, z, indexTotal and bx (no effect), x and bx as one variable (VC6 merges
them; retail keeps both, so x steps inside the body), three
triangles/prevTriangles initialisations and the origin taken from x/z.
2026-11-28: the centreY store ahead of the two running-total updates is
worse (405 of 1585).

2026-12-20: shift-normalised 0.843 against the census 0.876 (29 of 38
jumps on target). The minY/maxY order and the dead `vertexStart * 32`
store are the items above; no new form. Stays.

### DrawableGridNode::RebuildWholeNodeBuffers

Starts each half with `n = 0; m = n;` so the fallback call pushes the
returned count, as retail does.

### DrawableGridNode::EmitDiagonalTriangles

It and [EmitEdgeTriangles](#drawablegridnodeemitedgetriangles) call each other
per subdivision level; the shapes both need are under EmitEdgeTriangles.

### DrawableGridNode::EmitLeafEdgeFan

Writes the second diagonal flag as `(1 - flipDiagonal) && ...`; retail
computes `1 - (byte & 1)`. Its `else` branch tests `dx == 1`, not `dz`.

### DrawableGridNode::EmitEdgeTriangles

Retail's neighbour test is one inline helper per child (`Blocked`), the leaf
case is the `else` of `if (children != 0)`, and `a = b = 0` stores b first.
Both emitters index through `k = n * 3`.

### DrawableGridNode::AppendCornerTriangle

Indexes the triangle list through a local `k = n * 3`. A `[n * 3 + j]` index
or a 6-byte triangle struct make VC6 scale by 6.

### DrawableGridNode::DrawVisibleBlock

Assigns all four range values in each arm and computes the counts from the
range records (`ranges[block].end - ranges[block - 1].end`), as
RequestBlockTextures does. Subtracting the start locals instead keeps retail's zero
in eax but gives VC6 a different register plan (395 of 438).

### DrawableGridNode::SubmitUnlitRange

Each colour branch has its own draw call (VC6 tail-merges them and places the
second one last, as retail does), and the texture coordinate loop writes
through `float* uv = &vertices[i].field_0x10`, which makes VC6 base its loop
pointer on `packed` (+0xc) as retail does.

### DrawableGridNode::SubmitLitRange

Tests `block >= 0` first for the slot 7/6 choice.

### DrawableGridNode::RequestBlockTextures

Steps a row counter and names the row offset, `int j = row * 16;`, so VC6
adds `i + j` first (`lea ecx, [edi + ebp]`) and the table entry last, as
retail does. The `j += 16` loop of WalkVisibleQuadrants and DrawVisibleBlock,
an inline `row * 16` or any order of the three index terms load the table
entry first; a `row << 4` local is worse.

### DrawableGridNode::CountEdgeDifferences

A consistency pass that compares the shared edge cells of neighbouring
children (height, curve index, vertex bit 7), counts mismatches nothing
reads, and recurses into `children[row]` once per column (sic) and then into
every child. Retail has both the unread count and the extra recursion; the
function is exact (415 bytes).

### DrawableGridNode::ComputeViewerDetail

DrawableGridNode 0x004815e0 (detail update, 1082 bytes; candidate 1083):
computes the squared near and far distances of the viewer to the node's
x and z range, the y delta, the distance (FastSqrt), and the two
16-bit detail words from (dyÂ² / nearest + nearest) * +0x174 * +0x74,
nearest being the closest of the three distances. Control flow, calls and clamps match
(the 65535 clamps are ternaries; `0xffff` immediates stay immediates
once they are). Retail keeps the two axis deltas on the x87 stack across
the three-way branch (fcom on the first, the second loaded before the
fnstsw, spilled ad hoc in the arms); VC6 here stores both and reloads
them, which shifts the frame slots, keeps `push edi` in the prologue
instead of after the early return and tail-merges the early return.
Tried: locals, block scopes, const/register, repeated expressions, an
inline helper with reference, pointer or by-value arguments, and an
accumulating form (which enregisters only the first delta).
The two 65535 clamps are written `upperError >= 65535.0f ? 0xffff : ...`, which
gives retail's branch polarity (64 of 1083; the `<` form 60). Also tried for the
deltas: no named deltas (expressions throughout), only one of them named,
the delta assigned inside the test (`(ax = ...) < 0`, comma forms), copies
of the bounds overwritten by the deltas (the form that made 0x00481b30
exact), and the far term written before the near term; none keeps both on
the x87 stack, and small probes never do either. Also inert or worse: the
second delta assigned in the else-if test (1067 bytes, strict 49), the
grid/data locals swapped or dropped, the far offset without a local, and
the early return as `coarse != 0`, a goto past it or with `distance`
declared first (the return still merges with the final epilogue).
`double` deltas (2026-11-28) are worse: all four 34, the x pair 26, ax/az
only 39 (frames 0x28/0x24/0x20 against 0x1c); the return count stays 4 vs 3.
Not taken (2026-12-07): `az` computed beside `ax` and `bx` with the
below-minimum arms storing the far distance first, which the mutation
sweep scored 0.630 -> 0.762 (61 -> 43 instructions differing with frame
slots and registers masked). Retail does neither: it computes `az` after
the x branch (`fld [ecx+0x68]; fsub [edx+0x168]` +0x9d) and, in the
below-minimum arm, spills bx and squares ax first (`fstp [esp+0x10]; fld
st(0); fmulp` +0x2b). The variant only lines up the stack-relative shapes:
its `fld st(0); fmulp` squares bx where retail's squares ax.

2026-12-20, by [SHRINK_WRAP.md](compiler/SHRINK_WRAP.md) and
[CROSS_JUMP.md](compiler/CROSS_JUMP.md): retail pushes edi only after the
coarse guard, which keeps its own epilogue (`fld [esp + 0x1c]; pop esi;
add esp, 0x1c; ret 4`, +0x1d2), the delayed-push shape that another
`return` prevents. Ours has a second return, the full error arm's
`return distance;`. That return as `goto done;` to a label on the final
return (a probe) gives retail's late `push edi` and the guard's epilogue:
245 -> 251 of 314 aligned, strict 64 -> 80, 1090 bytes. The full arm and
the simple path as one if/else around a single return (`appliedDrawDistance
!= 0 && near2 != 0.0f && far2 != 0.0f`) also delays the push (strict 115)
but merges the two 0xffff stores retail keeps apart (199 aligned); the
simple path copied into the three arms is not merged (1328 bytes);
`if (!coarse) { ... }` around the detail code changes nothing (64). Not
applied: the goto only fixes the prologue (the x87 deltas and the
grid/drawData registers stay), and no if/else-chain spelling without it
was found.

### DrawableGridNode::TestBlockFrustum

Re-reads the block range through the draw data for each field. A
range-pointer local turns the float copies into integer moves.

### DrawableGridNode::BlockDistance

Writes each axis delta back into the bound it was taken from inside the test
(`(minX = ex - minX) < 0.0f`). The assignment makes VC6 compare a copy
(`fld st(0) ; fcomp`), and overwriting minX keeps the single-use maxX stored:
with a separate delta local VC6 folds maxX into `minX + size`. The three axis
results are if/else-if/else assignments added after the tests, so VC6 copies
the FastSqrt tail into each y case.

### DrawableGridNode::CanDropVertex

Computes the limit `distance * factor * distance` into a local before the
counter increment, and tests `<= limit` to return 1.

### DrawableGridNode::WalkVisibilityQuadrants

In these notes `a7`, `a8` and `a9` are the former names of `depth`, `path` and
`coarse`.

DrawableGridNode 0x00481de0 (visibility walk, 1750 bytes; candidate
1712): tests the node's box (or the four quadrant boxes, recursively,
down to the child blocks) against the clipper and updates the child
mask; `a7` is the recursion level, `a8` the quadrant path and the
child blocks' masks are set to 0x3fffff (all visible), 0x1fffff (leaf)
or cleared with 0x00464e90. Structure and calls match; the frame is
the same size. VC6 here keeps `extent` in ebp and `screenMatrix` in ebx where
retail keeps `size` then `a9` in ebx and `screenMatrix` in ebp, and lays out the
subdivision block after the general tests rather than as the
fall-through of the `size <= 1` branch, so the body differs throughout.
Retail's order is: the size > 1 tests, the size <= 1 block falling into
the subdivision, then the visible/corners tests, the all-visible loops,
the size == 0 child case, a second `visible` test before the a7 switch
(`childMask |= 1`, `2 << a8`, `0x20 << a8`; cases 1 and 2 return through
the `a7 != 0` exit). Writing that switch after the if/else under its own
`if (visible)`, `if (visible && corners == 0) ... else if (visible)`, and
the size branches swapped (`size <= 1` first) do not move the subdivision
block ahead of the tests.
Not taken (2026-12-07): the mutation sweep's `if (!visible)` first with the
corners loop as a guarded do-while (census score 0.376 -> 0.516; the
do-while alone gives 287 of 500 aligned against 186). Retail places the
clearing loops last (+0x5d8, reached from +0xda and +0x358), as the
visible-first form does, and its corners loop has the `for` loop's shape:
one outer guard, no inner guard, a down-counted outer loop (+0x373 `jle`,
+0x3f2 `jl`, +0x40e `dec; jne`). The do-while adds an inner guard and an
up-counted outer `jl`; its gain is the aligner pairing other blocks.
An earlier pass (masked linked-style 0.675 -> 0.711, strict 143 -> 81/1750):
- logic fix: on the size == 16 path with data->b0 set retail loads ebx = 1
  (0x481e8a), stores it to count/childMask/changed and then pushes ebx as
  the `coarse` argument of every later UpdateLevelOfDetail and recursive
  call (0x481eec, 0x4821b5, 0x48225a, 0x482335) without reloading it, so
  the walk continues with coarse = 1 there; the source now says so.
- the corners test is `if (corners) { loops } else { subdivide }` (retail
  falls into the loops and jumps back to the subdivision, 0x482144), the
  depth switch sits under its own `if (visible)` after the if/else, and
  the parent walk is a do/while (no null test of `this`, 0x482448).
- ruled out here: center/extent through `const GridVec3&` vs indexed
  (0.710 vs 0.711), `size <= 1` first (0.563), visible/corners initialised
  at the declaration instead of the else block (0.631).
Linked-accuracy audit (masked 0.725 -> 0.719, 500/500 instructions):
- logic fix: the count test after the four recursive calls compared
  `depth + 1 == 8`; retail reloads esi from the halved `size` slot at
  0x4820fe (`mov esi,[esp+0x8c]` with three pushes outstanding) and tests
  `cmp esi,8` at 0x482370, so the condition is `size == 8 || size == 16`.
- retail shares one `count == 0 / childMask == 0` block (0x482370) between
  the all-visible path (reached only for size 16) and the subdivision path
  (size 8 or 16); the source writes it once after the corners if/else as
  `(corners == 0 && size == 8) || size == 16`. That is behaviourally the
  same: the child case reaches it with size 0. Two separate tests scored
  0.632; ordering `size == 16 ||` first 0.721 (larger body); a split or
  goto form 0.620-0.638.
Big-gap pass (73 of 1750 strict, candidate 1712, same frame 0x54): the
first divergence is at offset 4, register choice. Retail loads `size`
into ebx, screenMatrix into ebp and center into esi between the pushes
and compares `cmp ebx, 1`; VC6 here loads size (edx), extent (ebp),
center (esi) and screenMatrix (ebx) up front and keeps the constant 1
in ecx (`cmp edx, ecx`), then pushes TestBox's arguments from the
registers where retail reloads extent from the frame. Unchanged
(186 of 500 aligned): `count = 1` before `coarse = 1`, the 1s chained
through coarse (`count = coarse` ..., 69), `visible`/`corners` order
in the else block, oldMask declared last; `size >= 2` 101 strict by
position only (185 aligned), oldMask declared first 174 aligned.
Dropping `coarse = 1` (a probe, not retail's logic) does not free the
constant register either.
Conditional-jump count (2026-11-28): the candidate has 43 jcc against 42.
The extra one is the `corners == 0` test of the shared count block; retail
enters that block with no corners test: the subdivision path at `cmp esi, 8`
(0x00482370), the all-visible path at `cmp edx, 0x10` (0x0048237c) and the
child path not at all (`jmp 0x00482291`). Writing it as `size == 16` after the
depth switch and `size == 8 || size == 16` after the four recursive calls
gives 162 strict (1694 bytes) but 44 jcc (VC6 merges only part of the two
copies); `size == 8` alone there gives 169/43 but drops a test retail makes.
Reordering the condition: `(size == 8 && corners == 0) || size == 16` 80
(1743 bytes), `size == 16 || (size == 8 && corners == 0)` 78,
`size == 16 || (corners == 0 && size == 8)` 74, `!corners` 73; all keep 43 jcc.
Not kept.

2026-12-20: not a cross-jump difference. In retail the size == 16 arms
all end in jumps (`jmp 0x352`, the `!visible` arm `jmp 0x5d8`), so the
`size <= 1` block follows them and falls into the subdivision; in ours
the `b0` arm falls into the visible test, and the two `childMask = 0` arms
and the `size <= 1` block are placed after the corner loops. The size == 16
arms written `if (!visible) childMask = 0; else ...` (strict 87), `if
(!data->b0) childMask = 0; else ...` (89) and both (66) leave that layout
and the ebx/ebp roles (185 of 500 aligned against 186). Shift-normalised
0.296 (15 of 41 jumps on target). Backward branches, 9 in retail and 6
in ours: the five loop closings agree (corner loops `jl`/`jne`, clearing
loops `jl`/`jne`, the parent walk's `jne`); retail's four others are this
layout's jumps back (`je` +0x364 to the subdivision, `jne`/`je` +0x56f,
+0x59f, +0x5be to the visible switch), so no while/do-while/for change
explains them. Stays.

### DrawableGridNode::UpdateLevelOfDetail

Stores the ComputeViewerDetail result in a float local before passing it to
slot 3 (SelectTexture). Its last parameter is the flag ComputeViewerDetail
tests.

### DrawableGridNode::RetestChangedVertices

Scans the curve-sorted vertex list of GridBaseBlock (`firstVertexByError`,
+0x908: start positions per curve value; `verticesByError`, +0xb08: vertex
indices).

### DrawableGridNode::TestRectangleLevel

As in [BuildEdgeLevel](#buildedgelevel), retail loads the row offset before
x, which the row pointer and the inner loop's own copy of x reproduce.

### DrawableGridNode::SetVertexDirection

Sets one `notify` flag in the set and the clear path and tests it after the
if/else (`else if (flag && !changed) return;`). VC6 then threads the flag into
a single notify block and places the `!changed` return after it, as retail
does; gotos or two notify blocks place the return check inline.

### DrawableGridNode::RetestUnpinnedVertex

Declares `result` after the index and cell pointer. VC6 then keeps it in ebx
and spills it into the dead `z` slot, as retail does, and every path returns
it.

### DrawableGridNode::ForceBlockCentres

ForceBlockCentres and ReleaseBlockCentres walk the sixteen block centres with
one running index (`i += 4`, then `i += 4 * 17 - 16`). Retail's loop counters
are down-counters that the body never reads.

### DrawableGridNode::ReleaseBlockCentres

Walks the centres as ForceBlockCentres does. The edge's x and z go into
locals before the test call, as retail keeps them for the second call.

### DrawableGridNode::WalkBorderVertex

VC6 turns the final child call into a loop, as retail does. Each block that
looks up a child declares its own `child`: one function-scope pointer gave x
and z the other two callee-saved registers and reloaded `level`.

### DrawableGridNode::PropagateBorderChange

Computes the shift with a `shift += 4` loop over `level - 1`; VC6 reduces it
to retail's `lea ecx,[eax*4]`.

### GridNode::GetCellCorners

`0x00483910`, 1067 bytes, exact ([GridNode.cpp](#gridnodecpp)).
The child call is a tail call; retail's loop is VC6's tail-recursion
elimination of it. The clamped copies of x and z (`xx`, `zz`) are what retail
keeps in ebp/[esp+0x14] and in z's argument home. Reading `level` through a
`const unsigned char&` makes VC6 reuse the leaf-test byte (`and eax, 0xff ;
shl eax, 2`), and `mask`/`one` must be computed before the cell coordinates
`cx`/`cz`. The block's cells hold the height relative to the block's base
(+0xd4c) and a signed-byte normal scaled by 1/127 (`0x00553ec8`, the float
right after the GridNode vtable).

### GridNode::IntersectSegment

GridNode slot 1 `0x00483d40`, 4140 bytes. Near miss: strict 626 of 4140,
4090 bytes compiled, 1296 of 1387 instructions aligned (re-measured
2026-12-07 with `tools/match_one.py`). Retail rounds the four midpoint cell
indices with the inline-asm fistp helper, which also gives it its ebp frame.
The first difference is register allocation: retail keeps nx/ny in ebx/edi
across the crossing loops and loads p1 into edx in each region; here p1 gets
edi. Only removing p1's loop compares, or adding two dummy reads of nx and ny
per loop pass, moves it (probes, not source). The linked census (2026-12-07)
counts it structural: at each axis's first-crossing test ours compares with
`fcom [edi]` (+0x109, +0x2d2) where retail reloads p1 and compares a copy
(`mov edx, [ebp + 0xc]; fld st(0); fcomp [edx]`, +0x105, +0x2ca), and
retail's next test starts with that reload, which its compare path jumps
over (+0x113, +0x2d9): 22 jmps against 21. The leaf cell's height bounds go
through GridMin and GridMax, ternaries as retail compares them.

Round of 2026-12-01: strict 165 -> 626/4140, aligned 1218 -> 1296/1387
(registers and displacements normalised: 1336/1387). Emu
`gridnode_intersect_segment` 0 of 800 at 0x27f/0x7f. Each form was read off
the bytes; the ablation column is the normalised alignment without it:

| Form | Retail evidence | Without it |
|---|---|---|
| `while ((x += step) <= p1->x)` crossing loops | `fadd step ; fld st(0) ; fcomp [p1]` (a `for` gives `fcom`) | 1313 |
| member-by-member copies of `*p0`, `*p1` (as the merge copies) | three loads, then three stores (0x483e0e, 0x48442a) | 1323 |
| `children[index]` at each use, FindLeaf's idiom | `lea edx, [slot]` kept, `mov ecx, [edx]` reloads the child for the call (0x4845e0) | 1329 |
| `cross[k] - Vec3(ix * cellSize, iy * cellSize, 0.0f)` | per call a copy of each offset: `fld st(0)` for x, a stack copy for y (0x48453f, 0x484588) | 1310 |

The first difference is still allocation. Retail gives ebx/edi to nx/ny over
the crossing loops and loads p1 into edx per region; here p1 gets edi and
nx/ny are written through to their homes. Probes (not source): replacing all
eight of p1's compares in the crossing code by a float local flips it to
retail's prologue, and so do two dummy reads of both nx and ny per loop pass;
one read, either axis alone, or removing p1's found-block and end-copy uses
does not. Flat (identical code): nx/ny declaration place, `nx + ny` order,
`xCross[nx++]`/`nx = nx + 1`/`for (...; nx++)`, a `const Vec3* end = p1`
(or reference) per axis, `register`, `/Oa /Ow /Ob2 /Oi- /Ox`, the merge as
`if (i < nx && j < ny) ... else if (i < nx)`. Also tried and not kept:
reusing the merge's `i`/`j` as the rounding targets (retail's children loop
rounds into the merge's i/j homes, but the reuse moves the whole frame:
270/1290), the merge's `i`/`j`/`k` in a block with per-loop `k` (657/1297,
but drops retail's hoisted `k = 0`), a `GridChildPoint(p, ox, oy)` helper (no
offset copies), `ox`/`oy` locals with the temporary (no copies), asymmetric
`k < count - 1` spellings, `(int)`/`<< 2`/`unsigned` forms of the
`gridX << (level * 4)` output.

Earlier notes on the function, from before its body moved into
GridNode.cpp:

```text
0x00483d40 (GridNode slot 1, 4140 bytes): linked masked 0.920, strict 0.520
(1369/1387 insns; was 0.832/0.449 without the frame pragma, 0.602 before). Readable reconstruction of the decoded control flow
(grid-line crossings, merge, child recursion, leaf triangles).
Retail has an ebp frame (`sub esp, 0x43c`) and rounds the cell indices with four
bare `fistp dword ptr [eax]` (0x4844aa, 0x4844be, 0x484670, 0x484687; the
`fstp [ebp+8] ; fld [ebp+8] ; mov eax, [ebp+0xc] ; fistp [eax]` pattern of an
inlined `__asm { fld f ; mov eax, out ; fistp [eax] }` helper) while `__ftol` is
still called for the other casts (0x483dd2, 0x483f96, 0x484d40, 0x484d57), so
/QIfist is excluded. The source rounds them with the reconstructed helper
(src/krusty2/FloatToIntFistp.h, docs/compiler/INLINE_ASM.md#inline-asm-float-to-int-helper; it replaced
GridRoundToInt and X87FloatToInt): strict 165/4140, aligned 1218/1387.
Retail has no range test on the rounded cell indices (only the child loop's
`== 16 -> 15` clamp, 0x4844c3/0x4844d3).
Differential emulation against retail (unicorn: random 1- to 3-level grid trees, lattice,
tie and axis-aligned segments, every x87 rounding and precision mode) finds no behaviour
difference in 6000 cases; see docs/BUILDING.md#building-the-game-from-c (bodies checked by emulation).

Logic fixes from the retail branches:
- merge dedupe: after taking an x crossing, retail drops the next y crossing when
  x OR y is equal (0x4842a5/0x484305 jump on the x compare alone); it was `&&`.
  The tail arms keep `&& k != 0`.
- leaf distance tests are `A <= B` (`test ah, 1 ; je found`), not `!(B < A)`, and
  the height max is a `>` ternary (`GridMax`): both differ only for NaN inputs.
Shape levers that moved the masked score: the crossing loops split by the sign of
dx/dy with `step` set by an if/else, member-wise stores with `nx = 1` placed between
them, i/j/k at function scope, the y midpoint computed before the x rounding,
`goto found` with the label after the loop's `return 0`, `v0 = Vector3(...)`
temporaries, nested GridMin/GridMax (retail evaluates Min(h01, h11) first).
Ruled out: `twoCells` spelled cellSize + cellSize / * 2 / 2.0f (identical); a
GridCopy(dst, src) pointer helper (one strength-reduced pointer instead of the
per-member ones retail has); a struct-copy loop (becomes rep movsd); an inline
rounding helper (VC6 inlines the long X87FloatToInt body at some sites).
Frame: the helper's asm block gives the EBP frame (it replaced a
`#pragma optimize("y", off)` region, docs/BUILDING.md#frame-pointer-units). With it the leaf cell is an index into block->cells (retail
addresses `[cells + idx*8 + disp]` per corner; a cell pointer became `lea` + offsets)
and out->y is stored before out->z, as retail does (0x484fa4..0x485029).
Remaining: retail keeps p1 in its argument slot (`mov edx, [ebp+0xc] ; fld st(0) ;
fcomp [edx]`) and nx/ny in ebx/edi.
```

Compiled behind 0..63 prepended typedefs, `0x00483d40` has the same code at
every count, so its difference is not a declaration-count effect
([OPERAND_ORDER.md](compiler/OPERAND_ORDER.md) section 2).

2026-12-20: shift-normalised 0.595 against the census 0.691 (62 of 134
jumps on target), so the gap is not a shift: retail's p1 reload before each
axis's first-crossing compare changes every later block. No new form;
stays.

### GridNode::FindLeaf

`0x00484d70`, 90 bytes, exact. Written, like GetCellCorners, as a tail call
into the child through an index local, with the child slot read twice (test,
then call): `if (!children[index]) return 0; return
children[index]->FindLeaf(x, z);`. VC6 eliminates the tail call into retail's
loop with the index in eax and gridX/gridZ compared through ecx/edx. A child
local makes VC6 reload `children` and build another loop (20/93), and about
110 explicit loop walks of the old sample swapped the registers (81/90).

## Near misses

These four sit in [Griddraw.cpp](../src/krusty2/Griddraw.cpp) in retail
order, each tagged `//! nonmatching`; their entries under
[Functions](#functions) hold the forms tried.

| Function | Bytes | What differs |
|---|---:|---|
| [`GridVertexCache::GetVertex`](#gridvertexcachegetvertex) `0x0047de90` | 1069/1194 (1187 compiled) | x/z/index register assignment; the packed-word expression |
| [`RebuildBlockBuffers`](#drawablegridnoderebuildblockbuffers) `0x0047f210` | 426/1576 (1586 compiled) | x/count-copy registers, frame slots, minY/maxY load order |
| [`ComputeViewerDetail`](#drawablegridnodecomputeviewerdetail) `0x004815e0` | 64/1082 (1083 compiled) | the two axis deltas stay on the x87 stack across the branch in retail; VC6 stores them, which shifts the frame and keeps `push edi` in the prologue |
| [`WalkVisibilityQuadrants`](#drawablegridnodewalkvisibilityquadrants) `0x00481de0` | 73/1750 (1712 compiled) | `extent`/`screenMatrix` in ebp/ebx where retail keeps `size` in ebx and `screenMatrix` in ebp; the subdivision block's placement |

All four agree with retail under `tools/emu_diff.py`
(`grid_vertex_cache_get_vertex`, `grid_rebuild_block_buffers`,
`grid_viewer_detail`, `grid_walk_visibility`). Compiled behind 0..63
prepended typedefs, all four have the same code at every count, so their
differences are not a declaration-count effect
([OPERAND_ORDER.md](compiler/OPERAND_ORDER.md) section 2).

## Not reconstructed

Gridbase.cpp's copy of the row tables ([Data](#data)). Every Griddraw.cpp
function start is exact or a documented near miss.

## Remaining uncertainty

All type, member and function names are provisional. `GridTerrain`,
`GridAgeManager` is a boundary view of a class reconstructed elsewhere, or
not yet reconstructed. The renderer at Terrain+0x18 is the terrain's
`RenderTarget`, called through its own declaration. The game object at `0x0056e26c` is read through `TrackGame`
(`Game::bladeRenderer` +0x2d0, `PCGame::minFilter`/`mipFilter`
+0x550/+0x554). The frustum test is the
real `VisibilityClipper::TestBox` (`0x0052f570`), the node texture
(GridNodeExtra+0x08) the real `ManagedTexture` and the vertex lighting
object (Terrain+0xc40) the real `LightManager`. Of the boundary views,
only the called slots and touched fields are known. GridTerrain+0x2c is the
canonical `GroundFogableObject` base, whose `FogVertices` (`0x00484f10`) fogs unlit vertices. The fifth argument of
`0x00482dd0` is the originating cell (`0x00483200` compares it with cell
addresses), not a flag. The header that supplied the shared row tables and
the vector constants is not identified ([Data](#data)).

## Reproduce

```bash
python tools/compile.py --compiler vc6 --vc6-root "$VC6_ROOT" \
  src/krusty2/Griddraw.cpp -o work/griddraw.obj
python tools/match.py --exe "$MCM2_EXE" --target-va 0x0047ef80 \
  --target-size 643 --obj work/griddraw.obj \
  --symbol '?WalkVisibleQuadrants@DrawableGridNode@@QAEHHHHH@Z' \
  --bindings src/krusty2/Griddraw.bindings.json --json
```

Not function starts (branch targets inside the functions above):
`0x0047f190`, `0x0047f470`, `0x00480020`, `0x00480074`, `0x00481330`,
`0x004831a0` and `0x00483510`.

`0x004815e0` computes, for the viewer at Terrain+0x60, the squared nearest
and farthest distances to the node's x/z range (+0x164..+0x170 of the draw
data) and the y delta to +0x18/+0x1c, returns `FastSqrt(dy² + near²)` and,
unless `coarse`, writes the detail words +0x122/+0x124 (the old values go
to +0x126/+0x128; +0x124 is 0 while Terrain+0x6c is clear and 0xffff when
either range distance is 0). `0x00481de0` tests the node box against the
clipper (`0x0052f570`, the camera from the renderer's +0x08, counting the
tests in `0x0068a084`), recurses into the four quadrants until single
child blocks, sets their masks (0x3fffff fully visible, 0x1fffff a leaf,
cleared through the empty `0x00464e90`) and marks the ancestors dirty
when the mask changed.

## GridNode.cpp

`src/krusty2/GridNode.cpp`, `0x004838a0..0x00484dd0`, the code after
Griddraw.cpp and before GUIManager.cpp's initializers. There is no
`__FILE__` literal, so the file name is ours (tier 3); RTTI `GridNode` is in
[Ownership](#ownership) and the class is declared in Griddraw.h. Its `.data`
is the third copy of the row tables (`0x0056c2ac`/`0x0056c2f0`, read by
`0x00483910` and `0x00484d70`) and the constant 1/127 at `0x00553ec8` right
after the GridNode vtable. Exact: the GridNode destructor `0x004838a0`
(slot 0's deleting wrapper is `0x004838f0`), the cell sampler
[GetCellCorners](#gridnodegetcellcorners) `0x00483910` and the leaf lookup
[FindLeaf](#gridnodefindleaf) `0x00484d70`. The near miss
[IntersectSegment](#gridnodeintersectsegment), slot 1 `0x00483d40`, sits in
GridNode.cpp in retail order, tagged `//! nonmatching`.

What the two large functions do (names tier 3; `0x00483910` is
`GetCellCorners` in Griddraw.h): `0x00483910(x, z, heights,
normals, bytes)` descends to the leaf holding sample (x, z), clamping out of
range indices to the border child, and writes the four corner heights
`((h - base) * field_0x10 + base) * field_0x14`, normals (signed bytes / 127,
x and z also scaled by field_0x10) and sample bytes of that cell in the order
(x,z), (x+1,z), (x,z+1), (x+1,z+1); without a leaf it writes 0, (0,1,0), 0
and returns 0. Slot 1 `(p0, p1, out, outNode, outX, outZ)` intersects the
segment with the height field: it collects the crossings with the x and y
grid lines of the node (cell size `1 << shift`), merges them along the
segment, and per cell either recurses into the child whose height range
(+0x18..+0x1c) the segment reaches or, in a leaf, intersects the two cell
triangles (diagonal chosen by the parity of ix ^ iy) through
`0x004a1300`; a hit inside the segment's box is written in parent units
(`gridX << (level * 4)` added) and returns 1.

## Field names

`GridTerrain` takes `appliedDrawDistance` (+0x6c) and `canSinglePassDual`
(+0xcac, printed as "CanSinglePassDual" by Terrain slot 14) from
`src/krusty2/Terrain.h`; the statistics counters (+0x90, +0x98,
+0xa4, +0xb0), the child-table stream offset (+0xc38), the close-up state
flag (+0xcb4) and `GridNode::childOffsets` (+0x30) are named from the code
that writes them (tier 3).

## Function names

Names given from each function's behaviour (string literals, D3D/DirectDraw
method slots and arguments, callers); the address-derived names they
replace are in Git history. Tier 3 unless the entry says otherwise.

- `0x0047ca00` `EvictNodeTexture`
- `0x0047ca40` `EvictBlockTexture`
- `0x0047e340` `FindEdgeNeighbours`
- `0x0047e430` `BuildEdgeLevel`
- `0x0047ecc0` `EvictNodeBuffers`
- `0x0047edb0` `ReleaseVertexBuffers`
- `0x0047f840` `RebuildWholeNodeBuffers`
- `0x0047fce0` `EmitDiagonalTriangles`
- `0x0047fe70` `EmitLeafEdgeFan`
- `0x00480200` `EmitEdgeTriangles`
- `0x00480700` `AppendCornerTriangle`
- `0x00480c90` `SubmitUnlitRange`
- `0x00480fb0` `SubmitLitRange`
- `0x004813e0` `CountEdgeDifferences`
- `0x00481a20` `TestBlockFrustum`
- `0x00481b30` `BlockDistance`
- `0x00481cc0` `CanDropVertex`
- `0x00481db0` `TestVisibility`
- `0x004824c0` `UpdateLevelOfDetail`
- `0x00482760` `RetestChangedVertices`
- `0x00482a40` `TestVertex`
- `0x00482ae0` `TestNodeVertices`
- `0x00482b40` `TestRectangleLevel`
- `0x00482c90` `PropagateVertexChange`
- `0x00482dd0` `SetVertexDirection`
- `0x00482f00` `RetestUnpinnedVertex`
- `0x00483040` `ForceBlockCentres`
- `0x00483100` `ReleaseBlockCentres`
- `0x004835c0` `PropagateBorderChange`
- `0x0047db60` `BuildCurveTables` (Gridbase.cpp)
- `0x0047d470` `DrawableGridNodeSharedTextures::BuildNodeTexture` (Grid1.h)
- `0x0047d780` `DrawableGridNodeSharedTextures::BuildBlockTexture` (Grid1.h)
- `0x00484d70` `GridNode::FindLeaf` (GridNode.cpp)
- `0x0047e600` `ReadNode`, `0x0047ef80` `WalkVisibleQuadrants`, `0x00480940`
  `DrawVisibleQuadrants` and `0x004826d0` `PropagateFullMask` (near-miss sample)
