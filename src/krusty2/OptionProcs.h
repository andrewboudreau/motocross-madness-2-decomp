// OptionProcs.h
//
// The options dialogs of OptionProcs.cpp: the options dialog and its pages,
// the advanced graphics settings, and the settings restore with its message
// box. Each dialog handles its messages in HandleEvent; SyncValues with 1
// reads the controls back into the settings, with 0 shows the settings.
#ifndef OPTION_PROCS_H
#define OPTION_PROCS_H

#include "DialogProc.h"

struct TrackGameInterfaceOptions;
struct TrackGameSoundOptions;
struct TrackGameGraphicsOptions;
struct TrackGameControlOptions;
struct TrackGameGarageOptions;

// The options dialogs edit these copies of TrackGame's settings blocks:
// OptionsDlg copies TrackGame's garage, game, sound, graphics and control
// settings and its Message0..9 texts into them when it opens and back when
// it closes, and the pages bind their controls to them. HandleMenuOk also
// commits the game, sound and graphics copies when their page's OK is
// pressed.
extern TrackGameInterfaceOptions g_EditedGameSettings;
extern TrackGameSoundOptions g_EditedSoundSettings;
extern TrackGameGraphicsOptions g_EditedGraphicsSettings;
extern TrackGameControlOptions g_EditedControlSettings;
extern TrackGameGarageOptions g_EditedGarageSettings;
extern char g_EditedMessages[10][128]; // Message0..9, a copy of the mode's resourceStrings

// The engine sizes (cc) of the five bike classes, 125, 250, 400, 500 and
// 600 (the "125cc 2-stroke" .. "600cc 4-stroke" rows), shared with other
// files and read by the inline class lookup below.
extern int g_BikeClassEngineSizes[5];

// The bike class of an engine size, which many files look up.
inline int BikeClassOf(int cc)
{
    if (cc <= g_BikeClassEngineSizes[0])
        return 0;
    if (cc >= g_BikeClassEngineSizes[4])
        return 4;
    for (int i = 1; i < 4; i++) {
        if (cc > g_BikeClassEngineSizes[i - 1] && cc < g_BikeClassEngineSizes[i + 1])
            return i;
    }
    return 1;
}

// The Game page.
class OptGameSettingsDlg : public UIDialog {
public:
    OptGameSettingsDlg() : UIDialog(1, "OptGame.dtm") {}
    virtual void HandleEvent(DialogEvent* event);
    virtual void SyncValues(int save);
};

// The Graphics page.
class OptGraphicsDlg : public UIDialog {
public:
    OptGraphicsDlg() : UIDialog(1, "OptGraph.dtm") {}
    virtual void HandleEvent(DialogEvent* event);
    virtual void SyncValues(int save);
};

// The advanced graphics settings, which the options dialog's Advanced button
// opens.
class OptAdvancedGraphicsDlg : public UIDialog {
public:
    OptAdvancedGraphicsDlg() : UIDialog(1, "OptAdvG.dtm") {}
    virtual void HandleEvent(DialogEvent* event);
    // SyncValues is UIDialog's.
};

// The Sound page.
class OptSoundDlg : public UIDialog {
public:
    OptSoundDlg() : UIDialog(1, "OptSound.dtm") {}
    virtual void HandleEvent(DialogEvent* event);
    virtual void SyncValues(int save);
    void ApplySoundSettings();             // applies the sound settings
};

// The text of input `code` of `kind` for list row `row` (empty, and 0, when
// a row below 4 is given a kind other than 0).
int GetInputText(int row, int kind, int code, char* text);

// The Controls page. While waitingForInput is set the dialog waits for a
// key, button or axis to map (OnControlRelease and OnControlPress take the
// input).
class OptControlsDlg : public UIDialog {
public:
    OptControlsDlg() : UIDialog(1, "OptCont.dtm") {}
    virtual int OnControlRelease(ControlEvent* event, InputButtonState* entry);
    virtual int OnControlPress(ControlEvent* event, InputButtonState* entry);
    virtual void HandleEvent(DialogEvent* event);
    virtual void SyncValues(int save);
    void ListMappedKeys();             // lists the mapped keys
    void ColorListRows();             // colours the list rows
    void MapMovedInput();             // maps a moved axis or mouse direction
    void EndInputWait();             // ends the wait for input

    float axisValuesAtWait[6];                // joystick axis values when the wait began
    int waitingForInput;                      // waiting for input to map
    int inputWaitPending;                     // the 250 ms timer before the input wait runs
    int joystickIsKind3;                      // the active joystick has device kind 3
};

// The Garage page.
class OptGarageDlg : public UIDialog {
public:
    OptGarageDlg() : UIDialog(1, "OptGar.dtm") {}
    virtual void HandleEvent(DialogEvent* event);
    virtual void SyncValues(int save);
    void FillCurveList();             // fills DDLCurves
    void EqSliderMoved(UIControl* slider); // an SldEQ slider moved
    void ShowCurve();             // shows the curve

    int curveSum;                             // sum of the curve values shown
};

// The Messages page: the ten chat messages.
class OptMessagesDlg : public UIDialog {
public:
    OptMessagesDlg() : UIDialog(1, "OptMess.dtm") {}
    virtual void HandleEvent(DialogEvent* event);
    // SyncValues is UIDialog's.
};

// KrustyUI's bikes (bikeCount of them) as OptionsDlg reads them.
struct OptionsBikeRecord {
    unsigned char field_0x00[0x8c];
    int engineSize;                           // engine size (cc), as KrustyUIBikeRecord's
    unsigned char fourStroke[0x94 - 0x90];    // KrustyUIBikeRecord::fourStroke ("BikeFourStroke_%02d")
};

// The options dialog. Its tabs open the six pages, and the page pointers
// hold the open ones.
class OptionsDlg : public UIDialog {
public:
    OptionsDlg() : UIDialog(1, "OptBase.dtm") {}
    virtual void HandleEvent(DialogEvent* event);
    // SyncValues is UIDialog's.
    void OpenPage(int page);     // opens page `page` (0..5)

    OptGameSettingsDlg* gameSettingsPage;
    OptGraphicsDlg* graphicsPage;
    OptSoundDlg* soundPage;
    OptControlsDlg* controlsPage;
    OptMessagesDlg* messagesPage;
    OptGarageDlg* garagePage;
};

// Restores the settings: the factory ones, or another profile's. The
// options dialog's Restore button opens it.
class GlobalSettingsDlg : public UIDialog {
public:
    GlobalSettingsDlg() : UIDialog(1, "GlobSet.dtm") {}
    virtual void HandleEvent(DialogEvent* event);
    // SyncValues is UIDialog's.
    void ListOtherProfiles();             // lists the other profiles
};

// Asks whether to restore all user settings.
class ConfirmRestoreDlg : public UIDialog {
public:
    ConfirmRestoreDlg() : UIDialog(1, "messbox2.dtm") {}
    virtual void HandleEvent(DialogEvent* event);
    // SyncValues is UIDialog's.
};

#endif
