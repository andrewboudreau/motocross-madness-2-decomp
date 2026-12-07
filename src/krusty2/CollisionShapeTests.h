// CollisionShapeTests.h
//
// The shape payloads as the shape tests see them, and the vector and matrix
// helpers the tests share. CollisionObject::shapeType selects the payload behind
// CollisionObject::shape:
//     0 = a hull, an oriented box tree    1 = a model, an array of hulls
//     2 = a static mesh                   3 = a capsule      4 = a sphere
// A static mesh is only ever the querying side: the hull and model tests have
// no case for one.
#ifndef COLLISION_SHAPE_TESTS_H
#define COLLISION_SHAPE_TESTS_H

#include "CollisionObject.h"
#include "CollisionPoint.h"
#include "Math3D.h"
#include "BoundingBoxTreeQueryFunctions.h"

// The box of a tree node: its centre and half extents. A hull's triangle tree
// starts with one.
struct CollisionBoxBounds {
    int volume;  // BoxTreeNode volume (a float there)
    CollisionVec3 center;
    CollisionVec3 halfExtents;
    void* child[2];                // the two child nodes
};

// A hull (shape type 0) as the shape tests see it; CollisionHullShape names part
// of the same payload. The tests take worldTransform as the hull's frame, and
// bodyTransform and prevBodyTransform as its motion. swept selects the swept
// tests.
struct CollisionHullBody {
    int swept;                // nonzero: use the swept/matrix-history test
    void* sceneNode;              // scene node; the tests read its world position
    Matrix4 motionTransform;  // SetTransform: CollisionRelativeTransform of the new and previous body matrices; DrawTreeMotion draws with it
    Matrix4 worldTransform;  // SetTransform: localTransform times the body transform; the frame of every hull test
    Matrix4 localTransform;  // the hull in its body's frame
    Matrix4 bodyTransform;  // the matrix SetTransform was given last; the swept tests' current frame
    Matrix4 prevBodyTransform;  // the bodyTransform before it
    Matrix4 relativeFrame;  // HullVsHullSwept's relative frame (CollisionRelativeFrame); DrawPointTree draws with it
    CollisionBoxBounds* triangleTree;  // the triangle tree; its root's box bounds the hull
    void* pointTree;             // the convex geometry TreeTreeQuery tests
    void* vertices;  // the triangle tree's vertices
    int field_0x194;               // not used by the shape tests
};

// A model (shape type 1) as the shape tests see it: an array of hulls with its
// own bounds.
struct CollisionModelBody {
    int elementCount;
    int* elementEnabled;           // one flag per element
    int* elementHighlight;               // one flag per element (DrawModel draws a set
                                   // element green)
    int swept;                     // nonzero selects the swept element test
    int sceneNode;
    CollisionHullBody* elements;   // the hulls
    CollisionVec3 center;          // model bounds center
    CollisionVec3 halfExtents;     // model bounds half extents
    CollisionVec3 prevCenter;      // UpdateModelBounds saves center here before refitting
    CollisionVec3 prevHalfExtents; // UpdateModelBounds saves halfExtents here; the swept
                                   // tests grow it by motionTransform
    Matrix4 prevBodyTransform;     // SetTransform keeps the previous bodyTransform here
    Matrix4 bodyTransform;         // SetTransform stores the new body matrix here
    Matrix4 motionTransform;       // SetTransform: CollisionRelativeTransform of the new
                                   // and previous body matrices, as in a hull
    CollisionVec3 sweptCenter;     // written by the swept tests
    CollisionVec3 sweptHalfExtents;  // second output of GrowBoxByTransformedBox; the box test's half extents
};

// A static mesh (shape type 2) as GetWorldBounds and TestMeshAgainst see it.
struct CollisionMeshBody {
    void* sceneNode;
    CollisionBoxBounds* boxTree;      // the root of the box tree
    Matrix4 bodyTransform;            // mesh -> world; SetTransform stores the matrix here
};

// The box-capsule overlap test (BoundingBoxTreeQuery.cpp).
int BoxCapsuleOverlap(const CollisionVec3* boundsCenter, const CollisionVec3* boundsHalf,
                const CollisionVec3* worldEnds, float radius, float radiusSq, const Matrix4* xf);

// v times the transpose of m's rotation (BoundingBoxTreeQuery.cpp).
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
