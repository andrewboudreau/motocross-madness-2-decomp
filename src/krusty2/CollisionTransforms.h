// CollisionTransforms.h
//
// Moving a box by a matrix and inverting a rigid transform, for the
// collision objects and the bounding-box tree queries.
#ifndef COLLISION_TRANSFORMS_H
#define COLLISION_TRANSFORMS_H

struct Vec3;
struct Matrix4;

void MoveBox(Vec3* center, Vec3* halfExtents, const Matrix4* matrix);
void InvertRigidTransform(Matrix4* matrix);

#endif
