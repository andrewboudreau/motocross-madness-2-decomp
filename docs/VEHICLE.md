# Vehicle.cpp

`src/krusty2/Vehicle.cpp` with `VehicleCore.h` (the class) and `Vehicle.h`
(the types the unit's code uses): the vehicle on top of the physics
character, its wheels, shocks, engine and steering, the controls, crashes and
respawns, and the frame's simulation step. The unit's `__FILE__` evidence and
bracket are in [UNITS.md](UNITS.md#physics-unit-evidence);
the definitions follow retail order
([UNITS.md](UNITS.md#definition-order)).
[MATCHING.md](MATCHING.md#vehicle-and-bike-round-out)
has the unit's large functions and the x87 operand-order facts measured on it
and on Bike.cpp.

The `//!` tags in the source point at the entries below, which hold the
evidence, the status and the forms tried. Scores are strict, relocations
resolved, as the command below measures them;
[NONEXACT.md](NONEXACT.md#vehiclecpp) has the linked census's diagnosis of each
function not yet exact. Reproduce:

```bash
python tools/run_physics_samples.py --strict --source src/krusty2/Vehicle.cpp \
  --vc6-root "$VC6_ROOT" --exe "$MCM2_EXE"
```

## Class layout

- RTTI, vtables and vptr writes: `python3 tools/find_class.py Vehicle`. The
  tables sit at +0, +540 (the D3DIMSoultreeCharacter base) and +1472 (the
  GameObject virtual base);
  [VEHICLE.md](#vehicle-default-and-pure-virtual-entries) checks the three
  offsets against the compiler's.
- `sizeof(Vehicle)` is 0x5ec; the header asserts it and the member offsets the
  code reads. Member offsets are decoded from instruction displacements. The
  last own member ends at 0x5bc, where the compiler places the vtordisp, and
  the virtual base follows at 0x5c0.
- The constructor `0x005257a0` ends `ret 8`: `flags` and the hidden
  most-derived flag of a class with a virtual base.
- `~Vehicle`'s body `0x00526380` is entered through the deleting destructor
  `0x0052b630` (the virtual base's slot 0, through the vtordisp thunk
  `0x0052b620`), as `~Bike` `0x00409a10` is. Tick `0x0052a830` is the virtual
  base's slot 10, through the vtordisp thunks `0x0052b690` (Vehicle's table)
  and `0x0040cab0` (Bike's); `analysis/vtable_thunks.json` lists them.
  MATCHING.md#physics-reconstruction-and-verification has what the destructor frees and Tick's direct call
  of GameObject's Tick.
- The physics character's `collisionPoints`, `collisionObject` and `track` are
  read through casts at the use site, as `VehicleContact**`,
  `VehicleContactSet*` and `VehicleMaterialSet*`. Inline accessor functions
  were tried: VC6 schedules their loads differently (slots 4, 19, 35 and 49
  lost bytes, and Bike's slot 8 its exact match), so the casts are written out.
- ApplyLaunchImpulse and ApplyAirControl do nothing in Vehicle (Bike overrides
  both). The linker folded them (/OPT:ICF) into the shared empty stubs
  `0x00464e80` (`ret 4`) and `0x00464e90` (`ret`), and DetectCrash into the
  shared `xor eax, eax; ret` at `0x00478fe0`, which CheckCrash calls
  directly; so their places in the unit are not known.
- Member and method names are provisional (tier 3) unless NAMING.md gives
  another tier, and the source's descriptions of the functions are readings of
  the decoded bodies (tier 3). The name evidence that sat in the source is in
  [NAMING.md](NAMING.md#name-evidence-from-source-comments).

## Header shapes

- `struct VehicleWheelAux;` stays in VehicleCore.h as AddWheel's engine
  parameter type: removing the forward declaration costs BikeRace::CreateRacers
  6 bytes through its declaration-count window
  ([NAMING.md](NAMING.md#vehiclewheel-engine-and-wheelcenter-2026-12-01)).
- `VehicleInputMap` stays in VehicleCore.h as a typedef of
  ControlInterface, the type of `inputMap` and LoadVehicle's `map`: the
  vehicle calls the ControlInterface, its active JoystickDevice and its
  KeyboardDevice by their own declarations, and the typedef holds the
  declaration that the view's forward declaration was, without which
  BikeRace::CreateRacers moves 6 bytes (W6 T4).
- `backingUp` is a `char`: SimulateFrame stores IsReverseRequested's `int`
  answer in it as a byte with no `setne`, and DriveForce's reversing
  parameter is a `char` too (SimulateFrame's `targets.json` note).

## Data and views

- Vehicle.cpp's `kVec3Zero`, Math3D.h's zero vector of which each unit has
  its own copy, is `0x0068a6e8`. The unit's dynamic initializer `0x005278f0`
  writes it, and the methods on both sides of that body read it.
- VehicleSmoother is 0x14 bytes. LoadVehicle allocates the two acceleration
  smoothers with `new(__FILE__, 0x19d)` and `new(__FILE__, 0x1a0)` and fills
  all five fields inline with no EH state, so the constructor is inline and
  calls nothing. Reset stores the blend factor only on the branch where the
  time constant is not FLT_MAX, as LoadBike does (`0x00409334`). BikeAI.cpp's
  smoother is in
  [NAMING.md](NAMING.md#types-of-statics-and-globals-named-2026-11-28).

## Functions

In source order. Exact unless the entry says otherwise.

### Vector helpers

- VehLen2 sums `(x*x + y*y) + z*z`: VC6 then loads the y, x, z products in
  retail's order (the squared-length rule in
  [MATCHING.md](MATCHING.md#vehicle-and-bike-round-out)).
  SnapshotRespawnPose, ApplyCollisionEvent, ComputeGroundNormalAndTurn,
  DeflectVelocity, UpdateLeanFromNormal and VehNormalized use it.
- VehMinF takes its operands by value: the copy keeps each component on the
  x87 stack across its compare, as retail does. ComputeGroundNormalAndTurn's
  load clamp, the scrape clamps of UpdateSlideEffect and UpdateScrapeEffect and
  VehSmooth's clamp go through it.
- VehV3::Cross, in Vehicle.h, is a member function of a Vec3 view: VC6 keeps
  a member's written multiplicand order, where the free-function form
  canonicalises it. ComputeGroundNormalAndTurn and UpdateLeanFromNormal use
  it.
- VehV3::CrossB parenthesises each first product: the parentheses put each
  `fsubp` between the load and the store of the previous component's copy,
  as retail does in LoadBodyAxes and StoreBodyAxes (Bike.cpp;
  [OPERAND_ORDER.md](compiler/OPERAND_ORDER.md#31-the-cross-product-copy)).

### Constructor

`0x005257a0`. Not exact: 734/745, one instruction differs. VC6 fills the load
delay of the weightForce copy with two later stores (as in KrustyBike's
constructor `0x0048fa60`), so leanCos and wheelForwardAlignment are written
after throttleAxis and land in the copy as in retail. Left: the 0.025f constant
load (`mov eax, 0x3ccccccd`) is placed one store early, before leanAxis' store.

Measured 2026-11-14 (about 900 orderings):

- The pair is not picked by position. leanCos then wheelForwardAlignment
  anywhere from after throttleAxis to before stepTime, together or apart,
  compiles to the same bytes (66 placements), and one extra store anywhere in
  the block leaves the pair alone.
- The constant load is not distance-limited. It always follows the last
  remaining store of 1.0f from eax (driveForceScale): an extra store before or
  after leanAxis is passed too, and removing one to four earlier stores does
  not move it. Retail keeps it below leanAxis' store, so something there still
  holds eax; none of the forms below does.
- 741/745, but a different pair of instructions: leanAxis before
  driveForceScale (the load is in retail's place, the two stores are swapped),
  and wheelForwardAlignment, throttleAxis, leanAxis, leanCos
  (wheelForwardAlignment stays where leanAxis should be).
- No better: all 120 orders of driveForceScale, leanAxis, throttleAxis, leanCos
  and wheelForwardAlignment, the pair at every two places from
  attachmentCapacity to prevThrottleFraction in both orders, a second store of
  any 1.0f, 0.025f or zero member at every place (VC6 emits one of the two), and
  chained assignments of the three axes or the three 1.0f members.

Sessions 20, 23 and 25 are in its `targets.json` note.

2026-12-20 (census 0.993; shift-normalised 0.881, its one jump kept):
`tools/register_web.py --all-r` finds point swaps only (eax and ebx at
+0x17c..+0x1db, the swapped store pair above). R confirmed. No new form.

### AddWheel

`0x00525d30`. The shock parameters stay `int`: typed, they need two forward
declarations in VehicleCore.h, which cost BikeRace::CreateRacers 6 strict
bytes through its declaration-count window
([NAMING.md](NAMING.md#vehicle-shock-views-retired-2026-11-30)).

### VehicleHit

`0x00525dd0`, and VehicleHitBy `0x00525e00`. LoadVehicle stores them in the
collision object's onHitCallback and onHitByCallback (the stores at
`0x0052632b` and `0x0052633b`). They lie before LoadVehicle, whose
`__FILE__` references start the unit at `0x00525e98`, so they are
Vehicle.cpp's by contiguity (tier 2).

The owner behind the collision object's ownerObject is not shown to be a
Vehicle: its slot 52 takes (int, CollisionObject*) and its slot 38 one int,
unlike Vehicle's own slots 52 and 38. HitOwner, a provisional view, declares
only the two slots used and hitTag.

### LoadVehicle

`0x00525e20`; [MATCHING.md](MATCHING.md#vehicle-and-bike-round-out)
describes it. Retail passes `gearArg` to the gearbox constructor as an
unchanged dword, and the constructor stores it without a numeric conversion;
its `float` type is provisional.

### ApplyStaticContactImpulse

`0x005264c0`. VehLengthAcc is SoultreePhysicsBaseObject's length: x*x, then
y*y and z*z added to it, 1.0f for a unit squared length, else the square root.
The solver call is the one SoultreePhysicsBaseObject's slot 3 makes.

### ApplyBodyContactImpulse

`0x005265d0`. Both contact-arm crosses go through VehCrossCtor, a Vec3
constructor with every product parenthesised: the grouping, not the operand
order, sets VC6's product loads (the spelling is provisional). The arm
velocities are Math3D operator expressions, as retail stores each sum and
product through its own temporary. The solver call is written once per
crashState arm, as in ApplyStaticContactImpulse: VC6 merges the two calls
around the inertia choice (the test first, the shared pushes, then the branch
between the two addresses), which is retail's code;
[MATCHING.md](MATCHING.md#vehicle-and-bike-round-out) has
the `?:` form that loses.

### DistributeContactForce

`0x00526fa0`. Retail leaves `last` uninitialised (its slot is the
squared-distance temporary's), so the source does too. The single-wheel branch
zeroes the share temporary in the loop with the single-value constructor
`Vec3(0.0f)`, whose dead stores go z, y, x, where the no-contact branch copies
kVec3Zero. The running total is declared before the share temporary. Its
`targets.json` note has the other forms it needs.

### ComputeRotationPivot

`0x005276d0`. Each branch converts through its own WorldToLocalDirection call
(retail has three) and VC6 merges the `*out =` copies. The midpoint goes
through three temporaries (difference, half, sum), as retail's 0x24 frame
shows. The Math3D operators (constructor-return temporaries) give retail's
store and return-pointer schedule; VehOffset's member-wise temporaries store
the last component one instruction late.

### ApplyWheelDriveAndFriction

`0x00527a20`. Not exact: 840/870 at full length. One store is scheduled
differently: retail writes `normalLoad = 0` between the second and third
zero-temporary loads.

Retail copies Vec3 values into and out of the wheel with direct
`[wheel+disp]` moves. VC6 forms the address of a struct assignment (or memcpy)
in a register (`lea`), and member-wise float copies let it fold a constant
temporary into immediates. A dword-wise copy (VehCopyBits) keeps retail's stack
temporary with direct moves for the (0,0,0) store; the friction copy matches
only as dword moves too, and the scaled impulse matches when it is named,
`*speed` is updated, and then it is assigned. VehCopyBits' `long` view
reproduces the code; the original copy form is not known. VehSetV is the
member-wise copy of the scaled load vector.

Forms tried for the `normalLoad` store, none better:

- Session 17: the store before the copy (4), a named zero temporary before or
  after it (2/4), the copy written out or through `long` locals with the store
  between the y and z words (4), `load = 0` then the store, a `long` store, a
  helper that copies the vector and stores the magnitude (3/4), a zero-copy
  helper, a reference to the destination and the inverted branch (25).
  SoulTreePhysics `0x00501e90` has the same store written before its copy and
  misses the same way.
- Session 20: a by-value VehCopyBits (568), a pointer-destination helper,
  `load * 0.0f`, `-0.0f`, `VehicleWheel&` and `Vec3&` aliases, a store between
  member initialisers (all 840-841), `long*` writes with the store before the z
  word (846, still one moved store), `long` locals with the store at each of
  positions 0-6 (833/835), a named zero built by constructor, members, chain or
  copy-init with the store first, in the middle or last (837-841) and a
  function-scope zero Vec3 (537).
- Round 10: `wheel->normalLoad = 0.0f` as the x, y or z argument of the zero
  vector's constructor (841 each), `Vec3(0.0f)` (837),
  `wheel->normalLoad = load = 0.0f` (840) and a plain struct assignment with
  the store on either side (336, `lea` again).
- Round 15: the SoulTreePhysics `0x00501e90` lever (the dot product kept in
  `wheel->normalLoad`, with the test, the negation and the scale reading the
  member and no `load` local) gives 841 with the zero store first (the store
  after the third temporary load, `fstp st(0)` two early) and 840 with it last;
  a `load` local for the test only 841, for the negation only 322; the inverted
  branch 374. Every struct-assignment spelling of the zero copy (plain,
  reference, by-value and wheel helpers, a named zero, a zero-returning inline)
  gives the same 336 (`lea edx, [esi + 0x120]`).
- Ruler: k stores to an extern int array at the head of the arm sink below all
  three temporary pairs with the zero store for k = 1..6. At k = 7 the whole
  function's register allocation changes, and there the store does sit between
  the y load and the z store as in retail, so the placement is a distance effect
  of the block, not a statement-order one.

Sessions 21, 24 and 25 are in its `targets.json` note.

2026-12-20 (census 0.996, shift-normalised 0.989):
`tools/register_web.py --all-r` puts every register on its own partner (226
of 237 aligned). The block-distance ruler above still explains the store
placement. R confirmed.

### ComputeGroundNormalAndTurn

`0x00527e30`. Retail keeps the argument wheel (tested from its stack slot, also
in the reset test) apart from the last steered wheel (edi, initialised from the
argument): steered wheels are read through that pointer and the others through
the loop's element, so the two branches do not share a tail. `load` is declared
first (frame slot 0), then the three counters ahead of the two zero copies
(retail's esi copy temporary, the dead `out` slot reused for len2), and the
average divides by a float count (`fild`/`fdivp`, not `fidiv`). Its
`targets.json` note counts the declaration orders.

### DeflectVelocity

`0x005281b0`. The angle is its own local: written back into `sign`, its home
moved to the d argument slot, and len and sign traded the point and dir slots
(retail: sign, len, angle in point, dir, c). The Math3D operator sum
(`u + velocity`) schedules scratchVector's y store as retail does (512 to 523
of 539). Clamping `s` inside the first product (`u.x = t.x * (s = ...)`) gives
retail's dup form (`fld st(0); fmul [t.x]`) for u.x only (523 to 528). The
last step, the product stored straight into scaledTurnRadius (528 to 539), is
in [MATCHING.md](MATCHING.md#vehicle-and-bike-round-out);
`!= 0.0f` in the abs test also leaves the compare ahead of the store.

### GetAverageGroundNormal

`0x00528400`. VehMean and VehNormalizedV, which GetContactGroundNormal uses as
well, are the shapes the operand-order facts in MATCHING.md#physics-reconstruction-and-verification give: the
reciprocal as the inline helper's own local, and the vector by value with the
squares grouped `(x*x + y*y) + z*z`.

### UpdateLeanFromNormal

`0x005286a0`. Not exact: 762/784. Two products of the side cross load their
multiplicands in the other order (retail: x row side.y * forward.z, y row
forward.x * side.z).

- Session 17: pointer parameters to VehCross56 are inert; a reference or
  pointer to sideAxis or `*forward`, the VehV3 Cross/CrossB members (15) and the
  cross written out with or without a component alias (44..50, size 765) are
  worse.
- The four named intermediates (facing, root, sine, cosine) are worth 754 to
  762. What the bytes show is their number, not which values are named: the
  score follows the count of initialised locals with period 8 (0..7 extra: 754
  750 758 758 762 762 762 746), the same for dead locals at every statement
  position and for any four of seven named values or constants tried, and no
  count fixes the last two products (all 64 operand orders and
  parenthesisations of the cross are inert at this count too).

The levers before the count and the slot homes are in its `targets.json` note.

2026-12-20 (census 0.957, shift-normalised 0.943): the two side-cross
products and the temporaries' slots have no merged tail, and the function
has no loop. No rule of [CROSS_JUMP.md](compiler/CROSS_JUMP.md#the-rule)
applies. It stays.

### IsPovHatPressed

`0x00529200`. Retail tests the argument as an int (the callers pass a flag)
and then reuses the same stack slot as GetPovAngle's float out-buffer (tier 2).
Retyped as float, the test becomes an FPU compare, the callers' pushes change
and slots 77 to 83 lose their exact match, so it stays an int read through the
`(float*)&arg` pun.

### ApplyShockForces

`0x00529450`.
[MATCHING.md](MATCHING.md#vehicle-and-bike-round-out)
lists its out-of-line call views (the function has used up its inline budget
by its second helper site) and the reference through which the displacement
impulse is added. Besides those:

- VehScaleCtorCall is `operator*(const Vec3&, float)` expanded around the
  out-of-line constructor: the nested expansion is the first one VC6 gives up.
- VehProjectTail and VehProjectFirst call the dot products and the scale out
  of line at every site; only VehProjectFirst, the first projection, expands
  the equality (VehVec3EqualInline), as retail does at that site.
- ShockForceView is a plain struct because the shock classes cost the inline
  expansion ([NAMING.md](NAMING.md#vehicle-shock-views-retired-2026-11-30)).

### UpdateContactEffect

`0x00529dc0`, with UpdateSlideEffect `0x00529fe0` and UpdateScrapeEffect
`0x0052a290`. The loop forms are in
[MATCHING.md](MATCHING.md#vehicle-and-bike-round-out): the
guarded do-while scans of the first two give retail's unrotated back edges
(`jge exit; jmp top`), the for loops of UpdateScrapeEffect its rotated ones
(`jl top`).

### RotateByAngularVelocity

`0x0052a6a0`. Both squared lengths go through VehSqLength, which reads y, x
and z first and sums `z*z + (x*x + y*y)`, as retail's x87 sequence shows
([MATCHING.md](MATCHING.md#vehicle-and-bike-round-out)).

### SimulateFrame

`0x0052a940`. Not exact: 3229/3254, same size. The shapes it needs and what
is left, with the 30 control-flow forms tried, are in its `targets.json` note;
[MATCHING.md](MATCHING.md#far-near-miss-triage) row 92 has the triage. The phases
the source's description lists are read from the calls (tier 3).

2026-12-19: in the lift arm retail loads `modelNode` into ecx before the two
`lea` of WorldToLocalDirection's arguments (`+0x95b`), so they take edx and
eax; VC6 computes them in ecx and edx first and loads `modelNode` between the
pushes. A `SoultreeObject* node = modelNode;` local in the lift arm alone,
used for that one call, gives retail's code there (3246/3254, one differing
instruction left, the prevSpeed load). It is not taken: a pointer copy of a
member for one call, while the slot 54 arm and the rotation calls read the
member, is not a form a person plausibly wrote. Its own local in each arm
(2388, 3231 bytes), one local before the arms for every call (493) or for
the two WorldToLocalDirection calls (414), and one for the whole tilt
block (390) are worse; a named `Vec3 axis` result
(2315) and a `const Vec3&` alias of `lift` (3229) do not help, and the inner
arms swapped (`turnMagnitude < 0.0001f` first) lose the layout (2326 of
3251). `tools/mutation_search.py` (120 variants, every kind, then 400 sites
and 400 variants): flat at 3229.

2026-12-20 (census 0.996, shift-normalised 0.976):
`tools/register_web.py --all-r` finds two point swaps (ecx at +0x95b, edx at
+0x962), the prevSpeed load recorded above. R confirmed. The one-call
pointer copy stays rejected.

### ComputeWheelForwardAlignment

`0x0052b790`. VehLenSqZ sums `z*z + (x*x + y*y)` through a reference: the
grouping and the helper give retail's x87 order
([MATCHING.md](MATCHING.md#vehicle-and-bike-round-out)).

## Vehicle gearbox implementation connections

Vehicle, KrustyBike and the BikeAI candidate now call the existing
`EngineGearbox` implementations directly. Five obsolete external names
resolve to four supplied methods; the two wheel views shared DriveForce.
The authentic source link changes from **383 to 378 unresolved names**, with
**215/215 translation units** compiled and no new missing symbols.

| Supplied method | Retail VA | Complete bytes | Stack cleanup |
|---|---|---|---|
| Constructor | `0x004d2940` | 1,542 | `RET 0x24` |
| UpdateThrottle | `0x004d2f50` | 215 | `RET 0x0c` |
| AutoShift | `0x004d3030` | 373 | `RET 8` |
| DriveForce | `0x004d31b0` | 388 | `RET 0x1c` |

All four bodies are complete strict matches under VC6 SP3, with relocations
resolved. Five production call instructions have independently decoded retail
destinations: Vehicle's loader, its throttle/shift step, and the two wheel-force
callers. The loader's two source branches share one emitted constructor call.
The BikeAI and KrustyBike sample aggregates also use the canonical declarations.

### Identity and ABI boundaries

The loader allocates `0x1e4` bytes. Its constructor destination, field accesses
and object flow identify the engine state as the canonical gearbox. Bike's
loader passes that same pointer to AddWheel for driven wheels; the wheel stores
it at `+0x2a8`. No secondary-base adjustment or virtual dispatch is introduced.
The gearbox has no vptr or reconstructed base classes. Its descriptive class,
field and method names remain provisional, and `Powertrain.cpp` is not an
attested original translation-unit name.

`Vehicle::engineState` (+0x480) and `Tire::engine` (+0x2a8) are typed
`EngineGearbox*`; the `VehicleSpeedState` and `TireAux` views are gone
(2026-11-30). ~Vehicle and ~Bike call the shared empty destructor 0x00464e90 on
`engineState` before freeing it, so `EngineGearbox` declares `~EngineGearbox()`
and Powertrain.cpp defines it. `VehicleWheelAux`, the view at
VehicleWheel+0x2a8, remains: retyping it removes a forward declaration from
VehicleCore.h and that shift costs BikeRace::CreateRacers 6 bytes. The
boundaries fixture checks its two named fields against EngineGearbox.

Three boundaries require explicit treatment:

- The loader labels `gearArg` as a float, while the canonical constructor takes
  an integer at that stack position and stores its unchanged DWORD at `+0x1d8`.
  A `const int&` bit view preserves the original stack bits. It is deliberately
  not a numeric float-to-integer conversion or a claim that the original type
  has been recovered.
- UpdateThrottle consumes an unsigned byte. Connecting the former bool
  declaration preserves the complete callers, including their existing byte
  load/push behavior. The provider retains noncanonical nonzero byte values.
- DriveForce's last output is one float. Vehicle's provisional view calls the
  storage at `+0x280` a vector; the boundary passes its first float and leaves
  the following eight bytes alone. KrustyBike already uses a scalar view there.
  Vec3/Vector3 size and all component offsets are compiler-checked.

### Preservation and validation

Before applying these connections, private same-path baseline/current builds
covered Vehicle, KrustyBike, Bike, both affected sample aggregates and
GearRatios. All **1,033 nondebug sections and 5,189 relocation destinations**
remain identical under exactly five named substitutions, without byte, data,
extent or filename-storage exceptions. Evidence is in
`work/game-build/gearbox27/objects.json` and `renames.json`.

The retained regression checks **292 strict cases** and **28 complete partial
COFF fingerprints**. The latter include full function bytes and relocation
target identities; they do not promote incomplete matching bindings to strict
matches. Portable fingerprints normalize only recognized physical source-path
string suffixes. The independent whole-production-object comparison uses the
same physical checkout paths and has no such exception.

The native executable links the actual complete Powertrain object. It checks
six raw constructor DWORDs, including signed zero and nonfinite float encodings,
plus **48 throttle/force boundary cases**. Those cover all eight drive-cut bits,
cut-drive zero/reverse output, shared receiver addresses and canaries around the
scalar magnitude. This is local ABI evidence, not a racing test.

```powershell
$env:PYTHONPATH = '.'
$env:VC6_ROOT = (Resolve-Path work/vc6sp3-disc).Path
$env:MCM2_EXE = (Resolve-Path work/game/mcm2.exe).Path
python -m unittest discover -s tests -p test_vehicle_connections.py -v
python tools/build_game.py -j6
```

The isolated link report, from before the game linked, is
`work/game-build/build-jujsjh2x/report.json`. These checks do not establish
startup, menus or racing.

### Functions

GearRatios.h's inline functions, in the order of their first use.

#### The curve lookups

TorqueAtCurrentRpm and PowerAtCurrentRpm interpolate the torque and power
curves at currentRpm. They are inline in retail: the exact constructor and
DriveForce expand them where they use them. GearRatios.h defines them in
the class and tags them `//! codegen`.

#### TickShiftTimer

Vehicle::SimulateFrame counts the shift timer down to zero with this
inline. Retail loads dt before the timer, the order an inline function's
parameter gives; GearRatios.h tags it `//! codegen`.

## Vehicle default and pure virtual entries

The primary tables give two Vehicle definitions and one pure virtual:

| Entry | Vehicle `0x00558a84` | Bike `0x00550900` | KrustyBike `0x00554548` |
|---|---|---|---|
| Slot 87 | `0x00464e90`, `RET` | Inherits Vehicle | Inherits Vehicle |
| Slot 94 | `0x00464e90`, `RET` | Inherits Vehicle | Override `0x004963f0` |
| Slot 101 | Not present | CRT `_purecall`, `0x00534cfe` | Override `0x00496d10` |

`Vehicle.cpp` defines the two one-byte methods, ApplyCrashedControl and
UpdateForceFeedback, after the folded ApplyLaunchImpulse and ApplyAirControl
(`VehicleDefaults.cpp` until W4 U5). Their names are provisional and
distinct: a shared folded address does not make them the same method. Neither
default touches the receiver. The unit is provisional, the class's unit:
`0x00464e90` is an identical-code fold inside FollowCam.cpp's span, so it
places no owner and their place in the file is unknown (an `//! order` tag).
Vehicle.cpp holds Vehicle's other methods and emits its tables.

Bike's slot 101 is pure virtual. Its retail entry is the CRT error path, not
an empty game method, and `= 0` makes VC6 emit the `__purecall` relocation,
which the CRT library resolves. KrustyBike overrides it.

`tests/test_vehicle_default_slots.py` reads each retail table's
complete-object locator and type descriptor before checking the entries. It
compiles the Vehicle, Bike and KrustyBike units, checks the emitted target
names, and requires the same three object offsets in retail and in the
compiler output:

| Class | Primary | Secondary Character | Virtual GameObject |
|---|---:|---:|---:|
| Vehicle | 0 | 540 | 1472 |
| Bike | 0 | 540 | 1848 |
| KrustyBike | 0 | 540 | 5644 |

Both default bodies match retail strictly, in Vehicle.obj and in a copy
compiled from Vehicle.cpp's text. A native VC6 fixture links that copy (the
unit does not link on its own) and checks 512 qualified calls across 256 whole storage
patterns, with every byte and the surrounding guards kept, and asserts the
complete class sizes. It does not run the aborting purecall entry; the
emitted vtable shows that entry is selected.

With native `VC6_ROOT` and the private `MCM2_EXE` configured:

```powershell
$env:PYTHONPATH = '.'
python -m unittest discover -s tests -p test_vehicle_default_slots.py -v
```

## Independently identified gameplay defaults

Three existing provisional call views are defined in the units that hold their
classes' constructors: Mechanism.cpp (MovingPart), Powertrain.cpp
(EngineGearbox) and racesnd.cpp (RaceSound). `GameplayDefaults.cpp` held them
until W4 U5; each body is an identical-code fold, so the owner is provisional,
the class's unit. Each complete body matches authentic VC6 SP3 output:

| Existing declaration | Retail address | Complete body |
| --- | --- | --- |
| `MovingPart::~MovingPart()` | `0x00464e90` | 1-byte RET |
| `EngineGearbox::~EngineGearbox()` | `0x00464e90` | 1-byte RET |
| `RaceSound::NotifyContactImpulse(void*, float, int)` | `0x004de580` | 3-byte RET 12 |

These are separate ordinary definitions, not aliases to another class with the
same small body. Semantic names and original translation-unit ownership remain
provisional. The direct calls establish the individual boundaries below; they do
not establish complete identity with MovingPart, EngineGearbox, RaceSound
or any other source view.

### Destruction and receiver evidence

The complete strict `Bike` destructor at `0x00409a10` is 276 bytes. Its incoming
receiver is the virtual GameObject base at primary+0x738, not the primary Bike
pointer. It writes the primary vptr through receiver-0x738, then loads the
handlebar pointer through receiver-0x12c: primary+0x60c. A null check guards the
call at `0x00409acc`; ECX receives that unchanged pointer. The same pointer is
then passed to operator delete at `0x00409ad2`.

Bike's loader allocates 0x4c bytes at `0x00407da2`, calls constructor `0x004a23a0`
at `0x00407dce` with the original allocated pointer in ECX, and stores the result
at primary+0x60c at `0x00407dee`. Its three arguments are the literal
`Handlebars`, the model root and steering owner. The complete 48-byte constructor
stores node+0x40, owner+0x44 and zero+0x48. That is MovingPart's strict constructor
(src/krusty2/Mechanism.cpp), and Bike's handlebars are now a `MovingPart`.
LoadBike remains an existing nonexact function, preserved in full by its whole
object pin. The producer excerpt is not described as a newly strict loader.

The complete strict `Vehicle` destructor at `0x00526380` is 319 bytes. Its
incoming virtual GameObject receiver is primary+0x5c0. Loading receiver-0x140
therefore obtains primary+0x480, the engine-state pointer. The nonnull pointer
is passed unchanged to the empty destructor at `0x0052640f`, then to operator
delete at `0x00526415`. The full strict 1,373-byte LoadVehicle allocates 0x1e4
bytes, invokes the actual gearbox constructor at `0x005260df`, and stores the
returned pointer at primary+0x480. The canonical 1,542-byte gearbox constructor
also matches strictly. No complete field-type equivalence is inferred from
these construction/destruction boundaries.

The retained test checks raw primary and virtual-base COL offsets/type names,
the actual instructions above, and independently compiled header layouts.
Neither subordinate provisional record has a vtable. Their destructor identity
comes from the owning allocation and delete sequence, not shared RET bytes.

### Race callback boundary

KrustyBike's primary vtable `0x00554548` slots 3/4 point to the complete strict
109-byte and 112-byte overrides at `0x0048dbf0` and `0x0048dc60`. They reach the
callback through primary+0x740, then context+0x44, without adjusting that
callback receiver. The strict complete KrustyBike loader retains its context
argument at primary+0x740. The callback's apparent class purpose remains
provisional; no concrete event-handler allocation or broader class identity is
claimed here.

Three direct calls, `0x0048dc0e`, `0x0048dc52` and `0x0048dcc5`, push exactly
three DWORD arguments: code, float bits and the unchanged primary KrustyBike
pointer. One arm supplies float zero; the other two copy the argument's pointed
float bits. The complete target returns while consuming 12 stack bytes and
accesses none of the receiver or argument data. The retained test checks every
actual COFF call relocation against its distinct decorated declaration as well
as the raw retail instructions. It does not invoke unrelated same-address
methods or change virtual slots.

### Narrow declaration ownership and preservation

MovingPart comes from src/krusty2/MovingPart.h, the one declaration Tire,
Shock and Bike share. EngineGearbox is declared in GearRatios.h; ~Vehicle and ~Bike
call 0x00464e90 on `engineState` (Vehicle+0x480) before freeing it, which is what
identifies the gearbox destructor. NotifyContactImpulse is declared in RaceSound.h: KrustyBike calls it on
the race's RaceSound (BikeRace+0x44). There is one
definition of each class.

The three definitions need only these narrow headers. The test copies them
from their units' text after the headers and compiles the copy without project
include paths into one 82-byte directive section (RaceSound.h's Windows headers
add `uuid.lib`) and three 16-byte code sections,
with no imports, nondebug relocations, data or CRT initialization; the native
link below uses that copy. In their units each is a one-section addition
(objproof, U5), and the test checks each strict in its unit's object too.
No original include order is claimed.

All nine identified old canonical/sample include consumers preserve **1,072
nondebug sections and 5,226 relocations** byte-for-byte, including every partial
function, private initializer and constant. There are zero symbol mappings or
excluded regions. Retained portable pins normalize only the nine enumerated
source filenames. The focused test checks **247 complete strict bodies** and
the five direct default-call sites. All old object bytes and destinations remain
required; no partial pin or score is relaxed.

### Finite native ABI checks

The fixture separately links the copy's object. Its 3,072 calls cover
256 initial page patterns, all three methods and four receiver addresses:
aligned accessible, unaligned accessible, protected-page and null. The callback
also receives a protected-page `who` pointer. Every invocation must complete
without an exception and leave the entire readable page unchanged. Actual
constructor-free, out-of-line call relocations are verified; no wrapper replaces
the implementation and no retail code is dispatched by this executable.

These are deliberately bounded VC6/x86 call-boundary observations on prepared
storage. Null, inaccessible and unconstructed receiver calls are not portable
C++ lifetime claims. The complete RET/RET12 byte comparisons establish the
callee stack contract; the finite native calls additionally observe successful
return and absence of receiver/argument-data access. The fixture does not run
the owning destructors, operator delete, gear simulation, sound callbacks or
an integrated race. Existing constructor/provider dependencies remain separate.

```powershell
$env:PYTHONPATH = '.;tests'
python -m unittest test_gameplay_defaults -v
```

Real game build `build-piwu0zg2` compiles all 265 translation units and removes
exactly these three unresolved names: **213 -> 210**, with no additions. All
264 prior production objects preserve 10,709 nondebug sections and 45,818
relocations without name mappings or filename exclusions. The nine identified
header consumers independently preserve all 1,072 sections and 5,226 relocations
at their actual source paths. Both old and proposed retained pins were checked.

All three definitions also match strictly in the actual game-command object,
whose complete four-section layout has no imports, storage, CRT entries or
nondebug relocations. The actual-path retained test passes 211 strict checks
and 3,072 native calls. Three new calibration rows are strict; two share one
retail address/extent, and no new retail address is claimed.

At this slice the final source build was still unlinked (it has linked and raced since; see [BUILDING](BUILDING.md#building-the-game-from-c)). Successful startup, integrated menus
and racing are not established by these default implementations.
