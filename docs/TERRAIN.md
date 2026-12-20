# Terrain.cpp

`src/krusty2/Terrain.cpp` and `Terrain.h`: the terrain, a height field loaded
from a .TRN file, drawn with a base texture and a detail texture, and the
ground queries (QueryGround, CastSegment). The unit's `__FILE__` evidence,
bracket and bases are in
[UNITS.md](UNITS.md#physics-unit-evidence), and its
definition and data order in
[UNITS.md](UNITS.md#definition-order). The quality tables
that Load selects belong to the next unit, `TerrainQualityState.cpp`
([TERRAINQUALITYSTATE.md](TERRAINQUALITYSTATE.md), which also has
the tables' layout and selector). The file statics open the unit and the
vector set's initializers close it ([Data](#data),
[UNITS.md](UNITS.md#dynamic-initializers-e-and-unit-attribution)); the vectors' header type is unknown,
and Vec3 stands in.

Every function is exact but Load, PrepareGeometry and QueryGround
([NONEXACT.md](NONEXACT.md#terraincpp)). The `//!` tags in the source
point at the entries below. Reproduce:

```bash
python tools/run_physics_samples.py --strict --source src/krusty2/Terrain.cpp \
  --vc6-root "$VC6_ROOT" --exe "$MCM2_EXE"
```

## Class layout

- RTTI, vtables and overrides: `python3 tools/find_class.py Terrain`.
- `TerrainComObject` is the IDirectDrawPalette that Load creates, called
  through IUnknown's slots: the destructor releases `directDrawPalette`
  through slot 2 with `this` pushed (`mov ecx,[eax]; push eax; call
  [ecx+8]`). It, `TerrainDirectDraw` and Terrain.cpp's `TerrainDevice` are
  the terrain's own copies of RenderInterfaces.h's interfaces
  ([UNITS.md](UNITS.md#directx-interfaces)).
- The two `AgeManager` members are AgeManagers: they use its constructor,
  destructor and layout.
- `TerrainStream` is the file stream (FileStream, TextureMap.h): the call
  targets are tier 1 (Seek `0x00461340`, Read `0x00461640`), the names tier 3.
- `TerrainSurfaceBase` and `TerrainSurface` are views of PCTextureMap and
  ManagedTexture, and `TerrainSurfaceRegistry` of ManagedTextureGroup
  ([TERRAIN.md](#terrain-texture-construction)).
  CreateSurface (slot 4) takes seventeen stack arguments and LoadSurface
  (slot 5) fifteen; their parameter names come from PCTextureMap.h's
  CreateSurface and TextureMap.h's LoadSurface, the other slot names from
  PCTextureMap.h (roles tier 3).
- `heightField` is typed as the GridNode base: CastSegment calls
  IntersectSegment (slot 1) on it with no `this` conversion, which retail's
  inlined call shows. The draw calls cast it down to DrawableGridNode; Load
  creates a DrawableGridNodeSharedTextures.
- `transform` (at 0xc44) is the 16 floats the constructor copies from
  IdentityMatrix `0x004a1410` ([MATRIX_UTIL.md](MATRIX_UTIL.md)); Render3D
  sets it as the world matrix.
- Load reaches the render context's display (PCVideoCard) and its
  IDirectDraw7 at 0x190, which it calls through `TerrainDirectDraw`: slot 5
  is CreatePalette (Load passes 0x44, DDPCAPS_8BIT | DDPCAPS_ALLOW256, and
  256 entries). OnControlPress's F9 copies the render context's current
  camera into the frozen visibility camera
  ([VISIBILITYQUADTREE.md](VISIBILITYQUADTREE.md#frozen-visibility-camera-lifecycle),
  [Data](#data)).
- `TerrainDevice` is the render target's IDirect3DDevice7 at 0x50, up to
  ValidateDevice (slot 38; SetTexture is 35), whose parameter
  RenderInterfaces.h's copy does not declare. Render3D calls the render
  target through RenderTarget and prints the differences of its
  verticesDrawn and trianglesDrawn counts over the call.
- The profile page's peak-hold timers are PeakHolds (PeakHold.h).
- `field_0xbe8` is the fourth dword of the file header, read after the
  palette; what is known of its role is in
  [NAMING.md](NAMING.md#left-for-wave-31).
- Member names are provisional (tier 3) unless [NAMING.md](NAMING.md) gives
  another tier. The GridTerrain view in Griddraw.h agrees on the members it
  shares; the evidence that sat in the source is in
  [NAMING.md](NAMING.md#name-evidence-from-source-comments).

## Data

The unit's code opens with the dynamic initializers of its file statics
(`0x00505480..0x005055ff`), which the file defines first. They came from
`TerrainSupport.cpp`, a slice of the unit merged in on 2026-12-14 (U3).

- `g_terrainSharedState`, the frozen visibility camera, is a PCCamera. Its
  initializer `0x00505490` passes 1 and the object `0x0068a090` to the
  PCCamera constructor `0x004bed80`; the registration `0x005054a0` hands its
  shutdown wrapper to atexit, and the wrapper calls `0x004624d0`, the
  `~PCCamera` the unit emits (a 5-byte `jmp ~Camera`, strict exact). The
  XCU 304 thunk `0x00505480` is `_$E4`. OnControlPress copies the camera
  with `rep movsd` of 0x88 dwords, vptr included, so the source writes a
  `memcpy` of `sizeof(PCCamera)`.
- The ten peak holds of the profile page: each initializer passes 5000 to
  the PeakHold constructor `0x004cb670` on its own object. Each thunk is bound to its own body; the
  `_$E` numbers are per unit, so no initializer is identified by its number
  alone.

The profile page's counters and the grid's memory counters are the unit's
too; they came from `TerrainDrawState.cpp`, merged in on 2026-12-07.
Retail's initialised data of the unit opens with the shared grid header's
two row tables (`0x00574688`, `0x005746cc`: the copy that Grid1.cpp,
GridNode.cpp and Griddraw.cpp each define for themselves), then
`g_terrainDebugPage` `0x00574714` (-1), `g_terrainToggle718` and
`g_terrainQualityValue`, and then the unit's literals from its `__FILE__`
`0x00574720` on. The file defines the three words in that order; it does not
define the row tables yet. The other eleven counters are zero-filled words
inside the unit's `.bss` span (`0x00689fe8..0x0068a32f`), among its own
statics: `g_terrainCacheBytes` `0x00689ff4` lies between `kVec3ZAxis` and
`kVec3Zero`. So the unit defines them, the three that Griddraw.cpp updates
included (it declares them `extern`). Each has a decoded retail write:

| Symbol | VA | Initial value | Decoded write |
| --- | --- | --- | --- |
| `g_terrainDebugPage` | `0x574714` | -1 | `0x506a2a` |
| `g_terrainCacheBytes` | `0x689ff4` | 0 | `0x507672` |
| `g_gridDrawMemoryPeak` | `0x68a2fc` | 0 | `0x47f51f` |
| `g_gridDrawMemory` | `0x68a300` | 0 | `0x47ecec` |
| `g_gridDrawFrameCount` | `0x68a304` | 0 | `0x47ef97` (`inc`) |
| `g_terrainAgeTime0` | `0x68a308` | 0 | `0x50770f` |
| `g_terrainAgeTime1` | `0x68a30c` | 0 | `0x507644` |
| `g_terrainCacheCount` | `0x68a310` | 0 | `0x5078ee` |
| `g_terrainPrepareGeometryTicks` | `0x68a318` | 0 | `0x5078f9` |
| `g_terrainRender3DTicks` | `0x68a31c` | 0 | `0x5069f1` |
| `g_terrainTotalTicks` | `0x68a320` | 0 | `0x506ac9` |
| `g_terrainDualTextureProbed` | `0x68a328` | 0 | `0x5064e6` |

Render3D allocates the page only while the word is negative and marks the
hardware dual-texture probe done; the software branch leaves the latch
alone. `tests/test_terrain_draw_state.py` checks the storage, the writes and
the users in both units.

`.CRT$XCU` lists the vector set (300-303) before the camera and the peak
holds (304-314), while the vector set's code closes the unit
(`0x005089a0..0x00508adc`). In this file VC6 emits each initializer where
its object is defined, so with the statics at the top and the vectors before
QueryGround the game build lists the statics first and places the vector
initializers before QueryGround. Which source order gives both of retail's
orders is open; the census compares neither.

## Functions

In source order.

### AcquireOwnedObject

`0x00505600`, the unit's first function. It reuses the next pooled surface,
or creates a PCTextureMap (`0x004c5f00`) or a ManagedTexture (`0x00510500`),
which it registers with the ManagedTextureGroup (`0x0050c6c0`). With more
than 60 surfaces out it first runs `AgeManager::EvictStale` (`0x004011b0`)
with the age set back by one. Its EH prologue selects the stub `0x0054e5b8`
(FuncInfo `0x00563c28`, magic `0x19930520`, then `0x0053471a`). Both
allocations pass the unit's `__FILE__` (`0x00574720`) to the debug operator
new `0x004a3010`, which puts the function in this unit.

### ScaleTerrainVec3

Load's two bound scalings. Retail expands an in-place scale there, with the
factor kept on the x87 stack; the helper is that scale written out.

### Load

`0x005059d0`. Not exact: 894/2117, 28 differing instructions. VC6 caches 3 in
ebx where retail caches -1 after the palette branch; the `ownedObjects` slot
pointer is set before the loop guard, and one colour-key move is in another
order. About 80 forms were tried (a dead end); they are in the target's notes
in `src/krusty2/targets.json`. Row 59 of
[MATCHING.md](MATCHING.md#far-near-miss-triage) holds the triage and
[NONEXACT.md](NONEXACT.md#terraincpp) the census's reason.

2026-12-20: a declaration-count scan (k = 0..63, scored with
`sweep_variants.score_target`) gives 784 matching positions and 604 aligned at
every k, so the cached 3 is no declaration-count effect;
`tools/shift_score.py` 0.967. Stays.

### Render3D

`0x00506220`. Retail reads `renderContext` again at every use. With a cached
local, or an inline accessor, VC6 does not share the tail of the single-pass
branch with the detail pass. Its two tick loads before the "Total" sum are a
scheduling tie-break that depends on the declarations before it
([OPERAND_ORDER.md](compiler/OPERAND_ORDER.md)): the function is exact with the
destructor at its retail place after SelectQuality, not before Render3D, and
with FloatToIntFistp.h included after it
([INLINE_ASM.md](compiler/INLINE_ASM.md#second-round-the-other-18-functions)).
With the statics and AcquireOwnedObject at the top of the file it stays exact
under both profiles; `tools/decl_windows.py` finds it changed by prepending
3, 7, 9, 14 or 21 declarations, or removing 23 or 29 (modulo 64).

Its render states and texture-stage arguments stay numbers (9 is
`D3DRENDERSTATE_SHADEMODE` with `D3DSHADE_FLAT` or `D3DSHADE_GOURAUD`, 0x1d
`D3DRENDERSTATE_SPECULARENABLE`, 0x1b `D3DRENDERSTATE_ALPHABLENDENABLE`, 4
`D3DRENDERSTATE_TEXTUREPERSPECTIVE`). The names live in `src/sdk/D3DConstants.h`,
which Terrain.cpp does not include, and including it anywhere before Render3D,
at the top or right after the tick globals, turns the two tick loads around
(3171/3173; measured 2026-12-13, W6 T5).

### TerrainClipRayToPlaneY

TerrainClipRayToPlaneY, TerrainClipRayToPlaneZ and TerrainClipRayToPlaneX are
inline. Retail emits out-of-line copies of Y and Z (`0x00507510`,
`0x00507590`) right after CastSegment, because some of its calls were not
expanded (cdecl, no `ecx`, `ret`; the Vec3 result goes through the hidden
pointer in the first argument). X has no copy: every call is expanded, and its
disjunction shows inline at `0x00506f6d..0x00506ffb` (tier 2; the body has Y's
and Z's shape, tier 3).

- The early `return origin`: with a single return after the `if`, VC6 sinks the
  `push esi` of the struct copy into the tail block; with two returns it stays
  in the prologue, as in retail.
- The reference parameters are the pointers of the ABI, and let CastSegment pass
  its `-dir` temporary straight through (retail pushes `eax` after the
  out-of-line operator- at `0x005073a2`).
- X and Z name their numerators (`d = limit - origin.c`), which makes each
  expansion cost a little more; see [CastSegment](#castsegment).

### CastSegment

`0x00506e90`. VC6's inline expansion runs breadth first: every call in the
body in source order (greedy: a callee that does not fit the remaining budget
is skipped, and later smaller ones may still fit), then the calls inside the
expanded bodies (here the Vec3 constructors), and the budget grows with the
caller's own size ([INLINE_BUDGET.md](compiler/INLINE_BUDGET.md)). Retail
expands ClipX four times, ClipZ for the start point and every `-dir` but the
last; it expands the constructor only in the two scalings, `end - start` and
the first `-dir`. With the named numerators the end point's ClipZ no longer
fits while the following `-dir` calls still do. The successful grid cast is
the guarded block, which leaves one `return 0` at the end that the reject test
also jumps to.

### PrepareGeometry

`0x00507610`. Not exact: 586/783, 193 of retail's 219 instructions aligned.
The focal length is rounded with the inline-asm fistp helper (FloatToIntFistp.h),
under the current rounding mode; the asm block gives the body its
`push ebp; mov ebp,esp` frame, which no other Terrain.cpp function has, so
neither /QIfist nor a frame pragma is needed. A focal length in pixels stays far
inside int. The difference is the helper's argument: retail copies the member
through the FPU into the frame slot (`fld; fstp`), VC6 homes the inlined
parameter with an integer move
([INLINE_ASM.md](compiler/INLINE_ASM.md#second-round-the-other-18-functions),
which also has why the shared helper keeps its plain form).

The rest of the body is retail's: the start and last clock locals (`last`
first), the block-scoped stale and `t` locals, the dirty flag set before the
texture peak-hold, `visibilityCamera` and `heightField` read again at each use
(GridRoot is a macro rather than a cached local for that reason), the viewer
copy as a struct assignment, and y and z divided through the member rather than
through a pointer local.

Not taken (2026-12-07): `last = now` moved after the mesh checks, which the
mutation sweep scored 0.877 -> 0.915 (strict 571). The function's other
three timings assign `last` right after the subtraction, retail copies the
clock into edi straight after the call (+0x261) as for them, and with
registers masked only one instruction fewer differs (15 -> 14).

2026-12-20: `tools/decl_shift_scan.py` 586 at every k = 0..63;
`tools/shift_score.py` 0.861. Stays.

### SelectQuality

`0x00507960`. The if/else, not a `?:` expression: VC6 merges the two stores
either way, but gives the joined value edx, as retail does at `0x005079a3`, only
in this form.

### TerrainNormalize

TerrainDotInline, TerrainLengthSq and TerrainNormalize are QueryGround's
helpers. TerrainDotInline's grouping is the out-of-line dot `0x0040ae30`'s own
(compiled out of line, it is that function's 29 bytes). Retail expands it for
the face normal's y-axis test and calls `0x0040ae30` inside every QueryGround
expansion of TerrainNormalize, one inline level deeper: hence TerrainLengthSq.
With the dot written directly in TerrainNormalize, QueryGround expands it in the
first two smooth blends (1054 then, against 2934). TerrainNormalize compiled out
of line is `0x005087b0` byte for byte. Its named `inv` makes retail's spill of
the FastInvSqrt result to lenSq's slot before each out-of-line operator*
(`fstp [ebp+0x10]; mov ecx; push ecx`), and the named result costs enough budget
that QueryGround's last smooth blend calls operator/ three times, as retail does
(1641 with `return v * inv;`). The forms tried are in
[MATCHING.md](MATCHING.md#far-near-miss-triage).

### QueryGround

`0x00507c10`. Not exact: 2934/2963, every instruction aligned. Left: v and
heights trade frame slots. The shapes the bytes single out and the forms tried
are in [MATCHING.md](MATCHING.md#far-near-miss-triage); the rounding helper is in
[INLINE_ASM.md](compiler/INLINE_ASM.md#inline-asm-float-to-int-helper). Two retail behaviours
look like slips, and the source keeps both
([TERRAIN.md](#native-evidence-and-limits-1)):
the smooth normal of triangle (0, 1, 3) blends corners 0, 1 and 2, and its
flat-shaded branch first stores the smooth blend of 0, 1 and 3, then overwrites
it. Each height is `(base + slope_x) + slope_z`, so each branch names the
partial sum `h`: VC6 compiles one `a + b + c` expression to `(b + c) + a`.

2026-12-20: `tools/decl_shift_scan.py` 2934 at every k = 0..63;
`tools/frame_search.py` (budget 6) is again a model gap;
`tools/register_web.py` has every register on its partner. Stays R.

### GetHeightRange

`0x00508970`, after OnControlPress: the last function before the vector
set. It has no external relocations; it writes the height field's lowest
and highest heights times the cell size through whichever pointer is not
null and pops eight bytes. All 41 bytes match.

## Terrain caller connections

Three provisional method names now call the existing canonical Terrain
definitions. Each caller includes `src/krusty2/Terrain.h` and casts
only at the evidenced call boundary; partial views and all other operations
remain unchanged. No wrapper, replacement provider or alternate Terrain class
was added.

| Caller | Retired method view | Canonical provider | Full extent |
| --- | --- | --- | --- |
| Grid1 texture eviction callbacks | `Grid1Terrain::RetireOwnedObject` | `Terrain::RetireOwnedObject`, 0x005057d0 | 83 bytes |
| QuarryStuntEvent detail controls | `OverlayTerrainView::SelectQuality` | `Terrain::SelectQuality`, 0x00507960 | 129 bytes |
| NameOverlay visibility test in TrackOverlay | `OverlayTerrainView::CastSegment` | `Terrain::CastSegment`, 0x00506e90 | 1654 bytes |

### Boundary evidence

Confirmed retail RTTI identifies Terrain's primary GameObject base at zero and
its GroundFogableObject base at +0x2c (COL 0x0055f338). That establishes the
canonical inheritance, not the identity of every provisional view by itself.
The connections also use the original receiver-producing instructions, direct
calls and complete caller byte matches:

- Grid1's callbacks at 0x0047ca00 and 0x0047ca40 obtain the node's terrain,
  retire its built texture and clear the texture/age fields. The node constructor
  retains its supplied terrain pointer. The view's focal length at +0x70 and
  texture table at +0x544 match Terrain. The actual provider searches the live
  pointer array at +0xcb8, shrinks its count at +0xcbc, swaps in the last live
  entry, and keeps the retired pointer immediately after the live prefix.
- QuarryStuntEvent's control handler at 0x004e0ce0 changes the detail setting
  and supplies its `eventTerrain` directly. The event loader creates Terrain
  with 0x00505830 and loads it with 0x005059d0. The provider preserves the
  existing quality table, detail override and dirty-distance behavior.
- NameOverlay's 0x00519000 visibility test supplies the event's terrain, the
  camera eye position, target point and a local hit vector. Its integer return
  remains the hit/occlusion result. `Vector3` and `Vec3` are each three
  floats at offsets 0/4/8; the two input pointers remain const and the third
  remains writable. The thiscall receiver and all six stack arguments are
  unchanged. Terrain's segment cast scales and clips the segment, calls its
  height-field interface and writes the world-space hit on success.

These are specific method-boundary connections. They do not merge the whole
`Grid1Terrain` or `OverlayTerrainView` declarations with Terrain or infer equivalence
of unrelated virtual slots.

### Verification and remaining dependencies

With native `VC6_ROOT` and the hash-pinned private `MCM2_EXE` configured:

```powershell
$env:PYTHONPATH = '.'
python tests/test_terrain_connections.py -v
```

The regression compiles the three actual caller TUs, Terrain.cpp,
FileStream.cpp and native layout assertions. It preserves **190** strict
cases, proves the three full COFF function extents and retail bytes with
resolved relocations, and checks that actual caller objects import the
canonical providers rather than the retired names. It also retains complete
COFF-body/named-relocation hashes for the two existing partial Terrain functions
(`Load` and `QueryGround`); these hashes are preservation checks, not retail
matches. Retail RTTI and native layout checks protect the selected base,
receiver-field and vector boundaries.

Reconstructed consumers and the layout fixture compile without an added physics
include search path, matching the calibration driver. Terrain.h uses relative
paths for its core/math dependencies, with their original include order intact.

The isolated source build compiled **198/198** translation units and reduced
unresolved names **527 to 524**, exactly these three names, with none added.
This is not full terrain dependency closure. CastSegment's former missing
`Vec3::operator*=` (0x0040ae00) is emitted out of line by Terrain.cpp itself,
but its runtime height-field object still depends on the remaining game
reconstruction. No terrain runtime integration or completed game is claimed.

### Terrain stream calls

Terrain::Load now calls the existing FileStream `Read`, `Seek` and
`Tell` methods at its stream boundary. The provisional TerrainStream layout
and Load signature remain unchanged. Both stream views are 0x134 bytes, with
their nested stream at +0x1c and slice offset at +0x130. Load's existing
receiver-producing instructions, all 14 reads, three seeks and one tell match
the corresponding retail call sites. The complete retail loader is 2116 bytes;
the current 2117-byte source loader remains nonexact.

Before/after VC6 objects preserve all 84 non-debug sections' bytes, sizes,
attributes and relocation destinations, allowing only the three externally
renamed providers. Compiler-local labels retain their section and offset.
Adding the stream header renumbers an EH label in Load, so its full named
relocation fingerprint was refreshed after that comparison; its raw instruction
hash and the complete QueryGround fingerprint are unchanged. The committed
test checks those fingerprints, all 18 actual imports, decoded retail call
counts, stream layouts and the existing strict caller/provider cases.

Read and Seek remain the already reviewed nonexact bodies, now in
`src/krusty2/FileStream.cpp`; Tell's complete 63-byte body is strict exact.
The [stream differential test](FILESTREAM.md#functional-build-review) still
passes 12,390 cases. This boundary change does not newly validate the complete
terrain loader or claim a fully reconstructed stream hierarchy. The isolated
real build compiles 200/200 units and removes exactly these three obsolete
names: **522 to 519**, with no new unresolved names.

### QueryGround behavior remains incomplete

The five production QueryGround view names now use the canonical declaration;
see [the caller connection proof](#terrain-query-caller-connections). That change
preserves caller bytes and does not accept the provider's behavior.
The existing provider at 0x00507c10 is registered as partial. Its current native
COFF extent is **3544 bytes**, against the complete **2963-byte** retail body,
with a separate 370-byte local conversion helper. Unresolved helper bindings
still prevent a complete strict comparison.

The [cell conversion repair](#terrain-cell-conversion) corrects the former
truncation defect: a scaled coordinate of 1.25 now selects cell one under
nearest rounding. It passes 278,411 native comparisons through the first
GetCellCorners request, with masked exceptions. The complete QueryGround
fingerprint was intentionally refreshed for that repair; it is not preserved
from the earlier connection-only slice. A later differential run over the whole
body repaired the smooth normal of triangle (0, 1, 3) and the height addition
order; see [the cell conversion notes](#terrain-cell-conversion). Unmasked
exception behavior still needs independent validation.

## Terrain construction and rendering connections

Terrain now calls eight existing implementations through their canonical
declarations. No provider body changed.

| Former declaration | Existing implementation | Retail entry / complete bytes |
| --- | --- | --- |
| `GetIdentityMatrix(TerrainMatrix*)` | `IdentityMatrix()` | `0x4a1410` / 71 |
| `TerrainColorMapper` constructor | `ColorMapper` constructor | `0x4ddf40` / 689 |
| `TerrainColorMapper::GetColors` | `ColorMapper::GetColors` | `0x4de270` / 4 |
| `TerrainGridBlock` constructor | `GridBaseBlock` constructor | `0x47dc20` / 382 |
| `TerrainShutdownObject` constructor | `DrawableGridNodeSharedTextures` constructor | `0x47c880` / 176 |
| `TerrainShutdownObject::DrawVisible` | `DrawableGridNode::DrawVisible` | `0x480900` / 23 |
| `TerrainShutdownObject::DrawVisibleWithDetail` | `DrawableGridNode::DrawVisibleWithDetail` | `0x480920` / 26 |
| `TerrainShutdownObject::Shutdown` | `DrawableGridNode::ReleaseVertexBuffers` | `0x47edb0` / 441 |

### Identity and call boundaries

The loader's allocations retain sizes `0x18b10`, `0xd50` and `0x5c`, their
original debug source lines, and all stack arguments. ColorMapper's constructor
installs vtable `0x557658`; its primary BaseObject base and RGB entries at `+0x10`
agree with the loader's stored palette pointer and 256-entry palette copy.
GridBaseBlock's three streamed arrays and base-height member account for the
complete `0xd50` allocation. Its constructor takes the same stream already used
by Terrain's canonical Read/Seek/Tell calls.

The shared-texture constructor installs vtable `0x553e54`. Retail RTTI puts
DrawableGridNode and GridNode at offset zero. The stored height-field pointer
therefore supplies the primary receiver for drawing and recursive buffer release.
The eleven constructor arguments retain the stream, host, null parent, Terrain
pointer, dimensions, indices and bounds pointers in their original order.
The detail texture remains the same 32-bit argument in DrawVisibleWithDetail's
currently provisional integer parameter. The TerrainShutdownObject view is retired:
Terrain::heightField is now the GridNode root itself (docs/NAMING.md).

The identity helper returns a 64-byte Matrix4 by value through VC6's hidden
output argument. The Terrain constructor now expresses that return convention
using the canonical helper and a Matrix4 view of its 64-byte matrix storage.
The complete caller still matches all 370 bytes, including its copy from the
returned pointer. Matrix names and complete original source ownership remain
inferences as documented in MatrixUtil.h.

### Validation

The extended `tests/test_terrain_connections.py` checks all eight complete
providers strictly, ten direct caller sites against retail, and the existing
190 strict terrain/dependency cases. The layout fixture checks allocation sizes,
palette offset, stream fields, grid level/shift offsets and matrix extent.
Retail RTTI checks cover ColorMapper's BaseObject base and the shared node's
DrawableGridNode/GridNode bases, all at offset zero.

Terrain's complete constructor (370 bytes), render slot (3,173 bytes) and
destructor (441 bytes) retain strict matches. Load remains nonexact: its complete
2,117-byte candidate, all exception sections and relocation destinations are
unchanged under four external-name substitutions. Its named-relocation
fingerprint changes for those names; this is not promotion of the loader to a
retail-byte match.

The private object audit preserves all 85 Terrain nondebug sections and 517
relocations. Across the combined terrain and bike-modifier changes, all 210
previous production objects retain their 10,447 sections and 45,217 relocations
under the fourteen verified external renames. This is before/after preservation,
not proof that every production object matches retail.

Before the game linked, the isolated real link compiled 210/210 translation
units and reduced unresolved names from 447 to 439, removing exactly these eight
with no additions. This does not establish live terrain loading, rendering or
racing.

```powershell
$env:PYTHONPATH='.'
$env:VC6_ROOT=(Resolve-Path work/vc6sp3-disc).Path
$env:MCM2_EXE=(Resolve-Path work/game/mcm2.exe).Path
python tests/test_terrain_connections.py
python tests/test_terrain_connections.py
python tools/build_game.py -j6
```

## Terrain query caller connections

Nine translation units now call the existing `Terrain::QueryGround` through
its canonical declaration instead of five unresolved provisional method names.
The complete caller bodies retain their instructions and argument order; the
change replaces the external COFF destination names at 23 call sites.

| Consumer | Calls |
|---|---:|
| FollowCamera slot 47 | 1 |
| VehicleCamera slots 35 and 68 | 2 |
| KrustyBikeCamera slot 52 | 1 |
| AuralScape tick | 1 |
| EcoSystem authored placement | 1 |
| RunwayLights tick | 5 |
| Placement square clamp | 4 |
| BikeRace track drawing | 6 |
| FollowCamera tick candidate | 2 |

Each retail call targets `0x00507c10`. The receiver is the primary Terrain
pointer; explicit boundary casts preserve its address. The existing vector
views retain their separate declarations and three-float layouts. The first
argument is writable position storage; the second is an optional normal
output, followed by the flat-shading integer and optional material-byte output.
AuralScape now passes its material pointer directly instead of casting it to
an integer. All four arguments occupy the same stack slots as before.

Terrain and EcoSystem previously declared `GroundFogableObject` independently.
Their identical four-byte declaration now lives in one header so the actual
Terrain declaration can be included by EcoSystem. Both primary RTTI hierarchies
identify this nonpolymorphic base at `+0x2c`; its complete nine-byte constructor
at `0x004aae20` stores one zero word. The field's semantic role remains
provisional. Other partial views and class ownership claims are unchanged.

### Evidence and limits

`tests/test_terrain_connections.py` checks both RTTI hierarchies, the
constructor bytes, native layouts, all 23 retail call destinations and COFF
imports, and **289 strict caller comparisons**. It also pins the complete
3,255-byte QueryGround candidate and its named relocations. That provider
remains nonexact; this connection does not establish correct terrain behavior
or a functioning source-built game.
The original connection-only slice preserved a 3,321-byte provider with a
truncating cell conversion. A separate [conversion repair](#terrain-cell-conversion)
now passes 278,411 native cases through the first cell request and refreshes
that fingerprint. Full interpolation and unmasked exceptions remain unverified.
The separate FollowCamera tick regression continues to script the terrain
boundary, now through the canonical method signature.

The private `work/game-build/ground19-objects.json` comparison preserves every
non-debug section and relocation across all nine callers under the five
explicit external-name substitutions. Defined local targets are compared by
section and offset. This includes partial candidate bodies, not only registered
strict functions. No provider code, runtime dispatch shim or linker alias is
introduced.
The shared header renumbers Load's compiler-generated EH target from `$L4894`
to `$L4895` at relocation offset 3. Its target section and offset, and every
instruction byte, remain unchanged. The named fingerprint was refreshed only
after the complete object comparison verified that identity.

Before the game linked, the isolated real build `build-pyjmj3h2` compiled
**204/204 translation units** and removed exactly those five unresolved names:
**492 to 487**, with none added. This does not establish actual terrain loading,
normals/materials or camera/audio/placement integration.

```powershell
$env:PYTHONPATH = '.'
$env:VC6_ROOT = (Resolve-Path work/vc6sp3-disc).Path
$env:MCM2_EXE = (Resolve-Path work/game/mcm2.exe).Path
python tests/test_terrain_connections.py -v
```

## Terrain and collision-tree sampling providers

Terrain's cell query now calls the existing GridNode corner sampler, vector
dot product and triangle-normal providers. Both collision-tree builders use
the same triangle-normal declaration. These connections replace four missing
call-view names while preserving every instruction and relocation addend in
the complete caller objects.

| Existing provider | Retail VA | Complete strict extent |
| --- | --- | --- |
| `GridNode::GetCellCorners` | `0x00483910` | 1067 bytes |
| `Vec3DotCall` (QueryGround: `TerrainDotInline`, through TerrainNormalize) | `0x0040ae30` | 29 bytes |
| `TriangleNormal` | `0x004a11e0` | 281 bytes |

Terrain's loader constructs DrawableGridNodeSharedTextures, whose retail RTTI
places GridNode at primary offset zero. The existing height-field pointer is
passed unchanged to GetCellCorners. Its five stack arguments are the two cell
indices and three output arrays. The provider returns an integer; QueryGround
continues to ignore it. heightField is the GridNode root, so the call needs no view.

The terrain code uses the shared Vec3 (TerrainVec3, which GridVec3 had folded into,
was folded into Vec3 in turn). TreeVec3, Vector3 and Vec3 retain
their separate layouts and inline arithmetic. All are three consecutive floats. Explicit boundary
casts preserve the original pointers, including null normal outputs.
MatrixUtil and Griddraw declarations introduce no additional dynamic
initializers in either caller. Original type names remain unproven.

The private `terrain-math-round21-preservation.json` report preserves **125
complete nondebug sections and 785 relocations** across Terrain.cpp and
BoundingBoxTreeBuild.cpp under the four external-name substitutions. Local
targets retain their section identity and offset. This includes the entire
**3587-byte nonexact QueryGround** and **2117-byte nonexact Load**. Load's EH
label changes from `$L4924` to `$L5863`, both section 29 at offset 182; named
fingerprints are refreshed only after verifying that identity.

Real build `build-sn4odjja` compiles **207/207 units** and removes exactly those
four names: **475 to 471**, with none added.

### Missing in-place scale operators

`src/krusty2/VectorScaleAssign.cpp` supplies the two existing out-of-line
call signatures used by Bike steering and Terrain's segment-hit conversion.
Both complete **33-byte** bodies match `0x0040ae00`. They multiply each float
component in place and return the receiver reference, preserving the thiscall
receiver and four-byte scalar argument. There are no wrappers, linker aliases
or dynamic initializers.

The source grouping and Bike/Terrain call-view names remain provisional.
Identity rests on the three decoded Bike steering calls and Terrain's decoded
segment-hit call, their input/output behavior and complete provider matches;
the shared retail address alone does not establish an original class identity.
Bike's unchanged declaration now lives in a shared header. All **242 nondebug
sections and 1089 relocations** in its object remain identical.

After the garage shadow connections, real build `build-l99te5t5` compiles
**208/208 units** and removes only these two names: **464 to 462**.

### Native evidence and limits

`tests/test_terrain_connections.py` passes **51 strict provider/BVH
comparisons**, decoded caller checks, retail RTTI and native layout assertions.
It links the actual complete GridNode and VectorScaleAssign production objects
into its native fixture. Reference methods execute unpatched. The sampler has
no scripted callees; its unexercised segment virtual fails immediately.

The **69,699 sampler cases** cover leaves, two levels of descent, missing child
tables/entries, positive upper-bound clamping, optional output arrays, signed
normal bytes, relief/height scales and full storage preservation. Four x87
rounding modes and three precision modes include zero, subnormal, infinity
and NaN scales. Return values, access-fault details, control words and sticky
flags are compared. Independent expectations check corner order, heights,
surface values and missing-cell defaults. Retail's missing-cell branch writes
through a null surface output; that existing fault is retained and checked.
Arbitrary negative child indices and unmasked FP traps are outside this proof.

The **48,792 scale comparisons** exercise both actual providers with edge and
deterministic raw float patterns under all rounding/precision modes. They
compare surrounding storage, returned receiver pointers and FP state; an
independent ordinary scaling example also checks both definitions.

The existing **278,411 first-cell conversion cases** still pass through the
canonical sampler signature, with production/extracted body identity checked.
Neither regression executes the complete QueryGround interpolation pipeline.
Full interpolation, normals/material selection, actual terrain loading and
rendering still require validation. The executable continues to fail its link.

```powershell
$env:VC6_ROOT = (Resolve-Path work/vc6sp3-disc).Path
$env:MCM2_EXE = (Resolve-Path work/game/mcm2.exe).Path
$env:PYTHONPATH = '.'
python -m unittest discover -s tests -p test_terrain_connections.py -v
```

## Terrain texture construction

Terrain's loader and pooled-surface allocator now construct the existing
`PCTextureMap` and `ManagedTexture` classes and register managed textures
through `ManagedTextureGroup::AddTexture`. These replace three unresolved
constructor/method names belonging to provisional terrain views.

| Provider | Retail address | Complete strict bytes |
|---|---:|---:|
| `PCTextureMap(TextureMapManager*, int)` | `0x004c5f00` | 46 |
| `ManagedTexture(TextureMapManager*)` | `0x00510500` | 123 |
| `ManagedTextureGroup::AddTexture(ManagedTexture*)` | `0x0050c6c0` | 145 |

All three implementations already exist in canonical source. This change
adds no provider bodies or aliases. Allocation expressions use the complete
canonical classes; explicit casts retain Terrain's partial surface view for
its existing virtual calls. No shared header, vtable, inheritance declaration
or virtual-call signature changes.

### Identity and call boundary

The PCTextureMap constructor writes vtable `0x00555fec`, whose COL at
`0x0055e440` identifies PCTextureMap, TextureMap and BaseObject at offset zero.
The ManagedTexture constructor writes `0x00558430`; COL `0x0055f4c8` adds
ManagedTexture above the same chain, also at offset zero. Native VC6 checks
the canonical and provisional sizes, `0x80` and `0xbc`, and the common
average-color and texture-surface fields at `0x3c` and `0x74`.

The complete retail `Terrain::AcquireOwnedObject` (`0x00505600`, 455 bytes)
and `Terrain::Load` (`0x005059d0`, 2,116 bytes) each allocate both sizes and
call the corresponding constructors. Each calls `0x0050c6c0` once for the
managed branch. They pass the original manager pointer and unchanged group
receiver/texture pointer. Constructor results need no base adjustment.

`TerrainSurfaceDesc` remains a partial view of the 24-byte texture choice:
its manager and registry at offsets zero and four correspond to
`TextureContext::manager` and `opaqueGroup`. Terrain copies that
registry pointer to its `+0x38` field. ManagedTextureGroup's own RTTI
(`0x0055f418`, vtable `0x005583c0`) identifies its BaseObject base at offset
zero. Its actual AddTexture implementation manages the texture list, shares
the first 8-bit palette with cache pages, stores the current frame, and sets
the texture's `+0x90` group pointer. The connection preserves that complete
provider and its existing dependencies. Semantic names and the incomplete
terrain views do not become complete original source declarations.

### Validation

`tests/test_terrain_connections.py` decodes the retail COLs, base
descriptors, constructor vptr writes and both callers' allocation/call
sequences. It compiles the native layouts, checks all three actual COFF
providers/imports, and preserves **106 strict caller/provider comparisons**.
The existing terrain regression also passes all 190 comparisons.

Private before/after objects preserve all **116 non-debug sections and 587
relocations** across Terrain.cpp (TerrainSupport.cpp merged in). Section bytes,
relocation sites/types/addends and destinations remain identical under the
three explicit external-name substitutions; compiler-local targets are
compared by section and offset. This includes complete partial functions:
the 2,117-byte Load candidate and then-3,321-byte QueryGround candidate are
unchanged by these connections, without being claimed as retail matches.
The subsequent [cell-conversion repair](#terrain-cell-conversion) intentionally
changes QueryGround and refreshes its fingerprint. Load's retained named
relocation fingerprint changes only to reflect the canonical provider names.
Private evidence is in `work/game-build/texture-round18-preservation.json`,
`texture-renames.json` and `check_texture_objects.py`.

Before the game linked, the isolated real build `build-pcc4h93e` compiled all
202 translation units and removed exactly these three unresolved names:
**503 → 500**, with none added. These checks establish the narrow construction
and registration connections, not actual DirectDraw surfaces, resource lifetime
or rendered terrain.

```powershell
$env:PYTHONPATH = '.'
$env:VC6_ROOT = (Resolve-Path work/vc6sp3-disc).Path
$env:MCM2_EXE = (Resolve-Path work/game/mcm2.exe).Path
python -m unittest discover -s tests -p test_terrain_connections.py -v
```

## Terrain cell conversion

Terrain::QueryGround now selects cells using the active x87 rounding mode.
The old integer cast truncated: with nearest rounding, a scaled coordinate of
1.25 became cell zero instead of retail's cell one. Retail subtracts 0.5,
stores binary32, then executes signed 32-bit FISTP at `0x00507c86` and
`0x00507ca0`. The source repair preserves that cell-selection behavior under
masked floating-point exceptions; it does not establish full ground sampling.

The ordinary C++ helper decodes the stored float and applies nearest/ties-even,
downward, upward or toward-zero rounding. It handles signed zero, subnormal
values, signed 32-bit overflow and NaNs. A volatile signed 64-bit conversion
through the authentic CRT supplies the sticky exception flags; a quiet NaN
supplies invalid for values outside the signed 32-bit range. The control word
is restored by the CRT. Unmasked exception timing and restoration on a trap
remain unverified.

Private VC6 `/QIfist` calibration emitted a 64-bit FISTP for ordinary integer
casts, including pointer and volatile variants. Its 32-bit overflow behavior
differs from retail, so that flag was not adopted. No assembly, copied code or
retail dispatch is used in production.

### Native evidence and limits

`tests/test_terrain_cell_conversion.py` passes **278,411 native cases** against
the hash-pinned retail image. It checks all four rounding modes and three x87
precision modes, six scale factors, edge values and 200,000 deterministic
raw-bit inputs. Cases include boundary neighbors, ties, subnormals, infinities,
NaNs and signed 32-bit limits, optional normals and absent height fields.
Independent expected outcomes protect the 1.25 regression, tie-to-even cases
and positive-infinity rejection.

The fixture executes the actual complete compiled QueryGround and helper
bodies, requiring their bytes and named relocations to equal those extracted
from the production object. It compares state, the requested cell indices,
normal request, floating-point status and control word. Its first
GetCellCorners callback stops execution before interpolation. Later helpers
fail immediately if reached.

The rest of the body was then checked by a separate differential run (unicorn,
in a local `work/` harness; not a committed fixture). It runs retail 0x00507c10
and the compiled candidate inside the retail image. GetCellCorners is the same
deterministic stub in both runs; TriangleNormal, the dot helper, FastInvSqrt and
`__ftol` are retail's, with the fast-math tables built by retail's
initializers. 6000 cases cover ties, diagonals, huge and special coordinates,
optional outputs and every x87 rounding and precision mode. It found two
behavior differences, both now repaired:

- In the smooth-shaded even triangle (0, 1, 3), retail blends the normals of
  corners 0, 1 and **2** (0x0050848c reads `n[2]` at ebp-0x98 with `w[2]` at
  ebp-0x50). The dead flat-shaded blend of the same triangle keeps 0, 1, 3.
- Retail computes each height as `(base + slope_x) + slope_z`. VC6 compiles
  one `a + b + c` expression to `(b + c) + a`, so the candidate's heights
  could differ in the last bit. Each branch now names the partial sum.

Before the repairs 431 of the 6000 cases differed. Afterwards position,
normal, surface byte, GetCellCorners arguments, stack,
callee-saved registers, x87 status flags and control word are bit-identical
in all 6000 cases. Unmasked exceptions remain unverified.

QueryGround remains nonexact: **3544 emitted bytes** against **2963 retail
bytes**, plus a **370-byte** local conversion helper without a claimed retail
identity. The former candidates were 3321, 3255 and 3587 bytes. The body keeps
retail's dead smooth-normal store in the even (0,1,3) flat-shaded branch
(0x005082f6..0x0050843a), which retail computes and then overwrites with the
face normal. The linked score is 0.899 (995/970 instructions; it was 0.864
before the two repairs). Unresolved helper bindings
prevent a complete strict comparison. Its non-gating relocation-masked score
changes from 65/2711 to 54/2707 matching positions; this is an intentional
behavior repair, not a byte-preservation claim for that partial function.
All 22 previously strict Terrain targets remain strict.

Load's 2117-byte body is also unchanged. The additional local helper renumbers
its EH relocation target from `$L4895` to `$L4924`, both section 29 at offset
182. The complete object comparison confirms identical bytes and relocation
destinations before the named fingerprint is refreshed. The affected terrain
regression passes on rerun. Subsequent [sampling-provider connections](#terrain-and-collision-tree-sampling-providers)
preserve both bodies, refreshing named fingerprints for canonical callees and
Load's next compiler-local EH label.

The adjacent GroundFogableObject constructor now has a canonical source
definition at the confirmed `0x004aae20`: its complete **nine bytes** are strict
exact. Terrain and EcoSystem retain the shared four-byte base at `+0x2c`.
The field name remains provisional. GUIManager.cpp defines the constructor,
before the class's only other method, FogVertices (`GroundFogableObject.cpp`
until W4 U5); that unit is provisional too, since `0x004aae20` is an
identical-code fold outside any unit's span. The
isolated real build `build-5te86usb` compiles **206/206 units**, removing only
that missing constructor: **477 to 476**, with no new unresolved names.

```powershell
$env:PYTHONPATH = '.'
$env:VC6_ROOT = (Resolve-Path work/vc6sp3-disc).Path
$env:MCM2_EXE = (Resolve-Path work/game/mcm2.exe).Path
python tests/test_terrain_cell_conversion.py -v
```
