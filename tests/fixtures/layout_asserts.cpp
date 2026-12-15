// layout_asserts.cpp
//
// The class layouts the game's code relies on, checked at compile time: each
// typedef has a negative array size, and the file fails to compile, when a
// size or member offset differs from retail's. The headers held these checks
// until W5 S7; test_layout_asserts compiles the file with VC6.
#include <stddef.h>
#include "Vehicle.h"
#include "Bike.h"
#include "KrustyBike.h"
#include "Tire.h"
#include "CollisionObject.h"
#include "CollisionCharacter.h"
#include "GraphicsTest.h"
#include "SoultreeQuadTreeRenderer.h"
#include "Wrecker.h"

#define VEH_CHECK_OFFSET(cls, member, off) \
    typedef char veh_assert_##member##_##off[(offsetof(cls, member) == (off)) ? 1 : -1]

// Vehicle (VehicleCore.h): its own members, then its size with the virtual base.
VEH_CHECK_OFFSET(Vehicle, forwardSpeed, 0x434);
VEH_CHECK_OFFSET(Vehicle, turnRate, 0x43C);
VEH_CHECK_OFFSET(Vehicle, movingForward, 0x440);
VEH_CHECK_OFFSET(Vehicle, crashState, 0x444);
VEH_CHECK_OFFSET(Vehicle, speedGainLimit, 0x450);
VEH_CHECK_OFFSET(Vehicle, crashTimer, 0x454);
VEH_CHECK_OFFSET(Vehicle, crashTimerReload, 0x458);
VEH_CHECK_OFFSET(Vehicle, inputMap, 0x468);
VEH_CHECK_OFFSET(Vehicle, inputDevice, 0x46C);
VEH_CHECK_OFFSET(Vehicle, throttleInput, 0x470);
VEH_CHECK_OFFSET(Vehicle, steerInput, 0x474);
VEH_CHECK_OFFSET(Vehicle, throttleOn, 0x478);
VEH_CHECK_OFFSET(Vehicle, driveDisengaged, 0x479);
VEH_CHECK_OFFSET(Vehicle, backingUp, 0x47A);
VEH_CHECK_OFFSET(Vehicle, steerState, 0x47C);
VEH_CHECK_OFFSET(Vehicle, engineState, 0x480);
VEH_CHECK_OFFSET(Vehicle, justLanded, 0x484);
VEH_CHECK_OFFSET(Vehicle, takeoffPosition, 0x488);
VEH_CHECK_OFFSET(Vehicle, takeoffVelocity, 0x494);
VEH_CHECK_OFFSET(Vehicle, driveForceScale, 0x4A4);
VEH_CHECK_OFFSET(Vehicle, wheelsInContact, 0x4A8);
VEH_CHECK_OFFSET(Vehicle, leanAngle, 0x4AC);
VEH_CHECK_OFFSET(Vehicle, leanCos, 0x4B0);
VEH_CHECK_OFFSET(Vehicle, wheelForwardAlignment, 0x4B4);
VEH_CHECK_OFFSET(Vehicle, turnAngle, 0x4B8);
VEH_CHECK_OFFSET(Vehicle, steerRate, 0x4BC);
VEH_CHECK_OFFSET(Vehicle, tiltAxisLocal, 0x4C0);
VEH_CHECK_OFFSET(Vehicle, sideAxis, 0x4CC);
VEH_CHECK_OFFSET(Vehicle, suspensionWeightScale, 0x4D8);
VEH_CHECK_OFFSET(Vehicle, suspensionMass, 0x4DC);
VEH_CHECK_OFFSET(Vehicle, targetLeanAngle, 0x4E0);
VEH_CHECK_OFFSET(Vehicle, leanError, 0x4E4);
VEH_CHECK_OFFSET(Vehicle, scaledTurnRadius, 0x4E8);
VEH_CHECK_OFFSET(Vehicle, wheelBase, 0x4EC);
VEH_CHECK_OFFSET(Vehicle, spawnProtected, 0x4F0);
VEH_CHECK_OFFSET(Vehicle, spawnProtectTimer, 0x4F4);
VEH_CHECK_OFFSET(Vehicle, steerAxis, 0x4F8);
VEH_CHECK_OFFSET(Vehicle, leanAxis, 0x4FC);
VEH_CHECK_OFFSET(Vehicle, throttleAxis, 0x500);
VEH_CHECK_OFFSET(Vehicle, controlInput, 0x504);
VEH_CHECK_OFFSET(Vehicle, prevControlInput, 0x510);
VEH_CHECK_OFFSET(Vehicle, forceFeedbackGain, 0x51C);
VEH_CHECK_OFFSET(Vehicle, steerPoseState, 0x520);
VEH_CHECK_OFFSET(Vehicle, controlResponse, 0x524);
VEH_CHECK_OFFSET(Vehicle, wheelList, 0x53C);
VEH_CHECK_OFFSET(Vehicle, wheelCount, 0x544);
VEH_CHECK_OFFSET(Vehicle, primaryWheel, 0x548);
VEH_CHECK_OFFSET(Vehicle, secondaryWheel, 0x54C);
VEH_CHECK_OFFSET(Vehicle, contactTotal, 0x570);
VEH_CHECK_OFFSET(Vehicle, smoothedVerticalAccel, 0x588);
VEH_CHECK_OFFSET(Vehicle, verticalAccelSmoother, 0x58C);
VEH_CHECK_OFFSET(Vehicle, smoothedForwardAccel, 0x590);
VEH_CHECK_OFFSET(Vehicle, prevLocalForwardVelocity, 0x594);
VEH_CHECK_OFFSET(Vehicle, forwardAccelSmoother, 0x598);
VEH_CHECK_OFFSET(Vehicle, landingLatched, 0x59C);
VEH_CHECK_OFFSET(Vehicle, wheelPointInContact, 0x5A0);
VEH_CHECK_OFFSET(Vehicle, anyWheelInContact, 0x5A4);
VEH_CHECK_OFFSET(Vehicle, allWheelsInContact, 0x5A8);
VEH_CHECK_OFFSET(Vehicle, sparkEmitter, 0x5AC);
VEH_CHECK_OFFSET(Vehicle, prevThrottleFraction, 0x5B0);
VEH_CHECK_OFFSET(Vehicle, prevCrashState, 0x5B4);
typedef char veh_assert_sizeof[(sizeof(Vehicle) == 0x5ec) ? 1 : -1];

// Bike and KrustyBike, each with its 0x2c-byte virtual base.
typedef char bike_assert_sizeof[(sizeof(Bike) == 0x738 + 0x2c) ? 1 : -1];
typedef char kb_assert_sizeof[(sizeof(KrustyBike) == 0x160c + 0x2c) ? 1 : -1];

// Tire and the CollisionPoint it derives from.
typedef char tire_assert_first_field[(offsetof(Tire, invWheelRadius) == 0x1c8) ? 1 : -1];
typedef char tire_assert_last_field[(offsetof(Tire, driveShareComplement) == 0x2bc) ? 1 : -1];
typedef char tire_assert_sizeof[(sizeof(Tire) == 0x2c0) ? 1 : -1];
typedef char tire_assert_collision_point[(sizeof(CollisionPoint) == 0xc4) ? 1 : -1];

// The collision objects.
typedef char collision_object_assert_sizeof[(sizeof(CollisionObject) == 0xb8) ? 1 : -1];
typedef char collision_character_assert_field[(sizeof(CollisionCharacter) == 0x268 + 0x2c) ? 1 : -1];
typedef char cc_check_own[(offsetof(CollisionCharacter, field_0x260) == 0x260) ? 1 : -1];

// The rest.
typedef char graphics_test_assert_sizeof[(sizeof(GraphicsTest) == 0x34) ? 1 : -1];
typedef char renderer_assert_offset[(sizeof(SoultreeQuadTreeRenderer) >= 0x45) ? 1 : -1];
typedef char wrecker_assert_sizeof[(sizeof(Wrecker) == 0x53c) ? 1 : -1];
