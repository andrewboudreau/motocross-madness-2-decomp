// RaceView.h
//
// The race's queued text lines and the overlay that shows them
// (TrackOverlay.cpp), and the per-racer race status node (RaceStatus.cpp).
#ifndef RACE_VIEW_H
#define RACE_VIEW_H

#include "GameObject.h"
#include "MatrixUtil.h"
#include "OverlayRect.h"
#include "Track.h"
#include "VCRfile.h"

// A queued text line. Callers build one on the stack (it has no
// destructor) and hand it to TextQueueOverlay, which keeps heap copies.
class TextQueueMessage {
public:
    TextQueueMessage(const char* text, float duration);
    TextQueueMessage(const TextQueueMessage& other);

    char line[0x80];                          // text
    float showSeconds;                        // seconds to show it
    float shownSeconds;                       // seconds shown so far
    TextQueueMessage* next;                     // next queued line
};

// Draws the head of a queue of TextQueueMessage lines with GDI, then drops
// it after its duration. EventManager::EnableRaceObjects enables it.
class TextQueueOverlay : public GameObject {
public:
    explicit TextQueueOverlay(int flags);
    virtual ~TextQueueOverlay();
    virtual int Tick(float frameTime);
    virtual int RenderPost3D();

    // Binds the render target and the text rectangle and creates
    // the font from the GUI's face name (Arial when it has none).
    TextQueueOverlay* Setup(RenderTarget* target, OverlayRect rect);
    void ReplaceHeadMessage(TextQueueMessage* message); // replaces the head
    void AppendMessage(TextQueueMessage* message); // appends
    void DropHeadMessage();             // drops the head

    void* textFont;                           // font (DeleteObject)
    OverlayRect textRect;              // text rectangle: shadowRect moved up and left by one
    OverlayRect shadowRect;            // shadow rectangle
    TextQueueMessage* queueHead;                // queue head
    unsigned int textColor;                   // text colour, 0xff00
};

class KrustyBike;
class BikeRace;
struct RaceGate;
class ChatOverlay;

class D3DIMSoultreeCharacter;
class Wrecker;
class SoultreeObject;

// A race status node (RaceStatus.cpp): one per racer, chained through
// `next`; the racer points back at it from its statusNode.
// previousPosition and currentPosition are the racer's previous and current
// (leading) positions and nextGate the next gate (from the view's gateList,
// BikeRace.h) they are tested against; placedPos and progressPos are track
// positions.
struct RaceStatusNode {
    int creationOrder;                        // 1-based order of creation
    KrustyBike* racer;                 // racer
    float goalDistance;                       // progressPos to the finish probe (track races) or to the next gate's centre (gate races, UpdateGateRace)
    float gateDistance;                       // distance to the next gate (sort key)
    float progressStep;                       // progressPos..placedPos distance this frame (UpdateLapRace)
    float progressTotal;                      // sum of accepted progress steps (gate races: of gate approach)
    int lapOffset;                            // added to the lap count when ordering (OrderByLapDistance): -1 when the placedPos..progressPos distance passes the probe gate
    Vector3 previousPosition;                 // previous position
    Vector3 currentPosition;                  // current position
    RaceGate* nextGate;                       // next gate
    TrackPos placedPos;                       // Track::PlaceNear's (or ClosestPointOnTrack's) placement of previousPosition
    TrackPos progressPos;                     // PlaceNear's search start; advances only forward to placedPos (UpdateLapRace)
    RaceStatusNode* next;              // next
};

#endif
