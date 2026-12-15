# Terrain.cpp

`src/krusty2/Terrain.cpp` and `Terrain.h`: the terrain, a height field loaded
from a .TRN file, drawn with a base texture and a detail texture, and the
ground queries (QueryGround, CastSegment). The unit's `__FILE__` evidence,
bracket and bases are in
[ORIGINAL_UNITS.md](ORIGINAL_UNITS.md#physics-unit-evidence), and its
definition and data order in
[ORIGINAL_UNITS.md](ORIGINAL_UNITS.md#definition-order). The quality tables
that Load selects belong to the next unit, `TerrainQualityState.cpp`
([TERRAIN_QUALITY_STORAGE.md](TERRAIN_QUALITY_STORAGE.md), which also has
the tables' layout and selector). The file statics open the unit and the
vector set's initializers close it ([Data](#data),
[INITIALIZERS.md](INITIALIZERS.md)); the vectors' header type is unknown,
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
  ([ORIGINAL_UNITS.md](ORIGINAL_UNITS.md#directx-interfaces)).
- The two `AgeManager` members are AgeManagers: they use its constructor,
  destructor and layout.
- `TerrainStream` is the file stream (FileStream, TextureMap.h): the call
  targets are tier 1 (Seek `0x00461340`, Read `0x00461640`), the names tier 3.
- `TerrainSurfaceBase` and `TerrainSurface` are views of PCTextureMap and
  ManagedTexture, and `TerrainSurfaceRegistry` of ManagedTextureGroup
  ([TERRAIN_TEXTURE_CONNECTIONS.md](TERRAIN_TEXTURE_CONNECTIONS.md)).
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
  ([FROZEN_CAMERA_CONNECTIONS.md](FROZEN_CAMERA_CONNECTIONS.md),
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
[FAR_MISS_TRIAGE.md](FAR_MISS_TRIAGE.md) holds the triage and
[NONEXACT.md](NONEXACT.md#terraincpp) the census's reason.

### Render3D

`0x00506220`. Retail reads `renderContext` again at every use. With a cached
local, or an inline accessor, VC6 does not share the tail of the single-pass
branch with the detail pass. Its two tick loads before the "Total" sum are a
scheduling tie-break that depends on the declarations before it
([VC6_OPERAND_ORDER.md](VC6_OPERAND_ORDER.md)): the function is exact with the
destructor at its retail place after SelectQuality, not before Render3D, and
with FloatToIntFistp.h included after it
([INLINE_ASM_FLOATTOINT.md](INLINE_ASM_FLOATTOINT.md#second-round-the-other-18-functions)).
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
caller's own size ([VC6_INLINE_BUDGET.md](VC6_INLINE_BUDGET.md)). Retail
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
([INLINE_ASM_FLOATTOINT.md](INLINE_ASM_FLOATTOINT.md#second-round-the-other-18-functions),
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
[FAR_MISS_TRIAGE.md](FAR_MISS_TRIAGE.md).

### QueryGround

`0x00507c10`. Not exact: 2934/2963, every instruction aligned. Left: v and
heights trade frame slots. The shapes the bytes single out and the forms tried
are in [FAR_MISS_TRIAGE.md](FAR_MISS_TRIAGE.md); the rounding helper is in
[INLINE_ASM_FLOATTOINT.md](INLINE_ASM_FLOATTOINT.md). Two retail behaviours
look like slips, and the source keeps both
([TERRAIN_CELL_CONVERSION.md](TERRAIN_CELL_CONVERSION.md#native-evidence-and-limits)):
the smooth normal of triangle (0, 1, 3) blends corners 0, 1 and 2, and its
flat-shaded branch first stores the smooth blend of 0, 1 and 3, then overwrites
it. Each height is `(base + slope_x) + slope_z`, so each branch names the
partial sum `h`: VC6 compiles one `a + b + c` expression to `(b + c) + a`.

### GetHeightRange

`0x00508970`, after OnControlPress: the last function before the vector
set. It has no external relocations; it writes the height field's lowest
and highest heights times the cell size through whichever pointer is not
null and pops eight bytes. All 41 bytes match.
