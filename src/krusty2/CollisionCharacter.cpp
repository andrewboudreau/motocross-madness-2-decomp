// CollisionCharacter.cpp
//
// Characters with a collision object: loading the model and its collision
// shape, and following the model's movement every frame.
#include <stddef.h>
#include "Math3D.h"
#include "D3DIMSoultreeCharacter.h"
#include "CollisionObject.h"
#include "CollisionOwnerType.h"
#include "CollisionCharacter.h"
#include "SoultreePhysicsCallees.h"
#include "CollisionShapeTests.h"
#include "core/MemTag.h"

#define CC_FILE "D:\\aardvark\\VC\\krusty2\\CollisionCharacter.cpp"


typedef char cc_check_own[(offsetof(CollisionCharacter, field_0x260) == 0x260) ? 1 : -1];

// v / s, as one reciprocal and three multiplies.
static inline Vec3 CharacterDivide(const Vec3& v, float s)
{
    float inv = 1.0f / s;
    return Vec3(inv * v.x, inv * v.y, inv * v.z);
}

CollisionCharacter::CollisionCharacter(int flags) : GameObject(1), D3DIMSoultreeCharacter(flags)
{
    collisionObject = NULL;
}

CollisionCharacter::~CollisionCharacter()
{
}

// Loads the character's model, then creates its collision object (charged to
// the "Collision" memory tag) with the shape from the .col file colPath when
// there is one, else from the model. The character becomes the object's owner.
// Returns the character's GameObject, with context as its render context.
GameObject* CollisionCharacter::Load(RenderTarget* context, const char* name, const char* colPath,
                                     const LightManager* lights, const TextureContext* textures, int useOptions, int unused)
{
    D3DIMSoultreeCharacter::LoadCharacter(context, name, lights, textures, useOptions, unused);
    int prevTag = g_MemTagStack->Push("Collision");
    collisionObject = new(CC_FILE, 27) CollisionObject(1);
    collisionObject->Configure(context, 1, 0, 1);
    collisionObject->ignoreVegetation = 1;
    // the model's first child is the scene node whose position Tick follows
    sceneNode = modelNode->firstChild;
    GameObject::AppendChild((GraphicsTest*)collisionObject, -1);
    if (colPath && *colPath)
        collisionObject->LoadShape(modelNode, colPath);
    else
        collisionObject->SetModelShape(modelNode, 1, 1, 0, 0);
    collisionObject->SnapPlacement();
    collisionObject->SetOwner(this, kOwnerCharacter);
    g_MemTagStack->Pop(prevTag);
    return GameObject::SetRenderContext(context);
}

// Follows the scene node: the velocity is its movement over dt. When the
// collision object touches something, the contact offset, 1.005 times over, is
// taken off the translation of the shape's body transform: of every hull of a
// model shape, else of the one hull.
int CollisionCharacter::Tick(float dt)
{
    if (collisionObject)
        collisionObject->UpdatePlacement();

    Vec3 pos;
    sceneNode->GetPositionIn(NULL, &pos);
    nodeVelocity = CharacterDivide(pos - lastNodePosition, dt);
    lastNodePosition = pos;

    if (collisionObject && collisionObject->QueryCollisions()) {
        const Vec3* rec = (const Vec3*)collisionObject->contactRecord;
        contactPoint = rec[2];
        contactNormal = rec[1];
        if (collisionObject->shapeType == kShapeModel) {
            CollisionModelBody* model = (CollisionModelBody*)collisionObject->shape;
            for (int i = 0; i < model->elementCount; i++) {
                CollisionHullBody* hull = &model->elements[i];
                hull->bodyTransform._41 -= rec->x * 1.005f;
                hull->bodyTransform._42 -= rec->y * 1.005f;
                hull->bodyTransform._43 -= rec->z * 1.005f;
            }
        } else {
            CollisionHullBody* hull = (CollisionHullBody*)collisionObject->shape;
            hull->bodyTransform._41 -= rec->x * 1.005f;
            hull->bodyTransform._42 -= rec->y * 1.005f;
            hull->bodyTransform._43 -= rec->z * 1.005f;
        }
    }
    return GameObject::Tick(dt);
}

int CollisionCharacter::Render3D()
{
    return GameObject::Render3D();
}
