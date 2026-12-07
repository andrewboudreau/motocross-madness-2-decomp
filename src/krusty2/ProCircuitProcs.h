#ifndef PRO_CIRCUIT_PROCS_H
#define PRO_CIRCUIT_PROCS_H

#include "DialogProc.h"
#include "MatrixUtil.h"
#include "ProCircuit.h"

class BackgroundImage;

// ProCircuitProcs.cpp (D:\aardvark\VC\krusty2\ProCircuitProcs.cpp): the pro
// circuit dialogs' message procedures (their vtable slot 29) and helpers.
// The dialog classes are RTTI names (all : UIDialog); members, sizes and
// method names are provisional. PCStartupDlg, PCCentralDlg and PCLastRaceDlg
// have their type descriptors in other files' data; the others in this
// file's.

// cdecl 0x0047b570 (gameui.cpp): resizes a DebugMalloc'd block (also
// declared by krustyui.cpp).
void* ResizeDebugBlock(void* block, unsigned int size);

// dlgprocs.cpp's 0x0044b0a0 / 0x0044b0e0 (declared in DlgProcs.h too):
// qsort orders of list rows by their number, ascending / descending.
int CompareRowNumbersAscending(const void* a, const void* b);
int CompareRowNumbersDescending(const void* a, const void* b);

// 0x004d4b20 / 0x004d4b60: qsort orders of list rows by the number after
// their first character ("$%d" cash; ascending / descending).
int CompareCashAscending(const void* a, const void* b);
int CompareCashDescending(const void* a, const void* b);

// Opens the dialog the career's state calls for (KrustyUI
// 0x0049a105 calls it too).
void OpenCareerDialog();

// One row of the rankings 0x004d8c40 sorts (with 0x004d8c20).
struct CircuitPointsRank {
    int points;                               // points
    int racer;                                // racer
};

// qsort order of CircuitPointsRank rows, most points first.
int CompareRankPoints(const void* a, const void* b);


// RTTI: PCBonusTrackDlg : UIDialog (vtable 0x00557434; 0x7f58 bytes).
class PCBonusTrackDlg : public UIDialog {
public:
    PCBonusTrackDlg() : UIDialog(1, "PCDeal.dtm") {}
    void HandleEvent(DialogEvent* event);
};

// RTTI: PCBailoutDlg : UIDialog (vtable 0x005573b0; 0x7f64 bytes): offers
// to cover a missing entry fee.
class PCBailoutDlg : public UIDialog {
public:
    PCBailoutDlg() : UIDialog(1, "PCDeal.dtm") {}
    void HandleEvent(DialogEvent* event);

    int entryFee;                             // the entry fee
    int playerCash;                           // the player's cash
    int cashShortfall;                        // the difference
};

// RTTI: PCFinishedDlg : UIDialog (vtable 0x005574bc; 0x7f58 bytes): the
// final standings.
class PCFinishedDlg : public UIDialog {
public:
    PCFinishedDlg() : UIDialog(1, "PCFinish.dtm") {}
    void HandleEvent(DialogEvent* event);
};

// RTTI: PCBunnyDlg : UIDialog (vtable 0x0055732c; 0x7f64 bytes).
class PCBunnyDlg : public UIDialog {
public:
    PCBunnyDlg() : UIDialog(1, "PCDeal.dtm") {}
    void HandleEvent(DialogEvent* event);

    int entryFee;                             // the entry fee
    int playerCash;                           // the player's cash
    int loanAmount;                           // fee - cash + debt, the loan offered
};

// RTTI: PCFailedDlg : UIDialog (vtable 0x005572a8; 0x7f58 bytes).
class PCFailedDlg : public UIDialog {
public:
    PCFailedDlg() : UIDialog(1, "PCTrans.dtm") {}
    void HandleEvent(DialogEvent* event);
};

// RTTI: PCLastRaceDlg : UIDialog (vtable 0x00554a90): the last race's
// results.
class PCLastRaceDlg : public UIDialog {
public:
    PCLastRaceDlg() : UIDialog(1, "PCLRace.dtm") {} // inline (KrustyUI 0x00499b20)
    void HandleEvent(DialogEvent* event);
    void PayOutRace();             // pays out the race
};

// RTTI: PCCompleteDlg : UIDialog (vtable 0x00557014; 0x7f58 bytes).
class PCCompleteDlg : public UIDialog {
public:
    PCCompleteDlg() : UIDialog(1, "PCTrans.dtm") {}
    void HandleEvent(DialogEvent* event);
};

// RTTI: PCNewEventDlg : UIDialog (vtable 0x00556f90; 0x7f58 bytes).
class PCNewEventDlg : public UIDialog {
public:
    PCNewEventDlg() : UIDialog(1, "PCTrans.dtm") {}
    void HandleEvent(DialogEvent* event);
};

// RTTI: PCCentralNextDlg : UIDialog (vtable 0x0055711c; 0x7f58 bytes): the
// next race page of PCCentralDlg.
class PCCentralNextDlg : public UIDialog {
public:
    PCCentralNextDlg() : UIDialog(1, "PCCNext.dtm") {}
    void HandleEvent(DialogEvent* event);
};

// RTTI: PCCentralBikeRiderDlg : UIDialog (vtable 0x005571a0; 0x7f9c bytes):
// the bike and rider page of PCCentralDlg.
// Its layout follows MPBikeRiderDlg's (SelectGamePicProcs.h). Slots 13 and 26
// (0x004d77d0, 0x004d72a0) are shared with MPBikeRiderDlg (26 also with
// SPBikeRiderDlg) by identical-code folding; the kept copies sit among this
// file's code.
class PCCentralBikeRiderDlg : public UIDialog {
public:
    PCCentralBikeRiderDlg() : UIDialog(1, "PCCBikeR.dtm") {}
    virtual int Tick(float frameTime);                 // turns the bike view
    virtual int RenderPre3D();                // applies the chosen bike and rider skins
    virtual void MarkPendingRelease();        // hides the bike view
    // Slots 22 and 23: 0x0044fab0 and 0x0044fa00, folded with
    // SPBikeRiderDlg::OnControlRelease and OnControlPress.
    virtual int OnControlRelease(ControlEvent* event, InputButtonState* entry);
    virtual int OnControlPress(ControlEvent* event, InputButtonState* entry);
    void HandleEvent(DialogEvent* event);
    void SyncValues(int apply);     // stores the chosen bike and rider
    void FillBikeRiderLists();             // fills the bike and rider lists
    void PaintPlateNumber(int number);   // paints the plate number on every bike
    void ApplyChosenRider();             // takes the chosen rider
    void ApplyChosenBike();             // applies the chosen bike

    Vector3 viewEye;                          // the bike view's eye
    Vector3 viewTarget;                       // and target
    float viewDistance;                       // their distance
    int previewRegion;                        // background region
    int previewDragged;                       // the bike preview was dragged (or ChkAutoRotate is off)
    int previewDragging;                      // the bike preview is being dragged
    int idleMotionPlaying;                    // the rider's idle motion is playing
    int bikeChanged;                          // the bike changed
    int riderChanged;                         // the rider changed
    RECT previewArea;                         // the bike view
};

// RTTI: PCCentralStandingsDlg : UIDialog (vtable 0x00557224; 0x7f58 bytes):
// the standings page of PCCentralDlg.
class PCCentralStandingsDlg : public UIDialog {
public:
    PCCentralStandingsDlg() : UIDialog(1, "PCCStand.dtm") {}
    void HandleEvent(DialogEvent* event);
};

// RTTI: PCCentralDlg : UIDialog (vtable 0x00554a0c; 0x7f64 bytes): the
// career's hub with its three pages.
class PCCentralDlg : public UIDialog {
public:
    PCCentralDlg() : UIDialog(1, "PCC.dtm") {}
    void HandleEvent(DialogEvent* event);
    void OpenPage(int page);     // opens page `page` (0..2)

    PCCentralNextDlg* nextPage;
    PCCentralBikeRiderDlg* bikeRiderPage;
    PCCentralStandingsDlg* standingsPage;
};

// RTTI: PCNewDlg : UIDialog (vtable 0x00557098; 0x7f68 bytes): asks for a
// new career's name, class, difficulty and number of opponents.
class PCNewDlg : public UIDialog {
public:
    PCNewDlg() : UIDialog(1, "PCNew.dtm") {}
    void HandleEvent(DialogEvent* event);
    // Where the answers go.
    void SetAnswerTargets(char* name, int* difficulty, int* bikeClass, int* opponents);

    char* careerName;                         // name (64 bytes)
    int* difficultyChoice;                    // "RadLODEasy" group
    int* bikeClassChoice;                     // "RadClass125" group
    int* opponentsChoice;                     // "OpponentsListBox" row
};

// RTTI: PCStartupDlg : UIDialog (vtable 0x00551a10): lists the saved
// careers (ui\profile\<player>\*.pc) and starts or continues one.
class PCStartupDlg : public UIDialog {
public:
    PCStartupDlg() : UIDialog(1, "PCStart.dtm") {} // 0x8074 bytes (PCCentralDlg 0x004d6125)
    void HandleEvent(DialogEvent* event);
    void EnableButtons();             // enables the buttons
    void FillLists();             // fills the lists
    // Adds `circuit` as row `row` of the lists.
    void AddCircuitRow(ProCircuit* circuit, int row);
    void FreeFileNames();             // frees the file names

    char** careerFiles;                       // career file names
    int careerFileCount;                      // their count
    char newCareerName[0x100];                // new career's name
    int chosenDifficulty;                     // PCNewDlg answer: difficulty
    int chosenBikeClass;                      // PCNewDlg answer: bike class
    int chosenOpponentsRow;                   // PCNewDlg answer: opponents row
    ChoiceDlg* deleteRunningChoice;           // delete confirmation (running careers)
    ChoiceDlg* deleteFinishedChoice;          // delete confirmation (finished careers)
};

#endif
