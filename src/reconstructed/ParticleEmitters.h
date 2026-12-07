// ParticleEmitters.h -- the five particle emitter classes that sit in the Particles.cpp bracket.
//
// OWNERSHIP IS UNCERTAIN (see README of src/krusty2/effects): none of these functions references a
// __FILE__ string.  They are contiguous with Particles.cpp's own ParticleManager code, and four
// $E static initialisers at 0x004b9e00..0x004b9f3f mark a translation unit start inside the run, so the
// split between Particles.cpp and a neighbour is unproven.  Every class has a GameObject base chain
// (RTTI complete object locators 0x0055df20 Dust, and one per class) with object_offset 0.
// Slot 27 is ICF-folded: one body (0x004ba040) serves all five vtables, so it proves nothing about a
// shared base class; each class declares it separately.
#ifndef EFFECTS_PARTICLE_EMITTERS_H
#define EFFECTS_PARTICLE_EMITTERS_H

#include "../krusty2/effects/ParticleManager.h"

// position and previousPosition are plain ParticleVec3: every emitter ctor zeroes position and then
// struct-copies it into previousPosition, which is retail's shared-register `lea ecx, [previousPosition]; mov edx, eax`.

// Dust: vtable 0x00555ab8.  Ctor 0x004b8a00, deleting dtor 0x004b8a80, dtor 0x004b8aa0.
class DustParticleEmitter : public GameObject {
public:
    explicit DustParticleEmitter(int flags);
    virtual ~DustParticleEmitter();
    virtual int Tick(float dt);
    virtual int Create(void* context, ParticleManager* manager);
    void SetPosition(ParticleVec3 p, float intensity);
    void SetColor(unsigned char r, unsigned char g, int b);

    int firstUpdate;          // ctor 1; slot 10 clears it after copying position to previousPosition
    ParticleManager* manager; // stored by slot 27 (null in the ctor); target of AddParticle
    float particleLifetime;   // ctor 4000.0 (retail imm 0x457a0000); slot 10 sets it to speed*2000 clamped to 500..1000 and passes it as each particle's lifetime (a quarter of it as the starting age)
    float lifetimeScale;      // ctor 6.0
    float speed;              // ctor 1.0; slot 10 clamps to 0.1..2.0 from distance moved / dt
    float maxAge;             // ctor 10.0
    ParticleVec3 position;    // SetPosition's xyz
    ParticleVec3 previousPosition; // SetPosition (and slot 10) copy position here first
    float previousSpeed;      // ctor 0; slot 10 stores speed here after emitting and uses it for the spacing and size ramp
    int activeThisFrame;      // ctor 0; slot 10 emits only while it is set (SoultreeAttachedObject view: SoulTree slot 18 sets it, slot 21 clears it)
    int primed;               // ctor 0; slot 10 sets it and skips the first active tick; cleared while inactive
    float field_0x68;         // ctor 0; slot 10 clears it while inactive (no reader decoded)
    float spacingRemainder;   // ctor 0; slot 10 stores the distance left after the last particle (no reader decoded)
    int nextFrame;            // ctor 0; each new particle's frame, cycling 0..12
    int particleFlags;        // ctor 10; each new particle's flags (SoulTree slot 21 sets/clears 0x800 through the SoultreeAttachedObject view)
    float intensity;          // SetPosition's fourth argument; scales speed in slot 10
    int color;                // ctor 0xffffff; SetColor packs r<<16|g<<8|b
};


// DirtChunkParticleEmitter: vtable 0x00555b34.  Ctor 0x004b8df0, deleting dtor 0x004b8f10, dtor 0x004b8f30,
// slot 10 0x004b8f40 (970 bytes).  Size 0x608 (the ctor stores +0x604).
class DirtChunkParticleEmitter : public GameObject {
public:
    explicit DirtChunkParticleEmitter(int flags);
    virtual ~DirtChunkParticleEmitter();
    virtual int Tick(float dt);
    virtual int Create(void* context, ParticleManager* manager);

    int firstUpdate;          // ctor 1
    ParticleManager* manager; // stored by slot 27 (null in the ctor)
    float particleLifetime;   // ctor 375.0; slot 10 stores it as each new particle's lifetime
    float field_0x38;         // ctor 6.0
    float speed;              // ctor 1.0, never changed here; slot 10 copies it to previousSpeed (DustParticleEmitter's speed)
    float emitRate;           // ctor 200.0; slot 10 emits dt * it particles per tick
    ParticleVec3 position;    // ctor 0
    ParticleVec3 previousPosition; // ctor 0
    float previousSpeed;      // ctor 0; slot 10 stores speed here after emitting, as Dust's slot 10 does (no reader)
    int activeThisFrame;      // ctor 0; slot 10 emits only while it is set (Bike attaches it as SoulTree's slide emitter, whose slot 21 clears +0x60 every frame)
    float emitRemainder;      // ctor 0; slot 10 carries the fractional particle count between ticks
    int field_0x68;           // ctor 0
    int nextFrame;            // ctor 0x1d; each new particle's frame, cycling 0x1d..0x2c
    int particleFlags;        // ctor 0x14; stored in each new particle's flags
    ParticleVec3 launchVelocity; // ctor (0, 2, 0); slot 10 adds it to each new particle velocity
    float randomTable[256];   // ctor fills rand()/32768*0.25
    int randomTableIndex;     // ctor 0; index into randomTable for the next particle's size; reset only once it exceeds 0x100, so it reaches 0x100, one past the table
    ParticleVec3 randomVectors[32]; // ctor fills rand()/32768+0.5 per component
    int randomVectorIndex;    // ctor 0; index into randomVectors for the next particle's velocity; reset only once it exceeds 0x20, so it reaches 0x20, one past the array
};

// DirtSprayParticleEmitter: vtable 0x00555ba8.  Ctor 0x004b9310, deleting dtor 0x004b9430, dtor 0x004b9450,
// slot 10 0x004b9460 (970 bytes).  Size 0x608 (the ctor stores +0x604).
class DirtSprayParticleEmitter : public GameObject {
public:
    explicit DirtSprayParticleEmitter(int flags);
    virtual ~DirtSprayParticleEmitter();
    virtual int Tick(float dt);
    virtual int Create(void* context, ParticleManager* manager);

    int firstUpdate;          // ctor 1
    ParticleManager* manager; // stored by slot 27 (null in the ctor)
    float particleLifetime;   // ctor 750.0; slot 10 stores it as each new particle's lifetime
    float field_0x38;         // ctor 6.0
    float speed;              // ctor 1.0, never changed here; slot 10 copies it to previousSpeed (DustParticleEmitter's speed)
    float emitRate;           // ctor 200.0; slot 10 emits dt * it particles per tick
    ParticleVec3 position;    // ctor 0
    ParticleVec3 previousPosition; // ctor 0
    float previousSpeed;      // ctor 0; slot 10 stores speed here after emitting, as Dust's slot 10 does (no reader)
    int active;               // ctor 0; slot 10 emits only while it is set
    float emitRemainder;      // ctor 0; slot 10 carries the fractional particle count between ticks
    int field_0x68;           // ctor 0
    int nextFrame;            // ctor 0; each new particle's frame, cycling 0..12
    int particleFlags;        // ctor 0x1e; stored in each new particle's flags
    ParticleVec3 launchVelocity; // ctor (0, 2, 0); slot 10 adds it to each new particle velocity
    float randomTable[256];   // ctor fills (rand()/32768+1)*0.25
    int randomTableIndex;     // ctor 0; index into randomTable for the next particle's size; reset only once it exceeds 0x100, so it reaches 0x100, one past the table
    ParticleVec3 randomVectors[32]; // ctor fills x=y=z=rand()/32768*0.5+0.75
    int randomVectorIndex;    // ctor 0; index into randomVectors for the next particle's velocity; reset only once it exceeds 0x20, so it reaches 0x20, one past the array
};

// SparkParticleEmitter: vtable 0x00555c1c.  Ctor 0x004b9830, deleting dtor 0x004b9970, dtor 0x004b9990,
// slot 10 0x004b99a0 (1055 bytes, reconstructed), position setter 0x004b9dc0.
class SparkParticleEmitter : public GameObject {
public:
    explicit SparkParticleEmitter(int flags);
    virtual ~SparkParticleEmitter();
    virtual int Tick(float dt);
    virtual int Create(void* context, ParticleManager* manager);
    void SetPosition(ParticleVec3 p);

    int firstUpdate;          // ctor 1
    ParticleManager* manager; // stored by slot 27 (null in the ctor)
    float particleLifetime;   // ctor 500.0; slot 10 stores it as each new particle's lifetime
    float field_0x38;         // ctor 0
    float speed;              // ctor 1.0, never changed here; slot 10 copies it to previousSpeed (DustParticleEmitter's speed)
    float emitRate;           // ctor 2400.0; slot 10 emits dt * it particles per tick
    ParticleVec3 position;    // ctor 0; SetPosition's arguments
    ParticleVec3 previousPosition; // SetPosition copies position here first
    float previousSpeed;      // ctor 0; slot 10 stores speed here after emitting, as Dust's slot 10 does (no reader)
    int burstPending;  // ctor 0; slot 10 idles while it is clear and clears it after emitting one burst; Vehicle/Bike impact handlers set it after SetPosition
    float idleTime;  // ctor 0; slot 10 adds dt while no burst is pending and clears it after a burst; above 0.25 the burst restarts from the current position
    float emitRemainder;      // ctor 0; fractional particle remainder carried between ticks
    int field_0x6c;           // ctor 0
    int nextFrame;            // ctor 0x2d; each new particle's frame, cycling 0x2d..0x3c
    int particleFlags;        // ctor 0x14; stored in each new particle's flags
    ParticleVec3 launchVelocity; // ctor (0, 2, 0); slot 10 adds it to each new particle velocity
    float randomTable[256];   // ctor fills rand()/32768*0.075
    int randomTableIndex;     // ctor 0; index into randomTable for the next particle's size and growth
    ParticleVec3 randomVectors[8]; // ctor fills each component rand()/32768*10-5
    char field_0x4e8[0x608 - 0x4e8]; // not touched by the ctor
    int randomVectorIndex;    // ctor 0; index into randomVectors for the next particle's velocity
};

// SteamParticleEmitter: vtable 0x00555c9c.  Ctor 0x004b9f40, deleting dtor 0x004ba010, dtor 0x004ba030,
// slot 10 0x004ba070 (590 bytes, reconstructed), setters 0x004ba2c0..0x004ba360.
class SteamParticleEmitter : public GameObject {
public:
    explicit SteamParticleEmitter(int flags);
    virtual ~SteamParticleEmitter();
    virtual int Tick(float dt);
    virtual int Create(void* context, ParticleManager* manager);
    void SetPosition(ParticleVec3 p);
    void Restart();
    void Burst();
    void StopEmitting();
    void SetColor(unsigned char r, unsigned char g, int b);

    int firstUpdate;          // ctor 1
    ParticleManager* manager; // stored by slot 27 (null in the ctor)
    float particleLifetime;   // ctor 500.0; slot 10 passes it as each puff's lifetime
    float field_0x38;         // ctor 3.0
    float startSize;          // ctor 0.1; the newest puff's size and the spacing unit (count = distance / (0.3 * it))
    float pulseDuration;      // ctor 0.25; Restart copies it to pulseTimeLeft
    float pulseTimeLeft;      // ctor 0; Restart copies pulseDuration here, Burst stores 0.0001; slot 10 counts it down by dt and ends the pulse at 0
    ParticleVec3 position;    // ctor 0; SetPosition's arguments
    ParticleVec3 previousPosition; // SetPosition copies position here first
    int emitting;  // ctor 0; Restart (0x004ba300) sets 1, StopEmitting (0x004ba340) clears it
    int nextFrame;            // ctor 14; each new puff's frame, cycling 14..17
    int particleFlags;        // ctor 0x80a; each new puff's flags
    int pulseActive;          // ctor 0; Restart and Burst set 1; slot 10 emits only while it and emitting are set, and clears it when pulseTimeLeft runs out
    int bursting;             // ctor 0; Burst sets 1; slot 10 then emits five puffs per tick until the pulse ends
    float randomTable[256];   // ctor fills each group of four with one value 2*rand()/32768+1; slot 10 reads randomTable[randomTableIndex]
    int randomTableIndex;     // ctor 0; index into randomTable for the next puff's growth
    int color;                // ctor 0xffffff; SetColor packs r<<16|g<<8|b
};

#endif
