// SoultreePositionValue.cpp
//
// Setting a scene node's position from a vector passed by value, as the
// character pose and the light emitters do.
#include "Math3D.h"
#include "SoultreeObject.h"

// Copies the position into the local matrix, then marks the node's world
// matrix and the hierarchy's caches out of date.
void SoultreeObject::SetPositionVec3(Vec3 position)
{
    localMatrix._41 = position.x;
    localMatrix._42 = position.y;
    localMatrix._43 = position.z;
    InvalidateWorldMatrix();
}
