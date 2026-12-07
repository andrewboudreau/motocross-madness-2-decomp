# SoulTreePhysics.cpp

`src/krusty2/SoulTreePhysics.cpp` with `SoultreePhysicsBaseObjectCore.h`,
`SoultreePhysicsCharacterCore.h` and `SoultreePhysicsContact.h`: the rigid-body
physics of everything that moves on a track. SoultreePhysicsBaseObject steps a
body in fixed sub-steps (forces, contact impulses, collisions, rest);
SoultreePhysicsCharacter adds the animated character that Vehicle, Bike and
KrustyBike build on; SoultreePhysicsObject is a physics object the scene loader
places. The unit's `__FILE__` evidence and bracket are in
[ORIGINAL_UNITS.md](ORIGINAL_UNITS.md#physics-unit-evidence). Related pages:
[SOULTREE_PHYSICS_METHODS.md](SOULTREE_PHYSICS_METHODS.md) and
[SOULTREE_DRAG.md](SOULTREE_DRAG.md) (base methods compiled in other units),
[SOULTREE_ATTACHMENT_EMITTERS.md](SOULTREE_ATTACHMENT_EMITTERS.md),
[COLLISION_POINT_CONSUMERS.md](COLLISION_POINT_CONSUMERS.md),
[SOULTREE_STATE.md](SOULTREE_STATE.md) and the physics sections of
[PHYSICS_VALIDATION.md](PHYSICS_VALIDATION.md).

## Class layout

RTTI, vtables and vptr writes: `python3 tools/find_class.py <class>`; member
offsets, sizes and slots: `tools/layout_report.py`.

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

- SoultreePhysicsCharacter's constructor takes the caller's flags and the
  compiler's hidden most-derived flag (`ret 8`); Vehicle's constructor
  (`0x005257a0`) passes (arg, 0).
- SoultreePhysicsCharacter's loader (27 dwords) takes its three vectors by
  value: it and its one direct caller, Vehicle's loader (`0x005261e3`), copy
  them with the `sub esp,0xc; mov [esp],..` struct-copy shape, and it hands
  them unchanged to InitializePhysics. fixedStep, drag and elasticity are
  floats because Vehicle passes 0.02f, 0.001f and 0.1f there; probeMask is
  pushed zero-extended from a byte. linkedObject, weight, trackObject and
  probeMask take the types of the InitializePhysics parameters they go to, and
  every name follows InitializePhysics's; its radius and shapeMode are passed
  as 0.0f and 0.
- Both loaders return the GameObject virtual base (`this ? this + vbase : 0`,
  at `0x0050408e` in the character's). SoultreePhysicsObject's loader (28
  dwords) has the same shape; the scene loader's call at `0x004ed3bf` passes
  its result to GameObject::AppendChild. Both hand their model arguments
  unchanged to the model loader (D3DIMSoultreeObject's LoadModel,
  D3DIMSoultreeCharacter's LoadCharacter), whose third is the light manager.

## Contact and attachment views

`SoultreePhysicsContact.h` declares what the physics step uses of the objects
its arrays point to; the other members are pads. The names are tier 3
([NAMING.md](NAMING.md#name-evidence-from-source-comments)).

- `SoultreeContact` is the step's view of CollisionPoint (vtable `0x005511d8`).
  Slot 0 is the deleting destructor `0x0043b300`: the physics destructor
  `0x00501260` deletes each point that has an owner with `push 1; call [vptr]`
  (confirmed). Slot 1 is ComputeFrictionForce, which AccumulateContactForces
  calls with no arguments. A point without an owner is a wheel's
  ([COLLISION_POINT_CONSUMERS.md](COLLISION_POINT_CONSUMERS.md)); the body
  neither updates nor deletes it. The view's surfacePosition, contactNormal
  and penetration are CollisionPoint's surfacePosition, surfaceNormal and
  penetration.
- `SoultreeAttachTarget` is a CollisionPoint too: Bike anchors its attachments
  on the rear wheel's point and the scene loader on the object's first
  collision point, so anchorPosition (+0x20) is that point's surfacePosition
  (strong inference from the callers' casts).
- `SoultreeAttachedObject` is the DustParticleEmitter prefix (type 1), and
  SoulTreePhysics.cpp's `SoultreeSinkObject` the SteamParticleEmitter one
  (type 4). The calls go through the ParticleEmitters.h declarations
  ([SOULTREE_ATTACHMENT_EMITTERS.md](SOULTREE_ATTACHMENT_EMITTERS.md)), so the
  views' own SetPosition and SetColor declarations are not called; removing a
  declaration is left to the view cleanup (ROADMAP W6).
- The collision object's hitPoint and hitNormal are CollisionVec3.
  ResolveSubstepCollisions and ApplyCollisionEvent read them through Vec3
  casts ([the CollisionVec3 fold](NAMING.md#collisionvec3-fold-measured-not-applied-2026-11-30)).
