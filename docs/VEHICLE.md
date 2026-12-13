# Vehicle.cpp

`src/krusty2/Vehicle.cpp` with `VehicleCore.h` (the class) and `Vehicle.h`
(the types the unit's code uses): the vehicle on top of the physics
character, its wheels, shocks, engine and steering, the controls, crashes and
respawns, and the frame's simulation step. The unit's `__FILE__` evidence and
bracket are in [ORIGINAL_UNITS.md](ORIGINAL_UNITS.md#physics-unit-evidence);
the definitions follow retail order
([ORIGINAL_UNITS.md](ORIGINAL_UNITS.md#definition-order)).
[PHYSICS_VALIDATION.md](PHYSICS_VALIDATION.md#vehicle-and-bike-round-out)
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
  [VEHICLE_DEFAULT_SLOTS.md](VEHICLE_DEFAULT_SLOTS.md) checks the three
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
  PHYSICS_VALIDATION.md has what the destructor frees and Tick's direct call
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
  [PHYSICS_VALIDATION.md](PHYSICS_VALIDATION.md#vehicle-and-bike-round-out)).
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
  [VC6_OPERAND_ORDER.md](VC6_OPERAND_ORDER.md#31-the-cross-product-copy)).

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

`0x00525e20`; [PHYSICS_VALIDATION.md](PHYSICS_VALIDATION.md#vehicle-and-bike-round-out)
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
[PHYSICS_VALIDATION.md](PHYSICS_VALIDATION.md#vehicle-and-bike-round-out) has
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
in [PHYSICS_VALIDATION.md](PHYSICS_VALIDATION.md#vehicle-and-bike-round-out);
`!= 0.0f` in the abs test also leaves the compare ahead of the store.

### GetAverageGroundNormal

`0x00528400`. VehMean and VehNormalizedV, which GetContactGroundNormal uses as
well, are the shapes the operand-order facts in PHYSICS_VALIDATION.md give: the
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

### IsPovHatPressed

`0x00529200`. Retail tests the argument as an int (the callers pass a flag)
and then reuses the same stack slot as GetPovAngle's float out-buffer (tier 2).
Retyped as float, the test becomes an FPU compare, the callers' pushes change
and slots 77 to 83 lose their exact match, so it stays an int read through the
`(float*)&arg` pun.

### ApplyShockForces

`0x00529450`.
[PHYSICS_VALIDATION.md](PHYSICS_VALIDATION.md#vehicle-and-bike-round-out)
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
[PHYSICS_VALIDATION.md](PHYSICS_VALIDATION.md#vehicle-and-bike-round-out): the
guarded do-while scans of the first two give retail's unrotated back edges
(`jge exit; jmp top`), the for loops of UpdateScrapeEffect its rotated ones
(`jl top`).

### RotateByAngularVelocity

`0x0052a6a0`. Both squared lengths go through VehSqLength, which reads y, x
and z first and sums `z*z + (x*x + y*y)`, as retail's x87 sequence shows
([PHYSICS_VALIDATION.md](PHYSICS_VALIDATION.md#vehicle-and-bike-round-out)).

### SimulateFrame

`0x0052a940`. Not exact: 3229/3254, same size. The shapes it needs and what
is left, with the 30 control-flow forms tried, are in its `targets.json` note;
[FAR_MISS_TRIAGE.md](FAR_MISS_TRIAGE.md) row 92 has the triage. The phases
the source's description lists are read from the calls (tier 3).

### ComputeWheelForwardAlignment

`0x0052b790`. VehLenSqZ sums `z*z + (x*x + y*y)` through a reference: the
grouping and the helper give retail's x87 order
([PHYSICS_VALIDATION.md](PHYSICS_VALIDATION.md#vehicle-and-bike-round-out)).
