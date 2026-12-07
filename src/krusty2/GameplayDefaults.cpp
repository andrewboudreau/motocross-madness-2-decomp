// Independently identified gameplay defaults through actual call boundaries.
// Existing view names and original TU ownership remain provisional.
#include "MovingPart.h"
#include "GearRatios.h"
#include "RaceSound.h"

MovingPart::~MovingPart()
{
}

EngineGearbox::~EngineGearbox()
{
}

void RaceSound::NotifyContactImpulse(void*, float, int)
{
}
