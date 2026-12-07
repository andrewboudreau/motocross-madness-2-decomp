// BikeRaceNode.h
//
// The gates of a race.
#ifndef BIKE_RACE_NODE_H
#define BIKE_RACE_NODE_H

#include "Track.h"

// A gate: a box placed on the track, facing the way the racers cross it.
// AppendNode allocates the course gates and chains them through nextGate from
// BikeRace's gateList; the start and finish probes are gates too. CrossesGate
// tests a crossing of either kind (RaceStatus.cpp), BikeRace's Render3D draws
// the probes' boxes and UpdateTrackSeparation measures the track distance
// between the probes.
struct RaceGate {
    Vector3 center;                           // centre
    Vector3 direction;                        // direction
    Vector3 halfExtents;                      // half extents (across the direction for gates)
    float width;  // AppendNode's scale; halfExtents = scale*dir*0.5; Create scales the finish arch by it / modelWidth
    float height;  // read by the crossing test; Track::LoadTrack stores 150.0f in the probes; AppendNode copies its argument
    TrackPos trackPos;                        // position along the track (DistanceAlong and PlaceNear; UpdateGateRace)
    RaceGate* nextGate;                       // next gate
};

#endif
