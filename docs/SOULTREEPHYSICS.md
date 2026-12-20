# SoulTreePhysics.cpp

`src/krusty2/SoulTreePhysics.cpp` with `SoultreePhysicsBaseObjectCore.h`,
`SoultreePhysicsCharacterCore.h` and `SoultreePhysicsContact.h`: the rigid-body
physics of everything that moves on a track. SoultreePhysicsBaseObject steps a
body in fixed sub-steps (forces, contact impulses, collisions, rest);
SoultreePhysicsCharacter adds the animated character that Vehicle, Bike and
KrustyBike build on; SoultreePhysicsObject is a physics object the scene loader
places. The unit's `__FILE__` evidence and bracket are in
[UNITS.md](UNITS.md#physics-unit-evidence), the loaders'
`__FILE__` pushes and the SoultreePhysicsObject and SoultreePhysicsCharacter
bodies in [MATCHING.md](MATCHING.md#soultreephysics-round-out).
Related pages: [SOULTREE_PHYSICS_METHODS.md](SOULTREE_PHYSICS_METHODS.md) and
[SOULTREE_DRAG.md](SOULTREE_DRAG.md) (base methods compiled in other units),
[PARTICLES.md](PARTICLES.md#soultree-attachment-emitter-connections),
[COLLISIONPOINT.md](COLLISIONPOINT.md#collision-point-consumers) and
[SOULTREEPHYSICS.md](#soultree-instance-counter-storage).

## Status

63 of the unit's 66 targets are strict exact under `vc6_o2_ml`; the three
`//! nonmatching` functions are the rest. Their scores below are strict
bytes, relocations resolved; [NONEXACT.md](NONEXACT.md#soultreephysicscpp)
has the linked census's diagnosis of each. The `//!` tags in the source
point at the entries under
[Functions](#functions).

```bash
python tools/run_physics_samples.py --strict --source src/krusty2/SoulTreePhysics.cpp \
  --vc6-root "$VC6_ROOT" --exe "$MCM2_EXE"
```

## Class layout

RTTI, vtables and vptr writes: `python3 tools/find_class.py <class>`; member
offsets, sizes and slots: `tools/layout_report.py`.

- SoultreePhysicsBaseObject (confirmed): GameObject is a virtual base (RTTI
  base attributes 0x10, pdisp 4, vdisp 4), so the class has a vfptr at 0, a
  vbptr at 4 and its GameObject at 0x220 (544); its own part ends at 0x21c,
  where derived classes put their next base. All 40 primary slots are
  introduced here: `analysis/vtable_overrides.json` lists many of them as
  overrides of GameObject slots, an artifact of comparing slot numbers across
  unrelated vtables (slot 0, UpdateMass, takes a float). Defining the
  constructor and destructor here makes VC6 emit the virtual base's deleting
  destructor `0x00504290`, its vtordisp thunk `0x00504280` (slot 0 of the
  virtual base's vtable) and the vtordisp thunk `0x005042d0` to Tick (slot 10).
- SoultreePhysicsObject has two GameObjects, the virtual one and
  D3DIMSoultreeObject's; its layout and thunks are in
  [MATCHING.md](MATCHING.md#soultreephysics-round-out).
- SoultreePhysicsCharacter (confirmed): SoultreePhysicsBaseObject at 0,
  D3DIMSoultreeCharacter at 0x21c (540), its own members at 0x42c..0x434, a
  vtordisp at 0x434 and the virtual GameObject at 0x438 (1080); sizeof 0x464.
  The virtual base's deleting destructor `0x005042f0` starts with
  `lea esi,[ecx-0x438]` and calls the destructor `0x00503d40`, then
  ~GameObject `0x00468d60`. Tick is reached through the vtordisp thunk
  `0x00504350` (`sub ecx,[ecx-4]`), hence the vtordisp. The virtual base's
  slots 4 and 5 are static adjustors (`sub ecx,8`) to D3DIMSoultreeCharacter's
  `0x00446640`/`0x00446620` (0x438 - (0x21c + 0x214) = 8): inherited, not
  overridden. `samples/physics/hierarchy/LayoutProbe.cpp` checks the layout.

## Signatures

The long argument lists take their grouping and types from the code that
passes and stores them (strong inference); the names are tier 3.

- SoultreePhysicsCharacter's and SoultreePhysicsObject's (`0x005037c0`)
  constructors take the caller's flags and the compiler's hidden most-derived
  flag (`ret 8`); Vehicle's constructor (`0x005257a0`) passes (arg, 0).
- InitializePhysics (26 dwords): grouping and types from its stores and from
  the struct-copy shape at both loaders' calls. It returns the GameObject
  virtual base (`this ? this + vbase : 0` at `0x005011f0`).
- SoultreePhysicsCharacter's loader (27 dwords) takes its three vectors by
  value: it and its one direct caller, Vehicle's loader (`0x005261e3`), copy
  them with the `sub esp,0xc; mov [esp],..` struct-copy shape, and it hands
  them unchanged to InitializePhysics. fixedStep, drag and elasticity are
  floats because Vehicle passes 0.02f, 0.001f and 0.1f there; probeMask is
  pushed zero-extended from a byte. linkedObject, weight, trackObject and
  probeMask take the types of the InitializePhysics parameters they go to, and
  every name follows InitializePhysics's; its radius and shapeMode are passed
  as 0.0f and 0.
- The character's loader returns the GameObject virtual base
  (`this ? this + vbase : 0`, at `0x0050408e`). SoultreePhysicsObject's loader
  (28 dwords, `ret 0x70`) returns D3DIMSoultreeObject's plain GameObject
  (+0x228) instead: its tail (`0x00503c16`) null-checks `this`, then the
  subobject at +0x21c, and adds 12. Its three vectors are by value like the
  character's, and it hands its other arguments unchanged to
  InitializePhysics (its a8..a22 as that function's a6..a20), so they take
  that function's types and names. The scene loader's call at `0x004ed3bf`
  passes its result to GameObject::AppendChild. Both loaders hand their model
  arguments unchanged to the model loader (D3DIMSoultreeObject's LoadModel,
  D3DIMSoultreeCharacter's LoadCharacter), whose third is the light manager.
- ContactSolveImpulse (17 dwords, cdecl: the callers clean up; tier 1):
  nodeA and nodeB are scene nodes, the `this` of the thiscalls `0x004fd710`
  and `0x004fd5c0`, and velB is tested for null before B is updated (both
  tier 1).
- ApplyStaticContactImpulse (7 dwords): Vehicle's ApplyCollisionEvent and
  SimulateFrame pass Vec3 addresses for normal to angScale, and eventKind is
  the event code KrustyBike's override (`0x0048dbf0`) compares with 1000 and
  0x67. impulseOut is a float*: it is the address of the local whose value
  Vehicle's ApplyCollisionEvent passes as ApplyBodyContactImpulse's invMassB.
  The names follow ResolveContactImpulse's. Its scaleBits reaches
  ResolveContactImpulse as an int, which uses it as a float (`fcomp` and
  `fmul` single).
- ApplyBodyContactImpulse (15 dwords): it reads velA..armA and velB..armB as
  Vec3 (confirmed); normal, invInertiaB and angVelB get Vec3 addresses at
  Vehicle's ApplyCollisionEvent call (`0x00526c59..0x00526cb1`). That call
  pushes its own event kind as eventKind, the local holding the other body's
  invMass (1/bodyMass) as invMassB and the local's address as impulseOut
  (confirmed push order); KrustyBike's override (`0x0048dc60`) reads
  *impulseOut. The names follow ContactSolveImpulse's A and B.
- DistributeContactForce only reads its force, hence `const`.
- FindPlacement (5 dwords) returns FindObjectPlacement's result (confirmed).
  respawn is ApplyPendingRespawn's answer, and the step loops hand the four
  outputs to ResetToPlacement as newPosition, newForward, settleUp and
  keepPlacement. The base ResetToPlacement ignores the last two; Vehicle
  passes a Vec3 address as settleUp.
- IntegrateMotion (3 dwords) hands localTorque to
  LocalTorqueToAngularAcceleration and worldTorque to ApplyWorldTorque and
  multiplies *force by invMass, so all three are Vec3 pointers (decoded). force
  is not const: KrustyBike's override (`0x004965e0`) zeroes its x and z
  (confirmed).
- LoadBodyAxes and StoreBodyAxes are void: `0x004aa1c0` and `0x004aa1e0` end
  in `call; ret` with no use of eax, the same code for either return type, and
  Vehicle's overrides (`0x0040c4c0`, `0x0040c540`) return nothing.
- ApplyPendingRespawn's argument is unused here; Vehicle's SimulateFrame
  passes it the dword it passes ComputeFrameSteps (dt), so it is a float.
- ApplyCollisionEvent's event stays a `void*`: the collision callbacks pass the
  other CollisionObject (see the views below).

## Contact and attachment views

`SoultreePhysicsContact.h` declares what the physics step uses of the objects
its arrays point to; the other members are pads. The names are tier 3
([NAMING.md](NAMING.md#name-evidence-from-source-comments)).

- `SoultreeContact` is the step's view of CollisionPoint (vtable `0x005511d8`).
  Slot 0 is the deleting destructor `0x0043b300`: the physics destructor
  `0x00501260` deletes each point that has an owner with `push 1; call [vptr]`
  (confirmed). Slot 1 is ComputeFrictionForce, which AccumulateContactForces
  calls with no arguments. A point without an owner is a wheel's
  ([COLLISIONPOINT.md](COLLISIONPOINT.md#collision-point-consumers)); the body
  neither updates nor deletes it. The view's surfacePosition, contactNormal
  and penetration are CollisionPoint's surfacePosition, surfaceNormal and
  penetration.
- `SoultreeAttachTarget` is a CollisionPoint too: Bike anchors its attachments
  on the rear wheel's point and the scene loader on the object's first
  collision point, so anchorPosition (+0x20) is that point's surfacePosition
  (strong inference from the callers' casts).
- `SoultreeAttachedObject` is the DustParticleEmitter prefix (type 1), and
  SoulTreePhysics.cpp's `SoultreeSinkObject` the SteamParticleEmitter one
  (type 4); `SoultreePadObject` reads only the active flag (+0x60) of the
  slide and scrape emitters (types 2 and 3). The calls go through the
  ParticleEmitters.h declarations
  ([PARTICLES.md](PARTICLES.md#soultree-attachment-emitter-connections)), so the
  views' own setter declarations (SoultreeAttachedObject's two,
  SoultreeSinkObject's five) are not called; removing a declaration is left to
  the view cleanup (ROADMAP W6).
- `SoultreeLightList` and `SoultreeLight` are UpdateAttachmentEffects' view
  of the model's LightManager (lightCount +0x2c, lights +0x30) and its lights,
  offsets from that function only: kind 2 (directional) and 4 (positional)
  can cast the shadow; the probe aims at a positional light's position, or
  3000 units against a directional light's direction.
- `SoultreeCollisionEvent` is the other body's CollisionObject: the collision
  callbacks pass it as ApplyCollisionEvent's event, and its +0x60 is
  CollisionObject::ownerObject, the other body.
- The collision object's hitPoint and hitNormal are CollisionVec3.
  ResolveSubstepCollisions and ApplyCollisionEvent read them through Vec3
  casts ([the CollisionVec3 fold](NAMING.md#collisionvec3-fold-measured-not-applied-2026-11-30)).
- SoultreeMergeContacts (`0x0043aa30`) and SoultreeRefreshContacts
  (`0x0043ad80`) are CollisionPoint.cpp's contact merge and refresh, declared
  with the view's types; Vehicle's step calls the same helpers.
  SoultreeResetContacts (`0x0043aff0`) is declared but not called: the step
  calls UpdateCollisionPointWorldPositions, the same function, through
  CollisionPoint.h.

## Functions

### SoultreeDot

Written `z + (x + y)` for a dot product retail sums `(x + y) + z`
([OPERAND_ORDER.md](compiler/OPERAND_ORDER.md#levers-from-session-14)).
ResolveContactImpulse and ContactSolveImpulse take their denominators with it.

### ResolveContactImpulse

Not exact: 578/639, size exact. The member-wise `scaled` and SoultreeDot are
in [OPERAND_ORDER.md](compiler/OPERAND_ORDER.md#levers-from-session-14). The
axis is SoultreeCrossCtorYZ, the constructor form with the y and z first
products bracketed: 578 against 570 for Math3D's CrossProduct and less for
SoultreeCrossCtor, the best of the 64 product groupings; the spelling is ours.

Left: the axis cross loads the other operand first in two products (four with
CrossProduct), which the written operand order does not move, and retail gives
the WorldToLocalDirection result the lower frame slot and `scaled` the higher
one.

2026-12-20: `tools/decl_shift_scan.py` 578 at every k = 0..63;
`tools/shift_score.py` 0.717. Stays.

### ContactVec3

Retail's ContactSolveImpulse calls the Vec3 (x, y, z) constructor `0x00404e60`
(thiscall, `ret 0xc`) and `operator+=` `0x00428060` (`ret 4`) out of line.
ContactVec3 declares both without bodies, so VC6 emits the calls; it derives
from Vec3 so that the node helpers that take or return a Vec3 work unchanged.
ContactScaleCall is the out-of-line Vec3 * float `0x005015b0` at the sites
where retail calls it ([INLINE_BUDGET.md](compiler/INLINE_BUDGET.md)), and
ContactScaled and ContactSum build their results through the constructor.

### ContactSolveImpulse

Not exact: 940/1062; size and frame exact. The torque blocks at function scope
and the bracketed `closingXY` are in
[OPERAND_ORDER.md](compiler/OPERAND_ORDER.md#levers-from-session-14); the
denominator dot is SoultreeDot. The parameter names are tier 3.

Retail's tail (decoded): J = *n * j through the constructor into a named copy,
*velA += J * invMassA inline, then the out-of-line `operator*(Vec3, float)`
and `operator+=` for angVelA and the whole B branch (J = *n * -j): retail had
spent its inline budget by then. ContactVec3's helpers model those sites, and
the tail lines up call for call (0.94 ratio).

Torque B's cross is ContactCrossCtor, every product bracketed but x's first:
931 against 874 for Math3D's CrossProduct. Only the grouping moves VC6's frame
slots; the product operand order is inert (all 64 forms measured). uB's cross
is ContactCrossParen, every product bracketed: 940 against 931 for
CrossProduct and 933 for ContactCrossCtor. The bracketed form at torque B as
well gives 919, and either helper at uA loses: ContactCrossCtor at torque A as
well scores 896, at A alone 910. The helpers' spellings are ours.

Left: the torque cross products load r before n where retail loads n first,
and most temporaries sit in other frame slots. The product order follows leaf
age, so neither the operand order nor brackets in the cross move it (all 2^6
operand orders in the member-store and constructor forms, also written as
n x r with the subtraction swapped), nor do pointer or reference aliases of n,
a Vec3 copy of n (worse), the closing dot after the first cross, or named tail
temporaries. The tail also schedules `mov edi, [esp+0xb0]` before a push.

2026-12-20: `tools/decl_shift_scan.py` 940 at every k = 0..63;
`tools/shift_score.py` 0.648. Stays.

### InitializePhysics

`Vec3* inertia = &shapeInvInertia` is never null; the `if (inertia)` test
around the inertia formulas is there for the code VC6 emits.

### ApplyCollisionEvent

Exact. eventKind is the other object's owner type: 0x68 another physics body,
0x66, 0x6a and 0x3e9 something that does not move (tier 3); other kinds are
ignored. The body hands `&eventKind`, its own argument, to
ApplyBodyContactImpulse and ApplyStaticContactImpulse as the impulse result,
so the impulse overwrites the event kind; retail does that. The body branch
also reuses `event` for the other body's angular velocity, as retail reuses
the argument's slot. The static branch's scaled copy of worldAngularVelocity
is in [OPERAND_ORDER.md](compiler/OPERAND_ORDER.md#levers-from-session-14).

### SoultreeCopyBits

A Vec3 copied as three dwords. VC6 addresses a struct assignment's destination
through a register (`lea`) and folds member-wise float copies of a constant
temporary; retail's AccumulateContactForces keeps the stack temporary and
stores to `[contact+disp]` directly, which only this form reproduces. The
`long` view is a code shape, not a known original form.

### AccumulateContactForces

Not exact: 460/483, size exact. Left: `normalForceMagnitude = 0` is scheduled
after the zero copy's third temporary load (retail: between its second and
third, as in Vehicle `0x00527a20`), and `fstp st(0)` comes before the y and z
member stores instead of after them.

Forms: keeping the dot product in the member (no `normalComponent` local)
moved 450 to 456; naming the zero vector (`Vec3 zero`, copied with
SoultreeCopyBits) moved 456 to 460 and puts every cross-term load in retail's
order (a dead int or Vec3 local in its place gives 456 and 452, so it is not
the local-count window). On top of it: the magnitude store after the copy 459,
a member-wise zero 454, a struct assignment 168. Before it: the store after
the copy 455, an `operator*` or constructor share 452 and 450, a torque or
cross local (longer, or 399), and k dead int locals for k = 0..7: 456 456 452
444 454 458 454 456.

2026-12-20: `tools/decl_shift_scan.py` 460 at every k = 0..63;
`tools/register_web.py` one point swap (edx at +0xb8); `tools/shift_score.py`
0.981. Stays R.

### DivideVec

`v * (1.0f / s)` inside the inline helper gives AverageAttachmentPosition's
mixed schedule: x as `fld st0; fmul [sum.x]`, y as `fld [sum.y]; fmul st1`, z
consuming the reciprocal. The product written in the caller
(`sum * (1.0f / count)`, per-component constructors, a named reciprocal) or
`(1.0f / s) * v` in the helper give other orders
([OPERAND_ORDER.md](compiler/OPERAND_ORDER.md#source-form-levers-measured-on-the-2026-10-11-near-miss-pass)).

### AttachmentSink

UpdateAttachmentEffects reloads the type-4 emitter from the record at every
use; caching it in a local changes the register allocation.

### SquareMagnitudeYXZ

Reading the components into locals first gives retail's y, x, z loads, the
shape of Vec3Normalize `0x005087b0`. RunSteps takes the angular speed and the
rotation axis with it.

### RunSteps

Exact once `mergedNormal` lives at loop scope; the pairing of the respawn
block's locals and the other levers are in
[MATCHING.md](MATCHING.md#soultreephysics-round-out).
Retail's slots: keepPlacement shares `sq`'s, placedForward mergedArm's (-76),
placedUp mergedVelocity's (-52), placedPosition is left for the integration
result temporary (-136), and mergedNormal gets its own slot next to
`impulse`. With all three outputs in the touching block the function scores
1804/1930.

## Other notes

- Vehicle's DistributeContactForce is a near copy of the base's.

## Soultree instance counter storage

`src/krusty2/SoulTreePhysics.cpp` defines `g_SoultreeInstanceCounter` as one
writable, zero-initialized `int`, just before InitializePhysics, its only user.
Retail address `0x00689f14` lies wholly in the zero-filled virtual tail of the
writable `.data` section. It has no file-backed initial bytes. The decoded
instructions establish a four-byte cell; the name is provisional.

The unit is provisional too. The cell directly follows SoulTreePhysics.obj's
`.bss` block (its Math3D.h vectors, `0x00689ed8`..`0x00689f13`) and precedes
the unbound pointer `g_ActiveLodSettings` (`0x00689f18`) and Spheres.obj's
block (`0x00689f1c`..). SoultreeQuadTreeRenderer.cpp, the only unit linked
between SoulTreePhysics.cpp and Spheres.cpp, has no `.bss`. Until W4 U5 the
cell was defined in a file of its own, `SoultreeState.cpp`.

An exhaustive scan for the encoded address finds four occurrences, all in the
complete **1,500-byte** initializer at `0x00500c50`:

| Instruction | Effect |
| --- | --- |
| `0x500de0` | Read the cell, then store its value at receiver `+0x204` |
| `0x500dec` | Clear receiver `+0x208` with the zeroed EBX register |
| `0x500df2` | Read the cell again and increment it |
| `0x500dfb` | Store the incremented value |
| `0x500e00` | Signed comparison against five selects whether to reset |
| `0x500e02` | Reset the cell with the zeroed EBX register |

With its initial zero and sequential calls, these instructions assign phases
zero through five. This is decoded behavior, not proof of arbitrary indirect
uses, threading guarantees or every instance's runtime lifecycle.

The retained regression in `tests/test_soultree_physics_methods.py` verifies
the retail section flags, zero-filled extent, all four address references and
the actual read/write sequence. It compiles the real consumer and preserves
its complete strict match, including all four DIR32 relocation destinations.
No initializer body, caller declaration, header or compiler option changes.

In the unit's VC6 object the cell is a public definition in its `.bss`
section; no code section changed when it moved in.

The regression does not execute the complete physics initializer or
establish startup, racing or shadow behavior.

```powershell
$env:PYTHONPATH='.;tests'
$env:VC6_ROOT=(Resolve-Path work/vc6sp3-disc).Path
$env:MCM2_EXE=(Resolve-Path work/game/mcm2.exe).Path
python -m unittest test_soultree_physics_methods -v
```
