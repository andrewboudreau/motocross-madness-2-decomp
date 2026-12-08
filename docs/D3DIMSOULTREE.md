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
now share the [loading and cloning declarations](SOULTREE_HIERARCHY_CONNECTIONS.md)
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
([VC6_OPERAND_ORDER.md](VC6_OPERAND_ORDER.md) section 2).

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
`tools/emu_cases/soultree_draw_current_lod.py`. FAR_MISS_TRIAGE.md row 15 has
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
  constructor in BoundingBoxTreeQuery.cpp, the same body.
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
// MPBikeRiderDlg lever in docs/VC6_OPERAND_ORDER.md) gives 484 differing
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
- `world` and/or `projection` read through `SoultreeD3DMatrix` names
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
// parentheses (docs/VC6_OPERAND_ORDER.md section 3): one bracketing for the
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

`tests/test_render_node_connections.py` checks the four complete providers,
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
python -m unittest discover -s tests -p test_render_node_connections.py -v
python -m unittest discover -s tests -p test_vehicle_model_connections.py -v
```
