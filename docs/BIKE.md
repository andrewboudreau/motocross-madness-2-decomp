# Bike.cpp

`src/krusty2/Bike.cpp` with `BikeCore.h` (the class): the motorbike on the
vehicle ([VEHICLE.md](VEHICLE.md)), with its two wheels and handlebars, the
rider and his poses, the wrecker that takes him in a crash, and the bike's own
collision response, crash tests, steering, air control and lean correction.
KrustyBike.cpp derives the racing bike from it. The unit's `__FILE__`
evidence and bracket are in
[UNITS.md](UNITS.md#physics-unit-evidence); the definitions
follow retail order
([UNITS.md](UNITS.md#definition-order)).
[MATCHING.md](MATCHING.md#vehicle-and-bike-round-out)
has the unit's large functions and the x87 operand-order facts measured on it
and on Vehicle.cpp.

The `//!` tags in the source point at the entries below, which hold the
evidence, the status and the forms tried. Scores are strict, relocations
resolved, as the command below measures them; [NONEXACT.md](NONEXACT.md#bikecpp)
has the linked census's diagnosis of each function not yet exact. Reproduce:

```bash
python tools/run_physics_samples.py --strict --source src/krusty2/Bike.cpp \
  --vc6-root "$VC6_ROOT" --exe "$MCM2_EXE"
```

## Class layout

- RTTI, vtables and vptr writes: `python3 tools/find_class.py Bike`. The
  tables sit at +0 (`0x00550900`), +540 (`0x005508cc`, the
  D3DIMSoultreeCharacter base) and +1848 (`0x0055085c`, the GameObject
  virtual base).
- `sizeof(Bike)` is 0x764; the header asserts it as `0x738 + 0x2c`. Bike's
  last own member (steamEmitter) ends at 0x734, where the compiler places the
  vtordisp, and the virtual base follows at 0x738.
- The constructor `0x00407700` ends `ret 8`: `flags` and the hidden
  most-derived flag. It passes the flags to Vehicle's constructor `0x005257a0`
  as (flags, 0), runs GameObject(1) first when most-derived, and calls
  Bike::ResetDynamicState(165.0f) directly. It lies after ResetDynamicState
  `0x00407630` and before Bike's first `__FILE__` reference (`0x00407c3a`), so
  it is Bike.cpp's by contiguity.
- `~Bike`'s body `0x00409a10` is entered through the scalar deleting
  destructor `0x0040ca50`, through the vtordisp thunk `0x0040ca40` in slot 0
  of the virtual base's table; `~Vehicle` `0x00526380` runs after it.
  RemoveCollisionPoint `0x0043a5e0` is CollisionPoint.cpp's. The handlebars go
  through MovingPart's empty out-of-line destructor, folded into the shared
  stub `0x00464e90`. The body has no `__FILE__` reference, so its place in the
  unit rests on the bracket alone.
- InitForceFeedback is empty (Vehicle's sets a 0.5 gain). The linker folded it
  (/OPT:ICF) into the same stub `0x00464e90`, so its place in the unit is not
  known.
- SwitchToBikeCollision is pure in Bike; NAMING.md has its slot and
  KrustyBike's override.
- As in Vehicle.cpp, the physics character's `collisionPoints` is read through
  casts at the use site (`VehicleContact**`, `CollisionPoint**`): inline
  accessor functions cost UpdateLocalCenterOfMass `0x00406750` its exact match,
  as VC6 then loads poseNode before the float arguments
  ([VEHICLE.md](VEHICLE.md#class-layout)).
- Member and method names are provisional (tier 3) unless NAMING.md gives
  another tier, and the source's descriptions of the functions are readings of
  the decoded bodies (tier 3). The name evidence that sat in the source is in
  [NAMING.md](NAMING.md#name-evidence-from-source-comments).

## Data and views

- Vec3Call's constructor (Vec3Call.h) is the 25-byte out-of-line Vec3 constructor
  `0x00404e60` that several units share
  ([BOUNDINGBOXTREE.md](BOUNDINGBOXTREE.md#out-of-line-vector-constructors)). Vec3.h's constructor is
  inline, so the view is how IntegrateSteerTorque calls the out-of-line copy
  at the sites where retail does. BikeVec3ScaleAssign (VectorScaleAssign.h)
  calls Bike.cpp's own COMDAT copy of `Vec3::operator*=`, `0x0040ae00`.
- ApplyCollisionEvent's views: BikeContactSet reads the collision object's
  hit point (+0xa0) and normal (+0xac), BikeCollisionEvent the event's other
  party (+0x60), and BikeKindParty a kind 0x3ea party's contact record (+0x5c)
  and body (+0xc4). BikeBodyObj is a PhysicsBody whose slot 43 is
  GetWorldAngularVelocity; its inverse inertia diagonal is read 0x14 apart
  (+0x1d0, +0x1e4, +0x1f8). NAMING.md has the names.
- BikeQuadTreeHead and BikeTireObject: a Tire is first a CollisionObject,
  which derives from QuadTreeObject (12 bytes) and then from GraphicsTest, a
  GameObject, so LoadBike converts the new wheel to its GameObject at +0xc
  (the base offsets at the top of Tire.h).
- The unit's Math3D vector set `0x00407880..0x004079bb` (vectors from
  `0x005778a8`) is in [UNITS.md](UNITS.md#dynamic-initializers-e-and-unit-attribution) and
  [MATCHING.md](MATCHING.md#per-unit-vector-initializers-and-collision-callbacks).

## Vehicle's methods

Ten of Vehicle's virtuals are defined here, at their retail places among
Bike's methods (moved from VehicleMethods.cpp, 2026-12-07): LoadBodyAxes and
StoreBodyAxes after ClassifyGroundContact (`0x0040c4c0`, `0x0040c540`),
GetSpawnProtectionDuration, IsSpawnProtected and CanCrash after
ApplyLaunchImpulse (`0x0040c880..0x0040c8ad`), and GetRespawnKey,
ResetCrashTimer and the three effect tests after SimulateFrame
(`0x0040cac0..0x0040cb9b`). Nothing calls them directly; the Vehicle, Bike
and KrustyBike tables hold them. They are not copies of inline methods that
Bike.obj kept: VC6 emits a class's inline virtuals right after the first
function that stores its table, and written in VehicleCore.h's class they
follow Bike's constructor (measured with this unit; so does EffectiveLoadWeight
written in BikeCore.h's), where retail has only the vector set's initializers.
So this file defines them (strong inference). Slot 36 ResetBodyOrientation
`0x0040c710`, between the first two groups, is in VehicleReset.cpp; slot 92's
`ret 8` `0x004a6ba0` stays in VehicleMethods.cpp, a fold that Character's
table shares ([BIKE.md](#vehicle-primary-vtable-methods)).

Retail closes Bike's code in another order than our object. The deleting
destructor and the four thunks of the virtual base's table
(`0x0040ca40..0x0040cabd`) follow SimulateFrame and precede the last group
and Bike's methods from EffectiveLoadWeight on; VC6 puts them after the last
definition of the file. Vehicle.cpp has the same order: its thunks
(`0x0052b620..0x0052b69f`) follow SetSpawnProtection and precede
ApplySteerRate. The tail written as in-class or `inline` definitions, or a
`#pragma optimize` after SimulateFrame, leaves the thunks last; this is open.

## Functions

In source order. Exact unless the entry says otherwise.

### ApplyCollisionEvent

`0x00405190`. Not exact: 1771/2874 (2865 bytes against 2874), 712 of 742
instructions aligned, frame 0xac as retail;
[MATCHING.md](MATCHING.md#far-near-miss-triage) row 28 has the triage. The shapes
it needs:

- staticArm, kind 0x3e8's contact arm, is declared at function scope and
  keeps its own frame slot (retail's 0x88); in block scope it shares one and
  the frame is 0xa0.
- The kind 0x3ea interpolation goes through a named copy `prev` of
  previousPoint: retail adds a struct copy (integer moves into the low
  temporaries), as a named copy does.
- The static branch crosses a copy of the angular velocity and passes the
  sum through the same stack slot, so both reuse the function-scope `tmp`
  (frame 0xb8 to 0xac).
- otherVel is left uninitialised (the no-body join reloads it), and the
  velocity-or-null argument is an assignment and an `if`
  (`int otherVelOrNull = (int)otherVel;`, then 0 for three kinds), not a
  conditional expression: retail stores otherVel first and overwrites it with
  an immediate 0. Together the two give retail's entry `xor ebx, ebx` (280 to
  1745).
- The other party's speed sums `z*z + (x*x + y*y)`.
- The angle ladder's 30-degree bound is the literal 0.5236f (`0x005507d8`),
  not pi/6, and `ang < 0.0` compares with a double literal, as in retail.
- The bike-on-bike case sets `other` before `notifyOther = 1` (1758 to 1771,
  census 0.773 to 0.776; `tools/variant_checks.py` finds retail's stores in
  that order, +0x55 and +0x58; `tools/mutation_search.py`, 2026-12-19).

Left: the frame-slot offsets of the point velocities, `blend` and the scaled
0x3ea temporary, and the second copy in the kind 0x3ea interpolation. Retail
reads previousPoint from the body again for the subtraction and copies it a
second time for the `+ prev` (+0x752..+0x7a2), where ours subtracts the named
copy `prev` formed once (+0x761): 6 instructions against 9, the whole gap
between 673 and 676 instructions in the strict census. Kind 0x65, the
wrecker's tag, would reach the static solver with angScale unset; both
callbacks drop that kind first. The forms tried are in its `targets.json`
note. 2026-12-19, not kept: `otherVel = &other->velocity` after
`otherNode` (1775, no retail operation anchors the order); `blend` in the
kind 0x3ea block (otherVel points at it after the switch, so the scope
cannot narrow); the `CanCrash()` accessor in place (1766); the accessor
and tail kinds find nothing else.

2026-12-19 (census 0.776, strict 1771): retail copies previousPoint twice
(y and z to [esp+0x38]/[0x3c] with x read from the body, then a full copy at
[esp+0x10..0x18] for the add). `+ other->body->previousPoint` in place of
`prev` 677/677 instructions but census 0.700; the subtraction straight from
the body with no copy 0.779 (strict 1803), which drops both of retail's
copies and is not kept; a `cur` local 0.704; prev written first in the
addition unchanged. `tools/frame_search.py` (budget 6) finds nothing.

2026-12-20: a typedef-prefix scan (k = 0..63 typedefs ahead of the unit,
`tools/sweep_variants.py`, 64 compiles) is flat at 1771/2874; shift score
0.727 (census 0.776). The gap is the previousPoint copy shape recorded above;
the kind arms do not share a cross-jumped tail, so the CROSS_JUMP rule names
no other arrangement.

### Collision callbacks

BikeCollisionCallback `0x00405cd0` and BikeStaticCollisionCallback
`0x00405d70`, the bike's version of SoulTreePhysics.cpp's pair. LoadBike
stores them in the collision object's onHitCallback and onHitByCallback
([MATCHING.md](MATCHING.md#per-unit-vector-initializers-and-collision-callbacks)).
The kind filters are decoded from the bodies (confirmed).

### Vector helpers

- BikeNormalized: GetContactGroundNormal `0x0040c8b0` and
  GetPivotAndForwardAxis `0x0040ce60` pass it operator temporaries
  (`(front + rear) * 0.5f`, `front - rear`). Only then are the vector's
  components newer than the scale factor, so each scaling loads the component
  first; a Vec3 built component by component leaves x scalar-first
  ([MATCHING.md](MATCHING.md#vehicle-and-bike-round-out)).
  ComputeGroundNormalAndTurn passes it a named cross product.

### ComputeGroundNormalAndTurn

`0x00405db0`. The in-place normalisation of `*out` goes through
BikeNormalizeInPlace. Written in the body, `*out`'s components keep older
leaves and the cross product that follows loads `out` first in its second and
third terms; retail's order is that of fresh leaves, in the order the cross
product creates them ([OPERAND_ORDER.md](compiler/OPERAND_ORDER.md)).

### DistributeContactForce

`0x004060c0`. Not exact: 1677/1678, one SIB order. The second contact loop's
load addresses `[eax + ecx]` where retail has `[ecx + eax]`; Vehicle's
DistributeContactForce gets retail's order from the same loop, and removing
both BikeWheelDistance calls of the two-wheel branch flips it. Forms tried,
none better:

- BikeContactDistance for one or both wheel distances (3/5) and
  BikeWheelDistance in the contact loop (55/79) are worse.
- All 1677 unless noted: i, active or total cleared early (at the
  top or after contactTotal, 12 combinations); `active = 0` before
  `total = 0.0f` (1676); `last` initialised (71 to 184); an inline element
  accessor over (list, i), (i, list), (this, i), (i, this) or a byte offset,
  in the first, the second or both loops; a list local in the second loop.
- 2026-12-19, all 1677: `wheelsInContact` tested in place of the `mode`
  local, `lf / (lf + lr)`; lr computed before lf is 1102. mutation_search
  over every kind (48 variants, then 54 with up to 400 sites) and single redundant
  parentheses (4 sites) are flat.

Earlier forms are in its `targets.json` note.

2026-12-20: a typedef-prefix scan (k = 0..63 typedefs ahead of the unit,
`tools/sweep_variants.py`, 64 compiles) is flat at 1677/1678.
`tools/register_web.py`: one point swap (eax/ecx at +0x172, the SIB order
above). Stays R.

### ComputeDriveTorque

`0x00406840`.
[MATCHING.md](MATCHING.md#vehicle-and-bike-round-out)
has why v.x is scaled by the assignment that computes the factor
(`v.x *= (s = ...)`): retail multiplies v.x by the fresh value and v.y and v.z
by the stored copy.

### SelectRiderPose

`0x00406ae0`. Not exact: 2381/2396 (2359 bytes of code, one pad byte and the
4- and 5-entry jump tables at `0x00407418`/`0x00407428`; the extent matches),
606 of 607 instructions aligned; [MATCHING.md](MATCHING.md#far-near-miss-triage) row
79 has the triage. The shape is KrustyBike's override (`0x0048e3e0`,
KrustyBike.cpp), which retail compiles the same way:

- The pose index is rounded with retail's inline-asm fistp helper
  (FloatToIntFistp.h, [INLINE_ASM.md](compiler/INLINE_ASM.md#inline-asm-float-to-int-helper)).
  It rounds under the x87 control word, to nearest-even by default, so
  `fistp(v - 0.5f)` is floor(v) except that an integral v goes to the even
  neighbour; the asm block also gives retail's ebp frame. A plain `(int)`
  truncated: one index too low, with poseBlend above 1, for half the steer
  range.
- It returns void, as KrustyBike's does: no path makes a result and the
  callers ignore eax. An int return added `xor eax, eax` to every exit and
  stopped the shared tails merging.
- The clamps are by-value inline helpers (BikeAtLeast, BikeAtMost,
  BikeRange): retail copies each memory limit into a frame temporary, keeps
  each clamped value in memory and rereads controlInput.x at every use.
- Every clamp takes its expression straight (`poseParam = BikeRange(EXPR, lo,
  hi)`): retail repeats each clamp arm (its own `fst [ebp+8]` and lower-bound
  test, then a jump into the shared upper test), and one shared
  `x = EXPR; BikeRange(x, ...)` let VC6 cross-jump the arms (candidate 2168
  bytes, 827/2396). Steer case 1 has the state store inside each arm, as
  retail lays it out.
- BikeAtLeast is `x > lo ? x : lo` (retail's `test ah, 0x41; jne` to the
  shared lower-bound exit; `x <= lo ? lo : x` gave an inline exit per arm).
- The smoother step goes through BikeAtMost (`fld time; fld t; fcomp st(1)`),
  the crossover's case 1 stores poseParam before the state, and
  `(t * -0.25f) + 1.0f` is retail's `fmul -0.25; fadd 1.0` (unparenthesised,
  VC6 folds it to `fmul 0.25; fsubr 1.0`).
- One function-scope `idx` (retail's single `[ebp-4]`), and the steer lead
  named before the pose stores, where retail reloads smoothedValue.
- `(lead * 3.99f) - idx`: unparenthesised, VC6 schedules the crossoverPose
  test and the poseState store between the fmul and the fisub (2367).

What remains is one instruction. In the smoother reset retail loads the
smoother pointer (`esi+0x644`) and 1.0f between `fld poseSmoothTime` and
`fcom FLT_MAX`; VC6 issues the fcom first. The reset is BikeA644::Reset(tc,
rise, fall) (Bike.h), the expansion this function, KrustyBike's override and
the exact ResetDynamicState share.

- Tried without effect: a reset helper taking `(BikeA644*, float)` or
  `(BikeA644*, tc, rise, fall)`, the two declarations swapped,
  `!(initialTime == FLT_MAX)`, the int store `smoothedValue = 0`.
- Worse: the zero store before the time read (VC6 then loads after the store,
  2373), reading poseSmoothTime twice (a reload, 252), `FLT_MAX != initialTime`
  (303).
- Member-helper forms after FollowCameraEase::Set and VehicleSmoother::Reset,
  all identical (2381 here, 2729 in KrustyBike): Reset(tc, rise, fall);
  Set(0.0f, tc) with the limits stored after; Set(value, tc, rise, fall); a
  chained Reset(tc).SetLimits(1, -1); a `BikeA644&` local; the field typed
  float; an `== FLT_MAX` empty arm; a `one` local for 1.0f. Set then
  SetLimits through poseSmoother reloads it after the stores (890 in
  KrustyBike); a double tc compares against a qword constant.
- Diagnosis: VC6 SP3 keeps `fld m32` and its `fcom m32` adjacent in every
  spelling tried. The x87 forms of a 40-form standalone reduction of this
  block (this in esi; a `const float&` tc or a reread member compares as an
  integer instead), /G3 to /G6, /Op, /Oa, /Ow and /Ob2 all give the
  candidate's order, and one to eight dead `g_probe[i] = i` stores at nine
  places in KrustyBike's copy (the block, the function top, the fistp sites)
  never move the fcom. The integer work lands between them only when the
  compare waits on a second x87 op (`FLT_MAX != t` gives `fld; fld; mov; mov;
  fcomp st(1)`). Retail's order is the only `fld m32; mov; mov; fcom m32` in
  the executable (both copies); EcoSystem's TestDistance `0x00456890` has the
  same kind of residue (integer loads ahead of an fmul).

Emu case `bike_select_rider_pose`.

2026-12-20: a typedef-prefix scan (k = 0..63 typedefs ahead of the unit,
`tools/sweep_variants.py`, 64 compiles) is flat at 2381/2396.
`tools/register_web.py`: point swaps only (eax at +0x938/+0x93a); the two
reordered instructions are the fcom residue above. Stays R.

### UpdateRiderPose

`0x00407440`. Not exact: 188/485, candidate 474 bytes, 115 of 135
instructions aligned (match_one, 2026-12-07);
[MATCHING.md](MATCHING.md#far-near-miss-triage) row 87 has the triage. Both clamps
are nested BikeMin/BikeMaxF calls: the crash pose is
`BikeMin(BikeMaxF(t, 0.25), 0.75)` and the vertical-acceleration lean
`BikeMaxF(BikeMin(a, 32.2), -32.2)` (retail tests 32.2 first, from the
helper's by-value copy). The lean divides by 32.2 (`a / 32.2f`): VC6
multiplies by the unrounded reciprocal, `__real@4@3ff9fe68f14b5d706000`,
which is retail's `0x00550790` (VehicleCamera reads it too). LoadBike's
`0.0310559f` literals read the rounded copy, `0x00550ad0`. Left:

- Retail keeps the dead `cnt += 2` store (`add ecx, 2; mov [esp+0x10], ecx`)
  in the lean poses' arm, whose tail the `idx > 2, idx != 10` arm shares. VC6
  drops it, also when it is written in both arms or stored through the
  unnamed float argument.
- Register roles: retail has idx in edi, next in ebx, step in eax and cnt in
  ecx; ours are reversed, and declaration order has no effect.

Tried, inert or worse: no cnt local, `cnt += 2` before `next = idx + 1`,
`if (crossoverPose)` without the step local, `next` initialised where it is
declared. Emu case `bike_update_rider_pose` is clean.
Not taken (2026-12-19, tools/mutation_search.py): `next = idx + 2;` moved
ahead of the lean-blend `if` raises the census score from 0.858 to 0.955
(194 of 485 strict, 474 bytes) but forms next before that block, where
retail forms it after (`0x0040756a`).

2026-12-20: a typedef-prefix scan (k = 0..63 typedefs ahead of the unit,
`tools/sweep_variants.py`, 64 compiles) is flat at 188/485; shift score 0.806
(census 0.858). Retail's lean arm, when idx is not the wheelie pose, jumps
(`jne` at `0x0040756d`) into the final else arm's `add ecx, 2; mov [esp +
0x10], ecx` (`0x0040757e`): the "last arm's copy" row of
[CROSS_JUMP](compiler/CROSS_JUMP.md#the-rule), so both arms held `cnt += 2`
and the tail is merged, not missing. Written that way (`else cnt += 2;` after
the wheelie test) VC6 still drops both stores (188/485, 474 bytes): the gap
is the dead store, not the layout.

### LoadBike

`0x004079c0`. Not exact: 6428/6745, candidate 6745 bytes, every call, EH state
and x87 sequence in retail order;
[MATCHING.md](MATCHING.md#vehicle-and-bike-round-out)
describes it and [MATCHING.md](MATCHING.md#far-near-miss-triage) row 68 has the
triage. The shapes it needs:

- BikeFindWheelKind returns early, which keeps the matched kind in a
  register: retail zeroes esi on the loop's exit and loads the match out of
  line. The names compare with the CRT `_stricmp` (`0x00536070`).
- BikeDistance, the shock arm's length, names all three squares: retail
  stores dx*dx and dy*dy and keeps dz*dz on the stack before the sum, and with
  dz*dz inline VC6 folds dy*dy into it. The wheel base uses the plain
  accumulated form, BikeDistanceAcc. Both answer 1 for a unit squared length,
  as every Vehicle and Bike length helper does.
- AddWheel is two calls whose common tail VC6 merges: retail pushes the
  engine argument in each arm.
- The wheel rows write `wheelMass * (1.0f / 12.0f)` in each gain, which VC6
  makes one common subexpression (a named factor gives 5268 either way).
- The inline shock takes the {800, 400} table before the {1700, 1000} one,
  and the roll table comes before the grip table, for retail's store order.
- VehicleSmoother::Reset stores the blend factor only on the branch that
  takes a new time constant, which makes the size exact
  ([VEHICLE.md](VEHICLE.md#data-and-views)).

What differs: the stack slots of the register spills (retail keeps wheelPos,
the loop index and the front and rear z at 0x10, 0x14 and 0x28), the frame's
low 0x30 bytes, the store scheduling of the local string tables and the Vec3
constants, the x87 stack use of the rider and wheel inertia rows, and the
steer smoother's inline constructor (retail stores the time constant right
after the value). Its `targets.json` note has the forms tried. The names of
the per-wheel settings and of the arguments a callee does not fix are tier 3.

2026-12-20: a typedef-prefix scan (k = 0..63 typedefs ahead of the unit,
`tools/sweep_variants.py`, 64 compiles) is flat at 6428/6745; shift score
0.927 (census 0.955). The AddWheel arms already merge as retail's; the gap is
x87 stack order and spill homes, which no layout rule touches.

### CreateWrecker

`0x00409420`. BikeAttachBone is `__forceinline`: retail expands the same
sequence at each of the fifteen bones, and a plain call does not reproduce
the bytes (the original was perhaps a macro or an inline member, tier 3). It
also needs the placement operator delete's declaration, for the EH unwind
frame. [WRECKER.md](WRECKER.md#bike-and-wrecker-connections) has the
Wrecker calls.

### EvaluateCrash

`0x00409b30`. The clamped step is its own local: VC6 coalesces it into dt's
slot, which leaves retail's self-copies (`mov ecx, [dt]; mov [dt], ecx`) on
both pass-through arms. The crashState test returns crashState itself (retail
reaches the epilogue with it still in eax, past the `xor eax, eax`). The dot
order, the fdivr (a float local before 1/x), the lieLimit local (fcompp) and
the `impulse * invMass > step * impactAccelLimit` compare order are retail's.

### IntegrateSteerTorque

`0x0040a520`. Not exact: 2084/2272, candidate 2272 bytes, the same calls and
control flow;
[MATCHING.md](MATCHING.md#vehicle-and-bike-round-out)
describes it. The shapes it needs:

- Vec3Call and Math3D.h's out-of-line call views (Vec3SubtractCall
  `0x00421d00`, Vec3ScaleCall `0x005015b0`, Vec3DotCall) give retail's
  temporary-then-copy shape; each scoped `callResult` keeps a returned
  temporary and its copy.
- Each contact's axis is a reference, so its address stays in edi for the dot
  and the scale, and the zero arm comes first (`if (d >= 0)`: `test ah, 1;
  jne <scale>`): 447 to 1667. `base` initialised where it is declared: 1671.
- The gain products are float locals (gx, gy, gz), which VC6 keeps on the x87
  stack while it scales each by the stored k; the increment is a named
  `delta` (retail copies it through a temporary before the adds); and
  `(len * stepTime) * sign` keeps retail's left-to-right product: 2080 and
  retail's 2272 bytes.
- In the left-contact-only arm `driven = 1` comes before the subtraction
  (retail sets ebx ahead of the call): 2112.
- BikeDotZ sums z + (x + y), the order retail evaluates.
- Behaviour (`tools/emu_cases/bike_steer_torque.py`): both left-contact arms
  store the point minus wheelCenter into `offset` and dot `base`, like the
  right arms; the earlier `torque = ...; dot(torque)` reading differed in 140
  of 600 runs. The fix cost 28 positions (2112 to 2084): the push and offset
  frame slots swap, and declaration order is inert.

Left: the out-of-line operators' return temporary and `base` swap slots
(retail has base at 0x38 and the temporary at 0x44); every cross product
loads the multiplicand stored first (spin.x, push.x) second, where VC6 loads
it first (all 64 operand orders and all 64 parenthesisations of a local cross
helper compile the same); and the `test al, al` of the airborne test is
scheduled earlier. Two products read their factors the other way round:
ours `fld [esp + 0x20]; fmul [esp + 0x34]` at +0xa6 and `fld [esp + 0x20];
fmul [esp + 0x30]` at +0xb4, retail the reverse. The masks hide this, but
these four operands read other values than retail's (the census counts 4
misreads), so this is an exchange of operands, not a renaming of slots.

- Inert: the declaration order of push, base, torque and offset and of len
  and result; push declared per branch (1555); spin, d or lenSq at function
  scope.
- Per component (against
  [PATTERN_CORPUS.md](compiler/PATTERN_CORPUS.md) section 6): in the airborne
  cross retail loads spin.y before torque.z and torque.x but spin.x after
  torque.z and torque.y, so only spin.x acts like a directly stored frame
  word. A component-wise or constructed spin gives 269,
  `torque = weightForce * 0.25f` 238, and `axis * radius` the base bytes.

In the air the front wheel's spin torque is computed and never used; retail
computes it too (the airborne cross above).

2026-12-20: a typedef-prefix scan (k = 0..63 typedefs ahead of the unit,
`tools/sweep_variants.py`, 64 compiles) is flat at 2084/2272; shift score
0.793 (census 0.810). The exchanged product operands are leaf order, not
layout; nothing new.

### ApplyAirControl

`0x0040aec0`. The new speed after the lean-plane steer reads y, x and z into
copies: retail loads each once and squares the registers. The force is
normalised in place inside the call guard (zero assigned on the zero path,
`operator*=` otherwise), as retail writes the unit vector back into force's
slot; an inline helper taking `Vec3&` flips the operand order of the heading
dot. The pivot is read through a `const Vec3&` local, and the angular-velocity
decay uses `operator*=`, which keeps the wobbleStage load below the decay
stores.

### ComputeRotationPivot

`0x0040b600`.
[MATCHING.md](MATCHING.md#vehicle-and-bike-round-out)
has the shapes: the both-wheels midpoint assigns scratchVector in its own
statement before the transform, so the transform's result reuses a dead
temporary slot, and the one-wheel path nests the by-value out-of-line
operators `0x00421cb0`/`0x00421d00` around the constructor chain in one
statement. BikeOolSub, BikeOolAdd and BikeOolHalf build their results through
the out-of-line constructor `0x00404e60` there, and named `const Vec3&` rear
and front locals give retail's register pair.

### ApplyLeanCorrection

`0x0040ba30`.
[MATCHING.md](MATCHING.md#vehicle-and-bike-round-out)
has the shapes: the lean error goes through a float local (retail stores
leanError before reserving `_finite`'s argument), RotateAboutPoint takes the
pivot first, the scales go through the by-value BikeScaleByValue, BikeCancelToward
reads each delta from scratchVector2 by reference, and the negative-side clamp
is `0.0f > n`. Tried, no better: BikeAbsRef in the condition, az/ay/ax locals,
an explicit t/r scale.

### ComputeSlideAngle

`0x0040c000`. Retail rounds the decay's step count with its inline-asm fistp
helper (FloatToIntFistp.h,
[INLINE_ASM.md](compiler/INLINE_ASM.md#inline-asm-float-to-int-helper)), which also gives the
ebp frame; it rounds to nearest-even, where an `(int)` cast truncates. The
forms it needs, each inferred from the bytes:

- The slip cross product's products are parenthesised as in Math3D's
  CrossProduct, and its squared length sums `z*z + (x*x + y*y)` as
  QuerySquareMagnitude does; the copy is read back through its address
  (`Vec3& v = scratchVector`).
- The slip is `result = sign; result *= clamped;`: retail keeps the clamped
  length on the stack under the sign (`fxch; fmul st(1)`), which
  `sign * clamped`, BikeMin, an if-clamp of len and the ternary sign stored
  straight to result (12 spellings) do not give.
- The drive-slide products are parenthesised: without them VC6 /O2 factors
  hw + hw*c into hw*(c + 1) and reorders both products, and the drive slide
  and its step differ from retail by an ulp at 24-bit precision (emu case
  `bike_compute_slide_angle`).
- |lean| comes from a copy and a conditional negate: retail homes it after
  the fchs (the in-place negate and BikeAbs store it early).
- driveSlideAngle is stored by an if/else: retail rereads it from memory for
  the step (the ternary kept the 80-bit value and differed at 53-bit
  precision).
- BikeDecayDriveSlide takes the bike, and retail expands it at both decay
  paths (the two copies are identical). It reads the members in place, counts
  the step down before the sign test and adds the step in each arm: VC6
  hoists the shared add above the branch, and only this form schedules the
  decrement between the add and the status save as retail does. A
  reference-parameter helper, or a decrement inside the arms, keeps the old
  angle on the stack or moves the decrement between `test ah, 1` and its
  `jne`, where it clobbers the flags (a VC6 scheduling miscompile, never
  acceptable).

Emu case `bike_compute_slide_angle` is clean at 0x27f and 0x7f.

### Vehicle::LoadBodyAxes

`0x0040c4c0`. The side vector goes through a named local. Without it (the
form StoreBodyAxes keeps) VC6 loads bodyForward.z and .y before bodyUp.x in
the y and z terms; any extra live symbol in the function (this local, a node
or axis pointer local, or StoreBodyAxes's two parameters) gives retail's
bodyUp.x-first order. An unused int local does not
([OPERAND_ORDER.md](compiler/OPERAND_ORDER.md#31-the-cross-product-copy)).

## Rider motion-start connections

Bike's initial rider pose and KrustyBike's head-turn pose now call the existing
`Character::ApplyMotionAtPhase(int, float)` implementation. Three related calls
in the KrustyBike near-miss sample use the same boundary. The provisional
`BikeA5C4` and `KbA5C4` views retain their declarations and layouts; only these
five calls cross explicitly to the primary Character receiver.

The provider remains the reviewed **nonexact** implementation described in
[MOTNCTRL.md](MOTNCTRL.md#character-motion-start-and-its-inline-asm-conversion): 93 emitted bytes against
the complete 81-byte retail method, with its required per-source `/QIfist`
conversion behavior. This connection changes no provider, compiler flag,
initialization or target extent.

### Receiver and arguments

The complete retail Bike loader at `0x004079c0`, extent 6,745 bytes, constructs a
D3DIMSoultreeCharacter at `0x00407c6c`. It stores the returned primary pointer to
Bike `+0x5c4` at `0x00407c84`. The call at `0x0040930a` reloads that pointer into
ECX, pushes the rider motion handle from `+0x670`, and passes binary32 `0.5`.
The source loader remains nonexact; this decoded receiver evidence does not
promote the complete loader to strict status.

KrustyBike's complete 339-byte head-turn method at `0x0048e280` is strict. Its
call at `0x0048e3b5` uses the same rider pointer field, the handle at `+0x6a4`
and binary32 `0.5`. The following bike-character call separately adjusts the
containing Bike pointer by `+0x21c`; that adjustment is not applied to the
already-primary rider pointer.

The D3DIMSoultreeCharacter primary table is `0x00551530`, COL `0x0055b368`,
object offset zero. Its raw type descriptor is `.?AVD3DIMSoultreeCharacter@@`.
Character's PMD is `(0,-1,0)`. GameObject is virtual, PMD `(0,4,4)`, with its
separate table at `0x005514c0`, COL `0x0055b328`, object offset 532. These
identities establish the particular receiver conversion without equating all
provisional view fields or claiming original header ownership.

### Preservation and validation

Before and after compilation preserves all complete nondebug sections and
relocation locations, types, addends and destinations under only the two
retired motion-start names:

| Source object | Sections | Relocations |
|---|---:|---:|
| Bike | 242 | 1,089 |
| KrustyBike | 243 | 1,054 |
| KrustyBike near-miss sample | 271 | 1,443 |

The total is **756 sections and 3,586 relocations**. Actual same-checkout
before/after comparison excludes no filename bytes. The retained regression
normalizes only complete recognized checkout-relative `__FILE__` literals for
portability, and pins the full current objects. It also checks raw RTTI,
constructor/call instructions, all motion-start imports and the complete strict
head-turn body in both canonical and sample objects.

Two gearbox regression fingerprints include the retired external names. Their
updated fingerprints follow independent verification of all 23 affected
published/current partial bodies plus the complete-object comparison. Function
extents and retail comparison scores are unchanged. The existing gearbox suite
passes all 292 strict checks, 28 complete partial fingerprints and 48 native
boundary cases. The Character connection suite retains 181 strict checks,
12 partial fingerprints and 3,840 native lookup/state cases.

The actual unchanged motion-start provider separately passes **320,999** native
state, callback, rounding and exception cases with its actual strict pose-list
helper. The finite domains, scripted pose callback and exception-context limits
in its own document still apply. These tests do not execute a whole bike loader,
rider animation session or race.

Before the game linked, the isolated real build `work/game-build/build-adso_zrp`
compiled 240 translation units and removed exactly two unresolved names, **282
to 280**, with none added. Private comparison evidence is in
`work/connections42/rider/proof.json` and `gearbox-pin-proof.json`.

```powershell
$env:PYTHONPATH='.;tests'
$env:VC6_ROOT=(Resolve-Path work/vc6sp3-disc).Path
$env:MCM2_EXE=(Resolve-Path work/game/mcm2.exe).Path
python -m unittest test_bike_connections test_character_motion_start test_scene_connections test_vehicle_connections -v
```

## Bike focus-point vector connections

Bike slot 46 (`0x0040b600`, 1066 bytes) now uses the shared `Vec3` constructor
and addition/subtraction operators from `Vec3.h` and `Math3D.h`.
The complete function retains its retail match. VC6 naturally emits these
out-of-line COMDATs from the existing inline definitions:

| Operation | Retail VA | Complete bytes |
| --- | --- | ---: |
| Three-float constructor | `0x00404e60` | 25 |
| Addition | `0x00421cb0` | 69 |
| Subtraction | `0x00421d00` | 69 |

The constructor uses ECX for the three-float object and pops its three scalar
arguments. The free operators receive their two references after a hidden
12-byte result-buffer pointer, return that pointer, and use caller cleanup.
The direct calls, temporary copies and full caller bytes establish the ABI;
the provisional name `Vec3` does not claim the original source type.

Removing `BikeOolVec3` and `BikeVec3Add` connects two formerly missing link
names. The slot also stops calling the local subtraction alias. That alias
remains used by the unfinished steering method at `0x0040a520`, alongside its
constructor, scale, dot and compound-scale call views. Those are not supplied
by this slice. All 51 strict Bike cases and all seven partial comparison
results remain unchanged.

`tests/test_bike_connections.py` compiles the actual Bike and
CollisionObject translation units with VC6 SP3. It verifies the three complete
COMDAT bodies in both objects, their real call relocations in slot 46, absence
of the removed aliases, and all required Bike strict cases. No duplicate alias
implementation, wrapper, compiler attribute or linker substitution is added.
Original math-header and translation-unit ownership remain provisional.

## Vehicle primary-vtable methods

`src/krusty2/Bike.cpp` supplies ten exact method bodies,
`src/krusty2/KrustyBike.cpp` slots 78 and 79,
`src/krusty2/VehicleReset.cpp` the complete slot 36 reset and
`src/krusty2/VehicleMethods.cpp` slot 92.
All fourteen now have canonical providers for the production Vehicle, Bike
and KrustyBike tables. Semantic names and original source grouping remain
inferred; matching does not establish a complete working vehicle.

| Primary slot | Retail VA | Bytes | Behavior |
|---:|---:|---:|---|
| 23 | `0x0040caf0` | 38 | Tests airborne state and forward-speed threshold |
| 24 | `0x0040cb20` | 59 | Tests increasing throttle, crash state and speed |
| 25 | `0x0040cb60` | 59 | Tests decreasing throttle, crash state and speed |
| 34 | `0x0040c4c0` | 118 | Reads node axes and computes the side vector |
| 35 | `0x0040c540` | 130 | Writes node axes and computes the side vector |
| 36 | `0x0040c710` | 368 | Resets orientation state and steering node |
| 45 | `0x0040c880` | 7 | Returns `3.0f` |
| 51 | `0x0040c890` | 7 | Returns the spawn-protection field |
| 52 | `0x0040c8a0` | 14 | Tests whether crash state is zero |
| 68 | `0x0040cac0` | 18 | Writes `15` through its argument and returns one |
| 69 | `0x0040cae0` | 13 | Reloads the crash timer |
| 78 | `0x00492220` | 76 | Queries input-map entries and virtual slot 77 |
| 79 | `0x00492270` | 76 | Queries the other input-map entries and slot 77 |
| 92 | `0x004a6ba0` | 3 | Returns, popping two pointer arguments |

Retail vtable `0x00558a84` contains each target in the listed slot. Its COL
at `0x0055f9b0` has object offset zero and type descriptor `0x00566c98`
containing `.?AVVehicle@@`. The separate tables at offsets `0x21c` and
`0x5c0` are not used to assign these methods. Even the three-byte slot 92
body is admitted through its own table entry, not by assuming that shared
tiny addresses identify the same C++ method.

These bodies lie outside the Vehicle.cpp range: ten among Bike.cpp's
methods (`0x0040c4c0..0x0040cb9b`), slots 78/79 in the KrustyBike.cpp range
and slot 92 in the Motnctrl.cpp range. Inline member COMDAT selection does not
explain slots 78/79: the Bike and KrustyBike tables hold them too, and an
inline copy from a header would go to the first object in link order that
emits one, Bike.obj. They lie between KrustyBike.cpp's `__FILE__` loads, so
they are that unit's definitions (strong inference) and live there since the
U3 merge ([UNITS.md](UNITS.md#moving-units)). The ten among Bike.cpp's
methods are Bike.cpp's definitions too and live there: copies of inline
methods would follow Bike's constructor ([BIKE.md](#vehicles-methods)).
Slot 92 is a `ret 8` that Character's table shares, an identical-code fold
whose place proves no owner, so it stays in VehicleMethods.cpp until U5
decides where it goes.
VehicleMethods.cpp and VehicleReset.cpp are reconstruction groupings, not
recovered original translation units. Semantic field names remain
provisional.

The [slot 36 reset](VEHICLERESET.md) uses the existing ordinary header-local
zero and Y-axis vectors, plus the canonical SetPosition, SetAxesPtr and
SteeringControl::SetAngle providers. Its obsolete sample and bindings have
been removed, and the physics target and provider regression use canonical
source. The legacy address `0x005778c8` is Y axis despite its earlier provisional
zero-vector name; both relevant initializer bodies are independently strict.

VehicleMethods.cpp holds slot 92 alone and imports nothing.
VehicleReset has only `__fltused` and its three existing direct methods
undefined. It retains four ordinary header-local vector constants and
initializer entries. No original TU ownership or linked initializer order is
claimed for these reconstruction groups.

Bike's own zero-vector reads use its existing header-local `kVec3Zero`.
Its strict 60-byte initializer at `0x00407890` establishes that storage's
retail destination at `0x005778a8`; this does not consolidate private constants
across production objects.

`tests/test_vehicle_method_providers.py` checks retail RTTI/COL and each target
slot, actual production vtable relocations and all fourteen complete strict
bodies. `tests/test_vehicle_reset.py` additionally checks slot 36 in all three
primary tables, the real direct providers, zero/Y-axis initialization, and
6,144 native reset state/callback/exception cases with explicit helper boundaries.

```powershell
$env:VC6_ROOT = (Resolve-Path work/vc6sp3-disc).Path
$env:MCM2_EXE = (Resolve-Path work/game/mcm2.exe).Path
$env:PYTHONPATH = '.'
python -m unittest discover -s tests -p test_vehicle_method_providers.py -v
python -m unittest discover -s tests -p test_vehicle_reset.py -v
```
