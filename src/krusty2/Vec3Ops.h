// Vec3Ops.h
//
// The free vector operators, shared by Math3D.h and the terrain code, which
// does without Math3D.h and its per-file constant vectors.
#ifndef VEC3_OPS_H
#define VEC3_OPS_H

#include "Vec3.h"

//! codegen: these six build their result with the constructor -> TERRAIN.md#castsegment
inline Vec3 operator-(const Vec3& v) { return Vec3(-v.x, -v.y, -v.z); }
inline Vec3 operator+(const Vec3& a, const Vec3& b) { return Vec3(a.x + b.x, a.y + b.y, a.z + b.z); }
inline Vec3 operator-(const Vec3& a, const Vec3& b) { return Vec3(a.x - b.x, a.y - b.y, a.z - b.z); }
inline Vec3 operator*(const Vec3& v, float s) { return Vec3(s * v.x, s * v.y, s * v.z); }
inline Vec3 operator*(float s, const Vec3& v) { return Vec3(s * v.x, s * v.y, s * v.z); }
// Multiplies by the reciprocal, unlike d3dvec.inl's.
inline Vec3 operator/(const Vec3& v, float s)
{
    float inv = 1.0f / s;
    return Vec3(inv * v.x, inv * v.y, inv * v.z);
}

#endif
