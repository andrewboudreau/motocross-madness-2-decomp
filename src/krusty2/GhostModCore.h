// GhostModCore.h
//
// The ghost modifier with only the modifier core, for GhostMod.h and the
// bike code.
#ifndef GHOST_MOD_CORE_H
#define GHOST_MOD_CORE_H

#include "D3DIMSoultreeModifierCore.h"

// A modifier that fades a model's vertex colours. StartFade starts a fade of
// `duration` seconds (0: none, both times FLT_MAX, so it never ends); Tick
// counts timeRemaining down by the frame time, and while time remains
// ModifyMesh sets the alpha byte of every vertex colour to
// 200 - 100 * remaining / duration.
class GhostMod1 : public D3DIMSoultreeModifier {
public:
    explicit GhostMod1(int flags);
    virtual ~GhostMod1();
    virtual void ModifyMesh(D3DIMSoultreeObject* object, SoultreeSurface* mesh,
                            SoultreeSurface** out);
    void StartFade(float duration);
    virtual int Tick(float frameTime);

    float timeRemaining;                       // time remaining
    float totalDuration;                       // duration
};

#endif
