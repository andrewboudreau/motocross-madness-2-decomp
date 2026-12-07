# Spheres.cpp

`src/krusty2/Spheres.cpp` (`D:\aardvark\VC\krusty2\Spheres.cpp`): the sphere
manager, a GameObject the game creates at start-up. The unit's evidence and
extent are in [ORIGINAL_UNITS.md](ORIGINAL_UNITS.md#physics-unit-evidence),
its binding evidence in
[PHYSICS_VALIDATION.md](PHYSICS_VALIDATION.md#wave-4-binding-evidence). All
14 cases are exact.

## Class

RTTI `.?AVSphereManager@@` (COL `0x0055f290`), direct base GameObject (mdisp
0), vtable `0x005581d8`, overriding slot 0 (deleting destructor `0x005049f0`)
and slot 8 (`0x00462e30`, the 19-byte body NullManager shares). The
constructor `0x005049c0` clears +0x414; the object is 0x418 bytes (the
allocation in the initializer `0x00504950`). Nothing in the unit reads the
other fields.

## Data

`g_pSphereManager` (`0x00689f1c`) is built by the dynamic initializer
`0x00504950` (`jmp` thunk `0x00504940`) with `new(__FILE__, 4)`. The source
declares it before the vectors, so its initializer comes first
([INITIALIZERS.md](INITIALIZERS.md)).

### The vector constants

`kVec3Zero`, `kVec3XAxis`, `kVec3YAxis` and `kVec3ZAxis`: the four
initializers `0x00504a20..0x00504b5b` (their bodies and the globals they
write are in PHYSICS_VALIDATION.md) build each vector in a temporary and copy
it. Copy-initialisation (`= SphereConstVec3(...)`) gives that shape; the unit
defines them with its own three-float type, `SphereConstVec3`.
