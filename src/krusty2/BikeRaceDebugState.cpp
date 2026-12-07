// BikeRaceDebugState.cpp
//
// What the race's debug views read: the lines and hit flags the AI's
// obstacle and path tests leave for BikeRace's Render3D to draw, and the
// selected row of the race's LOD debug page.
#include "MatrixUtil.h"

// Each line is its two end points.
Vector3 g_ObstacleDebugLeftLine[2];
int g_ObstacleDebugUpperHit;
Vector3 g_ObstacleDebugRightLine[2];
Vector3 g_ObstacleDebugLine[2];
Vector3 g_ObstacleDebugLowerLine[2];
int g_ObstacleDebugHit;
int g_ObstacleDebugLowerHit;
Vector3 g_PathTargetDebugLine[2];
int g_ObstacleDebugRightHit;
Vector3 g_ObstacleDebugUpperLine[2];
int g_ObstacleDebugLeftHit;
int g_LodDebugSelectedRow = 2;
