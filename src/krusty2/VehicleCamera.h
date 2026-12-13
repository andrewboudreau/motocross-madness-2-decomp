// VehicleCamera.h
//
// The follow camera for a vehicle. The race can point it at a scene
// character, a procedural car or a shadow caster instead.
#ifndef VEHICLE_CAMERA_H
#define VEHICLE_CAMERA_H

#include "FollowCamera.h"
#include "VehicleCore.h"

class SoultreeObject;

// A scene character the camera can follow instead: GetTargetVelocity tracks
// its node velocity and TargetPoint its model's position.
class CollisionCharacter;

// Or a scene procedural car: its path velocity, and its model's position and
// axes.
class CarProcedural;

class VehicleCamera : public FollowCamera {
public:
    explicit VehicleCamera(int flags);
    virtual ~VehicleCamera();

    // FollowCamera's setup; returns this, or 0 when it failed.
    VehicleCamera* SetupVehicleCamera(RenderTarget* context, float fieldOfViewEaseRate, float distanceEaseRate, float initialLookAhead,
                                         float initialFollowHeight, float initialYawOffset, int capacity, int count,
                                         const int* list);

    // The vehicle's takeoff velocity and position when following a vehicle;
    // otherwise GetTargetVelocity and TargetPoint, kept from their first use.
    Vector3 CachedTargetHeading();
    Vector3 CachedTargetPoint();
    // The position of the followed part or target.
    Vector3 TargetPoint();

    virtual Vector3 GetTargetVelocity();
    virtual Vector3 ComputeLookAheadPoint(unsigned char a, float dt);

    virtual float GetCrashYaw();
    virtual Vector3 ComputeFollowHeading();
    virtual void UpdateTurnYaw(bool flag);
    virtual Vector3 GetOnboardEyePosition();
    virtual float GetRoll();
    virtual bool TrySettleOnPoint(const Vector3& point, bool enable, bool force);
    virtual Vector3 GetLeadTargetPoint(float dt);
    virtual void ApplyReverseViewPreset();
    virtual void LookAtTargetPoint();
    virtual void SelectNextCameraState();
    // Whether the followed vehicle has crashed.
    //! codegen: inline in the class -> FOLLOW_CAMERA.md#vehiclecameraissubjectcrashed
    virtual bool IsSubjectCrashed()
    {
        if (vehicleMode) {
            bool active = vehicle->crashState != 0;
            return active;
        }
        return false;
    }
    virtual bool ShouldFollowSubject();

    // True unless the followed vehicle has crashed; ShouldFollowSubject inlines it.
    int IsSubjectUncrashed()
    {
        if (!vehicleMode)
            return 1;
        return vehicle->crashState == 0;
    }

    // Point the camera at one scene object instead of the racer.
    // BikeRace::AimCamera inlines them.
    //! codegen: these three store their own target first -> BIKERACE.md
    void TargetShadowCaster(SoultreeObject* caster)
    {
        targetCaster = caster;
        isSettled = 0;
        targetPointCached = 0;
        targetHeadingCached = 0;
        vehicleMode = 0;
        targetCharacter = NULL;
        targetCar = NULL;
    }
    void TargetSceneCharacter(CollisionCharacter* character)
    {
        targetCharacter = character;
        isSettled = 0;
        targetPointCached = 0;
        targetHeadingCached = 0;
        vehicleMode = 0;
        targetCar = NULL;
        targetCaster = NULL;
    }
    void TargetSceneObject(CarProcedural* object)
    {
        targetCar = object;
        isSettled = 0;
        targetPointCached = 0;
        targetHeadingCached = 0;
        vehicleMode = 0;
        targetCharacter = NULL;
        targetCaster = NULL;
    }

    CollisionCharacter* targetCharacter;  // a key-framed scene character (BikeRace's TargetCharacter)
    CarProcedural* targetCar;  // a scene procedural car (BikeRace's TargetObject)
    SoultreeObject* targetCaster;  // a shadow caster (BikeRace's TargetCaster); TargetPoint takes its position
    unsigned char vehicleMode;           // following the vehicle (BikeRace::NextCameraTarget stores its int argument as a byte)
    unsigned char targetPointCached;     // cachedTargetPoint is valid (cleared on a new target)
    unsigned char targetHeadingCached;   // cachedTargetHeading is valid
    Vehicle* vehicle;                    // the followed vehicle (BikeRace's KrustyBike racers)
    Vector3 cachedTargetHeading;         // GetTargetVelocity's value
    Vector3 cachedTargetPoint;           // TargetPoint's value
};

#endif
