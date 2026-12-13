// SoultreePhysicsCharacterCore.h
//
// A physics body that is also an animated character: what the bikes are built on.
#ifndef SOULTREE_PHYSICS_CHARACTER_CORE_H
#define SOULTREE_PHYSICS_CHARACTER_CORE_H

#include "SoultreePhysicsBaseObjectCore.h"

#include "D3DIMSoultreeCharacter.h"

class SoultreePhysicsCharacter : public SoultreePhysicsBaseObject, public D3DIMSoultreeCharacter {
public:
    explicit SoultreePhysicsCharacter(int flags);
    virtual ~SoultreePhysicsCharacter();
    virtual int Tick(float dt);
    virtual void ResetDynamicState(float extraWeight);
    virtual void UpdateLocalCenterOfMass();
    virtual int ResetToPlacement(const Vec3* newPosition, const Vec3* newForward,
                                     const Vec3* newUp, const Vec3* settleUp, int keepPlacement,
                                     float extraWeight);
    // Loads the character and its ".col" collision shape and sets up the body.
    // The arguments after the model's are InitializePhysics's, less the
    // collision radius and shape mode.
    virtual GameObject* LoadPhysicsModel(RenderTarget* renderContext, int createCenterNode,
                                             const char* modelPath,
                                             const LightManager* lights, const TextureContext* textures,
                                             Vec3 startPosition, Vec3 startForward,
                                             Vec3 startUp, void* terrainProbe,
                                             void* linkedObject, float weight,
                                             int contactCapacity, int attachmentSlots,
                                             Scene* trackObject, float fixedStep,
                                             int maxSteps, float drag, float elasticity,
                                             int restThreshold, unsigned char probeMask,
                                             int createCollision);
    // Stops the current motion and puts the character back in its rest pose:
    // on a crash and before a new motion.
    virtual void EndMotion();
    // Nonzero when the current motion has finished; Tick then marks it completed.
    virtual int CheckMotionComplete();

    SoultreeObject* poseNode;  // the node that carries the body's orientation
    char motionActive;     // a motion (a trick or the head turn) is playing
    char motionCompleted;  // the motion has just finished
    char motionJustStarted;  // a motion has just started: restart both characters' clips
    char motionIndex;      // the trick, plus 16 when chained; -1 for the head turn
};

#endif
