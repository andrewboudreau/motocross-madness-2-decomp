#ifndef IN_GAME_PROCS_H
#define IN_GAME_PROCS_H

#include "DialogProc.h"

// InGameProcs.cpp (__FILE__ 0x0056c5cc): the in-game menu dialogs' message
// procedures (their vtable slot 29) and the VCR dialog. Names are
// provisional; the classes are RTTI names.

// Formats `seconds` as "hh:mm:ss.ss" ("00:00:00.00" for 0 and
// FLT_MAX). VCRDlg and dlgprocs.cpp (0x00454919, 0x00455427) call it.
void FormatTime(char* text, float seconds);

// RTTI: ExitDlg : UIDialog (vtable 0x00554ca0).
class ExitDlg : public UIDialog {
public:
    ExitDlg() : UIDialog(1, "messbox2.dtm") {} // inline (KrustyUI 0x00499b20)
    void HandleEvent(DialogEvent* event);
};

// RTTI: ContinueDlg : UIDialog (vtable 0x00554d24).
class ContinueDlg : public UIDialog {
public:
    ContinueDlg() : UIDialog(1, "messbox2.dtm") {} // inline (KrustyUI 0x00499b20)
    void HandleEvent(DialogEvent* event);
};

// RTTI: VCRDlg : UIDialog (vtable 0x00550d94): the replay controls.
class VCRDlg : public UIDialog {
public:
    // Inline at bikerace.cpp's `new` (0x00420650, line 0x1073).
    VCRDlg(int flags, const char* resource) : UIDialog(flags, resource) {}
    virtual int Tick(float frameTime);
    // 0x00532890, folded with Wrecker::OnControlPress. It skips
    // UIDialog's version and goes straight to GameObject's.
    virtual int OnControlPress(ControlEvent* event, InputButtonState* entry);
    void HandleEvent(DialogEvent* event);
    void ShowReplayMode();             // shows the replay mode on the toggles

    int leftForMenu;                          // set when the replay is left for kMenuMain; kDialogClose then keeps the cursors shown. Tier 2
};

#endif
