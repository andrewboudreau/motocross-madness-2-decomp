#include "Arrow.h"
#include "DebugAlloc.h"

ArrowManager* g_ArrowManager = new (__FILE__, 4) ArrowManager(1);

ArrowManager::ArrowManager(int flags) : GameObject(flags) {
    field_0x414 = 0;
    field_0x418 = 1.0f;
}

ArrowManager::~ArrowManager() {
}

// Folded with the identical overrides of other managers into 0x00462e30.
GameObject* ArrowManager::SetRenderContext(void* context) {
    GameObject::SetRenderContext(context);
    return this;
}
