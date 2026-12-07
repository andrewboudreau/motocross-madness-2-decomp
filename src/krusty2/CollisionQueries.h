// CollisionQueries.h
//
// The quick overlap tests the collision query makes on bounding spheres before
// it tests the shapes.
#ifndef COLLISION_QUERIES_H
#define COLLISION_QUERIES_H

#include "Math3D.h"

// A collision object's bounding sphere, where CollisionObject keeps its bounds.
struct CollisionBoundingSphere {
    char field_0x00[0x40];
    Vec3 center;
    float radius;
};

// Does the circle in the XZ plane of radius (r + sphere.radius) around
// sphere.center contain point p? Per-axis |d| > R early-outs, then
// d.x^2 + d.z^2 <= R^2.
int SphereContainsPointXZ(const CollisionBoundingSphere* sphere, const Vec3* p, float r);

// Do two bounding spheres overlap? With R = ra + rb: per-axis |d| > R
// early-outs, then |d|^2 <= R^2.
int BoundingSpheresOverlap(const CollisionBoundingSphere* a, const CollisionBoundingSphere* b);

#endif
