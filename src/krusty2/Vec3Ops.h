// Vec3Ops.h -- the free Vec3 operators, shared by Math3D.h and the terrain code, which
// does not include Math3D.h (its per-unit constants would add $E initializers that
// Terrain.cpp does not have).
//
// Retail keeps out-of-line COMDAT copies where a caller's inline budget ran out:
// 0x0049f180 (unary -), 0x00421cb0 (+), 0x00421d00 (-), 0x005015b0 (v * s) and
// 0x0043c890 (/ s).  The division multiplies by the reciprocal (0x0043c890: fld 1.0;
// fdiv s; three fmul), which stock d3dvec.inl does not.  Each body calls the constructor
// directly, one inline level below the call site (Terrain::CastSegment's prologue keeps
// it inlined, as retail does).
#ifndef VEC3_OPS_H
#define VEC3_OPS_H

#include "Vec3.h"

inline Vec3 operator-(const Vec3& v) { return Vec3(-v.x, -v.y, -v.z); }
inline Vec3 operator+(const Vec3& a, const Vec3& b) { return Vec3(a.x + b.x, a.y + b.y, a.z + b.z); }
inline Vec3 operator-(const Vec3& a, const Vec3& b) { return Vec3(a.x - b.x, a.y - b.y, a.z - b.z); }
inline Vec3 operator*(const Vec3& v, float s) { return Vec3(s * v.x, s * v.y, s * v.z); }
inline Vec3 operator*(float s, const Vec3& v) { return Vec3(s * v.x, s * v.y, s * v.z); }
inline Vec3 operator/(const Vec3& v, float s)
{
    float inv = 1.0f / s;
    return Vec3(inv * v.x, inv * v.y, inv * v.z);
}

#endif
