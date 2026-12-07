// ObjectPlacement.h
//
// The placement search ObjectPlacement.cpp defines, for the physics bodies'
// FindPlacement.  Kept free of other area headers so soultree_base and
// krustybike can include it without a cycle.
#ifndef OBJECT_PLACEMENT_H
#define OBJECT_PLACEMENT_H

#include "Math3D.h"

class CollisionObject;
class Terrain;

// groundMask is a byte; referenceDir and targetPoint may be null.  ObjectPlacement.cpp
// describes the parameters.
int FindObjectPlacement(CollisionObject* body, Terrain* terrain, Vec3* position,
                        float terrainScale, int useAreaTest, int limit1, int limit2,
                        int allowObjectTest, float radiusStep, unsigned char groundMask,
                        const Vec3* referenceDir, const Vec3* targetPoint, int refinePair,
                        Vec3* outPosition, Vec3* outForward, Vec3* outUp, int* outKeepPlacement);

#endif
