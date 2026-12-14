# Quadtree.cpp

The collision broad phase (`src/krusty2/Quadtree.cpp`, with `Quadtree.h`,
`QuadTreeDeclarations.h` and `QuadTreeObject.h`): a quadtree over the world's
x/z rectangle that files each object under up to four cells and answers
rectangle queries. VisibilityQuadTree derives the scene's tree from it
([VISIBILITYQUADTREE.md](VISIBILITYQUADTREE.md)); EcoSystem's calls are in
[ECO_QUADTREE_CONNECTIONS.md](ECO_QUADTREE_CONNECTIONS.md), and the unit's
`__FILE__` string and extent in
[ORIGINAL_UNITS.md](ORIGINAL_UNITS.md#physics-unit-evidence). Every function
matches retail except [QuadTree::Insert](#quadtreeinsert) and
[QuadTree::Remove](#quadtreeremove), which are tagged `//! nonmatching`.

## Class

QuadTree has no constructor of its own: its one vtable write is inlined in
VisibilityQuadTree's constructor, at `0x0052d35f`
([VISIBILITYQUADTREE.md](VISIBILITYQUADTREE.md#class)). A node is the 0x14
bytes the node factory allocates; Grow reallocates it to 0x24 bytes so that
its four child pointers follow it.

QuadTreeObject has RTTI (COL `0x0055b038`, vtable `0x005511c4`) and two
slots, `0x004dc610` (`or ax, 0xffff; ret`) and `0x00434ce0`
(`mov eax, 0xf; ret 4`). The declared return types and ComputeQuadTreeCode's
one stack argument follow those bodies, so a call through slot 1 (EventManager
passes the collision quadtree) leaves the stack balanced. Quadtree.cpp defines
ComputeSortKey; ComputeQuadTreeCode is the header's inline body, which
Vegetation overrides (`0x00456720`). QuadTreeObject is the base at +0 of
CollisionObject (whose constructor `0x00431e70` writes `0x005511c4` first) and
of SoultreeObject (`0x004fb2b0`).

## Fields

The names follow how the code uses the members; RTTI names only the three
classes ([NAMING.md](NAMING.md#name-evidence-from-source-comments)).

- `maxDepth` is the last index of the cell table Init fills
  (`cellSizes[d] = 0x4000 >> d`); ComputeCode clamps the level to it and
  IsValidCode compares the level with it. BeginQuery passes `leafCellSize`,
  the last cell size, as the root Gather's `minSize`.
- `quantScale` is 32768 over the larger extent and scales world positions to
  the 15-bit grid; `g_quadTreeInvScale` is its inverse.
- `queryStamp`: BeginQuery and RestartQuery step it. NextObject,
  NextObjectSorted and CollectItems skip an object whose stamp equals it and
  stamp the others, so a query returns each object once; Insert clears the
  object's stamp.
- `stateFlags` bit 0 is set while a query runs (BeginQuery to EndQuery); the
  destructor sets bit 1 so that the node destructors leave the item pool alone.
- `liveNodeCount` counts nodes (the node constructor and destructor);
  `objectCount` counts Insert and Remove calls, once per object, not per cell.
- `statsId`: Reset sets -1; VisibilityQuadTree's PrepareGeometry takes a debug
  overlay line into it for its "QuadTree" Memory and PrepareGeometry lines.
- `sortedStack` holds at most 500 objects: NextObjectSorted fills it from one
  node, sorts it by `sortKey` and pops it from the back.
- QuadTreeObject's `objectTypeId`: CollisionObject's constructor stores the
  TypeRegistry id of its class there (FindTypeId, `0x00521ea0`), and
  QueryCollisions (`0x00438e70`) compares a candidate's id with the cached
  CollisionObject (`0x568610`) and Vegetation (`0x568611`) ids
  ([VEGETATION_QUERY_CONNECTIONS.md](VEGETATION_QUERY_CONNECTIONS.md)).
- AppendItemsBackToFront and GatherNodesBackToFront are QuadTreeNode's slots 1
  and 2 (VisibilityQuadTreeNode's vtable keeps both). Their four unrolled
  child orders (0-1-2-3, 1-0-3-2, 2-3-0-1, 3-2-1-0) visit the child that holds
  the point last; the first hands each node's item list to CollectItems, the
  second links the nodes that hold items into a result list.

## Functions

### QuadTree::Init

Exact. The extents are assigned in a chain and kept in locals
(`float spanX = extentX = x1 - x0;`): retail stores z1 - z0 into extentZ with
`fst` and spills the same value for the compare (`0x4dc6c0`). Reading the
field back after a separate store does not give that (the target's note in
`src/krusty2/targets.json`).

### QuadTree::ExtendRootY

ExtendY on the root node; both are inline. Insert expands ExtendRootY at
`0x4dcb58` and ExtendY at `0x4dcc3f`; UpdateRange expands ExtendRootY at
`0x4dcdca`. Retail reloads the root pointer for the last store (`0x4dcba1` in
Insert, `0x4dce17` in UpdateRange); writing that store through `rootNode`
gives the reload.

### QuadTree::Insert

Not exact: 620/627, aligned 193/194 (re-measured 2026-12-07 with
tools/match_one.py, unchanged). Only the x/z spill slots differ: retail homes
z at frame 0x2c and x at 0x30, VC6 the reverse, and the three reloads at the
outer loop's latch come in another order
([ECO_QUADTREE_CONNECTIONS.md](ECO_QUADTREE_CONNECTIONS.md#inserts-nonexact-instruction-difference)
compares the instructions). Definition, declaration, use, type and name orders
do not move the slots.

These each moved it closer: the children-present branch first, `child = 0`
after Grow with one shared factory block, cell after x/z, `node = child`
before `parentIndex = index`, i before bit in the for-init, a `kids` local.

Flat at 620 (the same two slots): unsigned x/z, one declaration for both,
`cell` first, the ternary as the left addend, the `child`/`parentIndex`,
`i`/`bit` and `node`/`parent` declarations swapped, `level` declared outside
the for, the index sum reversed, and (2026-11-29) a folded known-value test
(`int ok = 1; if (!ok) return;`) at the top, before the loop, at the loop top
or before the descent. Worse: cz before cx (607) or z before x (609; both
together 614: they swap the shifts or the flag tests, never the homes),
`fresh` folded into `child` (619), `?: 2 : 0` in the index (461),
`if (i & 2) cx += cell` forms (43), `(i & 2) ? x + cell : x` (23), mask
before cx/cz (304). The target's note in `src/krusty2/targets.json` records
the other sweeps: struct and split x/z forms (621 and 623) and the frame-layout
model of the latch reloads.

tools/frame_search.py (2026-12-14) agrees: after a three-use calibration of
the disassembly's counts, its one minimal edit is x's last use after z's, the
cz-before-cx form above (607), which moves the scheduling and not the homes.
tools/register_web.py finds three point swaps (eax, ebx, edx at single sites),
no variable in another register.

### QuadTree::Remove

Not exact: 182/331, aligned 87/111 (re-measured 2026-12-07 with
tools/match_one.py, unchanged). `node = rootNode` after cx/cz and
`level = 0, parent = 0` in the inner for-init give retail's `this` in ebp,
code in ecx and its rotated outer loop (`parent = 0` as a statement or first
in the for-init scores 36-46). Left: VC6 keeps i in edi and cell in edx where
retail reads both from their slots, z lands in esi, and the slot order
differs. Retail homes i at 0x10, level 0x14, bit 0x18, cell 0x1c, this 0x20,
x 0x24, z 0x28 and index 0x2c and zeroes parent in edi early; the difference
is VC6's register-allocation weighting of the outer region.

A sweep of 48 forms (2026-11-29) moves neither i nor cell to its slot: i/bit
declared together, apart or at function scope, `bit <<= 1, i++` (177),
node/parent/index/level at function scope, `parent = 0` placements, a found
flag against `node = kids ? kids[index] : 0; if (!node) break;` (163) or
`goto next` (64), and a folded known-value test at four places. The target's
note in `src/krusty2/targets.json` has the earlier sweeps.

### QuadTreeNode::AddObject

Exact. On an empty list `prev` is never set; retail still loads a stack slot
into its register on that path (`mov esi, [esp+0xc]` at `0x4dd165`), and VC6
gives the same load for the uninitialised local. The new block is cleared with
memset, which VC6 inlines as `xor ecx, ecx` and five stores through a copy of
the pointer; field stores give `mov [eax+N], 0` instead.
