// GameUi.h
//
// The dialog controls: buttons, statics, text boxes, scroll bars, list boxes,
// multi-state and radio buttons, drop-down lists, the movie and progress
// controls, and the animated images and timers they use. gameui.cpp
// implements them.
#ifndef GAME_UI_H
#define GAME_UI_H

#include "GameObject.h"
#include "MediaControl.h"

class GUIManager;
struct IDirectDrawSurface7;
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

// A list box row: a line of text or an image.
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

// One image of a UIAnim: a texture or a sound.
class UIFrame : public BaseObject {
public:
    // Loads image `file`.
    UIFrame(const char* file, void* textures, int soundGroup, int duplicates, void* palette);
    // Loads image `id` from a resource module.
    UIFrame(void* module, int id, void* textures, int soundGroup, int skip, int duplicates, void* palette);
    virtual ~UIFrame();
    // Loads the image at `offset` of `stream`; 0 when it fails.
    int LoadFromStream(void* stream, int offset, void* palette);

    int isSound;                              // 1: a sound, not an image
    int frameWidth;
    int frameHeight;
    Sound* frameSound;
    TextureMap* frameTexture;
    int ownsSound;                            // owns frameSound
    int frameTextures;                        // the TextureMapManager the texture is made in
};

// A control's image for one state: up to 49 UIFrames played in turn. A
// dialog's image sections are UIAnims (FindSectionObject).
class UIAnim : public BaseObject {
public:
    UIAnim(void* textures, void* palette);
    virtual ~UIAnim();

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

// A dialog timer. Each time periodTime milliseconds have passed, the
// dialog's Tick calls targetControl's HandleTimer, or sends the dialog a
// timer event when there is no control.
class UITimer : public BaseObject {
public:
    UITimer(int id, int time, UIControl* control)
    {
        timerId = id;
        periodTime = time;
        elapsedTime = 0;
        targetControl = control;
    }
    virtual ~UITimer();

    int timerId;
    int elapsedTime;
    int periodTime;
    UIControl* targetControl;      // the control told
};

// The parent of a dialog's controls.
class UICtlContainer : public GameObject {
public:
    UICtlContainer() : GameObject(1) {}
    virtual ~UICtlContainer();
    virtual int OnControlRelease(ControlEvent* event, InputButtonState* entry);
    virtual int OnControlPress(ControlEvent* event, InputButtonState* entry);
};

// One state of a UIMultiState. The multi-state's text getters read the
// selected state's entry the way UIControl's read controlText to textLines.
struct UIMultiStateEntry {
    UIAnim* image;
    UIAnim* focusImage;
    char* text;
    int textLength;                           // strlen(text) (GetTextLength returns it)
    int selectable;
    int textExtent[2];                        // the text's length and width
    char* textLines;
};

// A dialog control. The dialog procedures find controls by name as
// UIControls and cast them to the derived control a method belongs to.
class UIControl : public GameObject {
public:
    // `type` is the control kind (5 a static, 12 a static text).
    UIControl(int type, int id, CameraRect* area, UIDialog* owner);
    virtual ~UIControl();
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
    // Whether the pointer can hover it (EnterHover, and UpdateHoverAt for a
    // HitTest hit); UIStatic's returns 0.
    virtual int IsInteractive();
    // The pointer moved over it (the GUI user's hoverControl is not yet
    // this): state 1, sound 1, the tool tip.
    virtual int EnterHover();
    virtual void LeaveHover(int next); // state 0 if enabled, hides the tool tip
    // GUIUser calls it on the focused control with the control taking
    // the focus (or 0); the edit box reports kDialogEditDone.
    virtual void KillFocus(int next);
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
    // OnControlPress calls ButtonDown with the pressed button (and the
    // pointer position), OnControlRelease calls ButtonUp on release, and Tick
    // calls ButtonHeld each frame while heldButton is set (a KeyBind press
    // calls ButtonDown, then ButtonUp).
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

    // The dialog loader passes the control's .dtm keys to these.
    void SetText(const char* text);           // copies `text`, measures it
    void SetTextFromResource(void* module, int id); // LoadStringA(`module`, `id`)
    void Show(int show, int animate);         // the loader's "Show"; ChoiceDlg hides empty buttons
    void SetFontColor(unsigned int color);    // "TextColor"
    void SetTextAlign(int flags);             // "TextAlign" and "TextAlignV" bits
    void SetImageFile(int state, const char* file); // a new UIAnim from `file`
    void SetImage(int state, void* image);    // a state's UIAnim
    int IsEnabled();                          // returns enabled
    void SetSound(int index, Sound* sound);   // "SoundNorm", "SoundFocus", "SoundPush", "SoundClick"
    void SetAnchor(UIControl* anchor, int relative); // "Anchor" and "RelAnchor"
    UIControl* FindLastAnchor(UIControl* none); // the last linked control
    void SetShapeBounds(int value);           // "ShapeBounds"
    void SetTextDrop(int value);              // "TextDrop"
    void SetDropColor(int value);             // "DropColor"
    void SetName(const char* name);           // the .dtm section name
    char* GetName();
    void StoreRenderContext(RenderTarget* value) { renderContext = value; }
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
    // first, then hovers this one if it is hit and interactive.
    int UpdateHoverAt(int* position);

    int screenArea[4];                        // bounds on the screen (ScaleArea)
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
    // The dialog loader stores the control's .dtm keys ("GroupId",
    // "AttachId", "TextColor", ...) in the members named after them.
    int controlType;                          // 5 static, 7/8 scroll bar, 11 edit box, 12 static text (FindControl's filter)
    int currentState;                         // state (image index)
    int savedState;                           // state before disabling
    int transitionState;                      // 0 idle, 1 showing, 2 hiding (Show, RunTransition;
                                              // MainDlg's Tick waits for its menu animation to clear it)
    int enabled;                              // "Enable" (SetEnabled)
    int shown;                                // Show's flag; drawing and hit tests skip hidden controls
    int eventCode;
    int groupId;                              // "GroupId" (UIDialog::EnableGroup, ShowGroup)
    int attachId;                             // "AttachId" (SetAttachId; lists and their scroll bars share it)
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
    int transitionType;                       // StartTransition's type (106 picks AnimInStep or AnimOutStep)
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
    unsigned char pad_0x126[0x128 - 0x126];   // padding after controlName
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
    int (UIControl::*transitionStep)(); // the running transition (GrowStep to AnimOutStep)
    int heldButton;                           // the button ButtonDown stored (-1: none)
    int keyBind;                              // "KeyBind"
    int post3D;                               // "Pre3D" == 0
    int permanent;                            // "Permanent"
    unsigned char field_0x1e4[0x1e8 - 0x1e4];
    int wordWrap;                             // Draw uses DrawTextA DT_WORDBREAK when set
};

// A push button. A list's column button sorts the list.
class UIButton : public UIControl {
public:
    UIButton(int id, CameraRect* area, UIDialog* owner);
    virtual ~UIButton();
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

    UIListBox* sortList;                      // the list a column button sorts (ButtonUp sorts it)
};

// A static image; the pointer does not hover it.
class UIStatic : public UIControl {
public:
    UIStatic(int id, CameraRect* area, UIDialog* owner);
    virtual ~UIStatic();
    virtual int IsInteractive();
    virtual TextureMap* GetStateTexture(int state);
    virtual int ButtonDown(int button, int position);
};

// A text entry box with a caret.
class UIEditBox : public UIControl {
public:
    // `size` is the text's capacity.
    UIEditBox(int id, CameraRect* area, UIDialog* owner, int size, int keyClickSound, int fullTextSound);
    virtual ~UIEditBox();
    virtual int OnChar(int character);
    virtual int OnKeyDown(int key);
    virtual void KillFocus(int next);
    virtual void UpdateNeedsRedraw();
    virtual int Draw();
    virtual int ButtonDown(int button, int position);
    virtual int ButtonUp(int button, int* position);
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
    int boundBufferSize;                      // the bound buffer's size (BindTextBuffer)
    int leadBytePending;                      // a DBCS lead byte was typed; the next key is its trail
    int dropTrailByte;                        // no room for the pending lead byte's trail
};

// A scroll arrow: `type` 9 scrolls back, 10 forwards.
class UIScrollCtl : public UIButton {
public:
    UIScrollCtl(int type, int id, CameraRect* area, UIDialog* owner);
    virtual ~UIScrollCtl();
    virtual int ButtonDown(int button, int position);
    virtual int ButtonUp(int button, int* position);
    virtual void HandleTimer(int value);
};

// A scroll bar or a slider: a thumb dragged along a track.
class UIScrollBar : public UIControl {
public:
    UIScrollBar(int type, int id, CameraRect* area, UIDialog* owner);
    virtual ~UIScrollBar();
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

// A list of text and image rows, with a selection.
class UIListBox : public UIControl {
public:
    // `rows` is the row capacity (it passes (id, area, owner) on
    // to UIControl from its first, third and fourth arguments).
    UIListBox(int id, int rows, CameraRect* area, UIDialog* owner);
    virtual ~UIListBox();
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
    virtual int SetSelectedRow(int row); // selects `row`
    virtual void ReportClick(int* handled); // reports a click (and a double click)

    int GetFirstVisibleRow();              // the first row shown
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
    void SetRowTextColor(unsigned int color, int row); // row -1: the control's
    void SetSelectBoxColor(unsigned int color); // "SelectBoxColor"
    char* GetRowText(int row);                // (-1: the selected one)
    int AddRow(const char* text, int data, int rowFlags); // adds a row ("Item%d")
    int CountVisibleRows();                   // the rows that fit from the first shown
    int ReserveRows(int rows);      // grows the rows to `rows`
    void SetRowText(int row, const char* text);
    int AddImageFileRow(const char* file, int data, int loadImage, int rowFlags);
    int AddImageRow(UIAnim* image, int data, int rowFlags); // "Item%d" starting with '@'
    int RemoveRow(int row);
    void RemoveAllRows();
    void SetSortCompare(int (*compare)(const void* a, const void* b)); // qsort callback
    void Sort(int force);                         // qsorts the rows
    void SetSelectable(int value);                // "Selectable"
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
    int dragOffsetX;                          // the drag in progress, added to scrollOffsetX on ButtonUp
    int lastClickRow;                         // for the double click (ReportClick)
    int lastClickTime;
    int partialRows;                          // a clipped last row is drawn and counted
    int wrapScroll;                           // ScrollBy wraps around the rows (1 by default)
    int hoverRow;                             // the row under the cursor, framed (-1: none; Tick)
    int (*sortCompare)(const void* a, const void* b); // the rows' sort order (SetSortCompare)
};

// A button that steps through states, each with its own image and text.
class UIMultiState : public UIControl {
public:
    UIMultiState(int id, CameraRect* area, UIDialog* owner);
    virtual ~UIMultiState();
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

    int GetSelectedState();              // the current state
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

// A line of static text.
class UIStaticText : public UIControl {
public:
    UIStaticText(int id, CameraRect* area, UIDialog* owner, const char* text,
                 unsigned int color);
    virtual ~UIStaticText();
    virtual void SetState(int state);
    virtual int IsInteractive();
    virtual void UpdateNeedsRedraw();
    virtual int Draw();
    virtual int ButtonDown(int button, int position);
};

// A radio button; selecting one clears the others of its group.
class UIRadioButton : public UIMultiState {
public:
    UIRadioButton(int id, CameraRect* area, UIDialog* owner);
    virtual ~UIRadioButton();
    virtual int CreateControlIterator();      // iterates the "UIRadioButton"s
    virtual int ButtonDown(int button, int position);
    virtual void SyncBoundValue(int value);

    int SelectInGroup(int index);     // selects radio button `index` (1-based) of the group
    int GetGroupSelection();              // the group's selected button (1-based), 0 when none
};

// A drop-down list's scroll bar. Its destructor is the compiler's.
class UIDDLScrollBar : public UIScrollBar {
public:
    UIDDLScrollBar(int type, int id, CameraRect* area, UIDialog* owner,
                   UIDropDownList* list);
    virtual void KillFocus(int next);
    virtual int ButtonDown(int button, int position);
    virtual void ButtonHeld(int button, int* position);

    UIDropDownList* ownerList;
};

// A drop-down list's text. Its destructor is the compiler's.
class UIDDLStatic : public UIStatic {
public:
    UIDDLStatic(int id, CameraRect* area, UIDialog* owner, UIDropDownList* list);
    virtual void KillFocus(int next);

    UIDropDownList* ownerList;
};

// A drop-down list's button. Its destructor is the compiler's.
class UIDDLButton : public UIButton {
public:
    UIDDLButton(int id, CameraRect* area, UIDialog* owner, UIDropDownList* list);
    virtual void KillFocus(int next);
    virtual int ButtonDown(int button, int position);

    UIDropDownList* ownerList;
};

// A drop-down list's list. Its destructor is the compiler's.
class UIDDLListBox : public UIListBox {
public:
    UIDDLListBox(int id, int rows, CameraRect* area, UIDialog* owner,
                 UIDropDownList* list);
    virtual void KillFocus(int next);
    virtual int SetSelectedRow(int row);
    virtual void ReportClick(int* handled);

    UIDropDownList* ownerList;
};

// A drop-down list: a text that opens a list box with its scroll bar.
class UIDropDownList : public UIStaticText {
public:
    // Creates the parts (button, list box, scroll bar and three statics).
    UIDropDownList(int id, CameraRect* area, UIDialog* owner, const char* text, unsigned int color);
    virtual ~UIDropDownList();
    virtual int IsInteractive();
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
    UIDDLButton* GetButtonPart();             // the button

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

//! codegen: an accessor, defined after the class -> GAMEUI.md#uidropdownlistgetbuttonpart
inline UIDDLButton* UIDropDownList::GetButtonPart() { return buttonPart; }

// A control that plays a movie. Its destructor is the compiler's.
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

// The loading dialog's progress bar.
class UIProgressBar : public UIStatic {
public:
    UIProgressBar(int flags, CameraRect* area, UIDialog* owner);
    virtual ~UIProgressBar();
    virtual int Draw();                   // draws the bar and its percentage
    virtual TextureMap* GetStateTexture(int state);
    void StepProgress(int redraw);            // one step on
    void SetBarTexture(int texture, int owned); // the bar's texture (a TextureMap*)

    float progressFraction;                   // the part done (0..1)
    int stepCount;                            // steps (LoadingDlg sets 20)
    int stepsDone;                            // steps done (StepProgress)
    TextureMap* barTexture;
    int showPercentage;
    int ownsBarTexture;                       // owns barTexture
};

#endif
