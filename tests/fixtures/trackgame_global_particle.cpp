#include "TrackGameGlobal.h"
#include "TrackGame.h"
#include "ParticleManager.h"

int ReadParticleRendererFlag()
{
    return LpGame->bladeRenderer;
}

void WriteParticleRendererFlag(int value)
{
    LpGame->bladeRenderer = value;
}
