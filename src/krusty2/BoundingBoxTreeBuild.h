// BoundingBoxTreeBuild.h
//
// The types the bounding-box tree builder shares with the collision code. A
// tree is a binary tree of axis-aligned boxes over triangles, over points or
// over the element boxes of a model; a collision hull keeps a triangle tree and
// a point tree, a static mesh a box tree. Every node starts with a float: an
// interior node keeps the volume of its box there (never negative), a leaf
// -1.0f. The builder reads the render model through the model types below.
#ifndef BOUNDING_BOX_TREE_BUILD_H
#define BOUNDING_BOX_TREE_BUILD_H

#include "DebugAlloc.h"
#include "BoundingBoxTreeFunctions.h"
#include "SoultreeObject.h"

// The builder's vector, three floats, with d3dvec.inl's operators. Math3D.h's
// Vec3 would bring the four vector constants that header gives every file; this
// file defines its own, midway.
//! codegen: the builder's own vector type -> BOUNDINGBOXTREE.md#header
struct TreeVec3 {
    float x, y, z;

    TreeVec3() {}
    TreeVec3(float x_, float y_, float z_) { x = x_; y = y_; z = z_; }
};

inline TreeVec3 operator+(const TreeVec3& a, const TreeVec3& b) { return TreeVec3(a.x + b.x, a.y + b.y, a.z + b.z); }
inline TreeVec3 operator-(const TreeVec3& a, const TreeVec3& b) { return TreeVec3(a.x - b.x, a.y - b.y, a.z - b.z); }
inline TreeVec3 operator*(const TreeVec3& v, float s) { return TreeVec3(s * v.x, s * v.y, s * v.z); }

// A 4x4 matrix, row-major, for row vectors (v' = v * M), with the translation
// in the last row.
struct TreeMatrix4 {
    float _11, _12, _13, _14;
    float _21, _22, _23, _24;
    float _31, _32, _33, _34;
    float _41, _42, _43, _44;
};

// out = v * m without the translation row: a direction, such as a face normal.
inline void RotateVector(TreeVec3* out, TreeVec3 v, const TreeMatrix4* m)
{
    out->x = v.x * m->_11 + v.y * m->_21 + v.z * m->_31;
    out->y = v.x * m->_12 + v.y * m->_22 + v.z * m->_32;
    out->z = v.x * m->_13 + v.y * m->_23 + v.z * m->_33;
}

// out = v * m with the translation row added: a point.
//! codegen: Vec3TransformPoint written out inline -> BOUNDINGBOXTREE.md#helpers
inline void TransformPoint(TreeVec3* out, TreeVec3 v, const TreeMatrix4* m)
{
    out->x = v.x * m->_11 + v.y * m->_21 + v.z * m->_31 + m->_41;
    out->y = v.x * m->_12 + v.y * m->_22 + v.z * m->_32 + m->_42;
    out->z = v.x * m->_13 + v.y * m->_23 + v.z * m->_33 + m->_43;
}

// Inverts a rigid transform in place: transposes the rotation, then rotates the
// translation back and negates it. CollisionTransforms.cpp's InvertRigidTransform
// is the out-of-line copy.
//! codegen: through the pointer, not on the caller's matrix -> BOUNDINGBOXTREE.md#helpers
inline void InvertRigid(TreeMatrix4* m)
{
    float swap;
    swap = m->_12; m->_12 = m->_21; m->_21 = swap;
    swap = m->_13; m->_13 = m->_31; m->_31 = swap;
    swap = m->_23; m->_23 = m->_32; m->_32 = swap;
    TreeVec3 t;
    t.x = -(m->_41 * m->_11 + m->_42 * m->_21 + m->_43 * m->_31);
    t.y = -(m->_41 * m->_12 + m->_42 * m->_22 + m->_43 * m->_32);
    t.z = -(m->_41 * m->_13 + m->_42 * m->_23 + m->_43 * m->_33);
    m->_41 = t.x;
    m->_42 = t.y;
    m->_43 = t.z;
}

// An interior node.
struct BoxTreeNode {
    float volume;               // box volume (output of the bounds helpers); >= 0 = interior
    TreeVec3 center;            // box centre
    TreeVec3 halfExtents;       // box half size
    BoxTreeNode* child[2];
};

// A triangle leaf.
struct BoxTreeTriangleLeaf {
    float marker;               // -1.0f
    unsigned short vertex[3];   // vertex indices (narrowed from the build records' ints)
    TreeVec3 normal;            // face normal, from the build record
    float planeOffset;          // from the build record
};

// A box leaf of a model tree.
struct BoxTreeBoxLeaf {
    float marker;               // -1.0f
    TreeVec3 corner[2];         // the two corners of the element box
};

// A point leaf.
struct BoxTreePointLeaf {
    float marker;               // -1.0f
    TreeVec3 point;
};

// The triangle record the builder sorts.
struct TreeBuildTriangle {
    int vertex[3];              // indices into the vertex array
    TreeVec3 normal;            // copied into the leaf
    TreeVec3 centroid;          // the split tests compare it with the split plane
    int field_0x24;
    float planeOffset;          // TriangleNormal's plane offset; copied into the leaf
};

// The resource stream the readers read the trees from.
class FileStream;

// The unit normal of the triangle (a, b, c) and its plane's offset. The builder
// calls MatrixUtil.h's declaration, for Vector3; Terrain.h declares the same
// function as TerrainTriangleNormal.
void TriangleNormal(const TreeVec3* a, const TreeVec3* b, const TreeVec3* c, TreeVec3* normal,
                    float* planeOffset);

// A vertex of a render mesh, a D3DVERTEX; only the position is read here.
struct TreeModelVertex {
    TreeVec3 position;          // copied into the point list by BuildModelPointTree
    float field_0x0c[5];
};

// The vertex range of a mesh that belongs to one frame.
struct TreeModelPart {
    SoultreeObject* frame;      // compared with the frame argument of the gatherers
    int vertexCount;            // length of the range
    TreeModelVertex* firstVertex;  // start of the range inside the mesh's vertices
    int localVertices;
    int normals;
};

// A triangle of a render mesh: three vertex indices.
struct TreeModelTriangle {
    unsigned short vertex[3];   // indices into the mesh's vertices
};

// A mesh of one level of detail of a render model.
struct TreeModelMesh {
    int partCount;              // entries in parts
    TreeModelPart* parts;
    int vertexCount;            // summed for the point list size; loop bound over vertices
    int triangleCount;          // summed by GatherModelTriangles; loop bound over triangles
    TreeModelVertex* vertices;  // base of the parts' firstVertex ranges
    TreeModelVertex* localVertices;  // node-space positions: GatherModelTriangles reads them
                                     // instead of vertices for one frame's triangles
    int normals;
    TreeModelTriangle* triangles;  // read by GatherModelTriangles
    char pad_0x20[0x38 - 0x20];
};

// One level of detail of a render model: its meshes.
struct TreeModelLod {
    int meshCount;
    TreeModelMesh* meshes;
};

// The render model, a D3DIMSoultreeObject (D3DIMSoulTree.h), as the builder reads
// it: a SoultreeObject scene node with the level-of-detail tables above.
class TreeModelSource : public SoultreeObject {
public:
    int useLighting;            // GatherModelTriangles clears it around
                                // a TransformVertexGroups call with -1 and restores it
    char pad_0x1a8[0x27c - 0x1a8];
    int currentLod;             // index into lods (TransformVertexGroups stores its argument here)
    char pad_0x280[0x28c - 0x280];
    TreeModelLod* lods;         // indexed by currentLod
};

// The zero vector and the three unit axes, defined midway through
// BoundingBoxTreeBuild.cpp; GatherModelTriangles, earlier in the file, uses them.
extern const TreeVec3 kVec3Zero;
extern const TreeVec3 kVec3XAxis;
extern const TreeVec3 kVec3YAxis;
extern const TreeVec3 kVec3ZAxis;

// The triangles of `model`'s current LOD (only those whose three corners lie in
// `frame`'s vertex ranges when `frame` is non-null) as a deduplicated vertex list and three
// indices per triangle.
void GatherModelTriangles(TreeModelSource* model, SoultreeObject* frame, int* triCount,
                          int* vertCount, int** indices, TreeVec3** verts);

// The partition and bounds helpers, the first functions of BoundingBoxTreeBuild.cpp.
int SplitTriangles(const TreeBuildTriangle* tris, TreeBuildTriangle* left,
                   TreeBuildTriangle* right, int count, int* leftCount, int* rightCount,
                   float split, int axis);
int SplitBoxes(const TreeVec3* boxes, const TreeVec3* centers, TreeVec3* leftBoxes,
               TreeVec3* rightBoxes, TreeVec3* leftCenters, TreeVec3* rightCenters, int count,
               int* leftCount, int* rightCount, float split, int axis);
void ComputePointBounds(const TreeVec3* points, int count, TreeVec3* center,
                        TreeVec3* halfExtents, float* volume, const TreeMatrix4* m);
void ComputeTriangleBounds(const TreeBuildTriangle* tris, int count, const TreeVec3* verts,
                           TreeVec3* center, TreeVec3* halfExtents, float* volume,
                           const TreeMatrix4* m);
float TriangleBoundsVolume(const TreeBuildTriangle* tris, const TreeVec3* verts, int count);
float PointBoundsVolume(const TreeVec3* points, int count);

#endif
