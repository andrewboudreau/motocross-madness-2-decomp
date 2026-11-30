// Exact Vehicle primary-vtable methods. Retail vtable 0x00558a84 has
// object offset 0; each method is verified against its own slot. This is
// a reconstruction grouping, not original translation-unit ownership.
#include <math.h>
#include <float.h>
#include "vehicle/Vehicle.h"
#include "GearRatios.h"
#include "collision/CollisionObject.h"
#include "soultree/SoultreePhysicsCallees.h"
#include "InputModifier.h"
#include "DIKeyCodes.h"

// The cross product goes through a named local. Without it (the slot 35 shape) VC6 loads
// bodyForward.z / .y before bodyUp.x in the y and z terms; any extra live symbol in the
// function (this local, a node or axis pointer local, or slot 35's two parameters) gives
// retail's bodyUp.x-first order. An unused int local does not.
void Vehicle::LoadBodyAxes()
{
    modelNode->GetAxesIn(0, &bodyForward, &bodyUp);
    Vec3 side = ((VehV3&)bodyForward).CrossB(bodyUp);
    sideAxis = side;
}

void Vehicle::StoreBodyAxes(int orthogonalize, int keepZ)
{
    modelNode->SetAxesIn(0, &bodyForward, &bodyUp, orthogonalize, keepZ);
    sideAxis = ((VehV3&)bodyForward).CrossB(bodyUp);
}

float Vehicle::GetSpawnProtectionDuration() { return 3.0f; }

int Vehicle::IsSpawnProtected() { return spawnProtected; }

int Vehicle::CanCrash() { return crashState == 0; }

int Vehicle::GetRespawnKey(int* out)
{
    *out = 15;
    return 1;
}

void Vehicle::ResetCrashTimer() { crashTimer = crashTimerReload; }

int Vehicle::ShouldEmitMovingEffects()
{
    return !airborne && forwardSpeed >= 0.2f;
}

int Vehicle::ShouldRestartSteamEffect()
{
    return prevThrottleFraction < engineState->throttleFraction && crashState == 0 && linearSpeed < 22.0f;
}

int Vehicle::ShouldBurstSteamEffect()
{
    return prevThrottleFraction > engineState->throttleFraction && crashState == 0 && linearSpeed < 22.0f;
}

int Vehicle::UnknownVirtualSlot78()
{
    if (inputMap->IsDeviceButtonDown(3, 2, kModifierAny, 0) && !IsPovHatPressed(1))
        return 1;
    return inputMap->IsDeviceButtonDown(DIK_S, 0, kModifierAny, 0) != 0;
}

int Vehicle::UnknownVirtualSlot79()
{
    if (inputMap->IsDeviceButtonDown(4, 2, kModifierAny, 0) && !IsPovHatPressed(1))
        return 1;
    return inputMap->IsDeviceButtonDown(DIK_X, 0, kModifierAny, 0) != 0;
}

void Vehicle::ApplyLeanCorrection(const Vec3*, const Vec3*) {}
