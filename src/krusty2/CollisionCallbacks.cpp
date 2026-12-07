// CollisionCallbacks.cpp
//
// The collision object's default hit callback, which does nothing.
#include "CollisionObject.h"

// SetRenderContext installs it as the object's onHitByCallback; the collision
// query calls it with (hitObject, this).
//! order: an identical-code fold, so its place is unknown -> ORIGINAL_UNITS.md#definition-order
void CollisionEmptyCallback(CollisionObject*, CollisionObject*)
{
}
