# Quadtree.cpp

The collision broad phase (`src/krusty2/Quadtree.cpp`, with `Quadtree.h`,
`QuadTreeDeclarations.h` and `QuadTreeObject.h`): a quadtree over the world's
x/z rectangle that files each object under up to four cells and answers
rectangle queries. VisibilityQuadTree derives the scene's tree from it
([VISIBILITYQUADTREE.md](VISIBILITYQUADTREE.md)); EcoSystem's calls are in
[QUADTREE.md](#ecosystem-and-the-shared-spatial-tree), and the unit's
`__FILE__` string and extent in
[UNITS.md](UNITS.md#physics-unit-evidence). Every function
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
  ([ECOSYSTEM.md](ECOSYSTEM.md#vegetation-query-connections)).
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
([QUADTREE.md](#inserts-nonexact-instruction-difference)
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

2026-12-20: `tools/frame_search.py` (budget 6) again finds `x last used after
z` after a three-use calibration, the cz-before-cx form measured above;
`tools/decl_shift_scan.py` 620 at every k = 0..63. Stays R.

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

2026-12-20: `tools/decl_shift_scan.py` 182 at every k = 0..63;
`tools/shift_score.py` 0.544 (5 of 12 jumps kept). Stays.

### QuadTreeNode::AddObject

Exact. On an empty list `prev` is never set; retail still loads a stack slot
into its register on that path (`mov esi, [esp+0xc]` at `0x4dd165`), and VC6
gives the same load for the uninitialised local. The new block is cleared with
memset, which VC6 inlines as `xor ecx, ecx` and five stores through a copy of
the pointer; field stores give `mov [eax+N], 0` instead.

## EcoSystem and the shared spatial tree

EcoSystem now uses the existing QuadTree declarations at its tree call
boundaries. Four methods and the existing persistent tree pointer replace five
obsolete game imports; the nonadmitted aggregate also uses the existing
IsValidCode declaration. The surrounding provisional object views remain.

| Existing provider | Retail extent | Status |
| --- | --- | --- |
| ComputeCode | `0x4dc8c0`, 504 bytes | Strict |
| Insert | `0x4dcac0`, 627 bytes | Complete, **620 matching positions; nonexact** |
| NextObjectSorted | `0x4dd600`, 330 bytes | Strict |
| RestartQuery | `0x4dd750`, 22 bytes | Strict |
| IsValidCode, sample consumer only | `0x4ddd90`, 58 bytes | Strict |
| g_collisionQuadTree | pointer cell `0x68aba4` | Existing source storage and lifecycle |

### Receiver and argument evidence

The strict VisibilityQuadTree constructor at `0x52d340` writes the primary
`0x558dfc` table, writes the secondary GameObject table at `this+0x874`, then
stores its unchanged primary pointer to `0x68aba4` at `0x52d389`. Its destructor
clears that cell. Raw COL records and type names independently establish the
primary QuadTree base and secondary GameObject base. This global is distinct
from `g_pQuadTree` at `0x689b78`, the active traversal/allocation context.

Vegetation has a primary QuadTreeObject base. Its strict 58-byte constructor
sets the primary table and the shared query prefix: a WORD stamp at `+4`, a
WORD sort key at `+6`, and BYTE type ID at `+8`. Its complete element size is
`0x1c`. The retained regression compiles the canonical and provisional layouts
separately; it does not equate their entire classes or virtual interfaces.

PlaceStoredObjects (`0x4598d0`, 455 bytes) uses the same
`vegetation base + byte index` receiver for placement and Insert's object
argument. The ComputeCode return is passed unchanged with the two float height
arguments. Each tree receiver is loaded directly from `0x68aba4`. PrepareGeometry
(`0x45aad0`, 771 bytes) receives primary pointers from NextObjectSorted and checks
the object's type ID before reading Vegetation-specific fields. The explicit
return casts preserve that boundary; not every query result is Vegetation.

The global now has its actual `QuadTree*` type. Vegetation's provisional virtual
slot 1 signature is retained, with an explicit primary-pointer cast only at its
ComputeCode call. Insert similarly casts the evidenced primary object prefix.
No forwarding wrappers, alternative storage, linker aliases or new methods
implement these connections.

### Declaration dependency and complete objects

`QuadTreeDeclarations.h` owns the existing records and class declarations,
transferred verbatim. It needs only forward declarations of QuadTreeObject and
BlockAllocator. `Quadtree.h` retains its previous dependency order and includes
the narrow declaration header afterward. EcoSystem can therefore use the real
tree interface without importing a second, conflicting CollisionObject class
view. Its unrelated legacy classes and public signatures remain unchanged.

Same-path before/after compilation preserves four complete objects under
exactly six names: **368 nondebug sections and 1,631 relocations**, including
all function bytes, section flags, data, initializer records and local
destinations. No filename exceptions are used in that comparison. The retained
portable pins normalize only the four enumerated complete source filenames.
All canonical and sample partial bodies are included. There are **29 affected
import sites**: thirteen in canonical EcoSystem and sixteen in its aggregate.

The existing clipper and FilePrintf EcoSystem pins are updated only after their
old digests are reproduced from the published baseline and every current
section/destination is proved equal under these same six mappings. No byte
region, relocation kind, extent or partial score is ignored. Private evidence is
under `work/connections50/eco/`, including `objects.json` and
`prior-pins-proof.json`.

### Insert's nonexact instruction difference

The full `0x4dcac0..0x4dcd32` extent includes the cold Grow block after RET16.
Seven bytes differ across five instructions. At `0x4dcb20..0x4dcb28`, the source
and retail exchange private x/z spill homes. At `0x4dccc0..0x4dcccc`, three MOV
loads restore code/x/z in a different order. Both arrive with the same EAX,
EBX and EDX values and flags. These are the only users of the two local homes;
their addresses are not passed to a helper. Neither window has an interior
branch target or relocation. All other resolved bytes are identical.

The retained test preserves the full 627/620 result and exact seven mismatch
positions. This explanation does not make the provider strict. Transient stack
contents and register states differ; stack inspection, deliberate aliasing of
private callee locals, asynchronous contexts and stack faults are outside the
equivalence claim.

### Actual source execution and independent outcomes

The native executable links the complete production **Quadtree.cpp and
BlockAllocator.cpp objects**, not copied implementation fragments. Actual
Insert, Grow (50 bytes), AddObject (117), QuadTreeNode constructor (48), the
base node factory (94), and pool constructor/Alloc/AllocateBlock execute. The
regression compares every registered strict function in the affected sources,
including these helpers: **120 strict checks**. Insert remains separately
qualified as nonexact.

The reference's three direct calls are redirected to the same strict Grow and
AddObject helpers after checking each original E8 destination. Its one current-
tree storage operand is checked and redirected to the linked source cell.
The virtual factory boundary uses a validation-only nonvirtual wrapper with an
explicit qualified call to the actual base factory. This avoids using a virtual
member-pointer dispatch thunk as its own vtable target. The real derived
VisibilityQuadTree factory and full visibility traversal are not executed by
this fixture; their source callers and complete registered bodies are checked
separately.

Only debug allocation boundaries use a deterministic fixture heap. Node growth
returns either the same address or a moved copy and poisons the old node prefix.
The real pool code obtains and fills 104-byte blocks with 20-byte elements.
This exercises fresh blocks and their unused-element fast path, not every
free-list/spare-block/reset path or the game debug allocator's accounting.
Unexpected delete/free calls fail the fixture; no artificial cleanup is added.

The **13,347** scenarios comprise:

* 10,752 ordinary cases: twelve valid depths, all sixteen cell-flag masks,
  seven asymmetric coordinate-boundary pairs, both growth modes and one,
  two, five or nine repeated insertions of the same object.
* Nine exact invalid-code `0xf` cases, including invalid receiver/object/tree
  views that must remain untouched.
* Two successful allocation baselines and 224 failures/throws at every reached
  allocation boundary across both growth modes.
* Eight invalid/guarded object, receiver, root, child-array or pool accesses.
* Four initial object-count values including signed boundaries.
* 300 moderate finite Y pairs across all three x87 precision and four rounding
  modes, with independent per-node interval expectations.
* 2,048 deterministic **arbitrary raw float-bit pairs**, including nonfinite
  values when generated, under masked FP controls. These compare complete
  differential state and require normal completion; they do not use a portable
  numerical oracle or establish every FP input.

Independent ordinary-case oracles derive child paths from code bits, check
total object placements, require the live-node count to equal the traversed
tree, and verify each node's interval for the moderate matrix. They check
objectCount once per call, the cleared object stamp, and installation of the
current-tree pointer from a distinct initial sentinel. Repeated calls exercise
preexisting paths and item lists; they use the same Y pair within a case, not a
sequence of independently changing ranges or arbitrary preexisting intervals.

Failure oracles check the exact reached allocation event count, prior successful
node constructions, count/stamp/current-tree stores, exception kind and address.
Null factory, pool and realloc results retain retail's later faults. The guard
page covers selected object-stamp, root-range and child-array access boundaries;
not every field is independently page-guarded. No failure cleanup is invented.

Each run resets and compares the complete prepared tree/object/pool records,
all 64 KiB of allocation arena and allocation metadata, return completion,
exception, final FP flags/control and current-tree pointer. Allocation events
retain ordered arguments and selected count/root/stamp/pool fields; they are
not complete arena snapshots at every callback. These are finite raw-storage
tests, not full constructed game lifetimes or a native vegetation/query frame.
Only ordinary repeated-object sharing is exercised; arbitrary node/object
overlap is not claimed. FP exceptions are masked, and x87 stack/context or
unmasked exception resumption is not compared.

```powershell
$env:VC6_ROOT=(Resolve-Path work/vc6sp3-disc).Path
$env:MCM2_EXE=(Resolve-Path work/game/mcm2.exe).Path
$env:PYTHONPATH='.;tests'
python -m unittest test_ecosystem_connections -v
```

Before the game linked, the isolated real build `build-yq4yuhn6` compiled
258/258 translation units and removed exactly the five obsolete game names:
unresolved symbols fell from 235 to 230, with none added. The full composition
preserved all 256 prior game objects (10,675 nondebug sections and 45,728
relocations), allowing only these six declaration names and the separately
reviewed name-tag flag visibility/name change. No filename exclusions applied.
All 231 header hashes and 258 source hashes matched that report. Every prior
strict calibration and physics result remained, with no partial-score
decreases. This does not establish startup, integrated rendering or racing.
