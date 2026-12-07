// GameplayDefaults.cpp
//
// The empty defaults: the moving part's and the engine gearbox's destructors
// and the race sound's contact impulse hook.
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
