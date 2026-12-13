// UIDialog.h
//
// A dialog: the controls, images and sounds built from a .dtm resource,
// shown by the GUI manager, and the procedure that handles its events.
// Also the transition, first intro and exit screens.
#ifndef UI_DIALOG_H
#define UI_DIALOG_H

#include "CameraRect.h"
#include "ContainerList.h"
#include "GameObject.h"

class UIControl;
class UIAnim;
class UIListBox;
class UITimer;
class Sound;
class SoundGroup;
class GUIManager;
class GUIUser;
class BackgroundImage;
class PCTextureMap;
class FileStream;
struct DialogEvent;

// One .dtm section of a dialog: its name and the control, image or sound
// built for it (UIDialog::FindSectionObject).
struct DialogSection {
    char sectionName[0x34];
    Sound* sectionObject;                     // (typed as the sound case)
    int sectionKind;                          // 0 Set_Info, 1 Set_Anim, 2 Set_Sound, 3 Set_Default, 4 Set_Control (the ReadDialogResource passes switch on it)
};

// A dialog built from a .dtm resource (gameui.cpp).
class UIDialog : public GameObject {
public:
    UIDialog(int flags, const char* resource);
    virtual ~UIDialog();
    // The control whose .dtm section is `name` ("LstProfiles",
    // "ButLeft", ...), of control type `type` when nonzero.
    UIControl* FindControl(const char* name, int type);

    virtual int Release();                    // gameui.cpp

    // The GameObject methods it overrides.
    virtual int Tick(float frameTime);        // UIDialogTick.cpp
    virtual int RenderPre3D();                // dlgprocs.cpp
    virtual int Render3D();       // gameui.cpp
    virtual int RenderPost3D();               // gameui.cpp
    virtual int OnControlRelease(ControlEvent* event, InputButtonState* entry);     // dlgprocs.cpp
    virtual int OnControlPress(ControlEvent* event, InputButtonState* entry);       // SelectGamePicProcs.cpp

    // The dialog's own virtual methods (gameui.cpp).
    // Creates the controls from the resource; this, or 0 when it fails.
    virtual UIDialog* Create(RenderTarget* target, CameraRect* area, int menu, int flags,
                                           SoundGroup* sound, void* textures, const char* directory,
                                           UIDialog* parent, BackgroundImage* background,
                                           const char* font, int fontSize, GUIManager* gui,
                                           GUIUser* user, const char* name);
    virtual void SendInitEvent(int initParam); // a kDialogInit event carrying it
    virtual void HandleEvent(DialogEvent* event); // the dialog's procedure (controls report events here)
    virtual void UnknownVirtualSlot30();
    // UpdateBoundValues calls it after the controls'
    // SyncBoundValue; 1 stores the dialog's settings, 0 shows them.
    virtual void SyncValues(int value);

    void UpdateBoundValues(int value);        // SyncBoundValue on every bound control, then SyncValues
    // The object (a control, image or sound) built for the .dtm
    // section `name`, else the GUI's (the control loader resolves "SoundNorm",
    // "FXAnimIn" and "Anchor" references through it).
    Sound* FindSectionObject(const char* name);
    // A UITimer `id` running every `time` ms; it tells `control`
    // (its HandleTimer) or, when 0, sends the dialog a kDialogTimer event.
    void AddTimer(int id, int time, int control);
    void RemoveTimers(int id);                // removes the timers `id`
    void EnableGroup(int group, int enable);  // SetEnabled on the controls of "GroupId" `group`
    void ShowGroup(int group, int show);      // Show on the controls of "GroupId" `group`
    void EndDialog(int result);               // stores `result` in dialogResult and starts closing
    void NotifyParent(int code, int kind);    // sends the parent dialog an event
    int RequestHover(UIControl* control, int previous, int update);
    GameObject* AddControl(GameObject* control, int group, int region);

    // gameui.cpp.
    UIControl* SetupControl(UIControl* control, int group, int region);
    void SetShown(int shown);
    void EndControlDraw(void* dc);            // restores the font and releases `dc`
    int LoadDialogResource(const char* name); // the .dtm `name` from the resource manager
    int ReadDialogResource(void* stream, int offset);
    // TextOutA, with a shadow one pixel up and left when `shadow`.
    void DrawShadowText(void* dc, int x, int y, const char* text, int length,
                        unsigned int color, int shadow, unsigned int shadowColor);
    // The same with colored runs (`runs` ends with a null text).
    void DrawTextRuns(void* dc, int x, int y, const char* text, int length,
                      struct UITextRun* runs, unsigned int color, int shadow,
                      unsigned int shadowColor);
    // Aligns the text in `rect` by `flags` and draws it.
    void DrawAlignedText(void* dc, CameraRect* rect, const char* text, int length,
                         unsigned int color, int height, struct UITextRun* runs, int shadow,
                         unsigned int shadowColor, int flags, int transparent,
                         UIControl* control);
    // Draws `control`'s text inside its margins.
    void DrawControlText(void* dc, UIControl* control, int transparent);
    // A DC for drawing `control` inside `rect`, with its font and clip region.
    int BeginControlDraw(void** dc, CameraRect* rect, int* more, UIControl* control);
    // Whether `position` is in a double-byte character of `text`.
    int IsInDoubleByteCharacter(const char* text, const char* position, int length);
    void UpdatePointerHover();
    void RemoveTimer(void* timer);            // removes `timer`
    void AbortWithoutNotify();
    // Stores popupAlignment; the loader passes a popup's "DlgAlignV"
    // (TOP 8, BOTTOM 0x20, else 0x10) or'd with "DlgAlignH" (RIGHT 4, LEFT 1,
    // else 2); see ReadDialogResource in gameui.cpp.
    void SetPopupAlignment(int alignment);
    void SetBackground(void* background); // the background, also for its parents
    void SetModalPause(int pause, int dim, CameraRect* rect);
    void GrabBackground(int dim, CameraRect* rect); // grabs the screen behind it
    void ReleaseBackgroundGrab();             // releases the grab
    // Splits `text` into lines for a control; returns 0 when it fits on one.
    char* SplitTextLines(char* text, unsigned int color, void* font, void* table, int* size);

    // The render target, as the controls read it.
    RenderTarget* GetRenderContext() { return renderContext; }

    UIDialog* parentDialog;                   // parent dialog
    GUIManager* guiManager;
    GUIUser* guiUser;
    char resourceName[0x80];                  // the dialog resource's name
    FileStream* resourceArchive;    // its archive (Create)
    int isShown;
    int field_0xc0;
    int openingMenu;                          // the menu id it was shown for (GUIManager::ShowDialog's `menu`)
    int animatesControls;                     // animates its controls
    void (*eventProc)(DialogEvent* event); // the procedure HandleEvent calls
    void (*syncProc)(UIDialog* dialog, int value); // called by SyncValues
    void (*field_0xd4)();                     // UnknownVirtualSlot30 calls it
    void* dialogFont;
    int dialogFontHeight;
    char dialogFontFace[0x108 - 0xe0];
    int dialogFontBold;                       // FW_BOLD for the dialog font (GUIManager.cpp)
    int dialogFontItalic;                     // the dialog font's italic flag (ReadDialogResource)
    BackgroundImage* dialogBackground;
    SoundGroup* soundGroup;
    unsigned int textColors[10];              // the text colors "~0".."~9" select
    void* dialogPalette;
    int showFlags;                            // GUIManager::ShowDialog stores its flags (2/4 modal, 8 dim, 0x10 grab the screen) after a successful load; 1 makes AttachDialog add it beside the parent's controls
    int isModal;                              // flags & 6: takes the input first (GUIManager::FindInputDialog)
    int previousModalDialog;                  // GUIManager::SwapModalDialog's previous value, restored on close
    int field_0x150;
    int notifyParentOnClose;                  // the destructor notifies the parent (AbortWithoutNotify clears it)
    int scaleToScreen;                        // scales to the screen (not "NoScale")
    int isPopup;                              // "Popup"
    CameraRect screenArea;
    int popupAlignment;                       // a popup's alignment ("DlgAlignV" | "DlgAlignH"); 9 otherwise
    int screenWidth;                          // "ScreenWidth"; where controls slide in from (x)
    int screenHeight;                         // "ScreenHeight"; (y)
    int dialogResult;
    int field_0x180;                          // 7 by default
    int field_0x184;
    int field_0x188;
    UIAnim* imageTable[500];                  // the "Set_Anim" sections' images
    UIAnim* cursorAnimation;  // the cursor over it
    Sound* soundTable[20];                    // the "Set_Sound" sections' sounds
    int imageCount;
    int soundCount;
    PCTextureMap* parentBackground;           // the parent's background image ("BackgroundFile")
    UIListBox* sortingList;                   // the list box being sorted
    float lastFrameTime;
    float scaleX;                             // horizontal scale
    float scaleY;                             // vertical scale
    DialogSection sectionTable[500];
    int sectionCount;
    void* drawClipRegion;                     // the clip region of a control draw
    void* previousFont;                       // the font a control draw replaced
    int field_0x7f08;
    int ownsPalette;                          // owns dialogPalette
    int ownsBackground;                       // has its own background image
    int field_0x7f14;
    int controlsPost3D;                       // 1 by default; copied to the controls' post3D
    int joystickCentred;                      // the joystick is centred
    void* dialogTextures;
    ContainerList<UITimer*> timerList;
    int field_0x7f38;
    GameObject* controlContainer;             // the controls' container (a UICtlContainer)
    int sendFrameEvent;                       // sends kind 0x12 on the next frame
    PCTextureMap* screenGrab;                 // the screen behind it
    int grabRegion;                           // -1 by default
    int grabCopyFrames;                       // the screen grab's full-copy frames left (BackgroundImage::DrawImage `frames`)
    int isClosing;
    int closeFrame;                           // the frame it closed on
};

// The transition screen shown on leaving a race for the menus; it opens
// nextMenu when it closes.
class TransDlg : public UIDialog {
public:
    TransDlg() : UIDialog(1, "Trans.dtm") {}
    void SetNextMenu(int menu);                   // stores nextMenu
    void HandleEvent(DialogEvent* event); // dlgprocs.cpp
    virtual int Tick(float frameTime);                    // dlgprocs.cpp

    int framesShown;                          // frames shown (dlgprocs.cpp)
    float secondsShown;                       // seconds shown (dlgprocs.cpp)
    int nextMenu;                             // the menu to open next
};

// The first intro screen, which KrustyUI::Create shows.
class Intro1Dlg : public UIDialog {
public:
    Intro1Dlg() : UIDialog(1, "intro1.dtm") {}
    void HandleEvent(DialogEvent* event); // dlgprocs.cpp
    virtual int Tick(float frameTime);                    // dlgprocs.cpp
    virtual int OnControlPress(ControlEvent* event, InputButtonState* entry);       // dlgprocs.cpp

    int framesShown;                          // frames shown (dlgprocs.cpp)
};

/// The exit screen, which KrustyUI::OpenExitDialog opens.
class Exit1Dlg : public UIDialog {
public:
    Exit1Dlg() : UIDialog(1, "Exit1.dtm") {}
    void HandleEvent(DialogEvent* event); // dlgprocs.cpp
    virtual int Tick(float frameTime);                    // dlgprocs.cpp
    virtual int OnControlPress(ControlEvent* event, InputButtonState* entry);       // dlgprocs.cpp

    int framesShown;                          // frames shown (dlgprocs.cpp)
    float secondsShown;                       // seconds shown (dlgprocs.cpp)
    int frameRan;                             // set once a frame has run (dlgprocs.cpp)
    int closeRequested;                       // a key or the "GoLink" button asks to close (dlgprocs.cpp)
};

#endif
