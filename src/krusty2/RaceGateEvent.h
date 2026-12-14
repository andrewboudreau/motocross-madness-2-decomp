// RaceGateEvent.h
//
// The gates of the Baja and Enduro events, as the race and the radar read
// them from the event: BikeRace's Create hands the event that creates the
// race to BuildNodeList, which appends one RaceGate per gate, and the
// RadarOverlay draws the same records. These are views of the event, not the
// race's RaceGate boxes; TrackGame.h's TrackGameViewOwner views the same
// object.
#ifndef RACE_GATE_EVENT_H
#define RACE_GATE_EVENT_H

#include "MatrixUtil.h"

// A gate's placement, which AppendNode copies.
struct RaceGatePose {
    Vector3 center;  // AppendNode copies it into the node's center
    Vector3 direction;  // AppendNode copies it into the node's direction
};

// A gate's marker. SelectLapGates raises its flag on the two gates it
// leaves and clears it on the two it picks.
struct RaceGateMarker {
    unsigned char field_0x00[0x44];
    int field_0x44;
};

// A gate's object (the event's gateEntries).
struct RaceGateObject {
    unsigned char field_0x00[0x30];
    int drawEnabled;  // RadarOverlay skips the gate while it is 0
    unsigned char field_0x34[0x50 - 0x34];
    float width;  // BuildNodeList passes it as AppendNode's scale (the node's width); the radar draws it as a half width
    float height;  // BuildNodeList passes it as AppendNode's height (RaceGate::height, a float)
    RaceGateMarker* marker;  // SelectLapGates flags it; skipped while null
};

// The gate event as BuildNodeList and the radar walk it: gateCount counts
// the gateEntries, and gateSources holds the placements.
//! retail-quirk: views the Baja and Enduro event, which retail never creates -> NAMING.md#remaining-views-w6-t4
struct RaceGateEvent {
    unsigned char field_0x000[0xac];
    int gateCount;  // BuildNodeList's loop bound (one gate node per entry)
    int lapGate;  // the gate SelectLapGates picked (the radar highlights it)
    int nextLapGate;  // (lapGate + 1) % gateCount
    unsigned char field_0x0b8[0xd8 - 0xb8];
    RaceGatePose gateSources[0x23];  // BuildNodeList hands the records to AppendNode (center/direction per gate)
    RaceGateObject* gateEntries[1];  // BuildNodeList reads entry i's width and value
};

#endif
