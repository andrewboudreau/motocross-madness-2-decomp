// Spheres.cpp
//
// The sphere manager, a GameObject the game creates at start-up.
#include "core/GameObject.h"
#include "core/DebugAlloc.h"
#include "Vec3.h"

// The zero vector and the three unit axes; nothing in this file reads them.
//! codegen: these four copy-initialised, for retail's temporary-then-copy -> SPHERES.md#the-vector-constants
static const Vec3 kVec3Zero = Vec3(0.0f, 0.0f, 0.0f);
static const Vec3 kVec3XAxis = Vec3(1.0f, 0.0f, 0.0f);
static const Vec3 kVec3YAxis = Vec3(0.0f, 1.0f, 0.0f);
static const Vec3 kVec3ZAxis = Vec3(0.0f, 0.0f, 1.0f);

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
