// GhostMod.cpp
//
// GhostMod1, which fades a model's vertex colours over a set time.

#include "GhostMod.h"

#include "DebugAlloc.h"
#include "TrackGame.h"

#define GHOST_MOD_NONE 3.402823466e+38F       // FLT_MAX

GhostMod1::GhostMod1(int flags)
    : D3DIMSoultreeModifier(flags)
{
    timeRemaining = 0;
    totalDuration = 0;
}

void GhostMod1::ModifyMesh(D3DIMSoultreeObject* object, SoultreeSurface* mesh,
                           SoultreeSurface** out)
{
    *out = mesh;
    if (timeRemaining > 0.0f) {
        unsigned int alpha = (unsigned char)(int)(200.0f - timeRemaining / totalDuration * 100.0f) << 24;
        for (int i = 0; i < mesh->vertexCount; i++) {
            mesh->vertices[i].diffuse &= 0xffffff;
            mesh->vertices[i].diffuse |= alpha;
        }
    }
}

void GhostMod1::StartFade(float duration)
{
    if (duration == 0.0f) {
        timeRemaining = GHOST_MOD_NONE;
        totalDuration = GHOST_MOD_NONE;
    } else {
        timeRemaining = duration;
        totalDuration = duration;
    }
}

int GhostMod1::Tick(float frameTime)
{
    if (timeRemaining != GHOST_MOD_NONE) {
        float remaining = timeRemaining - g_TrackGame->frameTime;
        timeRemaining = remaining > 0.0f ? remaining : 0.0f;
    }
    return GameObject::Tick(frameTime);
}

GhostMod1::~GhostMod1()
{
}
