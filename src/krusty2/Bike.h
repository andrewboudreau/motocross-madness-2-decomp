// Bike.h
//
// The motorbike, whose class is in BikeCore.h, and the rate-limited smoother
// that eases the steering into the rider's crossover pose.
#ifndef BIKE_H
#define BIKE_H

#include "TrackGameGlobal.h"
#include "Vehicle.h"
#include "core/DebugAlloc.h"


class Tire;
class Wrecker;
struct BikeA644;
class InlineShock;
class RotatingShock;


// TextureContext, the texture setup the bike loads with and keeps a copy of.
#include "TextureLoader.h"

// A rate-limited smoother: the bike's poseSmoother, which the loader builds with
// the inline constructor.
struct BikeA644 {
    BikeA644(float tc, float rise, float fall)
    {
        smoothTime = tc;
        smoothedValue = 0;
        maxRise = rise;
        maxFall = fall;
        smoothRatio = 1.0f;
    }
    // The value restarts at zero, a given time constant also resets the ratio
    // (FLT_MAX keeps both, as VehicleSmoother::Reset and FollowCameraEase::Set
    // do), then the rate limits are set. ResetDynamicState and both
    // SelectRiderPose overrides expand it.
    void Reset(float tc, float rise, float fall)
    {
        smoothedValue = 0;
        if (tc != 3.402823466e+38f) {
            smoothTime = tc;
            smoothRatio = 1.0f;
        }
        maxRise = rise;
        maxFall = fall;
    }
    int smoothedValue;
    float smoothTime;
    float smoothRatio;
    float maxRise;
    float maxFall;
};

// The scene nodes (modelNode, poseNode, firstChild) are SoultreeObjects
// (SoultreeObject.h).

// Bike.cpp uses its own Math3D.h kVec3Zero.

#include "BikeCore.h"

#endif
