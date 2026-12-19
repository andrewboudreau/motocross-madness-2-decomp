# cube.cpp and cubedraw.cpp

`src/krusty2/Cube.*` and `CubeDraw.*`, with the sky box `SkyCube.*` that
derives from DrawableCube. Names are provisional (tier 3) unless RTTI gives
them.

## Unit

**cube.cpp** (`0x0043d080..0x0043d88f`, strong inference). Evidence: RTTI
`Cube : BaseObject` (vtable `0x00551288`), whose vptr is written by
`0x0043d1f0` and `0x0043d6c0`. The `__FILE__` literal at `0x0056888c` is
used in `0x0043d460` (xrefs `0x0043d4ff` and `0x0043d55c`, lines 0x2c3 and
0x2c8). The four vector initializers `0x0043d750..0x0043d88b` build this
file's copies of the header constants ([Data](#data)); their `.CRT$XCU`
entries `0x0056611c..0x00566128` are contiguous, and they sit after the
functions, as in Griddraw.cpp. `DecodeTextureSize` (`0x0043d080`, declared
in ControlInterface.h and matched in ControlInterface.cpp) is called only
from cube.cpp (`0x0043d4aa`) and cubedraw.cpp (`0x0043e179`), never by
ControlInterface code, so it most likely opens this file. It stays
registered under ControlInterface.cpp for now.

**cubedraw.cpp** (`0x0043d890..0x0043e9ff`, strong inference). Evidence:
RTTI `DrawableCube : GameObject` (vtable `0x0055129c`). The `__FILE__`
literal is at `0x005688cc` (xrefs `0x0043da8f`, `0x0043db82` and
`0x0043e2ca`). The four empty initializers `0x0043d890..0x0043d900` open
it; their `.CRT$XCU` entries (`0x0056613c..0x00566148`) follow those of the
vector initializers `0x0043e870..0x0043e9ab` (`0x0056612c..0x00566138`)
with no other file's between them, and cube.cpp's entries come just before.
cursor.cpp would then start with the GameCursor constructor `0x0043ea00`.

`.CRT$XCU` lists these groups in order: cube's vectors, then the
`0x0043e870` vectors, then the `0x0043d890` arrays, then
D3DIMSoulTree.CPP's. A unit's own arrays get their `$E` in place at the
top of the file, while the shared header's vectors are emitted after the
functions but listed first. AuralScape.cpp and Griddraw.cpp (`0x004807c0`)
show the same pattern. So the `0x0043e870` group is cubedraw's, and
cursor.cpp has none. Those eight cases moved here from cursor.cpp. The
Parameterblocks.h copies `0x0043e9b0` and `0x0043e9e0`, first called from
`0x0043d980`, also fall in this file's range; they are not claimed as
cubedraw code, but both are strict exact as calibration cases compiled from
cubedraw.cpp.

Exact:
- cube.cpp (17): the stream alignment helper, reset, the constructor, the
  header reader [Load](#cubeload) `0x0043d230`, the destructor and its
  deleting wrapper, the vectors and texture loaders, and the eight `$E`.
- cubedraw.cpp (25): the constructor, the destructor and its deleting
  wrapper, the loader `0x0043d980`, `0x0043e210`,
  [MarkVisibleCells](#drawablecubemarkvisiblecells) `0x0043e330`, slot 12,
  slot 14 [Render3D](#drawablecuberender3d) `0x0043e4c0` (the cell draw)
  and its static matrix's atexit thunk `0x0043e840`, the eight empty array
  `$E` (their order cannot be checked because the bodies are identical) and
  the eight vector `$E`. The geometry builder
  [BuildFaceGeometry](#drawablecubebuildfacegeometry) `0x0043dc60` and the
  texture coordinates
  [LoadTexturesAndCoords](#drawablecubeloadtexturesandcoords) `0x0043e0b0`
  match with their calibration cases.

## Class

`Cube : BaseObject`, 0x614 bytes (DrawableCube's loader allocates 0x614 at
cubedraw.cpp line 0x6d). Its vtable `0x00551288` has four slots: the
deleting destructor `0x0043d210` and BaseObject's AddRef, Release and
GetRefCount; the constructor `0x0043d1f0` and the destructor `0x0043d6c0`
write the vptr. A face is 0xf8 bytes (the stride in `0x0043d110`,
`0x0043d230` and `0x0043d460`). Reset `0x0043d110` leaves each face's
+0xe8 (`visibleCells`) and +0xea alone.

`DrawableCube : GameObject : BaseObject`: the vtable `0x0055129c` is
written by the constructor `0x0043d910` and the destructor `0x0043e290`. It
overrides slot 0 (deleting destructor `0x0043d960`), slot 12
(PrepareGeometry `0x0043e850`), slot 13 (RenderPre3D, the shared
`return 1` body `0x00467ae0`) and slot 14 (Render3D `0x0043e4c0`).

`SkyCube : DrawableCube : GameObject`, 0x48 bytes: vtable `0x00557ba8`,
overriding slots 0 and 10 (Tick, which reads the camera at
RenderTarget+0x08); its destructor is compiler-generated. Its code sits at
`0x004fb1e0..0x004fb2ab`, after the Shock family and before soultree.cpp
(first xref `0x004fdb7d`); the unit name is unattested
([UNITS.md](UNITS.md#unattributed-text-gap-map-and-attribution)). QuarryStuntEvent.cpp's loader
creates it (line 744).

## Data

cube.cpp's vectors: `0x00579870` (zero), `0x00579880` (x), `0x00579890`
(y) and `0x00579860` (z), built by `0x0043d750..0x0043d88b`; Reset
`0x0043d110` reads `0x00579870`. cubedraw.cpp's copies (strong inference):
`0x00579920`, `0x00579a60`, `0x0057a200` and `0x005798a8`, built by
`0x0043e870..0x0043e9ab`.

`s_cellMappings` is at `0x0057ea10` (96 entries), the state
RemapTexCoordsIfMoved `0x00510910` maps each cell's vertices from.
`s_UnknownGlobal57ee94` and `s_UnknownGlobal57ee98` (`0x0057ee94`,
`0x0057ee98`) are freed and cleared by the destructor (line 0x192).

## Functions

### Cube::Load

The header reader `0x0043d230`, exact. Its three argument stores must come
in the order group, stream, baseOffset: VC6 hands the dead argument slots
out in the order of the arguments' first use, and that order homes `flags`
in the group slot, the face pointer in the stream slot and the face counter
in the baseOffset slot ([FRAME_LAYOUT.md](compiler/FRAME_LAYOUT.md)).

### Cube::LoadTexture

`0x0043d460`, exact, and so is Load. After each texture it skips to the
next 0x800 boundary when `headerFlags & 2` (`test byte ptr [esi+0x10], 2`
at `0x0043d5f9`), but nothing sets headerFlags: Load reads the header's
flags into a stack slot (`lea eax, [esp+0x20]` before the second Read at
`0x0043d26a`, tested at `[esp+0x1c]` after the pushes) and Reset stores 0.
So the per-texture skip never runs, while Load's own skip after the header
(flags bit 1) does. cube.cpp tags it `//! retail-quirk`.

### DrawableCube::BuildFaceGeometry

`0x0043dc60`, 1104 of 1104 bytes (switch table included), exact. The
column coordinate is one local (`int x = column * 128 - 256;`) and the
mirrored faces use `-x`. VC6 still strength-reduces `x` and `-x` into two
induction variables, but spills `-x`'s first, as retail does; every
spelling of the two expressions written out per case gives the other order
(1100/1104). Naming the mirrored value instead, both values, or the row
coordinate too is equal or worse. A flat grid walked by one running
`point`, a separate corner index `first` and a cell index `index` that is
not reset per row give retail's pointers. Case 5 stores its normal after
its position, so VC6 does not cross-jump the other cases' tails into it.

### DrawableCube::LoadTexturesAndCoords

`0x0043e0b0`, exact. Like BuildFaceGeometry it walks the cells with a
running index that is not reset per row (`s_cellVertices[face][index][k]`),
which gives retail's row-exit pointer.

### DrawableCube::MarkVisibleCells

The visibility test `0x0043e330`, exact with the eye reference bound before
the cube centre (the order retail loads them in) and the camera read
through the `renderContext` cast each time: the `Target()` accessor's
expansion swaps eax and ecx.

### DrawableCube::Render3D

Slot 14 `0x0043e4c0`, the cell draw, exact. It matches only with the cell
arrays indexed flat through named locals (`cell = face * 16 + i`,
`first = cell * 6`) on the global arrays, through `CELL_VERTEX` and
`CELL_MAPPING`: retail then recomputes each cell's vertex and mapping
addresses and keeps the zero arguments in `esi`. Two-dimensional indexing,
a flat index expression or a local cell pointer all compile to
strength-reduced pointers with immediate zeros. The static matrix's atexit
thunk is `0x0043e840`.

## Function names

Names given from each function's behaviour (string literals, D3D/DirectDraw
method slots and arguments, callers); the address-derived names they
replace are in Git history. Tier 3 unless the entry says otherwise.

- `0x0043d110` `Reset`
- `0x0043d460` `LoadTexture`
- `0x0043d630` `LoadMissingTextures`
- `0x0043d980` `Load`
- `0x0043dc60` `BuildFaceGeometry`
- `0x0043e210` `RecordTextureUse`
- `0x0043e330` `MarkVisibleCells`
- `0x0043e0b0` `LoadTexturesAndCoords`
- `0x0052f0a0` `VisibilityClipper::TransformVectors`
- `0x0052f140` `VisibilityClipper::TestDot`
- `0x0052f4d0` `VisibilityClipper::CullQuad`
