// VehicleDefaults.cpp
//
// Two of Vehicle's virtual methods that do nothing unless a vehicle
// overrides them: the control a crashed vehicle takes each step, and the
// force feedback.

#include "Vehicle.h"

//! order: these two are identical-code folds, so their place is unknown -> ORIGINAL_UNITS.md#definition-order
void Vehicle::ApplyCrashedControl()
{
}

void Vehicle::UpdateForceFeedback()
{
}
