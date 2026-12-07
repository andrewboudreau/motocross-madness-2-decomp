#ifndef KRUSTY_UI_H
#define KRUSTY_UI_H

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

// Record in KrustyUI's +0x60 list (appended by 0x0049ba70): a
// track list row; SelectGamePicProcs.cpp passes the scene number, series and
// .env name.
struct KrustyUITrackEntry {
    int directoryIndex;                       // the track directory entry (SelectGamePicProcs.cpp passes it to GetEntryStem)
    int scene;                                // scene number; copied to the settings' trackNumber
    int series;
    int trackFileTime;                        // copied to the race settings' trackFileTime (SelectGamePicProcs.cpp); the host passes ReadSceneName's x
    int trackFileSize;                        // copied to the race settings' trackFileSize; the host passes ReadSceneName's y
    char fileName[64];                        // the track's .env name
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

    KrustyUIGuiManager* gui;                  // the GUIManager (constructor 0x00485190)
    int returnMenu;                           // dlgprocs.cpp saves currentMenu here (events 0x104/0x105) and reopens it
    int previousMenu;                         // OpenMenu saves currentMenu here before opening menu 0xd0
    int trackRecordReturnMenu;                // menu the 0x911 track-record dialog reopens (0x0045314d); only the constructor writes it (0). Tier 3
    int currentMenu;                          // set by OpenMenu
    int replayAvailable;                      // BikeRace 0x00420b00 sets it after closing a replay VCR; shows "ButViewReplay"
    int demoEnded;                            // BikeRace sets it at race end while playingDemo is set; DemoDlg slot 10 closes on it; cleared by EventManager 0x0045cdc0
    // Lists that LoadBikesAndRiders reads from bikes.pb and riders.pb.
    KrustyUIModelRecord* manufacturers;       // "Manufacturer_%02d" entries; freed by the destructor
    int manufacturerCount;
    KrustyUIBikeRecord* bikes;                // each manufacturer's bikes
    int bikeCount;
    KrustyUIModelRecord* riders;              // "Rider_%02d" entries
    int riderCount;
    KrustyUITrackEntry* entries;            // also freed by 0x0049bb80
    int entryCount;                           // entries in +0x60
    // Garage tables per bike class (OptionProcs.cpp's OptGarageDlg), read
    // from presets.pb by 0x0049a540 (keys in the comments).
    int standardCurves[5][3][11];             // standard curves ("Category_%dPreset_%d" RPM%05d)
    int rpmLowerLimit[5];                     // "RPMLowerLimit"
    int rpmUpperLimit[5];                     // "RPMUpperLimit"
    int bandMaxima[5][11];                    // band maxima ("Category_%d" RPM%05d)
    int hpSum[5];                             // total of the bands ("HPSum")
    int rpmStep[5];                           // RPM step: a tenth of the limits' range
    int weight[5];                            // "Weight"
    int minRange[5];                          // slider minimum ("MinRange")
    int maxRange[5];                          // slider maximum (the largest band maximum)
    GameObject* garageScene;                  // the garage scene (built by 0x00498cf0); released by 0x004999b0
    Camera* garageCamera;                     // made current while +0x464 is shown
    D3DIMSoultreeCharacter* riderPreview; // the rider preview (dlgprocs.cpp SPBikeRiderDlg slot 13)
    D3DIMSoultreeCharacter* garageCharacter; // the garage character (dlgprocs.cpp SPBikeRiderDlg slot 10)
    Vector3 garageFocus;                      // the +0x464 scene's focus (SelectGamePicProcs.cpp)
    unsigned char riderPosition[0x48c - 0x480]; // the rider model's position, a Vector3 (bytes kept; 0x00498cf0)
    int profileLoaded;                        // set once a profile is loaded or saved (uiinfo.cpp LoadProfile/SaveProfile)
    UIDialog* progressDialog;                 // the dialog holding "ProgressBar" (dlgprocs.cpp sets and clears it)
    void* savedInputContext;                  // ImmAssociateContext's result (dlgprocs.cpp), restored to the window (EventManager 0x0045e710)
    int allowIme;                             // "AllowIME" registry flag (0x00498cf0)
    int field_0x49c;
    int field_0x4a0;
    int field_0x4a4;
    int playingDemo;                          // the attract demo plays "ui\demo.rpl" with the credits.dtm dialog (bikerace.cpp 0x00417ed0); LeaveMenusForRace clears it
    int field_0x4ac;
    int userNameDialogOpen;                   // set while UserNameDlg is open (dlgprocs.cpp)
    // The header of the ghost raced against. SPEventDlg::SyncValues
    // (0x0044e6c0) copies the chosen ghost's header here whole, and
    // SinglePlayerDlg::HandleEvent (0x0044cf20) copies its race settings to
    // TrackGame+0x2d70 for a ghost race.
    KrustyVCRHeader ghostHeader;
};

#endif
