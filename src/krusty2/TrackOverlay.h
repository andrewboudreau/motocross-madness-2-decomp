// TrackOverlay.h
//
// The in-race overlays of TrackOverlay.cpp: the instrument dial, the riders'
// name tags, the race statistics panel, the drop text, the radar map and the
// chat.
#ifndef TRACK_OVERLAY_H
#define TRACK_OVERLAY_H

#include "Overlay.h"
#include "MatrixUtil.h"
#include "RaceView.h"

class TextureMapManager;
class KrustyBikeCamera;

// Texmap.cpp's texture loader, which returns 0 on failure.
#include "TextureLoader.h"

// A rectangle built from its two horizontal and two vertical edges, laid out
// as OverlayRect.
struct TrackOverlayRect : public OverlayRect {
    TrackOverlayRect();
    TrackOverlayRect(int left, int right, int top, int bottom);
};

// A dial needle (InstrumentOverlay's dial).
struct GaugeNeedle {
    int originX;  // InstrumentOverlay: rect.left scaled to the target; centerX = origin + 64 scaled
    int originY;  // InstrumentOverlay: rect.top scaled to the target; centerY = origin + 85 scaled
    int centerX;                              // centre x
    int centerY;                              // centre y
    float length;                             // needle length
    float value;                              // value
    float maximum;                            // maximum value
    float firstSweepValue;                    // value at the end of the first sweep
    float startAngle;                         // start angle, degrees
    float degreesPerUnit;                     // degrees per unit beyond the first sweep
};

// The instrument dial and its needle.
class InstrumentOverlay : public Overlay {
public:
    explicit InstrumentOverlay(int flags);
    virtual ~InstrumentOverlay();
    virtual int Render3D();

    InstrumentOverlay* Setup(RenderTarget* target, TextureMapManager* manager, KrustyBikeCamera* source);
    void PlaceNeedle(GaugeNeedle* gauge, TLVertex* vertices);
    void PlaceNeedleTip(GaugeNeedle* gauge, TLVertex* vertex);

    GaugeNeedle dial;
    TLVertex dialNeedle[2];       // the needle, a line from tip to centre
    KrustyBikeCamera* instrumentSource;
};

class Camera;

// The visibility clipper (VisibilityClipper.h): its ProjectPoint is nonzero
// when the point is on screen.
#include "VisibilityClipperGlobal.h"

// A rider's name tag that follows a point on screen and fades when it is
// hidden.
class NameOverlay : public Overlay {
public:
    explicit NameOverlay(int flags);
    virtual ~NameOverlay();
    virtual int Tick(float frameTime);        // the fade
    virtual int Render3D();

    NameOverlay* Create(RenderTarget* target, TextureMap* texture,
                                       const OverlayRect* rect, int scaleRect,
                                       const OverlayRect* source, KrustyBike* racer,
                                       BikeRace* nameWorld, int phase);
    int IsPointVisible(const Vector3* point);
    void SetFixedPosition(Vector3 point);
    void SetRadarAnchor(Vector3 point, int leftOfAnchor, int outsideMap);

    KrustyBike* trackedRacer;
    int sourceWidth;                          // source width
    int drawWidth;                            // drawn width (screen rectangle; ChatOverlay sets it)
    int sourceHeight;                         // source height
    BikeRace* world;                          // the race; only its raceTerrain is read
    int testPhase;                            // phase of the every-fourth-frame test
    int frameCounter;                         // frame counter, 0..3
    int lastVisible;                          // last visibility result
    int becameHidden;                         // set when the head goes out of sight
    int becameVisible;                        // set when it comes back into sight
    float fadeTime;                           // fade time, 0.25
    float fadeElapsed;                        // time into the fade (0..fadeTime)
    int wasHidden;                            // the head was out of sight last frame
    Vector3 fixedPosition;                    // where the tag of no racer is drawn (SetFixedPosition)
    Vector3 radarAnchor;                      // screen anchor from the radar, (-1, -1): none
    int drawLeftOfAnchor;                     // the tag ends at the anchor
    int anchorOutsideMap;                     // the racer is off the map: drawn at alpha 0xb4
    int field_0x170;
};

// A GDI SIZE.
struct Win32Size {
    int cx;
    int cy;
};

// The race statistics panel, redrawn about once a second for the event
// type.
class StatsOverlay : public Overlay {
public:
    explicit StatsOverlay(int flags);
    virtual ~StatsOverlay();
    virtual int Tick(float frameTime);
    virtual int RenderPre3D();
    virtual int Render3D();
    virtual int OnControlPress(ControlEvent* event, InputButtonState* entry);

    // Loads the panel for the screen rectangle `screen` (QuarryStuntEvent.cpp
    // calls it); returns this, or 0.
    StatsOverlay* LoadPanel(RenderTarget* target, TextureMapManager* manager, KrustyBikeCamera* camera,
                                        OverlayRect screen);
    // Does nothing; QuarryStuntEvent.cpp passes the visual cue index.
    void SetCueIndex(int index);
    int SetStatsSource(BikeRace* source);
    int Redraw();
    int DrawStandings();
    void DrawTimeLeft();
    int DrawViewModePanel();
    void DrawLapTime();
    int DrawRacePanel();
    int DrawTagStandings();

    void* largeFont;                          // 16-high font, rows 0-1 (LoadPanel; DeleteObject)
    void* smallFont;                          // 12-high font, the other rows (DeleteObject)
    BikeRace* statsSource;                    // SetStatsSource's race: its racers, its replay time, and its own racer's best lap in a ghost race
    KrustyBikeCamera* instrumentSource;
    float timeSinceRedraw;                    // seconds since the last redraw
    TrackOverlayRect rowRects[8];
    char drawnRowText[8][0x80];               // the rows last drawn; a row is redrawn when its text changes
    char rowText[8][0x80];                    // the text drawn into rowRects[i]
    Win32Size rowExtent;              // extent of the first row (GetTextExtentPoint32A)
};

// qsort order of RacerScoreRank records (EventManager.h), larger value
// first.
int CompareScoresDescending(const void* a, const void* b);

// One line of text drawn with GDI and a one-pixel black drop shadow.
class DropTextOverlay : public GameObject {
public:
    explicit DropTextOverlay(int flags);
    virtual ~DropTextOverlay();
    virtual int Tick(float frameTime);                 // drops the text
    virtual int RenderPost3D();

    void ReshowText();             // shows the text again
    // Places `text`, given on a 640x480 screen, and creates its font
    // (NationalRace.cpp calls it); returns this, or 0.
    DropTextOverlay* Setup(RenderTarget* value, TextureMapManager* textures, float dropSeconds, int x, int y,
                           const char* text);

    void* textFont;                           // font (DeleteObject)
    float elapsedTime;                        // 1.0; Tick adds the frame time while visible
    int visible;                              // shown
    float dropSeconds;                        // Setup; Tick drops the text elapsedTime/dropSeconds screen heights and hides it below the bottom
    int textX;                                // text x
    int textYOffset;                          // Tick adds it to the dropped y
    int textY;                                // text y
    char caption[0x80];                       // text
};

// The radar map in a screen corner (radar128.tga, or radar256.tga above
// 800 pixels) with the racers on it, and an optional frame-rate readout.
class RadarOverlay : public Overlay {
public:
    explicit RadarOverlay(int flags);
    virtual ~RadarOverlay();
    virtual int Tick(float frameTime);
    virtual int Render3D();
    virtual int OnControlPress(ControlEvent* event, InputButtonState* entry);

    // Loads the map for the screen rectangle `screen` (only its
    // top and right edges are read).
    RadarOverlay* LoadMap(RenderTarget* target, TextureMapManager* manager, KrustyBikeCamera* camera,
                                        OverlayRect screen);
    int TakeRacers(BikeRace* view, int chat); // collects the racers
    int DrawForViewMode();                    // draws for the view mode
    void DrawFrameRate();                     // frame-rate readout
    // Places every racer's name tag and draws its map dot, then
    // the track outline (modes 2, 3) or the gates (modes 1, 5).
    void DrawRacers(int mode);
    // Draws the current and the next gate (the race's lapGate and
    // nextLapGate) as a line between their posts, the current one in yellow.
    void DrawGates();
    // Draws the track outline (mode 1 or 2 picks the segment
    // edge), clipped to the map circle.
    void DrawTrackOutline(int mode);
    // Maps the world point `point` to the map pixel (*x, *y);
    // when it lies beyond the map radius, returns 1 with the rim point in
    // (*rimX, *rimY).
    int WorldToMap(Vector3 point, int* x, int* y, float* rimX, float* rimY);
    // The line through a and b (x, y only) as a unit normal
    // (*nx, *ny) and offset *d; -1 when a and b coincide.
    int LineThrough(const float* p0, const float* p1, float* nx, float* ny, float* d);
    // Intersects the line through a and b with the circle
    // (circle[0], circle[1]) of radius circle[2]. Returns -1 for no
    // intersection (or a degenerate line), 1 for a tangent point and 2 for
    // the intersection nearer to `reference`; the point is written to `point`;
    // 3 when the direction vanishes.
    int IntersectLineCircle(const float* a, const float* b, const float* circle, float* reference, float* point);

    float frameTimeSum;                       // frame time summed
    float frameCount;                         // frames summed
    float averageFrameTime;                   // average frame time
    float frameRateSum;                       // frame rate summed
    BikeRace* radarView;
    KrustyBikeCamera* radarCamera;
    KrustyBike* racers[11];
    int racerCount;                           // racer count
    int showFrameRate;                        // shows the frame rate
    int readoutCount;                         // readouts so far
    int cueIndex;  // QuarryStuntEvent stores VisualCue's NextCueIndex; DrawRacers names that racer through SetCueRacer
    int followedIndex;                        // index of the followed racer (DrawRacers)
    int cueShown;  // QuarryStuntEvent stores VisualCue's CanCycleCues (as ChatOverlay's ShowCueTag); gates the cue racer
    int largeMap;                             // uses the 256-pixel map
    Vector3 mapOrigin;
    float mapAngle;
    float heldMapAngle;
    float mapAngleCos;
    float mapAngleSin;
    float mapScale;                           // map scale
    float mapRadius;                          // map radius, pixels
    int mapCenterX;                           // map centre
    int mapCenterY;
    OverlayRect frameRateRect;         // frame-rate text rectangle
    TLVertex lineStart;
    TLVertex lineEnd;
    OverlayRect mapRect;               // map rectangle
};

#include "RaceGateEvent.h"  // the gates RadarOverlay draws

// One chat history line.
struct ChatHistoryEntry {
    int value;
    char text[0x58];
};

// Network message 0x85: a chat line. Its sender, HandleChatKey, sets the
// header only through SendRaw.
struct ChatMessage {
    int header;                               // SendRaw writes the type byte and the sequence number here
    char text[0x4a];
};

// ChatOverlay's input: the line being typed (up to 74 characters) and four
// history entries.
class ChatInput {
public:
    ChatInput();
    void AppendChar(char c);                  // appends c
    void Backspace();                         // removes the last character
    void ClearLine();                         // clears the line
    char* GetLine();                          // the line
    char* GetLineTail();                      // the last 49 characters
    char* GetHistory(int index, int* value);            // history entry
    // Adds "name: text" with `value` to the history (three
    // lines; the oldest is dropped), and the rest of a long text as an
    // indented second line.
    void AddHistory(const char* name, const char* text, int value);

    char typedLine[0x4c];                     // the line being typed
    ChatHistoryEntry history[4];
    int typedLength;                          // length of typedLine
    int historyCount;                         // used history lines (AddHistory adds while below 3)
};

// The chat: the typed line, its history and the racers' name tags.
class ChatOverlay : public Overlay {
public:
    explicit ChatOverlay(int flags);
    virtual ~ChatOverlay();
    virtual int Tick(float frameTime);
    virtual int RenderPre3D();
    virtual int Render3D();

    // Sets the overlay up for the screen and the cue rectangle
    // (QuarryStuntEvent.cpp calls it); returns this, or 0.
    ChatOverlay* Setup(RenderTarget* target, TextureMapManager* manager, KrustyBikeCamera* camera,
                                       OverlayRect screen, OverlayRect cue);
    // Collects the racers of `view` and gives each a name tag
    // (QuarryStuntEvent.cpp calls it).
    int CollectRacers(BikeRace* view);
    void ShowCueTag(int show);
    // bikerace.cpp passes a typed key; Enter sends the line as network
    // message 0x85, Escape sets *result.
    int HandleChatKey(int key, int* result);
    void SetCueRacer(float squaredDistance, const char* name);
    // Called before OnControlPress with the same event.
    int HandleChatInput(ControlEvent* event, InputButtonState* entry, int* result);
    void ShowInputLine();             // shows the input line
    void HideInputLine();             // hides it
    void AddMessage(const char* name, int text, int value); // text is a string, which AddHistory takes
    // Redraws the input line and the history; 0 when the
    // surface's device context is not available.
    int RedrawChat();
    void DrawNameTag(void* dc, int index);           // draws name tag `index`
    void CycleNameTagShade();                 // steps nameTagShade (the N key), redraws the tags
    void RedrawNameLine();                    // redraws the name line
    void RedrawNameTags(int index);    // redraws one name tag, or all (-1)

    void* pen;                                // Setup's solid grey pen, 3 wide (DeleteObject)
    void* chatFont;                           // 9-high font, selected by RedrawChat (DeleteObject)
    void* nameTagFont;                        // 10-high font, selected by DrawNameTag (DeleteObject)
    KrustyBikeCamera* chatCamera;
    BikeRace* chatView;
    float timeSum;                            // time summed
    int largeLayout;                          // the large layout (set by Setup)
    int inputShown;                           // input line shown
    ChatInput* chatInput;
    OverlayRect chatRect;              // chat rectangle (set by Setup)
    OverlayRect cueRect;               // cue rectangle; left/top place the extra name tag (CollectRacers)
    int nameLineRight;                        // right edge of the drawn cue line (RedrawNameLine)
    int cueTagShown;                          // ShowCueTag's flag
    int nameChanged;                          // name changed
    KrustyBike* racers[11];
    int racerCount;                           // entries in racers; also the extra name tag's index
    int lastRacerValues[11];                  // racers[i]->finishPosition last seen
    Overlay* leftPanel;                       // side panel left of chatRect on wide screens (Setup)
    Overlay* rightPanel;                      // side panel right of chatRect
    float cueSquaredDistance;                 // drawn as its square root (RedrawNameLine)
    char cueRacerName[0x104];                 // SetCueRacer's name
    NameOverlay* nameTags[13];
    TrackOverlayRect nameTagRects[13];
    int typingEnabled;                        // typed keys go to the input line; Enter clears it
};

#endif
