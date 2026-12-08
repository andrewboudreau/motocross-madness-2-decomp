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

## ParticleEmitter.cpp

### DustParticleEmitter::Tick

Exact. Once the spacing is known `dt` is dead, and the source stores the
particle count in it: retail keeps the count in dt's stack slot.

### DirtChunkParticleEmitter::Tick

Exact. Two source shapes give retail's x87 code:

- gravStep is written `inv * (dt * manager->gravity)`, through the free
  `operator*(float, v)`. That gives velStep's first component retail's
  operand order; with gravStep through the member operator*, it regresses.
- The velocity product uses a copy of gravStep made for each particle,
  `ParticleVec3 g(gravStep.x, gravStep.y, gravStep.z)`. Its components are
  then newer leaves than the (n - i) scale, so the x product loads the
  component first, as retail does (`fld [esp+N]; fmul st(1)`); gravStep
  itself gives `fld st(0); fmul [esp+N]`. About 400 earlier variants used
  gravStep directly (the target's note in
  `samples/physics/effects/targets.json`).

### DirtSprayParticleEmitter::Tick

Exact, with DirtChunk's two shapes
([DirtChunkParticleEmitter::Tick](#dirtchunkparticleemittertick)).

### SparkParticleEmitter::Tick

Exact, with DirtChunk's two shapes
([DirtChunkParticleEmitter::Tick](#dirtchunkparticleemittertick)).

### The vector constants

The unit's own zero vector and unit axes, which nothing reads; they close
the four emitter classes ([ORIGINAL_UNITS.md](ORIGINAL_UNITS.md),
[INITIALIZERS.md](INITIALIZERS.md)). Each is copy-initialised from a
constructor call, which gives retail's stack temporary and copy.

## Particles.cpp

### ParticleManager::Render3D

A near miss: masked 191 of 2347 bytes, aligned 455 of 773 instructions
(2026-12-07; 2370 bytes compiled). It rounds with the inline-asm fistp
helper ([INLINE_ASM_FLOATTOINT.md](INLINE_ASM_FLOATTOINT.md)). Retail has
the same normalize inlined twice, keeping unit vectors as they are;
Particles.cpp writes it out as ParticleFrameNormalize.

What differs (778 instructions against retail's 773, frame 0xfc against
0xf8; the 22 calls are retail's, in its order):

- Control flow: the candidate masks `corners[i].color` with a four-pass
  loop (ours +0x4fa..+0x514, one more `jne`), where retail has four
  straight-line masks with 0xffffff in eax (+0x4f2..+0x52c).
- Loads: retail re-reads `renderContext` (+0x18), `indexBufferObject`
  (+0x1f88), `vertexBuffer` (+0x1f84) and the target's `currentCamera` at
  every use (+0x6a..+0x597), where the candidate keeps them in its `target`,
  `source`, `transformed` and `camera` locals (edi, esi and the homes
  `[ebp - 0x34]`, `[ebp - 0x74]`, `[ebp - 0x68]`). Those locals also give
  the candidate a `jmp` into the quad loop (ours +0x568).
- Placement: the candidate stores `color = 0` before the two early-return
  tests (ours +0x11), retail after them (+0x31).
- Operand order in the crosses: four of the six products of `side`
  (`ParticleFrameCross(upward, backward)`) take their two operands the
  other way round (ours +0x2d9..+0x2fe, retail +0x2d1..+0x2ff). `perp`,
  of `backward` in memory and `side` held on the x87 stack, takes the dup
  form in the candidate (`fld st(N); fmul [frame]`, ours +0x306..+0x329)
  and the load form in retail (`fld [frame]; fmul st(N)`, +0x304..+0x32a).
- The two ParticleFrameNormalize expansions: for a unit vector the
  candidate copies the components twice, into the return temporary and on
  into `up` or `back` (ours +0x357..+0x36f, +0x3d2..+0x3ea), where retail
  copies them once (+0x357..+0x366, +0x3c5..+0x3d4). The scale products'
  x87 forms are exchanged between the two expansions: retail's `up` takes
  dup, dup, plain (+0x374..+0x390) and its `back` dup, load, load
  (+0x3e2..+0x401); the candidate the other way round.
