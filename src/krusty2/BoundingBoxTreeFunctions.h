// BoundingBoxTreeFunctions.h
//
// The collision tree builders of BoundingBoxTreeBuild.cpp, with forward
// declarations only, so the collision objects' code does not take in that
// unit's vector constants. BoundingBoxTreeBuild.h has the types.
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
