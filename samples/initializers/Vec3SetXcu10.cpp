// Readerless kVec3 set .CRT$XCU 10-13 at 0x00404fe0..0x00405120 (globals
// 0x00577858..0x00577894), the second of the two sets between AuralScape.cpp
// and Bike.cpp. See Vec3SetXcu6.cpp.
// Stays a sample for the same reason as Vec3SetXcu6.cpp: position only.
#include "../../src/reconstructed/MatrixUtil.h"

static const Vector3 kVec3Zero = Vector3(0.0f, 0.0f, 0.0f);   // 0x00577868, $E 0x00404fe0
static const Vector3 kVec3XAxis = Vector3(1.0f, 0.0f, 0.0f);  // 0x00577878, $E 0x00405030
static const Vector3 kVec3YAxis = Vector3(0.0f, 1.0f, 0.0f);  // 0x00577888, $E 0x00405080
static const Vector3 kVec3ZAxis = Vector3(0.0f, 0.0f, 1.0f);  // 0x00577858, $E 0x004050d0
