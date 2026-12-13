# SelectiveGravityModel.cpp

`src/krusty2/SelectiveGravityModel.cpp` and `SelectiveGravityModel.h`:
gravity for the bodies added to the model. Wrecker creates one, adds its rigid
body and steps the model itself ([WRECKER.md](WRECKER.md)). Every function is
exact ([PHYSICS_VALIDATION.md](PHYSICS_VALIDATION.md#wave-8-promoted-slice)).

## Unit

The destructor and AddBody push the unit's `__FILE__` string (`0x00573f54`,
lines 0x12 and 0x18). The other methods are slots of the same vtable, laid out
with them in `0x004f9760..0x004f9a5a` together with the unit's own Math3D.h
vector initializers `0x004f9910..0x004f9a4b`. The Shock family after it builds
a second vector set, so it is a unit of its own
([ORIGINAL_UNITS.md](ORIGINAL_UNITS.md#physics-unit-evidence)).

The member offsets are decoded; the names are ours
([NAMING.md](NAMING.md#name-evidence-from-source-comments)).

## Header

GravityBody is the model's view of the bodies it pulls on. Step calls their
slot 37 (vtable offset 0x94), PhysicsBody's AddWorldForce (PhysicsBody's vtable
`0x00556e0c`), and reads the mass at +0x178; slots 27 to 36 are placeholders.
That the bodies are PhysicsBodies is provisional (tier 3); the one Wrecker adds
is its PhysicsRigidBody.
PhysicsBody in GravityBody's place (a forward declaration here, PhysicsBody.h
in the unit, no cast in Wrecker) leaves both units' code as it is, but
bikerace.cpp includes this header (BikeRace.h, Wrecker.h) and the view's
declarations sit in its declaration-count window: without them
BikeRace::CreateRacers moves 6 bytes (W6 T4, 2026-12-13).

## Functions

### Step

Exact. The force is the scaled unit vector
`Vec3(0.0f, -1.0f, 0.0f) * (mass * gravity)` (Math3D.h's operator*): VC6 then
loads 0.0f once from memory and stores it to x and z, as retail does; a literal
`Vec3(0, -w, 0)` folds those into integer stores. Tagged `//! codegen`.

### SetGravity

Exact (`0x004f9a50`). It is defined in the class, so VC6 emits its out-of-line
copy at the end of the object, after the unit's `$E` initializers, where retail
has it. Tagged `//! codegen`.
