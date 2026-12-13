// Nulls.cpp
//
// The null manager, a game object created before main.
#include "core/GameObject.h"
#include "core/DebugAlloc.h"

// A GameObject with storage of its own that only the constructor touches.
class NullManager : public GameObject {
public:
    explicit NullManager(int flags);
    virtual ~NullManager();
    virtual GameObject* SetRenderContext(RenderTarget* context);

    char field_0x2c[0x414 - 0x2c];
    int field_0x414;    // zeroed by the constructor; nothing else in the unit touches it
};

NullManager::NullManager(int flags) : GameObject(flags)
{
    field_0x414 = 0;
}

NullManager::~NullManager()
{
}

// Created before main; 0 when the allocation fails.
NullManager* g_nullManager = new(__FILE__, 5) NullManager(1);

// Passes the render context to GameObject.
//! retail-quirk: an override that only calls its base -> PHYSICS_VALIDATION.md#wave-4-binding-evidence
GameObject* NullManager::SetRenderContext(RenderTarget* context)
{
    GameObject::SetRenderContext(context);
    return this;
}
