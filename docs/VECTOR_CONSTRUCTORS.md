# Out-of-line vector constructors

Retail has one out-of-line three-float vector constructor, the 25-byte body at
`0x00404e60` (seven `mov`s and `ret 0xc`), between BackgroundImage.cpp and
BaseObject.cpp; many units call it where the constructor would otherwise be
expanded. The source has two definitions of it:

| Type | Declared in | Body |
|---|---|---|
| `CollisionVec3` | `src/krusty2/CollisionTypes.h` | `src/krusty2/CollisionVectorConstructor.cpp` |
| `Vec3Call` | `src/krusty2/Vec3Call.h` | `src/krusty2/BoundingBoxTree.cpp` |

`Vector3Call` (below) is its Vector3 spelling, declared only and linked to
Vec3Call's body. Authentic VC6 SP3 emits the complete retail body for each
definition. Which unit's copy retail kept is not known: the linker keeps the
first of identical pick-any copies, and the slot between the two units gives
no owner. CollisionVec3 stays its own type
([NAMING.md](NAMING.md#vector-folds)).

## Vec3Call

`Vec3Call.h` declares `Vec3Call`, a Vec3 whose three-float constructor is
declared only. Bike.cpp (IntegrateSteerTorque), BikeAI.cpp, CollisionObject.cpp
(SegmentTouchesObject), ConstraintMethodCollisionModel.cpp (ApplyContactImpulse's
helpers), Vehicle.cpp (ApplyShockForces), soultree.cpp (AccumulateBounds) and
BoundingBoxTreeQuery.h's helpers construct through it where retail calls
`0x00404e60`. Until W5 S7 (2026-12-15) six of those units declared a view of
their own (BikeVec3Call, BikeAIVec3Call, CollisionVec3Call, ConstraintVec3Call,
VehVec3Call, SoultreeOolVec3), and four defined its body again. Each now
includes the header where its own declaration stood; objproof finds the
objects unchanged but for the removed copies and the renamed call targets.

## Vector3Call

`Vector3Call.h` declares `Vector3Call`, a Vector3 whose three-float
constructor is declared only. bikerace.cpp, D3DIMSoulTree.cpp and
LightEmitter.cpp construct through it where retail calls `0x00404e60`
instead of expanding the constructor: the call rounds each float argument to
binary32, where the expanded constructor can keep a product on the x87 stack
([BIKERACE.md](BIKERACE.md#writerelativepositions),
[D3DIMSOULTREE.md](D3DIMSOULTREE.md#drawcurrentlod),
[LIGHTEMITTER.md](LIGHTEMITTER.md#helpers)). Camera.cpp (LookAt) and wrecker.cpp (SprayContactParticles and
PushProbesOutOfBox) use it too, where they had CameraVec3Call and
WreckerVec3Call until W5 S7. `config/game_build.json` links
`??0Vector3Call@@QAE@MMM@Z` to Vec3Call's constructor, the same body. Each
unit includes the header just above its first use, so the declarations
before each function are what they were with a local copy: objproof finds
the three objects IDENTICAL.

## Retail and ABI evidence

The retail body comprises seven integer `mov` instructions and `ret 0xc`.
It receives the object in ECX, copies three stack argument words to offsets
zero, four and eight, and returns the original receiver in EAX. There is no
floating-point arithmetic or conversion. Seven NOPs separate its end at
`0x00404e79` from the next entry at `0x00404e80`.

Native layout checks confirm that both declarations occupy 12 bytes, with the same three field offsets. Actual production COFF function
auxiliary records independently report the complete 25-byte extent; every
provider has no body relocations. Caller relocation checks retain the expected
constructor imports/calls. The new shared object defines only its constructor
and has only the compiler's `__fltused` undefined marker, with no new game
dependency. These facts establish each narrow value-construction boundary,
without asserting equivalence of surrounding game classes.

## Validation

`tests/test_vector_constructors.py` pins the private retail image, checks the
complete decoded extent and padding, compiles the actual sources with VC6 SP3,
and verifies **375 strict comparisons**. It also preserves **30 complete
resolved partial-body fingerprints**, including candidate sizes and matching
positions; these partial functions are not claimed as retail matches.

The native fixture runs **20,640 cases** across both types. It checks the
entire backing storage and placement result for independent inputs, exact
overlap and shifted overlap. Inputs include deterministic arbitrary bit
patterns, signed zeros, infinities, normal/subnormal boundaries and NaN payloads.
Expected values are copied as words, with no floating-point arithmetic.

The shared CollisionVec3 production object executes directly. BoundingBoxTree.cpp
still depends on unfinished game functions, so the test extracts Vec3Call's
declaration and constructor definition into a temporary execution unit. The
callers (Bike.cpp, CollisionObject.cpp, soultree.cpp, Vehicle.cpp and
Camera.cpp) must call the shared constructor and define none of their own. Both the actual production objects and the extracted
execution object must independently match every retail byte and full extent
before execution. This does not substitute extracted test code in the game.

The private baseline comparison in
`work/game-build/vector-constructors-round18/` preserves all 376 pre-existing
comparisons: 348 strict and 28 partial. Before the game linked, the isolated
real build `build-3bhn75px` compiled **203/203 translation units** and changed
unresolved symbols from **500 to 493**, removing exactly these seven
constructors with none added. This slice establishes these value providers and
caller preservation, not startup or racing readiness.

```powershell
$env:PYTHONPATH = '.'
$env:VC6_ROOT = (Resolve-Path work/vc6sp3-disc).Path
$env:MCM2_EXE = (Resolve-Path work/game/mcm2.exe).Path
python tests/test_vector_constructors.py -v
```
