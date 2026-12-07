# Particles

The particle system. `ParticleManager` (`src/krusty2/ParticleManager.h`,
`src/krusty2/Particles.cpp`) keeps up to 1000 sprites, and five emitter
classes add them (`src/krusty2/ParticleEmitters.h`, defined in
`src/krusty2/ParticleEmitter.cpp` and `src/krusty2/SteamParticleEmitter.cpp`).

## Unit

Particles.cpp is confirmed by its `__FILE__` string. The emitters' unit and
its name are inferred, and whether SteamParticleEmitter heads Particles.cpp
is open; [ORIGINAL_UNITS.md](ORIGINAL_UNITS.md) and
[UNATTRIBUTED.md](UNATTRIBUTED.md) hold the evidence. The emitters'
construction and caller connections are in
[PARTICLE_EMITTER_CONNECTIONS.md](PARTICLE_EMITTER_CONNECTIONS.md).

## ParticleManager.h

### Particle

A `Particle` is 0x48 bytes: Create allocates the 1000 particles with the
debug `new` of size 0x48 at Particles.cpp line 0x48a (1162). The member
offsets come from AddParticle (`0x004baa50`, which stores its arguments
there), Tick (which ages and moves the particle) and Render3D (which
projects it). [NAMING.md](NAMING.md#name-evidence-from-source-comments) has
the names' evidence.

### CompareParticleDepth

Render3D sorts the visible particles with it by their transformed z, the
largest first. Render3D drops every vertex whose z lies outside 0 to 1, the
Direct3D screen depth, which grows with the distance from the camera, so the
sort puts the farthest particle first and the squares are drawn back to
front.

## ParticleEmitters.h

The five emitters have no common base class: each RTTI chain is the emitter,
GameObject and BaseObject, and their Create is one body the linker folded
(`0x004ba040`) for all five vtables, which says nothing about a shared base.
Each class declares its own Create ([NAMING.md](NAMING.md), the
SceneParticleEmitterView row).

### position and previousPosition

In every emitter both are plain `ParticleVec3`, whose default constructor
does nothing. Each constructor zeroes `position` and struct-copies it into
`previousPosition`, which gives retail's shared-register
`lea ecx, [previousPosition]; mov edx, eax`. A vector type whose default
constructor zeroes it changes the constructors (the constructor notes in
`samples/physics/effects/targets.json`). ParticleEmitters.h tags the pair
`//! codegen` in each class.
