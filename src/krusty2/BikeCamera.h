// BikeCamera.h
//
// The follow camera for a bike: it frames the rider's head and the target
// point, and leads the chase position by the bike's speed.
#ifndef BIKE_CAMERA_H
#define BIKE_CAMERA_H

#include "VehicleCamera.h"

// The followed bike, one of the race's racers.
class Bike;

class BikeCamera : public VehicleCamera {
public:
    explicit BikeCamera(int flags);
    virtual ~BikeCamera();

    // VehicleCamera's setup; returns this, or 0 when it failed.
    BikeCamera* SetupBikeCamera(RenderTarget* context, float fieldOfViewEaseRate, float distanceEaseRate, float initialLookAhead,
                                      float initialFollowHeight, float initialYawOffset, int capacity, int count,
                                      const int* list);

    virtual Vector3 GetStateFiveFollowPoint(float dt);
    virtual Vector3 GetTargetPoint();
    virtual void SteerToKeepTargetOnScreen(float dt);
    virtual Vector3 GetOnboardEyePosition();
    virtual float GetRoll();
    virtual void HideSubject();
    virtual void ShowSubject();
    virtual bool ShouldFollowSubject();

    Bike* bike; // the followed bike
};

#endif
