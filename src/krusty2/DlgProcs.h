// DlgProcs.h
//
// The front-end dialogs of dlgprocs.cpp: the main menu, the single player
// pages, the profile, intro, credits and loading screens, the ghost and
// replay files, and their message boxes. Each dialog handles its messages in
// HandleEvent.
#ifndef DLG_PROCS_H
#define DLG_PROCS_H

#include "DialogProc.h"
#include "KrustyUI.h"

// qsort orders of list rows by the number in their text (ascending,
// descending).
int CompareRowNumbersAscending(const void* a, const void* b);
int CompareRowNumbersDescending(const void* a, const void* b);

// Makes the profile selected in "LstProfiles" current; 0 when
// none is selected.
int UseSelectedProfile(DialogEvent* event);

// Closes `dialog` (CreditsVidDlg passes it as a callback).
void CloseDialogCallback(UIDialog* dialog);

// Label the four "ButStats" buttons from string ids or with texts (a zero
// argument leaves the button).
void SetStatsButtonResources(DialogEvent* event, int resource1, int resource2, int resource3,
                             int resource4);
void SetStatsButtonTexts(DialogEvent* event, const char* text1, const char* text2, const char* text3,
                         const char* text4);
// Empties the four "LstStats" lists; AddStatsRows adds a row to each (a zero
// argument skips the list).
void ClearStatsLists(DialogEvent* event);
void AddStatsRows(DialogEvent* event, const char* row1, const char* row2, const char* row3,
                  const char* row4);

// The main menu.
class MainDlg : public UIDialog {
public:
    MainDlg() : UIDialog(1, "mainmenu.dtm") {}
    void HandleEvent(DialogEvent* event);
    virtual int Tick(float frameTime);
    void FillProfileList();             // fills "LstProfiles"
    void ShowCurrentProfile();             // shows the current profile

    UIVideoStatic* movieControl;              // the movie control
    unsigned char field_0x7f5c[0x7f60 - 0x7f5c];
    UIControl* menuSingleAnimation; // "MenuSingleAnimation"
    UIControl* menuMultiAnimation; // "MenuMultiAnimation"
    UIControl* menuUserAnimation;  // "MenuUserAnimation"
    int singleMenuOpen;                       // "MenuSingle" toggles it and MenuSingleAnimation
    int multiMenuOpen;                        // "MenuMulti" toggles it and MenuMultiAnimation
    int userMenuOpen;                         // "MenuUserProfile" toggles it and MenuUserAnimation
    int movieRestartPending;                  // restart the movie once the delay passes
    float movieRestartTime;                   // seconds counted towards the 4 s restart delay
};

// Asks for the kind of TCP/IP connection: LAN or Internet.
class ChooseTCPMethodDlg : public UIDialog {
public:
    ChooseTCPMethodDlg() : UIDialog(1, "messbox2.dtm") {}
    void HandleEvent(DialogEvent* event);
};

// New user information: points a new player at the Bike & Rider page.
class NewbieDlg : public UIDialog {
public:
    NewbieDlg() : UIDialog(1, "messbox2.dtm") {}
    void HandleEvent(DialogEvent* event);
};

// Warns that the current profile cannot be deleted.
class NoDelCurProfileDlg : public UIDialog {
public:
    NoDelCurProfileDlg() : UIDialog(1, "messbox2.dtm") {}
    void HandleEvent(DialogEvent* event);
};

class BackgroundImage;
class SPEventDlg;
class SPBikeRiderDlg;
class SPRaceInfoDlg;

// The single player screen. It hosts three pages: Event, Bike & Rider and
// Race Info.
class SinglePlayerDlg : public UIDialog {
public:
    SinglePlayerDlg() : UIDialog(1, "SPBase.dtm") {}
    void HandleEvent(DialogEvent* event);
    void OpenPage(int page);     // opens page `page` (0..2)

    SPEventDlg* eventPage;                    // SPEventDlg page
    SPBikeRiderDlg* bikeRiderPage;            // SPBikeRiderDlg page
    SPRaceInfoDlg* raceInfoPage;              // SPRaceInfoDlg page
};


// The single player Event page.
class SPEventDlg : public UIDialog {
public:
    SPEventDlg() : UIDialog(1, "SPEvent.dtm") {}
    void HandleEvent(DialogEvent* event);
    void ShowRaceModeControls();             // shows the controls for the race mode
    void ApplyEventType();             // applies the chosen event type
    void SyncValues(int apply);     // stores (or shows) the event settings
    void ListGhosts();             // lists the ghosts for the track
    int AddGhost(const char* path); // adds a ghost; 0 when unusable
    void ForgetGhosts();             // forgets the ghosts

    KrustyVCRHeader* ghostHeaders;    // the ghost files' headers
    int ghostHeaderCount;                     // their count
    char** ghostPaths;                        // the ghost files' paths
    int ghostPathCount;                       // their count
};

// The single player Bike & Rider page.
class SPBikeRiderDlg : public UIDialog {
public:
    SPBikeRiderDlg() : UIDialog(1, "SPBikeR.dtm") {}
    void HandleEvent(DialogEvent* event);
    // Dragging the bike preview turns it.
    virtual int OnControlRelease(ControlEvent* event, InputButtonState* entry);
    virtual int OnControlPress(ControlEvent* event, InputButtonState* entry);
    virtual int Tick(float frameTime);                 // turns the bike view
    virtual int RenderPre3D();                // names the chosen bike's and rider's textures
    // Hides KrustyUI's scene as the page goes.
    virtual void MarkPendingRelease();
    void SyncValues(int apply);     // stores the chosen bike and rider
    void FillBikeRiderLists();             // fills the bike and rider lists
    void PaintPlateNumber(int number);   // paints the plate number on every bike
    void ApplyChosenRider();                  // marks the rider changed; RenderPre3D retextures it
    void ApplyChosenBike();                   // shows the chosen bike and loads its class's garage defaults

    Vector3 viewEye;                          // the bike view's eye
    Vector3 viewTarget;                       // and target
    float viewDistance;                       // their distance
    int previewRegion;                        // background region
    int previewDragged;                       // the bike preview was dragged
    int previewDragging;                      // the bike preview is being dragged
    int idleMotionPlaying;                    // the rider's idle motion is playing
    int bikeChanged;                          // the bike changed
    int riderChanged;                         // the rider changed
    CameraRect previewArea;                   // the bike preview's area
};

// The single player Race Info page.
class SPRaceInfoDlg : public UIDialog {
public:
    SPRaceInfoDlg() : UIDialog(1, "SPRInfo.dtm") {}
    void HandleEvent(DialogEvent* event);
};

// The credits movie.
class CreditsVidDlg : public UIDialog {
public:
    CreditsVidDlg() : UIDialog(1, "credits.dtm") {}
    void HandleEvent(DialogEvent* event);

    UIVideoStatic* movieControl;              // the credits movie
};

// Set when the player skips the intro (any control press in
// Intro1Dlg, or in Intro2Dlg/Intro3Dlg once they ran a frame); Intro1Dlg's
// init sets it when the intro movie is turned off. Intro2Dlg then goes to the
// main menu instead of Intro3Dlg, and both end before their 3 seconds.
extern int g_IntroSkipped;

// The second intro screen.
class Intro2Dlg : public UIDialog {
public:
    Intro2Dlg() : UIDialog(1, "intro2.dtm") {}
    void HandleEvent(DialogEvent* event);
    virtual int Tick(float frameTime);
    virtual int OnControlPress(ControlEvent* event, InputButtonState* entry);

    int framesShown;                          // frames shown
    float secondsShown;                       // seconds shown
    int frameRan;                             // set once a frame has run
};

// The third intro screen.
class Intro3Dlg : public UIDialog {
public:
    Intro3Dlg() : UIDialog(1, "intro3.dtm") {}
    void HandleEvent(DialogEvent* event);
    virtual int Tick(float frameTime);
    virtual int OnControlPress(ControlEvent* event, InputButtonState* entry);

    float secondsShown;                       // seconds shown
    int frameRan;                             // set once a frame has run
};

// A message box that edits one line of text.
class EditBoxDlg : public UIDialog {
public:
    EditBoxDlg() : UIDialog(1, "messbox1.dtm") {}
    void HandleEvent(DialogEvent* event);
    // Sets the title and prompt and edits `buffer` (`size` bytes).
    void Edit(const char* title, const char* prompt, char* buffer, int size);
    // The same with string resource ids (used when nonzero).
    void EditWithResources(const char* title, int titleId, const char* prompt, int promptId, char* buffer,
                           int size);

    char* editBuffer;                         // the edited text
    int editBufferSize;                       // its size
};

// The overlay over a demo replay. BikeRace::Create shows it when it plays a
// replay with KrustyUI's playingDemo set.
class DemoDlg : public UIDialog {
public:
    // Defined in DemoDlg.h, which bikerace.cpp includes.
    //! codegen: declared only; an inline body here changes SelectGamePicProcs.cpp's code -> DIALOGPROCS.md#demodlg
    inline DemoDlg();
    void HandleEvent(DialogEvent* event);
    virtual int Tick(float frameTime);
    virtual int OnControlPress(ControlEvent* event, InputButtonState* entry);
};

// The loading dialog's timer events since EventManager::LoadEvent succeeded
// (Tick then starts the dialog's timer; the dialog ends at 10).
extern int g_LoadingTimerTicks;
// Set once LoadEvent succeeded; while it is clear Tick loads on its third
// frame.
extern int g_LoadingEventLoaded;
// Only cleared with the other two; nothing else uses it.
extern int g_UnknownGlobal59ae88;

// The message 0xcc a network player sends when its race fails to load.
struct LoadFailedMessage {
    int header;                               // SendRaw writes the type byte and the sequence number here
    int playerId;                             // the sender's player id
};

// Loads the race while it is shown.
class LoadingDlg : public UIDialog {
public:
    explicit LoadingDlg(int flags) : UIDialog(flags, "loading.dtm") {}
    void HandleEvent(DialogEvent* event);
    virtual int Tick(float frameTime);

    int framesShown;                          // frames shown
};

// The loading screens per event type; each only names its own resource.
class LoadSupercrossDlg : public LoadingDlg {
public:
    explicit LoadSupercrossDlg(int flags);
};
class LoadEnduroDlg : public LoadingDlg {
public:
    explicit LoadEnduroDlg(int flags);
};
class LoadQuarryDlg : public LoadingDlg {
public:
    explicit LoadQuarryDlg(int flags);
};
class LoadNationalsDlg : public LoadingDlg {
public:
    explicit LoadNationalsDlg(int flags);
};
class LoadTagDlg : public LoadingDlg {
public:
    explicit LoadTagDlg(int flags);
};
class LoadBajaDlg : public LoadingDlg {
public:
    explicit LoadBajaDlg(int flags);
};

// dplobby.h's DPCOMPORTADDRESS (VC6's DPLOBBY.H predates it, so it is
// declared here like Net.h's other DirectPlay records): CreateAddress passes
// it as the DPAID_ComPort element. BuildComPortAddress fills it from
// SerialPopupDlg's selections before CreateAddress builds a DPSPGUID_SERIAL
// address.
struct NetComPortAddress {
    int port;                                 // port
    int baudRate;                             // baud rate
    int stopBits;                             // stop bits
    int parity;                               // parity
    int flowControl;                          // flow control
};
void BuildComPortAddress(struct SerialSettings* settings, NetComPortAddress* address);

// Creates the profile named in "EditBox" (or reports that it
// exists).
void CreateProfile(DialogEvent* event);

// Asks for the profile name.
class UserNameDlg : public UIDialog {
public:
    UserNameDlg() : UIDialog(1, "messbox1.dtm") {}
    void HandleEvent(DialogEvent* event);
};

// The profile already exists: load it, or create a new one.
class ProfileExistsDlg : public UIDialog {
public:
    ProfileExistsDlg() : UIDialog(1, "messbox2.dtm") {}
    void HandleEvent(DialogEvent* event);
};

// Asks whether to remove the profile.
class RemoveProfileDlg : public UIDialog {
public:
    RemoveProfileDlg() : UIDialog(1, "messbox2.dtm") {}
    void HandleEvent(DialogEvent* event);
};

// gameui.cpp: resizes a DebugMalloc'd block (also declared in
// ProCircuitProcs.h).
void* ResizeDebugBlock(void* block, unsigned int size);

class GhostFilesDlg;
class ReplayFilesDlg;

// Hosts the ghost and replay file pages.
class GhostReplayDlg : public UIDialog {
public:
    GhostReplayDlg() : UIDialog(1, "GRBase.dtm") {}
    void HandleEvent(DialogEvent* event);
    void OpenPage(int page);     // opens page `page` (0 ghosts, 1 replays)

    GhostFilesDlg* ghostPage;                 // GhostFilesDlg page
    ReplayFilesDlg* replayPage;               // ReplayFilesDlg page
};

// The ghost files page.
class GhostFilesDlg : public UIDialog {
public:
    GhostFilesDlg() : UIDialog(1, "GhostFil.dtm") {}
    void HandleEvent(DialogEvent* event);
    void ListGhostFiles();             // lists the ghost files
    int AddGhostFile(const char* path); // adds a ghost file; 0 when unusable
    void RaceSelectedGhost();             // races the selected ghost

    KrustyVCRHeader* fileHeaders;     // the files' headers
    int fileHeaderCount;                      // their count
    char** filePaths;                         // the files' paths
    int filePathCount;                        // their count
    char editedDescription[0x20];             // the description being edited
};

// The replay files page.
class ReplayFilesDlg : public UIDialog {
public:
    ReplayFilesDlg() : UIDialog(1, "ReplyFil.dtm") {}
    void HandleEvent(DialogEvent* event);
    void ListReplayFiles();             // lists the replay files
    int AddReplayFile(const char* path); // adds a replay file; 0 when unusable
    void PlaySelectedReplay();             // plays the selected replay

    KrustyVCRHeader* fileHeaders;     // the files' headers
    int fileHeaderCount;                      // their count
    char** filePaths;                         // the files' paths
    int filePathCount;                        // their count
    char editedDescription[0x20];             // the description being edited
};

#endif
