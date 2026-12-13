// GUIManagerCore.h
//
// The GUI manager and its users, the part of the menu system the rest of
// the game uses; GUIManager.h adds the cursors, tool tips, input devices
// and drawing types.
#ifndef GUI_MANAGER_CORE_H
#define GUI_MANAGER_CORE_H

#include "GameObject.h"
#include "ContainerList.h"
#include "UIDialog.h"

class GUIManager;
class GUIInputDevice;
class GUICursor;
class ToolTip;
class InputDevice;
class Palette8;
class BackgroundImage;
class TextureMapManager;
class PCTextureMap;
class UIAnim;
struct GuiDirectDrawClipper;

// One of GUIManager's four users: a cursor, a tool tip and the input
// devices it accepts.
class GUIUser : public GameObject {
public:
    GUIUser();
    virtual ~GUIUser();
    virtual int Tick(float frameTime);
    virtual int RenderPost3D();

    void UpdateFocus(int force);              // applies the pending focus or hover
    GUIUser* Create(RenderTarget* target, GUIManager* gui); // base create, GUI and tool tip
    void CreateToolTip(RenderTarget* target, GUIManager* gui); // new tool tip
    void ReleaseToolTip();                    // releases the tool tip
    // Make `control` the pending hover (focus also sets hover), unless the
    // pending one is a drop-down list ("UIDDL"); `update` applies it at once
    // through UpdateFocus.
    int RequestHover(UIControl* control, UIControl** previous, int update);
    int RequestFocus(UIControl* control, UIControl** previous, int update);
    int SetHoverControl(UIControl* control, UIControl** previous); // sets hoverControl
    int MoveFocus(UIControl* control, UIControl** previous); // moves the focus
    void EnableImeInput(int enable);   // input method editor on/off
    int ClearFocus(UIControl** previous); // drops the focus, returning it
    int AcceptDevice(GUIInputDevice* device); // accepts a device
    void AcceptKeyboardAndJoysticks();             // accepts the keyboard and joysticks
    void ForgetDevices();             // forgets every device
    void CreateCursor(const char* image, int visible); // creates the cursor
    void SetCursorAnimation(UIAnim* animation); // default when null
    void RecreateCursor(const char* image, int redraw); // recreates the cursor
    void ReleaseCursor();             // releases the cursor
    int SetPointerDevice(GUIInputDevice* device); // sets the pointer device
    int UsesDevice(InputDevice* device);      // pointer or accepted device (1 without a pointer)
    int UsesEventDevice(ControlEvent* event); // UsesDevice for the event's device
    GUIInputDevice* FindDevice(InputDevice* device); // its GUIInputDevice
    GUIInputDevice* FindEventDevice(ControlEvent* event); // FindDevice for the event's device
    GUIInputDevice* GetAcceptedDevice(int index);

    GUIInputDevice* pointerDevice;            // pointer device
    GUICursor* userCursor;
    int pointerX;                             // pointer position, copied from the pointer device by RenderPost3D
    int pointerY;
    int controlDown[32];                      // UIDialog's OnControlPress sets a control's flag, OnControlRelease clears it
    GUIManager* userGui;
    ToolTip* userToolTip;
    int keepAnimationPhase;                   // SetCursorAnimation carries the frame, direction and step time over to the new animation when set; the constructor clears it
    char cursorImage[0x80];                   // cursor image ("cursor.tga")
    char waitImage[0x80];                     // wait image ("wait.tga")
    UIAnim* cursorAnimation;
    UIControl* pendingHoverControl;   // set by RequestHover and RequestFocus; UpdateFocus passes it to SetHoverControl
    UIControl* pendingFocusControl;   // set by RequestFocus; UpdateFocus passes it to MoveFocus
    UIControl* focusControl;          // focus
    UIControl* hoverControl;          // set by SetHoverControl and MoveFocus
    int field_0x1dc;
    ContainerList<GUIInputDevice*> acceptedDevices; // accepted devices
};

// The menu system: the dialogs, the background and screen grab, the tool
// tip font, the cursors and up to four users. KrustyUI keeps one (gui); the
// compatibility names in KrustyUI.h alias this type.
class GUIManager : public GameObject {
public:
    explicit GUIManager(int flags);
    virtual ~GUIManager();
    virtual int Tick(float frameTime);
    virtual int RenderPre3D();
    virtual int RenderPost3D();
    virtual int OnControlRelease(ControlEvent* event, InputButtonState* entry);
    virtual int OnControlPress(ControlEvent* event, InputButtonState* entry);

    // Sets the GUI up (KrustyUI::Create passes its target, the display's
    // palette, the textures, 0, 0, 0, "Arial", 15, "ui\\cursor.tga" and a
    // callback).
    GUIManager* SetUp(RenderTarget* target, Palette8* palette, TextureMapManager* textures,
                      BackgroundImage* background, int startSound, SoundGroup* sound,
                      const char* font, short fontSize, const char* cursor,
                      int callback);
    // Shows `dialog`; `area` and `name` go to UIDialog::Create.
    UIDialog* ShowDialog(UIDialog* dialog, int menu, int flags, CameraRect* area,
                         UIDialog* parent, int initParam, const char* name, int wait);
    // Adds a shown dialog to its container.
    void AttachDialog(UIDialog* dialog, int initParam, int wait);
    int OpenDialogResource(const char* resource); // opens a dialog resource
    void CloseDialogResource();             // closes it
    void SetDialogDirectory(const char* directory);
    UIDialog* FindInputDialog();      // the dialog taking input
    Sound* FindSectionObject(const char* name); // the opened dialog's section object
    int SwapModalDialog(int dialog);     // sets modalDialog, returns the old value
    void CreateBackground();                  // creates the background
    void ReleaseBackground();             // releases it
    void GrabBackground(int dim);      // grabs the screen as the background
    void ReleaseBackgroundGrab();             // releases the grab
    void SetGuiPalette(Palette8* palette);
    // Copies the screen (or `rect`) into a new texture, halving
    // its brightness when `dim`.
    PCTextureMap* CopyScreenToTexture(int dim, CameraRect* rect);
    int IsPaletteLocked();
    void RedrawFrame();             // redraws a frame
    GUIUser* GetUser(int index);              // user `index` (0 past 3)
    void SetWaitCursorImage(const char* image);
    void CreateCursors(const char* image, int visible);
    void RecreateCursors(const char* image, int redraw);
    void ShowCursors(int show);               // enables or disables each user's cursor
    void ReleaseCursors();             // releases the cursors
    void SetToolTipFont(const char* font);
    // A `width` x `height` texture filled with `color`.
    PCTextureMap* CreateFilledTexture(int width, int height, unsigned long color);
    // Creates (CreateClipper) and attaches (SetClipper, SetHWnd
    // with the game window) or detaches the primary surface's clipper.
    int EnableWindowClipper(int enable);
    void OnPaletteChanged();             // does nothing

    int modalDialog;                          // the newest modal UIDialog (SwapModalDialog)
    UIDialog* openedDialog;           // dialog opened by OpenDialogResource
    Palette8* guiPalette;
    Palette8* setupPalette;                   // SetUp's palette
    BackgroundImage* guiBackground;
    BackgroundImage* redrawBackground;        // redrawn when waitFrames runs out
    SoundGroup* guiSoundGroup;
    int ownsBackground;                       // owns guiBackground
    int ownsSoundGroup;                       // owns guiSoundGroup
    char dialogFontName[0x80];                // dialog font
    short dialogFontSize;                     // dialog font size
    int setupCallback;                        // SetUp's last argument
    TextureMapManager* guiTextures;
    PCTextureMap* screenGrab;                 // screen grab
    int drawGrabFirst;                        // draw the grab before the children
    int grabRegion;
    int grabCopyFrames;                       // the screen grab's full-copy frames left (BackgroundImage::DrawImage `frames`)
    int uiAnimations;                         // ChkUIAnims (OptionProcs.cpp); KrustyUI::Create copies TrackGame's mode.uiAnimations; handed to each dialog's animatesControls
    char dialogDirectory[0x100];              // dialog directory
    int paletteChanged;                       // set by SetGuiPalette; Tick clears it
    int waitFrames;                           // frames to wait
    int paletteLocked;                        // set, 8-bit dialogs keep the GUI palette (no PaletteFile, no restore)
    void* toolTipFont;                        // tool tip font (HFONT)
    char cursorImage[0x80];                   // cursor image
    char waitCursorImage[0x80];               // wait cursor image
    unsigned char field_0x300[0x304 - 0x300];
    int field_0x304;
    GUIInputDevice* mouseDevice;              // mouse
    GUIInputDevice* keyboardDevice;           // keyboard
    GUIInputDevice* joystickDevices[8];       // joysticks
    GUIUser* users[4];
    int userCount;                            // users
    GameObject* dialogContainer;              // the UIDlgContainer
    void* languageModule;                     // "uilang.dll" module
    int soundVolume;                          // the UI sounds' volume: (uiVolume - 100) * 25 - 200, or -10200 with UI sounds off (OptionProcs.cpp)
    char toolTipFontFace[0x80];               // tool tip font face
    int fontSizeOffset;                       // a float added to the dialog and control font heights (UIDialog::ReadDialogResource); string 0xfed (KrustyUI)
    int toolTipBold;                          // bold
    int toolTipItalic;                        // italic
    GuiDirectDrawClipper* windowClipper;
};

#endif
