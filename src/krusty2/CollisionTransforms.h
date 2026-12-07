#ifndef COLLISION_TRANSFORMS_H
#define COLLISION_TRANSFORMS_H

struct Vec3;
struct Matrix4;

// Complete out-of-line helpers; original names and source unit are provisional.
void MoveBox(Vec3* center, Vec3* halfExtents, const Matrix4* matrix);
void InvertRigidTransform(Matrix4* matrix);

#endif
