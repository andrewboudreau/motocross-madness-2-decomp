// TrackGame.h
//
// The game: TrackGame, its mode (the options and profile), the control setup,
// the Zone interface and the debug socket, with the view the event objects
// give the race code.
#ifndef TRACK_GAME_H
#define TRACK_GAME_H

#include "CDAudio.h"
#include "ControlInterface.h"
#include "DirectoryList.h"
class EventManager;  // EventManager.h; files that use its members include it
#include "KrustyUI.h"
#include "RaceSettings.h"
#include "MemTag.h"
#include "PCGame.h"
#include "ResourceEntry.h"
#include "RaceView.h"
#include "TrackRecord.h"

struct InputButtonState;
class FollowCamera;

class Scene;  // SceneManager.h

class TagBall;  // BikeRace.h

struct RaceGateObject;  // RaceGateEvent.h

// What the race code sees of an event object, whichever event it is: the
// scene, the race view and camera, the overlays, the race clock, the
// followed racer and the gates. TrackGame keeps one per event type.
//! codegen: kept; one view of three event classes, in the CreateRacers window -> NAMING.md#remaining-views-w6-t4
struct TrackGameViewOwner : public GameObject {
    // Shows the on/off message for string `id`.
    //! codegen: unused; removing these two reorders CreateRacers -> TRACKGAME.md#header-shapes
    void ShowOnOffMessage(int id, int value);
    void ResetClock();             // zeroes the race clock
    // On the host: picks the racer to follow and tells the players and the
    // recorder.
    void PickFollowedRacer();
    // Follows `racer` after `previous`; `tell` lets the view's own racer know.
    void SetFollowedRacer(KrustyBike* racer, KrustyBike* previous, int tell);
    // Lets every other racer know about the switch.
    void AnnounceFollowedRacer(KrustyBike* racer, KrustyBike* previous);
    // Makes `gate` and `nextGate` the current pair (lapGate, nextLapGate):
    // sets the marker flag of the old pair and clears it on the new one.
    // Does nothing when the current gate has no marker; `racer` is unused.
    void SelectLapGates(int gate, int nextGate, void* racer);

    Scene* eventScene;                  // the event's scene
    unsigned char skyCube[0x34 - 0x30];  // the sky cube (not used through this struct)
    BikeRace* raceView;
    unsigned char visualCue[0x3c - 0x38];  // the visual cue (not used through this struct)
    FollowCamera* raceCamera;                 // the race camera
    unsigned char field_0x40[0x5c - 0x40];
    GameObject* statsOverlay;                 // the race statistics overlay
    GameObject* radarOverlay;                 // the radar
    GameObject* chatOverlay;                  // the chat overlay; BikeRace keeps a copy
    GameObject* instrumentOverlay;            // the instrument overlay
    TextQueueOverlay* textQueue;
    float elapsedMinutes;                     // race time in whole minutes, checked against the time limit
    float elapsedSeconds;                     // and the seconds into the current minute
    unsigned char field_0x78[0x9c - 0x78];
    GameObject* auralScape;                   // the ambient sound; RaceSound enables it when sound is on
    unsigned char field_0xa0[0xa8 - 0xa0];
    KrustyBike* followedRacer;         // the followed racer (PickFollowedRacer, SetFollowedRacer)
    // Gates in a lap; a racer's next gate wraps at it. The tag event keeps a
    // float here instead (5.0 when the followed racer changes).
    //! codegen: stays an int; the tag event's float goes through a cast -> TRACKGAME.md#header-shapes
    int gateCount;
    int lapGate;  // the current gate pair (SelectLapGates)
    int nextLapGate;  // the gate after lapGate
    unsigned char field_0xb8[0xdc - 0xb8];
    TagBall* ball;                     // the tag ball; while no racer is IT the overlay shows FREE BALL!
    unsigned char field_0xe0[0x420 - 0xe0];
    RaceGateObject* gates[1];  // the gates; BikeRace builds its gate list from the first gateCount
};

// The option blocks, each a run of TrackGameMode's members. The options
// dialogs edit a copy of a block and store it back whole, the profile is read
// and written a block at a time, and ResetDefaults resets each block with its
// own helper.

// The garage curve chosen for each bike class, in the order of
// g_BikeClassEngineSizes (125, 250, 400, 500 and 600 cc); BikeClassOf
// gives an engine size's index.
struct GarageCurveChoice {
    void ClearCurveChoices()
    {
        curve125cc = 0;
        curve250cc = 0;
        curve400cc = 0;
        curve500cc = 0;
        curve600cc = 0;
    }

    int curve125cc;                           // bike class 0
    int curve250cc;                           // bike class 1
    int curve400cc;                           // bike class 2
    int curve500cc;                           // bike class 3
    int curve600cc;                           // bike class 4
};

// Game settings (OptGameSettingsDlg).
struct TrackGameInterfaceOptions {
    int instrumentOverlayOn;
    int showRaceStatistics;
    int chatInputLine;                        // 1 shows the chat input line
    int showOverview;
    int showRiderNames;                       // RiderNamesCheckBox
    int showRiderPositions;                   // RiderPositionCheckBox
    int showPodiums;                          // ChkPodiums
    int uiAnimations;                         // ChkUIAnims
    int introMovieOn;                         // plays the intro movie (Intro1Dlg)
    int playerIndicator;                      // ChkPlayerIndicator
    int toolTips;                             // ChkToolTips
    int wreckResetOnTrack;                    // ChkWreckResetOnTrack
    int maxAIBikes;                           // EditMaxAIBikes; 2 by default
    int field_0x34;
    int field_0x38;
    int field_0x3c;
    int field_0x40;
    int field_0x44;
    unsigned char field_0x48[0x360 - 0x48];
    GarageCurveChoice garageCurveChoice;  // TrackGameMode's garageCurveChoice
};

// Sound (OptSoundDlg).
struct TrackGameSoundOptions {
    int cdAudioOn;                            // CD audio on; off by default
    int uiSounds;                             // UserInterfaceSoundsCheckBox
    int soundOn;                              // sound on
    int field_0x0c;
    int soundHardware;                        // SoundHardwareCheckBox
    int eaxEnabled;                           // EAX on; LoadProfile passes it to allowEAXExtension
    int waypointChime;                        // chime at each waypoint
    int uiVolume;                             // UserInterfaceVolumeSlider
    int soundVolume;                          // sound volume
    int field_0x24;
    int use16BitSound;                        // 16-bit (else 8-bit) primary format in LoadProfile
};

// Graphics (OptGraphicsDlg).
struct TrackGameGraphicsOptions {
    int displayMode;                          // display mode index
    int shadows;                              // shadows on
    int particles;                            // particles on
    int field_0x0c;
    int skyCube;                              // sky cube on
    int field_0x14;
    int detailLevel;                          // detail level 0..9
};

// Controls (OptControlsDlg).
struct TrackGameControlOptions {
    int responseSliders[7];                   // Steering, Crossup, Pitch, PressThrottle, PressBrakes, ReleaseThrottle, ReleaseBrakes sliders; 50 by default
    int feedback;                             // FeedbackSlider
    int forceFeedback;                        // on by default
    int gasGyro;                              // ChkGasGyro; off by default
    int brakeGyro;                            // ChkBrakeGyro; on by default
    int analogAxes;                           // ChkAnalogAxes
};

// A bike's garage settings (OptGarageDlg): engine, weight, suspension and the
// power curve. TrackGameMode keeps the current ones, a backup and the
// multiplayer ones.
struct TrackGameGarageOptions {
    int engineSize;
    int fourStroke;
    int weight;                               // KrustyUI "Weight"
    float suspension[6];
    int eqBands[11];                          // power curve bands; the 250 cc standard curve by default
    int firstBand;                            // KrustyUI "RPMLowerLimit"
    int lastBand;                             // KrustyUI "RPMUpperLimit"
    int bandStep;                             // a tenth of their range
};

// The network sessions found by the last enumeration.
//! codegen: a struct of its own for its out-of-line destructor -> TRACKGAME.md#header-shapes
struct SessionList {
    SessionInfoType entries[5];  // NetProcs enumerates sessions into it and indexes it by selectedSession
};

// The player's bike and rider choice. It has the layout of the start of a
// RacerSlot: the bike and rider picker hands its names to
// SetBikeAndRiderNames and copies bikeIndex into a slot.
struct RacerChoice {
    char bikeModel[0x40];                     // bike model name (SPBikeRiderDlg)
    char bikeName[0x40];                      // bike name
    char riderName[0x40];                     // rider name
    int modelIndex;                           // the constructor sets -1
    int bikeIndex;
};

// One racer of the race: bike, rider, plate and network player.
// TrackGameMode holds eight; EventManager moves whole records.
struct RacerSlot {
    RacerSlot();
    // Copies the three names, at most 63 characters each. The bike and rider
    // picker passes racerChoice's names.
    void SetBikeAndRiderNames(void* modelText, void* bikeText, void* riderText);
    void ClearLeft();                         // clears hasLeft

    char bikeModelName[0x40];
    char bikeName[0x40];
    char riderName[0x40];
    int plateNumber;
    int bikeIndex;
    int hasLeft;                              // set when the player leaves the race
    int isReady;                              // ready
    float lowestMessageDelay;                 // lowest message delay seen; FLT_MAX at first
    int networkPlayerId;                      // network player id
    int racerIndex;                           // the player's racer index
    char playerName[0x10];                    // player name
    int engineSize;                           // engine size, from the KrustyUI bike record
    int fourStroke;                           // four-stroke engine, from the bike record
    unsigned char hasMprSkin;  // with the registry value MPR at 123, BikeRace gives the rider MPR.tga; the constructor sets it
    unsigned char pad_0xf5[0xf8 - 0xf5];      // padding up to the int alignment
};

// The player's profile and the game set-up: names, the option blocks, the
// garage and the bike and rider choice, the network sessions, the racers, the
// data directories and the race settings. Its methods are in uiinfo.cpp.
class TrackGameMode {
public:
    TrackGameMode();
    int FindCdDirectory(); // finds the CD's data directory; Startup retries until it passes
    int FindDataDirectory(); // finds the installed data directory (Startup)
    ~TrackGameMode();
    int GetSelectedSeries();
    void SelectSeries(int series);
    // Opens `topic`'s .hlp file with ShellExecuteA (passing `parameters`);
    // 1 when found. The menus pass "MCM2HELP".
    int OpenHelp(const char* topic, const char* parameters);
    void ResetDefaults();             // resets every option to its default
    void LoadControllerChoice();             // loads the controller choice
    void SaveControllerChoice();             // saves the controller choice
    int WaitForCd();              // asks for the CD until it is found; 0 on cancel
    void SaveProfile();                           // TrackGame::Shutdown saves the profile
    int FindDataFile(const char* name, char* path); // TrackGame::FindDataFile's search
    // Clears the selected session, the racers and the entries for a network
    // race (CreateGameObjects and the network start).
    int ResetNetworkRace();
    // ResetDefaults' helpers, one per option block.
    void ResetInterfaceOptions(TrackGameInterfaceOptions* options);
    void ResetSoundOptions(TrackGameSoundOptions* options);
    void ResetGraphicsOptions(TrackGameGraphicsOptions* options);
    void ResetControlOptions(TrackGameControlOptions* options);
    void ReloadResourceStrings(char (*names)[0x80]);   // reloads resourceStrings
    void CopyGarageTables(TrackGameGarageOptions* options);
    void ResetSuspension(TrackGameGarageOptions* options); // all six at 0.5f
    void ResetEngineOptions(TrackGameGarageOptions* options); // 250, two stroke, tables
    void ResetGarageOptions(TrackGameGarageOptions* options); // the two above
    void ResetSettingsEntries();              // clears raceSettings' grid order
    // Picks the display mode (640x480x16 preferred) on the
    // adapter whose GUID is `guid`, and stores the adapter GUID.
    void ChooseDisplayMode(const void* guid, int* mode);
    int CreateDirectoryLists();              // creates the directory lists
    int LoadProfile();              // loads the current profile
    void LoadBonusTrackNames();
    void CopyCurrentSeriesDirectory(char* name);
    int CopySeriesDirectory(short a, short b, char* name); // copies the series' directory
    // Finds `name`.`kind` (under directory `subdirectory` when nonempty) and
    // stores the directory it is in. EventManager asks for "env" files,
    // OpenHelp for "hlp". Returns 0 when the file is not found.
    int FindFileDirectory(int subdirectory, char* name, const char* kind, char* path);

    char profileName[16];                     // "ui\profile\%s\control.ctl", shown after "Current Profile:"; CreateGameObjects sets it from the network object
    char playerName[0x80];                // player name (NetProcs opens sessions with it)
    int nameTagShade;                         // name tag grey step 0..5 (ChatOverlay cycles it)
    int difficulty;                           // "RadLODEasy" group (PCNewDlg reads the same group as the difficulty)
    int savedDifficulty;                      // a saved copy of difficulty (SinglePlayerDlg)
    int showNewbieDialog;                 // opens NewbieDlg; MPBikeRiderDlg clears it
    char seriesDirectories[6][0x100];     // a directory per series
    int currentSeriesDirectory;           // the current series' directory name, passed around as an int
    int field_0x6a4;                          // cleared when a network race fails to load (LoadingDlg)
    int visualCuesOn;                         // visual cues and runway lights on
    int instrumentOverlayOn;                  // instrument overlay on
    int showRaceStatistics;                   // shows the race statistics
    int chatInputLine;                        // 1 shows the chat input line
    int showOverview;                         // shows the overview radar (F6)
    int showRiderNames;                       // RiderNamesCheckBox
    int showRiderPositions;                   // RiderPositionCheckBox
    int showPodiums;                          // ChkPodiums
    int uiAnimations;                         // ChkUIAnims; KrustyUI copies it to the GUI
    int introMovieOn;                         // intro movie on (Intro1Dlg)
    int playerIndicator;                      // ChkPlayerIndicator
    int toolTips;                             // ChkToolTips; copied to the GUI's tool tip layer
    int wreckResetOnTrack;                    // ChkWreckResetOnTrack
    int maxAIBikes;                           // most AI bikes ("EditMaxAIBikes")
    unsigned char field_0x6e0[0x6f4 - 0x6e0];
    char trackNames[6][0x80];             // a track name per game type
    int trackIndices[6];                  // a track index per game type
    int garageCurveChoice[5];             // the garage curve chosen per bike class
    int cdAudioOn;                            // CD audio on; LeaveRaceForMenu stops the CD when it is off
    int uiSounds;                             // UserInterfaceSoundsCheckBox; KrustyUI sets the GUI's sound volume from uiVolume when it is on
    int soundOn;                              // sound on
    int field_0xa2c;
    int soundHardware;                        // SoundHardwareCheckBox
    int eaxEnabled;                           // EAX on; CreateGameObjects hands it to the audio
    int waypointChime;                        // chime at each waypoint
    int uiVolume;                             // UserInterfaceVolumeSlider
    int soundVolume;                          // sound volume
    unsigned char field_0xa44[0xa48 - 0xa44];
    int use16BitSound;                        // 16-bit (else 8-bit) sound in CreateGameObjects
    int displayModeIndex;                     // display mode index
    int shadowsOn;                            // shadows on
    int particlesOn;                          // particles on
    unsigned char field_0xa58[0xa5c - 0xa58];
    int skyCubeOn;                            // sky cube on
    unsigned char field_0xa60[0xa64 - 0xa60];
    int detailLevel;                          // detail level 0..9
    int responseSliders[7];                   // Steering, Crossup, Pitch, PressThrottle, PressBrakes, ReleaseThrottle, ReleaseBrakes sliders
    int feedback;                             // FeedbackSlider
    int forceFeedback;                        // force feedback on
    int gasGyro;                              // gas gyro on; G toggles it in a race, shown as "Gas Gyro" ON/OFF
    int brakeGyro;                            // brake gyro on; B toggles it in a race, shown as "Brake Gyro" ON/OFF
    int analogAxes;                           // ChkAnalogAxes
    SessionList sessions; // enumerated sessions
    int selectedSession;                  // selected session
    unsigned char garageOptions[0x5c];       // the garage settings (GARAGE_SETTINGS); restored from optionsBackup when a replay is left
    unsigned char optionsBackup[0x5c];        // a copy of garageOptions
    unsigned char multiplayerGarageOptions[0x10ec - 0x1090]; // garage settings kept for multiplayer: saved when a multiplayer race starts, restored by MultiPlayerDlg
    int championshipInProgress;               // set when a race-mode 2 series starts (points reset); hides the race count
    int customGarageCurves[5][3][11];     // custom garage curves per bike class
    int bonusTrackUnlocked[6];            // a bonus track is listed only when set
    char bonusTrackNames[6][0x20];        // each series' BonusTrack from PCSched.pb (LoadBonusTrackNames)
    char resourceStrings[10][0x80];           // the ten names ReloadResourceStrings loads from the string table
    int videoSettings[5];                 // video settings: forced video memory, then four detail levels
    int bikeUnlockFlags;                      // bit 0 unlocks the kind 10 bikes
    RacerChoice racerChoice;  // the player's bike and rider; restored from racerChoiceBackup when a replay is left
    RacerChoice racerChoiceBackup;
    unsigned char multiplayerRacerChoice[0x1bcc - 0x1b04]; // racerChoice kept for multiplayer, like multiplayerGarageOptions
    int plateNumber;
    int lobbyRank;                            // the Zone lobby rank (WaitForLobbyRank); 1..100 becomes plateNumber
    int lobbyPresetFlags;                     // the lobby preset flags (ReadLobbyPreset); -1 until read
    int maxOpponents;                         // largest opponent count
    int field_0x1bdc;                         // cleared by ResetDefaults
    int racerCount;                           // racer count
    RacerSlot racers[8];      // the race's racer slots
    int networkGame;                          // network game
    Guid displayAdapterGuid;       // display adapter GUID (ChooseDisplayMode)
    int savedCameraState;                     // the bike camera's state, saved with the profile
    float savedCameraDistance;                // the bike camera's presets: follow distance (10.3)
    float savedCameraPitch;                   // follow pitch (0.471)
    float savedCameraYaw;                     // follow yaw (1.065)
    float savedCameraFieldOfView;             // target field of view (85)
    int installType;                      // 2 when the game runs without the CD
    char installDirectory[0x104];         // installed data directory
    char cdDataDirectory[0x104];          // CD data directory
    char cdDriveRoot[4];                  // CD drive root
    DriveList* driveList;          // the drives, searched for the MCM2 CD
    DirectoryList* highScoreDirectoryList;    // the high-score directories (TrackRecordDlg)
    DirectoryList* trackDirectoryList;    // track directories
    CombinedDirectoryList* field_0x25e8;      // created by CreateDirectoryLists
    char ghostFile[0x104];                // the ghost file raced against (GhostFilesDlg)
    int saveGhost;                            // mode 4 saves a ghost (EventManager::CloseRace)
    char replayFile[0x104];               // the replay file played (ReplayFilesDlg)
    RaceSettings raceSettings; // current race settings
    RaceSettings savedSettings; // saved copy, restored when a replay is left
    RaceSettings multiplayerSettings; // race settings kept for multiplayer, like multiplayerGarageOptions
    int saveReplay;                           // saves a replay (EventManager::CloseRace)
};

#include "SceneArchiveFinder.h"

// One control assignment of ControlSetup: the device kind
// (0 keyboard, 1 mouse, 2 joystick; -1 unassigned) and the key, button or
// negative axis direction code. Saved in the control file as "kind,code".
struct ControlAssignment {
    int kind;
    int code;
};

// The player's control assignments, per input device and control row, kept
// in the profile's control.ctl.
class ControlSetup {
public:
    ControlSetup();
    // For the control mapping dialog.
    void SetAssignment(int device, int row, int kind, int code);
    int FindDuplicateAssignment(int row, int kind, int code, int* other);
    void ApplyDevice(const char* path, int device);
    void LoadControlFile(const char* path);
    void SaveControlFile(const char* path);
    int ChooseDefaultDevice();
    void GetAssignmentName(int device, int row, char* text);
    int FormatAssignmentName(int kind, int code, char* text);
    // Read / write the "Controller<device>", "Key<row>" entry of the control
    // file `path`.
    void LoadAssignment(int device, int row, const char* path);
    void SaveAssignment(int device, int row, const char* path);
    // Binds an axis binding to the device of `kind`.
    int BindAxis(ControlBinding* binding, int kind, int code, int code2);
    // Enters `code` for `control` in TrackGame's control mapping.
    int BindButton(int control, int code, int kind);

    int currentDevice;                        // input device ("InputDeviceDDL")
    ControlAssignment assignments[8][14]; // per input device, per control row
};

// One player of the Zone score report (SubmitScores).
struct ZonePlayerRecord {
    char name[0x40];
    unsigned char position;                   // 1, other nonzero or zero: flags 2, 4 or 16
    int score;
};

// One racer's line of the race status. The names are the
// labels of ReportRaceToZone's debug messages.
struct ZoneRaceRecord {
    unsigned char bikeManufacturer;           // "Bike %d-%d": the bike manufacturer
    unsigned char bikeType;                   // and the bike type
    unsigned char position;                   // "Position"
    unsigned char pad_0x03;                  // never written
    int fastestLap;                           // "FastestLap" (x100)
    int totalRunningTime;                     // "TotalrunningTime" (x100)
    int largestStuntPoints;                   // "LargestSingleStuntPoints"
};

// The race status ReportRaceToZone sends with SubmitScores.
struct ZoneRaceStatus {
    unsigned char eventType;                  // event type index plus one
    unsigned char trackEntry;                 // the track's 1-based entry (ConvertLobbyNumbering, direction 2), 0 when not found
    unsigned char laps;                       // laps
    unsigned char pad_0x03;                  // never written
    int longestRunningTime;                   // the longest total running time
    ZoneRaceRecord records[8];
};

// The Zone lobby state: the DirectPlay interfaces, the players and race status
// reported to the Zone, and the race set-up read from the lobby preset.
class MSZoneInterfaceBase {
public:
    MSZoneInterfaceBase();

    // The constructor clears these; SetDirectPlay sets them.
    IDirectPlay4A* directPlay;
    IDirectPlayLobby3A* lobby;
    ZonePlayerRecord players[8];       // reported by SubmitScores
    unsigned char field_0x248[0x24c - 0x248];
    // ReadLobbyPreset fills these from the lobby preset: a tag's value minus
    // one, or -1 when the tag is missing.
    int eventTypeIndex;                       // "EventTypeIndex"
    int eventTypeLocation;                    // "EventTypeLocation"
    int trackVariant;                         // the race settings' trackNumber
    char trackName[0x40];                     // track name copied when eventTypeLocation is set
    int bikeManufacturer;                     // the lobby's bike model; "BikeManufacturer"
    int bikeType;                             // "BikeType"
    int bikeIndex;                            // the game's bike index (ConvertLobbyNumbering); -1 when the lobby's bike maps to none
    ZoneRaceStatus raceStatus;         // sent through SubmitScores by ReportRaceToZone
};

// The MSN Gaming Zone link, created for network games.
class MSZoneInterface : public MSZoneInterfaceBase {
public:
    void SetDirectPlay(IDirectPlay4A* a, IDirectPlayLobby3A* b);
    // GetLobbyPreset / GetLobbyRank ask the lobby for the preset / rank
    // property and copy it into `buffer` (at most `size` bytes);
    // SubmitScores reports `count` players through a COM object.
    int GetLobbyPreset(char* buffer, unsigned int size);
    int GetLobbyRank(char* buffer, unsigned int size);
    int SubmitScores(unsigned int count, void* a, void* b);
    int ReportRaceToZone();                   // reports the race to the Zone
    int ReadLobbyPreset(int* flags);
    void ConvertLobbyNumbering(int kind);
    int WaitForLobbyRank();                   // waits up to 20 s for the lobby rank
};

// The pro circuit career (TrackGame::proCircuit).
#include "ProCircuit.h"

// Formats a message (at most 512 characters) and sends it through
// g_DebugSocket.
void SendDebugMessage(const char* format, ...);

// A WinSock connection for debug messages. CreateGameObjects connects it to
// the "debugIP"/"debugPort" registry settings; TrackGame's destructor deletes
// it.
class DebugSocket {
public:
    DebugSocket();
    ~DebugSocket();
    int Connect(const char* address, int port); // 1 on failure
    int SendData(const char* data, int length);
    int SendText(const char* text);

    unsigned int socketHandle;                // WinSock socket
    int lastResult;                           // last WinSock result
    int field_0x08;
    int isConnected;                          // connected
    int socketPort;                           // port
};
extern DebugSocket* g_DebugSocket;

// The game: PCGame plus the event objects, the menus, the options and profile
// (mode), the controls, the high scores and the network and Zone links.
class TrackGame : public PCGame {
public:
    TrackGame();
    virtual ~TrackGame();
    virtual int Startup();                    // start-up checks and the EULA
    virtual int Initialize();
    virtual int OpenResources();              // opens the resource archives
    virtual int CreateGameObjects();          // creates the game objects
    virtual int OnActivate();
    virtual int Tick();                       // Game::Tick's result as 0 or 1
    virtual int OnControlRelease(ControlEvent* event, InputButtonState* entry);
    virtual int OnControlPress(ControlEvent* event, InputButtonState* entry);
    virtual int Shutdown();                   // shutdown
    virtual int FindDataFile(const char* name, char* path);

    void MuteSound();
    void StopCDAudio();
    int InProCircuitCareer();              // a pro circuit career is loaded and no demo is playing

    // Loads string resource `id` into buffer (size bytes), or
    // "Resource String Unavailable"; 1 when loaded.
    int LoadResourceString(int id, char* buffer, int size);
    // Opens (`open`) or closes the in-game menu `id`.
    void SetMenuOpen(int open, int id, int sound);

    // The event objects, one per mode.raceSettings.eventType. The bike camera
    // takes the race view of the current one, and SelectSeries picks the
    // series directory by the same type (Quarries, Baja, National, SX, Tag,
    // Enduro). EventManager::LoadEvent creates types 0 and 2.
    TrackGameViewOwner* supercrossEvent;      // event type 3 (SX)
    TrackGameViewOwner* quarryEvent;          // event type 0 (BaseQuarryEvent)
    TrackGameViewOwner* bajaEnduroEvent;      // event types 1 and 5 (Baja, Enduro)
    TrackGameViewOwner* nationalEvent;        // event type 2 (NationalRace)
    TrackGameViewOwner* tagEvent;             // event type 4 (Tag)
    KrustyUI* ui;
    EventManager* eventManager;
    SceneArchiveFinder* sceneObject;
    TrackGameMode mode;
    DirectoryList* profileDirectory;
    int menuIsOpen;
    CDAudio* cdAudio;
    ControlBinding steerBinding;  // axis of control rows 0/1 (dead zone 0.04); LoadBike's steer -> Vehicle steerAxis
    ControlBinding leanBinding;  // axis of control rows 2/3; LoadBike's lean -> Vehicle leanAxis (controlInput.y)
    ControlBinding throttleBinding;  // optional 0..1 axis of row 4; LoadBike's throttle -> Vehicle throttleAxis
    ControlMapping* controlMapping;
    ControlSetup* controlSetup; // control assignments: the profile's "control.ctl", OptControlsDlg InputDeviceDDL
    TrackRecord* highScores;                  // the high-score table
    char savedDecimalSeparator[8];
    void* languageModule;
    MSZoneInterface* networkGameObject;
    float fullNetPacketIntervalSeconds;
    float shortNetPacketIntervalSeconds;
    float fullRecordPacketIntervalSeconds;
    float shortRecordPacketIntervalSeconds;
    // AI racers in a multiplayer race: multiplayerAiRacerCount at the start,
    // and racerCount is it plus playerCount. EventManager::RemovePlayer takes
    // a leaving AI racer off it (and a leaving player off playerCount).
    int networkAiRacerCount;
    int playingReplay;
    int useReplayTape;
    int uiInteractionBlocked;
    float uiBlockedSeconds;                   // seconds UI interaction has been blocked
    int podiumFinished;                       // set when the podium ends, is skipped or fails to load; the next EndRace closes the race and clears it
    int openLocalizedWebPageOnExit;
    int openStorePageOnExit;
    ProCircuit* proCircuit;   // the pro circuit career (ProCircuit.h)
    char careerFile[0x34c8 - 0x3448];         // the pro circuit career file loaded and saved
    int screenSaverWasActive;
};

extern TrackGame* LpGame;   // the one TrackGame

#endif
