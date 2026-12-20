# D3DIMSoulTree.CPP

`src/krusty2/D3DIMSoulTree.h` / `D3DIMSoulTree.cpp`. LightEmitter.h
includes the header, so its consumers share the same declarations.
Names other than the RTTI classes are provisional.

Evidence:
- **`__FILE__`:** the literal at `0x00568994`, xrefs `0x0043f2ee..0x00444f6b`.
- **RTTI:** `D3DIMSoultreeObject : SoultreeObject : QuadTreeObject (+0),
  GameObject (+0xc)`, vtables `0x005513ec` (offset 0) and `0x0055137c`
  (offset 0xc). The constructor and destructor write both. Clones allocate
  0x2d8 bytes.

Extent: `0x0043f160..0x0044523f`, from the constructor after cursor.cpp to
D3DIMSoultreeModifier.cpp. Its kVec3 `$E` set sits mid-file at
`0x00442e00..0x00442f3b` (`.CRT$XCU` 82-85). `0x00440f30..0x00442dd8` is one
large drawing function with a jump table; fnlist's starts inside it are
false.

In this tree, SoultreeObject is the RTTI class with its real bases
(`QuadTreeObject` from src/krusty2/QuadTreeObject.h, GameObject). Its primary hierarchy methods
now share the [loading and cloning declarations](SOULTREE.md#soultree-hierarchy-loading-cloning-and-reset-connections)
with the canonical soultree provider. Their slots remain 2, 3, 6, 7 and 8;
the separate GameObject base remains at offset `+0xc`.

Exact: 52 calibration cases:
- The constructor, the destructor and its deleting wrapper.
- The `.slb`/`.slt` loader (slot 9), the binary load (slot 2) and the
  materials (slot 3).
- The clone (slot 4), slots 5, 6 and 8 and GameObject slots 4, 5, 10 and 14.
- The wireframe and box outlines, the normals `0x00442fe0` (static scale
  `0x00568944`), the vertex crosses `0x004431f0` (static scale
  `0x00568948`), the axis gizmo `0x004435b0`, the box outline
  `0x00443740`, the LOD chooser `0x00443de0`, the surface buffers, the LOD
  setters and preset, the two modifier lists, the material copy and
  texture, and the counts.
- The texture-density pass `0x00440810` (1325 bytes; the old 1349 was the
  candidate's length).
- The eight `$E`.

The two near misses, DrawCurrentLod and PrepareGeometry (slot 12), are in
`D3DIMSoulTree.cpp` in retail order. They replaced the game build's bring-up
copy, `Group5_D3DIMSoulTreeDraw.cpp`, whose bodies they are.

Node calls: the drawing function and PrepareGeometry call GetMatrixIn
`0x004fca80`, GetPositionIn `0x004fc9a0`, WorldToLocalDirection `0x004fd710`,
WorldToLocalPoint `0x004fd7f0` and LocalToWorldDirection `0x004fd5c0`
directly on `SoultreeObject` (SoultreeObject.h), the soultree.cpp
bodies. Those take and return Vec3, so the unit's Vector3 locals are cast
at the call sites. No declaration is added to D3DIMSoulTree.h or
SoultreeObject.h: more declarations there change VC6's operand order in
SceneManager.cpp's exact `0x004eb570`.

## Functions

The `//!` tags in the source point at the entries below. Only the tagged
definitions have an entry; the others are exact. Scores are strict,
relocations resolved (`tools/match_one.py`, 2026-12-07). Neither near miss is
a declaration-count effect: compiled behind 0..63 prepended typedefs (s22),
`0x00440f30` and `0x00443aa0` have the same code at every count
([OPERAND_ORDER.md](compiler/OPERAND_ORDER.md) section 2).

### SoultreeMaterialList

MorphBastardModifier's CopyMesh `0x004a5290` copies a surface's material count
and indices as one 8-byte value: it reloads meshCopy between the two stores
(`0x004a538d`), as VC6 does for a structure assignment and not for two member
assignments. The grouping is tier 2, the names tier 3.

### D3DIMSoultreeObject

The constructor fills the zero temporary for lastScrollPosition z first, as
retail does; a plain `Vector3(0, 0, 0)` stores it x first.

### ReadLods

The surface array is allocated through a second name for the level
(`levelRef`); with `level->` there VC6 forms the s-loop surface address as
`surfaces + offset`, retail `offset + surfaces`.

### UpdateMaterialTexelRatios

The texture-density pass copies the three corner positions per component, as
from a D3DTLVERTEX's sx/sy/sz. With whole-Vector3 copies VC6 keeps a second
pointer to each vertex for the copy, runs out of registers and spills the face
offset (frame 0x84); retail keeps it in ebx. The uv delta is a copy of a
zeroed Vector3 taken once per face, which gives retail's single z*z. Length
groups its squared length `z*z + (x*x + y*y)`, like the LOD chooser's
Magnitude.

### TransformVertexGroups

The source group is read through a second name for the surface
(`surfaceRef`); with `surface->` VC6 forms its address as `groups + offset`,
retail `offset + groups`.

### UnknownSoultreeStaticVector

The type of the drawing function's three static vectors. Their atexit entries
are the `ret` stubs `0x00442f40/50/60` (`_$E4`, `_$E3`, `_$E2`, strict exact),
so the type has a destructor, an empty one, and the vectors belong to this
unit. No string or symbol names the type, so it keeps its placeholder name.

### DrawCurrentLod

`0x00440f30..0x00442dd8` (7848 bytes; 7856 registered). Not exact: 2288 of
7856 (the build is 7872 bytes), 1728 of 1897 instructions aligned, 171
differing; frame 0x9d8 against retail's 0x9e8. Behaviour:
`tools/emu_cases/soultree_draw_current_lod.py`. MATCHING.md#far-near-miss-triage row 15 has
the triage.

A nine-way switch on the material mapping type (source order 0, 7, 1, 3, 4,
8, 2, 5, 6 from the case layout) rewrites the texture coordinates, then the
modifiers, the texture-coordinate transform `0x00510910`, the draw (slot 15)
and the debug overlays run, and the coordinates are restored from the
surface's uvs. The function-local statics are the .data ints
`0x00568930..0x0056893c` (all 1), the float `0x00568940` (20.0) and three
vectors (`0x0057eef8`, `0x0057ef38`, `0x0057eee8`, guard `0x0057ef24` bits 1,
2 and 4; [UnknownSoultreeStaticVector](#unknownsoultreestaticvector)).
Defining the drawing function before the kVec3 constants numbers those three
first and moves the eight kVec3 `$E` up by four (`_$E5`..`_$E15`). The mode 5
source keeps two retail bugs: `circle[i + 1]` reads past the 16 points, and the
group loop indexes with the restore loop's `k` (best guess: retail reads the
restore loop's leftover value, uninitialised before the first restore).

The shape, inferred from the bytes:
- Vertex and vector copies are written per component (ring and lines in mode
  5, the vertex position in mode 2): a Vector3 struct copy compiles to a
  `lea esi/edi` block move that hands `this` to ebx, and per-component copies
  give retail's int moves, `this` in esi and its spill at [esp+0x60].
- Mode 3 names the groups array and normalises the difference in one step;
  mode 5 normalises into `direction` (load form and `fstp st(0)`, corpus rule
  6), not `around` in place (dup form).
- The mode 8 and mode 2 normalisations return through the out-of-line Vector3
  constructor `0x00404e60`, as retail does (Vector3Call.h's `Vector3Call`,
  declared only; the inline budget, with the constructor expanded in the mode
  5 and 6 normalisations). `config/game_build.json` links it to Vec3Call's
  constructor in BoundingBoxTree.cpp, the same body.
- Mode 2's world normal is one statement per component, each row summed in
  retail's order (the y row `(x m01 + z m21) + y m11` at
  `0x00441cf8..0x00441d18`); the constructor form and plain x + y + z regroup
  them, an ulp off at 24 bits, and cost instructions under the current
  allocation. Its facing sums `(y + x) + z` as retail does
  (`0x00441d52..0x00441d6f`).
- Mode 5's world normal follows retail's sums: `(x m00 + z m20) + y m10`, then
  `(z m21 + y m11) + x m01` and `(z m22 + y m12) + x m02`
  (`0x004421b3..0x0044221c`). Its ray has no dy: retail forms
  `target.y - position.y` only inside the hit branch (`0x004423d2`) and keeps
  dx and dz on the x87 stack until then.
- Mode 2's scroll distance uses its own ScrollLength (y*y, x*x, z*z): with
  Length's grouping the emu case differs from retail in 17 of 480 runs (751
  against 758 bytes for the scored form, which is the one kept).
- Mode 5's `lines` has 8 entries (4 used). This is a strong inference from
  the frame, not confirmed: retail leaves 0x80 bytes after it that nothing
  touches, and with 8 entries circle, ring, identity and line all sit 0x40
  below their retail slots (tools/frame_layout.py).

Left: retail keeps worldNormal on the x87 stack for the mode 2 facing
(`fld; fmul st(i) ... fstp st(3)`), which no spelling of the dot reproduces;
mode 8 rereads localVertices per component; the mode 4 `dec edi` placement;
0x10 bytes of temporaries. Writing mode 2's `position` from worldMatrix per
component matches that block (1735 aligned, 166 differing) but flips an
[eax+edx] sum at 0x461, 1392 strict. Ruled out: the count/modified/restore
order, `k`'s initialisation, Normalized helper spellings, groups[j] indexed
per use, j and group scope, references for the normals, facing/twice
spellings, a Vec3Dot squared length.

Forms tried in the former sample, with its scores:

```text
// DrawCurrentLod (0x00440f30..0x00442dd8, 7848 bytes): Same structure (1895
// of 1893 instructions, 484 differing, then 7832 bytes). Sweeping 13
// choice points (8192 forms; insn diffs 507 to 495, aligned 1386 to 1398)
// kept identity(r, c) stores, a reference to the light position (since
// replaced by retail's by-value copy, see below) and a
// separate normalisation in mode 3. Accumulating the squared lengths and
// the mode 5 and 6 dot products one term per statement (512 forms; the
// MPBikeRiderDlg lever in docs/compiler/OPERAND_ORDER.md) gives 484 differing
// and 1409 aligned; Length adds y first, the normalisations x first. Left: retail's frame is 0x9e8 (ours
// 0x9a8) with temporaries the source does not have yet (mode 2 reads the
// vertex's y and z through a stack copy, x straight from the vertex; a
// named copy, a copy constructor, a by-value difference and three-float
// constructor forms all copy x too; x subtracted before a named copy keeps
// retail's loads but adds a dead x store (713); y and z in float locals,
// alone or with x read in place, are folded away (744)), `this` is in esi where ours is in
// ebx, and the identity diagonal is stored from m[3][3] down (every order
// and spelling of the four stores is emitted from m[0][0] up).
// Session 16 (masked linked metric 0.8842 -> 0.8911, 342 -> 317 differing
// instructions; every float-constant operation is now retail's, in
// retail's order, checked by value): mode 2 halves the reflection into
// two float locals before adding 0.5 (a Vector3 half multiplies both
// components before either add; `x * 0.5f + 0.5f` is factored by VC6
// to `(x + 1) * 0.5`, not retail's code), and the scroll step is a named
// `moved` added after lastScrollPosition is stored, which gives retail's
// `fcom 100; fst textureScroll` (the in-place `+=` before the store
// reloads it). Mode 3 copies the light position by value, as retail
// does (add edi, 0x64, then three dword stores to the frame); it costs
// strict bytes but removes differing instructions. No change: every order
// of the mode 2 and mode 3/4 dot-product terms, the third world-normal
// row's order, by-value operator- operands (worse), scale-first or
// mixed operand order in the normalisations (identical code).
// Behaviour (tools/emu_cases/soultree_draw_current_lod.py, 2026-11-11): several
// sums were added in a different order from retail's, an ulp off at 24 bits:
// the mode 3/4 tu dot products, mode 2's world normal and facing, and mode 5's
// world normal. Mode 5's ray also stored dx to a float where retail keeps
// dx/dz on the x87 stack (an ulp at 53 bits). The forms here follow retail;
// together they raise the linked masked metric from 0.891 to 0.898 (this copy:
// 473 differing, 1422 aligned).
```

2026-12-20: a typedef-prefix scan (k = 0..63 typedefs ahead of the unit,
`tools/sweep_variants.py`, 64 compiles) is flat at 2286/7851; shift score
0.462 (census 0.625). The 0x10 frame difference and the vectors retail keeps
on the x87 stack are unchanged.

### The vector constants

`kVec3Zero`, `kVec3XAxis`, `kVec3YAxis` and `kVec3ZAxis`, the four constants
that open about 73 retail files (Math3D.h). Here they sit mid-file, after the
drawing code and before the debug helpers: `.CRT$XCU` entries 82-85,
`0x00442e00..0x00442f3b`. Defined after the drawing function, they also get
retail's `$E` numbers (see [DrawCurrentLod](#drawcurrentlod)).

### DrawNormals

The line from each vertex is scaled by the function-local static `length`
(0.5), which puts the scale before the normal in each `fmul`. As in
DrawVertexCrosses the group is re-indexed at each use and the points are
copied per component; `from` and `line` are declared at function scope
(inside the loops VC6 keeps the counter j in a register and spills the normal
offset, retail the other way round).

### DrawVertexCrosses

The group is read through `surface->groups[i]` at each use (a group pointer
local gives VC6's `offset + groups` add, retail adds `groups + offset`), and
the transformed point is copied per component (a Vector3 assignment gives
another frame slot and register allocation).

### DrawAxisGizmo

Each transformed point is copied into the vertex per component; a Vector3
assignment lets VC6 copy from the call result and schedule the index and point
stores in another order.

### DrawBoxOutline

The corners are stored per component, which lets VC6 share each negated
extent across corners (retail's `fchs`/`fst` chains); Vector3 temporaries
evaluate each corner apart.

### PrepareGeometry

Slot 12 `0x00443aa0` (832 bytes). Not exact: 802/832, 250 of 253 instructions
aligned. Behaviour: `tools/emu_cases/soultree_prepare_geometry.py`.

Row 1 of the inline view-matrix product adds its terms in another order. VC6
canonicalises each sum by the kind of its leaves and destination, not by the
source order. `_21`, `_23` and `_24` are bracketed in retail's addition order
(`0x00443bac..0x00443c3a`), which the emu case shows at 24-bit precision.

Not taken (2026-12-19, a sweep putting one product in parentheses at a
time over 90 sites): `(world.m[1][1] * projection.m[1][1])`, the second
product of `_22` alone, gives 806 of 832 (census 0.988 -> 0.996), the
only gain. It is one bracket on one term of one of sixteen sums, not
retail's pattern of a bracketed first product
([OPERAND_ORDER](compiler/OPERAND_ORDER.md#3-redundant-parentheses-around-a-product)),
and the function stays nonexact, so it is recorded and not applied.

Left (2026-11-28; the old 799 was the sample's score): in `_22` retail
multiplies `world.m[1][1]` first (terms t1, t0, t3, t2) where every other row
uses t0, t1, t3, t2, and `lea edx, [esi + 0x28c]` sits after `_41`'s second
product (here before `_34`'s last add). No form found:
- `_22` in all 120 full bracketings, all 24 flat term orders, three
  partial bracketings and the factor swaps in six orders and three shapes:
  at most 802.
- `_21`, `_23`, `_24` bracketed differently one at a time: flat is best
  (813, 820, 822 alone), but flat `_24` sums t1 before t0 (retail adds
  t0 last), so it changes the 24-bit result; all flat combinations give
  799..814 with more differing instructions.
- Commuted operands inside retail's groupings of `_21`, `_23`, `_24`
  (512 forms): 802 or 790.
- Row 0's term order: any order of `_12` keeps 802; for `_11` only t0..t3
  does (others 706..786), also with row 1 flat (799 best).
- Declaration placement of world, center, extents, projection and view
  (block start, function start, view first or after world): all 802.
- `world` and/or `projection` read through Matrix4's element names
  (`_11.._44`): the projection view changes nothing (802), a named
  `world` gives 717 (706 with row 1 flat).

Forms tried in the former sample, with its scores:

```text
// PrepareGeometry (0x00443aa0, 832 bytes): 799/832. The inline view
// matrix product only gets retail's `add eax, 0xec` base when the camera
// is not held in a local; named result fields (_11.._44) fix the term
// order of rows 0, 2 and 3. Row 1 still adds its four products in a
// different order. VC6 canonicalises each sum (the source term order and
// the statement order of the rows do not matter); the order changes with
// the kind of the leaves and of the destination (a row pointer for row 1:
// 808 of 832; operator(): 787; `view.m[r][c]` stores: 768; a `float*`
// or pointer/reference to `view`: 739), not with symbol numbering (dummy
// locals), a plain struct instead of the union, projection pointers or
// flattened indices (unchanged), and no uniform form gives retail's row 1.
// The product as an inline helper (reference or pointer result, by-value
// left operand, or returning the matrix) is not inlined by VC6. Redundant
// parentheses (docs/compiler/OPERAND_ORDER.md section 3): one bracketing for the
// whole row gives 806; a different one per element of row 1 reaches 826
// (_21..._23 retail's order, _24 still t1, t3, t2, t0 where retail sums t3,
// t2, t1, t0, unchanged by its 264 orders); not kept here, since nothing ties
// those per-element forms to the source. The linked copy
// (Group5_D3DIMSoulTreeDraw.cpp) does bracket _21, _23 and _24:
// there every row 1 sum gets retail's grouping (_22 differs only by
// commutation), which tools/emu_cases/soultree_prepare_geometry.py shows
// at 24-bit precision. Any extra local, even an unused
// `const Matrix4& p = projection;` or `Matrix4* w = &world;`, reorders the
// sums globally (737); reference aliases of world/projection on one or all
// row 1 leaves score the same as the bare declaration (references to locals
// fold), and a second reference to the camera's view matrix gives 160.
// Dead initialised int locals (2026-10-11): 0..33 at the top and 0..31 just before row 1
// give the same scores by count (799 at 0 and 29..33, otherwise 706..776), so the count
// moves all rows together and no count gives retail's row 1.
// One term per statement (2026-10-20, 625 forms: row 1 summed into the
// field or into a float local, terms t0 up or t3 down): only `_24` summed
// into a local from t3 down moves it (805); the same form on _21.._23 gives
// 739..741, so no uniform form exists and none is kept.
```

2026-12-20: a typedef-prefix scan (k = 0..63 typedefs ahead of the unit,
`tools/sweep_variants.py`, 64 compiles) is flat at 802/832; shift score 0.984
(census 0.988). The one reversed sum is operand order (the bracket sweep
already recorded); nothing new.

### SelectLod

The squared lengths are grouped `z*z + (x*x + y*y)` (Magnitude) and the scale
products `(scale * a) * b`, as retail evaluates them; the bounds pointers are
set before the bounds call, which keeps them in ebx/ebp from the prologue on.

### UpdateLocalBounds

Slot 5. The centre sum is written per component: through operator+ VC6 adds y
and z high-first, retail low-first. The valid flag is stored last.

### CloneFrom

The node search reuses the CollectDescendants counter `index`; `to` is
declared before `from`, and `d` before `s`, which gives retail's register
rotation (source ebx, `from` edi, `to` ebp).

## Function names

Names given from each function's behaviour (string literals, D3D/DirectDraw
method slots and arguments, callers); the address-derived names they
replace are in Git history. Tier 3 unless the entry says otherwise.

- `0x00440060` `ReadLods`
- `0x00440810` `UpdateMaterialTexelRatios`
- `0x00440d40` `TransformVertexGroups`
- `0x00440f30` `DrawCurrentLod`
- `0x00442f70` `DrawWireframe`
- `0x00442fe0` `DrawNormals`
- `0x004431f0` `DrawVertexCrosses`
- `0x004434b0` `ComputeSubtreeBounds`
- `0x004435b0` `DrawAxisGizmo`
- `0x00443740` `DrawBoxOutline`
- `0x00443de0` `SelectLod`
- `0x00445030` `GetSurfaceCount`
- `0x00445060` `NodeMovesVertices`
- `0x004452f0` `AddObject`
- `0x00445360` `RemoveObject`
- `0x004a1b00` `TransformPoints`
- `0x004fb4f0` `UpdateWorldMatrix`
- `0x004fca60` `GetLocalMatrix`, `0x004fca80` `GetMatrixIn`, `0x004fd5c0`
  `LocalToWorldDirection`, `0x004fd660` `LocalToWorldPoint` and `0x004fd710`
  `WorldToLocalDirection` (krusty2's names for those addresses; the lane
  views' declarations use them, the classes stay local views)
- `0x004fda60` `CollectDescendants`
- `0x004fdb60` `LoadFromParameters`
- `0x004fedb0` `RegisterNode`

## Field names

`SoultreeObject` fields named from their uses here and in
`src/krusty2/SoultreeObject.h` (tier 3 names, tier 1 offsets; each
declaration keeps its `// +0xNN`): `name` (+0x038, compared by
`FindByName` 0x004fdae0), `localBoundsValid`/`localBoundsCenter`/
`localBoundsHalfExtent` (+0x154/+0x158/+0x164, written from the low/high
box as centre and half extent by `D3DIMSoultreeObject` slot 5,
0x00444140), `subtreeBoundsCenter`/
`subtreeBoundsHalfExtent` (+0x174/+0x180, refreshed by 0x004fe0f0) and
`subtreeDirty` (+0x18c, set up the parent chain by 0x004fdab0).
`D3DIMSoultreeObject` +0x27c is `currentLod`, the current level of detail.
`screenRect` (+0x298) and the block after it (`field_0x2a8`) are 16-byte
blocks that CopySubtree (slot 8) copies whole and ClearScreenRects
`0x004444e0` clears. `screenRect` is the model's rectangle on the screen:
PrepareGeometry hands it to the clipper's TestBox `0x0052f570`, and
DrawScreenRect `0x004439c0` outlines x in [left, right) and y in
[top, bottom) on the locked render surface.

## Inherited model helpers

The render declaration now inherits these four existing `SoultreeObject`
providers instead of declaring duplicate D3DIMSoultreeObject methods:

| Provider | Retail VA | Complete bytes |
| --- | --- | ---: |
| `SetAxesPtr(const Vec3*, const Vec3*, int, int)` | `0x004fbd70` | 733 |
| `SetPosition(const Vec3&)` | `0x004fc660` | 38 |
| `Rotate(Vec3, float)` | `0x004fceb0` | 465 |
| `GetSubtreeBounds(Vec3*, Vec3*)` | `0x004fe850` | 74 |

The bodies are in `src/krusty2/soultree.cpp`. Retail RTTI places the
SoultreeObject base at offset zero within D3DIMSoultreeObject and GameObject
at `+0x0c`; these calls use the complete node pointer, without a GameObject
adjustment. `SetPosition` receives the address of three floats and invalidates
the world matrix after storing the local translation. `Rotate` receives its
axis by value, preserves the local translation around the rotation product,
and invalidates the world matrix. `GetSubtreeBounds` refreshes dirty bounds
before copying the center and extents at `+0x174/+0x180`. The two axes passed
to `SetAxesPtr` remain pointers, with their two integer flags unchanged.

ArcadeObject, Krusty3DObjects and D3DIMSoulTree keep their local `Vector3`
buffers and use explicit casts at the canonical `Vec3` boundaries. The
three-float layouts are checked with VC6; the by-value Rotate call still
copies the complete vector before calling. No wrapper or helper body is
added. The render header keeps its existing multiple inheritance; the
separate flat physics header is not imported into these callers. These
connections establish four provider identities, not original TU ownership.

`SetPositionVec3` and `Scale` remain unresolved boundaries. The former shares
the retail three-float entry at `0x004fc630`, but replacing LightEmitter's
vector argument with three scalar arguments changes its complete emitted
body; that change is not included. Scale's body is still a partial sample.

`tests/test_scene_connections.py` checks the four complete providers,
actual COFF imports/definitions, RTTI offsets, native layouts, and all 125
calibration cases from D3DIMSoulTree, ArcadeObject, Krusty3DObjects and
LightEmitter. Together with the vehicle-model regression, 477 focused cases
remain strict. At this slice the affected partial D3DIMSoulTree,
Krusty3DObjects and SceneManager sample bodies kept their previous sizes and
matching-position counts and stayed samples. Before the game linked, the
combined build with the separate Bike query connections removed six unresolved
names. With the separately reviewed Character playback/VUE candidate and
camera/Wrecker math connections, that build compiled 184/184 units and had 582
unresolved names.

```powershell
$env:VC6_ROOT = (Resolve-Path work/vc6sp3-disc).Path
$env:MCM2_EXE = (Resolve-Path work/game/mcm2.exe).Path
python -m unittest discover -s tests -p test_scene_connections.py -v
python -m unittest discover -s tests -p test_vehicle_connections.py -v
```

## D3DIM primary virtual declarations in the physics view

Seven existing virtual dependencies of `SoultreePhysicsObject` now use the
implemented `D3DIMSoultreeObject` primary-slot declarations. No implementation,
object layout, initializer, or vtable order changes. The physics header still
contains its existing folded SoultreeObject view; this change does not unify
that entire class definition with the rendering view. Slot 9 remains excluded.
The reconstructed file names and higher-level semantic names do not establish
original translation-unit ownership.

| Slot | Existing provider | Retail entry | Complete bytes | Stack cleanup |
| --- | --- | --- | --- | --- |
| 2 | LoadHierarchy(stream) | 0x43f950 | 1257 | 4 |
| 3 | LoadHierarchyFromParameters() | 0x43fe40 | 543 | 0 |
| 4 | CreateNode(out) | 0x4440a0 | 146 | 4 |
| 5 | UpdateLocalBounds() | 0x444140 | 763 | 0 |
| 6 | ResetLocalMatrices() | 0x4450c0 | 280 | 0 |
| 7 | CloneFrom(source) | 0x444560 | 1234 | 4 |
| 8 | CopySubtree(source, target) | 0x444b60 | 263 | 8 |

The stream, output-pointer and source/target pointer declarations are the
existing rendering interface, corroborated by the complete provider bodies and
retail return instructions. In particular, slot 4 writes a newly allocated model
through its output pointer; slot 7 reads the source primary model; slot 8 passes
both primary node pointers to the base subtree operation. There is no new
forwarding method, copied provider, symbol alias, or adjusted target extent.

Raw primary table 0x5513ec and the physics owner's secondary table 0x557f28
contain these same seven addresses at slots 2 through 8. Their COLs place them
at offsets 0 and 0x21c respectively. The full 275-byte D3DIM constructor writes
its primary and GameObject vptrs at 0 and 0xc. The full 194-byte physics
constructor calls that constructor at `this + 0x21c`, writes the corresponding
secondary table, and retains this same primary model pointer in `sceneNode` at
+8. Its separate nonvirtual GameObject is +0x228; its virtual GameObject is
+0x4f8. Those pointers are not interchangeable. Raw RTTI base records and all
six relevant COL/vtable pairs are asserted in the retained regression.

Nine complete source/aggregate objects preserve 1,384 nondebug sections and
6,689 relocation records under exactly seven external method-name mappings.
Only the seven entries in SoulTreePhysics's emitted D3DIM primary table use
those mappings. All instruction bytes, section flags, storage, initializer
bodies, addends and defined relocation destinations remain identical. Compiler
local label spellings change with declaration visibility; their complete
section identities and exact offsets are preserved. Both registered physics
partial bodies keep their complete resolved fingerprints and existing scores.
No partial extent or score is relaxed.

The regression pins all nine objects, 50 complete strict physics bodies and
nine complete rendering bodies (the seven providers, constructor and existing
ComputeAllBounds caller). Its 896 native cases compile dispatch functions
against each genuine header independently. Fixture-only nonvirtual observers
check the selected slot, +0x21c conversion, raw argument bits/order, return
stack balance and unchanged prepared storage. These are ABI observations, not
native execution of the seven hierarchy/material providers. Their retail
fidelity is established by the full strict comparisons; allocation, file,
material and hierarchy behavior is not simulated or newly validated here.
No constructed game-object lifetime or complete class equivalence is claimed.

The prior attachment-emitter whole-object pin is updated only after reproducing
its published value and applying these exact seven names. Its partial pins are
unchanged. Twenty-five affected whole-object records and 75 applicable
Python-literal/partial records were independently checked. Other records need
no update. Known source filename literals are enumerated explicitly for
cross-checkout portability; the same-path proof excludes no sections or paths.
The older VectorAddAssign serializer retains a checkout-dependent filename
COMDAT name: its actual-path published pin and private same-path equality were
checked separately, without changing that test or pin.

Run with authentic VC6 and the private retail image configured:

```powershell
python -m unittest test_scene_connections -v
python -m unittest test_soultree_attachment_emitters test_bike_connections -v
```

The focused result is 59 strict checks, nine complete objects, two unchanged
partials and 896 dispatch cases. The existing attachment suite also retains
its 66 strict checks and 130,816 native cases; the rider suite retains its three
complete objects and two strict callers. The isolated actual build
`work/game-build/build-63c535mu` compiles 271/271 sources and removes exactly
seven unresolved names: **192 -> 185**, none added. All 271 previous objects
preserve 10,833 nondebug sections and 46,129 relocations under those names,
with no exclusions. Every prior global calibration and physics result retains
its complete extent, score and strict status. Startup and gameplay are unverified.

## Garage material texture connection

`SPBikeRiderDlg::RenderPre3D` and `PCCentralBikeRiderDlg::RenderPre3D` call the existing
`D3DIMSoultreeObject::ReplaceMaterialTexture` provider for the selected bike and
rider model. The old `DialogSoultreeObjectView` and `UnknownProCircuitSkinned` method
spellings are retired from both canonical callers and their aggregate bindings.
The provisional record views and all other interfaces remain unchanged.

The complete 257-byte caller at `0x0044ffc0` calls the complete strict 133-byte
provider at `0x00444c70` from `0x00450042` and `0x004500ac`. The complete strict
236-byte ProCircuit caller at `0x004d77d0` calls the same provider from `0x004d7839` and `0x004d78a3`. All four calls pass
index zero, the same texture-name pointer, and the address of TrackGame's
`+0x1c` texture-context cell. The existing canonical declaration has an unused
integer third parameter; the explicit pointer-to-int cast retains its 32-bit
address. All three provider exits use `RET 12`. The caller ignores the integer
return, just as it ignored the old void declaration. No argument is removed or
reinterpreted as a pointee value.

### Receiver evidence

The old `plateTexture` field name is misleading at this boundary: the value at
character `+0x1a0` is the primary model-node pointer. The garage builder's
complete strict 3,114-byte body allocates `0x240`-byte characters, calls the
strict 195-byte D3DIMSoultreeCharacter constructor, and stores the primary
results at the rider-preview field `+0x46c` or manufacturer-row field `+0xc0`.
The character's model producer is the complete strict 1,021-byte virtual-slot0
body. It calls the strict 275-byte D3DIMSoultreeObject constructor at
`0x00445b29`, then stores returned EAX at character `+0x1a0` at `0x00445b45`.
The separate GameObject attachment path adds `0x0c`; these texture calls do not.

Raw RTTI identifies primary D3DIMSoultreeObject/SoultreeObject at offset zero
and its secondary GameObject at `+0x0c`. The retained test checks both model
COL/type records, the character primary table, constructor/storage instructions,
and all four caller receiver loads. Native compiled layout assertions check the
actual caller's `plateTexture` and manufacturer `uiModel` offsets as well as
canonical material-table/count and material-name/flag fields. This establishes
these pointer boundaries, not whole-class equivalence of provisional views.

### Complete preservation

Authentic VC6 SP3 `vc6_o2_mt` compilation preserves all 420 canonical DlgProcs
nondebug sections and 3,040 relocations, plus all 557 aggregate sections and
4,152 relocations, under the first external-name mapping below. The ProCircuit
pair additionally preserves all 334 canonical sections/2,083 relocations and 364 aggregate
sections/2,321 relocations under the second mapping. Together the four objects
retain 1,675 sections and 11,596 relocations:

```
?ReplaceMaterialTexture@DialogSoultreeObjectView@@QAEXHPBDPAPAVTextureMapManager@@@Z
  -> ?ReplaceMaterialTexture@D3DIMSoultreeObject@@QAEHHPBDPAUTextureContext@@@Z
?ReplaceMaterialTexture@UnknownProCircuitSkinned@@QAEXHPBDPAPAVTextureMapManager@@@Z
  -> ?ReplaceMaterialTexture@D3DIMSoultreeObject@@QAEHHPBDPAUTextureContext@@@Z
```

The same-path before/after proof retains every section byte, flag, relocation
kind/addend and defined destination. No filename or partial function is omitted.
Portable retained pins normalize only the source paths already enumerated by
the UIAnim object checker, extended explicitly for the two ProCircuit paths.
Its two affected old DlgProcs pins were independently reproduced from published-baseline objects before advancing them under this
single DlgProcs mapping; its two GUIManager pins are unchanged. The LZW regression
includes a transitive canonical ProCircuit object pin: that published pin was
independently reproduced before advancing only that record under the second
method mapping. Its two texture-loader objects are unchanged.

`tests/test_garage_connections.py` retains 136 full strict comparisons,
four complete-object pins and four direct call sites. The provider is extracted
unchanged into the native test object and checked against both the complete
production object and retail's entire 133-byte extent. It imports only
`strncpy` and `SoultreeMaterial::LoadTexture`, with no data or CRT initializer.
The complete 948-byte LoadTexture provider is separately strict-checked.

The ProCircuit source includes the genuine canonical model declaration at global
scope immediately before its first complete-type consumer, RenderPre3D. Earlier
functions only pass forward-declared model pointers and do not need this class
layout. This limits declaration visibility without duplicate classes, wrappers,
flags or matching-only declarations; original include order is not claimed.
A private top-level-include control changed two unrelated stack reloads in the
756-byte AddCircuitRow. That changed object was rejected. The retained complete
canonical/aggregate object pins require its original bytes and targets too.

### Native validation scope

The retained fixture executes the actual replacement body on prepared raw model,
material and name storage. It does not construct those classes or execute the
full garage, texture-resource or driver lifetime. Two verified retail direct
calls are redirected privately:

- `0x00444cc5`, originally retail `strncpy` at `0x00534b10`, uses the same native
  VC6 CRT `strncpy` that the source calls. CRT-internal byte identity is not claimed.
- `0x00444ce4`, originally `SoultreeMaterial::LoadTexture` at `0x004ff620`, uses
  an explicitly scripted member boundary. The actual LoadTexture body is not
  executed by this fixture.

Each patch verifies its original opcode and destination. The source replacement
body has no instruction patches. Its member-pointer representation and zero
adjustor are asserted before the reference address is installed. The fixture
compares all three accessible 4-KiB pages, the complete pre-helper snapshot,
helper receiver/count, return value, exception kind/access/address, and final
state between source and reference. Independent oracles also check truncation,
terminator position, unchanged guards and early-return purity.

The finite matrix contains 11,589 cases:

- 11,520 combinations: six signed material counts, five indices including
  prepared negative-index slots, four material flags, eight name lengths
  spanning the 63-byte truncation boundary, four helper behaviors and three
  untouched opaque argument bit patterns. All ordinary cases must complete
  successfully with the independently expected result. The helper modes are
  return, material-flag mutation, a labeled exception, or clearing the model's
  material-table pointer. The 1,080 labeled exceptions preserve the verified
  name write and pre-call state.
- Four invalid model/table/material/name pointer cases and 65 unterminated
  guarded name prefixes. All 69 access violations require independently
  expected read addresses, zero helper calls and unchanged storage.

Input names occupy separate storage; overlapping `strncpy` inputs are not
claimed. The existing `index > materialCount` check, including its equality
case, is preserved. Prepared negative indices remain within the fixture's
backing table; the test does not assert arbitrary invalid-index safety or
portable object-lifetime semantics.

### Reproduction and build result

```powershell
$env:PYTHONPATH = '.;tests'
python tests/test_garage_connections.py -v
python tests/test_ui_connections.py -v
python tests/test_texture_lzw_connection.py -v
```

Set `VC6_ROOT` and `MCM2_EXE` to the verified private inputs. The new regression
passes 136 strict checks and 11,589 native cases; the existing UIAnim regression
passes 199 strict checks and 3,067 native cases after the precise pin update.
The isolated actual build `build-pejzjcw7` compiles 261/261 translation units and
removes only the obsolete method spelling, reducing unresolved symbols from
222 to 221. All 260 pre-round objects preserve 10,693 nondebug sections and
45,776 relocations under this mapping.

Before the game linked, the ProCircuit isolated build `build-hblrwy96`
compiled 261/261 translation units, reducing 221 to 220 unresolved symbols by
removing only its obsolete method spelling, with no additions. All 261 prior
objects preserved 10,695 nondebug sections and 45,776 relocations under the
ProCircuit mapping. This does not establish startup, menus or racing.

## Model construction and scene-node connections

CarProcedural and D3DIMSoultreeCharacter now allocate the existing canonical
D3DIMSoultreeObject implementation. Car setup also calls the existing
SoultreeObject lookup, position and local-bounds providers. The rendering
declaration of GetLocalBounds uses the same Vec3 pointer signature. This removes
six missing call-view names without adding implementation bodies or wrappers.

| Provider | Retail entry | Complete bytes | Connected callers |
| --- | --- | ---: | --- |
| D3DIMSoultreeObject constructor | `0x43f160` | 275 | Car slot 27 once; Character slot 0 twice and slot 9 once |
| SoultreeObject::FindByName | `0x4fdae0` | 84 | Car slot 27, seven named-node lookups |
| SoultreeObject::GetPosition | `0x4fc970` | 33 | Car slot 27, body translation |
| SoultreeObject::GetLocalBounds | `0x4fe0a0` | 74 | Car slot 27 and model ComputeSubtreeBounds |

All four providers are complete strict matches with resolved relocations.
The affected complete callers are Car slot 27 (`0x42f600`, 1,020 bytes),
Character slot 0 (`0x445a70`, 1,021 bytes), Character slot 9 (`0x445ec0`,
248 bytes), and ComputeSubtreeBounds (`0x4434b0`, 243 bytes).

### Receiver and ownership evidence

Each of the four model allocations remains `0x2d8` bytes with the same debug
allocator arguments, constructor argument and failure path. Retail model RTTI
at primary table `0x5513ec` and secondary table `0x55137c` places SoultreeObject
at zero and GameObject at `+0xc`. The constructor writes the corresponding
primary and secondary vptrs. The compiler still uses the primary model address
for construction, lookup and geometry calls. Existing GameObject child-list
insertion retains its separate `+0xc` conversion.

CarProcedural keeps the canonical model: `carModel` is a `D3DIMSoultreeObject*`
and its wheel nodes are `SoultreeObject*`. The motion source uses the same
class for its model. Its allocation size and
base conversion agree with the canonical declarations. The motion
view's texture manager, LOD count and LOD table remain at `+0x240`, `+0x274`
and `+0x28c`. Its existing virtual CopyFrom/Load calls and ownership transfers
are unchanged. This does not assert equivalence of every provisional method
signature or consolidate the complete rendering and physics class views.

FindByName returns the primary scene pointer and compares names without case,
visiting siblings before children. GetPosition returns its explicit output
pointer after copying three DWORDs from local translation `+0xe8`. Car ignores
this return, just as its former void declaration did. GetLocalBounds calls
primary virtual slot 5 when the cache flag at `+0x154` is zero, then copies
the vectors at `+0x158/+0x164` to its two writable output pointers. Vector3 and
Vec3 have identical 12-byte xyz storage; explicit casts preserve these output
addresses and their alias behavior.

### Verification

`tests/test_scene_connections.py` compiles the real sources with
VC6 SP3 and checks 158 complete strict cases, all four constructor call sites
and allocations, both RTTI offsets, and both existing rendering near-miss
functions' complete resolved candidate fingerprints. Those two candidates
remain nonexact. Compile-time layout guards include the motion source
itself rather than a copied fixture declaration. Both builds emit the same
`+0xc` GameObject conversion.

The native fixture executes the unchanged lookup, position and bounds helper
source extracted into a separate object. Each extracted body and its actual
production object independently match the full retail extent before execution.
The 17,416 cases cover lookup order/case/misses, explicit return-pointer identity,
raw DWORD vector payloads, cached and uncached bounds, the primary virtual cache
callback, identical outputs, and overlapping outputs/source fields. Entire node
and output storage is compared. The cache callback is a fixture dependency;
this is not an end-to-end model loader or rendering test.

The private same-path before/after audit covers CarProcedural,
D3DIMSoultreeMotnctrl, D3DIMSoulTree, soultree and D3DIMSoulTreeNearMisses (since merged into D3DIMSoulTree.cpp):
all 362 nondebug sections and 1,512 relocations retain their raw bytes,
attributes and destinations under only the six verified external renames.
Local labels are identified by destination section and offset. No function
extent, instruction bytes or relocation addend is normalized away.
The isolated real-build objects also preserve all 211 pre-existing objects,
10,449 nondebug sections and 45,229 relocations under those same six renames,
covering every compiled header consumer.

Before the game linked, the isolated real build compiled 211/211 translation
units and reduced missing symbols from 429 to 423, exactly six removed and none
added. This does not establish startup, menus or racing.

```powershell
$env:PYTHONPATH='.'
$env:VC6_ROOT=(Resolve-Path work/vc6sp3-disc).Path
$env:MCM2_EXE=(Resolve-Path work/game/mcm2.exe).Path
python tests/test_scene_connections.py
python tools/build_game.py -j6
```

## Model LOD, lighting and screen-cache connections

Five D3DIMSoultreeObject methods set a model's lighting, level of detail and
screen cache. Their callers reach them through the class's own declarations:

| Provider | Retail entry | Complete bytes | Callers |
| --- | --- | ---: | --- |
| SetUseLighting(int) | `0x4444c0` | 23 | Bike.cpp, bikerace.cpp, EventManager.cpp, krustyui.cpp, SceneManager.cpp, SoulTreePhysics.cpp |
| ClearScreenRects() | `0x4444e0` | 55 | Bike.cpp, BikeCamera.cpp, Krusty3DObjects.cpp, Vehicle.cpp |
| SetLod(int) | `0x444d00` | 56 | KrustyBike.cpp |
| SetLowestLod(int) | `0x444d40` | 32 | KrustyBike.cpp |
| ApplyLodSettings(int) | `0x4451e0` | 81 | bikerace.cpp, SceneManager.cpp |

All five match retail strictly with resolved relocations. They depend on
SoultreeObject::SetFlag14c (`0x4fdb40`, 11 bytes),
D3DIMSoultreeObject::SetLodThreshold (`0x444d60`, 19 bytes) and the shared
LOD settings pointer and tables.

### Caller and receiver evidence

The calls include Bike's rider lighting and screen-cache cleanup, Vehicle's
model cleanup, KrustyBike's bike and rider LOD selection, the race's and the
scene's detail settings, the KrustyUI garage models, and both physics model
loaders. KrustyBike's two source branches share one emitted SetLod call.

These are primary model pointers. D3DIMSoultreeObject RTTI places SoultreeObject
at zero and GameObject at `+0xc`; none of these calls requires the secondary
GameObject adjustment. Character stores its model at `+0x1a0`, reached at
`+0x3bc` within Vehicle, and Bike's rider pointer is at `+0x5c4`. Scene's
character and procedural-object paths read their model pointers at `+0x1a0`
and `+0x34`, respectively.

The physics object constructor stores its own D3DIMSoultreeObject base, at
object offset `+0x21c`, into sceneNode; the character loader copies its
loaded modelNode there instead. The methods are nonvirtual, so neither path
changes that base relationship. Explicit casts keep the observed pointer
values.

SetUseLighting stores any integer value at `+0x1a4` and sets the dirty flag
at `+0x18c`. ClearScreenRects zeroes both rectangles at `+0x298/+0x2a8`, then
sets the node flag at `+0x14c`. SetLod and SetLowestLod clamp in retail's
order, zero and negative LOD counts included, and SetLod marks dirty only
when the selected level changes. ApplyLodSettings reads the active 16-byte
settings row, stores the reciprocal threshold at `+0x284`, copies the
perspective, shading and lighting values, and marks dirty.

### Native checks

`tests/test_scene_connections.py` checks 511 complete strict
cases, 28 complete candidate fingerprints, primary/secondary retail RTTI,
the actual pointer-field layouts, and compiled base conversions. Seven
unchanged helper bodies are extracted for native execution; both their
production objects and extracted objects must match their complete retail
extents before linking the fixture. Its 29,040 cases compare all model bytes
and surrounding guards across LOD clamp/change paths, integer lighting values,
screen clearing, and both selected settings-table pointers. No model is
constructed and no rendering dependency is mocked inside a tested helper.
This is a provider and call-boundary test, not integrated rendering or racing.

```powershell
$env:PYTHONPATH='.'
$env:VC6_ROOT=(Resolve-Path work/vc6sp3-disc).Path
$env:MCM2_EXE=(Resolve-Path work/game/mcm2.exe).Path
python tests/test_scene_connections.py
python tools/build_game.py -j6
```
