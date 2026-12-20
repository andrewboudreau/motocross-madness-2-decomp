# TextureMapManager

RTTI: `TextureMapManager : GameObject` (vtable `0x0055848c`, 0x7c bytes).
Its code cites `D:\aardvark\VC\krusty2\TextureMapManager.cpp` through
`__FILE__` (`0x00574f00`). Canonical source:
`src/krusty2/TextureMapManager.h` / `TextureMapManager.cpp`. Names are
provisional.

Layout (from the constructor and the methods below):
- +0x2c: an intrusive list of every registered TextureMap, linked through
  TextureMap+0x08 (next) and +0x0c (previous), with head, tail, cursor and
  count. Its methods are out of line (`0x00510a50`–`0x00510b70`); the class
  has no RTTI and its name is unknown;
- +0x3c / +0x40: the ManagedTextureGroup selected by the debug keys and its index;
- +0x44: `ContainerList<ManagedTextureGroup*>` (ContainerList.h), initialised
  to 4 entries growing by 4;
- +0x58: debug key mode; +0x5c / +0x60 two grow-only scratch buffers with
  sizes at +0x64 / +0x68 (used by PCTextureMap slot 5);
- +0x70: a BlockAllocator.cpp pool (`0x00423f70`, 0x30-byte blocks × 0x1800);
- +0x74: frame count (slot 10).

The constructor also clears the shared texture surfaces (`0x0068a36c`,
`0x0068a394`, 10 each) that PCTextureMap slot 4 reuses; the destructor
releases them.

## Status

Exact (25 calibration cases, every function in the file's range):
- the list: constructor, destructor (unlinks every texture), First, Last,
  Next, Previous, Append, Remove and AppendList;
- the constructor `0x00510bd0`, scalar deleting destructor `0x00510cd0` and
  destructor `0x00510cf0`;
- slots 10 (counts frames), 12, 13 (skipped on AGP displays) and 15 (with
  the "TestKey" debug bit), which forward to every ManagedTextureGroup before the
  GameObject base; slot 18 (`0x00511290`), which calls slot 12 of every
  texture, then the caches;
- slot 23 (`0x00510ee0`), the "TestKey" debug keys: 0x14 cycles a mode,
  0x21 toggles the selected cache's +0x08, 0x1b / 0x1a step forwards /
  backwards through the cache's +0x1c8 or +0x1c4 entries or through the
  caches, 0x15 runs the cache's `0x0050c7e0`;
- `0x00511180`, which creates a ManagedTextureGroup (RTTI
  `ManagedTextureGroup : BaseObject`, 0x258 bytes, constructor `0x0050bed0`
  among TextureCache.cpp's literals) and adds it through ContainerList's
  inline Add;
- `0x005113d0`, which on AGP displays restores every grouped
  ManagedTexture (`CreateOwnSurface`, `0x00510760`, a direct PCTextureMap slot 8 call) and
  otherwise hands the display's "TextureCacheLimit" (+0x60) out in
  0x2aaaa-byte steps, each to the group with the fewest steps per texture;
- `0x00511580`, which counts the 32–256 pixel textures, their bytes with
  mip levels and the display's per-kind figure (+0x14 table, accumulated
  but unused), and formats them and GetAvailableVidMem's totals into a
  local buffer that is never output;
- `0x005112f0` / `0x00511300` (register / unregister a texture) and the
  scratch buffers `0x00511310` / `0x00511370`.

## ManagedTexture

RTTI: `ManagedTexture : PCTextureMap` (vtable `0x00558430`, 0xbc bytes; it
overrides slots 0, 7, 8, 11 and 19). Its code (`0x00510500`–`0x005109bc`)
sits between CacheTexture's and TextureMapManager.cpp's. Canonical source:
`src/krusty2/ManagedTexture.h` / `TextureManaged.cpp`. The U3 plan merged
ManagedTexture.cpp and CacheTexture.cpp into TextureCache.cpp on their RTTI
and template-copy order; those are pick-any COMDATs, which place no owner,
and nothing else ties the two classes' code to TextureCache.cpp, so U4
named their units TextureCachePage.cpp and TextureManaged.cpp, which sort
in that bracket ([UNITS.md](UNITS.md#status)).

A ManagedTextureGroup (+0x90) owns each ManagedTexture. While one is placed
on a CacheTexture page (+0x80, RTTI `CacheTexture : PCTextureMap`, vtable
`0x005583d8`), it records its region (+0x94), its scale and u/v offset
within the page (+0x84..+0x8c), binds the page instead of itself (slots 11
and 19) and maps texture coordinates into the page (`0x00510780`,
`0x00510910`). Slot 8 (create the surface) does nothing; `CreateOwnSurface` (`0x00510760`)
calls PCTextureMap's slot 8 directly.

Exact (16 calibration cases, every function in that range): the constructor,
scalar deleting destructor and destructor, slots 7, 8, 11 and 19, and
`0x00510610`, `0x00510670`, `0x00510700`, `0x00510760`, `0x00510780`,
`0x00510820` (records a use: count, largest value up to 9, manager frame),
`0x00510910`, `0x00510990` (log2 of the width) and `0x005109b0`.

Provisional names from that behaviour: `UpdatePageCoords` `0x00510610`,
`ReleasePage` `0x00510700`, `RemapTexCoords` `0x00510780`, `RecordUse`
`0x00510820`, `RemapTexCoordsIfMoved` `0x00510910` and `SizeLevel`
`0x00510990`. `0x00510670` keeps its address name because
BikeNumberPainter.cpp calls it.
Fields, from the same behaviour (each keeps its `// +0xNN`): `page`
(+0x80), `pageScale` and `pageOffsetU`/`pageOffsetV` (+0x84..+0x8c),
`group` (+0x90), `region` (+0x94), `useCount` and `largestUse`
(+0xa0/+0xa4, written by `RecordUse`), `plannedLevel` and `wantedLevel`
(+0xac/+0xb0, repacking) and `lastUseFrame` (+0xb8).

## ManagedTextureGroup

RTTI: `ManagedTextureGroup : BaseObject` (vtable `0x005583c0`, 0x258 bytes).
Its code cites `D:\aardvark\VC\krusty2\TextureCache.cpp` (`0x00574b84`).
Canonical source: `src/krusty2/TextureCache.cpp` (declared in
`TextureMapManager.h`).

A group holds ManagedTextures of one pixel format (+0x0c; address modes at
+0x10/+0x14) in +0x44 and packs them onto 256x256 CacheTexture pages
(+0x54, 0x190 bytes each, constructor `0x0050f6a0`). The pages share the
system surface of one PCTextureMap at +0x1c0. Sixteen
`ContainerList<ManagedTexture*>` members (+0x7c, nine at +0x90, +0x144 and
five more) sort the textures by size during repacking; three PCVideoCard.cpp
timers (`0x004cb670`, 5000 ms) and a GDI object (+0x1f8) are also owned.

Exact (14 calibration cases): the constructor, scalar deleting destructor and
destructor; `0x0050c4a0` (sets the page count); `0x0050c6c0` (adds a texture,
taking the palette of an 8-bit group from it); `0x0050c760` (clears the
textures' use records); `0x0050c790` (restores lost pages); `0x0050c7e0`
(appends a report to `C:\temp\TM_debug.txt` through `0x00461d40`); and
`0x0050c8c0` (empties the size lists and repacks); the qsort comparators
`0x0050ee70`, `0x0050eeb0` and `0x0050ef00`; and `0x0050d800`, which lowers
the planned levels in one size list until its texels fit a budget, keeping
the list sorted (ContainerList's inline ordered remove and insert). Its
position search is an inline helper: with it VC6 runs out of inline budget
and calls `ContainerList::Reserve` (`0x005109e0`, also exact) out of line,
as retail does. The debug display for manager slot 15,
[DrawSelection](#drawselection) (`0x0050ef70`, 1834 bytes), copies the selected texture into the top
right of the render target with its use and Un/Hi/Lo state, or shows the
selected page with its textures and an outline (GDI pen, MoveToEx/LineTo,
TextOutA on the surface's DC).

Near misses, in the unit in retail order and tagged `//! nonmatching`:
[RepackWholePages](#repackwholepages) (`0x0050c960`) and
[RepackWithPartialBlits](#repackwithpartialblits) (`0x0050dad0`). They moved
in from a sample and a bring-up copy, whose copies of PeakHold's
`0x004cb690`/`0x004cb6b0` gave way to link aliases to PeakHold.cpp.

Provisional names from the behaviour their comments record: `SetPageCount`
`0x0050c4a0`, `RepackPages` `0x0050c8c0` and the free function
`FitTexturesToBudget` `0x0050d800`. `ClearUseRecords` `0x0050c760`, `RestoreLostPages`
`0x0050c790` and `WriteDebugReport` `0x0050c7e0` (the `C:\temp\TM_debug.txt`
report) follow the same header comments. The near-miss repacks are
`RepackWholePages` `0x0050c960` and `RepackWithPartialBlits` `0x0050dad0`;
the manager's memory count `0x00511580` is `CountTextureMemory`, and its
grow-only scratch buffers `0x00511310`/`0x00511370` are `GrowScratchBuffer`
and `GrowSecondScratchBuffer`. `0x0050c6c0` (adds a texture) keeps its
address name because cube.cpp, SoultreeMaterial.cpp and Texmap.cpp call it.

## CacheTexture

RTTI `CacheTexture : PCTextureMap` (vtable `0x005583d8`, overriding only
the destructor; 0x190 bytes) is
the page a ManagedTextureGroup packs its ManagedTextures onto. Its code
(`0x0050f6a0`-`0x005104fb`) sits between ManagedTextureGroup's and
ManagedTexture's. Canonical source: `src/krusty2/CacheTexture.h` /
`TextureCachePage.cpp`, to be merged into TextureCache.cpp with ManagedTexture
(see [ManagedTexture](#managedtexture)); 15 functions are exact.

The page is a quadtree of 0x30-byte regions taken from the manager's
`BlockAllocator` (TextureMapManager+0x70): four quarters, parent, occupant,
level, the u/v rectangle and a reserved flag. The page keeps free (+0x88)
and reserved (+0xac) leaf counts per level and a list of reserved leaves
per level (+0xd0, nine `ContainerList`s of 32). Exact:

- the constructor `0x0050f6a0` (one free root of the given level), the
  implicit destructor `0x0050f830` (it does not reset the vtable pointer;
  an explicit empty destructor would) and deleting wrapper `0x0050f810`;
- `0x0050f890`/`0x0050f8e0` (list the occupants), `0x0050fc40` (empty
  the page), `0x0050fc60` (first quarter, splitting on demand),
  `0x0050fc90` (evict and unreserve a leaf), `0x0050fd60` (collapse a
  subtree back into the pool), `0x0050fdb0` (place textures on reserved
  leaves, blitting them when no list is given), `0x0050ffa0` (split),
  `0x00510120` (unplace, merging empty parents), `0x00510250` (occupy)
  and `0x005102b0` (take a texture off);
- `0x0050f9b0` (646 bytes), reserve the leaves a level plan wants. Retail's
  register pairing (`this` then the region in ebx, the free texels then the
  depth in ebp) follows the walk's initialisation order (`depth`, `first`,
  then `region`); the final walk reads a step's region before its index,
  which bases the strength-reduced step pointer at the index field.

Provisional names from that behaviour: `ListTextures` `0x0050f890`,
`CollectOccupants` `0x0050f8e0`, `ReserveRegions` `0x0050f9b0`, `EmptyPage`
`0x0050fc40`, `FirstQuarter` `0x0050fc60`, `EvictRegion` `0x0050fc90`,
`FreeQuarters` `0x0050fd60`, `PlaceTextures` `0x0050fdb0`, `SplitRegion`
`0x0050ffa0`, `ReleaseRegion` `0x00510120`, `PlaceTexture` `0x00510250`,
`RemoveTexture` `0x005102b0` and `CopyMipLevels` `0x005102d0`; fields
`ownerGroup` (+0x80), `rootRegion` (+0x84), `freeLeafCounts` (+0x88),
`reservedLeafCounts` (+0xac), `reservedLeaves` (+0xd0) and `texelCount`
(+0x184).

Two recurring VC6 shapes: chained assignments (`a = b = 0`) give retail's
reversed store order, and the region `Init` helper is inlined wherever a
block is taken.

Not exact, in TextureCachePage.cpp and tagged `//! nonmatching`: `0x005102d0`
(`CopyMipLevels`, 558 bytes; 466 strict, 557 compiled), which blits the
occupant's mip levels into its region (DirectDraw
`GetAttachedSurface`/`Blt`, then slot 9 or +0x188). Retail places the
shared `return 0` block right after the second loop, VC6 among the
epilogues. [TEXTURECACHEPAGE.md](TEXTURECACHEPAGE.md#forms-tried) has
the forms tried and the
[functional build review](TEXTURECACHEPAGE.md#functional-build-review),
with the complete extent, provider proof and native COM-chain and FP tests.

## Functions

RepackWholePages and RepackWithPartialBlits, compiled behind 0..63
prepended typedefs, have the same code at every count, so their
differences are not a declaration-count effect
(docs/compiler/OPERAND_ORDER.md section 2).

### RepackWholePages

`0x0050c960`, near miss: 136 of 3742 bytes strict in place, 3754
compiled. TextureCache.cpp tags it `//! nonmatching`. The repack plans
each used texture's level from its recorded use (at least 5), drops unused
ones, empties the pages the planned textures want least until the
textures that need a place fit, refills them largest level first
(CacheTexture `0x0050f9b0`, `0x0050fdb0`, slot 9) and writes its figures
to the debug overlay's "TextureManager no partial" page.

The control flow, every call and the inlining pattern line up:
VC6 inlines ContainerList::Reserve only in the last two Add calls, as
retail does, once the TexMem figures go through TexelMegabytes and
PageMegabytes and the page search through LeastWantedPage (VC6's inline
budget scales with the function's size, so without those helpers it
inlines every Reserve). The helpers take their counts by const reference:
retail multiplies straight from the fields (`fimul [ebx+0x244]`), which
a by-value parameter turns into a stack copy (304 -> 158 differing
instructions). What remains is stack-slot packing: retail has two scalar
slots fewer (frame 0x78 against 0x80), puts the 12-byte format buffer
over the dead `i`/`smallest` slots and `filled` over `texels`, and
hoists the level-count loop's bound into esi (+0x930) where ours reloads
it each pass (+0x97d); both keep `now` in ebp (2026-12-07). Its
"ManagedTextures:%d" row prints a `managedCount` local, as
RepackWithPartialBlits' does, which gives retail's load order for that
row (tools/rank_near_misses.py: 145 -> 94 differing instructions, size
3757 -> 3754 against 3742); the rest is almost all slot or register
choice. Tried without effect: block scopes around the emptying
section, the first pass (`requested`), the levels loop and the
refill+overlay section; a hoisted count (frame shrinks by 4 but the loop
registers rotate); an `elapsed` local for `now - blitStartTime` (worse);
one block from `int i` through the spare-texel refill, with the levels
loop on its own counter, so `format` could reuse `i`/`smallest`: VC6
already overlaps `smallest`/`now` and `i`/`filled` and still gives
`format` its own 12 bytes (code unchanged, 120 strict). Also flat or worse
(2026-11-28; the current form scores 136, none of these above 137):
ContainerList::Contains as `item == m_data[i]`, a
data pointer local, a Find helper (`!= -1` or `>= 0`), a function-scope
`i`, a result flag, break-then-compare and an empty-body scan; and at the
call site, the `largestUse` test as its own `if`, the Add as its own `if`,
`== 0` / `!= 0` spellings and `textureHeight * textureWidth`.

2026-12-20 (census 0.924): the debug block's texture scan (`if (texture) {
sprintf(...); do { ... } while ((texture = Next()) != NULL); }`) written as
`while (texture) { ...; texture = Next(); }` or as a `for` over Next()
compiles to the same code (136 of 3754, aligned 1127 of 1151). This is the
do-while to while lever that moved PlaceNear on this date. The frame and the
hoisted bound stay.

### RepackWithPartialBlits

`0x0050dad0`, near miss: 4913 of 5020 bytes strict in place, 5020
compiled. TextureCache.cpp tags it `//! nonmatching`. The repack with
partial texture blits, chosen by `0x0050c8c0` when the display's +0x5bc
is positive, plans and lowers the used textures' levels to fit the group,
turns the level counts into the page plan (+0x18), sets aside pages whose
root region (CacheTexture +0x84) is one reserved leaf, re-plans the rest
(`0x0050f9b0`, returning whether everything fitted), places the textures
still needing room (`0x0050fdb0`, which also lists them in +0x144; when
every page is tried it calls the shared empty body `0x00464e90`) and
spreads their blits (`0x005102d0`) over up to two passes within +0x74
texels, then fills the overlay's "TextureManager partial blts" page.

Control flow, calls, inlining and the scalar stack slots line up (the slots only once
one `managed` variable serves every loop, and the blit-pass loop only as
`while (pass < 3 && ...)`). The `levels`/`spare` arrays take retail's
slots (0x8c/0xb0) once the dropped branch of the 9-entry loop reads
`levels[i]` into `n` itself; the two usedTextures sorts go through a small
SortTextures helper (retail reads the count through the list pointer);
and the excess clamp loops store `pages` before `spare`/`unused`. Left:
retail stores `dropped = 0` after the empty-list return (every placement
there spills `managed` and costs about 140 more differences). The
"ManagedTextures:%d" row prints a `managedCount` local read just before
it: VC6 then loads the count, debugPage and LpGame in retail's order
and the later rows keep retail's registers (passing the field directly
loads LpGame second and every later row inherits the rotation).
Also left: the Managed/Ideal rows issue the fmul after the overlay load
(retail: before; `9.5e-07f * x`, an implicit conversion and `/ 1048576.0f`
change nothing) and the " 32:" row loads its second count
after `add esp`. 11 of 1597 instructions differ (tools/rank_near_misses.py,
was 206); the size is 5020 as retail's. Declaration order,
block scopes around the arrays and the memset order do not move the
arrays; computing `managedTexels` at its row is worse.

2026-12-20 (census 0.996): its texture scan as a `while` or `for` loop in
place of the guarded do-while is the same code (4913 of 5020, 6 differing
instructions). The `dropped = 0` placement and the in-block orders stay.

### DrawSelection

`0x0050ef70`, exact (1834 bytes). TextureCache.cpp tags it `//! codegen`.
The page-drawing tail is a block of its own (block-scoped locals reuse
dead slots; function-scope ones never do). A single `return 1`, the other
exits folded into the page and GetDC tests, keeps the late ebx/esi
pushes: VC6 saves them after the "not the selected group" return, as
retail does (compiler/SHRINK_WRAP.md). The outline reads its offsets and each
axis's scale through fresh locals, which VC6 loads as the newer x87 leaf
(`fld [field]; fmul st(1)`): `width * u` loads `u` and multiplies by
st(1), and `uScale + pageOffsetU` loads the scale first.

### TextureMapManager::OnControlPress

`0x00510ee0`, exact (663 bytes). In the cache mode, `[` stepping back from
the first cache sets debugGroupIndex to `groups.m_count`, one past the last
cache, where `]` wraps forward to 0: retail loads the count at
`0x00511131` and stores it with no decrement. ContainerList's Get returns 0 for that
index, so debugGroup becomes 0, and the whole handler is skipped while it
is (`testKey && debugGroup`): the debug keys stop until CreateGroup selects
the next cache made. TextureMapManager.cpp tags it `//! retail-quirk`.
