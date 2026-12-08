// BikeRaceDebugState.cpp
//
// The lines the AI's obstacle and path tests leave for BikeRace's Render3D
// to draw. BikeAI.cpp defines the hit flags that go with them, bikerace.cpp
// the selected row of the race's LOD debug page.
#include "MatrixUtil.h"

// Each line is its two end points.
Vector3 g_ObstacleDebugLeftLine[2];
Vector3 g_ObstacleDebugRightLine[2];
Vector3 g_ObstacleDebugLine[2];
Vector3 g_ObstacleDebugLowerLine[2];
Vector3 g_PathTargetDebugLine[2];
Vector3 g_ObstacleDebugUpperLine[2];
