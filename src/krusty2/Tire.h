// Tire.h
//
// The wheel. A Tire is a collision object (its rim meets the world), a moving
// part (the wheel node it turns) and a contact point (the patch the suspension
// and the friction act on), and it carries the shock it hangs from. Where two
// bases have a member of the same name, the code names the base.
#ifndef TIRE_H
#define TIRE_H

#include <stddef.h>
#include "CollisionObject.h"

#include "CollisionPoint.h"

#include "MovingPart.h"

// The two kinds of shock a wheel can hang from (Suspension.h).
class InlineShock;
class RotatingShock;

// The scene node as UpdateSuspensionProbe calls it: LocalToWorldDirection with
// the result pointer spelled out.
//! codegen: the result pointer spelled out -> TIRE.md#tirenode
class TireNode {
public:
    CollisionVec3* LocalToWorldDirection(CollisionVec3* out, const CollisionVec3* in);
};
class Terrain;                                         // Terrain.h

// The vehicle as UpdateDriveShare reads it (Vehicle passes itself): its virtual
// methods and the members read there.
class Tire;
class TireVehicle {
public:
    virtual void UpdateMass();
    virtual void ResetDynamicState();
    virtual void InitializePhysics();
    virtual void ApplyStaticContactImpulse();
    virtual void ApplyBodyContactImpulse();
    virtual void ShouldRefreshContacts();
    virtual void ApplyDrag();
    virtual void DistributeContactForce();
    virtual void UpdateLocalCenterOfMass();
    virtual void ComputeFrameSteps();
    virtual void IsAtBaseWeight();
    virtual void FindPlacement();
    virtual void ClassifyOutOfBounds();
    virtual void AccumulateContactForces();
    virtual void IntegrateMotion();
    virtual void ApplyWorldTorque();
    virtual void LocalTorqueToAngularAcceleration();
    virtual void AverageAttachmentPosition();
    virtual void UpdateContactEffect();
    virtual void UpdateSlideEffect();
    virtual void UpdateScrapeEffect();
    virtual void UpdateAttachmentEffects();
    virtual void ShouldUpdateShadowLight();
    virtual void ShouldEmitMovingEffects();
    virtual void ShouldRestartSteamEffect();
    virtual void ShouldBurstSteamEffect();
    virtual void OnPhysicsStep();
    virtual void StartWreck();
    virtual void ResolveSubstepCollisions();
    virtual void SaveBodyOrientation();
    virtual void ClearContactEffectFlags();
    virtual void UpdateContactStates();
    virtual void EffectiveLoadWeight();
    virtual void ResetToPlacement();
    virtual void LoadBodyAxes();
    virtual void StoreBodyAxes();
    virtual void ResetBodyOrientation();
    virtual void AddAttachment();
    virtual void ApplyCollisionEvent();
    virtual void ApplyPendingRespawn();
    virtual void LoadPhysicsModel();
    virtual void EndMotion();
    virtual void CheckMotionComplete();
    virtual void SnapshotRespawnPose();
    virtual void RemoveFromRace();
    virtual void GetSpawnProtectionDuration();
    virtual void ComputeRotationPivot();
    virtual float GetDriveShareScale(Tire* wheel);   // grip factor for this wheel

    char pad_0x04[0x24 - 0x04];
    float invMass;                         // SoultreePhysicsBaseObject invMass (1 / bodyMass)
    char pad_0x28[0x60 - 0x28];
    float savedCosPitch;                   // SoultreePhysicsBaseObject savedCosPitch
    char pad_0x64[0x70 - 0x64];
    CollisionVec3 acceleration;            // SoultreePhysicsBaseObject acceleration; its length drives the factor
    char pad_0x7c[0xa4 - 0x7c];
    float savedForwardY;                   // y of SoultreePhysicsBaseObject savedForward
    char pad_0xa8[0x444 - 0xa8];
    int crashState;                        // Vehicle crashState
};

class EngineGearbox;  // GearRatios.h; a driven wheel's engine

class Tire : public CollisionObject, public MovingPart, public CollisionPoint {
public:
    // name, root and steer go to MovingPart; sideFriction_ is also CollisionPoint's
    // normalForce, and track its surfaceOwner.
    Tire(const char* name, SoultreeObject* root, float rollFriction_, float sideFriction_, int field_0x298_,
         int steer, float slipThreshold_, float rollFrictionScale_, float sideFrictionScale_,
         float driveStrength_, float driveTorqueScale_, float levelRiseRate_, float levelFallRate_,
         float blendWeight_, int track);
    virtual ~Tire();
    virtual GameObject* SetRenderContext(RenderTarget* context);
    virtual void ComputeFrictionForce();  // overrides CollisionPoint's

    // Non-virtual members (this == complete object).
    void HandleContact(int unused, int tag, CollisionObject* other);
    // Places the wheel on the ground: recomputes the wheel axes (wheelForwardAxis,
    // rollDirection, sideAxis), probes the terrain for the contact point and normal,
    // builds the wheel frame and reports the contact through CollisionPoint's
    // penetration.
    void UpdateSuspensionProbe(Terrain* terrain, const CollisionVec3* position, float pitch,
                               float sinRoll, float yaw, const CollisionVec3* forward,
                               const CollisionVec3* up, TireNode* node);
    // Sets the roll angle from a rolled distance (times 1 / radius) and
    // turns the wheel node to it about x; ApplyRollAngle re-applies the stored angle.
    void SetRollDistance(float distance);
    void ApplyRollAngle();
    // Poses the attached part (inlineShock first, else rotatingShock) from its value.
    void UpdateAttachment();
    // Sets driveShare (and driveShareComplement = 1 - it) from the vehicle's speed
    // while the wheel slips less than slipThreshold; scales driveForce by it.
    void UpdateDriveShare(TireVehicle* vehicle);
    // Pushes along the roll direction with the drive strength, limited by what
    // the body can take this step; the push goes to *force and its
    // moment about the contact (times driveTorqueScale) to *torque.
    void ApplyDrive(float share, float stepTime, int forward, float mass, float* speed,
                    CollisionVec3* torque, CollisionVec3* force);
    // Advances the wheel's roll angle for a step; crashState (what Vehicle passes)
    // is not used.
    void UpdateRoll(float dt, float distanceScale, int locked, int driven, int crashState,
                    float driveScale);
    // Runs the attached shock (inlineShock, else rotatingShock) against the contact
    // while the wheel touches; the solve's load and active flag become the
    // contact's penetration and inContact. Vehicle is the only caller;
    // pointsTouching and offset are not used.
    void UpdateShock(float dt, int pointsTouching, int crashed, const CollisionVec3* offset,
                     const CollisionVec3* velocity, const CollisionVec3* axisB);

    // The normalised a x b into *out, or c when the cross is zero.
    CollisionVec3* NormalizedCross(CollisionVec3* out, const CollisionVec3* a, const CollisionVec3* b,
                               const CollisionVec3* c);
    // Updates the contact patch: recomputes the relative position and lever
    // vectors, the tangent direction and length, and slipSpeed (see Tire.cpp).
    void UpdateContactPatch(const CollisionVec3* center, CollisionVec3 angularVelocity, CollisionVec3 velocity,
                            float speed, float* outSpeed, int* outForward);

    // Tire's own data.
    float invWheelRadius;  // 1 / wheelRadius
    float sideFriction;  // the sideways grip: ComputeFrictionForce's sine term, times sideFrictionScale
    float rollFrictionScale;  // multiplies rollFriction in ComputeFrictionForce's cosine term
    float sideFrictionScale;  // multiplies sideFriction in the sine term
    float driveTorqueScale;  // ApplyDrive adds cross(relativePosition, push) * it to the torque
    float levelRiseRate;  // Vehicle: rampLevel += stepTime * it, clamped
    float levelFallRate;  // Vehicle: rampLevel -= stepTime * it, clamped
    int hasContactObjectVelocity;  // HandleContact: set 1 when a vector was captured, 0 for tag 0x65/other
    CollisionVec3 slipVector;  // UpdateContactPatch: tangent * tangentSpeed + normalLeverCross, normalised into CollisionPoint::frictionDirection
    CollisionVec3 contactObjectVelocity;  // HandleContact: the velocity of the hit object's owner (TireContactOwner)
    CollisionVec3 wheelCenter;  // UpdateSuspensionProbe: world position of the wheel node; probes are offset from it by the radius
    CollisionVec3 wheelForwardAxis;  // UpdateSuspensionProbe: node-rotated kVec3ZAxis, else the caller's savedForward; rollDirection fallback and frame axis passed to TireBuildFrame
    CollisionVec3 normalLeverCross;  // UpdateContactPatch: cross(n*(axis.n), relativePos) with n = contact normal; fallback tangent source when the projected dot <= 0.001; ctor zero vector
    CollisionVec3 bodyPosition;  // UpdateSuspensionProbe: copy of its position argument (the vehicle's position) at the end; ctor zero vector
    CollisionVec3 rollDirection;  // normalise(cross(normal, side)); ComputeFrictionForce and UpdateContactPatch dot it with the tangent
    CollisionVec3 sideAxis;  // cross(up, node axis) normalised; the wheel axle direction used for the probes
    CollisionVec3 driveForce;  // force output of the engine's DriveForce (Vehicle); UpdateDriveShare scales it by driveShare
    CollisionVec3 field_0x254;
    int inContact;  // UpdateSuspensionProbe: penetration >= CollisionPoint::penetrationThreshold ? 1 : 0
    int reportContactOutputs;  // UpdateContactPatch writes *outSpeed and *outForward only when it is nonzero; ctor 0
    int shockEngaged;  // UpdateShock sets it after a shock solve; UpdateSuspensionProbe clears it
    int shockExtending;  // UpdateShock copies the shock's extending flag here
    float rollFriction;  // the rolling grip: ComputeFrictionForce's cosine term
    float wheelRadius;  // ctor: y extent of the node; SetRenderContext builds the 8-point rim polyline with it; probes offset by it
    float rollAngle;  // SetRollDistance: distance * invWheelRadius; the wheel node's x rotation
    float slipSpeed;                      // written by UpdateContactPatch
    float driveMagnitude;  // magnitude output of the engine's DriveForce; UpdateDriveShare: driveMagnitude * invMass - |acceleration|
    float surfaceScaleB;                      // 1.0f default or a surface table entry
    float tangentSin;  // ComputeFrictionForce: sqrt(1 - cos^2)
    float tangentCos;  // ComputeFrictionForce: |tangent . rollDirection| clamped to 1
    float driveDistance;  // UpdateRoll: driveShareComplement * driveMagnitude * dt * driveScale
    float restLoadWeight;  // the constructor's blendWeight_ (also CollisionPoint::blendWeight)
    int field_0x298;
    float rampLevel;  // UpdateRoll unwinds the roll angle by (1 - rampLevel) while set
    float driveStrength;  // ApplyDrive scales the push by it
    float leanCos;  // 1.0 default; Bike stores its leanCos, InlineShock::Retract divides by it
    EngineGearbox* engine;  // Vehicle calls EngineGearbox::DriveForce on it, Bike's loader stores engineState; UpdateRoll scales the roll angle by its throttle in (0, 1)
    RotatingShock* rotatingShock;           // the hinged shock; the destructor deletes it when inlineShock is null
    InlineShock* inlineShock;               // the sliding shock; the destructor deletes it first
    float slipThreshold;  // UpdateDriveShare compares slipSpeed with it
    float driveShare;  // UpdateDriveShare: drive share (1.0 otherwise)
    float driveShareComplement;  // UpdateDriveShare: 1 - driveShare; UpdateRoll scales driveDistance by it
};

typedef char tire_assert_first_field[(offsetof(Tire, invWheelRadius) == 0x1c8) ? 1 : -1];
typedef char tire_assert_last_field[(offsetof(Tire, driveShareComplement) == 0x2bc) ? 1 : -1];
typedef char tire_assert_sizeof[(sizeof(Tire) == 0x2c0) ? 1 : -1];
typedef char tire_assert_collision_point[(sizeof(CollisionPoint) == 0xc4) ? 1 : -1];

#endif
