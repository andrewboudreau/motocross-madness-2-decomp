# Track

The literal `__FILE__` `D:\aardvark\VC\krusty2\Track.cpp` (`0x0057508c`) is
referenced by `0x00515e70`, `0x00515ed0`, `0x00516800`, `0x00516870`,
`0x00516980`, `0x00517340`, `0x00517930` and `0x005179f0`. No RTTI names a
class, so `Track` is a name inferred from the file only: the functions are
`__thiscall` members of a non-polymorphic object. The functions that never
read `this` are still called with ecx set, so they are members too.
Canonical source is `src/krusty2/Track.h` / `Track.cpp`; every name is
provisional. The source's `//!` tags link the entries under
[Functions](#functions).

The Track.cpp range runs from `0x00515dc0` to `0x00518716`. The tyre code
before it ends at `0x00515c90`. TrackOverlay's classes (InstrumentOverlay
and others) start at `0x00518720`, with their own `__FILE__` at `0x00575290`.

## Ownership evidence

| Evidence | Functions |
|---|---|
| `__FILE__` reference (confirmed) | `0x00515e70`, `0x00515ed0`, `0x00516800`, `0x00516870`, `0x00516980`, `0x00517340`, `0x00517930`, `0x005179f0` |
| String pool between the two `__FILE__`s (strong inference) | `0x00518640` (`"%2.2d:%2.2d"`), `0x00518690` (`"--:--.--"`, `"%2d:%05.2f"`) |
| Position only (provisional) | the tokenizer `0x00515dc0`/`0x00515df0`, `0x00516ca0`, `0x00516ef0`, `0x00517310`, `0x005179a0`, `0x00517da0`, `0x00517ea0`, `0x00518080`, `0x00518130`, `0x00518230` |

The tokenizer is called from gameui.cpp, Parameterblocks.cpp and others. It
sits directly before `0x00515e70`, which is the only reason to place it here.

## Data

The structure sizes come from the `DebugCalloc` sizes at the allocation
sites:
- **Node**, 0x18 bytes (line 108). It holds the flags (bit 0: read from the
  file; bit 2: visited by a walk), a length (+0x04), the first and last
  segment (+0x08, +0x0c) and its links (count +0x10, array +0x14).
- **Segment**, 0x30 bytes (line 141). It holds a point (+0x00..+0x08), the
  horizontal distance to the next point (+0x24), and the previous and next
  segment (+0x28, +0x2c). The strip test `0x00516ef0` reads +0x0c..+0x14 and
  +0x18..+0x20 as two more points, the left and right edges (inferred from
  how the test pairs them with the centre point).
- **Work-list entry**, 0x10 bytes: the flags (+0x00, bit 1: walked in
  reverse), the node (+0x04), and the previous (+0x08) and next (+0x0c)
  entries. MoveAlongPath steps back through `previous` when it walks against
  an entry's direction.
- **Candidate**, 0x10 bytes (line 889): a position PlaceNear found and the
  next candidate.

A track position (node, segment, t) is passed by value (12 bytes). The
loader `0x00515ed0` stores the start node at Track+0x00 and the length from
start to finish at Track+0x04. Its start and finish probes are BikeRace's
0x3c-byte gates.

## Status

The following 17 functions are exact under `vc6_o2_mt`, with every
relocation bound:

| VA | Bytes | Body |
|---|---:|---|
| `0x00515dc0` | 46 | tokenizer constructor |
| `0x00515df0` | 118 | tokenizer: next token |
| `0x00515e70` | 89 | frees a node array (the loader's failure path) |
| `0x00516800` | 108 | frees a node, its segments and its links |
| `0x00516870` | 262 | frees every node reachable from the start |
| `0x00516980` | 786 | the closest position on the track to a point (horizontal plane) |
| `0x00516ca0` | 586 | the closest position on one node to a point |
| `0x00516ef0` | 1042 | whether a point is inside the strip between a segment and the next |
| `0x00517310` | 39 | whether a segment belongs to a node |
| `0x00517930` | 99 | frees a work list |
| `0x005179a0` | 67 | whether b is at or after a on the same node |
| `0x00517da0` | 256 | distance along the track from a to b |
| `0x00517ea0` | 465 | moves a position a distance along a node path |
| `0x00518080` | 174 | the point at a position |
| `0x00518230` | 1033 | horizontal distance from a point to a segment's strip edge (mode 10, 11 or 17: either edge or the nearer) |
| `0x00518640` | 67 | formats whole seconds as `mm:ss` |
| `0x00518690` | 134 | formats a lap time, or `--:--.--` when unset |

Also exact: the loader `0x00515ed0`, the path search `0x005179f0` and the
segment direction `0x00518130`. Not exact: `PlaceNear` `0x00517340`. Each
has an entry under [Functions](#functions).

The closest-position search `0x00516980` (786 bytes) walks every node
reachable from the start node (the depth-first list of `0x00516870`) with
`0x00516ca0`'s segment loop; its third parameter is the optional distance
output (`float*`; RaceStatus.cpp passes 0). It is exact with the same
clamp-then-select form as `0x00516ca0` (it was 465 of 776 compared bytes
with the differences computed inside each clamping branch).

## Source shapes that mattered

The tagged functions' shapes are in their entries below.

- `0x00515df0`: `*p++ = 0; if (*p == 0) p = 0; else while (strchr(...)) p++;`
  gives retail's late `push edi`.
- `0x00516870`: a `while (list)` loop, not do-while.
- `0x00518080`: writing the clamp into the by-value `pos.t`, plus a local
  difference vector.
- `0x00517da0`: a `goto` to the shared path-search call when the segment
  walk runs out, and a second, separate call for different nodes.
- `0x00517ea0`: a by-value copy `TrackPos cur = pos` of the parameter.
  It keeps `cur.t` in memory and the node and segment in registers, while
  the distance travelled stays on the x87 stack. Separate node, segment and
  t locals put t on the x87 stack instead.
- Boolean values computed with `fcompp` come out in the inverted sense in
  retail: `(lhs <= rhs) == (p.z >= a->z)`, not `(lhs > rhs) != ...`.

## Functions

In retail order.

### LoadTrack

`0x00515ed0` (2342 bytes), exact. It reads a chunk stream (an id byte,
then the chunk's data, until the stream's end test, `0x00430ff0`, inline
here; Track.cpp's comment decodes ids 1-16). Track.cpp tags it
`//! retail-quirk`: the link chunk (14) checks its slot against the link
count and its node index against the node count inclusively (`slot >
linkCount`, `target > count`), so an index equal to the count passes, as
in retail. Its `ScaleVec3` helper is tagged `//! codegen`. The shapes:
- The cleanup call and `return 0` are written out at each failure.
  Retail's three cleanup blocks are those copies, cross-jumped by the
  register that holds the count; one shared `goto fail` gives a 0x64 frame
  without `this` in ebp.
- The link pass reuses `index` and `slot` (function-scope, address-taken)
  as its counters, which is why retail stores them to their frame slots
  each iteration. Block-scoped counters move the frame and registers off
  retail's.
- The probe extents are scaled through the `Vec3*` helper `ScaleVec3`, so
  one base register serves all three components. Per-field scaling moves
  the frame and registers off retail's.

### ClosestPointOnNode

`0x00516ca0` (586 bytes), exact; Track.cpp tags it `//! codegen`. The
segment parameter is clamped to [0, 1] first and the difference chosen
after the clamp (`t == 1`: the next point, `t == 0`: the segment start,
otherwise the interpolation). VC6 duplicates the selection into the
clamping branches and, as retail, recomputes `p - segment` in the `t == 0`
copies and reuses the projection's differences only in the interpolation;
with the differences computed inside each clamping branch it reused the
projection's values there instead (576/586).

### IsInsideStrip

`0x00516ef0` (1042 bytes), exact. It is a point-in-polygon parity test
over six edges of the strip between a segment and the next. Track.cpp tags
the function and its edge macro `TRACK_EDGE_CROSSES` `//! codegen`:
- Each edge is a file-local macro over the two edge points. Written as an
  inline function, its parameter copies make the factor order of the second
  product a symbol tie-break that cycles with dead locals and never gave
  all six edges (1032/1042 at best).
- The two centre points go through local pointers: retail computes
  `b.z - a.z` first in the second product of the third edge (edge B to the
  centre), which VC6 does only when the centre is a local pointer, the
  lever of MoveBox `0x00428db0`.

### PlaceNear

`0x00517340` (1509 bytes, to `0x00517925`; the block at `0x00517610` is
part of it: it jumps back to `0x00517559` and returns with `ret 0x28`), in
Track.cpp in retail order and tagged `//! nonmatching`. The candidate is
1533 bytes. The walk, the strip test, the candidate list and the
acceptance tests follow retail instruction for instruction, but VC6 here
gives the candidate list a frame slot and assigns the path loop's
registers differently. Its emulation case `track_place_near` runs 0
mismatches. Candidates are 0x10-byte records (Track.cpp line 889): a
TrackPos and a next pointer. The fifth parameter is a work list of nodes,
although RaceStatus.cpp's binding declares it `int`.

The path loop measures its second distance from the path node to `from`
(`0x00517737..0x0051776b` push start, then from), not back from the
candidate; the tests after it compare the two distances from start.

Forms tried: the candidate list gets a frame slot (0x24 bytes of locals
against retail's 0x20), and VC6 assigns the path loop's pointer, node and
segment to edi/esi/ebx with start.t in ebp, where retail uses ebx/esi/edi
and reloads start.t from the frame. A do-while walk, separate or shared
loop variables, an aggregate TrackPos, function-scope distances and an
inline accept helper do not change it. Retail's entry stores give the
slots: list (+0x18 above the saved registers, immediate 0), found (+0x1c,
from the ebp zero, so candidates = 0 shares the zero web) and this
(+0x20); candidates lives in ebp for the whole function with no home. Here
candidates gets ebp in the strip loop, a slot at +0x20 and is reloaded
around the path loop, where ebp holds start.t. Dropping the dead
`list = 0` removes its store (1525 bytes) but retail has it.
This is the linked body (BikeAI calls it on the race's Track). The
differential run (tools/emu_cases/track_place_near.py) found one behaviour
difference, now fixed: the path loop's second DistanceAlong took
(candidate, start), where retail passes (start, from). The candidate failed
44 of 600 runs before the fix and 0 of 600 after it. The remaining
differences are frame size, register choice, load scheduling and where the
out-of-memory FreeWorkList exit sits (inside the walk loop here, after it in
retail). A `goto failed` to a `failed: FreeWorkList(&list, 0); return 0;`
block after the final return compiles to the same code as the inline exit
(102); sending the candidate failure there too changes the out-of-memory
behaviour and scores 96.
2026-11-29 (far14): retail's 0x20 bytes of locals are best (+0x10), the
t/behind temporary (+0x14), list (+0x18), found (+0x1c), this (+0x20)
and a 12-byte TrackPos at +0x24..+0x2f of which only `.t` is ever
stored (the other fields stay in registers); `ahead` is homed in the
dead `p.x` argument slot. The first `if (!item) return 0` returns eax
without an `xor` in retail. A separate `TrackCandidate* c = candidates;
while (c)` walk scores 77 (from 102).

k-scan (s22): compiled behind 0..63 prepended typedefs, 0x00517340 has the
same code at every count, so its difference is not a declaration-count
effect (docs/compiler/OPERAND_ORDER.md section 2).

2026-12-08 (W7 check): a candidate is filled, then linked
(`candidate->next = candidates;` after its position's fields, before
`candidates = candidate;`). Retail reads `list`, `list->node` and `t`
(+0x190..+0x197) before it stores `next` (+0x19b), then stores the node,
segment and t and moves the candidate into ebp (+0x1a6). With `next`
written first VC6 stores it before those loads and moves the candidate
into ebp before the other three stores; written later, VC6 gives retail's
sequence apart from the candidate's home-slot store (`[esp + 0x20]`), and
still stores `next` first. After the node, after the segment or last
compile to the same code, so the bytes fix only that `next` is not
written first; last is the usual push. Strict 102 of 1533 either way;
census score 0.626 -> 0.630, and with frame slots and registers masked
119 instructions differ (was 123). The order check of
tools/variant_checks.py supports the move (the mutation sweep's SWAP21).
The home-slot store is now at +0x196 (was +0x199); the code after the
candidate's stores keeps its offsets.

2026-12-20 (census 0.630 -> 0.641, strict 102 of 1532): the walk is a
`while (list)` loop, not a do-while. Retail closes the walk with `jne` to
its top (+0x20b) and falls into the candidates loop's `test ebp, ebp`.
The do-while closed it with `je`/`jmp` (+0x215, +0x217), with the
out-of-memory exit after it. With `while (list)`, VC6 folds the entry
test (list is the checked `item`) and gives retail's close and fall-through
(inferred from the bytes; both loops read naturally). The out-of-memory
FreeWorkList exit still comes right after the walk here, before the
candidates loop's first `if` block. Retail places it after that block
(+0x262). Neither `if (item) {...} else {FreeWorkList; return 0;}` nor
the same arm order for the candidate allocation moves the exit (102,
1533 bytes, with or without the while walk; CROSS_JUMP.md's rule only names
the survivor, here the FreeWorkList copy in both builds). The emulation case
is unchanged (2 of 800 differ, both at retail-faulting inputs, as before).

### ShortestPath

`0x005179f0` (929 bytes), the path search, exact; Track.cpp tags it
`//! codegen`. Where the walk reaches b's node, retail loads `fromStart`
before `length` (`fld fromStart; fadd length`). That order needs an early
reference to `length`, and `float length = 0.0f;` at the top (a plausible
init whose value is never read) gives it: the early reference makes
`fromStart` the newer leaf, so the arrival sum loads it first. Inferred
from the operand order (no other local's init moves it), not seen directly
in the bytes; without it the function is 927/929 and no source order tried
changes it. One `TrackPos` local is reused for both `0x00517da0` calls (two
locals take two stack slots).

### SegmentDirection

`0x00518130` (250 bytes), the unit direction of a segment, exact.
Track.cpp tags it and its `TrackNormalized` helper `//! codegen`. The
difference is built through Vec3's constructor, whose by-value parameters
give the components fresh leaves ([OPERAND_ORDER](compiler/OPERAND_ORDER.md));
MakeVec3's copy through a local does not. That gives retail's scaling: x
scalar-first (`fld st(0); fmul x`), y and z component-first (`fld y; fmul
st(1)`), the scale kept on the x87 stack until a final `fstp st(0)`.
Per-component stores into a named local scale all three scalar-first. The
squared length must be `(y*y + x*x) + z*z`.

### DistanceToStripEdge

`0x00518230` (1033 bytes; called from BikeAI.cpp `0x00415326`/`0x0041535c`
with modes 10 and 11), exact. Track.cpp tags its four vector helpers
`//! codegen`. The edge differences come from Track.cpp's file-static
inline `operator-`, which returns its result through an inline
`MakeVec3(x, y, z)` (an aggregate temporary filled in place schedules the
copy into the direction before the last component is stored). The helpers
stay in Track.cpp: free Vec3 operators declared in Track.h shift VC6's
operand-order tie-break in TUs that include it (TrackGame slot 1
`0x00520ab0`, Scene::ReadLight `0x004eb570` and SelectGamePicProcs
`0x004f17a0` stop matching). The perpendicular is a Vec3 local whose
`.x`/`.z` are written before the `0x0047b800` call (a plain float is pushed
directly). The first edge's closest point is `d = d * t; a += d; a -= p`
component-wise in place; the second edge uses `d2 * t + a2` and
accumulates its squared distance in the `u` out-parameter local
(`u = dx * dx; u += dz * dz`), which is why it lives in memory.

## Field names

Track.h's fields are named from the uses its comments record (tier 3 names,
tier 1 offsets): the node's `flags`,
`pathLength`, `firstSegment`, `lastSegment`, `linkCount` and `links`; the
segment's `horizontalLength`, `previous` and `next`; the work-list entry's
`flags` and `node`; and Track's `startNode` and `lapLength`. The segment's
centre `point` (+0x00, read as the point by `0x00518130`) and its edge
points `edgeA` (+0x0c, mode 10 of `0x00518230`) and `edgeB` (+0x18, mode
11); which edge is left
is not settled. The renames changed no calibration bytes.

Track's points are the shared `Vec3` (krusty2/Vec3.h); the former
`TrackVec3` was a plain three-float struct. A D3DVECTOR-shaped replacement
compiles identically in every unit that includes Track.h, and the fold
proof (126 units) changed only mangled names, goto-label counters and one
debug `.file` chain index in BikeAI (Vec3.h is now first reached through
Track.h's include of `Vec3.h`). SegmentDirection's difference is built
with Vec3's constructor, which replaced a file-local `TrackVector`.

## Function names

Provisional names taken from the behaviour each function's comment records:
`FreeNodeArray` `0x00515e70`, `FreeNode` `0x00516800`, `FreeReachableNodes`
`0x00516870`, `NodeHasSegment` `0x00517310`, `IsAtOrAfter` `0x005179a0`,
`ClosestPointOnTrack` `0x00516980`, `ClosestPointOnNode` `0x00516ca0` and
`IsInsideStrip` `0x00516ef0`; the near miss `PlaceNear` `0x00517340`. The high-score
lister `0x0051ffe0` is `TrackRecordDlg::ListHighScoreTracks`, exact in TrackRecord.cpp.
The path and distance helpers are `FreeWorkList` `0x00517930`,
`ShortestPath` `0x005179f0`, `DistanceAlong` `0x00517da0`, `MoveAlongPath`
`0x00517ea0`, `PointAt` `0x00518080`, `SegmentDirection` `0x00518130` and
`DistanceToStripEdge` `0x00518230`. The file loader `0x00515ed0` is
`LoadTrack`.

## Reproduce

```bash
python tools/run_calibration.py --compiler vc6 --profile vc6_o2_mt \
  --vc6-root "$VC6_ROOT" --exe work/game/mcm2.exe --jobs 8
```

The Track cases are those of `config/calibration_cases.json` whose source is
`src/krusty2/Track.cpp`.
