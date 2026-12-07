// Shared complete declaration; GhostMod.h documents its provenance.
#ifndef GHOST_MOD_CORE_H
#define GHOST_MOD_CORE_H

#include "D3DIMSoultreeModifierCore.h"

class GhostMod1 : public D3DIMSoultreeModifier {
public:
    explicit GhostMod1(int flags);             // 0x0047bb20 (ret 4)
    virtual ~GhostMod1();                      // 0x0047bc60 (deleting wrapper 0x0047bb50)
    virtual void ModifyMesh(D3DIMSoultreeObject* object, SoultreeSurface* mesh,
                            SoultreeSurface** out);
    // 0x0047bbf0 (ret 4)
    void StartFade(float duration);
    virtual int Tick(float frameTime);

    float timeRemaining;                       // time remaining
    float totalDuration;                       // duration
};

#endif
