// BoundingBoxTreeQueryFunctions.h
//
// The box-tree queries the collision code calls, declared without the query
// unit's inline helpers and per-file vector constants (BoundingBoxTreeQuery.h),
// which its callers do not take in.
#ifndef BOUNDING_BOX_TREE_QUERY_FUNCTIONS_H
#define BOUNDING_BOX_TREE_QUERY_FUNCTIONS_H

struct QueryTreeNode;
struct Vec3;
struct Matrix4;
void FreeBoxTree(QueryTreeNode* node); // frees the tree, children first

// The final matrix is optional motion input, not a result buffer. Vertices are
// the mutable vertex array addressed by triangle-leaf indices and retained by
// the query; a nonzero mode selects leaf handling.
int TreeTreeQuery(QueryTreeNode* a, QueryTreeNode* b, const Matrix4* xfA, const Matrix4* xfB,
                  int mode, Vec3* vertices, const Matrix4* motion);
int TreeBoxOverlap(QueryTreeNode* a, QueryTreeNode* b, const Matrix4* xfA,
                   const Matrix4* xfB);
int SphereTreeQuery(const Vec3* center, float radius, float radiusSq, QueryTreeNode* node,
                    const Matrix4* xf, int triangles);
int SphereTreeQueryWithVertices(const Vec3* center, float radius, float radiusSq,
                                QueryTreeNode* node, const Matrix4* xf, int triangles,
                                Vec3* vertices);
int CapsuleTreeQueryWithVertices(const Vec3* ends, float radius, float radiusSq,
                                 QueryTreeNode* node, const Matrix4* xf, int triangles,
                                 Vec3* vertices);

int SweptBoxOverlap(Vec3 aCenter, Vec3 aHalf, const Vec3* bCenter, const Vec3* bHalf,
                    const Matrix4* rel, const Matrix4* xfA);
int BoxSphereOverlap(const Vec3* center, const Vec3* halfExtents, Vec3 sphereCenter,
                     float radius, float radiusSq, const Matrix4* xf);
// The two pointer arguments supply the existing bounds and receive their union
// with the transformed by-value box. They are not uninitialized output storage.
void GrowBoxByTransformedBox(Vec3* outCenter, Vec3* outHalfExtents, Vec3 center,
                             Vec3 halfExtents, const Matrix4* m);
void Vec3TransformNormal(Vec3* out, Vec3 v, const Matrix4* m);
void Vec3TransformPoint(Vec3* out, Vec3 v, const Matrix4* m);

int SegmentTreeQueryWithVertices(const Vec3* ends, QueryTreeNode* node, const Matrix4* xf,
                                 Vec3* vertices);

#endif
