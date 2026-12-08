// CollisionTransforms.cpp
//
// The out-of-line rigid-transform inverse the collision objects call. MoveBox,
// which grows a box to cover itself moved by a matrix, is BoundingBoxTreeQuery.cpp's.
#include "BoundingBoxTreeQuery.h"
#include "CollisionTransforms.h"

// Inverts a rigid transform in place: transposes the rotation, then computes
// all three translated components before storing them.
void InvertRigidTransform(Matrix4* matrix)
{
    InvertRigid(matrix);
}
