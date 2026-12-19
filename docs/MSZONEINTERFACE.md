# MSZoneInterface.cpp: the shared TrackGame pointer

Retail `0x0056e26c` contains a pointer initialized to the singleton at
`0x006851a0`. `MSZoneInterface.cpp` supplies that storage as
`TrackGame* LpGame = &g_TrackGameInstance`; its bindings record both
addresses. The initializer at `0x004aa7c0` constructs the singleton through
`0x00520870` and registers destruction through `0x00521ae0`.
These addresses and pointer behavior are confirmed. The original translation
unit ownership of the pointer definition is not established.

Fourteen provisional views previously declared different C++ extern names or
types for this same address. ProjectedShadow.cpp calls
`LpGame->GetRegistryFlag` (the ShadowSettings view is retired);
SurfaceMap.cpp casts it to `Game`. The other callers read the complete
`TrackGame` class (see below), whose Game and PCGame bases already declare
every offset they use. There is one supplied pointer, with no
additional pointer copies, reference aliases, or cached view pointers.
This consolidates storage identity; it does not establish the complete
TrackGame layout or promote these local types to confirmed class identities.

| Former declaration | Retained provisional view |
| --- | --- |
| `g_Bike_0056e26c` | none: Bike.cpp reads `LpGame->frameTime` (`Game::frameTime`, +0x2f0) |
| `g_collisionGameContext` | none: reads `Game::childRoot` (+0x34) through `TrackGame` |
| `g_gridGameSettings` | none: Griddraw.cpp reads `Game::bladeRenderer` (+0x2d0) and `PCGame::minFilter`/`mipFilter` (+0x550/+0x554) |
| `g_kbGame` | none: KrustyBike reads `TrackGame` (the KbGame view was retired) |
| `g_gameContext` | none: the particle code reads `Game::paused` (+0x1c4); the old `hidden` word is `Game::bladeRenderer` (+0x2d0) |
| `g_0056e26c` | none: SoulTreePhysics.cpp reads `TrackGame::sceneObject` (+0x574) |
| `g_soultreeStats` | none: SoultreeQuadTreeRenderer.cpp reads `Game::debugOverlay` (+0x38) and `Game::testKey` (+0x2d4 bit 2) |
| `g_terrainGame` | none: Terrain.cpp reads `Game::display` (+0x0c), `debugOverlay` (+0x38), `bladeRenderer` (+0x2d0), `testKey` (+0x2d4 bit 2) and `PCGame::magFilter`/`minFilter`/`mipFilter` (+0x54c..+0x554), and calls `GetRegistryInt`/`SetRegistryInt` (slots 20/25) |
| `g_profiler` | none: VisibilityQuadTree.cpp reads `Game::debugOverlay` (+0x38) |
| `LpGame` in EcoSystem | none: reads `TrackGame` (the view was removed) |
| `g_pGame` | none: SurfaceMap.cpp casts `LpGame` to `Game` (the SurfaceGame view was retired) |
| `g_pShadowSettings` | none: ProjectedShadow.cpp calls `Game::GetRegistryFlag` (slot 22; the ShadowSettings view was retired) |
| `g_BikeAIGame_0056e26c` | none: reads `TrackGame` (the view was removed) |
| `g_UnknownKrustyGame56e26c` | none: Krusty3DObjects.cpp reads `TrackGame` (the CueTrackGameView view was retired) |

Canonical and sample binding files bind `?LpGame@@3PAVTrackGame@@A` to `0x0056e26c`.

The terrain, grid, soultree and visibility views named only offsets that
Game, PCGame and TrackGame already declare, so no member was added. Retail
loads `[0x0056e26c]` and then reads, with the same width:

- `+0x2d0` dword: Terrain::Load `0x00505a2a`, Terrain::Render3D `0x00506280`,
  `0x0050661e`, DrawableGridNode `0x00480cc9`, `0x00480fb9`.
- `+0x2d4` byte, mask 4: Terrain::Render3D `0x005069fb` (`test byte ptr`),
  SoultreeQuadTreeRenderer slot 23 `0x005048d9`.
- `+0x0c` and `+0x38` dwords: Render3D `0x00506299`, `0x00506a08`;
  SoultreeQuadTreeRenderer slot 14 `0x00504578`; VisibilityQuadTree
  PrepareGeometry `0x0052ef9d`.
- `+0x54c/+0x550/+0x554` dwords: Render3D `0x0050666f`..`0x005066e9`;
  DrawableGridNode `0x004810cf`, `0x004810ea`.
- `+0x574` dword: the slot 40 loaders `0x00503b68`, `0x00503fdc`.
- vtable `+0x50`/`+0x64` (slots 20 and 25): Render3D `0x005062c3`, `0x00506411`.

Every object of the game build is identical before and after, apart from
renumbered compiler `$T`/`$L` labels. Including `TrackGame.h` changes the
order in which SoulTreePhysics.obj emits its vtordisp and deleting-destructor
thunk COMDATs, so the linked build places SoultreePhysicsObject's two
`$4` thunks before SoultreePhysicsCharacter's (retail order: `0x00504260`,
`0x00504270`, then `0x005042e0`..`0x00504350`); each body is unchanged.

`TrackGameGlobal.h` provides the forward declaration used by the local views.
`TrackGame.h` retains its original, identically typed extern declaration after
the complete class. Declaration order affects VC6 register allocation:
introducing the forward declaration into that header changed
`ManagedTextureGroup::DrawSelection` from its exact 1834-byte body to 1838
bytes. Keeping the original declaration restores the exact body. Explicit
casts also preserve instruction scheduling that a templated accessor changed
in several callers.

ManagedTextureGroup now reads only the canonical Game base through
`Game.h` and `TrackGameGlobal.h`. Retail TrackGame COL `0x0055f8e0` and
hierarchy `0x0055f8d0` record PCGame and Game with `mdisp=0`, `pdisp=-1`;
there is no base adjustment. RepackPages reads TestKey at `+0x2d4`, mask 4
(`0x0050c8c8`), and display at `+0x0c` (`0x0050c936`). The native shared-pointer
regression checks the full declaration's base conversion and these field
locations. All 15 ManagedTextureGroup calibration cases remain strict with
its prior helper order; see [declaration-order evidence](compiler/OPERAND_ORDER.md).

## Shared header definitions

The game headers and the krusty2 physics headers, all now in
`src/krusty2`, used to define four classes twice, so a file could not
include `TrackGame.h` together with the krusty2 tree. Each now has one
definition:

| Class | Definition | Included by |
| --- | --- | --- |
| `Matrix4` | `src/krusty2/Matrix4.h` (the `_11.._44` union with `m[4][4]` and `operator()`) | `MatrixUtil.h`, krusty2 `Math3D.h` |
| `MemTagStack` | `src/krusty2/MemTag.h` | krusty2 `core/MemTag.h` |
| `Character`, `D3DIMSoultreeCharacter` | `src/krusty2/D3DIMSoultreeCharacter.h` | `EventManager.h` |

`TrackGame.h` forward-declares `EventManager`. The files that use its members
include `EventManager.h` themselves. `D3DIMSoultreeCharacter.h` no longer
includes `Math3D.h`, because that header's per-TU `Vec3` constants collide
with the reconstructed tree's.

BikeAI.cpp (`src/krusty2/BikeAI.cpp`, formerly the BikeAI sample) includes
`TrackGame.h`. It reads `mode.raceSettings.eventType`,
`mode.raceSettings.treeCollision`, `mode.raceSettings.raceMode`,
`mode.difficulty` and `childRoot` without casts. 0x0040eca0 rose from 1218 to
1432 strict bytes and from 3402 to 3731 aligned instructions. Its other rows
are unchanged.

Two exact functions are declaration-count tie-breaks and moved with these header
changes (docs/compiler/OPERAND_ORDER.md section 2.3). Defining a neighbouring
function at its retail position restored both:

- Terrain slot 14 (`0x00506220`): `~Terrain` now follows SelectQuality.
- `ManagedTextureGroup::DrawSelection` (`0x0050ef70`): `FitTexturesToBudget`
  now precedes the comparators.

## Validation

A comparison of all 21 directly changed translation units covered 507
registered target checks and preserved all 467 that were already strict
matches, including relocation destinations. The existing calibration and
physics suites check their canonical and partial callers against retail;
shared-header dependents also require the full calibration gate.

`tests/test_trackgame_global.py` compiles three independent native VC6
translation units. The two reader/writer units both use the complete `TrackGame`
class (`Game::bladeRenderer`), as EcoSystem.cpp and the particle code read it. Their COFF files import
the same canonical external pointer. The executable checks cross-view writes
at offset `0x2d0`, switches the shared pointer between two backing buffers,
and verifies both readers observe each reassignment. This fixture owns
validation-only storage; it does not construct a TrackGame or demonstrate
game startup.

```powershell
$env:VC6_ROOT = 'C:\path\to\vc6sp3'
python -m unittest discover -s tests -p test_trackgame_global.py -v
```

## Startup and background default methods

Two missing definitions now reproduce their complete retail bodies under
authentic VC6 SP3. MSZoneInterface.cpp defines the constructor ahead of
MSZoneInterface's methods (`ZoneInterfaceLifetime.cpp` until W4 U5), and
BackgroundImage.cpp defines the hook with the class's other methods, before
RenderPre3D (`BackgroundImageHooks.cpp` until W4 U5); both units are
provisional, the class's unit. Their shared retail addresses do not identify
them with unrelated classes using the same code.

| Definition | Retail body | Independent identity evidence |
|---|---|---|
| `MSZoneInterfaceBase` constructor | `0x004676a0`, 16 bytes | `TrackGame::CreateGameObjects` allocation and constructor call, followed by storage at `TrackGame+0x3410` |
| `BackgroundImage::DrawBackground` | `0x004627f0`, 8 bytes | Primary vtable `0x005506d8`, slot 27; `RenderPre3D` passes the off-screen or render-target surface |

The constructor moves `this` to its return register, clears DWORDs at offsets
zero and four, and returns. These are the DirectPlay and lobby pointers later
assigned by `SetDirectPlay`. It leaves every other field untouched. The
provisional class name remains unchanged; the folded address also implements
unrelated constructors and supplies no additional type or ownership evidence.

The background hook returns one and pops its four-byte argument. It accesses
neither the object nor the surface. This is the actual default method recorded
in the vtable, rather than invented surface-copy behavior. RTTI independently
places `GameObject` at offset zero. `RenderPre3D` calls slot `0x6c` with the
background receiver and either its `+0x3c` surface or the render target's
`+0x48` surface. Derived overrides remain ordinary virtual dispatch.

`tests/test_startup_default_methods.py` checks the complete emitted function
extents against retail with no ignored bytes, decodes the allocation/storage
and rendering call paths, and checks the primary vtable entry. Each provider
matches in its unit's object, and its native VC6 fixture links a copy of each
compiled from the unit's text, with the same complete bytes. Across 256 initial storage
patterns, placement construction changes only the first eight bytes of the
complete object, preserving surrounding guards and all other fields. Another
768 qualified hook calls return one and leave complete object storage intact,
including calls with null and invalid surface pointers. The fixture also
checks the declared field offsets at compilation.

The isolated source build `work/game-build/build-rbhd2472/report.json` compiles
219 translation units and removes exactly these two unresolved names:
**372 → 370**. Existing production objects are unchanged. Neither this link
reduction nor the bounded tests demonstrate successful game startup or menus.

With native `VC6_ROOT` and private `MCM2_EXE` configured:

```powershell
$env:PYTHONPATH = '.'
python -m unittest discover -s tests -p test_startup_default_methods.py -v
python tools/build_game.py -j6
```
