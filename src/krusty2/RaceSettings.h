// RaceSettings.h
//
// A race's settings, as the event dialogs choose them and the race, the
// event manager and the network game read them, with the start grid.
#ifndef RACE_SETTINGS_H
#define RACE_SETTINGS_H

// A start grid entry; each RaceSettings holds eight (gridOrder).
struct GridEntry {
    //! codegen: inline, as TrackGameMode's constructor clears all three grids in inline loops -> TRACKGAME.md#gridentry
    GridEntry()
    {
        playerId = 0;
        points = 0;
    }

    int playerId;  // network player id (BikeRace compares it; SelectGamePicProcs fills the grid)
    char points;  // championship points, the start grid sort key
    char racerIndex;  // racer index; BikeRace treats nonzero as an AI racer that player's host runs
};

// A race's settings. TrackGameMode holds three: raceSettings and the saved
// copies savedSettings and multiplayerSettings, which LoadProfile reads
// whole before copying savedSettings into raceSettings.
struct RaceSettings {
    int raceMode;                             // EventManager::EndRace compares it with 2
    int eventType;                            // event type (SPEventDlg EventTypeDropDown; ZoneReport sends it plus one); picks the event object
    int series;                               // series (SelectGamePicProcs.cpp; TrackGameMode::SelectSeries)
    int races;                                // RacesListBox row data, shown as "%d/%d" with racesRun (SPEventDlg::ShowRaceModeControls); cleared by EventManager::ResetEntries
    int treeCollision;                        // tree collision (SelectGamePicProcs.cpp)
    int riderCollision;                       // rider collision (SelectGamePicProcs.cpp)
    int shortTimeLimit;                       // selects a 30 (else 120) second limit (EventManager::CheckRaceOver)
    int maxBikeClass;                         // largest bike class allowed (SelectGamePicProcs.cpp)
    int lapCount;                             // laps (SelectGamePicProcs.cpp)
    int aiRacerCount;                         // AI racer count (EventManager::SendRacerResults)
    int multiplayerAiRacerCount;              // MPEventDlg OpponentsListBox row data; multiplayer racer count is this plus playerCount (BikeRace::SetSceneTime); cleared by EndNetworkGame (NetProcs.cpp)
    unsigned char randomGates;                // ChkRandomGates (SPEventDlg::SyncValues); cleared by TrackGameMode::ResetDefaults
    unsigned char gateCount;                  // LstNumGates row data (SPEventDlg::SyncValues); 30 (TrackGameMode::ResetDefaults)
    unsigned char field_0x2e[0x30 - 0x2e];
    int gateSeed;                             // atoi of the seed text (SPEventDlg::SyncValues); 1 (TrackGameMode::ResetDefaults)
    unsigned char trackNumber;                // the selected track entry's scene (SPEventDlg::SyncValues)
    unsigned char networkPlayerCount;         // lobby message players; decremented when a player leaves (EventManager::RemovePlayer)
    char trackName[0x20];                     // track name
    unsigned char field_0x56[0x138 - 0x56];
    int trackFileTime;  // ReadSceneName's GetFileTimes: st_mtime of the track scene (ZoneReport, lobby message)
    int trackFileSize;  // GetFileTimes st_size of the scene; a client with another size reports status 3
    float timeLimitMinutes;                   // "%dm" rows 2..5 (SPEventDlg::ApplyEventType), SelectGamePicProcs.cpp's minutes
    int tagBall;                              // tag ball (SelectGamePicProcs.cpp)
    int stuntMode;                            // ChkStuntMode (MPEventDlg::HandleEvent); mode 4 ranks by score, else by tag run (EventManager::RankRacers)
    GridEntry gridOrder[8];  // start grid entries, qsorted by championship points (SelectGamePicProcs); reset by TrackGameMode::ResetSettingsEntries
    unsigned char lobbySlots[0x1ec - 0x18c];
};

#endif
