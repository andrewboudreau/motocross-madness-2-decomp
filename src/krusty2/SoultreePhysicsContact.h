// SoultreePhysicsContact.h
//
// The objects a physics body's contact and attachment arrays point to, with
// what the physics step uses of them.
#ifndef SOULTREE_PHYSICS_CONTACT_H
#define SOULTREE_PHYSICS_CONTACT_H

#include "SoultreePhysicsTypes.h"
#include "CollisionObject.h"

// A point where the body meets the ground: an entry of collisionPoints. The
// entries are CollisionPoints.
//! codegen: kept; CollisionPoint's vectors are CollisionVec3s -> NAMING.md#remaining-views-w6-t4
class SoultreeContact {
public:
    virtual ~SoultreeContact();
    virtual void ComputeFrictionForce();
    void* ownerNode;  // null for a wheel's point, which the body neither updates nor deletes
    char localPosition[0x0c];  // VehAddContact copies kCollisionPointZero here; CollisionPoint's localPosition
    Vec3 worldPosition;
    Vec3 surfacePosition;  // the ground under the point; contact dust starts there
    Vec3 contactNormal;  // the ground's normal there
    Vec3 leverArm;  // from the centre of mass to the point
    Vec3 forceShare;  // the point's share of the body force
    char field_0x50[0x18];
    Vec3 normalForce;  // the ground pushing back against the load
    float normalForceMagnitude;  // its size, which the friction scales with
    Vec3 frictionForce;  // from ComputeFrictionForce
    char field_0x84[0x14];
    float penetration;  // how far the point is below the ground; negative above it
    float penetrationThreshold;  // the depth from which the point touches; VehAddContact stores its threshold here
    float loadShare;  // the fraction of the body force the point carries
    int touching;  // the contact query sets it while the point is on the ground
    int effectSpawned;  // contact dust was placed here this frame
    int slidePosted;  // a slide effect was posted here this frame
    int scrapePosted;  // a scrape effect was posted here this frame
    int contactState;  // 0 none, 1 touching; Bike sets 2 to scale the contact torque once
    char field_0xb8[4];
    char materialId;  // the ground's material: it decides whether the contact raises dust

    void UpdateRelativeMotion(Vec3* center, Vec3* angularVelocity, Vec3* velocity, Vec3* leverArm, float speed);
};

// The dust emitter of a contact attachment, which follows the touching point.
class SoultreeAttachedObject {
public:
    char field_0x00[0x44];
    Vec3 currentPosition;  // where it is
    Vec3 previousPosition;  // where it was last frame
    int pad_0x5c;
    int activeThisFrame;  // placed at a contact this frame
    char field_0x64[0x10];
    int particleFlags;  // given to each new particle
    void SetPosition(Vec3 v, int a);
    void SetColor(int r, int g, int b);
};

// What an attachment follows: one of the body's collision points.
class SoultreeAttachTarget {
public:
    char field_0x00[0x20];
    Vec3 anchorPosition;  // the point on the ground; the shadow probe starts from their mean
};

// An effect attached to the body: an entry of attachments, added by
// AddAttachment. Its type says which emitter it holds.
class SoultreeAttachment {
public:
    int type;
    SoultreeAttachedObject* contactEmitter;  // type 1: dust placed at a touching point whose ground allows it
    void* slideEmitter;   // type 2: handed to UpdateSlideEffect
    void* scrapeEmitter;  // type 3: handed to UpdateScrapeEffect
    SoultreeAttachTarget* anchor;  // the point it follows; none for type 4
    void* pointEmitter;  // type 4: steam fixed to the body at localOffset
    Vec3 localOffset;  // type 4: where, in the body's frame
    char resetTrail;  // after a reset: the next placement starts a new trail
};

#endif
