// CollisionCharacter.h
//
// A character whose model carries a collision object. Every frame it turns the
// movement of the model's scene node into a velocity, and pushes the collision
// shape back out of whatever it touches.
#ifndef COLLISION_CHARACTER_H
#define COLLISION_CHARACTER_H

#include "Vec3.h"
#include "D3DIMSoultreeCharacter.h"
class CollisionObject;   // CollisionObject.h

class CollisionCharacter : public D3DIMSoultreeCharacter {
public:
    CollisionCharacter(int flags);
    virtual ~CollisionCharacter();
    virtual int Tick(float dt);
    virtual int Render3D();

    // Not virtual.
    GameObject* Load(RenderTarget* context, const char* name, const char* colPath, const LightManager* lights,
                     const TextureContext* textures, int useOptions, int unused);

    CollisionObject* collisionObject;   // created by Load
    SoultreeObject* sceneNode;      // the node Tick follows: the model's first child
    Vec3 lastNodePosition;       // its position at the last Tick
    Vec3 nodeVelocity;        // velocity = (position - last position) / dt
    char field_0x230[0x18];         // not used here
    Vec3 contactPoint;      // the position of the last contact
    Vec3 contactNormal;     // its normal
    int field_0x260;
};

typedef char collision_character_assert_field[(sizeof(CollisionCharacter) == 0x268 + 0x2c) ? 1 : -1];

#endif
