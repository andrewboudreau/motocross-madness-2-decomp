// Arrow.h
//
// The arrow manager, a game object made before main.
#ifndef ARROW_H
#define ARROW_H

#include "GameObject.h"

class ArrowManager : public GameObject {
public:
    explicit ArrowManager(int flags);
    virtual ~ArrowManager();
    virtual GameObject* SetRenderContext(RenderTarget* context);    // passes on to GameObject

    unsigned char field_0x2c[0x414 - 0x2c];
    int field_0x414;
    float field_0x418;                         // 1 by default
};

// Written by the initializer only (0 when the allocation fails).
extern ArrowManager* g_ArrowManager;

#endif
