// OrientationAxes.cpp
//
// The forward and up axes of an orientation given as angles, the inverse of
// OrientationAnglesFromVectors. SceneManager and KrustyBike declare it
// themselves and ignore the result.
#include <math.h>

#include "MatrixUtil.h"

// Builds the forward (0, 0, 1) and up (0, 1, 0) axes rolled about z (up only:
// forward is the axis), pitched about x and yawed about y. SceneManager passes
// (heading, pitch, 0); KrustyBike passes a racer's (roll, pitch, yaw). Returns
// 0 when either pointer is null.
//! codegen: the pitch step split in two, the last yaw step's products bracketed -> PHYSICS_MATH.md#orientationaxesfromangles
int OrientationAxesFromAngles(Vector3* forward, Vector3* up, float yaw, float pitch, float roll)
{
    if (!up || !forward) {
        return 0;
    }
    float c = (float)cos(roll);
    up->x = 0.0f;
    up->y = 1.0f;
    up->z = 0.0f;
    forward->x = 0.0f;
    forward->y = 0.0f;
    forward->z = 1.0f;
    float s = (float)sin(roll);
    float t = c * up->y - s * up->x;
    up->x = c * up->x + s * up->y;
    up->y = t;

    c = (float)cos(pitch);
    s = (float)sin(pitch);
    t = s * up->z;
    t += c * up->y;
    up->z = c * up->z - s * up->y;
    up->y = t;
    t = s * forward->z;
    t += c * forward->y;
    forward->z = c * forward->z - s * forward->y;
    forward->y = t;

    c = (float)cos(yaw);
    s = (float)sin(yaw);
    t = c * up->z - s * up->x;
    up->x = c * up->x + s * up->z;
    up->z = t;
    t = c * forward->z - (s * forward->x);
    forward->x = (c * forward->x) + (s * forward->z);
    forward->z = t;
    return 1;
}
