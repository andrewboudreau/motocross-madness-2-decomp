// ParticleEmitter.cpp -- the four particle emitter classes of one retail unit (0x004b8a00..0x004b9f3f):
// Dust, DirtChunk, DirtSpray and Spark, in retail order, closed by the unit's vector constants.
// No __FILE__ anchor; the name follows UNATTRIBUTED.md and is provisional (see ParticleEmitters.h
// and docs/ORIGINAL_UNITS.md).
#include "TrackGameGlobal.h"
#include "TrackGame.h"
#include "ParticleEmitters.h"
#include "math/FastMath.h"
#include <stdlib.h>

// ---- DustParticleEmitter ----

DustParticleEmitter::DustParticleEmitter(int flags) : GameObject(flags)
{
    firstUpdate = 1;
    particleLifetime = 4000.0f;
    speed = 1.0f;
    lifetimeScale = 6.0f;
    maxAge = 10.0f;
    position.x = 0;
    position.y = 0;
    position.z = 0;
    previousPosition = position;
    field_0x68 = 0;
    spacingRemainder = 0;
    previousSpeed = 0;
    activeThisFrame = 0;
    primed = 0;
    nextFrame = 0;
    manager = 0;
    particleFlags = 10;
    intensity = 0;
    color = 0xffffff;
}

DustParticleEmitter::~DustParticleEmitter() {}

int DustParticleEmitter::Create(void* context, ParticleManager* m)
{
    GameObject::SetRenderContext(context);
    if (m) {
        manager = m;
        return (int)this;
    }
    Release();
    return 0;
}

// 0x004b8ab0.  Spawns dust along the segment the emitter moved this tick; the spacing and the
// particles' lifetime follow the speed (distance / dt, scaled by intensity when it is nonzero).
int DustParticleEmitter::Tick(float dt)
{
    if (g_TrackGame->paused == 0) {
        if (activeThisFrame == 0) {
            field_0x68 = 0;
            spacingRemainder = 0;
            previousPosition = position;
            primed = 0;
            return 1;
        }
        if (primed == 0) {
            primed = 1;
            return 1;
        }
        if (firstUpdate) {
            firstUpdate = 0;
            previousPosition = position;
            return 1;
        }
        ParticleVec3 d(position.x - previousPosition.x, position.y - previousPosition.y, position.z - previousPosition.z);
        float lenSq = d.LengthSquared();
        float len = (lenSq == 1.0f) ? 1.0f : FastSqrt(lenSq);
        float rate = len / dt;
        if (intensity == 0.0f)
            speed = rate * 0.013333f;
        else
            speed = rate * (intensity * 0.013333f);
        if (speed < 0.1f) speed = 0.1f;
        if (speed > 2.0f) speed = 2.0f;
        particleLifetime = speed * 2000.0f;
        if (particleLifetime < 500.0f) particleLifetime = 500.0f;
        else if (particleLifetime > 1000.0f) particleLifetime = 1000.0f;
        float spacing = (speed + previousSpeed) * 0.3f;
        dt = len / spacing;  // dt is dead here; retail keeps the particle count in its stack slot
        spacingRemainder = len - spacing * dt;
        float grow = (speed - previousSpeed) / dt;
        float inv = 1.0f / dt;
        float age = particleLifetime * 0.25f;
        ParticleVec3 step = d * inv;
        int i;
        for (i = 0; (float)i < dt; i++) {
            if (manager == 0) return 1;
            ParticleVec3 p = previousPosition + step * (float)i;
            float size = (float)i * grow + speed;
            if (!manager->AddParticle(age, &p, nextFrame, size, particleLifetime, size + size, particleFlags, color)) return 1;
            nextFrame++;
            if (nextFrame >= 13) nextFrame = 0;
        }
        previousSpeed = speed;
    }
    return 1;
}

void DustParticleEmitter::SetPosition(ParticleVec3 p, float i)
{
    previousPosition = position;
    position = p;
    intensity = i;
}

void DustParticleEmitter::SetColor(unsigned char r, unsigned char g, int b)
{
    color = (r << 16) | (g << 8) | (b & 0xff);
}

// ---- DirtChunkParticleEmitter ----

DirtChunkParticleEmitter::DirtChunkParticleEmitter(int flags) : GameObject(flags)
{
    int i;
    firstUpdate = 1;
    particleLifetime = 375.0f;
    speed = 1.0f;
    field_0x38 = 6.0f;
    emitRate = 200.0f;
    position.x = 0;
    position.y = 0;
    position.z = 0;
    launchVelocity.x = 0;
    launchVelocity.y = 2.0f;
    launchVelocity.z = 0;
    previousPosition = position;
    emitRemainder = 0;
    field_0x68 = 0;
    previousSpeed = 0;
    activeThisFrame = 0;
    nextFrame = 0x1d;
    manager = 0;
    particleFlags = 0x14;
    randomTableIndex = 0;
    randomVectorIndex = 0;
    for (i = 0; i < 256; i++)
        randomTable[i] = ((float)rand() / 32768.0f) * 0.25f;
    for (i = 0; i < 32; i++) {
        randomVectors[i].x = (float)rand() / 32768.0f + 0.5f;
        randomVectors[i].y = (float)rand() / 32768.0f + 0.5f;
        randomVectors[i].z = (float)rand() / 32768.0f + 0.5f;
    }
}

DirtChunkParticleEmitter::~DirtChunkParticleEmitter() {}

int DirtChunkParticleEmitter::Create(void* context, ParticleManager* m)
{
    GameObject::SetRenderContext(context);
    if (m) {
        manager = m;
        return (int)this;
    }
    Release();
    return 0;
}

// 0x004b8f40.  Writes the particles straight into the manager's table: dt (plus the carried
// remainder) times the rate is the number of particles, spread along the segment moved this tick.
int DirtChunkParticleEmitter::Tick(float dt)
{
    if (g_TrackGame->paused == 0) {
        if (firstUpdate) {
            firstUpdate = 0;
            previousPosition = position;
            return 1;
        }
        if (activeThisFrame == 0) {
            emitRemainder = 0;
            field_0x68 = 0;
            return 1;
        }
        ParticleVec3 d(position.x - previousPosition.x, position.y - previousPosition.y, position.z - previousPosition.z);
        dt += emitRemainder;
        float n = dt * emitRate;
        emitRemainder = dt - n / emitRate;
        float inv = 1.0f / n;
        ParticleVec3 step = d * inv;
        ParticleVec3 velStep = (dt * launchVelocity) * inv;
        // The scalar-first form below gives velStep's first component retail's operand order.
        ParticleVec3 gravStep = inv * (dt * manager->gravity);
        int i;
        for (i = 0; (float)i < n; i++) {
            if (manager->activeCount == 1000) return 1;
            manager->particles[manager->activeCount]->age = 0;
            manager->particles[manager->activeCount]->position = (previousPosition + step * (float)i) + (n - (float)i) * velStep;
            manager->particles[manager->activeCount]->frame = nextFrame;
            manager->particles[manager->activeCount]->size = randomTable[randomTableIndex];
            manager->particles[manager->activeCount]->lifetime = particleLifetime;
            // Copying the step inside the loop makes its components newer leaves than the
            // (n - i) scale, so the x product loads the component first like retail
            // (`fld [esp+N]; fmul st(1)`); using gravStep directly gives `fld st(0); fmul`.
            ParticleVec3 g(gravStep.x, gravStep.y, gravStep.z);
            manager->particles[manager->activeCount]->velocity = launchVelocity + (n - (float)i) * g;
            manager->particles[manager->activeCount]->velocity.x = randomVectors[randomVectorIndex].x * manager->particles[manager->activeCount]->velocity.x;
            manager->particles[manager->activeCount]->velocity.y = randomVectors[randomVectorIndex].y * manager->particles[manager->activeCount]->velocity.y;
            manager->particles[manager->activeCount]->velocity.z = randomVectors[randomVectorIndex].z * manager->particles[manager->activeCount]->velocity.z;
            manager->particles[manager->activeCount]->flags = particleFlags;
            manager->particles[manager->activeCount]->growth = randomTable[randomTableIndex] + randomTable[randomTableIndex];
            manager->activeCount++;
            nextFrame++;
            if (nextFrame >= 0x2d) nextFrame = 0x1d;
            randomVectorIndex++;
            if (randomVectorIndex > 0x20) randomVectorIndex = 0;
            randomTableIndex++;
            if (randomTableIndex > 0x100) randomTableIndex = 0;
        }
        previousSpeed = speed;
    }
    return 1;
}

// ---- DirtSprayParticleEmitter ----

DirtSprayParticleEmitter::DirtSprayParticleEmitter(int flags) : GameObject(flags)
{
    int i;
    firstUpdate = 1;
    particleLifetime = 750.0f;
    speed = 1.0f;
    field_0x38 = 6.0f;
    emitRate = 200.0f;
    position.x = 0;
    position.y = 0;
    position.z = 0;
    launchVelocity.x = 0;
    launchVelocity.y = 2.0f;
    launchVelocity.z = 0;
    previousPosition = position;
    emitRemainder = 0;
    field_0x68 = 0;
    previousSpeed = 0;
    active = 0;
    nextFrame = 0;
    manager = 0;
    particleFlags = 0x1e;
    randomTableIndex = 0;
    randomVectorIndex = 0;
    for (i = 0; i < 256; i++)
        randomTable[i] = ((float)rand() / 32768.0f + 1.0f) * 0.25f;
    for (i = 0; i < 32; i++) {
        ParticleVec3 v;
        v.x = v.y = v.z = ((float)rand() / 32768.0f) * 0.5f + 0.75f;
        randomVectors[i] = v;
    }
}

DirtSprayParticleEmitter::~DirtSprayParticleEmitter() {}

int DirtSprayParticleEmitter::Create(void* context, ParticleManager* m)
{
    GameObject::SetRenderContext(context);
    if (m) {
        manager = m;
        return (int)this;
    }
    Release();
    return 0;
}

// 0x004b9460.  Writes the particles straight into the manager's table: dt (plus the carried
// remainder) times the rate is the number of particles, spread along the segment moved this tick.
int DirtSprayParticleEmitter::Tick(float dt)
{
    if (g_TrackGame->paused == 0) {
        if (firstUpdate) {
            firstUpdate = 0;
            previousPosition = position;
            return 1;
        }
        if (active == 0) {
            emitRemainder = 0;
            field_0x68 = 0;
            return 1;
        }
        ParticleVec3 travel(position.x - previousPosition.x, position.y - previousPosition.y,
                            position.z - previousPosition.z);
        dt += emitRemainder;
        float spawnCount = dt * emitRate;
        emitRemainder = dt - spawnCount / emitRate;
        float inv = 1.0f / spawnCount;
        ParticleVec3 step = travel * inv;
        ParticleVec3 velStep = (dt * launchVelocity) * inv;
        // The scalar-first form below gives velStep's first component retail's operand order.
        ParticleVec3 gravStep = inv * (dt * manager->gravity);
        int i;
        for (i = 0; (float)i < spawnCount; i++) {
            if (manager->activeCount == 1000) return 1;
            manager->particles[manager->activeCount]->age = 375.0f;
            manager->particles[manager->activeCount]->position =
                (previousPosition + step * (float)i) + (spawnCount - (float)i) * velStep;
            manager->particles[manager->activeCount]->frame = nextFrame;
            manager->particles[manager->activeCount]->size = randomTable[randomTableIndex];
            manager->particles[manager->activeCount]->lifetime = particleLifetime;
            // Copying the step inside the loop makes its components newer leaves than the
            // (n - i) scale, so the x product loads the component first like retail
            // (`fld [esp+N]; fmul st(1)`); using gravStep directly gives `fld st(0); fmul`.
            ParticleVec3 g(gravStep.x, gravStep.y, gravStep.z);
            manager->particles[manager->activeCount]->velocity = launchVelocity + (spawnCount - (float)i) * g;
            manager->particles[manager->activeCount]->velocity.x = randomVectors[randomVectorIndex].x * manager->particles[manager->activeCount]->velocity.x;
            manager->particles[manager->activeCount]->velocity.y = randomVectors[randomVectorIndex].y * manager->particles[manager->activeCount]->velocity.y;
            manager->particles[manager->activeCount]->velocity.z = randomVectors[randomVectorIndex].z * manager->particles[manager->activeCount]->velocity.z;
            manager->particles[manager->activeCount]->flags = particleFlags;
            manager->particles[manager->activeCount]->growth = randomTable[randomTableIndex] + randomTable[randomTableIndex];
            manager->activeCount++;
            nextFrame++;
            if (nextFrame >= 0xd) nextFrame = 0;
            randomVectorIndex++;
            if (randomVectorIndex > 0x20) randomVectorIndex = 0;
            randomTableIndex++;
            if (randomTableIndex > 0x100) randomTableIndex = 0;
        }
        previousSpeed = speed;
    }
    return 1;
}

// ---- SparkParticleEmitter ----

SparkParticleEmitter::SparkParticleEmitter(int flags) : GameObject(flags)
{
    int i;
    firstUpdate = 1;
    particleLifetime = 500.0f;
    speed = 1.0f;
    field_0x38 = 0;
    emitRate = 2400.0f;
    position.x = 0;
    position.y = 0;
    position.z = 0;
    launchVelocity.x = 0;
    launchVelocity.y = 2.0f;
    launchVelocity.z = 0;
    previousPosition = position;
    emitRemainder = 0;
    field_0x6c = 0;
    previousSpeed = 0;
    burstPending = 0;
    idleTime = 0;
    nextFrame = 0x2d;
    manager = 0;
    particleFlags = 0x14;
    randomTableIndex = 0;
    randomVectorIndex = 0;
    for (i = 0; i < 256; i++)
        randomTable[i] = ((float)rand() / 32768.0f) * 0.075f;
    for (i = 0; i < 8; i++) {
        randomVectors[i].x = ((float)rand() / 32768.0f) * 10.0f - 5.0f;
        randomVectors[i].y = ((float)rand() / 32768.0f) * 10.0f - 5.0f;
        randomVectors[i].z = ((float)rand() / 32768.0f) * 10.0f - 5.0f;
    }
}

SparkParticleEmitter::~SparkParticleEmitter() {}

int SparkParticleEmitter::Create(void* context, ParticleManager* m)
{
    GameObject::SetRenderContext(context);
    if (m) {
        manager = m;
        return (int)this;
    }
    Release();
    return 0;
}

// 0x004b99a0.  Like DirtChunk, but fires once while burstPending is set and then switches itself off.
int SparkParticleEmitter::Tick(float dt)
{
    if (g_TrackGame->paused == 0) {
        if (firstUpdate) {
            firstUpdate = 0;
            previousPosition = position;
            return 1;
        }
        if (burstPending == 0) {
            idleTime = dt + idleTime;
            emitRemainder = 0;
            field_0x6c = 0;
            return 1;
        }
        if (idleTime > 0.25)
            previousPosition = position;
        ParticleVec3 d(position.x - previousPosition.x, position.y - previousPosition.y, position.z - previousPosition.z);
        dt += emitRemainder;
        float n = dt * emitRate;
        emitRemainder = dt - n / emitRate;
        float inv = 1.0f / n;
        ParticleVec3 step = d * inv;
        ParticleVec3 velStep = (dt * launchVelocity) * inv;
        // The scalar-first form below gives velStep's first component retail's operand order.
        ParticleVec3 gravStep = inv * (dt * manager->gravity);
        int i;
        for (i = 0; (float)i < n; i++) {
            if (manager->activeCount == 1000) {
                previousSpeed = speed;
                burstPending = 0;
                idleTime = 0;
                return 1;
            }
            manager->particles[manager->activeCount]->age = 0;
            manager->particles[manager->activeCount]->position = (previousPosition + step * (float)i) + (n - (float)i) * velStep;
            manager->particles[manager->activeCount]->frame = nextFrame;
            manager->particles[manager->activeCount]->size = randomTable[randomTableIndex];
            manager->particles[manager->activeCount]->lifetime = particleLifetime;
            // Copying the step inside the loop makes its components newer leaves than the
            // (n - i) scale, so the x product loads the component first like retail
            // (`fld [esp+N]; fmul st(1)`); using gravStep directly gives `fld st(0); fmul`.
            ParticleVec3 g(gravStep.x, gravStep.y, gravStep.z);
            manager->particles[manager->activeCount]->velocity = launchVelocity + (n - (float)i) * g;
            manager->particles[manager->activeCount]->velocity.x = randomVectors[randomVectorIndex].x;
            manager->particles[manager->activeCount]->velocity.y = randomVectors[randomVectorIndex].y;
            manager->particles[manager->activeCount]->velocity.z = randomVectors[randomVectorIndex].z;
            manager->particles[manager->activeCount]->flags = particleFlags;
            manager->particles[manager->activeCount]->growth = randomTable[randomTableIndex] + randomTable[randomTableIndex];
            manager->activeCount++;
            nextFrame++;
            if (nextFrame >= 0x3d) nextFrame = 0x2d;
            randomVectorIndex++;
            if (randomVectorIndex > 0x20) randomVectorIndex = 0;
            randomTableIndex++;
            if (randomTableIndex > 0x100) randomTableIndex = 0;
        }
        previousSpeed = speed;
        burstPending = 0;
        idleTime = 0;
    }
    return 1;
}

void SparkParticleEmitter::SetPosition(ParticleVec3 p)
{
    previousPosition = position;
    position = p;
}

// ---- Vector constants ----

// The four TU-private constant vectors at 0x004b9e00..0x004b9f3f (.CRT$XCU 216-219), the set of
// "vector constants" initialisers that opens or closes about 73 retail units; here it closes the
// four emitter classes.  Globals at 0x00689128 (0,0,0), 0x00689138 (1,0,0), 0x00689148 (0,1,0)
// and 0x00689118 (0,0,1); no reader.  Copy-initialisation gives retail's stack temporary plus copy.
struct EmitterConstVec3 {
    float x, y, z;
    EmitterConstVec3(float x_, float y_, float z_) { x = x_; y = y_; z = z_; }
};
static const EmitterConstVec3 kVec3Zero = EmitterConstVec3(0.0f, 0.0f, 0.0f);
static const EmitterConstVec3 kVec3XAxis = EmitterConstVec3(1.0f, 0.0f, 0.0f);
static const EmitterConstVec3 kVec3YAxis = EmitterConstVec3(0.0f, 1.0f, 0.0f);
static const EmitterConstVec3 kVec3ZAxis = EmitterConstVec3(0.0f, 0.0f, 1.0f);
