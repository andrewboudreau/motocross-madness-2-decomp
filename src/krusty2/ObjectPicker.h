// ObjectPicker.h
//
// ObjectPicker finds what lies under a point of the screen: it casts a ray
// from the camera through the point, the cursor's by default, and returns
// the collision object the ray hits.
#ifndef OBJECT_PICKER_H
#define OBJECT_PICKER_H

#include "GameObject.h"
#include "MatrixUtil.h"

class GameCursor;
class TextureMapManager;
struct ControlBinding;

// The pick ray is a complete CollisionObject.
#include "CollisionObject.h"

class ObjectPicker : public GameObject {
public:
    explicit ObjectPicker(int flags);
    virtual ~ObjectPicker();

    // Picks at the cursor's position (y counted from the bottom
    // of the render target).
    int PickAtCursor();
    int PickAt(int x, int y); // picks at (x, y)
    // Builds the pick ray and the cursor (unless `cursor` is
    // given); deletes itself and returns 0 when there is no cursor.
    ObjectPicker* Create(RenderTarget* target, TextureMapManager* textures, CollisionCallback callback,
                                        GameCursor* cursor);

    int pickedObject;                         // the CollisionObject PickerHitCallback stores; PickAt returns it on a hit
    CollisionObject* pickRay;                 // pick ray
    GameCursor* pickCursor;                   // the caller's cursor or the bound cursor.tga GameCursor; PickAtCursor reads its CursorPosition
    int lastPickX;                            // last picked x
    int lastPickY;                            // last picked y
    ControlBinding* cursorBindingX;    // cursor x binding
    ControlBinding* cursorBindingY;    // cursor y binding
};

#endif
