// Selected collision-tree entry points from BoundingBoxTreeBuild.cpp.
// Types/layouts are documented in BoundingBoxTreeBuild.h. Forward declarations
// keep its TU-specific vector constants out of physics callers.
#ifndef BOUNDING_BOX_TREE_FUNCTIONS_H
#define BOUNDING_BOX_TREE_FUNCTIONS_H

struct BoxTreeNode;
struct TreeMatrix4;
struct TreeVec3;
class TreeModelSource;
class SoultreeObject;

void BuildModelTriangleTree(BoxTreeNode* root, TreeMatrix4* matrix, TreeModelSource* model,
                            TreeVec3** vertices, SoultreeObject* frame, int unused);
void BuildTriangleMeshTree(BoxTreeNode* root, TreeMatrix4* matrix, TreeVec3* vertices,
                           const int* indices, int triangleCount, int vertexCount, int unused);
void BuildModelPointTree(BoxTreeNode* root, TreeMatrix4* matrix, TreeModelSource* model,
                         SoultreeObject* frame);
void BuildModelBoxTree(BoxTreeNode* root, const TreeMatrix4* matrix, TreeVec3* boxes,
                       int count);

#endif
