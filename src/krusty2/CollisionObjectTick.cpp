// CollisionObjectTick.cpp
//
// The collision object's Tick, which only passes the frame on to GameObject's.
#include "CollisionObject.h"

int CollisionObject::Tick(float frameTime)
{
    return GameObject::Tick(frameTime);
}
