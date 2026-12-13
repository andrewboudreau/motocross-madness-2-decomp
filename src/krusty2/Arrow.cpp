// Arrow.cpp
//
// The arrow manager, a game object made before main.
#include "Arrow.h"
#include "DebugAlloc.h"

ArrowManager* g_ArrowManager = new (__FILE__, 4) ArrowManager(1);

ArrowManager::ArrowManager(int flags) : GameObject(flags)
{
    field_0x414 = 0;
    field_0x418 = 1.0f;
}

ArrowManager::~ArrowManager()
{
}

// Passes the context on to GameObject.
//! retail-quirk: an override that only passes on to GameObject -> ARCADEOBJECT.md#arrowmanagersetrendercontext
GameObject* ArrowManager::SetRenderContext(RenderTarget* context)
{
    GameObject::SetRenderContext(context);
    return this;
}
