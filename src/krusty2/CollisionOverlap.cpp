// CollisionOverlap.cpp
//
// The quick overlap tests on bounding spheres.
#include "CollisionQueries.h"
#include "CollisionObject.h"

int SphereContainsPointXZ(const CollisionObject* object, const Vec3* p, float r)
{
    r += object->boundRadius;
    float dx = object->boundCenter.x - p->x;
    if (dx < 0.0f) dx = -dx;
    if (dx > r) return 0;
    float dz = object->boundCenter.z - p->z;
    if (dz < 0.0f) dz = -dz;
    if (dz > r) return 0;
    if (dx * dx + dz * dz > r * r) return 0;
    return 1;
}

int BoundingSpheresOverlap(const CollisionObject* a, const CollisionObject* b)
{
    float r = a->boundRadius + b->boundRadius;
    float dx = a->boundCenter.x - b->boundCenter.x;
    if (dx < 0.0f) dx = -dx;
    if (dx > r) return 0;
    float dy = a->boundCenter.y - b->boundCenter.y;
    if (dy < 0.0f) dy = -dy;
    if (dy > r) return 0;
    float dz = a->boundCenter.z - b->boundCenter.z;
    if (dz < 0.0f) dz = -dz;
    if (dz > r) return 0;
    if (dx * dx + dy * dy + dz * dz > r * r) return 0;
    return 1;
}
