#pragma once

#include "GameObject.h"
#include "KrustyVCRHeader.h"
#include "MatrixUtil.h"

class Camera;
class RenderTarget;
class D3DIMSoultreeCharacter;
struct KrustyUIModelRecord;
struct KrustyUIBikeRecord;

// Shared GUI manager and user declarations. Legacy view names are aliases;
// object storage and methods belong to the existing GUI implementations.
class GUIManager;
class GUIUser;
typedef GUIManager KrustyUIGuiManager;
typedef GUIUser KrustyUIGuiUser;

// LoadingDlg publishes its UIDialog base at +0x490.
class UIDialog;

// 0x54-byte record in KrustyUI's +0x60 list (appended by 0x0049ba70): a
// track list row; SelectGamePicProcs.cpp passes the scene number, series and
// .env name.
struct KrustyUITrackEntry {
    int directoryIndex;                       // +0x0  the track directory entry (SelectGamePicProcs.cpp passes it to GetEntryStem)
    int scene;                                // +0x04: scene number; copied to the settings' trackNumber
    int series;                               // +0x08
    int trackFileTime;                        // +0xC  copied to the race settings' trackFileTime (SelectGamePicProcs.cpp); the host passes ReadSceneName's x
    int trackFileSize;                        // +0x10  copied to the race settings' trackFileSize; the host passes ReadSceneName's y
    char fileName[64];                        // +0x14: the track's .env name
};

// RTTI: KrustyUI : GameObject (vtable 0x0055488c; 0x1364 bytes, the size
// TrackGame slot 4 allocates). Its constructor 0x004987f0 writes the vtable.
// Only the members TrackGame calls are declared.
class KrustyUI : public GameObject {
public:
    explicit KrustyUI(int flags);
    virtual ~KrustyUI();                      // 0x0049b470 (deleting wrapper 0x00498880)
    virtual void Disable();
    virtual void Enable();
    virtual int Tick(float frameTime);
    virtual int OnActivate();
    virtual int OnControlPress(ControlEvent* event, InputButtonState* entry);
    virtual int OnNetworkMessage(int type, void* data, int from, int to, int flags);
    virtual int AttachRenderContext(void* context);
    void ShowScene(GameObject* parent); // shows the +0x464 scene
    void HideScene();             // hides it
    // 0x0049b560 / 0x0049b7f0 (bikerace.cpp passes TrackGame+0x1f2c and
    // +0x1f6c): copy `name` to `text` (`size` bytes) and return 1 when it is
    // an archive entry or a file (in "Res" when it has no directory; then
    // `text` gets that path). Otherwise `text` gets a random bike (+0x50) or
    // rider (+0x58) name and they return 0.
    int ResolveBikeFile(const char* name, char* text, int size);
    int ResolveRiderFile(const char* name, char* text, int size);
    void ShowCursors();
    void HideCursors();
    void OpenExitDialog();             // opens the exit dialog
    // Fills `names` with `count` distinct random short strings.
    void MakeRandomNames(const char** names, int count);
    // Picks `count` distinct random bikes and riders for the AI
    // racers (bikes near the player's class).
    void PickRandomRacers(int* bikeChoices, int count, int* riderChoices);
    // Appends an entry to +0x60; returns its index.
    int AddEntry(int directoryIndex, int scene, int series, const char* name, int fileTime, int fileSize);
    void Shutdown();             // shutdown (the destructor's first step)
    void ClearEntries();             // frees +0x60
    void LoadGarageTables();             // loads the garage tables
    void LoadBikesAndRiders();                // bikes.pb and riders.pb
    GameObject* Create(RenderTarget* target, int showIntro);
    void BuildGarageScene(int value);
    void OpenMenu(int menu);                                       // opens a menu
    void StepProgressBar();
    // Records the finished race in the high-score tables
    // (TrackGame+0x3400): table 0, then 1 and 2 by laps (5, 10) or, in
    // modes 0 and 4, by the +0x140 setting (5.0, 10.0).
    void RecordRaceResults();
    void RecordHighScoreTable(int table);

    KrustyUIGuiManager* gui;                  // +0x2c: the GUIManager (constructor 0x00485190)
    int returnMenu;                           // +0x30: DlgProcs.cpp saves currentMenu here (events 0x104/0x105) and reopens it
    int previousMenu;                         // +0x34: OpenMenu saves currentMenu here before opening menu 0xd0
    int trackRecordReturnMenu;                // +0x38: menu the 0x911 track-record dialog reopens (0x0045314d); only the constructor writes it (0). Tier 3
    int currentMenu;                          // +0x3c: set by OpenMenu
    int replayAvailable;                      // +0x40: BikeRace 0x00420b00 sets it after closing a replay VCR; shows "ButViewReplay"
    int demoEnded;                            // +0x44: BikeRace sets it at race end while playingDemo is set; DemoDlg slot 10 closes on it; cleared by EventManager 0x0045cdc0
    // Lists that LoadBikesAndRiders reads from bikes.pb and riders.pb.
    KrustyUIModelRecord* manufacturers;       // +0x48: "Manufacturer_%02d" entries; freed by the destructor
    int manufacturerCount;                    // +0x4c
    KrustyUIBikeRecord* bikes;                // +0x50: each manufacturer's bikes
    int bikeCount;                            // +0x54
    KrustyUIModelRecord* riders;              // +0x58: "Rider_%02d" entries
    int riderCount;                           // +0x5c
    KrustyUITrackEntry* entries;            // +0x60: also freed by 0x0049bb80
    int entryCount;                           // +0x64: entries in +0x60
    // Garage tables per bike class (OptionProcs.cpp's OptGarageDlg), read
    // from presets.pb by 0x0049a540 (keys in the comments).
    int standardCurves[5][3][11];             // +0x68: standard curves ("Category_%dPreset_%d" RPM%05d)
    int rpmLowerLimit[5];                     // +0x2fc: "RPMLowerLimit"
    int rpmUpperLimit[5];                     // +0x310: "RPMUpperLimit"
    int bandMaxima[5][11];                    // +0x324: band maxima ("Category_%d" RPM%05d)
    int hpSum[5];                             // +0x400: total of the bands ("HPSum")
    int rpmStep[5];                           // +0x414: RPM step: a tenth of the limits' range
    int weight[5];                            // +0x428: "Weight"
    int minRange[5];                          // +0x43c: slider minimum ("MinRange")
    int maxRange[5];                          // +0x450: slider maximum (the largest band maximum)
    GameObject* garageScene;                  // +0x464: the garage scene (built by 0x00498cf0); released by 0x004999b0
    Camera* garageCamera;                     // +0x468: made current while +0x464 is shown
    D3DIMSoultreeCharacter* riderPreview; // +0x46c: the rider preview (dlgprocs.cpp SPBikeRiderDlg slot 13)
    D3DIMSoultreeCharacter* garageCharacter; // +0x470: the garage character (dlgprocs.cpp SPBikeRiderDlg slot 10)
    Vector3 garageFocus;                      // +0x474: the +0x464 scene's focus (SelectGamePicProcs.cpp)
    unsigned char riderPosition[0x48c - 0x480]; // +0x480: the rider model's position, a Vector3 (bytes kept; 0x00498cf0)
    int profileLoaded;                        // +0x48c: set once a profile is loaded or saved (UiInfo.cpp LoadProfile/SaveProfile)
    UIDialog* progressDialog;                 // +0x490: the dialog holding "ProgressBar" (DlgProcs.cpp sets and clears it)
    void* savedInputContext;                  // +0x494: ImmAssociateContext's result (DlgProcs.cpp), restored to the window (EventManager 0x0045e710)
    int allowIme;                             // +0x498: "AllowIME" registry flag (0x00498cf0)
    int field_0x49c;
    int field_0x4a0;
    int field_0x4a4;
    int playingDemo;                          // +0x4a8: the attract demo plays "ui\demo.rpl" with the credits.dtm dialog (bikerace.cpp 0x00417ed0); LeaveMenusForRace clears it
    int field_0x4ac;
    int userNameDialogOpen;                   // +0x4b0: set while UserNameDlg is open (DlgProcs.cpp)
    // +0x4b4: the header of the ghost raced against. SPEventDlg::SyncValues
    // (0x0044e6c0) copies the chosen ghost's header here whole, and
    // SinglePlayerDlg::HandleEvent (0x0044cf20) copies its race settings to
    // TrackGame+0x2d70 for a ghost race.
    KrustyVCRHeader ghostHeader;              // +0x4b4..+0x1364
};
