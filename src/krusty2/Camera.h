// Camera.h
//
// The base 3D camera, with the default near and far planes it starts with.
#ifndef CAMERA_H
#define CAMERA_H

#include "ControlInterface.h"
#include "GameObject.h"
#include "MatrixUtil.h"
#include "RenderTarget.h"

// The constructor's near and far planes, which ClampLimits also keeps as
// the closest near and farthest far plane. GraphicsState.cpp defines them.
extern const float g_DefaultNearPlane; // 1.0f
extern const float g_DefaultFarPlane;  // 100000.0f

struct _iobuf; // FILE

// The base 3D camera: where the eye is and where it looks, the viewport, and
// the world, view and projection matrices built from them.
class Camera : public GameObject {
public:
    explicit Camera(int flags);
    virtual ~Camera();

    virtual void Disable();
    virtual void Enable();
    virtual GameObject* SetRenderContext(RenderTarget* context);
    // Per-frame update from the eye position and view direction.
    virtual int Tick(float frameTime);
    virtual int RenderPre3D();
    virtual int Render3D();
    virtual int OnActivate();
    virtual int OnControlPress(ControlEvent* event, InputButtonState* entry);

    // Pure: PCCamera saves the screenshot.
    virtual void TakeScreenshot() = 0;
    virtual void UpdateMatrices();
    virtual int LookAt(Vector3 target);
    virtual int SetWorldMatrix(const Matrix4* value);
    virtual int SetViewMatrix(const Matrix4* value);
    virtual int SetProjectionMatrix(const Matrix4* value);

    // Called by RenderPre3D: re-applies the default limits through
    // ClampLimits and UpdateMatrices when nearPlane or farPlane differ from them.
    int ReapplyDefaultLimits();
    // nearPlane = max(minimum, g_DefaultNearPlane),
    // farPlane = min(maximum, g_DefaultFarPlane).
    void ClampLimits(float minimum, float maximum);
    int UpdateViewport(); // called by SetRenderContext
    // Stores a nonzero field of view and refreshes projectionChangeFrames
    // (the follow camera passes 66.0f).
    void SetFieldOfView(float value);
    // Sets each non-null part of the camera frame; the two directions are
    // stored normalized.
    void SetFrame(const Vector3* position, const Vector3* forward, const Vector3* up,
                               const float* roll, const float* fov);
    // Sets (absolute) or offsets the viewport x/width, derives the height
    // from heightWidthRatio, centres it vertically in targetHeight and
    // resubmits it.
    int SetViewportWidth(int x, int width, int absolute);
    // Stores the viewport, clamped to targetWidth/targetHeight, and resubmits it.
    int SetViewport(int x, int y, int width, int height);
    // The viewport as left/top/right/bottom.
    void GetViewportRect(CameraRect* rect);

    // renderContext holds the camera's RenderTarget.
    RenderTarget* Owner() const { return static_cast<RenderTarget*>(renderContext); }

protected:
    friend class RenderTarget;
    friend class PCRenderTarget;    // clears the camera's viewport
    friend class PCGame;           // reattaches the camera (renderContext, viewport)
    friend class InstrumentOverlay; // reads the viewport and viewportClearFrames
    friend class NameOverlay;       // reads eyePosition
    friend class KrustyUI;          // turns the garage camera's keys off
    friend class Fog;               // projectionMatrix and viewport
    friend class FogOff;            // projectionMatrix

public:
    // The camera state is read directly by the 3D objects (ArcadeObject.cpp,
    // Krusty3DObjects.cpp: view matrix, eye, directions, focal length).

    // PCCamera submits these as the Direct3D world, projection and view
    // transforms.
    Matrix4 worldMatrix;       // set by SetWorldMatrix
    Matrix4 projectionMatrix;  // set by SetProjectionMatrix
    Matrix4 viewMatrix;        // set by SetViewMatrix
    // Rebuilt by UpdateMatrices: [1] is the projection times the viewport
    // scale (0.5, -0.5, offset 0.5), [0] that times the view matrix.
    Matrix4 screenMatrix[2];
    float fieldOfView;                        // degrees, 77.0f (the Home and End keys step it)
    Vector3 eyePosition;                      // (0, 0, 0); copied to previousEyePosition
    Vector3 viewDirection;                    // (0, 0, 1); copied to previousViewDirection
    Vector3 upDirection;                      // (0, 1, 0)
    float roll;                               // roll, passed to the view matrix by UpdateMatrices
    float focalLength;                        // half viewport width / tan(fov / 2) (UpdateMatrices)
    float displayAspect;                      // display-mode width/height (UpdateViewport)
    // x, y, width, height, then the depth range as floats: the D3DVIEWPORT7
    // layout, which the owner submits.
    //! codegen: unsigned, as every reader treats the first four -> CAMERA.md#fields
    unsigned int viewport[6];
    float heightWidthRatio;                   // height/width ratio (UpdateViewport, SetViewportWidth)
    float nearPlane;                          // g_DefaultNearPlane (1.0f); UpdateMatrices passes it to ProjectionMatrix
    float farPlane;                           // g_DefaultFarPlane (100000.0f); likewise
    int targetWidth;                          // owner width (UpdateViewport)
    int targetHeight;                         // owner height (UpdateViewport)
    int viewportClearFrames;                  // frames left in which RenderPre3D has the owner clear the viewport
    int projectionChangeFrames;               // owner buffer count when the view changes, counted down by Tick
    int fovKeysEnabled;                       // the field-of-view keys, Home and End (Tick)
    int widthKeysEnabled;                     // the viewport width keys, Insert and Delete (Tick)
    float maxFieldOfView;                     // 109.0f
    float minFieldOfView;                     // 10.0f
    _iobuf* file;                             // FILE*, closed by the destructor
    int field_0x1e8;
    int field_0x1ec;
    int field_0x1f0;
    int field_0x1f4;
    int field_0x1f8;
    int field_0x1fc;
    float lastMoveDistance;                   // distance moved last frame (Tick)
    float lastTurnAngle;                      // angle turned last frame (Tick)
    Vector3 previousEyePosition;              // eyePosition last frame (Tick)
    Vector3 previousViewDirection;            // viewDirection last frame (Tick)
};

#endif
