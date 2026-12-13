// ParticleEmitters.h
//
// The particle emitters: dust, dirt chunks, dirt spray, sparks and steam. Each
// one is a GameObject on a bike, a vehicle or the scene; every tick it adds
// particles along the way it moved to the ParticleManager its Create was
// given.
#ifndef PARTICLE_EMITTERS_H
#define PARTICLE_EMITTERS_H

#include "ParticleManager.h"

// Dust behind a moving body: Tick spreads it along the segment the emitter
// moved, its spacing and lifetime following the speed.
class DustParticleEmitter : public GameObject {
public:
    explicit DustParticleEmitter(int flags);
    virtual ~DustParticleEmitter();
    virtual int Tick(float dt);
    virtual int Create(RenderTarget* context, ParticleManager* manager);
    void SetPosition(ParticleVec3 p, float intensity);
    void SetColor(unsigned char r, unsigned char g, int b);

    int firstUpdate;          // starts at 1; Tick clears it after copying position to previousPosition
    ParticleManager* manager; // stored by Create (null before); AddParticle's target
    float particleLifetime;   // starts at 4000.0; Tick sets it to speed*2000 clamped to 500..1000 and passes it as each particle's lifetime (a quarter of it as the starting age)
    float lifetimeScale;      // starts at 6.0
    float speed;              // starts at 1.0; Tick sets it from the distance moved / dt, clamped to 0.1..2.0
    float maxAge;             // starts at 10.0
    //! codegen: these two plain ParticleVec3, so the constructor zeroes position and copies it -> PARTICLES.md#position-and-previousposition
    ParticleVec3 position;    // SetPosition's xyz
    ParticleVec3 previousPosition; // SetPosition (and Tick) copy position here first
    float previousSpeed;      // Tick stores speed here after emitting and uses it for the spacing and size ramp
    int activeThisFrame;      // Tick emits only while it is set; UpdateContactEffect sets it and UpdateAttachmentEffects clears it (through the SoultreeAttachedObject view)
    int primed;               // Tick sets it and skips the first active tick; cleared while inactive
    float field_0x68;         // Tick clears it while inactive (no reader decoded)
    float spacingRemainder;   // Tick stores the distance left after the last particle (no reader decoded)
    int nextFrame;            // each new particle's frame, cycling 0..12
    int particleFlags;        // starts at 10; each new particle's flags (UpdateAttachmentEffects sets and clears 0x800 through the SoultreeAttachedObject view)
    float intensity;          // SetPosition's fourth argument; scales speed in Tick
    int color;                // starts at 0xffffff; SetColor packs r<<16|g<<8|b
};


// Dirt chunks, thrown up while the bike slides and by the scene's chunk
// emitters. Tick writes the particles straight into the manager's table: dt
// times the rate of them, the fraction carried over, spread along the segment
// moved this tick.
class DirtChunkParticleEmitter : public GameObject {
public:
    explicit DirtChunkParticleEmitter(int flags);
    virtual ~DirtChunkParticleEmitter();
    virtual int Tick(float dt);
    virtual int Create(RenderTarget* context, ParticleManager* manager);

    int firstUpdate;          // starts at 1
    ParticleManager* manager; // stored by Create (null before)
    float particleLifetime;   // starts at 375.0; Tick stores it as each new particle's lifetime
    float field_0x38;         // starts at 6.0
    float speed;              // starts at 1.0, never changed here; Tick copies it to previousSpeed (DustParticleEmitter's speed)
    float emitRate;           // starts at 200.0; Tick emits dt * it particles per tick
    //! codegen: these two plain ParticleVec3, so the constructor zeroes position and copies it -> PARTICLES.md#position-and-previousposition
    ParticleVec3 position;    // starts at 0
    ParticleVec3 previousPosition; // starts at 0
    float previousSpeed;      // Tick stores speed here after emitting, as Dust's Tick does (no reader)
    int activeThisFrame;      // Tick emits only while it is set (Bike attaches it as the slide emitter, which UpdateAttachmentEffects clears every frame)
    float emitRemainder;      // Tick carries the fractional particle count between ticks
    int field_0x68;           // starts at 0
    int nextFrame;            // starts at 0x1d; each new particle's frame, cycling 0x1d..0x2c
    int particleFlags;        // starts at 0x14; stored in each new particle's flags
    ParticleVec3 launchVelocity; // starts at (0, 2, 0); Tick adds it to each new particle's velocity
    float randomTable[256];   // the constructor fills it with rand()/32768*0.25
    int randomTableIndex;     // index into randomTable for the next particle's size; reset only once it passes 256, so it reaches 256, one past the table
    ParticleVec3 randomVectors[32]; // the constructor fills each component with rand()/32768+0.5
    int randomVectorIndex;    // index into randomVectors for the next particle's velocity; reset only once it passes 32, so it reaches 32, one past the array
};

// Dirt spray from the scene's spray emitters; Tick works as DirtChunk's does.
class DirtSprayParticleEmitter : public GameObject {
public:
    explicit DirtSprayParticleEmitter(int flags);
    virtual ~DirtSprayParticleEmitter();
    virtual int Tick(float dt);
    virtual int Create(RenderTarget* context, ParticleManager* manager);

    int firstUpdate;          // starts at 1
    ParticleManager* manager; // stored by Create (null before)
    float particleLifetime;   // starts at 750.0; Tick stores it as each new particle's lifetime
    float field_0x38;         // starts at 6.0
    float speed;              // starts at 1.0, never changed here; Tick copies it to previousSpeed (DustParticleEmitter's speed)
    float emitRate;           // starts at 200.0; Tick emits dt * it particles per tick
    //! codegen: these two plain ParticleVec3, so the constructor zeroes position and copies it -> PARTICLES.md#position-and-previousposition
    ParticleVec3 position;    // starts at 0
    ParticleVec3 previousPosition; // starts at 0
    float previousSpeed;      // Tick stores speed here after emitting, as Dust's Tick does (no reader)
    int active;               // Tick emits only while it is set
    float emitRemainder;      // Tick carries the fractional particle count between ticks
    int field_0x68;           // starts at 0
    int nextFrame;            // each new particle's frame, cycling 0..12
    int particleFlags;        // starts at 0x1e; stored in each new particle's flags
    ParticleVec3 launchVelocity; // starts at (0, 2, 0); Tick adds it to each new particle's velocity
    float randomTable[256];   // the constructor fills it with (rand()/32768+1)*0.25
    int randomTableIndex;     // index into randomTable for the next particle's size; reset only once it passes 256, so it reaches 256, one past the table
    ParticleVec3 randomVectors[32]; // the constructor fills each with x=y=z=rand()/32768*0.5+0.75
    int randomVectorIndex;    // index into randomVectors for the next particle's velocity; reset only once it passes 32, so it reaches 32, one past the array
};

// Sparks from an impact: Bike's and Vehicle's ApplyCollisionEvent place the
// emitter and set burstPending, and Tick fires one burst like DirtChunk's.
class SparkParticleEmitter : public GameObject {
public:
    explicit SparkParticleEmitter(int flags);
    virtual ~SparkParticleEmitter();
    virtual int Tick(float dt);
    virtual int Create(RenderTarget* context, ParticleManager* manager);
    void SetPosition(ParticleVec3 p);

    int firstUpdate;          // starts at 1
    ParticleManager* manager; // stored by Create (null before)
    float particleLifetime;   // starts at 500.0; Tick stores it as each new particle's lifetime
    float field_0x38;         // starts at 0
    float speed;              // starts at 1.0, never changed here; Tick copies it to previousSpeed (DustParticleEmitter's speed)
    float emitRate;           // starts at 2400.0; Tick emits dt * it particles per tick
    //! codegen: these two plain ParticleVec3, so the constructor zeroes position and copies it -> PARTICLES.md#position-and-previousposition
    ParticleVec3 position;    // starts at 0; SetPosition's arguments
    ParticleVec3 previousPosition; // SetPosition copies position here first
    float previousSpeed;      // Tick stores speed here after emitting, as Dust's Tick does (no reader)
    int burstPending;  // Tick idles while it is clear and clears it after emitting one burst; Bike's and Vehicle's ApplyCollisionEvent set it after SetPosition
    float idleTime;  // Tick adds dt while no burst is pending and clears it after a burst; above 0.25 the burst restarts from the current position
    float emitRemainder;      // the fractional particle count carried between ticks
    int field_0x6c;           // starts at 0
    int nextFrame;            // starts at 0x2d; each new particle's frame, cycling 0x2d..0x3c
    int particleFlags;        // starts at 0x14; stored in each new particle's flags
    ParticleVec3 launchVelocity; // starts at (0, 2, 0); Tick adds it to each new particle's velocity
    float randomTable[256];   // the constructor fills it with rand()/32768*0.075
    int randomTableIndex;     // index into randomTable for the next particle's size and growth
    ParticleVec3 randomVectors[8]; // the constructor fills each component with rand()/32768*10-5
    char field_0x4e8[0x608 - 0x4e8]; // not touched by the constructor
    int randomVectorIndex;    // index into randomVectors for the next particle's velocity
};

// Steam puffs: while a pulse runs, Tick emits a trail of puffs between the
// previous and the current position. Restart starts a pulse, Burst a short
// one of five puffs a tick, and StopEmitting ends the emitting.
class SteamParticleEmitter : public GameObject {
public:
    explicit SteamParticleEmitter(int flags);
    virtual ~SteamParticleEmitter();
    virtual int Tick(float dt);
    virtual int Create(RenderTarget* context, ParticleManager* manager);
    void SetPosition(ParticleVec3 p);
    void Restart();
    void Burst();
    void StopEmitting();
    void SetColor(unsigned char r, unsigned char g, int b);

    int firstUpdate;          // starts at 1
    ParticleManager* manager; // stored by Create (null before)
    float particleLifetime;   // starts at 500.0; Tick passes it as each puff's lifetime
    float field_0x38;         // starts at 3.0
    float startSize;          // starts at 0.1; the newest puff's size and the spacing unit (count = distance / (0.3 * it))
    float pulseDuration;      // starts at 0.25; Restart copies it to pulseTimeLeft
    float pulseTimeLeft;      // Restart copies pulseDuration here, Burst stores 0.0001; Tick counts it down by dt and ends the pulse at 0
    //! codegen: these two plain ParticleVec3, so the constructor zeroes position and copies it -> PARTICLES.md#position-and-previousposition
    ParticleVec3 position;    // starts at 0; SetPosition's arguments
    ParticleVec3 previousPosition; // SetPosition copies position here first
    int emitting;  // Restart sets it, StopEmitting clears it
    int nextFrame;            // starts at 14; each new puff's frame, cycling 14..17
    int particleFlags;        // starts at 0x80a; each new puff's flags
    int pulseActive;          // Restart and Burst set it; Tick emits only while it and emitting are set, and clears it when pulseTimeLeft runs out
    int bursting;             // Burst sets it; Tick then emits five puffs per tick until the pulse ends
    float randomTable[256];   // the constructor fills each group of four with one value 2*rand()/32768+1; Tick reads randomTable[randomTableIndex]
    int randomTableIndex;     // index into randomTable for the next puff's growth
    int color;                // starts at 0xffffff; SetColor packs r<<16|g<<8|b
};

#endif
