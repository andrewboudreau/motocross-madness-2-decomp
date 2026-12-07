// CrossProduct.cpp
//
// The out-of-line cross product, for the callers that call it rather than
// expand Math3D.h's.
#include "Math3D.h"

// a x b.
//! codegen: each component in two statements -> PHYSICS_MATH.md#crossproductcall
Vec3 CrossProductCall(const Vec3& a, const Vec3& b)
{
    Vec3 r;
    r.x = a.y * b.z; r.x -= a.z * b.y;
    r.y = a.z * b.x; r.y -= a.x * b.z;
    r.z = a.x * b.y; r.z -= a.y * b.x;
    return r;
}
