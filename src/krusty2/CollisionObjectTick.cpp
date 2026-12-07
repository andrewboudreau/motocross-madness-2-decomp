// CollisionObjectTick.cpp
//
// The collision object's Tick, which only passes the frame on to GameObject's.
#include "CollisionObject.h"

//! order: an identical-code fold, so its place is unknown -> ORIGINAL_UNITS.md#definition-order
int CollisionObject::Tick(float frameTime)
{
    return GameObject::Tick(frameTime);
}
