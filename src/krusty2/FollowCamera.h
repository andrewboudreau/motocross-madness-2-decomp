// FollowCamera.h
//
// The race camera that follows a subject. It chases or orbits the target,
// looks back or at the target while a key is held, and plays recorded flyby
// paths. VehicleCamera, BikeCamera and KrustyBikeCamera build on it.
#ifndef FOLLOW_CAMERA_H
#define FOLLOW_CAMERA_H

#include <float.h>

#include "PCCamera.h"

// Table-driven square root; 0 gives 0.
float FastSqrt(float value);

// The smaller of two floats.
//! codegen: a function, not a ternary -> FOLLOW_CAMERA.md#followcameramin
inline float FollowCameraMin(float a, float b)
{
    return (a < b) ? a : b;
}

// Absolute value.
//! codegen: a test and a negation, not fabs -> FOLLOW_CAMERA.md#followcameraabs
inline float FollowCameraAbs(float value)
{
    if (value < 0.0f)
        value = -value;
    return value;
}

// A value that eases toward a target at its own rate. The camera keeps one
// for each axis of its target and of its position, one for the field of view
// and one for the distance.
struct FollowCameraEase {
    // Starts at the value, with open limits and a scale of 1.
    //! codegen: the stores in this order -> FOLLOW_CAMERA.md#followcameraease
    FollowCameraEase(float initialValue, float initialRate)
    {
        value = initialValue;
        rate = initialRate;
        maximum = FLT_MAX;
        minimum = -FLT_MAX;
        scale = 1.0f;
    }

    // The value always changes; the rate (and a scale of 1) only when one is
    // given.
    void Set(float newValue, float newRate)
    {
        value = newValue;
        if (newRate != FLT_MAX) {
            rate = newRate;
            scale = 1.0f;
        }
    }

    // Eases the value toward `target` by min(dt, rate) / rate.
    float Update(float target, float dt)
    {
        scale = FollowCameraMin(dt, rate) / rate;
        value = (target - value) * scale + value;
        return value;
    }

    float value;
    float rate;
    float scale;    // 1.0f
    float maximum;  // FLT_MAX
    float minimum;  // -FLT_MAX
};

// A point the camera keeps on screen, with the rates at which the camera
// moves while the point is off screen. The codes are the clip codes
// ProjectPoint gives for it.
//! codegen: Vector3 members, for new[]'s constructor loop -> FOLLOW_CAMERA.md#followcamerapoint
struct FollowCameraPoint {
    Vector3 position;
    float distanceRate;  // off screen: followDistance grows by dt times this
    float raiseRate;  // code 4: followHeight rises by dt times this
    float lowerRate;  // code 8: followHeight drops by dt times this
    float tiltRate;  // code 4: followPitch tilts by dt times this
    float yawRate;  // codes 1 and 2: followYaw turns by dt times this, one way or the other
    Vector3 screenPoint;  // where the point projects; the nearest two (by depth) go to UpdateFollowDistance
};

// The camera's subject is the track's Terrain: SetSubject copies its cell
// size, the eases take their rate from its header flag and the camera keeps
// above its ground.
class Terrain;
// The game's active joystick, as this camera declares it.
//! codegen: GetPovDirection returns bool -> FOLLOW_CAMERA.md#followcamerajoystickdeviceview
class FollowCameraJoystickDeviceView {
public:
    virtual void RemoveBindings();
    virtual void DeletingDestructor();  // ~JoystickDevice
    virtual void IsButtonDown();
    virtual void GetPovAngle();
    // Reads the direction of hat `index` into *x and *y.
    virtual bool GetPovDirection(int index, float* x, float* y);
};

// The visibility clipper. SteerToKeepPointsOnScreen switches on the clip code
// its ProjectPoint gives for a point off screen.
#include "VisibilityClipperGlobal.h"

// d3drm.dll: rotates `vector` about `axis` by `theta`. The SDK types are
// LPD3DVECTOR; Vector3 has the same layout.
extern "C" Vector3* __stdcall D3DRMVectorRotate(Vector3* result, Vector3* vector, Vector3* axis,
                                                float theta);

class FollowCamera : public PCCamera {
public:
    explicit FollowCamera(int flags);
    virtual ~FollowCamera();

    virtual int Tick(float frameTime);
    virtual int OnControlPress(ControlEvent* event, InputButtonState* entry);

    virtual Vector3 GetTargetVelocity() = 0;
    // The point the bird's-eye view follows.
    virtual Vector3 GetStateFiveFollowPoint(float dt);
    // The point ahead of the subject that the camera follows.
    virtual Vector3 ComputeLookAheadPoint(unsigned char a, float dt) = 0;
    virtual bool TrySettleOnPoint(const Vector3& point, bool enable, bool force);
    virtual Vector3 GetTargetPoint();
    virtual void SteerToKeepPointsOnScreen(float dt, bool blend, bool pitch);
    virtual float GetCrashYaw() = 0;
    virtual void SteerToKeepTargetOnScreen(float dt);
    // Tick stores the result in followHeading.
    virtual Vector3 ComputeFollowHeading() = 0;
    virtual void UpdateTurnYaw(bool flag) = 0;
    virtual void EaseTargetToward(const Vector3& value);
    virtual void EasePositionToward(const Vector3& value);
    // Keyboard/joystick camera controls; returns whether it moved.
    virtual bool ProcessCameraInput(bool active, float dt);
    // Builds orientation from a forward and an up vector.
    virtual void BuildOrientationBasis(Vector3* forward, Vector3* up);
    // Plays back the loaded CAMERA records.
    virtual bool PlayRecordedFrame(float dt, const Vector3* offset);
    virtual Vector3 SelectFollowPoint(int a, bool flag, float dt);
    // The camera position for this frame.
    virtual Vector3 ComputeCameraPosition(bool orbit, const Vector3& base, float dt);
    // The eye of the rider view: BikeCamera gives the rider's head,
    // VehicleCamera the vehicle raised by 5.
    virtual Vector3 GetOnboardEyePosition() = 0;
    virtual float GetRoll() = 0;
    virtual void ClampPositionAboveGround(Vector3* point);
    // BikeCamera hides and shows the bike and rider; Tick hides them in the
    // rider view.
    virtual void HideSubject();
    virtual void ShowSubject();
    // While one of these is held, Tick looks back (the reverse preset) or
    // looks at the target, and goes back to the saved view on release.
    //! codegen: these two return a byte, not bool -> FOLLOW_CAMERA.md#followcameraislookbackheld-and-istargetviewheld
    virtual unsigned char IsLookBackHeld();
    virtual unsigned char IsTargetViewHeld();
    // The target point led by the subject's velocity over `dt`.
    virtual Vector3 GetLeadTargetPoint(float dt) = 0;
    virtual void ShowCameraStateName();
    virtual void SaveCameraPreset();
    virtual void RestoreCameraPreset();
    virtual void SaveCameraState();
    virtual void RestoreCameraState();
    virtual void ApplyState3Preset();
    virtual void ApplyState2Preset();
    virtual void ApplyState1Preset();
    virtual void ApplyState0Preset();
    // The look-back view, turned round.
    virtual void ApplyReverseViewPreset();
    virtual void LookAtTargetPoint();
    virtual void RefreshCachedTarget();
    // Turns the free camera on or off; OnControlPress passes the paused flag.
    virtual void SetOverrideActive(unsigned char value);
    virtual void SetCameraState(int value);
    virtual void SelectNextCameraState();
    virtual void UpdateFollowDistance(const Vector3& from, const Vector3& to, float dt);
    // Whether the subject has crashed (the crash view), and Tick's
    // `following` flag for SelectFollowPoint and ComputeCameraPosition.
    virtual bool IsSubjectCrashed() = 0;
    //! codegen: inline in the class -> FOLLOW_CAMERA.md#followcamerashouldfollowsubject
    virtual bool ShouldFollowSubject() { return cameraState == 5 || cameraState == 2; }

    // Writes entry `index` of points; each non-null pointer supplies one
    // field. Returns false when index is not below pointCount.
    bool SetTableEntry(int index, const Vector3* position, const float* distanceRate,
                       const float* raiseRate, const float* lowerRate, const float* tiltRate,
                       const float* yawRate);

    // Sets the render context, the field-of-view and distance eases, the
    // look-ahead, follow height and yaw offset, the point table and the state
    // list; states 5-7 and values outside 0..7 are dropped. Releases itself
    // and returns 0 when no state is left.
    FollowCamera* SetupFollowCamera(RenderTarget* context, float fieldOfViewEaseRate, float distanceEaseRate,
                                        float initialLookAhead, float initialFollowHeight, float initialYawOffset,
                                        int capacity, int count, const int* list);
    // Loads a flyby path: the "CAMERA" records of the text file `path`, one
    // matrix and one value each.
    void LoadCameraFile(const char* path);
    // Appends a table entry while below capacity.
    bool AppendTableEntry(const Vector3& position, float distanceRate, float raiseRate,
                          float lowerRate, float tiltRate, float yawRate);
    // Stores the subject and copies its cell size.
    void SetSubject(Terrain* subject);

    // The camera data is public: BikeRace, the quarry loader, the overlays,
    // the race sound and VCRDlg (InGameProcs.cpp) read and write it directly.
    float followDistance;                     // how far behind the target the camera sits; the presets set it
    float initialDistance;                    // followDistance, kept while a held view is on
    float lookAheadDistance;  // how far ahead along followHeading the camera looks (27 until SetupFollowCamera)
    float followPitch;                        // the view's pitch about the target; the presets set it
    float initialPitch;                       // followPitch, kept while a held view is on
    float followYaw;                          // yaw about the target, added to turnYaw or worldYaw; the presets set it
    float initialYaw;                         // followYaw, kept while a held view is on
    float worldYaw;  // not orbiting: world z turns by followYaw plus this; rebased (with GetCrashYaw) after an orbit
    Terrain* subject;      // the terrain the camera stays above (SetSubject)
    int cameraState;                 // the current view (CameraState.h)
    int savedCameraState;            // the view to go back to (free camera, bird's-eye view, look back)
    float savedFieldOfView;          // targetFieldOfView, saved with it
    int resumeState;                 // the view to go back to when the target view ends
    float resumeFieldOfView;         // targetFieldOfView on entering the target view
    float targetFieldOfView;         // eased into fieldOfView through fieldOfViewEase; LookAtTargetPoint clamps it to [10, 70]
    Vector3 resumeEyePosition;       // eyePosition on entering the target view
    int overrideActive;              // the free camera (SetOverrideActive)
    int isMovingTarget;  // Ctrl+Q in the free camera: the keys move cachedTarget instead of the camera
    float recordsPerSecond;  // CAMERA playback rate: PlayRecordedFrame's record index is frameTime times this
    bool isSettled;  // TrySettleOnPoint's result; while set, Tick takes the position without easing
    unsigned char isPlaced;  // Tick places the camera on its first frame, then sets this
    unsigned char isCrashView;  // set by Tick while the subject is crashed; the bike cameras then follow the wrecker
    bool settleChecked;  // TrySettleOnPoint ran with enable set
    unsigned char wasWide;  // last frame's `wide` (followYaw beyond 2 either way)
    unsigned char isBlending;  // set when the yaw turns wide; Tick blends the position in over blendClock, then clears it
    // Owned eases: SetupFollowCamera and Tick create them, the destructor
    // deletes them.
    FollowCameraEase* targetEaseX;    // target x
    FollowCameraEase* targetEaseY;    // target y
    FollowCameraEase* targetEaseZ;    // target z
    FollowCameraEase* positionEaseX;  // position x
    FollowCameraEase* positionEaseY;  // position y
    FollowCameraEase* positionEaseZ;  // position z
    FollowCameraEase* fieldOfViewEase; // targetFieldOfView
    FollowCameraEase* distanceEase;   // followDistance
    Vector3 followHeading;  // the heading the camera follows (ComputeFollowHeading, each Tick)
    Vector3 cachedTarget;             // the eased point the camera looks at; RefreshCachedTarget resets it
    Vector3 targetPoint;              // this frame's target (GetLeadTargetPoint, or cachedTarget in the free camera)
    float targetDistance;                     // bird's-eye distance from the eye to targetPoint (dy is not squared); picks the field of view and limits how close the keys move
    float savedDistance;                      // followDistance snapshot (ComputeCameraPosition, SetCameraState)
    float savedPitch;                         // snapshot of followPitch
    float savedYaw;                           // snapshot of followYaw
    float defaultFollowHeight;  // set with followHeight by SetupFollowCamera; restored when the view resets
    float followHeight;         // 7.0f; height above the target the camera sits (clip codes 4 and 8 raise and lower it)
    float lift;                      // eased by VehicleCamera's chase position
    int pointCapacity;               // capacity of points
    int pointCount;                  // number of entries in points
    FollowCameraPoint* points; // owned table
    float yawOffset;                 // worldYaw's base when it is rebased (SetupFollowCamera)
    float subjectCellSize;                    // the terrain's cell size (SetSubject); nothing reads it
    float state4FieldOfView;         // targetFieldOfView, saved for the user view and restored for the rider view
    // The bird's-eye view maps targetDistance linearly from
    // distanceForMaximumFov .. distanceForMinimumFov onto distanceFovMaximum ..
    // distanceFovMinimum: the field of view narrows to 10 at distance 280 and
    // widens to 70 at distance 20, clamped to that range.
    float distanceFovMinimum;          // 10.0f
    float distanceForMinimumFov;       // 280.0f
    float distanceFovMaximum;          // 70.0f
    float distanceForMaximumFov;       // 20.0f
    float blendClock;                // advanced by Tick up to 1 while blending
    float turnYaw;  // UpdateTurnYaw: the field-of-view ratio times the vehicle's turn rate; added to followYaw when orbiting
    int stateIndex;                  // cyclic index into states (SelectNextCameraState)
    int stateCount;                  // number of entries in states
    int states[8];                   // the views SelectNextCameraState cycles through; only 0-4 are kept
    unsigned int frameCount;         // CAMERA records LoadCameraFile read
    Matrix4* frames;                 // one matrix per record
    float* field_0x33c;              // one value per record
    float frameTime;                 // playback clock (PlayRecordedFrame)
    Matrix4 orientation;             // built by BuildOrientationBasis
};

#endif
