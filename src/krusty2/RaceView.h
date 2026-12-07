#ifndef RACE_VIEW_H
#define RACE_VIEW_H

#include "GameObject.h"
#include "MatrixUtil.h"
#include "OverlayRect.h"
#include "Track.h"
#include "VCRfile.h"

// A queued text line (0x8c bytes, TrackOverlay.cpp). Callers build one on
// the stack (constructor 0x0051b200, no destructor) and hand it to
// TextQueueOverlay, which keeps heap copies (copy constructor 0x0051b250).
class TextQueueMessage {
public:
    TextQueueMessage(const char* text, float duration);
    TextQueueMessage(const TextQueueMessage& other);

    char line[0x80];                          // text
    float showSeconds;                        // seconds to show it
    float shownSeconds;                       // seconds shown so far
    TextQueueMessage* next;                     // next queued line
};

// RTTI: TextQueueOverlay : GameObject (vtable 0x00558760), 0x58 bytes
// (TrackOverlay.cpp): draws the head of a queue of TextQueueMessage lines with
// GDI, then drops it after its duration. EventManager 0x0045d270 calls its
// slot 5. Member names are provisional.
class TextQueueOverlay : public GameObject {
public:
    explicit TextQueueOverlay(int flags);
    virtual ~TextQueueOverlay();              // 0x0051b300 (deleting wrapper 0x0051b2e0)
    virtual int Tick(float frameTime);
    virtual int RenderPost3D();

    // Binds the render target and the text rectangle and creates
    // the font from the GUI's face name (Arial when it has none).
    TextQueueOverlay* Setup(void* target, OverlayRect rect);
    void ReplaceHeadMessage(TextQueueMessage* message); // replaces the head
    void AppendMessage(TextQueueMessage* message); // appends
    void DropHeadMessage();             // drops the head

    void* textFont;                           // font (DeleteObject)
    OverlayRect textRect;              // text rectangle (+0x40 less one)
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

// Race status node (RaceStatus.cpp, DebugCalloc'd): one per
// racer, chained through +0x50; the racer points back at it from +0x744.
// +0x1c/+0x28 are the racer's previous and current (leading) positions and
// +0x34 the next gate (a view's +0xc8 list, BikeRace.h) they are tested
// against; +0x38/+0x44 are track positions.
struct RaceStatusNode {
    int creationOrder;                        // 1-based order of creation
    KrustyBike* racer;                 // racer
    float goalDistance;                       // progressPos to the finish probe (track races) or to the next gate's centre (gate races), 0x004e6a50
    float gateDistance;                       // distance to the next gate (sort key)
    float progressStep;                       // progressPos..placedPos distance this frame (0x004e6a50)
    float progressTotal;                      // sum of accepted progress steps (gate races: of gate approach)
    int lapOffset;                            // added to the lap count when ordering (0x004e5f40): -1 when the placedPos..progressPos distance passes the probe gate
    Vector3 previousPosition;                 // previous position
    Vector3 currentPosition;                  // current position
    RaceGate* nextGate;                       // next gate
    TrackPos placedPos;                       // Track::PlaceNear's (or ClosestPointOnTrack's) placement of previousPosition
    TrackPos progressPos;                     // PlaceNear's search start; advances only forward to placedPos (0x004e6a50)
    RaceStatusNode* next;              // next
};

#endif
