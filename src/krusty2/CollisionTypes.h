// CollisionTypes.h
//
// The vector and matrix types of the collision code. CollisionVec3 is a type of
// its own rather than Vec3: the collision code calls its constructor out of
// line, and its operators build their result member by member.
#ifndef COLLISION_TYPES_H
#define COLLISION_TYPES_H

#include "core/DebugAlloc.h"
#include "FastMath.h"

//! codegen: kept; its member-wise operators and out-of-line constructor -> NAMING.md#collisionvec3-fold-measured-not-applied-2026-11-30
struct CollisionVec3 {
    float x, y, z;
    CollisionVec3() {}
    // Not inline: CollisionVectorConstructor.cpp defines it.
    CollisionVec3(float x_, float y_, float z_);
};

inline CollisionVec3 operator-(const CollisionVec3& a, const CollisionVec3& b)
{
    CollisionVec3 r;
    r.x = a.x - b.x;
    r.y = a.y - b.y;
    r.z = a.z - b.z;
    return r;
}

inline CollisionVec3 operator+(const CollisionVec3& a, const CollisionVec3& b)
{
    CollisionVec3 r;
    r.x = a.x + b.x;
    r.y = a.y + b.y;
    r.z = a.z + b.z;
    return r;
}

inline float CollisionDot(const CollisionVec3& a, const CollisionVec3& b)
{
    return a.x * b.x + a.y * b.y + a.z * b.z;
}

// Math3D.h's CrossProduct, component for component.
inline CollisionVec3 CollisionCross(const CollisionVec3& a, const CollisionVec3& b)
{
    CollisionVec3 r;
    r.x = a.y * b.z - a.z * b.y;
    r.y = a.z * b.x - a.x * b.z;
    r.z = a.x * b.y - a.y * b.x;
    return r;
}

inline CollisionVec3 operator*(const CollisionVec3& v, float s)
{
    CollisionVec3 r;
    r.x = v.x * s;
    r.y = v.y * s;
    r.z = v.z * s;
    return r;
}

// CollisionPoint.cpp's zero vector and y axis, which the CollisionPoint
// constructor copies as CollisionVec3s.
struct CollisionPointConstVec3;
extern const CollisionPointConstVec3 kCollisionPointZero;
extern const CollisionPointConstVec3 kCollisionPointYAxis;

// CollisionObject.cpp's zero vector; nothing uses this declaration.
extern CollisionVec3 g_CollisionVec3_5797b0;

// The debug operator new/delete (size or ptr, __FILE__, __LINE__) are in DebugAlloc.h.

// A 4x4 float matrix. Not Matrix4: with Matrix4's empty constructor the
// local frame in Tire::UpdateSuspensionProbe costs it 8 bytes.
//! codegen: kept; Matrix4's constructor moves Tire::UpdateSuspensionProbe -> NAMING.md#matrix-folds
struct CollisionMatrix4 {
    float m[16];
};

#endif
