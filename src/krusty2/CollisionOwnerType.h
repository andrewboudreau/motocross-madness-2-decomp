// CollisionOwnerType.h
//
// The owner kinds a collision object carries. Kept out of CollisionObject.h:
// bikerace.cpp includes that header, and the enum's declarations would move
// BikeRace::CreateRacers (COLLISIONOBJECT.md#owner-types).
#ifndef COLLISION_OWNER_TYPE_H
#define COLLISION_OWNER_TYPE_H

// CollisionObject::ownerType: the owner's kind, which SetOwner or the owner
// stores and the hit callbacks and contact impulses dispatch on. The values
// are decimal series. No owner is ever given 102 or 1002; the callbacks
// still test for them.
enum CollisionOwnerType {
    kOwnerBike = 100,               // KrustyBike's two collision objects
    kOwnerWrecker = 101,            // Bike's wrecker
    kOwnerUnknown102 = 102,         // handled like kOwnerCourseObject
    kOwnerGround = 103,             // no object: SimulateFrame's merged ground contacts
    kOwnerPhysicsBody = 104,        // QuarryStuntEvent's physics casters
    kOwnerCar = 105,                // QuarryStuntEvent's car body collider
    kOwnerCourseObject = 106,       // BikeRace's arches and boxes
    kOwnerVegetation = 1000,        // a sphere or capsule; the bike does not crash on it
    kOwnerVegetationHull = 1001,    // a mesh or cylinder hull
    kOwnerConstraintModel = 1002,   // ConstraintContactCallback takes the other's body
    kOwnerCharacter = 10001         // CollisionCharacter
};

#endif
