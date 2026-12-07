// D3DIMPositionValue.cpp
//
// Moves a model node: the position setter that takes the position as one
// Vector3, as the lights and the character poses pass it.
#include "D3DIMSoulTree.h"

// Sets the node's local position and marks its world matrix stale.
void SoultreeObject::SetPositionVec3(Vector3 position)
{
    localMatrix._41 = position.x;
    localMatrix._42 = position.y;
    localMatrix._43 = position.z;
    InvalidateWorldMatrix();
}
