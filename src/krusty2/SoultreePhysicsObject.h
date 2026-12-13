// SoultreePhysicsObject.h
//
// A physics body that is its own model, which the scene loader places. It is
// a SoultreePhysicsBaseObject and a D3DIMSoultreeObject, so it holds two
// GameObjects: the body's virtual one and the model's own.
#ifndef SOULTREE_PHYSICS_OBJECT_H
#define SOULTREE_PHYSICS_OBJECT_H

#include "Vec3.h"
#include "D3DIMSoultreeCharacter.h"
#include "SoultreePhysicsBaseObjectCore.h"
#include "D3DIMSoulTree.h"

class SoultreePhysicsObject : public SoultreePhysicsBaseObject, public D3DIMSoultreeObject {
public:
    // Builds both parts; the body's scene node is the object's own model.
    explicit SoultreePhysicsObject(int flags);
    virtual ~SoultreePhysicsObject();
    virtual int Tick(float dt);                    // the physics, then the model
    // Loads the model and sets the body up, with the collision shape from the
    // model's ".col" file when there is one. Returns the model's GameObject,
    // which the scene loader adds to its children.
    virtual GameObject* LoadPhysicsModel(RenderTarget* renderContext, const char* modelPath,
                                             const LightManager* lights, const TextureContext* textures,
                                             Vec3 startPosition, Vec3 startForward,
                                             Vec3 startUp, void* terrainProbe,
                                             void* linkedObject, float weight,
                                             int contactCapacity, int attachmentSlots,
                                             Scene* trackObject, float fixedStep,
                                             int maxSteps, float drag, float elasticity,
                                             float radius, int shapeMode, int restThreshold,
                                             unsigned char probeMask, int createCollision);
};

#endif
