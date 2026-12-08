// ParticleManager.h
//
// The particle system: ParticleManager keeps up to 1000 sprites, ages and
// moves them every tick, and draws each one as a lit, textured square facing
// the camera. The emitters (ParticleEmitters.h) add the particles.
#ifndef PARTICLE_MANAGER_H
#define PARTICLE_MANAGER_H

#include "core/GameObject.h"
#include "core/DebugAlloc.h"

// A COM interface (IUnknown); the destructor releases the vertex buffers
// through it.
class ParticleComObject {
public:
    virtual long __stdcall QueryInterface(void* iid, void** out);
    virtual unsigned long __stdcall AddRef();
    virtual unsigned long __stdcall Release();
};

// A Direct3D 7 vertex buffer (IDirect3DVertexBuffer7), as the manager uses it:
// locked and unlocked to write vertices, and transformed with ProcessVertices.
class ParticleVertexBuffer : public ParticleComObject {
public:
    virtual long __stdcall Lock(unsigned long flags, void** data, unsigned long* size);
    virtual long __stdcall Unlock();
    virtual long __stdcall ProcessVertices(unsigned long op, unsigned long destIndex,
                                           unsigned long count, ParticleVertexBuffer* source,
                                           unsigned long sourceIndex, void* device,
                                           unsigned long flags);
};

// The description Create passes to CreateVertexBuffer (D3DVERTEXBUFFERDESC).
struct ParticleVertexBufferDesc {
    unsigned long size;
    unsigned long caps;
    unsigned long fvf;
    unsigned long vertexCount;
};

// The Direct3D 7 object (IDirect3D7); Create makes the three vertex buffers
// through it.
//! codegen: the particles' own copy, for CreateVertexBuffer's arguments -> ORIGINAL_UNITS.md#directx-interfaces
class ParticleDirect3D : public ParticleComObject {
public:
    virtual long __stdcall EnumDevices();
    virtual long __stdcall CreateDevice();
    virtual long __stdcall CreateVertexBuffer(ParticleVertexBufferDesc* desc,
                                              ParticleVertexBuffer** buffer, unsigned long flags);
};

// GameObject::renderContext as Create walks it: its device, then the
// device's Direct3D object.
struct ParticleDeviceHolder {
    char field_0x00[0x194];
    ParticleDirect3D* direct3D;
};
struct ParticleRenderContext {
    char field_0x00[4];
    ParticleDeviceHolder* device;
};

// The sprite sheet: the TextureMap that TerrainLoadTexture returns. Create
// builds its surface with CreateTextureSurface; the destructor releases it.
class ParticleTexture : public BaseObject {
public:
    virtual int CreateSurface();
    virtual int LoadSurface();
    virtual ParticleTexture* Clone();
    virtual int IsResident();
    virtual int CreateTextureSurface(int upload, int asRenderTarget, int localVideo);
};
class LightManager;
class TextureMapManager;
// TerrainLoadTexture, which loads the sprite sheet through the texture
// manager.
#include "TextureLoader.h"

// A transformed and lit vertex (D3DTLVERTEX): one corner of the sprite
// square. Create sets only x, y and z of the four corners.
struct ParticleCornerVertex {
    float x, y, z;
    float rhw;
    unsigned int color;           // diffuse (Render3D keeps only its rgb after lighting)
    unsigned int specular;
    float tu, tv;
};

// The texture coordinates (u, v) of a sprite cell's four corners. Create fills
// cells 0 to 17 and 29 to 60 of the 61-cell table.
struct ParticleUVRect {
    float u0, v0, u1, v1, u2, v2, u3, v3;
};

struct ParticleVec3 {
    float x, y, z;
    ParticleVec3() {}
    ParticleVec3(float x_, float y_, float z_) { x = x_; y = y_; z = z_; }
    ParticleVec3 operator*(float s) const { return ParticleVec3(x * s, y * s, z * s); }
    float LengthSquared() const { return z * z + (y * y + x * x); }
    ParticleVec3 operator+(const ParticleVec3& o) const { return ParticleVec3(x + o.x, y + o.y, z + o.z); }
    ParticleVec3 operator-(const ParticleVec3& o) const { return ParticleVec3(x - o.x, y - o.y, z - o.z); }
    ParticleVec3& operator+=(const ParticleVec3& o) { x += o.x; y += o.y; z += o.z; return *this; }
};

inline ParticleVec3 operator*(float s, const ParticleVec3& v) { return ParticleVec3(s * v.x, s * v.y, s * v.z); }

// The screen square Render3D projects a particle to and clips against the
// render target.
struct ParticleScreenRect {
    float top, bottom, left, right;
};

// The position at the start of a vertex in a locked vertex buffer: Render3D
// writes each particle's position there, half a unit up, and reads the
// transformed vertex back.
struct ParticleVertex {
    float x, y, z;
};

// One live sprite. AddParticle fills it in, Tick ages and moves it, and
// Render3D projects it.
struct Particle {
    // What Tick does to the particle every tick.
    enum Flags {
        IntegratePosition = 4,
        Grow = 8,
        ApplyGravity = 0x10
    };

    ParticleVec3 position;   // AddParticle's position; moved by the velocity (IntegratePosition)
    int color;               // AddParticle's last argument (emitters pass 0xffffff or a packed rgb)
    int frame;               // the sprite cell: AddParticle's third argument (an emitter's cycling index)
    float age;               // Tick adds dt*1000 each tick
    float lifetime;          // Tick recycles the particle once age passes it
    float size;              // grows by dt*growth every tick (Grow)
    float growth;            // see size
    ParticleScreenRect screenRect;  // the projected square (Render3D)
    unsigned int flags;      // Flags
    ParticleVec3 velocity;   // added to the position times dt (IntegratePosition); gravity is added to it (ApplyGravity)
    ParticleVertex* vertex;  // Render3D points it into the locked transformed buffer, one vertex per particle; the depth sort reads vertex->z
};

// The depth sort's qsort comparator: the larger screen z, the farther vertex,
// first.
int CompareParticleDepth(const void* a, const void* b);

class ParticleManager : public GameObject {
public:
    explicit ParticleManager(int flags);
    virtual ~ParticleManager();
    virtual int Tick(float dt);
    virtual int Render3D();
    // Allocates the particles, makes the vertex buffers and the square
    // indices, fills the sprite-cell table and loads the sprite sheet;
    // returns this, or releases itself and returns 0 when a vertex buffer or
    // the index array cannot be made.
    virtual ParticleManager* Create(int parentArg, TextureMapManager* textures,
                                    const char* textureName, LightManager* lights);

    // Takes the next particle from the free tail of the table and fills it in;
    // returns 0 when all 1000 are in use.
    int AddParticle(float age, const ParticleVec3* position, int frame, float size,
                    float lifetime, float growth, unsigned int flags, int color);

    int activeCount;                    // live particles at the head of particles[]; Tick swaps dead ones past it
    int visibleCount;                   // the particles Render3D draws this frame
    char field_0x34[0x40 - 0x34];
    Particle* particles[1000];          // zeroed by the constructor, allocated by Create, freed by the destructor
    Particle* visible[1000];            // Render3D collects the drawable particles here and sorts them by depth
    ParticleTexture* texture;           // the sprite sheet Create loads; the destructor releases it
    ParticleVertexBuffer* vertexBuffer;              // 1500 transformed vertices (D3DFVF_TLVERTEX); released by the destructor
    ParticleVertexBuffer* indexBufferObject;         // 1500 untransformed vertices (D3DFVF_LVERTEX); Render3D fills it; released by the destructor
    ParticleVertexBuffer* quadVertexBuffer;          // 4000 transformed vertices: Create clears them; Render3D writes four per visible particle and draws them indexed
    int field_0x1f90;                   // set to 1 by the constructor and again by Create
    unsigned short* indices;            // six per particle, filled by Create; deleted by the destructor
    ParticleVec3 gravity;               // (0, -64, 0) from the constructor; Tick adds dt*gravity to the velocity of flagged particles
    ParticleCornerVertex corners[4];    // Create: (1,1,0), (-1,1,0), (1,-1,0), (-1,-1,0)
    ParticleVec3 cornerNormals[4];      // Create: (+-1, +-1, 0.25) normalised
    LightManager* lightManager;         // Create's last argument; Render3D lights the corner normals through it (LightManager::LightVertices)
};

#endif
