// ProCircuitProcs.h
//
// The pro circuit career's dialogs: starting or continuing a career, the
// career's hub and its pages, the offers between races and the results.
#ifndef PRO_CIRCUIT_PROCS_H
#define PRO_CIRCUIT_PROCS_H

#include "DialogProc.h"
#include "MatrixUtil.h"
#include "ProCircuit.h"

class BackgroundImage;

// Resizes a DebugMalloc'd block (gameui.cpp's; krustyui.cpp declares it
// too).
void* ResizeDebugBlock(void* block, unsigned int size);

// dlgprocs.cpp's qsort orders of list rows by their number, ascending and
// descending (DlgProcs.h declares them too).
int CompareRowNumbersAscending(const void* a, const void* b);
int CompareRowNumbersDescending(const void* a, const void* b);

// qsort orders of list rows by the number after their first character (the
// "$%d" cash), ascending and descending.
int CompareCashAscending(const void* a, const void* b);
int CompareCashDescending(const void* a, const void* b);

// Opens the dialog the career's state calls for; KrustyUI::OpenMenu calls it
// too.
void OpenCareerDialog();

// One row of the rankings PayOutRace sorts.
struct CircuitPointsRank {
    int points;                               // points
    int racer;                                // racer
};

// qsort order of CircuitPointsRank rows, most points first.
int CompareRankPoints(const void* a, const void* b);


// The bonus-track offer.
class PCBonusTrackDlg : public UIDialog {
public:
    PCBonusTrackDlg() : UIDialog(1, "PCDeal.dtm") {}
    void HandleEvent(DialogEvent* event);
};

// Offers to cover a missing entry fee.
class PCBailoutDlg : public UIDialog {
public:
    PCBailoutDlg() : UIDialog(1, "PCDeal.dtm") {}
    void HandleEvent(DialogEvent* event);

    int entryFee;                             // the entry fee
    int playerCash;                           // the player's cash
    int cashShortfall;                        // the difference
};

// The final standings.
class PCFinishedDlg : public UIDialog {
public:
    PCFinishedDlg() : UIDialog(1, "PCFinish.dtm") {}
    void HandleEvent(DialogEvent* event);
};

// Offers a loan of the entry fee less the cash, plus the debts.
class PCBunnyDlg : public UIDialog {
public:
    PCBunnyDlg() : UIDialog(1, "PCDeal.dtm") {}
    void HandleEvent(DialogEvent* event);

    int entryFee;                             // the entry fee
    int playerCash;                           // the player's cash
    int loanAmount;                           // fee - cash + debt, the loan offered
};

// The career's failure notice; it goes on to the final standings.
class PCFailedDlg : public UIDialog {
public:
    PCFailedDlg() : UIDialog(1, "PCTrans.dtm") {}
    void HandleEvent(DialogEvent* event);
};

// The last race's results.
class PCLastRaceDlg : public UIDialog {
public:
    PCLastRaceDlg() : UIDialog(1, "PCLRace.dtm") {}
    void HandleEvent(DialogEvent* event);
    void PayOutRace();             // pays out the race
};

// The career's completion notice; it goes on to the final standings.
class PCCompleteDlg : public UIDialog {
public:
    PCCompleteDlg() : UIDialog(1, "PCTrans.dtm") {}
    void HandleEvent(DialogEvent* event);
};

// Introduces the series the career moves on to.
class PCNewEventDlg : public UIDialog {
public:
    PCNewEventDlg() : UIDialog(1, "PCTrans.dtm") {}
    void HandleEvent(DialogEvent* event);
};

// The next race page of PCCentralDlg.
class PCCentralNextDlg : public UIDialog {
public:
    PCCentralNextDlg() : UIDialog(1, "PCCNext.dtm") {}
    void HandleEvent(DialogEvent* event);
};

// The bike and rider page of PCCentralDlg; its members are MPBikeRiderDlg's
// (SelectGamePicProcs.h).
class PCCentralBikeRiderDlg : public UIDialog {
public:
    PCCentralBikeRiderDlg() : UIDialog(1, "PCCBikeR.dtm") {}
    virtual int Tick(float frameTime);                 // turns the bike view
    virtual int RenderPre3D();                // applies the chosen bike and rider skins
    virtual void MarkPendingRelease();        // hides the bike view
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

// The standings page of PCCentralDlg.
class PCCentralStandingsDlg : public UIDialog {
public:
    PCCentralStandingsDlg() : UIDialog(1, "PCCStand.dtm") {}
    void HandleEvent(DialogEvent* event);
};

// The career's hub with its three pages.
class PCCentralDlg : public UIDialog {
public:
    PCCentralDlg() : UIDialog(1, "PCC.dtm") {}
    void HandleEvent(DialogEvent* event);
    void OpenPage(int page);     // opens page `page` (0..2)

    PCCentralNextDlg* nextPage;
    PCCentralBikeRiderDlg* bikeRiderPage;
    PCCentralStandingsDlg* standingsPage;
};

// Asks for a new career's name, class, difficulty and number of opponents.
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

// Lists the saved careers (ui\profile\<player>\*.pc) and starts or
// continues one.
class PCStartupDlg : public UIDialog {
public:
    PCStartupDlg() : UIDialog(1, "PCStart.dtm") {}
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
