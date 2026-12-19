// VectorCalls.cpp
//
// The out-of-line vector operators and dot product, with the result through
// an explicit output pointer, for the callers that call them rather than
// expand them.
#include "Vec3.h"

// *out = a + b. Each component is computed before it is copied out, so out may
// be a or b.
Vec3* Vec3AddCall(Vec3* out, const Vec3* a, const Vec3* b)
{
    Vec3 value(a->x + b->x, a->y + b->y, a->z + b->z);
    *out = value;
    return out;
}

// *out = a - b.
Vec3* Vec3SubtractCall(Vec3* out, const Vec3* a, const Vec3* b)
{
    Vec3 value(a->x - b->x, a->y - b->y, a->z - b->z);
    *out = value;
    return out;
}

// *out = v * s. Each product is rounded into the local vector before it is
// copied out.
Vec3* Vec3ScaleCall(Vec3* out, const Vec3* v, float s)
{
    Vec3 value(s * v->x, s * v->y, s * v->z);
    *out = value;
    return out;
}

// a . b: the x and y products summed, then z. Math3D.h's inline DotProduct
// sums in another order.
//! codegen: the x and y products bracketed -> VECTORCALLS.md#vectorcallscpp-explicit-output-vector-providers
float Vec3DotCall(const Vec3* a, const Vec3* b)
{
    return a->z * b->z + (a->x * b->x + a->y * b->y);
}
