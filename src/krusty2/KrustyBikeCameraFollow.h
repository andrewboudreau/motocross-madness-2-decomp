// KrustyBikeCameraFollow.h
//
// KrustyBikeCamera::StartFollowing, which BikeRace::AimCamera and the quarry
// loader expand inline; both include this after their other headers.
#ifndef KRUSTY_BIKE_CAMERA_FOLLOW_H
#define KRUSTY_BIKE_CAMERA_FOLLOW_H

#include "KrustyBikeCamera.h"
#include "BikeRaceCore.h"
#include "D3DIMSoulTree.h"
#include "KrustyBikeCore.h"

// Follows `racer`. Unless the race forces high detail, the previous racer's
// bike and rider lose their most detailed level and the new racer's get it
// back.
inline void KrustyBikeCamera::StartFollowing(KrustyBike* racer)
{
    if (bike != NULL && !racer->race->forceHighLod) {
        static_cast<D3DIMSoultreeObject*>(bike->modelNode)->SetLowestLod(1);
        static_cast<D3DIMSoultreeObject*>(bike->riderCharacter->modelNode)->SetLowestLod(1);
        if (static_cast<D3DIMSoultreeObject*>(bike->modelNode)->currentLod == 0) {
            static_cast<D3DIMSoultreeObject*>(bike->modelNode)->SetLod(1);
        }
        if (static_cast<D3DIMSoultreeObject*>(bike->riderCharacter->modelNode)->currentLod == 0) {
            static_cast<D3DIMSoultreeObject*>(bike->riderCharacter->modelNode)->SetLod(1);
        }
    }
    vehicle = racer;
    targetPointCached = 0;
    targetHeadingCached = 0;
    vehicleMode = 1;
    targetCaster = NULL;
    targetCharacter = NULL;
    targetCar = NULL;
    bike = racer;
    isSettled = 0;
    krustyBike = racer;
    if (!racer->race->forceHighLod) {
        static_cast<D3DIMSoultreeObject*>(racer->modelNode)->SetLowestLod(0);
        static_cast<D3DIMSoultreeObject*>(bike->riderCharacter->modelNode)->SetLowestLod(0);
    }
    isSettled = 0;
}

#endif
