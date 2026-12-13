// Spheres.cpp
//
// The sphere manager, a GameObject the game creates at start-up.
#include "core/GameObject.h"
#include "core/DebugAlloc.h"

// The zero vector and the three unit axes; nothing in this file reads them.
struct SphereConstVec3 {
    float x, y, z;
    SphereConstVec3(float x_, float y_, float z_) { x = x_; y = y_; z = z_; }
};
//! codegen: these four copy-initialised, for retail's temporary-then-copy -> SPHERES.md#the-vector-constants
static const SphereConstVec3 kVec3Zero = SphereConstVec3(0.0f, 0.0f, 0.0f);
static const SphereConstVec3 kVec3XAxis = SphereConstVec3(1.0f, 0.0f, 0.0f);
static const SphereConstVec3 kVec3YAxis = SphereConstVec3(0.0f, 1.0f, 0.0f);
static const SphereConstVec3 kVec3ZAxis = SphereConstVec3(0.0f, 0.0f, 1.0f);

class SphereManager : public GameObject {
public:
    explicit SphereManager(int flags);
    virtual ~SphereManager();
    virtual GameObject* SetRenderContext(RenderTarget* context);
    char field_0x2c[0x3e8];  // not used in this file
    int field_0x414;  // zeroed by the constructor
};

SphereManager::SphereManager(int flags)
    : GameObject(flags)
{
    field_0x414 = 0;
}

SphereManager::~SphereManager()
{
}

// The manager, created at start-up.
SphereManager* g_pSphereManager = new(__FILE__, 4) SphereManager(1);

// Passes the context on to GameObject and returns the manager.
GameObject* SphereManager::SetRenderContext(RenderTarget* context)
{
    GameObject::SetRenderContext(context);
    return this;
}
