// CollisionShapeTests.h
//
// The shape tests' declarations and the vector and matrix helpers they share,
// over the shape payloads of CollisionShapeBodies.h. CollisionObject::shapeType,
// a CollisionShapeType, selects the payload behind CollisionObject::shape.
// A static mesh is only ever the querying side: the hull and model tests have
// no case for one.
#ifndef COLLISION_SHAPE_TESTS_H
#define COLLISION_SHAPE_TESTS_H

#include "CollisionObject.h"
#include "CollisionPoint.h"
#include "Math3D.h"
#include "BoundingBoxTreeQueryFunctions.h"
#include "CollisionShapeBodies.h"

// The box-capsule overlap test (BoundingBoxTree.cpp).
int BoxCapsuleOverlap(const CollisionVec3* boundsCenter, const CollisionVec3* boundsHalf,
                const CollisionVec3* worldEnds, float radius, float radiusSq, const Matrix4* xf);

// v times the transpose of m's rotation (BoundingBoxTree.cpp).
void Vec3TransformNormalTranspose(CollisionVec3* out, CollisionVec3 v, const Matrix4* m);

class CollisionSceneNode;

// The result record of the last box test, which g_CollisionBoxResult points at.
// The mesh tests turn its normal into world space.
struct CollisionBoxResult {
    float fraction;                // hit fraction along the segment (SegmentTouchesObject starts it at 1.0)
    const CollisionVec3* point;    // segment leaf point (SegmentTouchesObject starts it at null)
    CollisionVec3 normal;          // face normal (QueryHit::normal)
};

#include "BoundingBoxTreeQueryState.h"
extern CollisionVec3 g_CollisionScratchPoints[]; // the contact points or normals the last tree query left

// The record the hull tests fill: two input vectors, the accumulated contact
// position and the contact count.
struct CollisionSweepQuery {
    CollisionVec3 contactOffset;  // turned into the other hull's frame as a direction; the constraint model's contact callback passes it as ApplyContactImpulse's offset
    CollisionVec3 contactNormal;  // turned like contactOffset; the contact callback passes it as ApplyContactImpulse's normal
    CollisionVec3 contact;
    int fraction;  // the contact callback passes it as ApplyContactImpulse's t, between the previous and the current velocity
    int contactCount;
};

// Inverse of a rigid transform in the row-vector convention: transpose the 3x3 block and
// t' = -t * R^T.
//! codegen: InvertRigidTransform written inline -> COLLISIONOBJECT.md#inline-copies
inline void CollisionInvertRigid(Matrix4* out, const Matrix4* src)
{
    *out = *src;
    float t;
    t = out->m[0][1]; out->m[0][1] = out->m[1][0]; out->m[1][0] = t;
    t = out->m[0][2]; out->m[0][2] = out->m[2][0]; out->m[2][0] = t;
    t = out->m[1][2]; out->m[1][2] = out->m[2][1]; out->m[2][1] = t;
    CollisionVec3 p;
    p.x = -((out->m[3][2] * out->m[2][0] + out->m[3][1] * out->m[1][0]) + out->m[3][0] * out->m[0][0]);
    p.y = -((out->m[3][2] * out->m[2][1] + out->m[3][1] * out->m[1][1]) + out->m[3][0] * out->m[0][1]);
    p.z = -((out->m[3][2] * out->m[2][2] + out->m[3][1] * out->m[1][2]) + out->m[3][0] * out->m[0][2]);
    out->m[3][0] = p.x;
    out->m[3][1] = p.y;
    out->m[3][2] = p.z;
}

// CollisionInvertRigid for CollisionRelativeFrame and HullVsModel.
//! codegen: p.y summed in CollisionRelativeFrame's order -> COLLISIONOBJECT.md#inline-copies
inline void CollisionInvertRigidRelFrame(Matrix4* out, const Matrix4* src)
{
    *out = *src;
    float t;
    t = out->m[0][1]; out->m[0][1] = out->m[1][0]; out->m[1][0] = t;
    t = out->m[0][2]; out->m[0][2] = out->m[2][0]; out->m[2][0] = t;
    t = out->m[1][2]; out->m[1][2] = out->m[2][1]; out->m[2][1] = t;
    CollisionVec3 p;
    p.x = -((out->m[3][2] * out->m[2][0] + out->m[3][1] * out->m[1][0]) + out->m[3][0] * out->m[0][0]);
    p.y = -((out->m[3][1] * out->m[1][1] + out->m[3][0] * out->m[0][1]) + out->m[3][2] * out->m[2][1]);
    p.z = -((out->m[3][2] * out->m[2][2] + out->m[3][1] * out->m[1][2]) + out->m[3][0] * out->m[0][2]);
    out->m[3][0] = p.x;
    out->m[3][1] = p.y;
    out->m[3][2] = p.z;
}

// The vector and matrix helpers of the shape tests, in the row-vector convention.
// The rotations sum z, y, x.
//   CollisionRotateRows:     M3x3 * v   (dot each ROW with v)
//   CollisionRotateCols:     v * M3x3   (dot each COLUMN with v)
//   CollisionTransformPoint: v * M + translation row
inline CollisionVec3 CollisionRotateRows(const CollisionVec3& v, const Matrix4* m)
{
    CollisionVec3 r;
    r.x = v.z * m->m[0][2] + v.y * m->m[0][1] + v.x * m->m[0][0];
    r.y = v.z * m->m[1][2] + v.y * m->m[1][1] + v.x * m->m[1][0];
    r.z = v.z * m->m[2][2] + v.y * m->m[2][1] + v.x * m->m[2][0];
    return r;
}
inline CollisionVec3 CollisionRotateCols(const CollisionVec3& v, const Matrix4* m)
{
    CollisionVec3 r;
    r.x = v.z * m->m[2][0] + v.y * m->m[1][0] + v.x * m->m[0][0];
    r.y = v.z * m->m[2][1] + v.y * m->m[1][1] + v.x * m->m[0][1];
    r.z = v.z * m->m[2][2] + v.y * m->m[1][2] + v.x * m->m[0][2];
    return r;
}
//! codegen: one sum per component -> COLLISIONOBJECT.md#getworldbounds
inline CollisionVec3 CollisionTransformPoint(const CollisionVec3& v, const Matrix4* m)
{
    CollisionVec3 r;
    r.x = v.x * m->m[0][0] + v.y * m->m[1][0] + v.z * m->m[2][0] + m->m[3][0];
    r.y = v.x * m->m[0][1] + v.y * m->m[1][1] + v.z * m->m[2][1] + m->m[3][1];
    r.z = v.x * m->m[0][2] + v.y * m->m[1][2] + v.z * m->m[2][2] + m->m[3][2];
    return r;
}

// The transform between m1 expressed in frame m2 and m1 expressed in frame m3.
void CollisionRelativeFrame(Matrix4* out, const Matrix4* m1, const Matrix4* m2, const Matrix4* m3);

// The absolute value of v.
//! codegen: a compare and a negation -> COLLISIONOBJECT.md#collisionabs
inline float CollisionAbs(float v) { return v < 0.0f ? -v : v; }

// A running sum of three floats; Accumulate adds a vector to it.
struct CollisionContactSum {
    float x, y, z;
    CollisionContactSum() { x = 0.0f; y = 0.0f; z = 0.0f; }
    void Accumulate(const CollisionVec3* v);
};

// out = to * inverse(from), for rigid transforms.
void CollisionRelativeTransform(Matrix4* out, const Matrix4* from, const Matrix4* to);

void CollisionMatrixMultiply(Matrix4* out, const Matrix4* a, const Matrix4* b);

#endif
