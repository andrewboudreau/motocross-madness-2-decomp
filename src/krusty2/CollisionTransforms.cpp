// CollisionTransforms.cpp
//
// The transforms the collision queries use: growing a box to cover itself moved
// by a matrix, and inverting a rigid transform.
#include "BoundingBoxTreeQuery.h"
#include "CollisionTransforms.h"

// out = v * m, the translation included.
//! codegen: the x and z rows summed z, y, x, the x row's first two products grouped -> COLLISION_TRANSFORMS.md#movebox
inline void TransformPointPtrInline(Vec3* out, const Vec3* v, const Matrix4* m)
{
    out->x = (v->z * m->_31 + v->y * m->_21) + v->x * m->_11 + m->_41;
    out->y = v->x * m->_12 + v->y * m->_22 + v->z * m->_32 + m->_42;
    out->z = v->z * m->_33 + v->y * m->_23 + v->x * m->_13 + m->_43;
}
// Grows the box (center, halfExtents) in place to also contain itself moved by m.
//! codegen: grown set after the last rotation, the point through a local pointer -> COLLISION_TRANSFORMS.md#movebox
void MoveBox(Vec3* center, Vec3* halfExtents, const Matrix4* m)
{
    Vec3 hx(halfExtents->x, 0.0f, 0.0f);
    Vec3 hy(0.0f, halfExtents->y, 0.0f);
    Vec3 hz(0.0f, 0.0f, halfExtents->z);
    Vec3 axes[3];
    RotateVectorInline(&axes[0], hx, m);
    RotateVectorInline(&axes[1], hy, m);
    RotateVectorInline(&axes[2], hz, m);
    Vec3 grown;
    grown.x = halfExtents->x;
    grown.y = halfExtents->y;
    grown.z = halfExtents->z;
    Vec3& ax = axes[0];
    Vec3& ay = axes[1];
    Vec3& az = axes[2];
    Vec3 half;
    half.x = QueryAbs(ax.x) + QueryAbs(ay.x) + QueryAbs(az.x);
    half.y = QueryAbs(ax.y) + QueryAbs(ay.y) + QueryAbs(az.y);
    half.z = QueryAbs(ax.z) + QueryAbs(ay.z) + QueryAbs(az.z);
    Vec3 moved;
    const Vec3* point = center;
    TransformPointPtrInline(&moved, point, m);
    Vec3 d;
    d.x = moved.x - center->x;
    d.y = moved.y - center->y;
    d.z = moved.z - center->z;
    Vec3 mid;
    for (int i = 0; i < 3; i++) {
        float lo = d[i] - half[i];
        float hi = half[i] + d[i];
        if (-grown[i] < lo)
            lo = -grown[i];
        hi = QueryMax(grown[i], hi);
        mid[i] = (hi + lo) * 0.5f;
        grown[i] = (hi - lo) * 0.5f;
    }
    *center += mid;
    *halfExtents = grown;
}

// Inverts a rigid transform in place: transposes the rotation, then computes
// all three translated components before storing them.
void InvertRigidTransform(Matrix4* matrix)
{
    InvertRigid(matrix);
}
