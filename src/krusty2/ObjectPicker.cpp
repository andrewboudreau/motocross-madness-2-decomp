// ObjectPicker.cpp
//
// Picking: the ray from the camera through a point of the screen and the
// collision object it hits.
#include "ObjectPicker.h"

#include "Camera.h"
#include "ControlInterface.h"
#include "DebugAlloc.h"
#include "GUIManager.h"
#include "MouseDevice.h"
#include "RenderTarget.h"
#include "TrackGame.h"

static const Vector3 kVec3Zero = Vector3(0.0f, 0.0f, 0.0f);
static const Vector3 kVec3XAxis = Vector3(1.0f, 0.0f, 0.0f);
static const Vector3 kVec3YAxis = Vector3(0.0f, 1.0f, 0.0f);
static const Vector3 kVec3ZAxis = Vector3(0.0f, 0.0f, 1.0f);

float FastInvSqrt(float x);

ObjectPicker::ObjectPicker(int flags) : GameObject(flags)
{
    pickCursor = NULL;
    lastPickX = 0;
    lastPickY = 0;
    cursorBindingX = NULL;
    cursorBindingY = NULL;
}

ObjectPicker* ObjectPicker::Create(void* target, TextureMapManager* textures,
                                                  CollisionCallback callback, GameCursor* cursor)
{
    Vector3 segment[2];

    GameObject::SetRenderContext(target);
    pickRay = new(__FILE__, 36) CollisionObject(1);
    pickRay->Configure(target, 1, 1, 1);
    segment[0] = Vector3(0.0f, 0.0f, 0.0f);
    segment[1] = Vector3(0.0f, 0.0f, 0.0f);
    pickRay->SetMeshShape(1, segment);
    pickRay->onHitCallback = callback;
    pickRay->ignoreVegetation = 1;
    AppendChild(pickRay, -1);
    if (cursor) {
        pickCursor = cursor;
    } else {
        cursorBindingX = new(__FILE__, 59)
            ControlBinding(0.0f, (float)((RenderTarget*)renderContext)->currentCamera->targetWidth,
                                  0.0f, g_TrackGame->controlInterface->NextBindingId(), 0, 0.1f);
        cursorBindingY = new(__FILE__, 60)
            ControlBinding(0.0f, (float)((RenderTarget*)renderContext)->currentCamera->targetHeight,
                                  0.0f, g_TrackGame->controlInterface->NextBindingId(), 1, 0.1f);
        if (g_TrackGame->controlInterface->mouse) {
            g_TrackGame->controlInterface->mouse->AttachBinding(cursorBindingX);
            g_TrackGame->controlInterface->mouse->AttachBinding(cursorBindingY);
        }
        pickCursor = (GameCursor*)(new(__FILE__, 66) GameCursor(1))
                         ->CreateBound(renderContext, cursorBindingX, cursorBindingY, "cursor.tga", textures, NULL, NULL, NULL);
        AppendChild(pickCursor, -1);
    }
    if (!pickCursor) {
        delete this;
        return NULL;
    }
    return this;
}

int ObjectPicker::PickAtCursor()
{
    CursorPixelPosition position = pickCursor->CursorPosition();

    return PickAt(position.x, ((RenderTarget*)renderContext)->targetHeight - position.y - 1);
}

int ObjectPicker::PickAt(int x, int y)
{
    Camera* camera;
    Vector3 direction;
    Vector3 position;
    Vector3 segment[2];
    float u;
    float v;
    float w;
    float length;

    lastPickX = x;
    lastPickY = y;
    camera = ((RenderTarget*)renderContext)->currentCamera;
    position = camera->eyePosition;
    u = (float)x - camera->viewport[0] - camera->viewport[2] / 2;
    v = (float)y - (((RenderTarget*)renderContext)->targetHeight - camera->viewport[1] - camera->viewport[3]) -
        camera->viewport[3] / 2;
    w = camera->focalLength;
    direction.x = u * camera->viewMatrix.m[0][0] + v * camera->viewMatrix.m[0][1] + w * camera->viewMatrix.m[0][2] +
                  camera->viewMatrix.m[0][3];
    direction.y = u * camera->viewMatrix.m[1][0] + v * camera->viewMatrix.m[1][1] + w * camera->viewMatrix.m[1][2] +
                  camera->viewMatrix.m[1][3];
    direction.z = u * camera->viewMatrix.m[2][0] + v * camera->viewMatrix.m[2][1] + w * camera->viewMatrix.m[2][2] +
                  camera->viewMatrix.m[2][3];
    length = direction.z * direction.z + (direction.x * direction.x + direction.y * direction.y);
    if (length == 0.0f) {
        direction = kVec3Zero;
    } else {
        length = FastInvSqrt(length);
        direction.x *= length;
        direction.y *= length;
        direction.z *= length;
    }
    direction.x *= 800.0f;
    direction.y *= 800.0f;
    direction.z *= 800.0f;
    direction += position;
    segment[0] = position;
    segment[1] = direction;
    pickRay->SetMeshShape(1, segment);
    pickRay->UpdatePlacement();
    if (pickRay->QueryCollisions())
        return pickedObject;
    return 0;
}

ObjectPicker::~ObjectPicker()
{
    if (cursorBindingX)
        delete cursorBindingX;
    if (cursorBindingY)
        delete cursorBindingY;
}
