# Texmap.cpp and TextureCache.cpp

**Texmap.cpp** (`0x0050a3a0..0x0050ac2f`, `src/krusty2/Texmap.cpp`)
is fully matched: 13 functions. The unit opens with its four kVec3
`$E` pairs; Terrain.cpp's last function ends at `0x0050a392`. Its
`__FILE__` literal at `0x00574b0c` has xrefs `0x0050a6bc..0x0050ab10`, and
TextService.cpp starts at `0x0050ac30`. All 13 functions are calibration
cases (config/calibration_cases.json), the eight `$E` and the 1442-byte texture
loader `0x0050a590` among them. The loader needs one `goto failed`
([TerrainLoadTexture](#terrainloadtexture)).

**TextureCache.cpp** (`0x0050bed0..`, at least `0x0050f69f`; `__FILE__`
`0x00574b84`): every function in the range is already a calibration case
except three near misses. They are the two repacks `0x0050c960` and
`0x0050dad0`, and CacheTexture `0x005102d0`. CacheTexture (`0x0050f6a0..0x005104fb`)
and ManagedTexture (`0x00510500..0x005109bc`) belong to this unit too; a
later unit move merges their files into TextureCache.cpp
([TEXTUREMAPMANAGER](TEXTUREMAPMANAGER.md#managedtexture)).

## Fields

TextureMap's `statePairs` holds four render-state pairs; that length is not
established.

## Functions

### TerrainLoadTexture

`0x0050a590` (1442 bytes), exact. The failed header reads and the failed
palette-name allocation share retail's single `return 0` with the failed
name read, which takes one `goto failed`. Texmap.cpp tags it
`//! codegen`.

## Shared texture-loader declaration

`src/krusty2/TextureLoader.h` declares the existing `TerrainLoadTexture`
provider in `Texmap.cpp`: `0x0050a590`, 1442 bytes. The function name is
provisional. Its decoded implementation and complete relocation-resolved
VC6 match establish the shared call destination; this change adds no loader
body or claim about original translation-unit ownership.

Seven translation units now import this one declaration: SoultreeMaterial,
BikeNumberPainter, FontTexture, TrackOverlay, EcoSystem, Particles and Terrain.
Their previous signatures produced five unresolved decorated names despite
calling the same retail address. Canonical and retained sample binding keys
now use the provider's signature, including `Palette8*` and
`TextureContext*`.

`TextureContext` is defined beside the loader in `TextureLoader.h`.
SoultreeMaterial keeps one at +0x74 (it was the identical six-word
`SoultreeTextureOptions` view) and passes it to the loader directly; the
compile-time fixture checks the struct offsets and the material member.
FontTexture retains its integer-valued options parameter and explicitly
converts those bits at the boundary. EcoSystem, Particles and Terrain retain
their provisional texture return views with explicit conversions. These
connections do not establish complete class identity or layout for those views.

The adjacent motion connection replaces the former `SceneItem` declaration
with `SoultreeMaterial`, supplying three more existing provider names. The
[material evidence](SOULTREEMATERIAL.md) records the caller's allocation and
direct-call addresses. No wrappers, new implementations or allocator changes
are involved.

`tests/test_texture_loader_connections.py` compiles the actual providers and
callers using VC6 SP3, inspects their COFF definitions/imports, checks the
retail allocation and three call destinations, and verifies 236 complete
calibration bodies plus 55 exact physics targets with resolved relocations.
The fixture also asserts `sizeof(SoultreeMaterial) == 0xd0`. The two existing
partial Terrain functions remain outside the required exact set. These checks
prove the declarations connect the existing implementation while retaining
the checked complete bodies; they do not exercise graphics hardware or gameplay.

The calibration set includes all 51 SceneManager bodies. Its complete material
class include is placed with the texture-accounting functions that use it;
earlier light parsing has no material dependency. This declaration order
preserves all 2102 bytes of ReadLight (`0x004eb570`) under VC6 after the loader
overloads were consolidated, without changing that function's body.

Reproduce in PowerShell:

```powershell
$env:VC6_ROOT = (Resolve-Path work/vc6sp3-disc).Path
$env:MCM2_EXE = (Resolve-Path work/game/mcm2.exe).Path
python -m unittest discover -s tests -p test_texture_loader_connections.py -v
```
