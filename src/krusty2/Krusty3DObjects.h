// Krusty3DObjects.h
//
// The race's 3D markers: the runway lights that lead an off-track racer back,
// the cue arrow in front of the camera, the count-down digits and the bonus
// counter that shows a trick's points.
#ifndef KRUSTY3D_OBJECTS_H
#define KRUSTY3D_OBJECTS_H

#include "TrackGameGlobal.h"
#include "ArcadeObject.h"
#include "D3DIMSoulTree.h"
#include "GameObject.h"
#include "MatrixUtil.h"

// Table-driven square root; 0 gives 0.
float FastSqrt(float value);

class BikeRace;
class KrustyBike;
class Camera;
class LightManager;
class RenderTarget;
class Terrain;
class Track;
struct RaceStatusNode;
struct TextureContext;
struct ControlEvent;
struct InputButtonState;

// 1/sqrt of `value`, from a table and two Newton steps.
float FastInvSqrt(float value);

// Five "pointer.slt" lights on the ground that blink in turn along the track
// while the racer is off it, to lead the way back.
class RunwayLights : public GameObject {
public:
    explicit RunwayLights(int flags);
    virtual int Tick(float frameTime);

    // Sets the render context, then loads the five lights.
    RunwayLights* SetupLights(RenderTarget* context, const LightManager* lights, const TextureContext* textures, Terrain* terrain);
    void SetRacer(KrustyBike* racer);      // sets trackedRacer

    float blinkTimer;                          // blink timer
    KrustyBike* trackedRacer;                 // the lights stand on its track (SetRacer; NationalRace passes its race's localRacer)
    Terrain* groundTerrain;                 // grounds the lights (SetupLights)
    ArcadeObject* lightModels[5];
};

class KrustyBikeCamera;

// The cue arrow at a fixed place on the screen, turned toward what the racer
// should head for: the track, the next gate, the racer picked with Insert and
// Delete, the tag ball or the followed racer, by event type.
class VisualCue : public ArcadeObject {
public:
    explicit VisualCue(int flags);
    virtual int Tick(float frameTime);
    virtual int Render3D();
    virtual int OnControlPress(ControlEvent* event, InputButtonState* entry);

    // Loads "viscue.slt"; returns this, or 0.
    VisualCue* LoadVisualCue(RenderTarget* context, const LightManager* lights, const TextureContext* textures, Terrain* terrain,
                             Vector3 position, BikeRace* view, int pixels,
                             Camera* camera, float size, float screenXFraction,
                             float screenYFraction);
    // Collects the race's racers.
    void CollectRacers(BikeRace* view);
    int NextCueIndex();               // the next cue index when it changed, else -1
    int CanCycleCues();               // a cue is active and more than one racer exists

    // The cue's screen fractions (0.5f, 0.1f from its callers).
    float ScreenXFraction() { return screenX; }
    float ScreenYFraction() { return screenY; }
    // The placement block Tick repeats in each mode.
    void PlaceCue();

    BikeRace* cueView;                        // the race the cue follows (LoadVisualCue, CollectRacers)
    Terrain* groundTerrain;            // LoadVisualCue's terrain argument; Tick drops the cue target onto it with QueryGround
    float builtFieldOfView;                          // field of view the offsets were built for
    float screenOffsetX;                          // screen offset along the camera's x axis
    float screenOffsetY;                          // screen offset along the camera's y axis
    int cycleCues;                             // toggled by the T key (racing, chat closed, two or more cue racers); keeps the cue shown off the own racer's camera and lets the stunt event cycle racers (CanCycleCues)
    int currentRacer;                            // current racer
    int reportedRacer;                            // last reported racer
    int skippedRacer;                            // racer to skip
    KrustyBike* cueRacers[11];
    int cueRacerCount;                            // racers in cueRacers
};

// The digits "one.slt" .. "five.slt" in front of the camera: the start
// count-down, and the count to the reset while the racer is off the track.
class NumberObjectManager : public GameObject {
public:
    explicit NumberObjectManager(int flags);
    virtual int Tick(float frameTime);
    virtual int Render3D();

    // Loads the five digits.
    NumberObjectManager* SetupDigits(RenderTarget* context, const TextureContext* textures, BikeRace* racer, int pixels,
                                     Camera* camera, float size);

    BikeRace* countdownRacer;                 // whose count-down the digits show
    int drawEnabled;                          // Render3D draws only when set (the constructor and Tick set it)
    Camera* digitCamera;         // the digits show only through this camera
    ArcadeObject* digitModels[5];             // "one.slt" .. "five.slt"
};

// One key of the bonus animation; plain floats, as the table is static data.
struct BonusAnimationKey {
    int frame;
    float time;
    float scale[3];  // NextKey interpolates keyScale from it (table: uniform 2.09, 1.99, ...)
    float position[3];  // NextKey interpolates keyPosition from it
    float rotationAxis[3];  // NextKey interpolates keyAxis from it; paired with rotationAngle
    float rotationAngle;
};

// The bonus counter: "Base Bonus Frame" and its digit models, which fly up
// from the racer and show a trick's points and multiplier.
class BonusObjectManager : public GameObject {
public:
    explicit BonusObjectManager(int flags);
    virtual ~BonusObjectManager();
    virtual int Tick(float frameTime);
    virtual int Render3D();

    // Loads the digit, "x" and decimal point models.
    int LoadDigitModels(RenderTarget* context, const LightManager* lights, const TextureContext* textures);
    // Creates the frame node.
    int CreateFrameNode(RenderTarget* context, const LightManager* lights, const TextureContext* textures);
    // Sets the render context, then runs both loaders; returns this, or 0.
    BonusObjectManager* SetupCounter(RenderTarget* context, const LightManager* lights, const TextureContext* textures, BikeRace* racer,
                                     Camera* camera);
    void NextKey();              // steps to the next key
    void ShowValue(float value, float fraction); // shows a score and its multiplier
    void HideDigits();              // hides the shown digits

    BikeRace* raceView;                       // the race (BikeRace passes this)
    int currentKey;                            // current key, -1 when idle
    float elapsed;                          // time since the start
    Camera* camera;               // the race camera, then the current camera
    D3DIMSoultreeObject* baseFrame;           // "Base Bonus Frame"
    D3DIMSoultreeObject* digitModels[10][5];    // digit models by digit and place
    int shownDigits[5];                        // shown digit per place, -1 when none
    D3DIMSoultreeObject* timesModel;          // "x"
    D3DIMSoultreeObject* decimalPointModel;          // decimal point
    D3DIMSoultreeObject* fractionDigitModels[10][2];   // fraction digit models
    int shownFractionDigits[2];                        // shown fraction digits
    float keyDuration;                         // key duration
    float keyAngle;                         // angle
    float keyAngleChange;                         // angle change over the key
    Vector3 eyeToFrame;  // Tick: frame position minus the camera eyePosition; its xz direction orients the frame
    Vector3 keyPosition;                       // position
    Vector3 keyPositionChange;                       // position change
    Vector3 keyScale;                       // scale
    Vector3 keyScaleChange;                       // scale change
    Vector3 keyAxis;                       // axis
    Vector3 keyAxisChange;                       // axis change
    float placedFieldOfView;                   // the camera's fieldOfView when last placed
    float targetScreenWidth;  // 60 by default; sizeFactor = cameraDistance * it / (focalLength * frameWidth)
    float frameWidth;  // CreateFrameNode: twice the base frame's local half extent x
    float sizeFactor;                         // size factor
    float cameraDistance;  // Tick: the distance from the camera eye to the frame when it was last re-sized
    int isResizePending;  // Tick recomputes sizeFactor when set, then clears it; 0 at first
};

#endif
