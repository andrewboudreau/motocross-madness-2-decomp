#include "TrackGame.h"
#include "EcoSystem.h"

// EcoSystem.cpp reads the renderer flag through the complete class.
int ReadEcoRendererFlag()
{
    return LpGame->bladeRenderer;
}

void WriteEcoRendererFlag(int value)
{
    LpGame->bladeRenderer = value;
}
