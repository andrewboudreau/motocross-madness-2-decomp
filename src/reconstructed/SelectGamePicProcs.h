#pragma once

#include "DialogProc.h"
#include "MatrixUtil.h"
#include "OptionProcs.h"

// SelectGamePicProcs.cpp (__FILE__ 0x00573c6c): the multiplayer lobby
// dialogs. MultiPlayerDlg ("MPBase.dtm", built by KrustyUI 0x0049a0b0)
// hosts four pages: MPEventDlg, MPBikeRiderDlg, MPRaceInfoDlg and
// MPOptionsDlg. Names are provisional; the dialog classes are RTTI names.

class BackgroundImage;
class DirectoryList;
class TextureMapManager;
class MultiPlayerDlg;
class PlayerInfoType;

// The seven remote player records at 0x00689d08 (+0x04 the DirectPlay id,
// +0x08 the name): MultiPlayerDlg's timer refills them from the session's
// players other than the local one and shows them as "NamePlayer2".. .
// Defined in SelectGamePicProcs.cpp with its initializers
// 0x004f1740..0x004f1793 (see docs/INITIALIZERS.md).
extern PlayerInfoType g_LobbyRemotePlayers[7];

// 0x00689dbc and 0x00689dd8: per remote player, ready ("ButRdyPlayer%d"
// turns white) and whether the ready chat line (string 0x14d5) was shown.
extern int g_LobbyRemoteReady[7];
extern int g_LobbyRemoteReadyAnnounced[7];

// Set while the local player is ready.
extern int g_LobbyLocalReady;

// How many remote players the timer stored in
// g_LobbyRemotePlayers. 0x00689dfc: 0 while the local player may toggle
// "ButRdyUser"; 2 (no such track) and 3 (track file size differs) are the
// track check's ReportReadyCleared reasons, and a client starts at 1.
extern int g_LobbyRemotePlayerCount;
extern int g_LobbyReadyBlockReason;

// The millisecond clock.
unsigned int ReadClock();

// dlgprocs.cpp's code (0x004536e0).
void LeaveMenusForRace();
// Formats `value` into `text` (near dlgprocs.cpp's code).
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

// KrustyUI+0x50's 0x94-byte bike records and the 0xc8-byte model records
// at KrustyUI+0x48 and +0x58 (bikes and riders) they index.
// A bike or rider model is a D3DIMSoultreeCharacter (KrustyUI constructs one per
// manufacturer); the bike dialogs hide and show it with GameObject slots 4 and 5
// and paint the plate number on its modelNode.
class D3DIMSoultreeCharacter;

struct KrustyUIModelRecord {                // a KrustyUI manufacturer or rider (bikes.pb/riders.pb)
    char displayName[0x40];                   // +0x00: "Name"
    char modelFile[0x40];                     // +0x40: "ModelFile" (a rider's "File")
    char uiModelFile[0x40];                   // +0x80: "UIModelFile"
    D3DIMSoultreeCharacter* uiModel;      // +0xc0
    int availability;                         // +0xc4: "Availability"
};

#include "BikeNumberPainterCore.h"

struct KrustyUIBikeRecord {
    int manufacturer;                         // +0x00: index into KrustyUI+0x48 (the manufacturers)
    char displayName[0x44];                   // +0x04: "BikeName_%02d"
    char texture[0x40];                       // +0x48: texture ("BikeTexture_%02d")
    int engineSizeSelectable;                 // +0x88  when set the DDLEngineSize/TxtEngineSize controls pick the engine size; skipped by the random picks
    int engineSize;                           // +0x8c: "BikeEngineSize_%02d" (cc)
    int fourStroke;                           // +0x90: four-stroke ("BikeFourStroke_%02d")
};

// One lobby slot (MultiPlayerDlg+0x7f68 holds eight).
struct LobbySlot {
    int playerId;                             // +0x00: player id (0 when free)
    int requestedRacers;                      // +0x04: requested racers
    int grantedRacers;                        // +0x08: granted racers
};

// MultiPlayerDlg+0x7f68. Its constructor 0x004f2f00 is out-of-line
// (KrustyUI 0x0049a0c9 and 0x0049a21e call it).
class LobbySlotTable {
public:
    LobbySlotTable();
    void SetSlot(int id, int value); // adds or updates `id`
    void FreeSlot(int id);       // frees `id`'s slot
    int GrantRacers(int count, int limit); // grants requested racers in slot order

    LobbySlot slots[8];
};

// The lobby settings message (type 0xf, 0xb4 bytes) the host sends.
struct LobbySettingsMessage {
    int header;                               // +0x00 SendRaw (0x004ad280) writes the type byte here and the sequence at +0x02
    unsigned char minutes : 5;                // TrackGame+0x2eb0
    unsigned char eventType : 3;              // +0x2d74
    unsigned char raceMode : 3;               // +0x2d70
    unsigned char laps : 5;                   // +0x2d90
    unsigned char opponents : 4;              // +0x2d98
    unsigned char players : 4;                // +0x2da5
    unsigned char races : 3;                  // +0x2d7c
    unsigned char series : 3;                 // +0x2d78
    unsigned char treeCollision : 1;          // +0x2d80
    unsigned char riderCollision : 1;         // +0x2d84
    unsigned char fastFinishes : 1;           // +0x2d88
    unsigned char bikeClass : 3;              // +0x2d8c
    unsigned char tagBall : 1;                // +0x2eb4
    unsigned char stuntMode : 1;              // +0x2eb8
    unsigned char difficulty : 2;             // +0x60c
    unsigned char trackNumber;                // +0x09: track number (+0x2da4)
    int trackFileTime;                        // +0xC  the track scene's st_mtime (TrackGame+0x2ea8 raceSettings.trackFileTime) the host sends
    int trackFileSize;                        // +0x10  the track scene's st_size (TrackGame+0x2eac raceSettings.trackFileSize)
    char trackName[0x40];                     // +0x14: track name (+0x2da6)
    LobbySlot slots[8];                // +0x54: MultiPlayerDlg+0x7f68
};

// RTTI: MPEventDlg : UIDialog (vtable 0x00557a88; 0x7f5c bytes).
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

    int selectTrackByName;                    // +0x7f58: 0 at init, 1 after slot 24 handles message 0x101; slot 31 then selects the track by name
};

// RTTI: MPBikeRiderDlg : UIDialog (vtable 0x00557a04; 0x7f9c bytes).
class MPBikeRiderDlg : public UIDialog {
public:
    MPBikeRiderDlg() : UIDialog(1, "MPBikeR.dtm") {}
    virtual int Tick(float frameTime);                 // turns the bike view
    virtual int OnControlPress(ControlEvent* event, InputButtonState* entry);
    virtual int OnNetworkMessage(int type, void* data, int from, int to, int flags);
    // Slots 13, 22 and 26 hold bodies retail shares with the other bike
    // pages (identical-code folding, so the owning TU is not known):
    // 0x004d77d0 (= PCCentralBikeRiderDlg::RenderPre3D), 0x0044fab0
    // (= SPBikeRiderDlg::OnControlRelease) and 0x004d72a0
    // (= PCCentralBikeRiderDlg::MarkPendingRelease).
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
    void ApplyChosenRider();             // 0x004500d0 (in dlgprocs.cpp's code): applies the chosen rider

    Vector3 viewEye;                          // +0x7f58: the bike view's eye
    Vector3 viewTarget;                       // +0x7f64: and target
    float viewDistance;                       // +0x7f70: their distance
    int previewRegion;                        // +0x7f74: background region
    int previewDragged;                       // +0x7f78: the bike preview was dragged
    int previewDragging;                      // +0x7f7c: the bike preview is being dragged
    int idleMotionPlaying;                    // +0x7f80: the rider's idle motion is playing
    int bikeChanged;                          // +0x7f84: the bike changed
    int riderChanged;                         // +0x7f88: the rider changed
    RECT previewArea;                         // +0x7f8c: the bike view
};

// RTTI: MPRaceInfoDlg : UIDialog (vtable 0x00557980; 0x7f58 bytes; its
// procedure 0x004513a0 is in dlgprocs.cpp's code).
class MPRaceInfoDlg : public UIDialog {
public:
    MPRaceInfoDlg() : UIDialog(1, "MPRInfo.dtm") {}
    void HandleEvent(DialogEvent* event); // 0x004513a0 (DlgProcs.cpp)
};

// RTTI: MPOptionsDlg : UIDialog (vtable 0x005578fc; 0x7f58 bytes).
class MPOptionsDlg : public UIDialog {
public:
    MPOptionsDlg() : UIDialog(1, "MPOpt.dtm") {}
    virtual int OnNetworkMessage(int type, void* data, int from, int to, int flags);
    // Slot 31: the shared empty `ret 4` body 0x00464e80 (no syncProc call).
    virtual void SyncValues(int apply);
    void HandleEvent(DialogEvent* event);
    void RefreshValues();             // UpdateBoundValues(0)
    void EnableHostOptions();             // enables the host options and "ChkRecordRace"
};

// RTTI: MultiPlayerDlg : UIDialog (vtable 0x00554b14; 0x8110 bytes, the
// size KrustyUI 0x0049a08b allocates).
class MultiPlayerDlg : public UIDialog {
public:
    MultiPlayerDlg() : UIDialog(1, "MPBase.dtm") {} // inline (KrustyUI 0x00499b20)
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

    MPEventDlg* eventPage;                    // +0x7f58: MPEventDlg page
    MPBikeRiderDlg* bikeRiderPage;            // +0x7f5c: MPBikeRiderDlg page
    MPRaceInfoDlg* raceInfoPage;              // +0x7f60: MPRaceInfoDlg page
    MPOptionsDlg* optionsPage;                // +0x7f64: MPOptionsDlg page
    LobbySlotTable lobbySlots;         // +0x7f68
    char builtForTrack[0x104];                // +0x7fc8: track name the page was built for
    int builtForVariant;                      // +0x80cc: track variant the page was built for
    char sceneName[0x40];                     // +0x80d0: scene name ("no name": resource 0x143b)
};
