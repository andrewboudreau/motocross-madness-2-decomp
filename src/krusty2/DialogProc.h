// DialogProc.h
//
// What the dialog procedures share: the event a dialog's procedure receives,
// the bike-class garage loader, the menus' button handlers and the message
// boxes.
#ifndef DIALOG_PROC_H
#define DIALOG_PROC_H

#include "GameUi.h"
#include "GUIManager.h"
#include "UIDialog.h"

// The event a dialog's procedure receives. Kind 9 is a notification from a
// child dialog (UIDialog::NotifyParent), with its code in `code`.
struct DialogEvent {
    int code;                                 // notification code
    const char* controlName;                  // the control a command comes from
    int kind;                                 // (DialogEventKind)
    UIDialog* dialog;                         // the dialog the message is for
    GUIManager* gui;                          // (OptionsDlg opens its sub-dialogs on it)
    UIControl* control;            // the sending control (VCRDlg)
    int param;                                // message argument.  kDialogInit: SendInitEvent's argument
                                              // (ProfileExistsDlg/RemoveProfileDlg print it as a name, OptionsDlg
                                              // picks a page from it, MainDlg tests 0x63).  Kinds 11/12: the
                                              // control sends 1; a handler that clears it (OptControlsDlg)
                                              // skips the control's default key handling.
    int key;                                  // kind 11: the WM_CHAR character (UIControl::OnChar); kind 12: the WM_KEYDOWN virtual-key code (OnKeyDown)
    int handled;                              // set to 1 once handled
};

// The current garage settings, which the game mode keeps as bytes.
#define UNKNOWN_GARAGE_SETTINGS ((TrackGameGarageOptions*)g_TrackGame->mode.garageOptions)

// Loads bike class `bikeClass`'s garage defaults (KrustyUI's tables) and its
// chosen power curve into the garage settings, counting the bands with
// `band`. The bike dialogs of dlgprocs.cpp, SelectGamePicProcs.cpp and
// ProCircuitProcs.cpp use it. Needs TrackGame.h and OptionProcs.h.
//! codegen: a macro, so that the bands are counted with the caller's loop counter -> DIALOGPROCS.md#dialogproch
#define UNKNOWN_APPLY_BIKE_CLASS(bikeClass, band)                                                     \
    {                                                                                                 \
        UNKNOWN_GARAGE_SETTINGS->firstBand = g_TrackGame->ui->rpmLowerLimit[bikeClass];      \
        UNKNOWN_GARAGE_SETTINGS->lastBand = g_TrackGame->ui->rpmUpperLimit[bikeClass];      \
        UNKNOWN_GARAGE_SETTINGS->bandStep = g_TrackGame->ui->rpmStep[bikeClass];      \
        UNKNOWN_GARAGE_SETTINGS->weight = g_TrackGame->ui->weight[bikeClass];      \
        int curve = g_TrackGame->mode.garageCurveChoice[bikeClass];                              \
        for (band = 0; band < 11; band++) {                                                           \
            if (curve < 3)                                                                            \
                UNKNOWN_GARAGE_SETTINGS->eqBands[band] =                                           \
                    g_TrackGame->ui->standardCurves[bikeClass][curve][band];                    \
            else                                                                                      \
                UNKNOWN_GARAGE_SETTINGS->eqBands[band] =                                           \
                    g_TrackGame->mode.customGarageCurves[bikeClass][curve - 3][band];             \
        }                                                                                             \
    }

// The menus' button handlers, in dlgprocs.cpp; a procedure passes them its
// menu and the event.
void HandleMenuCancel(int menu, DialogEvent* event); // Cancel button / Esc for `menu`
void HandleMenuOk(int menu, DialogEvent* event);     // OK button / Enter for `menu`
void HandleMenuMiddle(int menu, DialogEvent* event); // ContinueDlg's "ButMiddle" for `menu` (its only caller)

// A message box: a title, a message and up to three buttons (messbox2.dtm).
class ChoiceDlg : public UIDialog {
public:
    ChoiceDlg() : UIDialog(1, "messbox2.dtm") {}
    // Sets up the title, the message and the three buttons, each
    // from a text or (when its id is nonzero) a string resource id.
    void SetTextsOrResources(const char* title, int titleId, const char* prompt, int promptId,
                             const char* left, int leftId, const char* middle, int middleId,
                             const char* right, int rightId);
    // Sets the title, the message and the buttons' texts (an empty
    // button text hides the button).
    void SetTexts(const char* title, const char* prompt, const char* left,
                  const char* middle, const char* right);
    void HandleEvent(DialogEvent* event);
};

// Asks for the name of the network session to host (messbox1.dtm); the
// host-or-join and wait-or-call dialogs open it.
class SessionDlg : public UIDialog {
public:
    SessionDlg() : UIDialog(1, "messbox1.dtm") {}
    void HandleEvent(DialogEvent* event);
};

#endif
