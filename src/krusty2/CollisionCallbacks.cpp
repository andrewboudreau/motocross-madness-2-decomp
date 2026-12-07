// CollisionCallbacks.cpp
//
// The collision object's default hit callback, which does nothing.
#include "CollisionObject.h"

// SetRenderContext installs it as the object's onHitByCallback; the collision
// query calls it with (hitObject, this).
void CollisionEmptyCallback(CollisionObject*, CollisionObject*)
{
}
