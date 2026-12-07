#pragma once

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

// RTTI: TrackGame : PCGame (vtable 0x00558938; trkgame.cpp). The global
// pointer at 0x0056e26c is statically initialised to the object at
// 0x006851a0, which a dynamic initializer (0x004aa7c0) constructs with
// 0x00520870 (it writes TrackGame's vtable) and destroys at exit with
// 0x00521ae0. The camera and input code reads it throughout. Only members
// that reconstructed functions touch are declared; names are provisional.

// The race-mode objects at TrackGame+0x558..+0x568 (EventManager uses the
// first one present). They are GameObjects (slots 4 and 5, the +0x25 flag
// bits). Their members at +0x2c..+0x9c sit where BaseQuarryEvent
// (QuarryEvent.h) keeps its scene, overlays and AuralScape; the exact
// class of each owner is not established.
class Scene;  // SceneManager.h

class TagBall;  // BikeRace.h

struct RaceGateObject;  // RaceGateEvent.h

struct TrackGameViewOwner : public GameObject {
    // Legacy declarations retained with this provisional view; production
    // clock/message calls now use BaseQuarryEvent through its verified prefix.
    // 0x004e0c30 (among QuarryStuntEvent.cpp's code): shows the on/off
    // message for string `id` (racesnd.cpp passes 0x1429 and 0x14c3).
    void ShowOnOffMessage(int id, int value);
    void ResetClock();             // 0x004e1f00 (dlgprocs.cpp LoadingDlg)
    // 0x004a9d20 (dlgprocs.cpp 0x004526b0): the host picks the racer to
    // follow (+0xa8) and tells the players and the recorder (FollowRacer.cpp).
    void PickFollowedRacer();
    // Follows `racer` after `previous` (KrustyBike.cpp 0x00497986
    // passes itself, 0, 1); `tell` lets the view's own racer know.
    void SetFollowedRacer(KrustyBike* racer, KrustyBike* previous, int tell);
    // Lets every other racer know about the switch.
    void AnnounceFollowedRacer(KrustyBike* racer, KrustyBike* previous);
    // bikerace.cpp passes a racer's +0x7b8, +0x7bc and the racer
    // (0x00420650 passes 0, 1): picks entries `a` and `b` at +0x420 after
    // flagging the two it leaves; `racer` is unused.
    void SelectLapGates(int gate, int nextGate, void* racer);

    Scene* eventScene;                  // BaseQuarryEvent::eventScene (0x004df108 stores the Scene that 0x004ea7e0 sets up)
    unsigned char skyCube[0x34 - 0x30];  // BaseQuarryEvent skyCube (bytes kept)
    BikeRace* raceView;
    unsigned char visualCue[0x3c - 0x38];  // BaseQuarryEvent visualCue (bytes kept)
    FollowCamera* raceCamera;                 // the race camera (InGameProcs.cpp VCRDlg)
    unsigned char field_0x40[0x5c - 0x40];
    GameObject* statsOverlay;                 // BaseQuarryEvent::statsOverlay (StatsOverlay ctor 0x00519370, stored by 0x004e07c0)
    GameObject* radarOverlay;                 // BaseQuarryEvent::radarOverlay (RadarOverlay ctor 0x0051b690, stored by 0x004e07c0)
    GameObject* chatOverlay;                  // BaseQuarryEvent::chatOverlay (ChatOverlay ctor 0x0051cda0); BikeRace copies it to its chatOverlay
    GameObject* instrumentOverlay;            // BaseQuarryEvent::instrumentOverlay (InstrumentOverlay ctor 0x00518720, stored by 0x004e07c0)
    TextQueueOverlay* textQueue;
    float elapsedMinutes;                     // compared with the settings' time limit (EventManager 0x0045eef0)
    float elapsedSeconds;                     // RaceStatus.cpp 0x004e62d0 adds it to 60 times +0x70
    unsigned char field_0x78[0x9c - 0x78];
    GameObject* auralScape;                   // BaseQuarryEvent::auralScape (0x004dee7d stores AuralScape::Create); racesnd.cpp enables it with sound on
    unsigned char field_0xa0[0xa8 - 0xa0];
    KrustyBike* followedRacer;         // the followed racer (0x004a9d20 picks it, 0x004a9e80 switches it)
    // One struct stands in for the three owners at TrackGame +0x55c/+0x560/
    // +0x568; +0xac is a gate count in the quarry/course owners and a float
    // (stored through a cast: a float member here moves TrackGame slot 1 and
    // TrackOverlay 0x0051a560) in the bike race owner.
    int gateCount;                            // RaceStatus.cpp 0x004e6a50 wraps a racer's next gate by it
    int lapGate;  // picked gate: bikerace/KrustyBike pass the racer's lapGate (0x00404df0)
    int nextLapGate;  // picked gate: the racer's nextLapGate = (lapGate + 1) % count (0x00404df0)
    unsigned char field_0xb8[0xdc - 0xb8];
    TagBall* ball;                     // string 0x14b7 "FREE BALL!" while set and no racer "is IT!" (StatsOverlay 0x0051aa40)
    unsigned char field_0xe0[0x420 - 0xe0];
    RaceGateObject* gates[1];  // BikeRace 0x0041d170 builds gateList from the first +0xac entries
};

// Settings blocks of TrackGameMode, passed to its reset helpers (0x00522720,
// 0x00522780, 0x005227d0, 0x00522800, 0x00522cb0); 0x005231f0 saves each one
// whole, which gives their sizes.
// The last 0x14 bytes of TrackGameInterfaceOptions. 0x00522720 clears
// them through a pointer advanced to +0x360 with a fresh zero register, which
// suggests an inline helper (provisional; that function is still a near miss).
// One chosen garage curve row per bike class, in the order of
// g_BikeClassEngineSizes (0x0056cb6c: 125, 250, 400, 500, 600 in retail
// .data); OptionProcs.cpp indexes the same five ints by BikeClassOf(cc).
struct GarageCurveChoice {
    void ClearCurveChoices() {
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

struct TrackGameInterfaceOptions {       // TrackGameMode+0x6ac, 0x374 bytes
    int instrumentOverlayOn;                  // (TrackGameMode +0x6ac)
    int showRaceStatistics;                   // (+0x6b0: TrackOverlay 0x00519980)
    int chatInputLine;                        // (+0x6b4: 1 shows the chat input line)
    int showNameTags;                         // (+0x6b8: TrackOverlay 0x005190e0)
    int showRiderNames;                       // RiderNamesCheckBox (OptionProcs.h)
    int showRiderPositions;                   // RiderPositionCheckBox
    int showPodiums;                          // ChkPodiums
    int uiAnimations;                         // ChkUIAnims
    int introMovieOn;                         // (+0x6cc: Intro1Dlg)
    int playerIndicator;                      // ChkPlayerIndicator
    int toolTips;                             // ChkToolTips
    int wreckResetOnTrack;                    // ChkWreckResetOnTrack
    int maxAIBikes;                           // (TrackGameMode +0x6dc maxAIBikes, EditMaxAIBikes); 0x00522720 resets it to 2
    int field_0x34;
    int field_0x38;
    int field_0x3c;
    int field_0x40;
    int field_0x44;
    unsigned char field_0x48[0x360 - 0x48];
    GarageCurveChoice garageCurveChoice;  // TrackGameMode+0xa0c garageCurveChoice[5] (0x6ac + 0x360)
};

struct TrackGameSoundOptions {       // TrackGameMode+0xa20, 0x2c bytes
    int cdAudioOn;                            // (TrackGameMode+0xa20): CD audio on, reset to 0
    int uiSounds;                             // UserInterfaceSoundsCheckBox (OptionProcs.h)
    int soundOn;                              // (TrackGameMode+0xa28): sound on
    int field_0x0c;
    int soundHardware;                        // SoundHardwareCheckBox
    int eaxEnabled;                           // (TrackGameMode+0xa34): LoadProfile passes it to allowEAXExtension
    int positionSounds;                       // (TrackGameMode+0xa38): position sounds on
    int uiVolume;                             // UserInterfaceVolumeSlider
    int soundVolume;                          // (TrackGameMode+0xa40): sound volume
    int field_0x24;
    int use16BitSound;                        // (TrackGameMode+0xa48): 16-bit (else 8-bit) primary format in LoadProfile
};

struct TrackGameGraphicsOptions {       // TrackGameMode+0xa4c, 0x1c bytes
    int displayMode;                          // (TrackGameMode+0xa4c): display mode index
    int shadows;                              // (TrackGameMode+0xa50): shadows on
    int particles;                            // (TrackGameMode+0xa54): particles on
    int field_0x0c;
    int skyCube;                              // (TrackGameMode+0xa5c): sky cube on
    int field_0x14;
    int detailLevel;                          // (TrackGameMode+0xa64): detail level 0..9
};

struct TrackGameControlOptions {       // TrackGameMode+0xa68, 0x30 bytes (ResetControlOptions)
    int responseSliders[7];                   // 50 each: Steering, Crossup, Pitch, PressThrottle, PressBrakes, ReleaseThrottle, ReleaseBrakes sliders (OptionProcs.h)
    int feedback;                             // FeedbackSlider
    int joystickOn;                           // TrackGameMode+0xa88 joystickOn, reset to 1
    int gasGyro;                              // ChkGasGyro, reset to 0
    int brakeGyro;                            // ChkBrakeGyro, reset to 1
    int analogAxes;                           // ChkAnalogAxes
};

// TrackGameMode+0xfd8, +0x1034 and +0x1090 (0x5c bytes each).
struct TrackGameGarageOptions {
    int engineSize;
    int fourStroke;
    int weight;                               // KrustyUI "Weight" (OptionProcs.h)
    float suspension[6];
    int eqBands[11];                          // from KrustyUI's +0xec table
    int firstBand;                            // KrustyUI "RPMLowerLimit" (OptionProcs.h)
    int lastBand;                             // KrustyUI "RPMUpperLimit"
    int bandStep;                             // a tenth of their range
};

// The five enumerated network sessions at TrackGameMode+0xa98.
// The constructor builds them with the eh vector constructor iterator. Their
// unwind actions (in the constructor's and destructor's handlers) call an
// out-of-line destroyer (0x00522420, `this` in ecx) that the destructor
// inlines, which is the shape of an implicit destructor of an enclosing
// class (strong inference).
struct SessionList {
    SessionInfoType entries[5];  // NetProcs.cpp enumerates sessions into it and indexes it by selectedSession
};

// The player's bike and rider choice at TrackGameMode+0x1974 and its saved
// copy at +0x1a3c (0xc8 bytes each; 0x005231f0 copies it whole). Its layout
// is the first 0xc8 bytes of RacerSlot: SelectGamePicProcs.cpp
// passes its three names to 0x00521fb0 and copies +0xc4 into a racer slot,
// and the constructor sets +0xc0 (strong inference).
struct RacerChoice {
    char bikeModel[0x40];                     // bike model name (dlgprocs.cpp SPBikeRiderDlg)
    char bikeName[0x40];                      // bike name
    char riderName[0x40];                     // rider name
    int modelIndex;                           // -1 (constructor)
    int bikeIndex;                            // SelectGamePicProcs.cpp
};

// Per-racer record; TrackGameMode holds eight at +0x1be4, after
// the count at +0x1be0 (EventManager 0x0045fbd0 copies whole records).
// TrackGameMode's constructor builds them with 0x00521f30 (no destructor).
struct RacerSlot {
    RacerSlot();
    // 0x00521fb0 (SelectGamePicProcs.cpp passes TrackGameMode+0x1974, +0x19b4 and +0x19f4).
    void SetBikeAndRiderNames(void* modelText, void* bikeText, void* riderText);
    void ClearLeft();                         // 0x00522050 (dlgprocs.cpp LoadingDlg): clears +0xc8

    char bikeModelName[0x40];                 // 0x00521fb0 copies three names (at most 63 chars)
    char bikeName[0x40];
    char riderName[0x40];
    int plateNumber;                          // SelectGamePicProcs.cpp
    int bikeIndex;                            // SelectGamePicProcs.cpp
    int hasLeft;                              // set when the player leaves (EventManager slot 24)
    int isReady;                              // ready
    float lowestMessageDelay;                 // lowest message delay (bikerace.cpp slot 24); FLT_MAX initially
    int networkPlayerId;                      // network player id
    int racerIndex;                           // player's racer index (EventManager slot 24)
    char playerName[0x10];                    // player name (SelectGamePicProcs.cpp)
    int engineSize;                           // bike record +0x8c (SelectGamePicProcs.cpp 0x004f2340)
    int fourStroke;                           // bike record +0x90
    unsigned char hasMprSkin;  // with registry MPR == 123 BikeRace gives the rider "MPR.tga"; 1 (constructor)
    unsigned char pad_0xf5[0xf8 - 0xf5];      // no retail access; the int members pad the record to 0xf8
};

// Object embedded at TrackGame+0x578; KrustyBikeCamera slot 52 reads its
// mode. Its methods are uiinfo.cpp's (0x00521f30..0x00524106). It is 0x2dc0
// bytes: 0x005231f0 constructs one on its stack, and the constructor and the
// save/load code use offsets up to +0x2dbc (TrackGame+0x578..+0x3337).
class TrackGameMode {
public:
    TrackGameMode();
    int FindCdDirectory(); // 0x00523bf0 (TrackGame slot 1 retries until it passes)
    int FindDataDirectory(); // 0x00523c90 (TrackGame slot 1)
    ~TrackGameMode();
    int GetSelectedSeries();
    void SelectSeries(int series); // 0x005240e0 (TrackRecord.cpp 0x00520390)
    // 0x00523d30 (OptionProcs.cpp: "MCM2HELP"): opens `topic`'s .hlp file
    // with ShellExecuteA (passing `parameters`); 1 when found.
    int OpenHelp(const char* topic, const char* parameters);
    void ResetDefaults();             // 0x00522440 (OptionProcs.cpp)
    void LoadControllerChoice();             // 0x00523000 (OptionProcs.cpp)
    void SaveControllerChoice();             // saves the controller choice
    int WaitForCd();              // asks for the CD until it is found; 0 on cancel
    void SaveProfile();                           // 0x00523580 (TrackGame slot 15)
    int FindDataFile(const char* name, char* path); // 0x005238f0 (TrackGame slot 18)
    // 0x00522680 (TrackGame slot 4; SelectGamePicProcs.cpp's network start):
    // clears the selected session, the racers and the entries.
    int ResetNetworkRace();
    // Reset helpers called by 0x00522440.
    void ResetInterfaceOptions(TrackGameInterfaceOptions* options);
    void ResetSoundOptions(TrackGameSoundOptions* options);
    void ResetGraphicsOptions(TrackGameGraphicsOptions* options);
    void ResetControlOptions(TrackGameControlOptions* options); // +0xa68..+0xa94
    void ReloadResourceStrings(char (*names)[0x80]);   // reloads resourceStrings
    void CopyGarageTables(TrackGameGarageOptions* options);
    void ResetSuspension(TrackGameGarageOptions* options); // all six at 0.5f
    void ResetEngineOptions(TrackGameGarageOptions* options); // 250, two stroke, tables
    void ResetGarageOptions(TrackGameGarageOptions* options); // the two above
    void ResetSettingsEntries();              // raceSettings +0x14c
    // Picks the display mode (640x480x16 preferred) on the
    // adapter whose GUID is `guid`, and stores the adapter GUID.
    void ChooseDisplayMode(const void* guid, int* mode);
    int CreateDirectoryLists();              // 0x00522d00 (TrackGame slot 4): creates the directory lists
    int LoadProfile();              // 0x005231f0 (TrackGame slot 4)
    void LoadBonusTrackNames();             // 0x00523e50 (KrustyUI 0x004988a0)
    void CopyCurrentSeriesDirectory(char* name);   // 0x00523b70 (SelectGamePicProcs.cpp)
    int CopySeriesDirectory(short a, short b, char* name); // copies the series' directory
    // 0x00523a60 (near uiinfo.cpp's literals): finds `name`.`kind` (under
    // directory `subdirectory` when nonempty) and stores the directory it is in
    // (EventManager 0x0045cb70 asks for "env", OpenHelp for "hlp").
    // Returns 0 when the file is not found.
    int FindFileDirectory(int subdirectory, char* name, const char* kind, char* path);

    char profileName[16];                     // "ui\profile\%s\control.ctl", string 0x1466 "Current Profile:"; slot 4 sets it from the network object
    char playerName[0x80];                // player name (NetProcs.cpp opens sessions with it)
    int nameTagShade;                         // name tag grey step 0..5 (ChatOverlay 0x0051e7c0, 0x0051e910)
    int difficulty;                           // "RadLODEasy" group (PCNewDlg reads the same group as the difficulty)
    int savedDifficulty;                      // saved +0x94 (dlgprocs.cpp SinglePlayerDlg)
    int showNewbieDialog;                 // cleared by MPBikeRiderDlg (SelectGamePicProcs.cpp); opens NewbieDlg (dlgprocs.cpp)
    char seriesDirectories[6][0x100];     // directories (TrackRecord.cpp 0x0051f0b0)
    int currentSeriesDirectory;           // a directory name pointer for TrackRecord.cpp 0x0051f2c0; EventManager 0x0045cb70 passes it to 0x00523a60
    int field_0x6a4;                          // cleared when a network race fails to load (dlgprocs.cpp LoadingDlg)
    int visualCuesOn;                         // visual cue and runway lights on (QuarryStuntEvent.cpp)
    int instrumentOverlayOn;                  // instrument overlay on (QuarryStuntEvent.cpp)
    int showRaceStatistics;                   // shows the race statistics (TrackOverlay 0x00519980)
    int chatInputLine;                        // 1 shows the chat input line (QuarryStuntEvent.cpp)
    int showNameTags;                         // shows the racers' name tags (TrackOverlay 0x005190e0)
    int showRiderNames;                       // RiderNamesCheckBox (TrackGame+0xc24's TrackGameInterfaceOptions); TrackOverlay 0x0051e390
    int showRiderPositions;                   // RiderPositionCheckBox; TrackOverlay 0x0051e390
    int showPodiums;                          // ChkPodiums (TrackGame+0xc24's TrackGameInterfaceOptions +0x18); EventManager 0x0045d480
    int uiAnimations;                         // ChkUIAnims; copied to the GUI's +0xec (KrustyUI 0x004988a0)
    int introMovieOn;                         // intro movie on (dlgprocs.cpp Intro1Dlg)
    int playerIndicator;                      // ChkPlayerIndicator (block +0x24); BikeRace 0x00417ed0
    int toolTips;                             // ChkToolTips; copied into GUI layer 0's tool tip (EventManager 0x0045e710)
    int wreckResetOnTrack;                    // ChkWreckResetOnTrack (block +0x2c)
    int maxAIBikes;                           // most AI bikes ("EditMaxAIBikes", SelectGamePicProcs.cpp)
    unsigned char field_0x6e0[0x6f4 - 0x6e0];
    char trackNames[6][0x80];             // a track name per game type (SelectGamePicProcs.cpp)
    int trackIndices[6];                  // a track index per game type (SelectGamePicProcs.cpp)
    int garageCurveChoice[5];             // the garage curve chosen per bike class (OptionProcs.cpp's +0x360)
    int cdAudioOn;                            // first of the 0x2c-byte sound block; LeaveRaceForMenu 0x0045e710 calls StopCDAudio 0x00521a40 when clear
    int uiSounds;                             // UserInterfaceSoundsCheckBox (TrackGame+0xf98's TrackGameSoundOptions); selects uiVolume for the GUI's +0x34c (KrustyUI 0x004988a0)
    int soundOn;                              // sound on (racesnd.cpp)
    int field_0xa2c;
    int soundHardware;                        // SoundHardwareCheckBox (TrackGame+0xf98's TrackGameSoundOptions +0x10)
    int eaxEnabled;                           // TrackGame slot 4 audio argument
    int positionSounds;                       // position sounds on (racesnd.cpp 0x004e39b0)
    int uiVolume;                             // UserInterfaceVolumeSlider
    int soundVolume;                          // sound volume (racesnd.cpp 0x004e3430)
    unsigned char field_0xa44[0xa48 - 0xa44];
    int use16BitSound;                        // selects 16 (else 8) in TrackGame slot 4
    int displayModeIndex;                     // display mode index (EventManager 0x0045e710)
    int shadowsOn;                            // shadows on (QuarryStuntEvent.cpp)
    int particlesOn;                          // particles on (QuarryStuntEvent.cpp)
    unsigned char field_0xa58[0xa5c - 0xa58];
    int skyCubeOn;                            // sky cube on (QuarryStuntEvent.cpp)
    unsigned char field_0xa60[0xa64 - 0xa60];
    int detailLevel;                          // detail level 0..9 (QuarryStuntEvent.cpp)
    int responseSliders[7];                   // Steering, Crossup, Pitch, PressThrottle, PressBrakes, ReleaseThrottle, ReleaseBrakes sliders (TrackGame+0xfe0's TrackGameControlOptions)
    int feedback;                             // FeedbackSlider
    int joystickOn;                           // joystick input on (bikerace.cpp slot 16)
    int gasGyro;                              // toggled by key 0x22, shown as string 0x140d "Gas Gyro" ON/OFF (bikerace.cpp slot 23)
    int brakeGyro;                            // toggled by key 0x30, shown as string 0x142d "Brake Gyro" ON/OFF (bikerace.cpp slot 23)
    int analogAxes;                           // ChkAnalogAxes (TrackGame+0xfe0's TrackGameControlOptions +0x2c)
    SessionList sessions; // enumerated sessions (NetProcs.cpp)
    int selectedSession;                  // selected session (NetProcs.cpp)
    unsigned char garageOptions[0x5c];       // garage settings (UNKNOWN_GARAGE_SETTINGS); restored from +0x1034 when a replay is left (InGameProcs.cpp)
    unsigned char optionsBackup[0x5c];        // copy of +0xfd8 (dlgprocs.cpp, InGameProcs.cpp)
    unsigned char multiplayerGarageOptions[0x10ec - 0x1090]; // garage settings kept for multiplayer: saved when a multiplayer race starts (0x004536e0), restored by MultiPlayerDlg
    int championshipInProgress;               // set when a race-mode 2 series starts (points reset); hides the race count
    int customGarageCurves[5][3][11];     // custom garage curves per bike class (OptionProcs.cpp)
    int bonusTrackUnlocked[6];            // a bonus track is listed only when set (SelectGamePicProcs.cpp)
    char bonusTrackNames[6][0x20];        // each series' BonusTrack from PCSched.pb (LoadBonusTrackNames)
    char resourceStrings[10][0x80];           // string resources 0x1420, 0x1417..0x141f (uiinfo.cpp 0x00522840)
    int videoSettings[5];                 // video settings: forced video memory, then four detail levels (OptionProcs.cpp)
    int bikeUnlockFlags;                      // bit 0 unlocks kind 10 bikes (SelectGamePicProcs.cpp)
    RacerChoice racerChoice;  // the player's bike and rider; restored from +0x1a3c when a replay is left (InGameProcs.cpp)
    RacerChoice racerChoiceBackup;
    unsigned char multiplayerRacerChoice[0x1bcc - 0x1b04]; // racerChoice kept for multiplayer (same paths as +0x1090)
    int plateNumber;                          // SelectGamePicProcs.cpp
    int lobbyRank;                            // 0x0049c600 WaitForLobbyRank; 1..100 is copied to +0x1bcc
    int lobbyPresetFlags;                     // 0x0049c2f0 ReadLobbyPreset (-1 until read)
    int maxOpponents;                         // largest opponent count (SelectGamePicProcs.cpp)
    int field_0x1bdc;                         // cleared by TrackGameMode 0x00522440
    int racerCount;                           // racer count (EventManager 0x0045e550)
    RacerSlot racers[8];      // the race's racer slots
    int networkGame;                          // network game (racesnd.cpp 0x004e5780)
    Guid displayAdapterGuid;       // display adapter GUID (TrackGameMode 0x00522e20)
    int savedCameraState;                     // KrustyBikeCamera state (slots 61, 62); saved in uiinfo
    float savedCameraDistance;                // KrustyBikeCamera presets (slots 59, 60): follow distance (10.3)
    float savedCameraPitch;                   // follow pitch (0.471)
    float savedCameraYaw;                     // follow yaw (1.065)
    float savedCameraFieldOfView;             // target field of view (85)
    int installType;                      // 2 when the game runs without the CD (uiinfo.cpp 0x00523c90)
    char installDirectory[0x104];         // installed data directory (uiinfo.cpp 0x00523c90)
    char cdDataDirectory[0x104];          // CD data directory (uiinfo.cpp 0x00523bf0)
    char cdDriveRoot[4];                  // CD drive root (uiinfo.cpp 0x00523bf0)
    DriveList* driveList;          // constructor call 0x005221d2; Rescan call 0x005221e7
    DirectoryList* highScoreDirectoryList;    // scanned by TrackRecord.cpp 0x00520390
    DirectoryList* trackDirectoryList;    // track directories (SelectGamePicProcs.cpp)
    CombinedDirectoryList* field_0x25e8;      // created by 0x00522d00
    char ghostFile[0x104];                // the ghost file raced against (dlgprocs.cpp GhostFilesDlg)
    int saveGhost;                            // mode 4 saves a ghost (EventManager 0x0045cdc0)
    char replayFile[0x104];               // the replay file played (dlgprocs.cpp ReplayFilesDlg)
    RaceSettings raceSettings; // current race settings
    RaceSettings savedSettings; // saved copy, restored when a replay is left (InGameProcs.cpp)
    RaceSettings multiplayerSettings; // race settings kept for multiplayer (same paths as +0x1090)
    int saveReplay;                           // saves a replay (EventManager 0x0045cdc0)
};

#include "SceneArchiveFinder.h"

// Object at TrackGame+0x3338, deleted through its virtual destructor.
// The object at TrackGame+0x3340 is CDAudio (CDAudio.h).

// TrackRecord, the object at TrackGame+0x3400, is in TrackRecord.h.

// One control assignment of ControlSetup: the device kind
// (0 keyboard, 1 mouse, 2 joystick; -1 unassigned) and the key, button or
// negative axis direction code. Saved as "kind,code" (DeviceSetup.cpp).
struct ControlAssignment {
    int kind;
    int code;
};

// Object at TrackGame+0x33fc (constructor near DebugOverlay.cpp's literals;
// no destructor). Methods in DeviceSetup.cpp; descriptive name (control.ctl "Setup").
class ControlSetup {
public:
    ControlSetup();
    // OptionProcs.cpp's control mapping dialog (provisional roles).
    void SetAssignment(int device, int row, int kind, int code);
    int FindDuplicateAssignment(int row, int kind, int code, int* other);
    void ApplyDevice(const char* path, int device);
    void LoadControlFile(const char* path);                        // 0x00448990 (uiinfo.cpp 0x00523000)
    void SaveControlFile(const char* path);                        // 0x004489e0 (uiinfo.cpp 0x00523130)
    int ChooseDefaultDevice();                                         // 0x00449220 (uiinfo.cpp 0x00523000)
    void GetAssignmentName(int device, int row, char* text);
    int FormatAssignmentName(int kind, int code, char* text);
    // 0x00448a50 / 0x00448bc0: reads / writes "Controller<device>",
    // "Key<row>" of the control file `path`.
    void LoadAssignment(int device, int row, const char* path);
    void SaveAssignment(int device, int row, const char* path);
    // Binds an axis binding to the device of `kind`.
    int BindAxis(ControlBinding* binding, int kind, int code, int code2);
    // Enters `code` for `control` in TrackGame's control mapping.
    int BindButton(int control, int code, int kind);

    int currentDevice;                        // input device (OptionProcs.cpp "InputDeviceDDL")
    ControlAssignment assignments[8][14]; // per input device, per control row
};

// One player reported by 0x004aa670.
struct ZonePlayerRecord {
    char name[0x40];
    unsigned char position;                   // 1, other nonzero or zero: flags 2, 4 or 16
    int score;
};

// One racer's line of the race status. The names are the
// labels of 0x0049c770's debug messages.
struct ZoneRaceRecord {
    unsigned char bikeManufacturer;           // "Bike %d-%d": the bike manufacturer
    unsigned char bikeType;                   // and the bike type
    unsigned char position;                   // "Position"
    unsigned char pad_0x03;                  // never written by 0x0049c770 (bytes +0..+2, then dwords)
    int fastestLap;                           // "FastestLap" (x100)
    int totalRunningTime;                     // "TotalrunningTime" (x100)
    int largestStuntPoints;                   // "LargestSingleStuntPoints"
};

// The race status 0x0049c770 passes to 0x004aa670 with its size (0x88).
struct ZoneRaceStatus {
    unsigned char eventType;                  // event type index plus one
    unsigned char trackEntry;                 // 0x0049ca60(2): the track's 1-based entry, 0 when not found
    unsigned char laps;                       // laps
    unsigned char pad_0x03;                  // never written by 0x0049c770
    int longestRunningTime;                   // the longest total running time
    ZoneRaceRecord records[8];
};

// Base of the +0x3410 object; its constructor sits among
// FontTextureManager.cpp's literals.
class MSZoneInterfaceBase {
public:
    MSZoneInterfaceBase();

    // The constructor clears +0 and +4; 0x004aa350 sets them
    // (MSZoneInterface.cpp).
    DirectPlay4A* directPlay;
    DirectPlayLobby3A* lobby;
    ZonePlayerRecord players[8];       // reported by 0x004aa670
    unsigned char field_0x248[0x24c - 0x248];
    // 0x0049c2f0 fills these from the lobby preset: a tag's value minus
    // one, or -1 when the tag is missing.
    int eventTypeIndex;                       // "EventTypeIndex"
    int eventTypeLocation;                    // "EventTypeLocation"
    int trackVariant;                         // the race settings' +0x34 (a byte there)
    char trackName[0x40];                     // track name copied when +0x250 is set
    int bikeManufacturer;                     // the lobby's bike model (SelectGamePicProcs.cpp); "BikeManufacturer"
    int bikeType;                             // "BikeType"
    int bikeIndex;                            // tested after 0x0049ca60(1)
    ZoneRaceStatus raceStatus;         // sent through 0x004aa670 by 0x0049c770
};

// Object at TrackGame+0x3410, created for network games. It has no
// constructor of its own: `new` calls the base constructor directly and uses
// the allocation (not the constructor's result), and its method sits among
// MSZoneInterface.cpp's literals.
class MSZoneInterface : public MSZoneInterfaceBase {
public:
    void SetDirectPlay(DirectPlay4A* a, DirectPlayLobby3A* b);
    // MSZoneInterface.cpp: 0x004aa360 / 0x004aa4e0 ask the lobby for the
    // preset / rank property and copy it into `buffer` (at most `size`
    // bytes); 0x004aa670 reports `count` players through a COM object.
    int GetLobbyPreset(char* buffer, unsigned int size);
    int GetLobbyRank(char* buffer, unsigned int size);
    int SubmitScores(unsigned int count, void* a, void* b);
    int ReportRaceToZone();                   // 0x0049c770 (EventManager 0x0045e550): reports the race to the Zone
    int ReadLobbyPreset(int* flags);          // 0x0049c2f0 (SelectGamePicProcs.cpp: TrackGameMode+0x1bd4)
    void ConvertLobbyNumbering(int kind);
    int WaitForLobbyRank();                   // 0x0049c600 (SelectGamePicProcs.cpp): waits up to 20 s for the lobby rank
};

// Object at TrackGame+0x3444 (0x00521cd0 tests that it exists): the pro
// circuit career, declared in ProCircuit.h.
#include "ProCircuit.h"

// cdecl 0x00520820 (near TrackRecord.cpp's literals): formats a message
// (_vsnprintf into 0x200 bytes) and sends it through 0x0068a48c.
void SendDebugMessage(const char* format, ...);

// Global object at 0x0068a48c, deleted by TrackGame's destructor. Slot 4
// connects it to the "debugIP"/"debugPort" registry settings (name tier 3).
class DebugSocket {
public:
    DebugSocket();           // 0x004ad3b0 (defined in Net.cpp)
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

class TrackGame : public PCGame {
public:
    TrackGame();
    virtual ~TrackGame();                     // 0x00521ae0 (deleting wrapper 0x00520a90)
    virtual int Startup();                    // start-up checks and the EULA
    virtual int Initialize();                 // PCGame's slot 2
    virtual int OpenResources();              // opens the resource archives
    virtual int CreateGameObjects();          // creates the game objects
    virtual int OnActivate();
    virtual int Tick();                       // Game's slot 10 as a flag
    virtual int OnControlRelease(ControlEvent* event, InputButtonState* entry);
    virtual int OnControlPress(ControlEvent* event, InputButtonState* entry);
    virtual int Shutdown();                   // shutdown
    virtual int FindDataFile(const char* name, char* path);

    void MuteSound();
    void StopCDAudio();
    int InProCircuitCareer();              // proCircuit set and KrustyUI playingDemo (+0x4a8) clear

    // Loads string resource `id` into buffer (size bytes), or
    // "Resource String Unavailable"; 1 when loaded.
    int LoadResourceString(int id, char* buffer, int size);
    // Opens (`open`) or closes the in-game menu `id`.
    void SetMenuOpen(int open, int id, int sound);

    // The event objects, one per mode.raceSettings.eventType: KrustyBikeCamera
    // slot 10 (0x00497e20) takes +0x34 of the one for the event type, and
    // the type also picks the series directory (0x005240e0: Quarries, Baja,
    // National, SX, Tag, Enduro). 0x0045cb70 creates types 0 and 2.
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
    TrackRecord* highScores;                  // the high-score table (TrackRecord.cpp)
    char savedDecimalSeparator[8];
    void* languageModule;
    MSZoneInterface* networkGameObject;
    float fullNetPacketIntervalSeconds;
    float shortNetPacketIntervalSeconds;
    float fullRecordPacketIntervalSeconds;
    float shortRecordPacketIntervalSeconds;
    int networkAiRacerCount;                   // AI racers in a multiplayer race (multiplayerAiRacerCount at the start; racerCount = it + playerCount); EventManager 0x0045fbd0 decrements it for a leaving player whose entry has racer +0x11c0 set (Game+0x18 otherwise)
    int playingReplay;
    int useReplayTape;
    int uiInteractionBlocked;
    float uiBlockedSeconds;                   // seconds UI interaction has been blocked (EventManager slot 10)
    int podiumFinished;                       // set when the podium ends, is skipped or fails to load; the next EndRace closes the race and clears it
    int openLocalizedWebPageOnExit;
    int openStorePageOnExit;
    ProCircuit* proCircuit;   // the pro circuit career (ProCircuit.h)
    char careerFile[0x34c8 - 0x3448];         // the pro circuit career file loaded/saved (ProCircuitProcs.cpp)
    int screenSaverWasActive;
};

extern TrackGame* g_TrackGame;   // initialised to the TrackGame singleton 0x006851a0
