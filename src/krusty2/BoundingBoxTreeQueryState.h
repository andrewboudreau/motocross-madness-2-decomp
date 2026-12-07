#ifndef BOUNDING_BOX_TREE_QUERY_STATE_H
#define BOUNDING_BOX_TREE_QUERY_STATE_H

#include "Vec3.h"

// Hit record the leaf tests update through 0x00579058 (the 0x14-byte mesh record
// CollisionObject allocates): the hit fraction along the segment, the segment leaf's first
// point, the face normal.
struct QueryHit {
    float fraction;
    const Vec3* point;
    Vec3 normal;
};

// Shared query state; the existing definitions remain in BoundingBoxTreeQuery.cpp.
extern int g_CollisionScratchCount;
extern QueryHit* g_CollisionBoxResult;    // 0x00579058, mutable hit-record pointer

#endif
