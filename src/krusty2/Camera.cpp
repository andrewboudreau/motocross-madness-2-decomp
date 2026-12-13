// Camera.cpp
//
// The base camera: where the eye is and where it looks, the viewport and the
// field of view, and the view and projection matrices built from them. The
// Home and End keys change the field of view and Insert and Delete the
// viewport width; Print Screen takes a screenshot.

#include <stdio.h>
#include <string.h>

#include <math.h>

#include "Camera.h"
#include "TrackGame.h"
#include "InputModifier.h"
#include "DIKeyCodes.h"

// The camera's default near and far planes (Camera.h).
const float g_DefaultNearPlane = 1.0f;
const float g_DefaultFarPlane = 100000.0f;

//! codegen: the last two copy the vectors just stored -> CAMERA.md#constructor
Camera::Camera(int flags) : GameObject(flags)
{
    maxFieldOfView = 109.0f;
    minFieldOfView = 10.0f;
    fieldOfView = 77.0f;
    file = NULL;
    field_0x1e8 = 0;
    field_0x1ec = 0;
    nearPlane = g_DefaultNearPlane;
    farPlane = g_DefaultFarPlane;
    viewportClearFrames = 0;
    projectionChangeFrames = 0;
    memset(viewport, 0, sizeof(viewport));
    worldMatrix = IdentityMatrix();
    viewDirection = Vector3(0.0f, 0.0f, 1.0f);
    upDirection = Vector3(0.0f, 1.0f, 0.0f);
    eyePosition = Vector3(0.0f, 0.0f, 0.0f);
    roll = 0.0f;
    field_0x1f0 = 0;
    field_0x1fc = 0;
    field_0x1f4 = 0;
    field_0x1f8 = 0;
    lastMoveDistance = 0.0f;
    lastTurnAngle = 0.0f;
    fovKeysEnabled = 1;
    widthKeysEnabled = 1;
    previousViewDirection = viewDirection;
    previousEyePosition = eyePosition;
}

// After the GameObject version, the viewport must be set up or the camera
// releases itself and returns 0; otherwise the matrices are rebuilt and an
// enabled camera becomes the owner's camera.
GameObject* Camera::SetRenderContext(RenderTarget* context)
{
    GameObject::SetRenderContext(context);
    if (!UpdateViewport()) {
        Release();
        return NULL;
    }
    UpdateMatrices();
    if (isEnabled)
        Owner()->SetCamera(this);
    return this;
}

// Takes the owner's size, the current display mode's aspect ratio and a
// viewport covering the whole target (x, y, width, height and the depth range
// 0 to 1), submits the viewport to the owner and derives the height/width
// ratio from it.
//! codegen: the height reads the display mode through the owner again -> CAMERA.md#updateviewport
int Camera::UpdateViewport()
{
    RenderTarget* owner = Owner();
    targetWidth = owner->targetWidth;
    targetHeight = owner->targetHeight;
    PCVideoCard* display = owner->targetDisplay;
    float width = (float)display->displayModes[display->currentDisplayMode].width;
    float height = (float)owner->targetDisplay->displayModes[owner->targetDisplay->currentDisplayMode].height;
    displayAspect = width / height;
    viewport[0] = 0;
    viewport[1] = 0;
    viewport[2] = targetWidth;
    viewport[3] = targetHeight;
    ((float*)viewport)[4] = 0.0f;
    ((float*)viewport)[5] = 1.0f;
    if (!owner->SetViewport(viewport))
        return 0;
    heightWidthRatio = (float)viewport[3] / (float)viewport[2];
    projectionChangeFrames = Owner()->frameModulus + 1;
    viewportClearFrames = Owner()->frameModulus + 1;
    return 1;
}

// While viewportClearFrames runs, has the owner clear the viewport; then
// puts the default near and far planes back.
int Camera::RenderPre3D()
{
    if (viewportClearFrames) {
        CameraRect rect;
        int x = viewport[0];
        int y = viewport[1];
        rect.left = x;
        rect.top = y;
        rect.right = x + viewport[2];
        rect.bottom = y + viewport[3];
        Owner()->Clear(&rect, 0);
    }
    ReapplyDefaultLimits();
    return 1;
}

float FastSqrt(float value);

// The dot product of a and b.
//! codegen: z term last, b's components into a's -> CAMERA.md#tick
static inline float Dot(const Vector3& a, const Vector3& b)
{
    return a.z * b.z + (a.x * b.x + a.y * b.y);
}

// Records how far the eye moved and how far the view turned since the last
// frame. Unless the game is paused it then counts down the projection and
// viewport-clear frames, applies the field-of-view keys (Home and End) and
// the viewport width keys (Insert and Delete), each pair when enabled, and
// rebuilds the matrices.
int Camera::Tick(float frameTime)
{
    Vector3 delta(eyePosition.x - previousEyePosition.x, eyePosition.y - previousEyePosition.y, eyePosition.z - previousEyePosition.z);
    lastMoveDistance = FastSqrt(Dot(delta, delta));
    previousEyePosition = eyePosition;
    lastTurnAngle = (float)acos(Dot(viewDirection, previousViewDirection));
    if (lastTurnAngle < 0.0f)
        lastTurnAngle = -lastTurnAngle;
    previousViewDirection = viewDirection;
    if (!isPaused) {
        if (projectionChangeFrames)
            projectionChangeFrames--;
        if (viewportClearFrames)
            viewportClearFrames--;
        if (fovKeysEnabled) {
            if (LpGame->controlInterface->IsDeviceButtonDown(DIK_HOME, 0, kModifierAny, 0)) {
                fieldOfView -= 1.0f;
                if (fieldOfView < minFieldOfView)
                    fieldOfView = minFieldOfView;
                SetFieldOfView(fieldOfView);
            }
            if (LpGame->controlInterface->IsDeviceButtonDown(DIK_END, 0, kModifierAny, 0)) {
                fieldOfView += 1.0f;
                if (fieldOfView > maxFieldOfView)
                    fieldOfView = maxFieldOfView;
                SetFieldOfView(fieldOfView);
            }
        }
        if (widthKeysEnabled) {
            if (LpGame->controlInterface->IsDeviceButtonDown(DIK_INSERT, 0, kModifierAny, 0) &&
                viewport[2] < (unsigned int)targetWidth)
                SetViewportWidth(-1, 2, 0);
            if (LpGame->controlInterface->IsDeviceButtonDown(DIK_DELETE, 0, kModifierAny, 0) &&
                viewport[2] > 0x20)
                SetViewportWidth(1, -2, 0);
        }
        UpdateMatrices();
    }
    return 1;
}

int Camera::ReapplyDefaultLimits()
{
    if (farPlane != g_DefaultFarPlane || nearPlane != g_DefaultNearPlane) {
        ClampLimits(g_DefaultNearPlane, g_DefaultFarPlane);
        UpdateMatrices();
    }
    return 1;
}

// A zero value keeps the current field of view.
void Camera::SetFieldOfView(float value)
{
    if (value != 0.0)
        fieldOfView = value;
    projectionChangeFrames = Owner()->frameModulus + 1;
}

void Camera::ClampLimits(float minimum, float maximum)
{
    nearPlane = (g_DefaultNearPlane > minimum) ? g_DefaultNearPlane : minimum;
    if (g_DefaultFarPlane < maximum)
        farPlane = g_DefaultFarPlane;
    else
        farPlane = maximum;
}

// The camera draws nothing itself.
//! order: an identical-code fold, so its place is unknown -> ORIGINAL_UNITS.md#definition-order
int Camera::Render3D()
{
    return 1;
}

// Vec3's out-of-line dot product.
struct Vec3;
float Vec3DotCall(const Vec3* a, const Vec3* b);

// A Vector3 built by the out-of-line (x, y, z) constructor.
//! codegen: the constructor called, not expanded -> CAMERA.md#lookat
struct CameraVec3Call : Vector3 {
    CameraVec3Call(float x_, float y_, float z_);
};

// The constructor's out-of-line body.
CameraVec3Call::CameraVec3Call(float x_, float y_, float z_)
{
    x = x_;
    y = y_;
    z = z_;
}

float FastInvSqrt(float value);

// v scaled to unit length (unchanged when it already is).
static inline Vector3 Normalize(const Vector3& v)
{
    float squared = v.z * v.z + (v.x * v.x + v.y * v.y);
    if (squared == 1.0f)
        return v;
    return v * FastInvSqrt(squared);
}

void Camera::SetFrame(const Vector3* position, const Vector3* forward, const Vector3* up,
                                   const float* roll, const float* fov)
{
    if (position)
        eyePosition = *position;
    if (forward)
        viewDirection = Normalize(*forward);
    if (up)
        upDirection = Normalize(*up);
    if (roll)
        this->roll = *roll;
    if (fov)
        SetFieldOfView(*fov);
}

// v scaled to unit length through the out-of-line dot product.
static inline Vector3 NormalizeCall(const Vector3& v)
{
    float squared = Vec3DotCall(reinterpret_cast<const Vec3*>(&v), reinterpret_cast<const Vec3*>(&v));
    if (squared == 1.0f)
        return v;
    float scale = FastInvSqrt(squared);
    return Vector3(v.x * scale, v.y * scale, v.z * scale);
}

static inline Vector3 Diff(const Vector3& a, const Vector3& b)
{
    return Vector3(a.x - b.x, a.y - b.y, a.z - b.z);
}

static inline Vector3 Cross(const Vector3& a, const Vector3& b)
{
    Vector3 r;
    r.x = a.y * b.z - a.z * b.y;
    r.y = a.z * b.x - a.x * b.z;
    r.z = a.x * b.y - a.y * b.x;
    return r;
}

// v scaled to unit length through the constructor copy.
static inline Vector3 NormalizeInline(const Vector3& v)
{
    float squared = v.z * v.z + (v.x * v.x + v.y * v.y);
    if (squared == 1.0f)
        return v;
    float scale = FastInvSqrt(squared);
    return CameraVec3Call(scale * v.x, scale * v.y, scale * v.z);
}

// Aims the camera at `target`. Returns 0 when the target is the
// camera position; otherwise the forward direction becomes the unit vector to
// the target, the up vector is rebuilt from (0, 1, 0) through the right
// vector (the x axis when looking straight up or down) and the projection is
// marked for refresh.
//! codegen: up through a reference for x, y and the first cross product -> CAMERA.md#lookat
int Camera::LookAt(Vector3 target)
{
    if (target.x == eyePosition.x && target.y == eyePosition.y && target.z == eyePosition.z)
        return 0;
    Vector3& up = upDirection;
    up.x = 0.0f;
    up.y = 1.0f;
    upDirection.z = 0.0f;
    viewDirection = NormalizeCall(Diff(target, eyePosition));
    float y = viewDirection.y;
    if (y < 0.0f)
        y = -y;
    Vector3 right;
    if (y != 1.0f)
        right = NormalizeInline(Cross(up, viewDirection));
    else
        right = Vector3(1.0f, 0.0f, 0.0f);
    upDirection = Cross(viewDirection, right);
    projectionChangeFrames = Owner()->frameModulus + 1;
    return 1;
}

int Camera::SetWorldMatrix(const Matrix4* value)
{
    worldMatrix = *value;
    return 1;
}

int Camera::SetViewMatrix(const Matrix4* value)
{
    viewMatrix = *value;
    return 1;
}

int Camera::SetProjectionMatrix(const Matrix4* value)
{
    projectionMatrix = *value;
    return 1;
}

// Rebuilds the view and projection matrices from the camera frame, the field
// of view (in degrees) and the viewport, then the screen matrices (the
// viewport-scaled projection and its product with the view) and the focal
// length.
//! codegen: the radian field of view cast to float -> CAMERA.md#updatematrices
void Camera::UpdateMatrices()
{
    viewMatrix = ViewMatrix(eyePosition, viewDirection, upDirection, roll);
    projectionMatrix = ProjectionMatrix(nearPlane, farPlane, (float)(fieldOfView * 0.017453290f),
                                        (float)viewport[2] / viewport[3]);
    Matrix4 viewportScale = IdentityMatrix();
    viewportScale(0, 0) = 0.5f;
    viewportScale(1, 1) = -0.5f;
    viewportScale(3, 0) = 0.5f;
    viewportScale(3, 1) = 0.5f;
    screenMatrix[1] = MatrixMult(viewportScale, projectionMatrix);
    screenMatrix[0] = MatrixMult(screenMatrix[1], viewMatrix);
    focalLength = (float)viewport[2] * 0.5f / (float)tan((float)(fieldOfView * 0.5f) * 0.017453290f);
}

// Closes the camera's file, if it has one.
Camera::~Camera()
{
    if (file)
        fclose(file);
}

// Both call the GameObject version and mark the projection for refresh;
// Enable first makes this the owner's camera.
void Camera::Enable()
{
    GameObject::Enable();
    Owner()->SetCamera(this);
    projectionChangeFrames = Owner()->frameModulus + 1;
}

int Camera::OnActivate()
{
    GameObject::OnActivate();
    projectionChangeFrames = Owner()->frameModulus + 1;
    return 1;
}

//! retail-quirk: an override that only calls GameObject's -> CAMERA.md#disable
void Camera::Disable()
{
    GameObject::Disable();
}

// When nothing else handled the press, Print Screen takes a screenshot.
int Camera::OnControlPress(ControlEvent* event, InputButtonState* entry)
{
    if (!GameObject::OnControlPress(event, entry)) {
        if (TestInputEvent(DIK_SYSRQ, 0, event, kModifierNone)) {
            TakeScreenshot();
            return 1;
        }
    }
    return 0;
}

// The width is converted as unsigned and the height compared, unsigned,
// with targetHeight.
int Camera::SetViewportWidth(int x, int width, int absolute)
{
    if (absolute) {
        viewport[0] = x;
        viewport[2] = width;
    } else {
        viewport[0] += x;
        viewport[2] += width;
    }
    viewport[3] = (int)((float)viewport[2] * heightWidthRatio);
    if (viewport[3] > (unsigned int)targetHeight)
        viewport[3] = targetHeight;
    viewport[1] = (targetHeight - viewport[3]) >> 1;
    viewportClearFrames = projectionChangeFrames = Owner()->frameModulus + 1;
    return Owner()->SetViewport(viewport) != 0;
}

//! codegen: the width stored before y -> CAMERA.md#setviewport
int Camera::SetViewport(int x, int y, int width, int height)
{
    viewport[0] = x;
    viewport[2] = width;
    viewport[1] = y;
    viewport[3] = height;
    if (viewport[2] > (unsigned int)targetWidth)
        viewport[2] = targetWidth;
    if (viewport[3] > (unsigned int)targetHeight)
        viewport[3] = targetHeight;
    viewportClearFrames = projectionChangeFrames = Owner()->frameModulus + 1;
    return Owner()->SetViewport(viewport) != 0;
}

void Camera::GetViewportRect(CameraRect* rect)
{
    rect->left = viewport[0];
    rect->right = viewport[0] + viewport[2];
    rect->top = viewport[1];
    rect->bottom = viewport[1] + viewport[3];
}

// The zero vector and the three unit axes; nothing in this file reads them.
//! codegen: these four at the end, where retail initialises them -> CAMERA.md#the-vector-constants
static const Vector3 kVec3Zero = Vector3(0.0f, 0.0f, 0.0f);
static const Vector3 kVec3XAxis = Vector3(1.0f, 0.0f, 0.0f);
static const Vector3 kVec3YAxis = Vector3(0.0f, 1.0f, 0.0f);
static const Vector3 kVec3ZAxis = Vector3(0.0f, 0.0f, 1.0f);
