// VectorValueArithmetic.cpp
//
// The out-of-line vector + and -, under the names the collision and wrecker
// code call them by.
#include "Vec3.h"
#include "MatrixUtil.h"

Vec3 SegmentAdd(const Vec3& a, const Vec3& b)
{
    return Vec3(a.x + b.x, a.y + b.y, a.z + b.z);
}

Vec3 SegmentSubtract(const Vec3& a, const Vec3& b)
{
    return Vec3(a.x - b.x, a.y - b.y, a.z - b.z);
}

Vector3 WreckerSubtractValue(const Vector3& a, const Vector3& b)
{
    return Vector3(a.x - b.x, a.y - b.y, a.z - b.z);
}
