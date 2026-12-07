#pragma once

// GUI page and control objects of D:\aardvark\VC\krusty2\gameui.cpp (literal
// __FILE__ at 0x0056b738). Kept out of KrustyUI.h: declaring them there
// changed VC6's register choice in TrackGame slot 1 (see docs/TRACKGAME.md).
// Reconstructed bodies are in gameui.cpp.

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
    int kind;                                 // 1 a text row, 2 an image row
    int flags;
    int width;
    int height;
    int sortIndex;
    char* text;
    char* imageFile;
    int data;                                 // the caller's data
    UIAnim* image;
    char* textLines;
    unsigned int textColor;
    int field_0x2c;
    int field_0x30;
    void* brush;                              // background brush (HBRUSH, "ItemBoxColor")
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

    int isSound;                              // 1: a sound, not an image
    int frameWidth;
    int frameHeight;
    Sound* frameSound;
    TextureMap* frameTexture;
    int ownsSound;                            // owns +0x14
    int frameTextures;                        // the TextureMapManager the texture is made in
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

    int currentFrame;
    int playForwards;                         // 1: playing forwards
    int frameCount;
    int passesLeft;                           // passes left (0x7fff: forever)
    int passCountdown;                        // counts passesLeft down (Advance)
    int frameDelay;
    int lastStepTime;
    int playBackwards;                        // 1: plays backwards
    UIFrame* frameList[50];
    void* animTextures;
    void* animPalette;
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

    int timerId;
    int elapsedTime;
    int periodTime;
    UIControl* targetControl;      // the control told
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
    UIAnim* image;
    UIAnim* focusImage;
    char* text;
    int textLength;                           // strlen(text) (slot 35 returns it)
    int selectable;
    int textExtent[2];                        // the text's length and width
    char* textLines;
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

    virtual void AdvanceImages(); // advances the state image and the FX animation
    virtual int ContainsPoint(tagPOINT point, int state); // whether `point` is inside
    virtual void SetState(int state); // sets the state
    // Whether the pointer can hover it (EnterHover, slot 51 hits);
    // UIStatic's returns 0.
    virtual int IsInteractive(); // 0x00467ae0 (shared body: returns 1)
    // The pointer moved over it (guiUser +0x1d8, the
    // hovered control, is not yet this): state 1, sound 1, the tool tip.
    virtual int EnterHover();
    virtual void LeaveHover(int next); // state 0 if enabled, hides the tool tip
    // GUIUser calls it on the focused control with the control taking
    // the focus (or 0); the edit box reports kDialogEditDone.
    virtual void KillFocus(int next); // 0x00464e80 (shared empty body)
    virtual int GetControlText(); // controlText
    virtual int GetTextLength(); // controlTextLength
    virtual int GetTextLines(); // textLines
    virtual void* GetTextExtent(); // textExtent
    virtual void UpdateNeedsRedraw(); // sets needsRedraw
    // screenArea = bounds scaled, offset by the anchor or
    // the dialog; visibleArea is the part on the render target.
    virtual void ScaleArea();
    virtual int Draw();                   // draws
    virtual int GrowStep(); // "GROW", type 100
    virtual int SlideLeftStep(); // "LSLIDE", 101
    virtual int SlideRightStep(); // "RSLIDE", 102
    virtual int SlideTopStep(); // "TSLIDE", 103
    virtual int SlideBottomStep(); // "BSLIDE", 104
    virtual int AnimInStep(); // "ANIM", 106, showing
    virtual int AnimOutStep(); // "ANIM", hiding
    virtual TextureMap* GetStateTexture(int state); // the state's texture
    virtual void SetEnabled(int enable); // (NetProcs.cpp, InGameProcs.cpp)
    virtual void RequestRedraw();         // needsRedraw = 0, redrawFrames = 3
    virtual int HitTest(tagPOINT point); // the area, or ContainsPoint with ShapeBounds
    virtual void SetAttachId(int id); // stores attachId
    virtual int CreateControlIterator();      // a GameObjectIterator over the owner's "UIControl"s
    virtual void BindValue(int* value); // stores boundValue (NetProcs.cpp)
    // Slots 55-57: slot 23 calls 55 with the pressed button (and the pointer
    // position), slot 22 calls 56 on release, and slot 10 calls 57 each frame
    // while heldButton is set (a KeyBind press calls 55 then 56).
    virtual int ButtonDown(int button, int position); // state 2, sound 2
    virtual int ButtonUp(int button, int* position); // state 3, sound 3
    virtual void ButtonHeld(int button, int* position); // drags a Moveable control
    virtual void PlayControlSound(int index, int unused); // plays sound `index`
    // `value` != 0 stores the control's value through boundValue
    // (BindValue), 0 loads it (SelectGamePicProcs.cpp "ChkRecordRace").
    virtual void SyncBoundValue(int value);
    virtual void HandleTimer(int value); // `value` is the UITimer
    virtual int GetWidth();               // screenArea width
    virtual int GetHeight();              // screenArea height
    // `in`, sized to the drawn texture with SourceBlit.
    virtual void GetImageRect(CameraRect* in, CameraRect* out);
    // `in` inset by the text margins, moved one pixel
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

    int screenArea[4];                        // screen area (scaled +0x3c)
    union {
        int bounds[4];                        // the control's area, a CameraRect (dlgprocs.cpp LoadingDlg)
        struct {
            int left;
            int top;
            int right;
            int bottom;
        } boundsRect;
    };
    int visibleArea[4];                       // the visible part: left and top clipped, width, height
    // Member names follow the .dtm keys the dialog loader (UIDialog slot 27)
    // stores in them ("GroupId", "AttachId", "TextColor", ...).
    int controlType;                          // 5 static, 7/8 scroll bar, 11 edit box, 12 static text (FindControl's filter)
    int currentState;                         // state (image index)
    int savedState;                           // state before disabling
    int transitionState;                      // 0 idle, 1 showing, 2 hiding (Show, RunTransition;
                                              // MainDlg slot 10 waits for its menu animation to clear it)
    int enabled;                              // "Enable" (slot 49)
    int shown;                                // Show's flag; drawing and hit tests skip hidden controls
    int eventCode;
    int groupId;                              // "GroupId" (UIDialog::EnableGroup, ShowGroup)
    int attachId;                             // "AttachId" (slot 52; lists and their scroll bars share it)
    float slideX;                             // sliding position (x)
    float slideY;                             // sliding position (y)
    float zoomWidth;                          // zooming width
    float zoomHeight;                         // zooming height
    float slideStepX;                         // x step per frame
    float slideStepY;                         // y step per frame
    float zoomStepWidth;                      // width step per frame
    float zoomStepHeight;                     // height step per frame
    int shapeBounds;                          // "ShapeBounds"
    int sourceBlit;                           // "SourceBlit"
    unsigned int transitionTime;
    unsigned int transitionDelay;             // "FXDelay"
    int transitionFrameCount;                 // StartTransition's frames (< 0: the step's default)
    int transitionType;                       // StartTransition's type (0x6a picks slots 46/47)
    UIDialog* ownerDialog;
    GUIManager* ownerGui;
    char* controlText;                        // "Text" (SetText)
    unsigned int textColor;                   // "TextColor"
    int dropColor;                            // "DropColor"
    unsigned int currentTextColor;
    int controlTextLength;                    // strlen(controlText)
    int textDrop;                             // "TextDrop"
    int textAlign;                            // "TextAlign"/"TextAlignV" bits
    int textExtent[2];                        // the text's length and width
    char* textLines;                          // UIDialog::SplitTextLines' result, 0 for one line
    int textLeftMargin;                       // "TextLMargin"
    int textTopMargin;                        // "TextTMargin"
    char* toolTipText;                        // "ToolTipText" / "LocalToolTipId"
    char controlName[0x32];                   // the .dtm section name (FindControl)
    unsigned char pad_0x126[0x128 - 0x126];   // controlName ends here; the int at +0x128 is 4-aligned
    int fontHandle;                           // its own HFONT ("FontName", "FontHeight")
    int ownsFont;
    char fontFace[0x158 - 0x130];
    int bold;
    int italic;
    int fontHeight;
    int transitionFrame;                      // the transition step's frame (or ANIM phase)
    int moveable;                             // "Moveable"
    UIAnim* stateImages[5];                   // "AnimNorm", "AnimFocus", "AnimPush", ...
    UIAnim* mouseAnim;                        // "MouseAnim", the cursor over the control
    UIAnim* fxAnimIn;                         // "FXAnimIn"
    UIAnim* fxAnimOut;                        // "FXAnimOut"
    UIControl* anchorControl;      // "Anchor"
    int relAnchor;                            // "RelAnchor"
    Sound* sounds[5];                         // "SoundNorm", "SoundFocus", "SoundPush", "SoundClick"
    Sound* slideSound;
    Sound* fxSoundIn;                         // "FXSoundIn"
    Sound* fxSoundOut;                        // "FXSoundOut"
    int* boundValue;                          // BindValue; written back by SyncBoundValue
    int backgroundRegion;
    int redrawFrames;                         // frames to redraw
    int needsRedraw;
    void* tabStops;                           // int table for the "|x" text codes (SplitTextLines)
    int field_0x1c8;
    TextureMap* drawnTexture;                 // the texture drawn
    int (UIControl::*transitionStep)(); // the running transition (slots 41-47)
    int heldButton;                           // the button ButtonDown stored (-1: none)
    int keyBind;                              // "KeyBind"
    int post3D;                               // "Pre3D" == 0
    int permanent;                            // "Permanent"
    unsigned char field_0x1e4[0x1e8 - 0x1e4];
    int wordWrap;                             // Draw uses DrawTextA DT_WORDBREAK when set
};

// RTTI: UIButton : UIControl (vtable 0x00552ce0; 0x1f0 bytes: gameui.cpp's
// `new` at 0x0046c019 and the UIScrollCtl ones push 0x1f0).
class UIButton : public UIControl {
public:
    UIButton(int id, CameraRect* area, UIDialog* owner);
    virtual ~UIButton();                      // 0x004732c0 (deleting wrapper 0x004732a0)
    virtual int ContainsPoint(tagPOINT point, int state);
    virtual void SetEnabled(int enable);
    virtual int ButtonUp(int button, int* position);

    // The images for the up, over, down, disabled and focus states.
    void SetStateImages(UIAnim* up, UIAnim* over, UIAnim* down, UIAnim* disabled);
    void SetNormalImage(UIAnim* image);
    void SetFocusImage(UIAnim* image);
    void SetPushImage(UIAnim* image);
    void SetDisabledImage(UIAnim* image);
    void SetSortList(UIListBox* list); // links a column button to its list (ProCircuitProcs.cpp)

    UIListBox* sortList;                      // the list a column button sorts (slot 56 sorts it)
};

// RTTI: UIStatic : UIControl (vtable 0x00553318; 0x1ec bytes, `new` at
// 0x0046cace): no members of its own.
class UIStatic : public UIControl {
public:
    UIStatic(int id, CameraRect* area, UIDialog* owner);
    virtual ~UIStatic();                      // 0x00478fb0 (deleting wrapper 0x00478f90)
    virtual int IsInteractive();
    virtual TextureMap* GetStateTexture(int state);
    virtual int ButtonDown(int button, int position); // (shared with UIStaticText)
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
    virtual void KillFocus(int next);
    virtual void UpdateNeedsRedraw(); // (shared with UIStaticText)
    virtual int Draw();
    virtual int ButtonDown(int button, int position);
    virtual int ButtonUp(int button, int* position); // (shared with UIScrollCtl)
    virtual void SyncBoundValue(int value); // writes the text back

    void SetClickSound(int value);
    void SetFullSound(int value);
    void BindTextBuffer(char* buffer, int size); // binds a text buffer (OptionProcs.cpp)
    void SetCapacity(int size);     // the text's capacity
    void SetEditText(char* text);   // sets the text
    char* GetEditText(char* buffer, int size); // copies the text
    void SetAcceptedCharacters(const char* characters); // the characters it accepts
    char FilterCharacter(char c);       // `c` if accepted (either case)
    void SetBackgroundColor(unsigned long color); // the background brush

    int textLength;
    int textCapacity;
    int field_0x1f4;
    int field_0x1f8;
    int textWidth;
    int textScrollX;                          // the text's x offset in the box (Draw, by textAlign)
    union {
        int field_0x204;
        Sound* clickSound;                    // the key click
    };
    union {
        int field_0x208;
        Sound* fullSound;                     // the "full" sound
    };
    void* backgroundBrush;                    // the background brush (HBRUSH)
    void* acceptedCharacters;
    int caretRect[4];                         // the caret's CameraRect (Draw); the IME composition position
    int boundBufferSize;                      // the bound buffer's size (0x00473820)
    int leadBytePending;                      // a DBCS lead byte was typed; the next key is its trail
    int dropTrailByte;                        // no room for the pending lead byte's trail
};

// RTTI: UIScrollCtl : UIButton (vtable 0x00552ef0; 0x1f0 bytes, `new` at
// 0x0046c070 and 0x0046c0c3): a scroll arrow; `type` 9 scrolls back, 10
// forwards. No members of its own.
class UIScrollCtl : public UIButton {
public:
    UIScrollCtl(int type, int id, CameraRect* area, UIDialog* owner);
    virtual ~UIScrollCtl();                   // 0x00474870 (deleting wrapper 0x00474850)
    virtual int ButtonDown(int button, int position);
    virtual int ButtonUp(int button, int* position);
    virtual void HandleTimer(int value);
};

// RTTI: UIScrollBar : UIControl (vtable 0x00552ff8; 0x220 bytes, `new` at
// 0x0046cc82; its constructor clears +0x1ec..+0x21c).
class UIScrollBar : public UIControl {
public:
    UIScrollBar(int type, int id, CameraRect* area, UIDialog* owner);
    virtual ~UIScrollBar();                   // 0x00474c50 (deleting wrapper 0x00474c30)
    virtual int Tick(float frameTime);
    virtual int Draw();
    virtual int ButtonDown(int button, int position);
    virtual int ButtonUp(int button, int* position);
    virtual void ButtonHeld(int button, int* position);
    virtual void SyncBoundValue(int value);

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
        float thumbOffset;                    // the thumb's offset along the track (pixels; clamped to
                                              // the track length less the thumb, added to screenArea)
    };
    int snapSteps;                            // the last step when the thumb snaps to steps (0 = free)
    int thumbWidth;
    int thumbHeight;
    int followedRow;                          // the followed list's first shown row (FollowList)
    int scrollRange;
    union {
        int field_0x204;
        UIAnim* trackImage;                   // the track image
    };
    int dragging;                             // drag event 0xf sent; ButtonUp sends 0x10 and clears it
    int dragX;                                // the last drag position (x)
    int dragY;                                // (y)
    float holdDelay;                          // 0.2 s; held that long in place, it sends event 0x11
    union {
        int field_0x218;
        float holdTime;                       // time held at one position
    };
    int reversed;                             // the thumb counts from the far end (set on the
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
    virtual int Draw();                   // draws the rows
    virtual void AdvanceImages();
    virtual void SetState(int state);
    virtual void RequestRedraw();
    virtual int OnKeyDown(int key);
    virtual int ButtonDown(int button, int position);
    virtual int ButtonUp(int button, int* position);
    virtual void ButtonHeld(int button, int* position);
    virtual void SyncBoundValue(int value);
    // Slots 65 and 66 are UIListBox's own (UIControl's vtable has 65 slots,
    // UIListBox's and UIDDLListBox's 67).
    virtual int SetSelectedRow(int row); // selects `row`
    virtual void ReportClick(int* handled); // reports a click (and a double click)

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

    int rowCount;
    int firstVisibleRow;
    int selectedRow;
    int field_0x1f8;
    int rowCapacity;
    int visibleRowCount;
    int lastPageRowCount;
    int selectColor;                          // "SelectColor"
    void* itemBrush;                          // "ItemBoxColor" brush (HBRUSH)
    void* selectBrush;                        // "SelectBoxColor" brush
    UIListBoxRow* rowTable;                   // the rows (OptionProcs.cpp)
    union {
        int field_0x218;
        UIListBox* selfList;                  // the list itself (constructor); CompareSortedRows reads it
    };
    int autoSort;                             // "AutoSort"
    int sorting;                              // 1 while Sort runs
    int selectable;                           // "Selectable"
    int allowWScroll;                         // "AllowWScroll"
    int dragStartX;                           // x where the AllowWScroll drag began (ButtonDown)
    int scrollOffsetX;                        // the rows' horizontal offset (<= 0)
    int dragOffsetX;                          // the drag in progress, added to +0x230 on ButtonUp
    int lastClickRow;                         // for the double click (slot 66)
    int lastClickTime;
    int partialRows;                          // a clipped last row is drawn and counted (provisional)
    int wrapScroll;                           // ScrollBy wraps around the rows (1 by default)
    int hoverRow;                             // the row under the cursor, framed (-1: none; slot 10)
    int (*sortCompare)(const void* a, const void* b); // the rows' sort order (SetSortCompare)
};

// RTTI: UIMultiState : UIControl (vtable 0x00553210; 0x1f8 bytes, `new` at
// 0x0046c2b4).
class UIMultiState : public UIControl {
public:
    UIMultiState(int id, CameraRect* area, UIDialog* owner);
    virtual ~UIMultiState();                  // 0x00478300 (deleting wrapper 0x004782e0)
    virtual void AdvanceImages();
    // Whether `point` is on an opaque pixel.
    virtual int ContainsPoint(tagPOINT point, int state);
    virtual int Draw();                   // draws
    virtual void SetState(int state);
    virtual int GetControlText(); // the selected state's text
    virtual int GetTextLength();
    virtual int GetTextLines();
    virtual void* GetTextExtent();
    virtual void UpdateNeedsRedraw();
    virtual TextureMap* GetStateTexture(int state);
    virtual void SyncBoundValue(int value);

    int GetSelectedState();              // 0x004755c0 (folded with UIScrollBar's): the current state
    int SetStateCount(int count);     // number of states
    void SetStateEntry(int index, UIAnim* image, const char* text);
    void SetStateTextFromResource(int index, void* module, int id); // a state's resource string
    void SetStateText(int index, const char* text);    // a state's text
    void SetCurrentState(int value);    // sets the current state
    void SelectNextState();             // the next selectable state
    virtual int ButtonDown(int button, int position);

    int stateCount;
    int selectedState;
    UIMultiStateEntry* stateTable;           // the states
};

// RTTI: UIStaticText : UIControl (vtable 0x00553420; 0x1ec bytes, `new` at
// 0x0046d033): no members of its own.
class UIStaticText : public UIControl {
public:
    UIStaticText(int id, CameraRect* area, UIDialog* owner, const char* text,
                 unsigned int color);
    virtual ~UIStaticText();                  // 0x004790f0 (deleting wrapper 0x004790d0)
    virtual void SetState(int state); // (shared with UIListBox)
    virtual int IsInteractive(); // (shared with UIStatic)
    virtual void UpdateNeedsRedraw();
    virtual int Draw();
    virtual int ButtonDown(int button, int position); // (shared with UIStatic)
};

// RTTI: UIRadioButton : UIMultiState (vtable 0x00553528; 0x1f8 bytes, `new`
// at 0x0046c982): no members of its own.
class UIRadioButton : public UIMultiState {
public:
    UIRadioButton(int id, CameraRect* area, UIDialog* owner);
    virtual ~UIRadioButton();                 // 0x004792d0 (deleting wrapper 0x004792b0)
    virtual int CreateControlIterator();      // iterates the "UIRadioButton"s
    virtual int ButtonDown(int button, int position);
    virtual void SyncBoundValue(int value);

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
    virtual void KillFocus(int next);
    virtual int ButtonDown(int button, int position);
    virtual void ButtonHeld(int button, int* position);

    UIDropDownList* ownerList;
};

// RTTI: UIDDLStatic : UIStatic (vtable 0x00553738; 0x1f0 bytes, new'd three
// times by UIDropDownList's constructor): a drop-down list's text. Its
// destructor is the compiler's (0x0047ae80, which UIVideoStatic shares).
class UIDDLStatic : public UIStatic {
public:
    UIDDLStatic(int id, CameraRect* area, UIDialog* owner, UIDropDownList* list);
    virtual void KillFocus(int next);

    UIDropDownList* ownerList;
};

// RTTI: UIDDLButton : UIButton (vtable 0x00553840; 0x1f4 bytes, `new` at
// 0x00479f2a): a drop-down list's button. Its destructor is the compiler's.
class UIDDLButton : public UIButton {
public:
    UIDDLButton(int id, CameraRect* area, UIDialog* owner, UIDropDownList* list);
    virtual void KillFocus(int next);
    virtual int ButtonDown(int button, int position);

    UIDropDownList* ownerList;
};

// RTTI: UIDDLListBox : UIListBox (vtable 0x00553948; 0x254 bytes, `new` at
// 0x00479f6b): a drop-down list's list. Its destructor is the compiler's.
class UIDDLListBox : public UIListBox {
public:
    UIDDLListBox(int id, int rows, CameraRect* area, UIDialog* owner,
                 UIDropDownList* list);
    virtual void KillFocus(int next);
    virtual int SetSelectedRow(int row);
    virtual void ReportClick(int* handled);

    UIDropDownList* ownerList;
};

// RTTI: UIDropDownList : UIStaticText (vtable 0x00553a58; 0x21c bytes, `new`
// at 0x0046d109).
class UIDropDownList : public UIStaticText {
public:
    // Creates the parts (button, list box, scroll bar and three statics).
    UIDropDownList(int id, CameraRect* area, UIDialog* owner, const char* text, unsigned int color);
    virtual ~UIDropDownList();                // 0x0047a1f0 (deleting wrapper 0x0047a1d0)
    virtual int IsInteractive(); // (shared body: returns 1)
    virtual void KillFocus(int next);
    virtual void SetAttachId(int id);
    virtual int ButtonDown(int button, int position);
    virtual void SyncBoundValue(int value);
    virtual int GetWidth();
    virtual int GetHeight();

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

    UIDDLButton* buttonPart;
    UIDDLStatic* staticPart0;                 // the static parts
    UIDDLStatic* staticPart1;
    UIDDLStatic* staticPart2;
    UIDDLListBox* listPart;                   // the list box (OptionProcs.cpp)
    UIDDLScrollBar* scrollBarPart;
    int rowHeight;
    int isOpen;
    int openArea[4];                          // the dropped-down CameraRect, button to list bottom (LayoutParts)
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
    virtual int Draw();                   // copies the movie's frame
    // Plays `file`; `done` is called with `owner` at its end.
    int PlayMovie(const char* file, int restart, void (*done)(UIDialog* dialog), UIDialog* owner);

    MediaControl* moviePlayer;                // the player
    int frameRect[4];                         // the frame's source rectangle
};

// RTTI: UIProgressBar : UIStatic (vtable 0x00553c68; 0x204 bytes, new'd by
// dlgprocs.cpp's LoadingDlg).
class UIProgressBar : public UIStatic {
public:
    UIProgressBar(int flags, CameraRect* area, UIDialog* owner);
    virtual ~UIProgressBar();                 // 0x0047b090 (deleting wrapper 0x0047b070)
    virtual int Draw();                   // draws the bar and its percentage
    virtual TextureMap* GetStateTexture(int state);
    void StepProgress(int redraw);            // one step on
    void SetBarTexture(int texture, int owned); // the bar's texture (a TextureMap*)

    float progressFraction;                   // the part done (0..1)
    int stepCount;                            // steps (LoadingDlg sets 20)
    int stepsDone;                            // steps done (0x0047b370)
    TextureMap* barTexture;
    int showPercentage;
    int ownsBarTexture;                       // owns +0x1f8
};
