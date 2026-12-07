// VectorScaleLeft.cpp
//
// The out-of-line scale * vector, for the capsule query of the box tree.
#include "Vec3.h"

// All three products are rounded into the temporary before the result is
// copied out.
Vec3 Vec3ScaleLeft(float scale, const Vec3& vector)
{
    return Vec3(scale * vector.x, scale * vector.y, scale * vector.z);
}
