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
