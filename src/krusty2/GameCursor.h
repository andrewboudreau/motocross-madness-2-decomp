// GameCursor.h
//
// The mouse cursor of cursor.cpp: an image drawn over the screen at the
// mouse's position, or where two control bindings put it.
#ifndef GAME_CURSOR_H
#define GAME_CURSOR_H

#include "GameObject.h"

class BackgroundImage;
class Palette8;
class PCTextureMap;
class TextureMapManager;
struct ControlBinding;

// A cursor position in pixels, as CursorPosition returns it.
struct CursorPixelPosition {
    int x;
    int y;
};

// The cursor: a TGA image drawn over the screen, through the background
// image's saved region when there is one. GUICursor derives from it.
class GameCursor : public GameObject {
public:
    explicit GameCursor(int flags);
    virtual ~GameCursor();                    // releases the image and the background region
    // Moves the cursor to the bindings' (or the mouse's)
    // position and draws it.
    virtual int RenderPost3D();
    // An input-driven cursor following the two bindings.
    GameObject* CreateBound(RenderTarget* target, ControlBinding* x, ControlBinding* y,
                                      const char* image, TextureMapManager* textures,
                                      BackgroundImage* background, void* palette, Palette8* palette8);
    // A cursor without bindings.
    GameObject* Create(RenderTarget* target, const char* image, TextureMapManager* textures,
                                      BackgroundImage* background, void* palette, Palette8* palette8);
    // Loads `image` into a new cursorTexture; 0 on failure.
    int LoadCursorTexture(const char* image, TextureMapManager* textures, void* palette,
                              Palette8* palette8);
    // The bindings' values (or the mouse's screen position) plus the hot
    // spot offset.
    CursorPixelPosition CursorPosition();

    int hotSpotX;                             // hot spot offset
    int hotSpotY;
    PCTextureMap* cursorTexture;              // image
    int currentFrame;                         // current frame (a PCTextureMap*), 0: the image
    ControlBinding* bindingX;          // x
    ControlBinding* bindingY;          // y
    BackgroundImage* backgroundImage;
    int backgroundRegion;                     // background region, -1 when none
    int redrawFrames;
    float drawScale;                          // scale of the destination's far corner (1.0)
    int cursorX;                              // position, clamped to the target
    int cursorY;
};

#endif
