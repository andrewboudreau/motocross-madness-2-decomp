// GUIManager.h
//
// The menu system: the GUI manager and its users (GUIManagerCore.h), their
// cursors, tool tips and input devices, the dialog container, and the
// DirectDraw and fog types the GUI draws with.
#ifndef GUI_MANAGER_H
#define GUI_MANAGER_H

#include <windows.h>

#include "ContainerList.h"
#include "ControlInterface.h"
#include "GameCursor.h"
#include "GameObject.h"
#include "GameObjectIterator.h"
#include "GroundFogableObject.h"
#include "RenderTarget.h"
#include "UIDialog.h"

class BackgroundImage;
class DebugOverlay;
class GUIInputDevice;
class GUIManager;
class GUIUser;
class InputDevice;
class Palette8;
class PCTextureMap;
class SoundGroup;
class TextureMapManager;

// The window clipper, IDirectDrawClipper as the GUI calls it: DirectDraw's
// CreateClipper makes it and the primary surface's SetClipper takes it.
struct GuiDirectDrawClipper {
    virtual long __stdcall QueryInterface();
    virtual long __stdcall AddRef();
    virtual long __stdcall Release();                          // Release
    virtual long __stdcall GetClipList();
    virtual long __stdcall GetHWnd();
    virtual long __stdcall Initialize();
    virtual long __stdcall IsClipListChanged();
    virtual long __stdcall SetClipList(void* clipList, unsigned long flags); // SetClipList
    virtual long __stdcall SetHWnd(unsigned long flags, void* window);   // SetHWnd
};

// DirectDraw and the primary surface, with the two methods
// EnableWindowClipper calls on them (RenderInterfaces.h declares those
// without arguments).
struct GuiDirectDraw {
    virtual long __stdcall QueryInterface();
    virtual long __stdcall AddRef();
    virtual long __stdcall Release();
    virtual long __stdcall Compact();
    virtual long __stdcall CreateClipper(unsigned long flags, GuiDirectDrawClipper** clipper,
                                          void* outer);              // CreateClipper
};

struct GuiDirectDrawSurface {
    virtual long __stdcall QueryInterface();
    virtual long __stdcall AddRef();
    virtual long __stdcall Release();
    virtual long __stdcall AddAttachedSurface();
    virtual long __stdcall AddOverlayDirtyRect();
    virtual long __stdcall Blt();
    virtual long __stdcall BltBatch();
    virtual long __stdcall BltFast();
    virtual long __stdcall DeleteAttachedSurface();
    virtual long __stdcall EnumAttachedSurfaces();
    virtual long __stdcall EnumOverlayZOrders();
    virtual long __stdcall Flip();
    virtual long __stdcall GetAttachedSurface();
    virtual long __stdcall GetBltStatus();
    virtual long __stdcall GetCaps();
    virtual long __stdcall GetClipper();
    virtual long __stdcall GetColorKey();
    virtual long __stdcall GetDC();
    virtual long __stdcall GetFlipStatus();
    virtual long __stdcall GetOverlayPosition();
    virtual long __stdcall GetPalette();
    virtual long __stdcall GetPixelFormat();
    virtual long __stdcall GetSurfaceDesc();
    virtual long __stdcall Initialize();
    virtual long __stdcall IsLost();
    virtual long __stdcall Lock();
    virtual long __stdcall ReleaseDC();
    virtual long __stdcall Restore();
    virtual long __stdcall SetClipper(GuiDirectDrawClipper* clipper); // SetClipper
};

// The ground fog, which FogVertices finds among the game's objects by its
// class name "GroundFog". It is a GameObject; only the members FogVertices
// reads are declared.
struct GroundFog {
    unsigned char field_0x00[0x18];
    RenderTarget* renderContext;              // GameObject's render target
    unsigned char field_0x1c[0x30 - 0x1c];
    float planeHeight;                        // fog plane height (compared with each vertex's y)
    float depthLimit;
    int alphaLimit;
    unsigned char field_0x3c[0x40 - 0x3c];
    float density;
};

// A lit vertex (the D3DLVERTEX layout): position, colour, specular.
struct GroundFogVertex {
    float x;
    float y;
    float z;
    unsigned long reserved;
    unsigned long color;
    unsigned long specular;
    float tu;
    float tv;
};

// A user's cursor, which can play an animation.
class GUICursor : public GameCursor {
public:
    explicit GUICursor(int flags);
    virtual ~GUICursor();
    virtual int RenderPost3D();
    void SetAnimation(UIAnim* animation);

    UIAnim* cursorAnimation;  // SetAnimation; advanced by RenderPost3D
};

// The parent of the shown dialogs.
class UIDlgContainer : public GameObject {
public:
    UIDlgContainer() : GameObject(1) {}
    virtual ~UIDlgContainer();
};

// A user's tool tip: text rendered into a texture and shown near the
// pointer after a delay.
class ToolTip : public GameObject {
public:
    explicit ToolTip(int flags);
    virtual ~ToolTip();
    virtual int Tick(float frameTime);
    virtual int RenderPost3D();

    ToolTip* Create(void* target, GUIManager* gui);
    void ShowControlToolTip(UIControl* control); // control's text at the pointer or below it
    // Shows `text` near `position` for `time` seconds.
    void ShowText(const char* text, int* position, float time);

    GUIManager* tipGui;
    PCTextureMap* textTexture;                // the rendered text
    int backgroundRegion;                     // background region, -1 when none
    int restoreFrames;                        // frames left to restore
    CameraRect screenArea;
    RECT textArea;                            // text area
    int enabled;                              // enabled
    float showDelay;                          // seconds left before showing
    int shown;
};

// Binds a pointer position to an input device through two control
// bindings.
class GUIInputDevice : public GameObject {
public:
    GUIInputDevice();
    virtual ~GUIInputDevice();
    virtual int Tick(float frameTime);
    virtual int AttachRenderContext(void* context);

    // Binds to `device` within [minX, maxX] x [minY, maxY]
    // (all 0: the target's size).
    GUIInputDevice* Bind(void* target, InputDevice* device, float minX, float maxX,
                         float minY, float maxY);
    void Rebind();             // rebinds at the current position

    ControlBinding bindingX;           // x
    ControlBinding bindingY;           // y
    POINT pointerPosition;                    // position
    InputDevice* inputDevice;
    float rangeMinX;                          // minimum x
    float rangeMaxX;                          // maximum x
    float rangeMinY;                          // minimum y
    float rangeMaxY;                          // maximum y
    GUIUser* ownerUser;                       // owning user
};

#include "GUIManagerCore.h"

#include "HiResMeter.h"

#endif
