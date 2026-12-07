// BoundingBoxTreeQueryState.h
//
// The state the box-tree queries share with the collision code: the record a
// hit is written to, and the number of contact points the last query found.
#ifndef BOUNDING_BOX_TREE_QUERY_STATE_H
#define BOUNDING_BOX_TREE_QUERY_STATE_H

#include "Vec3.h"

// The hit record the leaf tests update through g_CollisionBoxResult (a mesh's
// contact record, which CollisionObject allocates): the hit fraction along the
// segment, the segment leaf's first point, the face normal.
struct QueryHit {
    float fraction;
    const Vec3* point;
    Vec3 normal;
};

// Defined in BoundingBoxTreeQuery.cpp.
extern int g_CollisionScratchCount;
extern QueryHit* g_CollisionBoxResult;    // the record the next hit goes to

#endif
