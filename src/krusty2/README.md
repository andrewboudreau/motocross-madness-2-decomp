# src/krusty2: promoted translation units

The retail game was built from one flat folder, `D:\aardvark\VC\krusty2\`, recovered
from the `__FILE__` strings in the binary (`analysis/source_paths.txt`). This tree
holds reconstructed code with reviewed or explicitly provisional retail-file attribution. It is grouped into area
subfolders to keep things organised; the byte match doesn't depend on the folder.

- `__FILE__` strings are only reached through relocated addresses, and the matcher
  masks those in diagnostic mode. Strict mode requires a reviewed file-literal
  binding and compares the relocated address.
- Line numbers do enter the code (`push 0x7a`), so sources pass them as literals,
  e.g. `new(__FILE__, 0x7a)`. Moving a file never changes them.

Experimental reconstructions, layout probes and code with unknown or weakly
attributed files stay under `samples/physics/`.

## Promotion rule

A `.cpp` is promoted under its retail name when:

1. The name is in `analysis/source_paths.txt` (tier 1).
2. Every promoted function lies inside that file's code bracket (tier 2). The linker
   placed the `.cpp` objects in alphabetical order, so a file's code sits between the
   last `__FILE__` xref of its alphabetical predecessor and the first xref of its
   successor. EH funclets at `0x54xxxx` are excluded.
3. The function either references the file's own `__FILE__` string, or is a method
   of a class whose other methods do and sits contiguously with them.

Headers have no retail names beyond a few `.h` strings, so their names are ours
(tier 3). Shared headers live here so promoted code never includes from `samples/`.

## Layout

| Folder | Contents |
|---|---|
| `core/` | `GameObject.h`, `GraphicsTest.h`, `DebugAlloc.h` (debug malloc/`new`/`delete`/realloc), `MemTag.h`; `GraphicsTest.cpp`: 17 strict cases |
| `math/` | `FastMath.h` (FastSqrt / FastInvSqrt) |
| `collision/` | `CollisionObject.cpp` (+ `CollisionObject.h`, `CollisionShapeTests.h`, `CollisionTypes.h`): 66 strict cases of 80; `CollisionPoint.cpp` (+ `CollisionPoint.h`, `CollisionPointCtor.h`): 18 strict cases |
| `contact/` | `ContactImpulse.h`, `ObjectPlacement.h` (shared contact layouts); `ObjectPlacement.cpp`: 8 strict cases |
| `soultree/` | `SoulTreePhysics.cpp` and the SoultreePhysicsBaseObject/Character/Object headers: 63 strict cases of 66 (ContactSolveImpulse moved in as a near miss); `SoultreeQuadTreeRenderer.cpp`: 9 strict cases; `soultree.cpp` (SoultreeObject): 67 strict cases of 69 (SetAxesIn, TransposeRotation3x3, SetMatrixIn and Scale moved in from samples) |
| `gravity/` | `SelectiveGravityModel.cpp`: 15 strict cases |
| `rigidbody/` | `PhysicsBody.cpp` (`0x4cbc50..0x4cc05c`) and `PhysicsRigidBody.cpp` (`0x4cc060..0x4ccbcc`) with the shared `PhysicsBody.h` (unattested names, provisional; RTTI PhysicsBody/PhysicsRigidBody, one Math3D vector set each): 44 strict cases. Wrecker (`src/reconstructed/wrecker.cpp`) constructs the body at its +0x40 directly; `PhysicsBody.h` is includable by relative path and leaves `math/Math3D.h` to the two .cpp files |
| `suspension/` | `Shock.cpp` (unattested name, provisional; RTTI Shock/InlineShock/RotatingShock, extent `0x4f9a60..0x4fb1d7`): 27 strict cases; the class declarations are in `src/reconstructed/Suspension.h`, and `InlineShock::UpdateAxis` is the included body `src/reconstructed/InlineShockAxis.cpp`. Vehicle.h's shock views and Suspension.h's ShockNode and Shock*Call names reach the bodies through `link_aliases` in `config/game_build.json` |
| `tire/` | `Tire.cpp`/`.h` (unattested name, provisional; RTTI Tire, extent `0x512e30..0x515dc0`): 26 strict cases of 28; the partials are UpdateContactPatch `0x005135f0` and UpdateSuspensionProbe `0x00514550`. Vehicle.cpp calls the two partials on the real Tire; Vehicle.h's other VehicleWheel members and Tire.cpp's TireNode::LocalToWorldDirection/TireDot/TireCross/TireTransform* views are `link_aliases` of the exact providers |
| `vehicle/` | `Vehicle.cpp` (74 strict cases of 83 registered), `Bike.cpp` (44 strict cases of 55), `BikeAI.cpp` (24 strict cases) and `KrustyBike.cpp` (77 strict cases of 82; its 5 near misses are in the file in retail order), `Vehicle.h`, `Bike.h`, `KrustyBike.h`, `KrustyBikeTypes.h` |
| `broadphase/` | `Quadtree.cpp`/`.h` (24 strict cases of 27), `Terrain.cpp`/`.h` (21 strict cases of 24) |
| `bvh/` | Shared box-tree layouts and `BoundingBoxTreeQuery.cpp` (unattested name, 42 strict cases); the builder is matched in `src/reconstructed/BoundingBoxTreeBuild.cpp` |
| `effects/` | NormalDistribution, NullManager, ParticleManager: 18 strict cases |
| `motion/` | SphereManager: 14 strict cases; `Motnctrl.cpp`: 40; `SteeringControl.cpp`: 21; `D3DIMSoultreeMotnctrl.cpp`: 26; `CollisionCharacter.cpp`: 11; shared motion layouts |
| `constraint/` | `ConstraintMethodCollisionModel.cpp`: 19 strict cases; its near miss ApplyContactImpulse sits in the unit in retail order |
| `shadow/` | D3DIMSoultreeShadow: 18 strict cases and its slot 29/30 near misses; `ProjectedShadow.cpp`: 21 strict cases and its near misses, including the two inline-asm functions, in retail order; TerrainShadow's functions in `src/reconstructed/TerrainShadow.cpp` (slots 27, 28 and 30 run from `shadow/targets.json`) |
| `visibility/` | VisibilityQuadTree: 39 strict cases; partial traversal in samples |

Every `exact` target under `src/krusty2` is strict exact (930 of 964 targets; the rest are
`partial`). The reviewed slices and their exact reproduction commands are in [PHYSICS_VALIDATION.md](../../docs/PHYSICS_VALIDATION.md).
SelectiveGravityModel.cpp (0x4f9760..0x4f9a59) is promoted on its own. The Shock
family (0x4f9a60..0x4fb1d7) builds a second set of the Math3D.h constant vectors
(0x689e48..0x689e78), so it is a separate TU (strong inference): `suspension/Shock.cpp`,
whose name is ours (not attested). The box-tree builder remains a sample pending complete
relocation verification.

Shared headers use paths relative to this folder, e.g. `core/GameObject.h`.
The physics runner adds `src/krusty2` to the include path.

Collision shape setup now uses the existing matrix and tree-building functions
through [five verified connections](../../docs/COLLISION_BUILDER_CONNECTIONS.md).
Their complete callers retain strict matches and the primary scene pointers.

## Evidence: Quadtree.cpp

- Name: `D:\aardvark\VC\krusty2\Quadtree.cpp`, string at 0x00572040.
- Code bracket: after `ProjectedShadow.cpp` (last xref 0x4dacbc) and before
  `Quantize.cpp` (first xref 0x4dde47). Quadtree.cpp's own xrefs span 0x4dc729..0x4ddce6.
- All 27 QuadTree/QuadTreeNode targets (0x4dc620..0x4ddd90) are inside the bracket;
  24 match exactly, and 3 are documented partials in `broadphase/targets.json`.
  The vector `$E` set at 0x4dc4d0..0x4dc60b is ProjectedShadow.cpp's (only its
  constructor reads the zero vector; see `docs/INITIALIZERS.md`).
- The 5-byte stub at 0x4dc4c0 (`xor eax,eax; ret 8`) also sits in this stretch, but it is
  Terrain's slot 22 and is shared with the ProjectedShadow and StatsOverlay vtables.
  Identical code folding makes its address useless for attribution. It is reconstructed
  in Terrain.cpp.

## Evidence: Terrain.cpp

- Name: `D:\aardvark\VC\krusty2\Terrain.cpp`, string at 0x00574720, with debug deletes
  at lines 0x4b3 and 0x4d0.
- Code bracket: after `SteeringControl.cpp` (last xref 0x504bd2) and before `Texmap.cpp`
  (first xref 0x50a6bc). Terrain.cpp's own xrefs span 0x50567c..0x507b38.
- 13 of the 14 targets (0x5057d0..0x508850) are inside the bracket. The 14th is the shared
  0x4dc4c0 stub described above. 12 match exactly.
- The vector `$E` set 0x5089a0..0x508adc (8 targets, all exact) closes the unit: `.CRT$XCU`
  lists it just before the camera and timer initializers of `TerrainSupport.cpp`, and the
  y axis 0x68a058 is read by Terrain code (see `docs/INITIALIZERS.md`).
- Terrain derives from `GameObject` and `GroundFogableObject`, as the RTTI says (mdisp 0,
  and 0x2c for GroundFogableObject, which has no vfptr). Both bases are kept.
- Slot 14 0x506220 (3173 bytes, vtable 0x0055825c) is strict exact: the dual-texture probe
  (`DriverInfo\%s\CanRenderDualTextureInSinglePass` / `TerrainDetailTextureMethod`
  registry values, else a ValidateDevice probe), the height-field passes through
  DrawableGridNode 0x480900 / 0x480920, and the profile page. It needs `renderContext`
  cast at every use: a cached local or an inline accessor stops VC6 sharing the tail
  of the single-pass branch with the detail pass.
- `QueryGround` 0x507c10 contains inline fistp instructions not reproduced by the
  tested C++ casts. The original source mechanism is unproven.
- The helper types (`TerrainMatrix`, `TerrainComObject`, `TerrainOwned` and others) are
  provisional stand-ins with tier 3 names. The terrain code uses the shared `Vec3`
  (`math/Vec3.h`) and its free operators from `math/Vec3Ops.h`; it does not include
  `Math3D.h`, whose per-unit constants would add static initializers that Terrain.cpp
  does not have.
- Construction, palette access, height-field rendering and buffer release now
  use eight [existing providers](../../docs/TERRAIN_CONSTRUCTION_CONNECTIONS.md),
  retaining complete caller bytes and relocation destinations.

## Evidence: KrustyBike.cpp

- Name: `D:\aardvark\VC\krusty2\KrustyBike.cpp`, string at 0x0056d3ac (tier 1), with debug
  allocations and deletes in the loader 0x0048fc80, the destructor 0x00491540, 0x00495ff0 and
  slot 49 0x00496790.
- Code bracket: after `Krusty3DObjects.cpp` (unit ends 0x0048d77c) and before KrustyBikeCamera
  (0x00497cb0, its own unit with the `.CRT$XCU` 159-162 vector set; name ours). KrustyBike.cpp's
  own xrefs span 0x0048fe58..0x00496b19.
- Every promoted function is a KrustyBike method, a TU-local helper or the unit's `.CRT$XCU`
  155-158 vector set (0x00491190, read by the constructor and 0x00492670); the two vtordisp
  thunks 0x00497c30/0x00497ca0 close the unit. The RTTI tables (+0 0x00554548, +540
  0x00554514, +5644 0x005544a4) name the class.
- Two KrustyBike members, 0x00413200 and 0x00414370, were emitted in BikeAI.cpp's code; their
  near-miss reconstructions are in `vehicle/BikeAI.cpp` (docs/BIKEAI.md).
- The 5 near misses (UpdateRiderPose 0x0048eea0, IsSpeedGainBelowLimit 0x004919a0,
  FindPlacement 0x00491d10 and the network encoders 0x00492ad0/0x00493660) sit in the unit in
  retail order with `// Not exact (...)` notes. PickTrick 0x0048d780 and slot 89 0x0048e3e0
  joined them from their samples, rounding with the inline-asm fistp helper (no /QIfist).

## Evidence: CollisionObject.cpp, Vehicle.cpp, Bike.cpp, SoulTreePhysics.cpp (wave 6)

| File | String | Own xrefs | Bracket (predecessor last xref .. successor first xref) |
|---|---|---|---|
| CollisionObject.cpp | 0x00568614 | 0x431dd8..0x43a124 (33) | CollisionCharacter.cpp 0x431a12 .. CollisionPoint.cpp 0x43a347 |
| Vehicle.cpp | 0x00575918 | 0x525e98..0x526261 (13) | VCRfile.cpp 0x5252ed .. vfwdeco.cpp 0x52d07e |
| Bike.cpp | 0x00566e4c | 0x407c3a..0x40943f (21) | BackgroundImage.cpp 0x404150 .. BikeAI.cpp 0x414847 |
| SoulTreePhysics.cpp | 0x00574320 | 0x500d6c..0x503f88 (10) | SoultreeMaterial.cpp 0x4ff835 .. SoultreeQuadTreeRenderer.cpp 0x504710 |

- CollisionObject.cpp merges seven wave-5 sample files whose functions all lie in
  0x431da0..0x439e10. The first, `CollisionHullShape_Free` 0x431da0, contains the first
  `__FILE__` xref (0x431dd8). The shape setters pass `__FILE__` with lines 0xd8..0x18a.
  The helpers outside the span (0x43b190, 0x43c890, 0x43ca20, 0x43ce90) stay in
  `src/reconstructed/CollisionVectorHelpers.cpp`.
- Vehicle.cpp and Bike.cpp hold methods of their class that lie contiguously in the
  bracket. Bike's methods start at 0x405190, before the first xref inside the constructor
  0x407700. The Vec3 helpers 0x40ae00/0x40ae30 are not Bike methods, so they stay in
  `samples/physics/bike/BikeVec3Ops.cpp`.
- Vehicle.cpp also owns the four per-TU `Math3D.h` vector initializers
  (`_$E1`..`_$E11`, 0x5278e0..0x527a1f). Their constants (zero 0x0068a6e8, X, Y, Z) are this
  TU's `kVec3Zero`.. `kVec3ZAxis`, and both neighbouring method runs read the zero vector.
  SoulTreePhysics.cpp's zero vector 0x00689ee8 is its own `kVec3Zero` in the same way.
- Some Vehicle and SoultreePhysicsBaseObject overrides lie inside *other* TUs:
  - 0x40b410..0x40cb60 are in Bike.cpp;
  - 0x464e80 is in FollowCam;
  - 0x492220 is in KrustyBike;
  - 0x4aa150 and 0x4a6ba0 are in Motnctrl;
  - 0x507920 is in Terrain.

  The class tables point at these copies, so they are most likely inline members kept
  from the first TU that emitted each COMDAT. Thirteen Vehicle methods and eleven
  SoultreePhysicsBaseObject methods are strict exact in the reconstruction groups
  `src/reconstructed/VehicleMethods.cpp` and `SoultreePhysicsMethods.cpp`, and Soultree
  slot 6 in `src/reconstructed/SoultreeDrag.cpp`; these groups do not claim original TU
  placement. Vehicle slot 36 and Soultree slot 36 remain in their respective sample
  files because of matching or dependency gaps. See [Vehicle methods](../../docs/VEHICLE_METHODS.md) and
  [Soultree methods](../../docs/SOULTREE_PHYSICS_METHODS.md).

Bindings (`*.bindings.json` next to each `.cpp`) were proposed by
`tools/propose_bindings.py` from masked-exact targets only and accepted only on
independent evidence:
- reviewed bindings elsewhere;
- this symbol's own matched target;
- RTTI tables and vptr writes;
- decoded `__real` and string bytes;
- `__FILE__` text;
- relocation-free data bytes;
- matched `$E` initializers;
- EH FuncInfo magic;
- imports;
- a retail call target named by address in the source.

A symbol that is itself a target elsewhere is a conflict, never fitted. That rule
exposed a real error: TestHullAgainst and TestModelAgainst had their capsule (3) and
sphere (4) cases in the opposite source order to retail's jump table. The masked match
hid it.

No strict failures remain under `src/krusty2`. The last missing bindings were the
BlockAllocator::Reset call in Quadtree.cpp (0x00424110, a strict calibration target)
and the Wrecker constructor called from Bike slot 97 (0x0052ff90; now the
canonical Wrecker declaration, see docs/BIKE_WRECKER_CONNECTIONS.md); the Bike.cpp target 0x00409420 is now `expect: "exact"`.

The CollisionFileStream constructor 0x460d10 and destructor 0x460d60 are now bound as the
direct call targets of 0x00432800 (a 0x134-byte object from `new(__FILE__, 0x12f)`, opened
with "rb" by 0x460f50 and read through 0x461640, the same `FileStream` other areas use; `CollisionFileStream` is a typedef of it,
collision/CollisionObject.h); 0x00432800 is strict exact with them.

## Gate

```bash
python tools/run_physics_samples.py                             # samples/physics + src/krusty2
python tools/run_physics_samples.py --strict --root src/krusty2/broadphase
python tools/run_physics_samples.py --strict --root src/krusty2/collision   --root src/krusty2/vehicle --root src/krusty2/soultree
```

`tools/analyze.py` writes filename-only placeholders under ignored
`generated/krusty2-skeletons/`, never into this source tree.

The default physics run is a masked diagnostic regression check. `--strict` is
the acceptance check; it fails until every required target has independently
reviewed relocation bindings (a `bindings` path relative to its targets.json).
