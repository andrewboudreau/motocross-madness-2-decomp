// Track.h
//
// The race track: a graph of nodes, each a run of segment points with links
// to the nodes that follow it, and the positions, paths and distances on it.
#ifndef TRACK_H
#define TRACK_H

#include "MatrixUtil.h"
#include "Vec3.h"
#include "Tokenizer.h"

struct TrackSegment;

// A track node: a run of segments plus links to the nodes that follow it.
struct TrackNode {
    unsigned char flags;                      // bit 0: read from the file (chunk 6); bit 2: visited
    unsigned char field_0x01[3];
    float pathLength;                         // length used by the path search (ShortestPath)
    TrackSegment* firstSegment;
    TrackSegment* lastSegment;
    int linkCount;
    TrackNode** links;                        // links (indices while loading)
};

// A segment point, kept in a doubly linked list per node.
struct TrackSegment {
    Vec3 point;                               // the centre point
    Vec3 edgeA;                               // the first strip edge point (mode 10)
    Vec3 edgeB;                               // the second strip edge point (mode 11)
    float horizontalLength;                   // horizontal distance to the next point
    TrackSegment* previous;
    TrackSegment* next;
};

// A position on the track, passed by value.
struct TrackPos {
    TrackNode* node;
    TrackSegment* segment;
    float t;                        // 0..1 along the segment
};

// A work-list entry of the graph walks.
struct TrackListItem {
    unsigned char flags;                      // bit 1: walked in reverse (MoveAlongPath)
    unsigned char field_0x01[3];
    TrackNode* node;
    TrackListItem* previous;                  // the item MoveAlongPath steps to instead of next when walking with flag 2
    TrackListItem* next;                      // next item: the walks push items on the list head and step through it
};


// A track position PlaceNear found, kept in a singly linked list.
struct TrackCandidate {
    TrackPos pos;
    TrackCandidate* next;
};

class FileStream;
struct RaceGate;

class Track {
public:
    // Inline at bikerace.cpp's `new` sites.
    Track() { startNode = 0; }

    // Loads the track file from `stream`, with the start and finish probes
    // (the race's gates) and whether the file has them; 1 on success.
    int LoadTrack(FileStream* stream, RaceGate* start, RaceGate* finish, int* hasStart,
                  int* hasFinish);
    int FreeNodeArray(FileStream* stream, TrackNode** nodes, int count);
    int FreeNode(TrackNode* node);
    int FreeReachableNodes(TrackNode** start);
    // Places `p` on the track (the closest position over every reachable
    // node) and optionally returns its distance; RaceStatus.cpp uses it.
    int ClosestPointOnTrack(Vector3 p, TrackPos* out, float* outDistance);
    int ClosestPointOnNode(Vec3 p, TrackNode* node, TrackPos* out, float* outDistance);
    int IsInsideStrip(Vec3 p, TrackSegment* segment, TrackSegment* next);
    int NodeHasSegment(TrackSegment* segment, TrackNode* node);
    // Places `p` on the track near `from` (RaceStatus.cpp and BikeAI.cpp
    // use it). Every segment whose strip contains p is a candidate; one
    // within `distance` ahead of `from` or `range` behind it is accepted (the
    // farthest ahead lands in `out`), and otherwise one on the nodes of the
    // work list `path` (passed as an int). Returns whether one was accepted.
    int PlaceNear(Vector3 p, TrackPos from, float distance, float range, int path, TrackPos* out);
    int FreeWorkList(TrackListItem** list, int all);
    int IsAtOrAfter(TrackPos a, TrackPos b);
    int ShortestPath(TrackPos a, TrackPos b, TrackListItem** path, float* distance);
    float DistanceAlong(TrackPos a, TrackPos b);
    int MoveAlongPath(TrackPos pos, TrackPos* out, TrackListItem** path, float distance, unsigned char flags);
    int PointAt(TrackPos pos, Vec3* out);
    int SegmentDirection(TrackSegment* segment, Vec3* out);
    int DistanceToStripEdge(Vec3 p, TrackSegment* segment, float* out, int mode);

    TrackNode* startNode;
    float lapLength;
};

// Formats whole seconds as "mm:ss".
void FormatMinutesSeconds(char* text, float seconds);
// Formats a lap time as "m:ss.ss", or "--:--.--" when unset.
void FormatLapTime(char* text, float seconds);

#endif
