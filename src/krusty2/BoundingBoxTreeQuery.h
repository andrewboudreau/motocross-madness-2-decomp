// BoundingBoxTreeQuery.h
//
// The queries against the collision models' bounding-box trees. The nodes and
// leaves are the ones the builder makes (BoundingBoxTreeBuild.h). This unit
// works on Math3D.h's Vec3 and Matrix4 and has its own vector constants, so it
// cannot include the builder's header, which declares the builder's constants
// extern; it declares the nodes again here.
#ifndef BOUNDING_BOX_TREE_QUERY_H
#define BOUNDING_BOX_TREE_QUERY_H

#include "Math3D.h"

// An interior node. volume >= 0 marks one; a leaf stores -1.0f there.
struct QueryTreeNode {
    float volume;
    Vec3 center;                // box centre
    Vec3 halfExtents;           // box half size
    QueryTreeNode* child[2];
};

// The triangle of a triangle leaf, after its marker: what the triangle
// helpers receive.
struct QueryTriangle {
    unsigned short vertex[3];   // indices into the query's vertex array (s_vertices)
    Vec3 normal;                // face normal
    float planeOffset;
};

// A triangle leaf.
struct QueryTriangleLeaf {
    float marker;               // -1.0f
    QueryTriangle tri;
};

// A point leaf.
struct QueryPointLeaf {
    float marker;               // -1.0f
    Vec3 point;
};

// The segment leaf of a model tree: BoundingBoxTreeBuild.h's box leaf, whose
// two corners the leaf tests use as the two ends of a segment.
struct QuerySegmentLeaf {
    float marker;               // -1.0f
    Vec3 end[2];
};

#include "BoundingBoxTreeQueryState.h"

// ---------------------------------------------------------------------------------------
// Inline helpers as this unit's code expands them.
// ---------------------------------------------------------------------------------------

// Dot product and squared length.
//! codegen: these two grouped so the sum comes out (y + x) + z -> BOUNDINGBOXTREEQUERY.md#helpers
inline float QueryDot(const Vec3& a, const Vec3& b) { return a.z * b.z + (a.x * b.x + (a.y * b.y)); }
inline float QuerySquareMagnitude(const Vec3& v) { return v.z * v.z + (v.x * v.x + v.y * v.y); }

// The absolute value, as a compare and a negation.
//! codegen: not fabs -> BOUNDINGBOXTREEQUERY.md#helpers
inline float QueryAbs(float v) { return v < 0.0f ? -v : v; }
// The min and max the box tests use.
inline float QueryMin(float a, float b) { return a < b ? a : b; }
inline float QueryMax(float a, float b) { return a > b ? a : b; }

// p times the inverse of a rigid m: subtract the translation row, then dot with
// each rotation row. The same arithmetic as the out-of-line InverseTransformPoint.
//! codegen: the point by value, changed in place, so the call site copies it -> BOUNDINGBOXTREEQUERY.md#helpers
inline void InverseTransformPointInline(Vec3* out, Vec3 p, const Matrix4* m)
{
    p.x -= m->_41;
    p.y -= m->_42;
    p.z -= m->_43;
    out->x = p.x * m->_11 + p.y * m->_12 + p.z * m->_13;
    out->y = p.x * m->_21 + p.y * m->_22 + p.z * m->_23;
    out->z = p.x * m->_31 + p.y * m->_32 + p.z * m->_33;
}

// out = v * m without / with the translation row (row-vector convention).
inline void RotateVectorInline(Vec3* out, Vec3 v, const Matrix4* m)
{
    out->x = v.x * m->_11 + v.y * m->_21 + v.z * m->_31;
    out->y = v.x * m->_12 + v.y * m->_22 + v.z * m->_32;
    out->z = v.x * m->_13 + v.y * m->_23 + v.z * m->_33;
}

inline void TransformPointInline(Vec3* out, Vec3 v, const Matrix4* m)
{
    out->x = v.x * m->_11 + v.y * m->_21 + v.z * m->_31 + m->_41;
    out->y = v.x * m->_12 + v.y * m->_22 + v.z * m->_32 + m->_42;
    out->z = v.x * m->_13 + v.y * m->_23 + v.z * m->_33 + m->_43;
}

// In-place inverse of a rigid transform (BoundingBoxTreeBuild.h's InvertRigid, on Matrix4).
inline void InvertRigid(Matrix4* m)
{
    float swap;
    swap = m->_12; m->_12 = m->_21; m->_21 = swap;
    swap = m->_13; m->_13 = m->_31; m->_31 = swap;
    swap = m->_23; m->_23 = m->_32; m->_32 = swap;
    Vec3 t;
    t.x = -(m->_41 * m->_11 + m->_42 * m->_21 + m->_43 * m->_31);
    t.y = -(m->_41 * m->_12 + m->_42 * m->_22 + m->_43 * m->_32);
    t.z = -(m->_41 * m->_13 + m->_42 * m->_23 + m->_43 * m->_33);
    m->_41 = t.x;
    m->_42 = t.y;
    m->_43 = t.z;
}

// ---------------------------------------------------------------------------------------
// Out-of-line call views (see Math3D.h): where the code calls the out-of-line
// copy of a Vec3 helper instead of expanding it, once the inline budget runs
// low. Declared only; the game build links each to its copy.
// ---------------------------------------------------------------------------------------

// Vec3's constructor, out of line.
//! codegen: the constructor called, not expanded -> BOUNDINGBOXTREEQUERY.md#helpers
struct Vec3Call : Vec3 {
    Vec3Call(float x_, float y_, float z_);
};

// Vec3's operator+=, out of line.
#include "VectorAddAssign.h"

// By-value views of the out-of-line operators (same ABI: hidden result pointer first).
Vec3 Vec3Sub(const Vec3& a, const Vec3& b);     // operator-
Vec3 Vec3Add(const Vec3& a, const Vec3& b);     // operator+
Vec3 Vec3Scale(const Vec3& v, float s);         // vector times float
float Vec3Dot(const Vec3& a, const Vec3& b);    // DotProduct
Vec3 Vec3ScaleLeft(float s, const Vec3& v);     // float times vector
float Vec3LengthCall(const Vec3* v);            // length (CollisionLength)
float Vec3Length(const Vec3& v);                // the same length, by reference

// The operators expanded inline while their constructor is called out of line.
//! codegen: these three: the nested constructor is the first expansion a low budget drops -> BOUNDINGBOXTREEQUERY.md#helpers
inline Vec3 SubtractCtorCall(const Vec3& a, const Vec3& b)
{
    return Vec3Call(a.x - b.x, a.y - b.y, a.z - b.z);
}

inline Vec3 AddCtorCall(const Vec3& a, const Vec3& b)
{
    return Vec3Call(a.x + b.x, a.y + b.y, a.z + b.z);
}

inline Vec3 ScaleCtorCall(const Vec3& v, float s)
{
    return Vec3Call(v.x * s, v.y * s, v.z * s);
}

// ---------------------------------------------------------------------------------------
// The unit's functions (cdecl).
// ---------------------------------------------------------------------------------------

int BoxOverlap(const Vec3* aCenter, const Vec3* aHalfExtents, Vec3 bCenter, Vec3 bHalfExtents,
               const Matrix4* bToA);
int SegmentBoxOverlap(const Vec3* center, const Vec3* halfExtents, Vec3 p0, Vec3 p1,
                      const Matrix4* m);
int BoxCapsuleOverlap(const Vec3* center, const Vec3* halfExtents, const Vec3* ends,
                      float radius, float radiusSq, const Matrix4* xf);
int LeafNodeQuery(QueryTreeNode* a, QueryTreeNode* b, int useMotion);
int BoxTriangleQuery(const Vec3* center, const Vec3* halfExtents, const QueryTriangle* tri,
                     const Matrix4* m);
int LeafPairQuery(QuerySegmentLeaf* a, QueryTriangleLeaf* b);
int PointInTriangle(const Vec3* p, const QueryTriangle* tri);
int SegmentTriangleQuery(const QueryTriangle* tri, const Vec3* segment, const Matrix4* m);
int TreeTreeQueryNodes(QueryTreeNode* a, QueryTreeNode* b, int useMotion);
#include "CollisionTransforms.h"
int CapsuleTreeQuery(const Vec3* ends, float radius, float radiusSq, QueryTreeNode* node,
                     const Matrix4* xf, int triangles);
int SegmentTreeQuery(const Vec3* ends, QueryTreeNode* node, const Matrix4* xf);
#include "BoundingBoxTreeQueryFunctions.h"
void Vec3TransformNormalTranspose(Vec3* out, Vec3 v, const Matrix4* m);
void TransformPointPtr(Vec3* out, const Vec3* v, const Matrix4* m);
void InverseTransformPoint(Vec3* out, Vec3 p, const Matrix4* m);
// A distance between the segments p0 + s*d0 and p1 + t*d1 (0 when d0 x d1 is
// zero); CapsuleTreeQuery reports a hit when it exceeds the radius.
float SegmentSegmentDistance(const Vec3* p0, const Vec3* d0, const Vec3* p1, const Vec3* d1);
float PointSegmentDistance(const Vec3* p, const Vec3* a, const Vec3* b);

#endif
