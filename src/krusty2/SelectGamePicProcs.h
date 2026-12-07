// SelectGamePicProcs.h
//
// The multiplayer lobby dialogs of SelectGamePicProcs.cpp. MultiPlayerDlg
// hosts four pages: MPEventDlg, MPBikeRiderDlg, MPRaceInfoDlg and
// MPOptionsDlg.
#ifndef SELECT_GAME_PIC_PROCS_H
#define SELECT_GAME_PIC_PROCS_H

#include "DialogProc.h"
#include "MatrixUtil.h"
#include "OptionProcs.h"

class BackgroundImage;
class DirectoryList;
class TextureMapManager;
class MultiPlayerDlg;
class PlayerInfoType;

// The seven remote players: MultiPlayerDlg's timer refills them from the
// session's players other than the local one and shows them as
// "NamePlayer2" on.
extern PlayerInfoType g_LobbyRemotePlayers[7];

// Per remote player: ready ("ButRdyPlayer%d" turns white), and whether its
// "%s selected %d cc." chat line was shown.
extern int g_LobbyRemoteReady[7];
extern int g_LobbyRemoteReadyAnnounced[7];

// Set while the local player is ready.
extern int g_LobbyLocalReady;

// How many remote players the timer stored in
// g_LobbyRemotePlayers.
extern int g_LobbyRemotePlayerCount;
// 0 while the local player may toggle "ButRdyUser"; 2 (no such track) and 3
// (the track file's size differs) are the track check's ReportReadyCleared
// reasons, and a client starts at 1.
extern int g_LobbyReadyBlockReason;

// The millisecond clock.
unsigned int ReadClock();

// dlgprocs.cpp: leaves the menus for the race.
void LeaveMenusForRace();
// dlgprocs.cpp: formats `value` into `text`.
void FormatDecimal(int value, char* text);
// Fills the list `listName` of `dialog` with the `pattern`
// files under `directory` and shows the first one's picture. `largePictures`
// picks "unart.tga"/"%s.tga" over the "s"-suffixed pictures (dlgprocs.cpp
// passes 1, MPEventDlg 0).
int FillFileList(DirectoryList* directories, const char* directory, const char* pattern, const char* kind,
                 int largePictures, const char* picture, const char* listName, char* name, int* value,
                 UIDialog* dialog, int b, int append);
// The same for the track directories of the current game type.
void FillTrackList(int largePictures, const char* picture, const char* listName, int* value, UIDialog* dialog,
                   int append);

// KrustyUI's bike records and the manufacturer and rider records they
// index. A bike or rider model is a D3DIMSoultreeCharacter (KrustyUI constructs one per
// manufacturer); the bike dialogs hide and show it with Disable and Enable
// and paint the plate number on its modelNode.
class D3DIMSoultreeCharacter;

struct KrustyUIModelRecord {                // a KrustyUI manufacturer or rider (bikes.pb/riders.pb)
    char displayName[0x40];                   // "Name"
    char modelFile[0x40];                     // "ModelFile" (a rider's "File")
    char uiModelFile[0x40];                   // "UIModelFile"
    D3DIMSoultreeCharacter* uiModel;
    int availability;                         // "Availability"
};

#include "BikeNumberPainterCore.h"

struct KrustyUIBikeRecord {
    int manufacturer;                         // index into KrustyUI's manufacturers
    char displayName[0x44];                   // "BikeName_%02d"
    char texture[0x40];                       // texture ("BikeTexture_%02d")
    int engineSizeSelectable;                 // when set the DDLEngineSize/TxtEngineSize controls pick the engine size; skipped by the random picks
    int engineSize;                           // "BikeEngineSize_%02d" (cc)
    int fourStroke;                           // four-stroke ("BikeFourStroke_%02d")
};

// One lobby slot (MultiPlayerDlg's lobbySlots holds eight).
struct LobbySlot {
    int playerId;                             // player id (0 when free)
    int requestedRacers;                      // requested racers
    int grantedRacers;                        // granted racers
};

// The AI racers each lobby player asks for and is granted.
class LobbySlotTable {
public:
    LobbySlotTable();
    void SetSlot(int id, int value); // adds or updates `id`
    void FreeSlot(int id);       // frees `id`'s slot
    int GrantRacers(int count, int limit); // grants requested racers in slot order

    LobbySlot slots[8];
};

// The lobby settings message (type 0xf) the host sends.
struct LobbySettingsMessage {
    int header;                               // SendRaw writes the type byte and the sequence number here
    unsigned char minutes : 5;                // the time limit in minutes
    unsigned char eventType : 3;
    unsigned char raceMode : 3;
    unsigned char laps : 5;
    unsigned char opponents : 4;              // AI racers
    unsigned char players : 4;                // network players
    unsigned char races : 3;
    unsigned char series : 3;
    unsigned char treeCollision : 1;
    unsigned char riderCollision : 1;
    unsigned char fastFinishes : 1;           // the short time limit
    unsigned char bikeClass : 3;              // the largest bike class
    unsigned char tagBall : 1;
    unsigned char stuntMode : 1;
    unsigned char difficulty : 2;             // the game's difficulty
    unsigned char trackNumber;                // track number
    int trackFileTime;                        // the track scene's st_mtime (raceSettings.trackFileTime)
    int trackFileSize;                        // the track scene's st_size (raceSettings.trackFileSize)
    char trackName[0x40];                     // track name
    LobbySlot slots[8];                // MultiPlayerDlg's lobby slots
};

// The lobby's Event page.
class MPEventDlg : public UIDialog {
public:
    MPEventDlg() : UIDialog(1, "MPEvent.dtm") {}
    virtual int OnNetworkMessage(int type, void* data, int from, int to, int flags);
    void HandleEvent(DialogEvent* event);
    void ShowHostSettings();             // shows the host's settings
    void EnableChangeableControls();             // enables the controls the player may change
    void ApplyEventType();             // applies the event type
    void SyncValues(int apply);     // stores (or shows) the event settings
    void ShowTrackPicture();             // shows the track picture
    void LoadTrackPicture(UIControl* picture, const char* directory, const char* name); // loads the track picture

    int selectTrackByName;                    // 0 at init, 1 once OnNetworkMessage has handled DPSYS_HOST; SyncValues then selects the track by name
};

// The lobby's Bike & Rider page.
class MPBikeRiderDlg : public UIDialog {
public:
    MPBikeRiderDlg() : UIDialog(1, "MPBikeR.dtm") {}
    virtual int Tick(float frameTime);                 // turns the bike view
    virtual int OnControlPress(ControlEvent* event, InputButtonState* entry);
    virtual int OnNetworkMessage(int type, void* data, int from, int to, int flags);
    // As on the other bike pages (SPBikeRiderDlg, PCCentralBikeRiderDlg).
    virtual int RenderPre3D();
    virtual int OnControlRelease(ControlEvent* event, InputButtonState* entry);
    virtual void MarkPendingRelease();
    void SyncValues(int apply);     // stores the chosen bike and rider
    void ApplyLargestOpponentClass();             // client: selects the host's largest opponent class
    void EnableLargestOpponent();             // enables "LargestOpponentDropDown" for the host only
    void PaintPlateNumber(int number);   // paints the plate number on every bike
    void FillBikeRiderLists();             // fills the bike and rider lists
    void HandleEvent(DialogEvent* event);
    void ApplyChosenBike();             // applies the chosen bike
    void ApplyChosenRider();             // marks the rider changed; RenderPre3D retextures it

    Vector3 viewEye;                          // the bike view's eye
    Vector3 viewTarget;                       // and target
    float viewDistance;                       // their distance
    int previewRegion;                        // background region
    int previewDragged;                       // the bike preview was dragged
    int previewDragging;                      // the bike preview is being dragged
    int idleMotionPlaying;                    // the rider's idle motion is playing
    int bikeChanged;                          // the bike changed
    int riderChanged;                         // the rider changed
    RECT previewArea;                         // the bike view
};

// The lobby's Race Info page.
class MPRaceInfoDlg : public UIDialog {
public:
    MPRaceInfoDlg() : UIDialog(1, "MPRInfo.dtm") {}
    void HandleEvent(DialogEvent* event); // in dlgprocs.cpp
};

// The lobby's Options page.
class MPOptionsDlg : public UIDialog {
public:
    MPOptionsDlg() : UIDialog(1, "MPOpt.dtm") {}
    virtual int OnNetworkMessage(int type, void* data, int from, int to, int flags);
    // Does nothing (it does not call syncProc).
    virtual void SyncValues(int apply);
    void HandleEvent(DialogEvent* event);
    void RefreshValues();             // shows the bound values again
    void EnableHostOptions();             // enables the host options and "ChkRecordRace"
};

// The lobby. It hosts four pages: Event, Bike & Rider, Race Info and
// Options.
class MultiPlayerDlg : public UIDialog {
public:
    MultiPlayerDlg() : UIDialog(1, "MPBase.dtm") {}
    virtual int OnNetworkMessage(int type, void* data, int from, int to, int flags);
    void HandleEvent(DialogEvent* event);
    void FillRacerSlots();             // fills the racer slots for the race
    void SendStartMessage(short start);  // sends the lobby start message (type 0x83)
    void SendSettings();             // sends the lobby settings
    int CreateLobbyPlayer();              // greys "ButRdyUser" and creates the local player
    void EnableReadyControls();             // enables the controls for the ready state
    void ResetReadyButtons();             // shows the host controls and resets the ready buttons
    void AddChatLine(int player, const char* text); // adds a chat line
    void SendChatLine();             // sends the typed chat line
    void SendSystemChatLine(const char* text); // sends a system chat line
    void RemoveLobbyPlayer(int index);    // removes player `index`
    void ReportReadyCleared(int reason);   // reports why the ready state was cleared
    void ShowPage(int page);     // shows page `page`
    void FollowTrackChange();             // follows a track change

    MPEventDlg* eventPage;                    // MPEventDlg page
    MPBikeRiderDlg* bikeRiderPage;            // MPBikeRiderDlg page
    MPRaceInfoDlg* raceInfoPage;              // MPRaceInfoDlg page
    MPOptionsDlg* optionsPage;                // MPOptionsDlg page
    LobbySlotTable lobbySlots;
    char builtForTrack[0x104];                // track name the page was built for
    int builtForVariant;                      // track variant the page was built for
    char sceneName[0x40];                     // scene name ("Not Available" for "no name")
};

#endif
