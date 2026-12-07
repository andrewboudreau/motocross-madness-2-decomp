#pragma once

// GUI page and control objects of D:\aardvark\VC\krusty2\gameui.cpp (literal
// __FILE__ at 0x0056b738). Kept out of KrustyUI.h: declaring them there
// changed VC6's register choice in TrackGame slot 1 (see docs/TRACKGAME.md).
// Reconstructed bodies are in GameUi.cpp.

#include "GameObject.h"
#include "MediaControl.h"

class GUIManager;
struct DirectDrawSurface;
class Sound;
class GameObjectIterator;
struct CameraRect;
struct tagPOINT;

class TextureMap;
class UIAnim;
class UIDropDownList;
class UIDialog;
class UIButton;
class UIEditBox;
class UIScrollBar;
class UIListBox;
class UIMultiState;
class UIProgressBar;

// A 0x38-byte list box row; +0x14 is its text (OptionProcs.cpp 0x004b4e70).
struct UIListBoxRow {
    int kind;                                 // +0x00: 1 a text row, 2 an image row
    int flags;                                // +0x04
    int width;                                // +0x08
    int height;                               // +0x0c
    int sortIndex;                            // +0x10
    char* text;                               // +0x14
    char* imageFile;                          // +0x18
    int data;                                 // +0x1c: the caller's data
    UIAnim* image;                            // +0x20
    char* textLines;                          // +0x24
    unsigned int textColor;                   // +0x28
    int field_0x2c;
    int field_0x30;
    void* brush;                              // +0x34: background brush (HBRUSH, "ItemBoxColor")
};

// RTTI: UIFrame : BaseObject (vtable 0x00552cb8; 0x24 bytes, new'd at
// gameui.cpp line 0x14d1). One image of a UIAnim: a texture or a sound.
class UIFrame : public BaseObject {
public:
    // Loads image `file`.
    UIFrame(const char* file, void* textures, int soundGroup, int duplicates, void* palette);
    // Loads image `id` from a resource module.
    UIFrame(void* module, int id, void* textures, int soundGroup, int skip, int duplicates, void* palette);
    virtual ~UIFrame();                       // 0x00472dc0 (deleting wrapper 0x00472ba0)
    // Loads the image at `offset` of `stream`; 0 when it fails.
    int LoadFromStream(void* stream, int offset, void* palette);

    int isSound;                              // +0x08: 1: a sound, not an image
    int frameWidth;                           // +0x0c
    int frameHeight;                          // +0x10
    Sound* frameSound;                        // +0x14
    TextureMap* frameTexture;                 // +0x18
    int ownsSound;                            // +0x1c: owns +0x14
    int frameTextures;                        // +0x20: the TextureMapManager the texture is made in
};

// RTTI: UIAnim : BaseObject (vtable 0x00552ccc; 0xf8 bytes, new'd at
// gameui.cpp line 0xc10). A control's image for one state: up to 49
// UIFrames played in turn. The image FindSectionObject returns
// (0x0046e9a0) is one.
class UIAnim : public BaseObject {
public:
    UIAnim(void* textures, void* palette);
    virtual ~UIAnim();                        // 0x00472eb0 (deleting wrapper 0x00472e90)

    void SetFrameCount(int count);    // the frame count to play
    void SetFrameDelay(int delay);    // milliseconds per frame
    void Rewind();             // rewinds
    UIFrame* GetCurrentFrame();         // the current frame
    UIFrame* GetFrameAt(int index) { return frameList[index]; }
    TextureMap* GetCurrentTexture();      // the current frame's texture
    int AddFrame(UIFrame* frame); // appends a frame
    UIFrame* Advance();         // advances
    TextureMap* AdvancePastSounds();      // advances past sound frames
    void LoadFile(const char* file, void* palette);
    void LoadFromModule(void* module, int id, int soundGroup, void* palette);

    int currentFrame;                         // +0x08
    int playForwards;                         // +0x0c: 1: playing forwards
    int frameCount;                           // +0x10
    int passesLeft;                           // +0x14: passes left (0x7fff: forever)
    int passCountdown;                        // +0x18: counts passesLeft down (Advance)
    int frameDelay;                           // +0x1c
    int lastStepTime;                         // +0x20
    int playBackwards;                        // +0x24: 1: plays backwards
    UIFrame* frameList[50];                   // +0x28
    void* animTextures;                       // +0xf0
    void* animPalette;                        // +0xf4
};

class UIControl;

// RTTI: UITimer : BaseObject (vtable 0x00552b90; 0x18 bytes).
class UITimer : public BaseObject {
public:
    // Inline in UIDialog 0x0046fce0.
    UITimer(int id, int time, UIControl* control) {
        timerId = id;
        periodTime = time;
        elapsedTime = 0;
        targetControl = control;
    }
    virtual ~UITimer();                       // 0x0046fe30 (deleting wrapper 0x0046fe10)

    int timerId;                              // +0x08
    int elapsedTime;                          // +0x0c
    int periodTime;                           // +0x10
    UIControl* targetControl;      // +0x14: the control told
};

// RTTI: UICtlContainer : GameObject (vtable 0x00552b20; 0x2c bytes): the
// parent of a dialog's controls.
class UICtlContainer : public GameObject {
public:
    UICtlContainer() : GameObject(1) {}
    virtual ~UICtlContainer();                // 0x0046e860 (deleting wrapper 0x0046e840)
    virtual int OnControlRelease(ControlEvent* event, InputButtonState* entry);
    virtual int OnControlPress(ControlEvent* event, InputButtonState* entry);
};

// One state of a UIMultiState (32 bytes; the slots 34-37 overrides read
// it the way UIControl's read its own +0xc0..+0xe4).
struct UIMultiStateEntry {
    UIAnim* image;                            // +0x00
    UIAnim* focusImage;                       // +0x04
    char* text;                               // +0x08
    int textLength;                           // +0x0c: strlen(text) (slot 35 returns it)
    int selectable;                           // +0x10
    int textExtent[2];                        // +0x14: the text's length and width
    char* textLines;                          // +0x1c
};

// A control found by name. Every control a dialog finds is a UIControl
// (RTTI UIControl : GameObject, vtable 0x00552ba4, 65 slots, 0x1ec bytes;
// the derived controls' members follow it). The dialog procedures find
// controls through this type and cast them to the derived control a method
// belongs to.
class UIControl : public GameObject {
public:
    // `type` is the control kind (5 a static, 12 a static text).
    UIControl(int type, int id, CameraRect* area, UIDialog* owner);
    virtual ~UIControl();          // 0x00470450 (deleting wrapper 0x00470430)
    virtual int Tick(float frameTime);
    virtual int RenderPre3D();
    virtual int RenderPost3D();
    virtual int OnChar(int character);
    virtual int OnKeyDown(int key);
    virtual int OnControlRelease(ControlEvent* event, InputButtonState* entry);
    virtual int OnControlPress(ControlEvent* event, InputButtonState* entry);

    virtual void AdvanceImages(); // slot 27, 0x00471070: advances the state image and the FX animation
    virtual int ContainsPoint(tagPOINT point, int state); // slot 28, 0x00470990: whether `point` is inside
    virtual void SetState(int state); // slot 29, 0x00470970: sets the state
    // Slot 30: whether the pointer can hover it (EnterHover, slot 51 hits);
    // UIStatic's returns 0.
    virtual int IsInteractive(); // 0x00467ae0 (shared body: returns 1)
    // Slot 31 (0x004725b0): the pointer moved over it (guiUser +0x1d8, the
    // hovered control, is not yet this): state 1, sound 1, the tool tip.
    virtual int EnterHover();
    virtual void LeaveHover(int next); // slot 32, 0x00472630: state 0 if enabled, hides the tool tip
    // Slot 33: GUIUser calls it on the focused control with the control taking
    // the focus (or 0); the edit box reports kDialogEditDone.
    virtual void KillFocus(int next); // 0x00464e80 (shared empty body)
    virtual int GetControlText(); // slot 34, 0x004703c0: controlText
    virtual int GetTextLength(); // slot 35, 0x004703d0: controlTextLength
    virtual int GetTextLines(); // slot 36, 0x004703e0: textLines
    virtual void* GetTextExtent(); // slot 37, 0x004703f0: textExtent
    virtual void UpdateNeedsRedraw(); // slot 38, 0x004710c0: sets needsRedraw
    // Slot 39 (0x00470f10): screenArea = bounds scaled, offset by the anchor or
    // the dialog; visibleArea is the part on the render target.
    virtual void ScaleArea();
    virtual int Draw();                   // slot 40, 0x00471240: draws
    virtual int GrowStep(); // slot 41, 0x004715d0: "GROW", type 100
    virtual int SlideLeftStep(); // slot 42, 0x00471850: "LSLIDE", 101
    virtual int SlideRightStep(); // slot 43, 0x00471b30: "RSLIDE", 102
    virtual int SlideTopStep(); // slot 44, 0x004719c0: "TSLIDE", 103
    virtual int SlideBottomStep(); // slot 45, 0x00471c90: "BSLIDE", 104
    virtual int AnimInStep(); // slot 46, 0x00471df0: "ANIM", 106, showing
    virtual int AnimOutStep(); // slot 47, 0x00471eb0: "ANIM", hiding
    virtual TextureMap* GetStateTexture(int state); // slot 48, 0x00471fa0: the state's texture
    virtual void SetEnabled(int enable); // slot 49, 0x004705d0 (NetProcs.cpp, InGameProcs.cpp)
    virtual void RequestRedraw();         // slot 50, 0x00470640: needsRedraw = 0, redrawFrames = 3
    virtual int HitTest(tagPOINT point); // slot 51, 0x004709f0: the area, or ContainsPoint with ShapeBounds
    virtual void SetAttachId(int id); // slot 52, 0x00470400: stores attachId
    virtual int CreateControlIterator();      // slot 53, 0x004726b0: a GameObjectIterator over the owner's "UIControl"s
    virtual void BindValue(int* value); // slot 54, 0x00470a70: stores boundValue (NetProcs.cpp)
    // Slots 55-57: slot 23 calls 55 with the pressed button (and the pointer
    // position), slot 22 calls 56 on release, and slot 10 calls 57 each frame
    // while heldButton is set (a KeyBind press calls 55 then 56).
    virtual int ButtonDown(int button, int position); // slot 55, 0x004721b0: state 2, sound 2
    virtual int ButtonUp(int button, int* position); // slot 56, 0x00472250: state 3, sound 3
    virtual void ButtonHeld(int button, int* position); // slot 57, 0x004722b0: drags a Moveable control
    virtual void PlayControlSound(int index, int unused); // slot 58, 0x00472670: plays sound `index`
    // Slot 59: `value` != 0 stores the control's value through boundValue
    // (BindValue), 0 loads it (SelectGamePicProcs.cpp "ChkRecordRace").
    virtual void SyncBoundValue(int value);
    virtual void HandleTimer(int value); // slot 60, 0x00464e80: `value` is the UITimer
    virtual int GetWidth();               // slot 61, 0x00470410: screenArea width
    virtual int GetHeight();              // slot 62, 0x00470420: screenArea height
    // Slot 63 (0x00472860): `in`, sized to the drawn texture with SourceBlit.
    virtual void GetImageRect(CameraRect* in, CameraRect* out);
    // Slot 64 (0x004728e0): `in` inset by the text margins, moved one pixel
    // down and right in state 2 (pressed).
    virtual void GetTextRect(CameraRect* in, CameraRect* out);

    // Names from the bodies and from the .dtm keys the dialog loader
    // (UIDialog slot 27) passes to them.
    void SetText(const char* text);           // copies `text`, measures it
    void SetTextFromResource(void* module, int id); // LoadStringA(`module`, `id`)
    void Show(int show, int animate);         // the loader's "Show"; ChoiceDlg hides empty buttons
    void SetFontColor(unsigned int color);    // "TextColor"
    void SetTextAlign(int flags);             // "TextAlign" and "TextAlignV" bits
    void SetImageFile(int state, const char* file); // a new UIAnim from `file`
    void SetImage(int state, void* image);    // a state's UIAnim
    int IsEnabled();                          // returns +0x6c
    void SetSound(int index, Sound* sound);   // "SoundNorm", "SoundFocus", "SoundPush", "SoundClick"
    void SetAnchor(UIControl* anchor, int relative); // "Anchor" and "RelAnchor"
    UIControl* FindLastAnchor(UIControl* none); // the last linked control
    void SetShapeBounds(int value);           // "ShapeBounds"
    void SetTextDrop(int value);              // "TextDrop"
    void SetDropColor(int value);             // "DropColor"
    void SetName(const char* name);           // the .dtm section name
    char* GetName();
    void StoreRenderContext(void* value) { renderContext = value; }
    // Starts transition `type` (100-106: the loader's "FX" GROW,
    // LSLIDE, RSLIDE, TSLIDE, BSLIDE and ANIM).
    void StartTransition(int type, int sound, int show, int delay, int frameCount);
    int RunTransition();
    void DeleteControlIterator(GameObjectIterator* iterator); // deletes it
    // The next control with this control's attach id.
    UIControl* NextAttachedControl(GameObjectIterator* iterator);
    // The next control with this control's attach id and type.
    UIControl* NextAttachedControlOfType(GameObjectIterator* iterator);
    UIControl* PreviousFocusableControl(); // the previous focusable control
    UIControl* NextFocusableControl(); // the next focusable control
    // Hit-tests `position` through the sibling and child controls
    // first, then hovers this one if it is hit and interactive (provisional).
    int UpdateHoverAt(int* position);

    int screenArea[4];                        // +0x2c: screen area (scaled +0x3c)
    union {
        int bounds[4];                        // +0x3c: the control's area, a CameraRect (dlgprocs.cpp LoadingDlg)
        struct {
            int left;
            int top;
            int right;
            int bottom;
        } boundsRect;
    };
    int visibleArea[4];                       // +0x4c: the visible part: left and top clipped, width, height
    // Member names follow the .dtm keys the dialog loader (UIDialog slot 27)
    // stores in them ("GroupId", "AttachId", "TextColor", ...).
    int controlType;                          // +0x5c: 5 static, 7/8 scroll bar, 11 edit box, 12 static text (FindControl's filter)
    int currentState;                         // +0x60: state (image index)
    int savedState;                           // +0x64: state before disabling
    int transitionState;                      // +0x68: 0 idle, 1 showing, 2 hiding (Show, RunTransition;
                                              // MainDlg slot 10 waits for its menu animation to clear it)
    int enabled;                              // +0x6c: "Enable" (slot 49)
    int shown;                                // +0x70: Show's flag; drawing and hit tests skip hidden controls
    int eventCode;                            // +0x74
    int groupId;                              // +0x78: "GroupId" (UIDialog::EnableGroup, ShowGroup)
    int attachId;                             // +0x7c: "AttachId" (slot 52; lists and their scroll bars share it)
    float slideX;                             // +0x80: sliding position (x)
    float slideY;                             // +0x84: sliding position (y)
    float zoomWidth;                          // +0x88: zooming width
    float zoomHeight;                         // +0x8c: zooming height
    float slideStepX;                         // +0x90: x step per frame
    float slideStepY;                         // +0x94: y step per frame
    float zoomStepWidth;                      // +0x98: width step per frame
    float zoomStepHeight;                     // +0x9c: height step per frame
    int shapeBounds;                          // +0xa0: "ShapeBounds"
    int sourceBlit;                           // +0xa4: "SourceBlit"
    unsigned int transitionTime;              // +0xa8
    unsigned int transitionDelay;             // +0xac: "FXDelay"
    int transitionFrameCount;                 // +0xb0: StartTransition's frames (< 0: the step's default)
    int transitionType;                       // +0xb4: StartTransition's type (0x6a picks slots 46/47)
    UIDialog* ownerDialog;         // +0xb8
    GUIManager* ownerGui;                     // +0xbc
    char* controlText;                        // +0xc0: "Text" (SetText)
    unsigned int textColor;                   // +0xc4: "TextColor"
    int dropColor;                            // +0xc8: "DropColor"
    unsigned int currentTextColor;            // +0xcc
    int controlTextLength;                    // +0xd0: strlen(controlText)
    int textDrop;                             // +0xd4: "TextDrop"
    int textAlign;                            // +0xd8: "TextAlign"/"TextAlignV" bits
    int textExtent[2];                        // +0xdc: the text's length and width
    char* textLines;                          // +0xe4: UIDialog::SplitTextLines' result, 0 for one line
    int textLeftMargin;                       // +0xe8: "TextLMargin"
    int textTopMargin;                        // +0xec: "TextTMargin"
    char* toolTipText;                        // +0xf0: "ToolTipText" / "LocalToolTipId"
    char controlName[0x32];                   // +0xf4: the .dtm section name (FindControl)
    unsigned char pad_0x126[0x128 - 0x126];   // +0x126 controlName ends here; the int at +0x128 is 4-aligned
    int fontHandle;                           // +0x128: its own HFONT ("FontName", "FontHeight")
    int ownsFont;                             // +0x12c
    char fontFace[0x158 - 0x130];             // +0x130
    int bold;                                 // +0x158
    int italic;                               // +0x15c
    int fontHeight;                           // +0x160
    int transitionFrame;                      // +0x164: the transition step's frame (or ANIM phase)
    int moveable;                             // +0x168: "Moveable"
    UIAnim* stateImages[5];                   // +0x16c: "AnimNorm", "AnimFocus", "AnimPush", ...
    UIAnim* mouseAnim;                        // +0x180: "MouseAnim", the cursor over the control
    UIAnim* fxAnimIn;                         // +0x184: "FXAnimIn"
    UIAnim* fxAnimOut;                        // +0x188: "FXAnimOut"
    UIControl* anchorControl;      // +0x18c: "Anchor"
    int relAnchor;                            // +0x190: "RelAnchor"
    Sound* sounds[5];                         // +0x194: "SoundNorm", "SoundFocus", "SoundPush", "SoundClick"
    Sound* slideSound;                        // +0x1a8
    Sound* fxSoundIn;                         // +0x1ac: "FXSoundIn"
    Sound* fxSoundOut;                        // +0x1b0: "FXSoundOut"
    int* boundValue;                          // +0x1b4: BindValue; written back by SyncBoundValue
    int backgroundRegion;                     // +0x1b8
    int redrawFrames;                         // +0x1bc: frames to redraw
    int needsRedraw;                          // +0x1c0
    void* tabStops;                           // +0x1c4: int table for the "|x" text codes (SplitTextLines)
    int field_0x1c8;
    TextureMap* drawnTexture;                 // +0x1cc: the texture drawn
    int (UIControl::*transitionStep)(); // +0x1d0: the running transition (slots 41-47)
    int heldButton;                           // +0x1d4: the button ButtonDown stored (-1: none)
    int keyBind;                              // +0x1d8: "KeyBind"
    int post3D;                               // +0x1dc: "Pre3D" == 0
    int permanent;                            // +0x1e0: "Permanent"
    unsigned char field_0x1e4[0x1e8 - 0x1e4];
    int wordWrap;                             // +0x1e8: Draw uses DrawTextA DT_WORDBREAK when set
};

// RTTI: UIButton : UIControl (vtable 0x00552ce0; 0x1f0 bytes: gameui.cpp's
// `new` at 0x0046c019 and the UIScrollCtl ones push 0x1f0).
class UIButton : public UIControl {
public:
    UIButton(int id, CameraRect* area, UIDialog* owner);
    virtual ~UIButton();                      // 0x004732c0 (deleting wrapper 0x004732a0)
    virtual int ContainsPoint(tagPOINT point, int state); // slot 28, 0x004734c0
    virtual void SetEnabled(int enable); // slot 49, 0x004733a0
    virtual int ButtonUp(int button, int* position); // slot 56, 0x00473410

    // The images for the up, over, down, disabled and focus states.
    void SetStateImages(UIAnim* up, UIAnim* over, UIAnim* down, UIAnim* disabled);
    void SetNormalImage(UIAnim* image);
    void SetFocusImage(UIAnim* image);
    void SetPushImage(UIAnim* image);
    void SetDisabledImage(UIAnim* image);
    void SetSortList(UIListBox* list); // links a column button to its list (ProCircuitProcs.cpp)

    UIListBox* sortList;                      // +0x1ec: the list a column button sorts (slot 56 sorts it)
};

// RTTI: UIStatic : UIControl (vtable 0x00553318; 0x1ec bytes, `new` at
// 0x0046cace): no members of its own.
class UIStatic : public UIControl {
public:
    UIStatic(int id, CameraRect* area, UIDialog* owner);
    virtual ~UIStatic();                      // 0x00478fb0 (deleting wrapper 0x00478f90)
    virtual int IsInteractive(); // slot 30, 0x00478fe0
    virtual TextureMap* GetStateTexture(int state); // slot 48, 0x00478fc0
    virtual int ButtonDown(int button, int position); // slot 55, 0x00479190 (shared with UIStaticText)
};

// RTTI: UIEditBox : UIControl (vtable 0x00552de8; 0x230 bytes, `new` at
// 0x0046ce50).
class UIEditBox : public UIControl {
public:
    // `size` is the text's capacity.
    UIEditBox(int id, CameraRect* area, UIDialog* owner, int size, int keyClickSound, int fullTextSound);
    virtual ~UIEditBox();                     // 0x00473770 (deleting wrapper 0x00473750)
    virtual int OnChar(int character);
    virtual int OnKeyDown(int key);
    virtual void KillFocus(int next); // slot 33, 0x004740b0
    virtual void UpdateNeedsRedraw(); // slot 38, 0x00479100 (shared with UIStaticText)
    virtual int Draw();                   // slot 40, 0x004738a0
    virtual int ButtonDown(int button, int position); // slot 55, 0x00474120
    virtual int ButtonUp(int button, int* position); // slot 56, 0x00474b10 (shared with UIScrollCtl)
    virtual void SyncBoundValue(int value); // slot 59, 0x00473840: writes the text back

    void SetClickSound(int value);
    void SetFullSound(int value);
    void BindTextBuffer(char* buffer, int size); // binds a text buffer (OptionProcs.cpp)
    void SetCapacity(int size);     // the text's capacity
    void SetEditText(char* text);   // sets the text
    char* GetEditText(char* buffer, int size); // copies the text
    void SetAcceptedCharacters(const char* characters); // the characters it accepts
    char FilterCharacter(char c);       // `c` if accepted (either case)
    void SetBackgroundColor(unsigned long color); // the background brush

    int textLength;                           // +0x1ec
    int textCapacity;                         // +0x1f0
    int field_0x1f4;
    int field_0x1f8;
    int textWidth;                            // +0x1fc
    int textScrollX;                          // +0x200: the text's x offset in the box (Draw, by textAlign)
    union {
        int field_0x204;
        Sound* clickSound;                    // +0x204: the key click
    };
    union {
        int field_0x208;
        Sound* fullSound;                     // +0x208: the "full" sound
    };
    void* backgroundBrush;                    // +0x20c: the background brush (HBRUSH)
    void* acceptedCharacters;                 // +0x210
    int caretRect[4];                         // +0x214: the caret's CameraRect (Draw); the IME composition position
    int boundBufferSize;                      // +0x224: the bound buffer's size (0x00473820)
    int leadBytePending;                      // +0x228: a DBCS lead byte was typed; the next key is its trail
    int dropTrailByte;                        // +0x22c: no room for the pending lead byte's trail
};

// RTTI: UIScrollCtl : UIButton (vtable 0x00552ef0; 0x1f0 bytes, `new` at
// 0x0046c070 and 0x0046c0c3): a scroll arrow; `type` 9 scrolls back, 10
// forwards. No members of its own.
class UIScrollCtl : public UIButton {
public:
    UIScrollCtl(int type, int id, CameraRect* area, UIDialog* owner);
    virtual ~UIScrollCtl();                   // 0x00474870 (deleting wrapper 0x00474850)
    virtual int ButtonDown(int button, int position); // slot 55, 0x00474880
    virtual int ButtonUp(int button, int* position); // slot 56, 0x00474b10
    virtual void HandleTimer(int value); // slot 60, 0x004749f0
};

// RTTI: UIScrollBar : UIControl (vtable 0x00552ff8; 0x220 bytes, `new` at
// 0x0046cc82; its constructor clears +0x1ec..+0x21c).
class UIScrollBar : public UIControl {
public:
    UIScrollBar(int type, int id, CameraRect* area, UIDialog* owner);
    virtual ~UIScrollBar();                   // 0x00474c50 (deleting wrapper 0x00474c30)
    virtual int Tick(float frameTime);
    virtual int Draw();                   // slot 40, 0x00474ed0
    virtual int ButtonDown(int button, int position); // slot 55, 0x004755d0
    virtual int ButtonUp(int button, int* position); // slot 56, 0x00475880
    virtual void ButtonHeld(int button, int* position); // slot 57, 0x00475970
    virtual void SyncBoundValue(int value); // slot 59, 0x00474cb0

    void SetThumbSizeFromState(int state);    // the thumb size from a state image
    void SetScrollRange(int range);           // stores scrollRange and redraws
    int GetListScrollRange(UIListBox* list); // `list`'s scroll range
    int FollowList(UIListBox* list); // follows `list`
    int ScaleThumbPosition(int range);        // the thumb offset scaled to 0..`range` (OptionProcs.cpp)
    int SetThumbPosition(int value, int range); // sets the position to `value` of `range`
    void SetSnapStepCount(int count);         // snapSteps = count - 1 (OptionProcs.cpp)
    int GetScrollValue();                     // the thumb offset scaled to scrollRange (SyncBoundValue)
    int GetSnapSteps();              // snapSteps

    union {
        int field_0x1ec;
        float thumbOffset;                    // +0x1ec: the thumb's offset along the track (pixels; clamped to
                                              // the track length less the thumb, added to screenArea)
    };
    int snapSteps;                            // +0x1f0: the last step when the thumb snaps to steps (0 = free)
    int thumbWidth;                           // +0x1f4
    int thumbHeight;                          // +0x1f8
    int followedRow;                          // +0x1fc: the followed list's first shown row (FollowList)
    int scrollRange;                          // +0x200
    union {
        int field_0x204;
        UIAnim* trackImage;                   // +0x204: the track image
    };
    int dragging;                             // +0x208: drag event 0xf sent; ButtonUp sends 0x10 and clears it
    int dragX;                                // +0x20c: the last drag position (x)
    int dragY;                                // +0x210: (y)
    float holdDelay;                          // +0x214: 0.2 s; held that long in place, it sends event 0x11
    union {
        int field_0x218;
        float holdTime;                       // +0x218: time held at one position
    };
    int reversed;                             // +0x21c: the thumb counts from the far end (set on the
                                              // SldEQ sliders, OptionProcs.cpp)
};

// RTTI: UIListBox : UIControl (vtable 0x00553100; 0x250 bytes, `new` at
// 0x0046c5b0).
class UIListBox : public UIControl {
public:
    // `rows` is the row capacity (it passes (id, area, owner) on
    // to UIControl from its first, third and fourth arguments).
    UIListBox(int id, int rows, CameraRect* area, UIDialog* owner);
    virtual ~UIListBox();                     // 0x00475e20 (deleting wrapper 0x00475e00)
    virtual int Tick(float frameTime);                 // joystick selection and the row under the cursor
    virtual int Draw();                   // slot 40, 0x004761f0: draws the rows
    virtual void AdvanceImages(); // slot 27, 0x00475fa0
    virtual void SetState(int state); // slot 29, 0x00479220
    virtual void RequestRedraw();         // slot 50, 0x00477ce0
    virtual int OnKeyDown(int key);
    virtual int ButtonDown(int button, int position); // slot 55, 0x00477e90
    virtual int ButtonUp(int button, int* position); // slot 56, 0x00477ff0
    virtual void ButtonHeld(int button, int* position); // slot 57, 0x00478190
    virtual void SyncBoundValue(int value); // slot 59, 0x00475fe0
    // Slots 65 and 66 are UIListBox's own (UIControl's vtable has 65 slots,
    // UIListBox's and UIDDLListBox's 67).
    virtual int SetSelectedRow(int row); // slot 65, 0x004769e0: selects `row`
    virtual void ReportClick(int* handled); // slot 66, 0x00477d30: reports a click (and a double click)

    int GetFirstVisibleRow();              // 0x004755c0 (folded with UIScrollBar's): the first row shown
    int ScrollToRow(int row, int updateScrollBars);
    int GetRowData(int row);                  // a row's data (-1: the selected one)
    int FindRowByData(int data);              // -1 when none
    void SetRowData(int row, int data);
    int GetSelectedRow();                     // -1 when none
    int SelectRow(int row);                   // also on the lists attached to it
    int SelectRowByText(const char* text);
    int SelectRowByData(int data);
    void SetSelectColor(unsigned int color);  // "SelectColor"
    void SetItemBoxColor(unsigned int color, int row); // "ItemBoxColor" (row -1: all rows)
    void SetRowTextColor(unsigned int color, int row); // 0x00476c70 (row -1: the control's)
    void SetSelectBoxColor(unsigned int color); // "SelectBoxColor"
    char* GetRowText(int row);                // (-1: the selected one)
    int AddRow(const char* text, int data, int rowFlags); // adds a row ("Item%d")
    int CountVisibleRows();                   // the rows that fit from the first shown
    int ReserveRows(int rows);      // grows the rows to `rows`
    void SetRowText(int row, const char* text);
    int AddImageFileRow(const char* file, int data, int loadImage, int rowFlags);
    int AddImageRow(UIAnim* image, int data, int rowFlags); // 0x004773a0 ("Item%d" starting with '@')
    int RemoveRow(int row);
    void RemoveAllRows();
    void SetSortCompare(int (*compare)(const void* a, const void* b)); // qsort callback
    void Sort(int force);                         // qsorts the rows
    void SetSelectable(int value);                // "Selectable" (+0x224)
    void UpdateScrollBars();                  // the attached scroll bars follow
    void SetPartialRows(int value);           // partialRows (SelectGamePicProcs.cpp)
    char* GetRowKind(int row);                // rowTable[row].kind (0 out of range)
    int GetRowHeight(int row);
    void SetAutoSort(int value);              // "AutoSort"
    void ScrollBy(int delta);
    void SetAllowWScroll(int value);          // "AllowWScroll"

    int rowCount;                             // +0x1ec
    int firstVisibleRow;                      // +0x1f0
    int selectedRow;                          // +0x1f4
    int field_0x1f8;
    int rowCapacity;                          // +0x1fc
    int visibleRowCount;                      // +0x200
    int lastPageRowCount;                     // +0x204
    int selectColor;                          // +0x208: "SelectColor"
    void* itemBrush;                          // +0x20c: "ItemBoxColor" brush (HBRUSH)
    void* selectBrush;                        // +0x210: "SelectBoxColor" brush
    UIListBoxRow* rowTable;                   // +0x214: the rows (OptionProcs.cpp)
    union {
        int field_0x218;
        UIListBox* selfList;                  // +0x218: the list itself (constructor); CompareSortedRows reads it
    };
    int autoSort;                             // +0x21c: "AutoSort"
    int sorting;                              // +0x220: 1 while Sort runs
    int selectable;                           // +0x224: "Selectable"
    int allowWScroll;                         // +0x228: "AllowWScroll"
    int dragStartX;                           // +0x22c: x where the AllowWScroll drag began (ButtonDown)
    int scrollOffsetX;                        // +0x230: the rows' horizontal offset (<= 0)
    int dragOffsetX;                          // +0x234: the drag in progress, added to +0x230 on ButtonUp
    int lastClickRow;                         // +0x238: for the double click (slot 66)
    int lastClickTime;                        // +0x23c
    int partialRows;                          // +0x240: a clipped last row is drawn and counted (provisional)
    int wrapScroll;                           // +0x244: ScrollBy wraps around the rows (1 by default)
    int hoverRow;                             // +0x248: the row under the cursor, framed (-1: none; slot 10)
    int (*sortCompare)(const void* a, const void* b); // +0x24c: the rows' sort order (SetSortCompare)
};

// RTTI: UIMultiState : UIControl (vtable 0x00553210; 0x1f8 bytes, `new` at
// 0x0046c2b4).
class UIMultiState : public UIControl {
public:
    UIMultiState(int id, CameraRect* area, UIDialog* owner);
    virtual ~UIMultiState();                  // 0x00478300 (deleting wrapper 0x004782e0)
    virtual void AdvanceImages(); // slot 27, 0x004784e0
    // Slot 28 (0x00478e10): whether `point` is on an opaque pixel.
    virtual int ContainsPoint(tagPOINT point, int state);
    virtual int Draw();                   // slot 40, 0x00478570: draws
    virtual void SetState(int state); // slot 29, 0x00478520
    virtual int GetControlText(); // slot 34, 0x00478260: the selected state's text
    virtual int GetTextLength(); // slot 35, 0x00478280
    virtual int GetTextLines(); // slot 36, 0x004782a0
    virtual void* GetTextExtent(); // slot 37, 0x004782c0
    virtual void UpdateNeedsRedraw(); // slot 38, 0x00478450
    virtual TextureMap* GetStateTexture(int state); // slot 48, 0x00478810
    virtual void SyncBoundValue(int value); // slot 59, 0x00478540

    int GetSelectedState();              // 0x004755c0 (folded with UIScrollBar's): the current state
    int SetStateCount(int count);     // number of states
    void SetStateEntry(int index, UIAnim* image, const char* text);
    void SetStateTextFromResource(int index, void* module, int id); // a state's resource string
    void SetStateText(int index, const char* text);    // a state's text
    void SetCurrentState(int value);    // sets the current state
    void SelectNextState();             // the next selectable state
    virtual int ButtonDown(int button, int position); // slot 55, 0x00478d70

    int stateCount;                           // +0x1ec
    int selectedState;                        // +0x1f0
    UIMultiStateEntry* stateTable;           // +0x1f4: the states
};

// RTTI: UIStaticText : UIControl (vtable 0x00553420; 0x1ec bytes, `new` at
// 0x0046d033): no members of its own.
class UIStaticText : public UIControl {
public:
    UIStaticText(int id, CameraRect* area, UIDialog* owner, const char* text,
                 unsigned int color);
    virtual ~UIStaticText();                  // 0x004790f0 (deleting wrapper 0x004790d0)
    virtual void SetState(int state); // slot 29, 0x00479220 (shared with UIListBox)
    virtual int IsInteractive(); // slot 30, 0x00478fe0 (shared with UIStatic)
    virtual void UpdateNeedsRedraw(); // slot 38, 0x00479100
    virtual int Draw();                   // slot 40, 0x00479170
    virtual int ButtonDown(int button, int position); // slot 55, 0x00479190 (shared with UIStatic)
};

// RTTI: UIRadioButton : UIMultiState (vtable 0x00553528; 0x1f8 bytes, `new`
// at 0x0046c982): no members of its own.
class UIRadioButton : public UIMultiState {
public:
    UIRadioButton(int id, CameraRect* area, UIDialog* owner);
    virtual ~UIRadioButton();                 // 0x004792d0 (deleting wrapper 0x004792b0)
    virtual int CreateControlIterator();      // slot 53, 0x004795c0: iterates the "UIRadioButton"s
    virtual int ButtonDown(int button, int position); // slot 55, 0x004794c0
    virtual void SyncBoundValue(int value); // slot 59, 0x004792e0

    int SelectInGroup(int index);     // selects radio button `index` (1-based) of the group
    int GetGroupSelection();              // the group's selected button (1-based), 0 when none
};

// RTTI: UIDDLScrollBar : UIScrollBar (vtable 0x00553630; 0x224 bytes, `new`
// at 0x00479fae): a drop-down list's scroll bar. Its destructor is the
// compiler's.
class UIDDLScrollBar : public UIScrollBar {
public:
    UIDDLScrollBar(int type, int id, CameraRect* area, UIDialog* owner,
                   UIDropDownList* list);
    virtual void KillFocus(int next); // slot 33, 0x004796e0
    virtual int ButtonDown(int button, int position); // slot 55, 0x00479a00
    virtual void ButtonHeld(int button, int* position); // slot 57, 0x00479710

    UIDropDownList* ownerList;                // +0x220
};

// RTTI: UIDDLStatic : UIStatic (vtable 0x00553738; 0x1f0 bytes, new'd three
// times by UIDropDownList's constructor): a drop-down list's text. Its
// destructor is the compiler's (0x0047ae80, which UIVideoStatic shares).
class UIDDLStatic : public UIStatic {
public:
    UIDDLStatic(int id, CameraRect* area, UIDialog* owner, UIDropDownList* list);
    virtual void KillFocus(int next); // slot 33, 0x00479bc0

    UIDropDownList* ownerList;                // +0x1ec
};

// RTTI: UIDDLButton : UIButton (vtable 0x00553840; 0x1f4 bytes, `new` at
// 0x00479f2a): a drop-down list's button. Its destructor is the compiler's.
class UIDDLButton : public UIButton {
public:
    UIDDLButton(int id, CameraRect* area, UIDialog* owner, UIDropDownList* list);
    virtual void KillFocus(int next); // slot 33, 0x00479ce0
    virtual int ButtonDown(int button, int position); // slot 55, 0x00479c90

    UIDropDownList* ownerList;                // +0x1f0
};

// RTTI: UIDDLListBox : UIListBox (vtable 0x00553948; 0x254 bytes, `new` at
// 0x00479f6b): a drop-down list's list. Its destructor is the compiler's.
class UIDDLListBox : public UIListBox {
public:
    UIDDLListBox(int id, int rows, CameraRect* area, UIDialog* owner,
                 UIDropDownList* list);
    virtual void KillFocus(int next); // slot 33, 0x00479e70
    virtual int SetSelectedRow(int row); // slot 65, 0x00479db0
    virtual void ReportClick(int* handled); // slot 66, 0x00479df0

    UIDropDownList* ownerList;                // +0x250
};

// RTTI: UIDropDownList : UIStaticText (vtable 0x00553a58; 0x21c bytes, `new`
// at 0x0046d109).
class UIDropDownList : public UIStaticText {
public:
    // Creates the parts (button, list box, scroll bar and three statics).
    UIDropDownList(int id, CameraRect* area, UIDialog* owner, const char* text, unsigned int color);
    virtual ~UIDropDownList();                // 0x0047a1f0 (deleting wrapper 0x0047a1d0)
    virtual int IsInteractive(); // slot 30, 0x00467ae0 (shared body: returns 1)
    virtual void KillFocus(int next); // slot 33, 0x0047a7d0
    virtual void SetAttachId(int id); // slot 52, 0x0047a290
    virtual int ButtonDown(int button, int position); // slot 55, 0x0047add0
    virtual void SyncBoundValue(int value); // slot 59, 0x0047ad80
    virtual int GetWidth();               // slot 61, 0x0047a850
    virtual int GetHeight();              // slot 62, 0x0047a870

    void SetOpen(int open);     // opens or closes the list
    void LayoutParts();             // names and lays out the parts
    void LayoutForRowHeight(int height);   // lays the parts out for a row height
    void SetStaticImage(UIAnim* image); // the static part's image
    void SetButtonImage(UIAnim* image); // the button's image
    void SetCornerImage(UIAnim* image); // the corner image; lays the parts out around it
    int IsPart(UIControl* control); // whether `control` is a part
    // Inline: the button. SelectGamePicProcs.cpp reads it through this
    // accessor; reading buttonPart directly lets VC6 merge the two branches
    // of 0x004f3260 and 0x004f8700, which retail does not. Defined after the
    // class (an in-class body flips ProCircuitProcs.cpp's 0x004d59a0).
    UIDDLButton* GetButtonPart();

    UIDDLButton* buttonPart;                  // +0x1ec
    UIDDLStatic* staticPart0;                 // +0x1f0: the static parts
    UIDDLStatic* staticPart1;                 // +0x1f4
    UIDDLStatic* staticPart2;                 // +0x1f8
    UIDDLListBox* listPart;                   // +0x1fc: the list box (OptionProcs.cpp)
    UIDDLScrollBar* scrollBarPart;            // +0x200
    int rowHeight;                            // +0x204
    int isOpen;                               // +0x208
    int openArea[4];                          // +0x20c: the dropped-down CameraRect, button to list bottom (LayoutParts)
};

inline UIDDLButton* UIDropDownList::GetButtonPart() { return buttonPart; }

// MediaControl (RTTI, vtable 0x005551c0; 0x80 bytes, new'd by UIVideoStatic
// 0x0047ae90), the movie player, is declared in MediaControl.h.

// RTTI: UIVideoStatic : UIStatic (vtable 0x00553b60; 0x200 bytes, new'd by
// dlgprocs.cpp's CreditsVidDlg): a control that plays a movie. Its
// destructor is the compiler's (slot 0 is 0x0047ae60, shared with
// UIDDLStatic).
class UIVideoStatic : public UIStatic {
public:
    UIVideoStatic(int flags, CameraRect* area, UIDialog* owner);
    virtual int Tick(float frameTime);
    virtual int Draw();                   // slot 40, 0x0047afa0: copies the movie's frame
    // Plays `file`; `done` is called with `owner` at its end.
    int PlayMovie(const char* file, int restart, void (*done)(UIDialog* dialog), UIDialog* owner);

    MediaControl* moviePlayer;                // +0x1ec: the player
    int frameRect[4];                         // +0x1f0: the frame's source rectangle
};

// RTTI: UIProgressBar : UIStatic (vtable 0x00553c68; 0x204 bytes, new'd by
// dlgprocs.cpp's LoadingDlg).
class UIProgressBar : public UIStatic {
public:
    UIProgressBar(int flags, CameraRect* area, UIDialog* owner);
    virtual ~UIProgressBar();                 // 0x0047b090 (deleting wrapper 0x0047b070)
    virtual int Draw();                   // slot 40, 0x0047b110: draws the bar and its percentage
    virtual TextureMap* GetStateTexture(int state); // slot 48, 0x0047b100
    void StepProgress(int redraw);            // one step on
    void SetBarTexture(int texture, int owned); // the bar's texture (a TextureMap*)

    float progressFraction;                   // +0x1ec: the part done (0..1)
    int stepCount;                            // +0x1f0: steps (LoadingDlg sets 20)
    int stepsDone;                            // +0x1f4: steps done (0x0047b370)
    TextureMap* barTexture;                   // +0x1f8
    int showPercentage;                       // +0x1fc
    int ownsBarTexture;                       // +0x200: owns +0x1f8
};
