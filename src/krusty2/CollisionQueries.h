// CollisionQueries.h
//
// The quick overlap tests the collision query makes on bounding spheres before
// it tests the shapes.
#ifndef COLLISION_QUERIES_H
#define COLLISION_QUERIES_H

#include "Math3D.h"

class CollisionObject;  // CollisionObject.h

// Does the circle in the XZ plane of radius (r + boundRadius) around
// the object's boundCenter contain point p? Per-axis |d| > R early-outs, then
// d.x^2 + d.z^2 <= R^2.
int SphereContainsPointXZ(const CollisionObject* object, const Vec3* p, float r);

// Do two objects' bounding spheres overlap? With R = ra + rb: per-axis |d| > R
// early-outs, then |d|^2 <= R^2.
int BoundingSpheresOverlap(const CollisionObject* a, const CollisionObject* b);

#endif
