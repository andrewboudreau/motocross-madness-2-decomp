// InGameProcs.h
//
// The dialogs shown during a race: the exit menu, the pause box and the
// replay controls.
#ifndef IN_GAME_PROCS_H
#define IN_GAME_PROCS_H

#include "DialogProc.h"

// Formats `seconds` as "hh:mm:ss.ss" ("00:00:00.00" for 0 and
// FLT_MAX). VCRDlg and the ghost and replay file lists call it.
void FormatTime(char* text, float seconds);

// The race's exit menu: restart, leave the race or go back to it.
class ExitDlg : public UIDialog {
public:
    ExitDlg() : UIDialog(1, "messbox2.dtm") {}
    void HandleEvent(DialogEvent* event);
};

// The pause box; its one button goes back to the race.
class ContinueDlg : public UIDialog {
public:
    ContinueDlg() : UIDialog(1, "messbox2.dtm") {}
    void HandleEvent(DialogEvent* event);
};

// The replay controls.
class VCRDlg : public UIDialog {
public:
    VCRDlg(int flags, const char* resource) : UIDialog(flags, resource) {}
    virtual int Tick(float frameTime);
    virtual int OnControlPress(ControlEvent* event, InputButtonState* entry);
    void HandleEvent(DialogEvent* event);
    void ShowReplayMode();             // shows the replay mode on the toggles

    int leftForMenu;                          // set when the replay is left for kMenuMain; kDialogClose then keeps the cursors shown
};

#endif
