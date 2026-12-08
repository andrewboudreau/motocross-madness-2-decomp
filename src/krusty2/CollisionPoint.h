// CollisionPoint.h
//
// The contact points of the physics bodies. A point sits on a node of its
// body's model; each step finds it in the world, drops it onto the ground,
// measures how deep it is and works out the friction the ground gives it.
#ifndef COLLISION_POINT_H
#define COLLISION_POINT_H

#include "CollisionTypes.h"

// What a contact point sits on (CollisionPoint::ownerNode): a node of the
// body's model, of which the points use only LocalToWorldPoint.
class CollisionContactOwner {
public:
    // The point p in world space, written to *tmp; returns tmp.
    CollisionVec3* LocalToWorldPoint(CollisionVec3* tmp, const CollisionVec3* p);
};

class CollisionPoint {
public:
    CollisionPoint(float force, int owner);
    virtual ~CollisionPoint() {}
    // The friction the ground gives the point (frictionForce). Tire overrides
    // it with its own coefficients.
    virtual void ComputeFrictionForce();

    // Recomputes relativePosition and how the point slips (frictionDirection,
    // tangentSpeed, spinSpeed) from the ground normal. UpdateContactStates
    // passes the body's centerOfMass, worldAngularVelocity, velocity, the
    // point's leverArm and linearSpeed.
    void UpdateRelativeMotion(const CollisionVec3* center, const CollisionVec3* angularVelocity,
                              const CollisionVec3* velocity, const CollisionVec3* leverArm, float speed);

    CollisionContactOwner* ownerNode;       // the model node the point sits on; may be null
    CollisionVec3 localPosition;  // the point on its owner, from AddCollisionPoint
    CollisionVec3 worldPosition;  // the point in the world
    CollisionVec3 surfacePosition;  // the ground under the point
    CollisionVec3 surfaceNormal;  // the ground's normal there
    CollisionVec3 relativePosition;  // from the body's centre of mass to the point
    CollisionVec3 appliedShare;  // the point's share of the body force (Bike's DistributeContactForce)
    CollisionVec3 frictionDirection;                // the direction the point slips in
    CollisionVec3 rotationalVelocity;  // angularVelocity x relativePosition, which Tire hands to its shock
    CollisionVec3 normalLoadVector;  // the ground pushing back against the load
    float frictionCoefficient;  // the size of that push; the friction scales with it
    CollisionVec3 frictionForce;  // the friction on the point; zero when it neither slides nor turns
    float frictionMagnitude;  // the size of the friction
    float normalForce;  // the friction coefficient: the scene's FrictionCoefficient parameter, 0.6 by default
    float surfaceGrip;  // the grip of the ground under the point: the track's grip for surfaceType, else 1
    float tangentSpeed;  // how fast the point slides along the ground
    float spinSpeed;  // how fast it moves as the body turns about the ground normal
    float penetration;  // how far the point is below the ground; negative above it
    float penetrationThreshold;  // the depth from which the point touches
    float blendWeight;  // the fraction of the body force the point carries; 0.5 unless the wheel sets its own
    int inContact;  // 1 while the point touches the ground
    int impactPosted;  // the contact effect was placed here this frame
    int slidePosted;  // a slide effect was posted here this frame
    int scrapePosted;  // a scrape effect was posted here this frame
    int contactState;  // 0 none, 1 touching; Bike sets 2 to scale the contact torque once
    float field_0xb8;
    char surfaceType;  // the ground's surface type, from the ground query's flags; picks the grip
    int surfaceOwner;  // the track scene whose environment gives the grip; 0 for none
};

// Vector helpers of the collision code (ConstraintMethodCollisionModel.cpp and CollisionPoint.cpp).
CollisionVec3* CollisionRejectFrom(CollisionVec3* out, const CollisionVec3* a, const CollisionVec3* b);
float CollisionLength(const CollisionVec3* v);
CollisionVec3* CollisionDivide(CollisionVec3* out, const CollisionVec3* v, float len);
float Vec3DotCall(const CollisionVec3* a, const CollisionVec3* b);                 // a . b
CollisionVec3* Vec3Normalize(CollisionVec3* out, const CollisionVec3* src);          // out = src / |src|

// Allocates a CollisionPoint into points[*count] if *count < capacity.
CollisionPoint* AddCollisionPoint(int capacity, CollisionPoint** points, const CollisionVec3* position,
                                  CollisionContactOwner* owner, float threshold, int* count, float normalForce,
                                  int surfaceOwner);

// Remove the first matching pointer and clear the vacated slot.
void RemoveCollisionPoint(CollisionPoint** points, CollisionPoint* point, int* count);

// Refresh world positions for points with an owner and active contact.
void UpdateCollisionPointWorldPositions(int count, CollisionPoint** points);

#endif
