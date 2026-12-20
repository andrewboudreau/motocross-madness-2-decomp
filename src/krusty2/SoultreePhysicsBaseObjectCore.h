// SoultreePhysicsBaseObjectCore.h
//
// The rigid body every moving object's physics is built on. It integrates the
// forces in fixed sub-steps, keeps the body's ground contact points and its
// collision object, bounces it off what it hits, puts it to sleep when it comes
// to rest and runs the effects attached to it.
#ifndef SOULTREE_PHYSICS_BASE_OBJECT_CORE_H
#define SOULTREE_PHYSICS_BASE_OBJECT_CORE_H

#include "Vec3.h"
#include "Matrix4.h"

class SoultreeObject;

class SoultreeContact;    // elements of the collisionPoints array
class CollisionObject;    // CollisionObject.h
struct SoultreeLight; // the light a body's shadow is probed toward (SoulTreePhysics.cpp)
class Terrain;            // Terrain.h
class Scene;  // SceneManager.h
class SoultreeAttachTarget;
class SoultreeAttachment; // entries of the attachments array

#include "GameObject.h"   // BaseObject, GameObject

class SoultreePhysicsBaseObject : public virtual GameObject {
public:
    explicit SoultreePhysicsBaseObject(int flags);
    virtual ~SoultreePhysicsBaseObject();
    virtual int Tick(float dt);
    virtual void UpdateMass(float extraWeight);
    virtual void ResetDynamicState(float extraWeight);
    // Sets the body up: its node and start placement, the terrain and track it
    // moves on, its weight, its contact and attachment capacities, the step
    // timing, drag, restitution and inertia shape, and optionally a centre node
    // and a collision object.
    virtual GameObject* InitializePhysics(RenderTarget* renderContext, int createCenterNode,
                                            Vec3 startPosition, Vec3 startForward, Vec3 startUp,
                                            void* terrainProbe, void* linkedObject, float weight,
                                            int contactCapacity, int attachmentSlots,
                                            Scene* trackObject, float fixedStep,
                                            int maxSteps, float drag, float elasticity,
                                            float radius, int shapeMode, int restThreshold,
                                            unsigned char probeMask, int createCollision);
    // A contact with something that does not move.
    virtual void ApplyStaticContactImpulse(const Vec3* normal, const Vec3* relVel,
                                     const Vec3* arm, const Vec3* angScale,
                                     int eventKind, int scaleBits, float* impulseOut);
    // A contact between this body and another.
    virtual void ApplyBodyContactImpulse(const Vec3* normal, Vec3* velA, const Vec3* worldAngVelA,
                                     const Vec3* armA, int eventKind, float invMassB, int nodeB,
                                     const Vec3* velB, const Vec3* worldAngVelB,
                                     const Vec3* armB, Vec3* invInertiaB, Vec3* angVelB,
                                     int velBOrNull, float* impulseOut, float scale);
    // Whether the contact points are refreshed: at the start of the frame
    // (value 1) or in a sub-step (value 0).
    virtual int ShouldRefreshContacts(int value);
    virtual void ApplyDrag(Vec3* force, float* speedBudget);
    virtual void DistributeContactForce(const Vec3* force);
    virtual void UpdateLocalCenterOfMass();
    virtual void ComputeFrameSteps(float dt, int* steps);
    virtual int IsAtBaseWeight();
    // Finds where to put the body back on the ground; ResetToPlacement takes
    // the results.
    virtual int FindPlacement(int respawn, Vec3* outPosition, Vec3* outForward, Vec3* outUp,
                                     int* outKeepPlacement);
    virtual int ClassifyOutOfBounds(int value);
    virtual void AccumulateContactForces(Vec3* force, Vec3* localTorque, float torqueScale);
    virtual void IntegrateMotion(Vec3* force, const Vec3* localTorque,
                                      const Vec3* worldTorque);
    virtual void ApplyWorldTorque(const Vec3* worldTorque, Vec3* angularAccel);
    virtual Vec3 LocalTorqueToAngularAcceleration(const Vec3* localTorque);
    virtual Vec3 AverageAttachmentPosition();
    virtual void UpdateContactEffect(SoultreeAttachment* attachment);
    virtual void UpdateSlideEffect(SoultreeAttachment* attachment);
    virtual void UpdateScrapeEffect(SoultreeAttachment* attachment);
    virtual void UpdateAttachmentEffects();
    virtual int ShouldUpdateShadowLight();
    virtual int ShouldEmitMovingEffects();
    virtual int ShouldRestartSteamEffect() { return 0; }
    virtual int ShouldBurstSteamEffect() { return 0; }
    virtual void OnPhysicsStep();
    virtual void StartWreck();
    virtual int ResolveSubstepCollisions(int steps);
    virtual void SaveBodyOrientation(int lastStep);
    virtual void ClearContactEffectFlags();
    virtual void UpdateContactStates();
    virtual float EffectiveLoadWeight();
    virtual int ResetToPlacement(const Vec3* newPosition, const Vec3* newForward,
                                     const Vec3* newUp, const Vec3* settleUp, int keepPlacement,
                                     float extraWeight);  // settleUp and keepPlacement are for Vehicle's override
    // Copy bodyForward and bodyUp from the node's axes, and back.
    virtual void LoadBodyAxes();
    virtual void StoreBodyAxes(int orthogonalize, int keepZ);
    virtual void ResetBodyOrientation();
    virtual SoultreeAttachment* AddAttachment(int type, void* target, SoultreeAttachTarget* anchor,
                                                     const Vec3* v);
    // The body's response to a hit its collision object reports.
    virtual void ApplyCollisionEvent(int notify, int eventKind, void* event);
    // Moves the body to respawnPosition when a respawn is pending.
    virtual int ApplyPendingRespawn(float dt);

    // Hooks the collision object's hit callbacks up to this body.
    void InstallCollisionCallbacks();
    // The frame's sub-steps, and the check in each whether the body has come to
    // rest.
    void RunSteps(int steps, int respawn, int refreshed);
    void UpdateRestState();

    SoultreeObject* sceneNode;           // the node that places the body in the scene
    Vec3 position;  // the node's position
    Vec3 centerOfMass;            // in the world; the contact arms start here
    float invMass;                   // 1 / bodyMass
    float inverseLoadMass;                   // 32.2 / loadWeight, set by Bike
    // The body's orientation as angles, with the sines and cosines of roll and
    // pitch, and the same saved at the end of the last step.
    float bodyRoll;
    float bodyPitch;
    float bodyYaw;
    float bodySinRoll;
    float bodyCosRoll;
    float bodySinPitch;
    float bodyCosPitch;
    float savedRoll;
    float savedPitch;
    float savedYaw;
    float savedSinRoll;
    float savedCosRoll;
    float savedSinPitch;
    float savedCosPitch;
    Vec3 velocity;
    Vec3 acceleration;
    Vec3 prevVelocity;  // the velocity at the end of the last sub-step
    Vec3 bodyForward;  // the node's z axis in the world
    Vec3 bodyUp;  // and its y axis
    Vec3 savedForward;  // the two at the end of the last step
    Vec3 savedUp;
    float prevSpeed;  // linearSpeed at the start of the sub-step
    float linearSpeed;                   // |velocity|
    Vec3 angularAcceleration;
    Vec3 worldAngularVelocity;  // angularVelocity in world axes
    Vec3 angularVelocity;  // in the body's frame
    Vec3 invInertia;  // the inverse inertia in use, per body axis
    Vec3 shapeInvInertia;  // the shape's own, used while the body carries no load
    Vec3 riderInvInertia;  // the rider's box inverse inertia, which Bike stores and nothing reads
    unsigned char airborne;  // no wheel and no body point touches the ground
    char respawnPending;  // move the body to respawnPosition next frame
    char asleep;  // at rest: Tick skips the body until something wakes it
    Vec3 respawnPosition;  // where the body goes back on the track
    Vec3 respawnHeading;  // and which way it faces there
    GameObject* particleManager;        // the particle manager the body's emitters
                                        // attach to
    CollisionObject* collisionObject;  // the body in the collision queries
    SoultreeContact** collisionPoints;      // array of collisionPointCount pointers
    int collisionPointCount;
    int lastCollisionType;  // the owner type of the last thing the body hit
    char wreckPending;  // a crash happened: start the wreck at the next collision pass
    float stepTime;  // the length of this sub-step
    float invStepTime;  // 1 / stepTime
    float frameTime;  // the time to simulate this frame, with what the last one left over
    float dragCoefficient;  // the air drag, which grows with the square of the speed
    float restitution;  // how much the body bounces
    float baseWeight;  // the weight without load
    float totalWeight;  // with the load
    float bodyMass;  // totalWeight / 32.2
    float loadWeight;  // the load's weight
    float collisionRadius;  // the sphere's radius, for the inertia and the contact query
    float field_0x164[9];
    Vec3 weightForce;  // gravity: each sub-step's force starts from it
    Vec3 rotationPivot;  // the node-local point the body turns about
    Vec3 localCenterOfMass;  // centerOfMass in the node's frame
    Vec3 scratchVector;  // a member temporary for unrelated vectors
    Vec3 scratchVector2;  // and a second one
    int collisionShape;  // 1: a sphere of collisionRadius, else a box from the node's extents
    int collisionPointCapacity;  // the size of collisionPoints
    int touchingPointCount;  // how many points touch the ground
    char pointsTouching;  // any point touches the ground
    SoultreeAttachment* attachments;    // the effects attached to the body
    int attachmentCapacity;                    // capacity
    int attachmentCount;                    // count
    float stepRemainder;  // the frame time left over for the next frame
    float fixedStepTime;  // the length of a sub-step
    float lastStepTime;  // stepTime of the last sub-step
    int maxStepsPerFrame;  // at most this many sub-steps a frame
    Scene* track;  // the event's scene: its environment says which ground raises dust
    Terrain* terrain;               // the ground the shadow probe and the placement
                                        // search hit
    float terrainScale;                  // the terrain's grid cell size
    char inShadow;  // the line to shadowLight is blocked: dust and steam are darker
    SoultreeLight* shadowLight;    // the light the body's shadow is probed toward
    int staggerPhase;  // which of six frames this body probes its shadow in
    int staggerCounter;  // counts the frames 0 to 5
    char attachmentResetPending;  // after a reset: stop every attached emitter once
    char justReset;  // the body was just placed: the emitters start new trails
    char settledLastFrame;  // last frame's settled state: the steam restarts as the body settles
    unsigned char groundProbeMask;  // which probe results the placement search accepts
    int restContactThreshold;  // how many touching points put the body to sleep
    float restTimer;                  // how long the body has been nearly still
    SoultreeObject* centerNode;  // a child node at the model's centre that carries the centre of mass
};

#endif
