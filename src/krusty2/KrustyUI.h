// KrustyUI.h
//
// The menus: the game object that opens each menu's dialog on the GUI
// manager, with the track list, the bikes and riders, the garage tables and
// the garage scene.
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

// The GUI manager and its user, under KrustyUI's names.
class GUIManager;
class GUIUser;
//! codegen: kept; without them the edit_box_draw_compare fixture's code moves -> KRUSTYUI.md#header-shapes
typedef GUIManager KrustyUIGuiManager;
typedef GUIUser KrustyUIGuiUser;

class UIDialog;

// A row of the track list (KrustyUI's entries), which AddEntry appends;
// SelectGamePicProcs.cpp passes the scene number, series and .env name.
struct KrustyUITrackEntry {
    int directoryIndex;                       // the track directory entry (SelectGamePicProcs.cpp passes it to GetEntryStem)
    int scene;                                // scene number; copied to the settings' trackNumber
    int series;
    int trackFileTime;                        // copied to the race settings' trackFileTime (SelectGamePicProcs.cpp); the host passes ReadSceneName's x
    int trackFileSize;                        // copied to the race settings' trackFileSize; the host passes ReadSceneName's y
    char fileName[64];                        // the track's .env name
};

// The menus' game object, which TrackGame creates and keeps as `ui`.
class KrustyUI : public GameObject {
public:
    explicit KrustyUI(int flags);
    virtual ~KrustyUI();
    virtual void Disable();
    virtual void Enable();
    virtual int Tick(float frameTime);
    virtual int OnActivate();
    virtual int OnControlPress(ControlEvent* event, InputButtonState* entry);
    virtual int OnNetworkMessage(int type, void* data, int from, int to, int flags);
    virtual int AttachRenderContext(RenderTarget* context);
    void ShowScene(GameObject* parent); // shows the garage scene
    void HideScene();             // hides it
    // Copy `name` to `text` (`size` bytes) and return 1 when it is an archive
    // entry or a file (in "Res" when it has no directory; then `text` gets
    // that path). Otherwise `text` gets a random bike or rider name and they
    // return 0. bikerace.cpp resolves each racer's bike and rider with them.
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
    // Appends a row to the track list; returns its index.
    int AddEntry(int directoryIndex, int scene, int series, const char* name, int fileTime, int fileSize);
    void Shutdown();             // shutdown (the destructor's first step)
    void ClearEntries();             // frees the track list
    void LoadGarageTables();             // loads the garage tables
    void LoadBikesAndRiders();                // bikes.pb and riders.pb
    GameObject* Create(RenderTarget* target, int showIntro);
    void BuildGarageScene(int value);
    void OpenMenu(int menu);                                       // opens a menu
    void StepProgressBar();
    // Records the finished race in the track's high-score tables: table 0,
    // then 1 and 2 by laps (5, 10) or, in modes 0 and 4, by the time limit
    // (5 or 10 minutes).
    void RecordRaceResults();
    void RecordHighScoreTable(int table);

    KrustyUIGuiManager* gui;                  // the GUI manager the menus are shown on
    int returnMenu;                           // dlgprocs.cpp saves currentMenu here (events 0x104/0x105) and reopens it
    int previousMenu;                         // OpenMenu saves currentMenu here before opening menu 0xd0
    int trackRecordReturnMenu;                // the menu the track-record dialog reopens; only the constructor writes it (0)
    int currentMenu;                          // set by OpenMenu
    int replayAvailable;                      // BikeRace::SaveReplay sets it after closing a replay VCR; shows "ButViewReplay"
    int demoEnded;                            // BikeRace sets it at race end while playingDemo is set; DemoDlg's Tick closes on it; cleared by EventManager::CloseRace
    // Lists that LoadBikesAndRiders reads from bikes.pb and riders.pb.
    KrustyUIModelRecord* manufacturers;       // "Manufacturer_%02d" entries; freed by the destructor
    int manufacturerCount;
    KrustyUIBikeRecord* bikes;                // each manufacturer's bikes
    int bikeCount;
    KrustyUIModelRecord* riders;              // "Rider_%02d" entries
    int riderCount;
    KrustyUITrackEntry* entries;            // the track list; also freed by ClearEntries
    int entryCount;                           // rows in entries
    // Garage tables per bike class (OptionProcs.cpp's OptGarageDlg), read
    // from presets.pb by LoadGarageTables (keys in the comments).
    int standardCurves[5][3][11];             // standard curves ("Category_%dPreset_%d" RPM%05d)
    int rpmLowerLimit[5];                     // "RPMLowerLimit"
    int rpmUpperLimit[5];                     // "RPMUpperLimit"
    int bandMaxima[5][11];                    // band maxima ("Category_%d" RPM%05d)
    int hpSum[5];                             // total of the bands ("HPSum")
    int rpmStep[5];                           // RPM step: a tenth of the limits' range
    int weight[5];                            // "Weight"
    int minRange[5];                          // slider minimum ("MinRange")
    int maxRange[5];                          // slider maximum (the largest band maximum)
    GameObject* garageScene;                  // the garage scene (built by BuildGarageScene); released by Shutdown
    Camera* garageCamera;                     // made current while the garage scene is shown
    D3DIMSoultreeCharacter* riderPreview; // the rider preview (SPBikeRiderDlg's RenderPre3D)
    D3DIMSoultreeCharacter* garageCharacter; // the garage character (SPBikeRiderDlg's Tick)
    Vector3 garageFocus;                      // the garage scene's focus (SelectGamePicProcs.cpp)
    unsigned char riderPosition[0x48c - 0x480]; // the rider model's position, a Vector3 kept as bytes (BuildGarageScene)
    int profileLoaded;                        // set once a profile is loaded or saved (uiinfo.cpp LoadProfile/SaveProfile)
    UIDialog* progressDialog;                 // the open LoadingDlg, which holds "ProgressBar" (dlgprocs.cpp sets and clears it)
    void* savedInputContext;                  // ImmAssociateContext's result (dlgprocs.cpp), restored to the window (EventManager::LeaveRaceForMenu)
    int allowIme;                             // the "AllowIME" registry flag (BuildGarageScene reads it)
    int field_0x49c;
    int field_0x4a0;
    int field_0x4a4;
    int playingDemo;                          // the attract demo plays "ui\demo.rpl" with the credits.dtm dialog (BikeRace::Create); LeaveMenusForRace clears it
    int field_0x4ac;
    int userNameDialogOpen;                   // set while UserNameDlg is open (dlgprocs.cpp)
    // The header of the ghost raced against. SPEventDlg::SyncValues copies
    // the chosen ghost's header here whole, and SinglePlayerDlg::HandleEvent
    // copies its race settings to the game mode's race settings for a ghost
    // race.
    KrustyVCRHeader ghostHeader;
};

#endif
