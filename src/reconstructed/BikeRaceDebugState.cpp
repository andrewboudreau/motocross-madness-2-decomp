#include "MatrixUtil.h"

// Writable debug geometry consumed by BikeRace's slot 14 (0x00423410).
// Retail AI stores six float words per line; these are two-element arrays,
// although VC6 decorates their external symbols with pointer-like spelling.
// Original translation-unit ownership is not established.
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

// Vector3's ordinary empty default constructor leaves zero-initialized static
// storage intact. VC6 emits no-op startup initializers for these arrays; their
// compiler-local identities are not attributed to original retail functions.
