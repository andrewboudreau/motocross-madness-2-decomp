#ifndef OBJECT_PICKER_H
#define OBJECT_PICKER_H

#include "GameObject.h"
#include "MatrixUtil.h"

// Reconstruction of part of ObjectPicker.cpp (code from 0x004b01c0, after
// Nulls.cpp; see docs/ORIGINAL_UNITS.md). Evidence and the
// per-function table are in docs/OBJECTPICKER.md.
//
// Confirmed (RTTI): ObjectPicker : GameObject, single non-virtual
// inheritance; vtable 0x0055550c (COL 0x0055dad0), overriding only slot 0
// (deleting destructor 0x004b01f0).

class GameCursor;
class TextureMapManager;
struct ControlBinding;

// Use the complete shared collision class: size 0xb8, QuadTreeObject at +0,
// GraphicsTest/GameObject at +0xc. The probe accesses +0x68 and +0x88.
#include "CollisionObject.h"

class ObjectPicker : public GameObject {
public:
    explicit ObjectPicker(int flags);
    virtual ~ObjectPicker();              // 0x004b0730 (deleting wrapper 0x004b01f0)

    // Picks at the cursor's position (y counted from the bottom
    // of the render target).
    int PickAtCursor();
    int PickAt(int x, int y); // picks at (x, y)
    // Builds the pick ray and the cursor (unless `cursor` is
    // given); deletes itself and returns 0 when there is no cursor.
    ObjectPicker* Create(void* target, TextureMapManager* textures, CollisionCallback callback,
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
