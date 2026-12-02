#include "GUIManagerCore.h"
// SelectGamePicProcs.cpp (__FILE__ 0x00573c6c): the multiplayer lobby
// dialogs. Extent 0x004f1740..0x004f975b: the player-record initializers
// 0x004f1740..0x004f1793 open it, the first __FILE__ user is
// 0x004f17a0 (line 0xb4 at 0x004f19f3), the last allocation 0x004f8047;
// MPEventDlg, MPBikeRiderDlg, MPOptionsDlg and MultiPlayerDlg's vtables
// point into it, their type descriptors (0x00573e58...) sit in its .data
// after the __FILE__ literal, and its unwind funclets are
// 0x0054dfd6..0x0054e156. The vector initializers 0x004f9620..0x004f975b
// close it; SelectiveGravityModel.cpp starts at 0x004f9760. Names are
// provisional.

#include "SelectGamePicProcs.h"
#include "../krusty2/motion/D3DIMSoultreeCharacter.h"

#include "DialogEventKind.h"
#include "UIControlType.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "BackgroundImage.h"
#include "Camera.h"
#include "DebugAlloc.h"
#include "DlgProcs.h" // MainDlg, built inline by slot 24 (0x004f43c1)
#include "EventManager.h"
#include "../krusty2/math/FastMath.h"
#include "MatrixUtil.h"
#include "Net.h"
#include "TextureMap.h"
#include "Track.h"
#include "TrackGame.h"
#include "DirectPlayMessages.h"   // DPMsgDestroyPlayerOrGroup
#include "TrackOverlay.h"   // ChatMessage (0x85)
#include "RaceMode.h"
#include "NetMessageType.h"

// A truncating copy into a `size`-byte buffer (as in DlgProcs.cpp).
#define COPY_TEXT(dest, source, size)                              \
    {                                                              \
        int length = strlen(source);                               \
        int copied = length > (size) - 1 ? (size) - 1 : length;    \
        strncpy(dest, source, copied);                             \
        (dest)[copied] = 0;                                        \
    }

// The four vector constants many retail files declare: 0x00689ce8,
// 0x00689cf8, 0x00689db0 and 0x00689cd8. Their initializers
// (0x004f9620..0x004f975b) follow this file's last function rather than
// preceding its first; only this file's code (0x004f7c1f, 0x004f8940,
// 0x004f8a90) reads them, so they are this file's copies.
static const Vector3 kVec3Zero = Vector3(0.0f, 0.0f, 0.0f);
static const Vector3 kVec3XAxis = Vector3(1.0f, 0.0f, 0.0f);
static const Vector3 kVec3YAxis = Vector3(0.0f, 1.0f, 0.0f);
static const Vector3 kVec3ZAxis = Vector3(0.0f, 0.0f, 1.0f);

// Seven player records (0x18 bytes each, 0x00689d08). The constructor stub
// 0x004f1740, its body 0x004f1750, the atexit thunk 0x004f1770 and the
// destructor 0x004f1780 run the vector constructor/destructor iterators with
// PlayerInfoType's constructor (0x004adcc0) and destructor (0x00523c80).
// Ownership (docs/INITIALIZERS.md): .CRT$XCU lists 0x004f1740 right after
// this file's vector initializers 0x004f9620..0x004f9710 and apart from
// SceneManager.cpp's, the array lies inside this file's .bss block, and
// only this file's code reads it.
PlayerInfoType g_LobbyRemotePlayers[7];

// d3drm.dll's D3DRMVectorRotate (declared as in FollowCamera.h): rotates
// `vector` about `axis` by `theta`.
extern "C" Vector3* __stdcall D3DRMVectorRotate(Vector3* result, Vector3* vector, Vector3* axis,
                                                float theta);

// Inline vector helpers of the bike views (as in DlgProcs.cpp).
static inline Vector3 VectorDifference(const Vector3& a, const Vector3& b) {
    return Vector3(a.x - b.x, a.y - b.y, a.z - b.z);
}

static inline Vector3 VectorSum(const Vector3& a, const Vector3& b) {
    return Vector3(a.x + b.x, a.y + b.y, a.z + b.z);
}

// The bike view's length: the squares are accumulated one statement at a
// time (x first), and unit vectors skip the square root. A single
// `x*x + y*y + z*z` expression squares z first (0x004f78a0).
static inline float VectorLength(const Vector3& v) {
    float lengthSquared = v.x * v.x;
    lengthSquared += v.y * v.y;
    lengthSquared += v.z * v.z;
    if (lengthSquared == 1.0f)
        return 1.0f;
    return FastSqrt(lengthSquared);
}

static inline Vector3& operator*=(Vector3& v, float scale) {
    v.x *= scale;
    v.y *= scale;
    v.z *= scale;
    return v;
}

int g_LobbyRemoteReady[7];
int g_LobbyRemoteReadyAnnounced[7];
int g_LobbyLocalReady;
int g_LobbyRemotePlayerCount;
int g_LobbyReadyBlockReason;

// A player's state (type 2).
struct PlayerStateMessage {
    unsigned char type;                       // +0x00 SendRaw (0x004ad280) writes the type byte here
    unsigned char ready;                      // +0x01: ready
    char bikeName[0x40];                      // +0x02: bike name (racer slot +0x40)
    char bikeModelName[0x40];                 // +0x42: bike model name (racer slot +0x00)
    char riderName[0x40];                     // +0x82: rider name (racer slot +0x80)
    unsigned char bikeIndex;                  // +0xc2: racer slot +0xc4
    unsigned char requestedRacers;            // +0xc3: requested racers
    int sendTime;                             // +0xc4: send time
    int engineSize;                           // +0xc8: engine size (racer slot +0xec)
    unsigned char fourStroke;                 // +0xcc: four-stroke (racer slot +0xf0)
    unsigned char hasMprSkin;                 // +0xcd: racer slot +0xf4
    int plateNumber;                          // +0xd0: racer slot +0xc0
};

// The player removal message (type 0x8e).
struct RemovePlayerMessage {
    int header;                               // +0x00 SendRaw (0x004ad280) writes the type byte here and the sequence at +0x02
    int playerId;                             // +0x04: player id
};

// A racer's random grid key (12 bytes; 0x004f2340 sorts them).
struct GridDrawKey {
    int playerId;                             // +0x00: player id
    float key;                                // +0x04: random key
    char racerIndex;                          // +0x08: racer index
};

// The lobby start message (type 0x83, 0x8d8 bytes).
struct LobbyStartMessage {
    int header;                               // +0x00 SendRaw (0x004ad280) writes the type byte here and the sequence at +0x02
    short start;                              // +0x04: start
    RaceSettings raceSettings; // +0x08: TrackGame+0x2d70
    int difficulty;                           // +0x1f4: TrackGame+0x60c (mode.difficulty)
    int plateNumbers[8];                      // +0x1f8: racer slot +0xc0 (plate number)
    char playerNames[8][0x10];                // +0x218: racer slot +0xdc (name)
    char bikeModelNames[8][0x40];             // +0x298: racer slot +0x00 (bike model name)
    char bikeNames[8][0x40];                  // +0x498: racer slot +0x40 (bike name)
    char riderNames[8][0x40];                 // +0x698: racer slot +0x80 (rider name)
    int engineSizes[8];                       // +0x898: racer slot +0xec (engine size)
    int fourStrokes[8];                       // +0x8b8: racer slot +0xf0 (four-stroke)
};

// 0x004f17a0
int FillFileList(DirectoryList* directories, const char* directory, const char* pattern, const char* kind,
                 int largePictures, const char* picture, const char* listName, char* name, int* value,
                 UIDialog* dialog, int b, int append) {
    char first[260];
    char second[260];
    char fallback[260];
    char selected[260];
    char found[260];
    char path[260];
    char file[260];
    char entry[260];
    char text[64];
    UIListBox* list = 0;
    int index = 0;
    if (!dialog)
        dialog = g_TrackGame->ui->gui->FindInputDialog();
    UIListBox* pictures = static_cast<UIListBox*>(dialog->FindControl(picture, kControlAny));
    pictures->SetPartialRows(1);
    if (!append)
        pictures->RemoveAllRows();
    if (strcmp(listName, "")) {
        list = static_cast<UIDropDownList*>(dialog->FindControl(listName, kControlAny))->listPart;
        if (!append)
            list->RemoveAllRows();
    }
    if (!append)
        g_TrackGame->ui->ClearEntries();
    COPY_TEXT(selected, name, 260);
    strcpy(name, "");
    if (value)
        *value = 0;
    sprintf(first, "%s\\%s", g_TrackGame->mode.installDirectory, directory);
    sprintf(second, "%s\\%s", g_TrackGame->mode.cdDataDirectory, directory);
    ((CombinedDirectoryList*)directories)->SetDirectories(first, second);
    directories->SetPattern(pattern, 1);
    directories->Scan();
    if (!directories->GetCount())
        return 1;
    if (largePictures) {
        sprintf(path, "%s\\%s", "ui", "unart.tga");
        g_TrackGame->FindDataFile(path, fallback);
    } else {
        sprintf(path, "%s\\%s", "ui", "unarts.tga");
        g_TrackGame->FindDataFile(path, fallback);
    }
    int more = directories->CurrentName(entry);
    FileStream* stream = new(__FILE__, 180) FileStream(g_ResourceManager);
    if (more) {
        do {
            int i;
            int x;
            int y;
            int series;
            for (i = 0; i < 6; i++) {
                if (!_stricmp(entry, g_TrackGame->mode.bonusTrackNames[i])) {
                    if (!g_TrackGame->mode.bonusTrackUnlocked[i])
                        goto next;
                    break;
                }
            }
            g_TrackGame->mode.FindFileDirectory((int)directory, entry, kind, found);
            g_TrackGame->sceneObject->SetSceneDirectory(found);
            series = g_TrackGame->mode.GetSelectedSeries();
            if (_strnicmp(entry, "Quarry01.env", strlen(entry)) && _strnicmp(entry, "Nat04.env", strlen(entry)))
                series = -1;
            if (g_TrackGame->mode.raceSettings.eventType != kEventBaja &&
                g_TrackGame->mode.raceSettings.eventType != kEventEnduro) {
                g_TrackGame->sceneObject->ReadSceneName(text, entry, 0, "scn", &x, &y);
                int row;
                if (g_TrackGame->network && g_TrackGame->network->isHost)
                    row = g_TrackGame->ui->AddEntry(index, 0, series, entry, x, y);
                else
                    row = g_TrackGame->ui->AddEntry(index, 0, series, entry, 0, 0);
                if (g_TrackGame->mode.GetSelectedSeries() == 1 ||
                    g_TrackGame->mode.GetSelectedSeries() == 5) {
                    if (largePictures)
                        sprintf(file, "%s01.tga", entry);
                    else
                        sprintf(file, "%s01s.tga", entry);
                } else {
                    if (largePictures)
                        sprintf(file, "%s.tga", entry);
                    else
                        sprintf(file, "%ss.tga", entry);
                }
                sprintf(path, "%s\\%s", directory, file);
                if (g_TrackGame->sceneObject->OpenArchiveFile(stream, path, "rb", (int)file))
                    pictures->AddImageFileRow(file, row, 1, 0);
                else if (g_TrackGame->FindDataFile(path, found))
                    pictures->AddImageFileRow(found, row, 0, 0);
                else
                    pictures->AddImageFileRow(fallback, row, 0, 0);
                if (!_stricmp("no name", text))
                    g_TrackGame->LoadResourceString(0x143b, text, 128);
                list->AddRow(text, row, 0);
            } else {
                g_TrackGame->sceneObject->ReadSceneName(text, entry, 1, "scn", 0, 0);
                int count = g_TrackGame->sceneObject->waypointRaceCount;
                for (int scene = 1; scene <= count; scene++) {
                    g_TrackGame->sceneObject->ReadSceneName(text, entry, scene, "scn", &x, &y);
                    int row;
                    if (g_TrackGame->network && g_TrackGame->network->isHost)
                        row = g_TrackGame->ui->AddEntry(index, scene, series, entry, x, y);
                    else
                        row = g_TrackGame->ui->AddEntry(index, scene, series, entry, 0, 0);
                    if (largePictures)
                        sprintf(file, "%s%02d.tga", entry, scene);
                    else
                        sprintf(file, "%s%02ds.tga", entry, scene);
                    sprintf(path, "%s\\%s", directory, file);
                    if (g_TrackGame->sceneObject->OpenArchiveFile(stream, path, "rb", (int)file))
                        pictures->AddImageFileRow(file, row, 1, 0);
                    else if (g_TrackGame->FindDataFile(path, found))
                        pictures->AddImageFileRow(found, row, 0, 0);
                    else
                        pictures->AddImageFileRow(fallback, row, 0, 0);
                    if (!_stricmp("no name", text))
                        g_TrackGame->LoadResourceString(0x143b, text, 128);
                    list->AddRow(text, row, 0);
                }
            }
        next:
            index++;
        } while (directories->NextName(entry));
    }
    list->Sort(1);
    if (!append) {
        list->SelectRow(0);
        if (value)
            *value = 0;
    }
    if (strcmp(selected, "")) {
        g_TrackGame->sceneObject->SelectScene(selected, "scn", 0);
        if (g_TrackGame->sceneObject->sceneNamed) {
            g_TrackGame->sceneObject->ReadCurrentSceneName(text, g_TrackGame->sceneObject->sceneFile, b);
            list->SelectRowByText(text);
            int row = list->GetSelectedRow();
            if (value)
                *value = row;
        }
    }
    int row = list->GetRowData(-1);
    directories->Scan();
    directories->GetEntryStem(g_TrackGame->ui->entries[row].directoryIndex, name);
    delete stream;
    return 1;
}

// 0x004f2080: qsort order of the grid entries, by +0x04, largest first
// (0x004f2340, in the near-miss sample, sorts with it and 0x004f20a0).
int CompareGridEntries(const void* a, const void* b) {
    unsigned char x = ((const GridEntry*)a)->points;
    unsigned char y = ((const GridEntry*)b)->points;
    if (x > y)
        return -1;
    return x != y;
}

// 0x004f20a0: qsort order of the grid draws, by the key, largest first.
int CompareGridDraws(const void* a, const void* b) {
    const GridDrawKey* x = (const GridDrawKey*)a;
    const GridDrawKey* y = (const GridDrawKey*)b;
    if (x->key > y->key)
        return -1;
    if (x->key == y->key)
        return 0;
    return 1;
}

// 0x004f20d0
void MultiPlayerDlg::FillRacerSlots() {
    int player = g_TrackGame->network->localPlayer;
    g_TrackGame->playerCount = g_TrackGame->mode.raceSettings.networkPlayerCount;
    g_TrackGame->networkAiRacerCount = g_TrackGame->mode.raceSettings.multiplayerAiRacerCount;
    g_TrackGame->mode.racerCount = g_TrackGame->networkAiRacerCount + g_TrackGame->playerCount;
    for (int i = 0; i < g_TrackGame->playerCount - 1; i++) {
        g_TrackGame->mode.racers[i + 1].networkPlayerId = g_LobbyRemotePlayers[i].id;
        g_TrackGame->mode.racers[i + 1].racerIndex = 0;
        int length = strlen(g_LobbyRemotePlayers[i].name);
        int count = length > 0xf ? 0xf : length;
        strncpy(g_TrackGame->mode.racers[i + 1].playerName, g_LobbyRemotePlayers[i].name, count);
        g_TrackGame->mode.racers[i + 1].playerName[count] = 0;
    }
    g_TrackGame->mode.racers[0].networkPlayerId = player;
    {
        int length = strlen(g_TrackGame->mode.profileName);
        int count = length > 0xf ? 0xf : length;
        strncpy(g_TrackGame->mode.racers[0].playerName, g_TrackGame->mode.profileName, count);
        g_TrackGame->mode.racers[0].playerName[count] = 0;
    }
    g_TrackGame->mode.racers[0].racerIndex = 0;
    g_TrackGame->mode.racers[0].SetBikeAndRiderNames(
        g_TrackGame->mode.racerChoice.bikeModel, g_TrackGame->mode.racerChoice.bikeName,
        g_TrackGame->mode.racerChoice.riderName);
    g_TrackGame->mode.racers[0].bikeIndex =
        g_TrackGame->mode.racerChoice.bikeIndex;
    if (g_TrackGame->mode.lobbyRank > 0 && g_TrackGame->mode.lobbyRank < 0x65)
        g_TrackGame->mode.plateNumber = g_TrackGame->mode.lobbyRank;
    g_TrackGame->mode.racers[0].plateNumber = g_TrackGame->mode.plateNumber;
    int racer = g_LobbyRemotePlayerCount + 1;
    for (int j = 0; j < 8; j++) {
        for (int k = 0; k < lobbySlots.slots[j].grantedRacers; k++) {
            g_TrackGame->mode.racers[racer].networkPlayerId = lobbySlots.slots[j].playerId;
            g_TrackGame->mode.racers[racer].racerIndex = racer;
            racer++;
        }
        if (lobbySlots.slots[j].playerId == player)
            g_TrackGame->mode.raceSettings.aiRacerCount = lobbySlots.slots[j].grantedRacers;
    }
    g_TrackGame->network->SetSessionJoinable(0);
    if (g_TrackGame->ui->gui) {
        if (g_TrackGame->mode.saveReplay) {
            if (g_TrackGame->mode.raceSettings.eventType != kEventTag) {
                g_TrackGame->useReplayTape = 1;
                g_TrackGame->playingReplay = 0;
            } else {
                g_TrackGame->mode.saveReplay = 0;
            }
        }
        LeaveMenusForRace();
        MarkPendingRelease();
    }
}

// A random value in [0, 1) (as in KrustyUI.cpp).
static inline float RandomUnit() {
    return (float)(rand() * (1.0f / 32768));
}

// 0x004f2340: sends the lobby start message; with `start` it first draws
// the AI racers and the starting grid. Retail never frees `bikes` and
// `riders` (only `names`), kept as is. The random grid key is drawn before
// the id is read: retail loads the id after the rand() call.
// Not exact (register allocation: retail keeps the racer total in memory;
// docs/SELECTGAMEPICPROCS.md).
void MultiPlayerDlg::SendStartMessage(short start) {
    int i;
    g_TrackGame->mode.raceSettings.networkPlayerCount = g_LobbyRemotePlayerCount + 1;
    g_TrackGame->playerCount = g_TrackGame->mode.raceSettings.networkPlayerCount;
    g_TrackGame->networkAiRacerCount = g_TrackGame->mode.raceSettings.multiplayerAiRacerCount;
    g_TrackGame->mode.racerCount = g_TrackGame->networkAiRacerCount + g_TrackGame->playerCount;
    int total = g_TrackGame->mode.racerCount;
    g_TrackGame->mode.maxOpponents =
        lobbySlots.GrantRacers(g_LobbyRemotePlayerCount + 1, g_TrackGame->mode.raceSettings.multiplayerAiRacerCount);
    if (g_TrackGame->mode.maxOpponents < g_TrackGame->mode.raceSettings.multiplayerAiRacerCount)
        g_TrackGame->mode.raceSettings.multiplayerAiRacerCount = g_TrackGame->mode.maxOpponents;
    if (start) {
        int* bikes = (int*)DebugCalloc(total, 4, __FILE__, 0x1f4);
        int* riders = (int*)DebugCalloc(total, 4, __FILE__, 0x1f5);
        const char** names = (const char**)DebugMalloc(total * 4, __FILE__, 0x1f6);
        g_TrackGame->ui->PickRandomRacers(bikes, total, riders);
        g_TrackGame->ui->MakeRandomNames(names, total);
        for (i = 0; i < g_TrackGame->playerCount - 1; i++) {
            g_TrackGame->mode.racers[i + 1].networkPlayerId = g_LobbyRemotePlayers[i].id;
            g_TrackGame->mode.racers[i + 1].racerIndex = 0;
        }
        g_TrackGame->mode.racers[0].networkPlayerId = g_TrackGame->network->localPlayer;
        g_TrackGame->mode.racers[0].racerIndex = 0;
        int racer = g_LobbyRemotePlayerCount + 1;
        for (int j = 0; j < 8; j++) {
            for (int k = 0; k < lobbySlots.slots[j].grantedRacers; k++) {
                g_TrackGame->mode.racers[racer].networkPlayerId = lobbySlots.slots[j].playerId;
                g_TrackGame->mode.racers[racer].racerIndex = racer;
                COPY_TEXT(g_TrackGame->mode.racers[racer].playerName, names[racer], 0x10);
                g_TrackGame->mode.racers[racer].plateNumber = 100 - (int)(RandomUnit() * -899.0f);
                COPY_TEXT(g_TrackGame->mode.racers[racer].bikeModelName,
                          g_TrackGame->ui->manufacturers
                              [g_TrackGame->ui->bikes[bikes[racer]].manufacturer]
                                  .modelFile,
                          0x40);
                COPY_TEXT(g_TrackGame->mode.racers[racer].bikeName,
                          g_TrackGame->ui->bikes[bikes[racer]].texture, 0x40);
                COPY_TEXT(g_TrackGame->mode.racers[racer].riderName,
                          g_TrackGame->ui->riders[riders[racer]].modelFile, 0x40);
                g_TrackGame->mode.racers[racer].engineSize =
                    g_TrackGame->ui->bikes[bikes[racer]].engineSize;
                g_TrackGame->mode.racers[racer].fourStroke =
                    g_TrackGame->ui->bikes[bikes[racer]].fourStroke;
                racer++;
            }
        }
        g_TrackGame->mode.ResetSettingsEntries();
        if (g_TrackGame->mode.raceSettings.raceMode == kRaceModeTournament && g_TrackGame->eventManager->racesRun > 0) {
            // By the championship points.
            for (i = 0; i < racer; i++) {
                GridEntry entry;
                entry.playerId = g_TrackGame->mode.racers[i].networkPlayerId;
                entry.points = g_TrackGame->eventManager->results[i].points;
                entry.racerIndex = g_TrackGame->mode.racers[i].racerIndex;
                g_TrackGame->mode.raceSettings.gridOrder[i] = entry;
            }
            qsort(g_TrackGame->mode.raceSettings.gridOrder, racer, sizeof(GridEntry),
                  CompareGridEntries);
        } else {
            // At random.
            GridDrawKey draws[8];
            for (i = 0; i < racer; i++) {
                GridDrawKey draw;
                draw.key = RandomUnit() * 10.0f;
                draw.playerId = g_TrackGame->mode.racers[i].networkPlayerId;
                draw.racerIndex = g_TrackGame->mode.racers[i].racerIndex;
                draws[i] = draw;
            }
            qsort(draws, racer, sizeof(GridDrawKey), CompareGridDraws);
            for (i = 0; i < racer; i++) {
                GridEntry entry;
                entry.playerId = draws[i].playerId;
                entry.racerIndex = draws[i].racerIndex;
                g_TrackGame->mode.raceSettings.gridOrder[i] = entry;
            }
        }
        if (names)
            DebugFree(names, __FILE__, 0x23e);
    }
    LobbyStartMessage message;
    message.start = start;
    message.raceSettings = g_TrackGame->mode.raceSettings;
    message.difficulty = g_TrackGame->mode.difficulty;
    memcpy(message.raceSettings.lobbySlots, lobbySlots.slots, sizeof(lobbySlots.slots));
    if (start) {
        char name[0x80];
        message.plateNumbers[0] = g_TrackGame->mode.plateNumber;
        g_TrackGame->network->GetPlayerName(g_TrackGame->network->localPlayer, name);
        strcpy(message.playerNames[0], name);
        int humans = g_LobbyRemotePlayerCount + 1;
        for (i = 1; i < humans; i++) {
            message.plateNumbers[i] = g_TrackGame->mode.racers[i].plateNumber;
            strcpy(message.playerNames[i], g_TrackGame->mode.racers[i].playerName);
        }
        for (i = humans; i < total; i++) {
            message.plateNumbers[i] = g_TrackGame->mode.racers[i].plateNumber;
            strcpy(message.playerNames[i], g_TrackGame->mode.racers[i].playerName);
            strcpy(message.bikeModelNames[i], g_TrackGame->mode.racers[i].bikeModelName);
            strcpy(message.bikeNames[i], g_TrackGame->mode.racers[i].bikeName);
            strcpy(message.riderNames[i], g_TrackGame->mode.racers[i].riderName);
            message.engineSizes[i] = g_TrackGame->mode.racers[i].engineSize;
            message.fourStrokes[i] = g_TrackGame->mode.racers[i].fourStroke;
        }
    }
    g_TrackGame->network->Send(kNetLobbyStart, &message, sizeof(message), g_TrackGame->network->localPlayer, 0);
    if (start)
        FillRacerSlots();
}

// 0x00573c0c
static int s_UnknownStatic573c0c = 2;

// 0x004f2b90
void MultiPlayerDlg::SendSettings() {
    LobbySlotTable* slots = &lobbySlots;
    g_TrackGame->mode.maxOpponents = slots->GrantRacers(g_LobbyRemotePlayerCount + 1, g_TrackGame->mode.raceSettings.multiplayerAiRacerCount);
    if (g_TrackGame->mode.maxOpponents < g_TrackGame->mode.raceSettings.multiplayerAiRacerCount)
        g_TrackGame->mode.raceSettings.multiplayerAiRacerCount = g_TrackGame->mode.maxOpponents;
    if (eventPage) {
        UIListBox* list = static_cast<UIListBox*>(eventPage->FindControl("OpponentsListBox", kControlAny));
        if (list && list->rowCount - 1 != g_TrackGame->mode.maxOpponents) {
            int selection = list->GetSelectedRow();
            list->RemoveAllRows();
            for (int i = 0; i <= g_TrackGame->mode.maxOpponents; i++) {
                char text[0x80];
                sprintf(text, "%d", i);
                list->AddRow(text, i, 0);
            }
            if (g_TrackGame->mode.maxOpponents < selection)
                list->SelectRow(g_TrackGame->mode.maxOpponents);
            else
                list->SelectRow(selection);
        }
    }
    if (++s_UnknownStatic573c0c >= 2) {
        g_TrackGame->mode.raceSettings.networkPlayerCount = g_LobbyRemotePlayerCount + 1;
        g_TrackGame->playerCount = g_TrackGame->mode.raceSettings.networkPlayerCount;
        g_TrackGame->networkAiRacerCount = g_TrackGame->mode.raceSettings.multiplayerAiRacerCount;
        g_TrackGame->mode.racerCount = g_TrackGame->networkAiRacerCount + g_TrackGame->playerCount;
        if (eventPage)
            eventPage->UpdateBoundValues(1);
        if (optionsPage)
            optionsPage->UpdateBoundValues(1);
        TrackGame* game = g_TrackGame;
        LobbySettingsMessage message;
        message.minutes = (int)game->mode.raceSettings.timeLimitMinutes;
        message.eventType = game->mode.raceSettings.eventType;
        message.raceMode = game->mode.raceSettings.raceMode;
        message.series = game->mode.raceSettings.series;
        message.laps = game->mode.raceSettings.lapCount;
        message.opponents = game->mode.raceSettings.multiplayerAiRacerCount;
        message.players = game->mode.raceSettings.networkPlayerCount;
        message.races = game->mode.raceSettings.races;
        message.tagBall = game->mode.raceSettings.tagBall;
        message.stuntMode = game->mode.raceSettings.stuntMode;
        message.treeCollision = game->mode.raceSettings.treeCollision;
        message.riderCollision = game->mode.raceSettings.riderCollision;
        message.fastFinishes = game->mode.raceSettings.shortTimeLimit;
        message.bikeClass = game->mode.raceSettings.maxBikeClass;
        message.trackFileTime = game->mode.raceSettings.trackFileTime;
        message.trackFileSize = game->mode.raceSettings.trackFileSize;
        message.difficulty = game->mode.difficulty;
        message.trackNumber = game->mode.raceSettings.trackNumber;
        memcpy(message.slots, slots->slots, sizeof(message.slots));
        message.trackName[0] = 0;
        strncat(message.trackName, game->mode.raceSettings.trackName, 0x3f);
        g_TrackGame->network->Send(kNetLobbySettings, &message, sizeof(message),
                                                                   g_TrackGame->network->localPlayer, 0);
        s_UnknownStatic573c0c = 0;
    }
}

// 0x004f2ec0
int MultiPlayerDlg::CreateLobbyPlayer() {
    UIControl* button = FindControl("ButRdyUser", kControlButton);
    button->SetFontColor(0x808080);
    return g_TrackGame->network->CreateLocalPlayer(g_TrackGame->mode.profileName) != 0;
}

// 0x004f2f00
LobbySlotTable::LobbySlotTable() {
    for (int i = 0; i < 8; i++) {
        slots[i].playerId = 0;
        slots[i].requestedRacers = 0;
        slots[i].grantedRacers = 0;
    }
}

// 0x004f2f20
void LobbySlotTable::SetSlot(int id, int value) {
    int i;
    for (i = 0; i < 8; i++) {
        if (slots[i].playerId == id) {
            if (value != -1)
                slots[i].requestedRacers = value;
            return;
        }
    }
    for (i = 0; i < 8; i++) {
        if (slots[i].playerId == 0) {
            slots[i].playerId = id;
            if (value != -1)
                slots[i].requestedRacers = value;
            return;
        }
    }
}

// 0x004f2f80
void LobbySlotTable::FreeSlot(int id) {
    for (int i = 0; i < 8; i++) {
        if (slots[i].playerId == id) {
            slots[i].playerId = 0;
            slots[i].requestedRacers = 0;
            slots[i].grantedRacers = 0;
            return;
        }
    }
}

// 0x004f2fc0: qsort order, by the request, smallest first.
static int CompareRequestedRacers(const void* a, const void* b) {
    int x = ((const LobbySlot*)a)->requestedRacers;
    int y = ((const LobbySlot*)b)->requestedRacers;
    if (x < y)
        return -1;
    return x != y;
}

// 0x004f2fe0: grants the first `count` slots up to `limit` racers in
// turn; returns the requested total, at most 8 - `count`.
int LobbySlotTable::GrantRacers(int count, int limit) {
    if (count >= 8)
        return 0;
    qsort(slots, count, sizeof(LobbySlot), CompareRequestedRacers);
    int total = 0;
    for (int i = 0; i < 8; i++) {
        slots[i].grantedRacers = 0;
        total += slots[i].requestedRacers;
    }
    if (total + count >= 8)
        total = 8 - count;
    if (limit) {
        int granted = 0;
        int more;
        do {
            more = 0;
            for (int j = 0; j < count; j++) {
                if (slots[j].requestedRacers > slots[j].grantedRacers) {
                    slots[j].grantedRacers++;
                    granted++;
                    more = 1;
                    if (granted >= limit)
                        return total;
                }
            }
        } while (more);
    }
    return total;
}

// 0x004f3080
void FillTrackList(int largePictures, const char* picture, const char* listName, int* value, UIDialog* dialog, int append) {
    char name[0x80];
    if (!dialog)
        dialog = g_TrackGame->ui->gui->FindInputDialog();
    name[0] = 0;
    switch (g_TrackGame->mode.raceSettings.eventType) {
    case kEventSupercross:
        FillFileList(g_TrackGame->mode.trackDirectoryList, "Teraform\\SX", "*.env", "env", largePictures, picture,
                     listName, name, value, dialog, 0, 0);
        break;
    case kEventBaja:
        FillFileList(g_TrackGame->mode.trackDirectoryList, "Teraform\\Baja", "*.env", "env", largePictures, picture,
                     listName, name, value, dialog, g_TrackGame->mode.trackIndices[1], 0);
        break;
    case kEventEnduro:
        FillFileList(g_TrackGame->mode.trackDirectoryList, "Teraform\\Enduro", "*.env", "env", largePictures, picture,
                     listName, name, value, dialog, g_TrackGame->mode.trackIndices[5], 0);
        break;
    case kEventStunt:
    case kEventTag:
        FillFileList(g_TrackGame->mode.trackDirectoryList, (const char*)g_TrackGame->mode.currentSeriesDirectory,
                     "*.env", "env", largePictures, picture, listName, name, value, dialog, 0, append);
        break;
    case kEventNationals:
        FillFileList(g_TrackGame->mode.trackDirectoryList, "Teraform\\National", "*.env", "env", largePictures, picture,
                     listName, name, value, dialog, 0, 0);
        break;
    }
}

// 0x004f3260: enables the controls for the ready state.
void MultiPlayerDlg::EnableReadyControls() {
    if (g_TrackGame->network->isHost) {
        if (eventPage)
            eventPage->EnableChangeableControls();
        if (!strcmp(g_TrackGame->mode.raceSettings.trackName, ""))
            EnableGroup(0x514, 1);
        EnableGroup(0x3e8, 1);
    } else {
        if (BikeClassOf(((TrackGameGarageOptions*)g_TrackGame->mode.garageOptions)->engineSize) >
                g_TrackGame->mode.raceSettings.maxBikeClass &&
            g_LobbyLocalReady)
            ReportReadyCleared(1);
        EnableGroup(0x514, 0);
        EnableGroup(0x3e8, 0);
    }
    if (g_LobbyLocalReady) {
        FindControl("Options", kControlButton)->SetEnabled(0);
        FindControl("Joystick", kControlButton)->SetEnabled(0);
        FindControl("Help", kControlButton)->SetEnabled(0);
        if (bikeRiderPage) {
            bikeRiderPage->FindControl("ButWrench", kControlAny)->SetEnabled(0);
            bikeRiderPage->FindControl("DDLBikes", kControlAny)->SetEnabled(0);
            bikeRiderPage->FindControl("BikeLeft", kControlAny)->Show(0, 1);
            bikeRiderPage->FindControl("BikeRight", kControlAny)->Show(0, 1);
            bikeRiderPage->FindControl("DDLEngineSize", kControlAny)->SetEnabled(0);
            static_cast<UIDropDownList*>(bikeRiderPage->FindControl("DDLEngineSize", kControlAny))->GetButtonPart()->Show(0, 1);
            if (g_TrackGame->network->isHost) {
                bikeRiderPage->FindControl("LargestOpponentDropDown", kControlAny)->SetEnabled(0);
                static_cast<UIDropDownList*>(bikeRiderPage->FindControl("LargestOpponentDropDown", kControlAny))->GetButtonPart()
                    ->Show(0, 1);
            }
        }
    } else {
        FindControl("Options", kControlButton)->SetEnabled(1);
        FindControl("Joystick", kControlButton)->SetEnabled(1);
        FindControl("Help", kControlButton)->SetEnabled(1);
        if (bikeRiderPage) {
            bikeRiderPage->FindControl("ButWrench", kControlAny)->SetEnabled(1);
            bikeRiderPage->FindControl("DDLBikes", kControlAny)->SetEnabled(1);
            bikeRiderPage->FindControl("BikeLeft", kControlAny)->Show(1, 1);
            bikeRiderPage->FindControl("BikeRight", kControlAny)->Show(1, 1);
            bikeRiderPage->FindControl("DDLEngineSize", kControlAny)->SetEnabled(1);
            static_cast<UIDropDownList*>(bikeRiderPage->FindControl("DDLEngineSize", kControlAny))->GetButtonPart()->Show(1, 1);
            if (g_TrackGame->network->isHost) {
                bikeRiderPage->FindControl("LargestOpponentDropDown", kControlAny)->SetEnabled(1);
                static_cast<UIDropDownList*>(bikeRiderPage->FindControl("LargestOpponentDropDown", kControlAny))->GetButtonPart()
                    ->Show(1, 1);
            }
        }
    }
}

// 0x004f3620
void MultiPlayerDlg::ResetReadyButtons() {
    char text[0x80];
    char name[0x80];
    if (g_TrackGame->network->isHost) {
        ShowGroup(0x514, 1);
        FindControl("Start", kControlAny)->SetEnabled(1);
    } else {
        ShowGroup(0x514, 0);
    }
    EnableReadyControls();
    g_TrackGame->LoadResourceString(0x610, text, 0x80);
    UIControl* button = FindControl("ButRdyUser", kControlButton);
    button->SetText(text);
    if (g_TrackGame->network->isHost)
        g_TrackGame->LoadResourceString(0x925, text, 0x80);
    for (int i = 0; i < 7; i++) {
        sprintf(name, "ButRdyPlayer%d", i + 2);
        button = FindControl(name, kControlButton);
        button->SetText(text);
    }
}

// 0x004f3720: adds a chat line to "ListChat"; -1 is a system message.
// Retail falls into the colour pass for system messages too (the name buffer
// is then unset, but only used if a lobby record has id -1). The name lookup
// is its own early-return test before the player/system split; with the
// lookup inside the player branch VC6 lays the system branch out before the
// colour pass and keeps the merged sprintf tail there (docs/VC6_MATCHING.md).
void MultiPlayerDlg::AddChatLine(int player, const char* text) {
    char line[0x60];
    char name[0x80];
    char system[0x80];
    UIListBox* list = static_cast<UIListBox*>(FindControl("ListChat", kControlListBox));
    if (!list)
        return;
    if (player != -1 && !g_TrackGame->network->GetPlayerName(player, name))
        return;
    if (player == -1) {
        g_TrackGame->LoadResourceString(0x14ba, system, 0x80);
        if (!g_TrackGame->imeLibrary)
            sprintf(line, "~5%s: %s", system, text);
        else
            sprintf(line, "%s: %s", system, text);
    } else {
        sprintf(line, "%s: %s", name, text);
    }
    if (!g_TrackGame->imeLibrary) {
        if (g_TrackGame->network->localPlayer == player) {
            sprintf(line, "~1%s: ~0%s", name, text);
        } else {
            for (int i = 0; i < 7; i++) {
                if (g_LobbyRemotePlayers[i].id == player)
                    sprintf(line, "~%1d%s: ~0%s", i + 2, name, text);
            }
        }
    }
    int rows = list->rowCount;
    if ((short)rows >= 100)
        list->RemoveRow(0);
    list->AddRow(line, 0, 0);
    list->ScrollToRow((short)rows, 1);
}

// 0x004f38a0
void MultiPlayerDlg::SendChatLine() {
    ChatMessage message;
    UIEditBox* edit = static_cast<UIEditBox*>(FindControl("EditChat", kControlEditBox));
    int length = strlen("");
    int count = length > 0x49 ? 0x49 : length;
    strncpy(message.text, "", count);
    message.text[count] = 0;
    edit->GetEditText(message.text, 0x4a);
    if (strcmp(message.text, "")) {
        NetworkInterface* network = g_TrackGame->network;
        int player = network->localPlayer;
        network->Send(kNetChat, &message, 0x4e, player, 0);
        edit->SetEditText("");
        AddChatLine(player, message.text);
    }
    guiUser->RequestFocus(edit, 0, 0);
}

// 0x004f3980
void MultiPlayerDlg::SendSystemChatLine(const char* text) {
    ChatMessage message;
    int length = strlen(text);
    int count = length > 0x49 ? 0x49 : length;
    strncpy(message.text, text, count);
    message.text[count] = 0;
    g_TrackGame->network->Send(
        kNetSystemChat, &message, 0x4e, g_TrackGame->network->localPlayer, 0);
    AddChatLine(-1, message.text);
    guiUser->RequestFocus(FindControl("EditChat", kControlEditBox), 0, 0);
}

// 0x004f3a10
void MultiPlayerDlg::RemoveLobbyPlayer(int index) {
    int player = g_LobbyRemotePlayers[index].id;
    if (player && player != g_TrackGame->network->localPlayer) {
        RemovePlayerMessage message;
        NetworkInterface* network = g_TrackGame->network;
        message.playerId = player;
        network->Send(kNetRemovePlayer, &message, sizeof(message), network->localPlayer, player);
        lobbySlots.FreeSlot(message.playerId);
    }
}

// 0x004f3a70: the lobby's network messages. The player-state loop walks
// eight records (end pointer 0x00689dd0), one past g_LobbyRemotePlayers;
// the arrival delay is one parenthesised expression (without the outer
// parentheses VC6 loads TrackGame before the fild).
int MultiPlayerDlg::OnNetworkMessage(int type, void* data, int from, int to, int flags) {
    int i;
    if (from && type == kNetPlayerState) {
        PlayerStateMessage* state = (PlayerStateMessage*)data;
        for (i = 0; i < 8; i++) {
            if (g_LobbyRemotePlayers[i].id != from)
                continue;
            char name[0x80];
            sprintf(name, "ButRdyPlayer%d", i + 2);
            UIControl* button = FindControl(name, kControlButton);
            if (button) {
                if (state->ready) {
                    button->SetFontColor(0xffffff);
                    g_LobbyRemoteReady[i] = 1;
                    lobbySlots.SetSlot(from, state->requestedRacers);
                    if (!g_LobbyRemoteReadyAnnounced[i]) {
                        char text[0x80];
                        char line[0x80];
                        g_TrackGame->LoadResourceString(0x14d5, text, 0x80);
                        sprintf(line, text, g_LobbyRemotePlayers[i].name, state->engineSize);
                        AddChatLine(-1, line);
                        g_LobbyRemoteReadyAnnounced[i] = 1;
                    }
                } else {
                    button->SetFontColor(0x808080);
                    g_LobbyRemoteReady[i] = 0;
                    g_LobbyRemoteReadyAnnounced[i] = 0;
                    lobbySlots.FreeSlot(from);
                }
            }
            g_TrackGame->mode.racers[i + 1].networkPlayerId = g_LobbyRemotePlayers[i].id;
            g_TrackGame->mode.racers[i + 1].racerIndex = 0;
            COPY_TEXT(g_TrackGame->mode.racers[i + 1].playerName, g_LobbyRemotePlayers[i].name, 0x10);
            g_TrackGame->mode.racers[i + 1].SetBikeAndRiderNames(state->bikeModelName, state->bikeName,
                                                                                 state->riderName);
            g_TrackGame->mode.racers[i + 1].engineSize = state->engineSize;
            g_TrackGame->mode.racers[i + 1].fourStroke = state->fourStroke;
            g_TrackGame->mode.racers[i + 1].hasMprSkin = state->hasMprSkin;
            g_TrackGame->mode.racers[i + 1].plateNumber = state->plateNumber;
            g_TrackGame->mode.racers[i + 1].bikeIndex = state->bikeIndex;
            float delay = ((float)(unsigned int)flags - (float)(unsigned int)state->sendTime);
            if (delay < g_TrackGame->mode.racers[i + 1].lowestMessageDelay)
                g_TrackGame->mode.racers[i + 1].lowestMessageDelay = delay;
            lobbySlots.SetSlot(from, state->requestedRacers);
            if (g_TrackGame->network->isHost && eventPage) {
                UIListBox* list = static_cast<UIListBox*>(eventPage->FindControl("OpponentsListBox", kControlAny));
                if (list && list->rowCount - 1 != g_TrackGame->mode.maxOpponents) {
                    int selection = list->GetSelectedRow();
                    list->RemoveAllRows();
                    for (int j = 0; j <= g_TrackGame->mode.maxOpponents; j++) {
                        char number[0x80];
                        sprintf(number, "%d", j);
                        list->AddRow(number, j, 0);
                    }
                    if (g_TrackGame->mode.maxOpponents < selection)
                        list->SelectRow(g_TrackGame->mode.maxOpponents);
                    else
                        list->SelectRow(selection);
                }
            }
        }
    } else if (from && type == kNetLobbyStart) {
        LobbyStartMessage* start = (LobbyStartMessage*)data;
        g_TrackGame->mode.raceSettings = start->raceSettings;
        g_TrackGame->mode.difficulty = start->difficulty;
        int total = g_TrackGame->mode.raceSettings.networkPlayerCount + g_TrackGame->mode.raceSettings.multiplayerAiRacerCount;
        if (start->start) {
            for (i = g_TrackGame->mode.raceSettings.networkPlayerCount; i < total; i++) {
                g_TrackGame->mode.racers[i].plateNumber = start->plateNumbers[i];
                COPY_TEXT(g_TrackGame->mode.racers[i].playerName, start->playerNames[i], 0x10);
                g_TrackGame->mode.racers[i].racerIndex = i;
                COPY_TEXT(g_TrackGame->mode.racers[i].bikeModelName, start->bikeModelNames[i], 0x40);
                COPY_TEXT(g_TrackGame->mode.racers[i].bikeName, start->bikeNames[i], 0x40);
                COPY_TEXT(g_TrackGame->mode.racers[i].riderName, start->riderNames[i], 0x40);
                g_TrackGame->mode.racers[i].engineSize = start->engineSizes[i];
                g_TrackGame->mode.racers[i].fourStroke = start->fourStrokes[i];
            }
            memcpy(lobbySlots.slots, start->raceSettings.lobbySlots, sizeof(lobbySlots.slots));
            FillRacerSlots();
        } else {
            FollowTrackChange();
        }
    } else if (from && type == kNetLobbySettings) {
        LobbySettingsMessage* settings = (LobbySettingsMessage*)data;
        g_TrackGame->mode.raceSettings.timeLimitMinutes = settings->minutes;
        g_TrackGame->mode.raceSettings.eventType = settings->eventType;
        g_TrackGame->mode.raceSettings.raceMode = settings->raceMode;
        g_TrackGame->mode.raceSettings.series = settings->series;
        g_TrackGame->mode.raceSettings.lapCount = settings->laps;
        g_TrackGame->mode.raceSettings.multiplayerAiRacerCount = settings->opponents;
        g_TrackGame->mode.raceSettings.networkPlayerCount = settings->players;
        g_TrackGame->mode.raceSettings.races = settings->races;
        g_TrackGame->mode.raceSettings.tagBall = settings->tagBall;
        g_TrackGame->mode.raceSettings.stuntMode = settings->stuntMode;
        g_TrackGame->mode.raceSettings.treeCollision = settings->treeCollision;
        g_TrackGame->mode.raceSettings.riderCollision = settings->riderCollision;
        g_TrackGame->mode.raceSettings.shortTimeLimit = settings->fastFinishes;
        g_TrackGame->mode.raceSettings.maxBikeClass = settings->bikeClass;
        g_TrackGame->mode.raceSettings.trackNumber = settings->trackNumber;
        g_TrackGame->mode.raceSettings.trackFileTime = settings->trackFileTime;
        g_TrackGame->mode.raceSettings.trackFileSize = settings->trackFileSize;
        g_TrackGame->mode.difficulty = settings->difficulty;
        g_TrackGame->mode.SelectSeries(g_TrackGame->mode.raceSettings.series);
        g_TrackGame->mode.raceSettings.trackName[0] = 0;
        strncat(g_TrackGame->mode.raceSettings.trackName, settings->trackName, 0x3f);
        memcpy(lobbySlots.slots, settings->slots, sizeof(lobbySlots.slots));
        FollowTrackChange();
    } else if (from && type == kNetChat) {
        AddChatLine(from, (const char*)data + 4);
        return 1;
    } else if (from && type == kNetSystemChat) {
        AddChatLine(-1, (const char*)data + 4);
        return 1;
    } else if (type == DPSYS_DESTROYPLAYERORGROUP) {
        lobbySlots.FreeSlot(((DPMsgDestroyPlayerOrGroup*)data)->playerId);
        if (eventPage) {
            UIListBox* list = static_cast<UIListBox*>(eventPage->FindControl("OpponentsListBox", kControlAny));
            if (g_TrackGame->network->isHost && list &&
                list->rowCount - 1 != g_TrackGame->mode.maxOpponents) {
                int selection = list->GetSelectedRow();
                list->RemoveAllRows();
                for (int j = 0; j <= g_TrackGame->mode.maxOpponents; j++) {
                    char number[0x80];
                    sprintf(number, "%d", j);
                    list->AddRow(number, j, 0);
                }
                if (g_TrackGame->mode.maxOpponents < selection)
                    list->SelectRow(g_TrackGame->mode.maxOpponents);
                else
                    list->SelectRow(selection);
            }
        }
    } else if (from && type == kNetRemovePlayer) {
        RemovePlayerMessage* kick = (RemovePlayerMessage*)data;
        int player = g_TrackGame->network->localPlayer;
        if (kick->playerId == player) {
            if (g_TrackGame->network->lobbyConnected) {
                EndDialog(0);
                g_TrackGame->ui->OpenExitDialog();
                return 1;
            }
            EndDialog(0);
            g_TrackGame->ui->gui->ShowDialog(new(__FILE__, 0x537) MainDlg, 0x64, 2, 0, 0, 0x63,
                                                                         0, 1);
            return 1;
        }
        lobbySlots.FreeSlot(kick->playerId);
        if (eventPage) {
            UIListBox* list = static_cast<UIListBox*>(eventPage->FindControl("OpponentsListBox", kControlAny));
            if (g_TrackGame->network->isHost && list &&
                list->rowCount - 1 != g_TrackGame->mode.maxOpponents) {
                int selection = list->GetSelectedRow();
                list->RemoveAllRows();
                for (int j = 0; j <= g_TrackGame->mode.maxOpponents; j++) {
                    char number[0x80];
                    sprintf(number, "%d", j);
                    list->AddRow(number, j, 0);
                }
                if (g_TrackGame->mode.maxOpponents < selection)
                    list->SelectRow(g_TrackGame->mode.maxOpponents);
                else
                    list->SelectRow(selection);
            }
        }
    }
    return GameObject::OnNetworkMessage(type, data, from, to, flags);
}

// 0x00689e04: only written (0x004f4520).
int g_UnknownGlobal689e04;

// 0x004f4520: the lobby's dialog procedure.
void MultiPlayerDlg::HandleEvent(DialogEvent* event) {
    char name[0x10];
    char text[0x80];
    PlayerStateMessage state;
    char prompt[1024];
    int i;
    switch (event->kind) {
    case kDialogInit: {
        eventPage = 0;
        bikeRiderPage = 0;
        raceInfoPage = 0;
        optionsPage = 0;
        sceneName[0] = 0;
        UIMultiState* tab = static_cast<UIMultiState*>(FindControl("EventTab", kControlRadioButton));
        tab->SetStateTextFromResource(0, g_TrackGame->resourceInstance, 0x13e3);
        tab->SetStateTextFromResource(1, g_TrackGame->resourceInstance, 0x13e3);
        tab->SetTextAlign(0x22);
        tab = static_cast<UIMultiState*>(FindControl("BikeRiderTab", kControlRadioButton));
        tab->SetStateTextFromResource(0, g_TrackGame->resourceInstance, 0x13e4);
        tab->SetStateTextFromResource(1, g_TrackGame->resourceInstance, 0x13e4);
        tab->SetTextAlign(0x22);
        tab = static_cast<UIMultiState*>(FindControl("RaceInfoTab", kControlRadioButton));
        tab->SetStateTextFromResource(0, g_TrackGame->resourceInstance, 0x13e5);
        tab->SetStateTextFromResource(1, g_TrackGame->resourceInstance, 0x13e5);
        tab->SetTextAlign(0x22);
        tab = static_cast<UIMultiState*>(FindControl("OptionsTab", kControlRadioButton));
        tab->SetStateTextFromResource(0, g_TrackGame->resourceInstance, 0x1468);
        tab->SetStateTextFromResource(1, g_TrackGame->resourceInstance, 0x1468);
        tab->SetTextAlign(0x22);
        memcpy(&g_TrackGame->mode.raceSettings, &g_TrackGame->mode.multiplayerSettings,
               sizeof(g_TrackGame->mode.raceSettings));
        memcpy(g_TrackGame->mode.garageOptions, g_TrackGame->mode.multiplayerGarageOptions,
               sizeof(g_TrackGame->mode.garageOptions));
        memcpy(&g_TrackGame->mode.racerChoice, g_TrackGame->mode.multiplayerRacerChoice,
               sizeof(g_TrackGame->mode.racerChoice));
        strcpy(builtForTrack, "");
        builtForVariant = 0;
        g_TrackGame->fullNetPacketIntervalSeconds =
            g_TrackGame->GetRegistryInt("IntervalBetweenFullPacketsMS", -1000) * 0.001f;
        if (g_TrackGame->fullNetPacketIntervalSeconds < 0.0f)
            g_TrackGame->fullNetPacketIntervalSeconds = 2.0f;
        else if (g_TrackGame->fullNetPacketIntervalSeconds < 2.0)
            g_TrackGame->fullNetPacketIntervalSeconds = 2.0f;
        else if (g_TrackGame->fullNetPacketIntervalSeconds > 4.0f)
            g_TrackGame->fullNetPacketIntervalSeconds = 4.0f;
        g_TrackGame->shortNetPacketIntervalSeconds =
            g_TrackGame->GetRegistryInt("IntervalBetweenShortPacketsMS", -1000) * 0.001f;
        if (g_TrackGame->shortNetPacketIntervalSeconds < 0.0f) {
            int connection = g_TrackGame->network->providerKind;
        char address[0x80];
        char line[0x80];
            if (connection == 1 || connection == 2 || connection == 8)
                g_TrackGame->shortNetPacketIntervalSeconds = 0.067f;
            else
                g_TrackGame->shortNetPacketIntervalSeconds = 0.2f;
        } else if (g_TrackGame->shortNetPacketIntervalSeconds < 0.067f) {
            g_TrackGame->shortNetPacketIntervalSeconds = 0.067f;
        } else if (g_TrackGame->shortNetPacketIntervalSeconds > 0.2f) {
            g_TrackGame->shortNetPacketIntervalSeconds = 0.2f;
        }
        s_UnknownStatic573c0c = 2;
        g_TrackGame->mode.ResetNetworkRace();
        if (openingMenu != 0x868)
            g_TrackGame->eventManager->ResetEntries();
        g_TrackGame->mode.raceSettings.randomGates = 0;
        g_LobbyReadyBlockReason = g_TrackGame->network->isHost == 0;
        g_UnknownGlobal689e04 = 2;
        if (g_TrackGame->mode.raceSettings.eventType == kEventTag) {
            g_UnknownGlobal689e04 = 0;
            g_TrackGame->mode.raceSettings.raceMode = kRaceModePractice;
        } else {
            g_UnknownGlobal689e04 = 2;
        }
        UIListBox* chat = static_cast<UIListBox*>(FindControl("ListChat", kControlAny));
        chat->SetSelectable(0);
        chat->SetTextAlign(0x11);
        UIEditBox* edit = (UIEditBox*)FindControl("EditChat", kControlAny);
        edit->SetCapacity(0x3c);
        edit->SetTextAlign(0x11);
        edit->SetBackgroundColor(0xffffff);
        if (g_TrackGame->ui->currentMenu == 0x866 && !g_TrackGame->network->lobbyConnected)
            CreateLobbyPlayer();
        g_LobbyLocalReady = 0;
        UIControl* user = FindControl("UserName", kControlStaticText);
        g_TrackGame->network->GetPlayerName(g_TrackGame->network->localPlayer, name);
        user->SetText(name);
        user->SetTextDrop(0);
        user->SetTextAlign(0x12);
        UIControl* ready = FindControl("ButRdyUser", kControlAny);
        ready->SetFontColor(0x808080);
        ready->SetTextAlign(0x12);
        for (i = 0; i < 7; i++) {
            sprintf(text, "ButRdyPlayer%d", i + 2);
            UIControl* button = FindControl(text, kControlAny);
            button->SetFontColor(0x808080);
            button->SetTextAlign(0x12);
        }
        for (i = 0; i < 7; i++) {
            sprintf(text, "NamePlayer%d", i + 2);
            UIControl* label = FindControl(text, kControlAny);
            label->SetTextDrop(0);
            label->SetTextAlign(0x12);
            g_LobbyRemoteReady[i] = 0;
            g_LobbyRemoteReadyAnnounced[i] = 0;
        }
        ResetReadyButtons();
        chat = static_cast<UIListBox*>(FindControl("ListChat", kControlAny));
        chat->SetSelectable(0);
        EnableGroup(0x258, 0);
        EnableReadyControls();
        if (g_TrackGame->network->lobbyConnected) {
            if (g_TrackGame->mode.lobbyPresetFlags == -1) {
                g_TrackGame->networkGameObject->ReadLobbyPreset(&g_TrackGame->mode.lobbyPresetFlags);
                g_TrackGame->networkGameObject->WaitForLobbyRank();
                if (eventPage) {
                    eventPage->UpdateBoundValues(0);
                    eventPage->ApplyEventType();
                    eventPage->UpdateBoundValues(0);
                }
            }
        } else {
            g_TrackGame->mode.lobbyPresetFlags = 0;
        }
        if (openingMenu == 0x88e || openingMenu == 0x868) {
            static_cast<UIRadioButton*>(FindControl("RaceInfoTab", kControlRadioButton))->SelectInGroup(0);
            ShowPage(2);
        } else {
            static_cast<UIRadioButton*>(FindControl("EventTab", kControlRadioButton))->SelectInGroup(0);
            ShowPage(0);
        }
        textColors[0] = 0xfeb97a;
        int connection = g_TrackGame->network->providerKind;
        char address[0x80];
        char line[0x80];
        if ((connection == 4 || connection == 2) && g_TrackGame->network->isHost) {
            g_TrackGame->LoadResourceString(0x14b9, text, 0x80);
            g_TrackGame->network->GetLocalAddress(address);
            sprintf(line, "%s %s", text, address);
            AddChatLine(-1, line);
        }
        AddTimer(0, 0x3e8, 0);
        guiUser->RequestFocus(FindControl("EditChat", kControlEditBox), 0, 0);
        break;
    }
    case kDialogCommand:
        if (!_stricmp("EventTab", event->controlName)) {
            ShowPage(0);
        } else if (!_stricmp("BikeRiderTab", event->controlName)) {
            ShowPage(1);
        } else if (!_stricmp("RaceInfoTab", event->controlName)) {
            ShowPage(2);
        } else if (!_stricmp("OptionsTab", event->controlName)) {
            ShowPage(3);
        } else if (!_stricmp("Back", event->controlName)) {
            if (eventPage)
                eventPage->UpdateBoundValues(1);
            if (bikeRiderPage)
                bikeRiderPage->UpdateBoundValues(1);
            UpdateBoundValues(1);
            memcpy(&g_TrackGame->mode.multiplayerSettings, &g_TrackGame->mode.raceSettings,
                   sizeof(g_TrackGame->mode.multiplayerSettings));
            memcpy(g_TrackGame->mode.multiplayerGarageOptions, g_TrackGame->mode.garageOptions,
                   sizeof(g_TrackGame->mode.multiplayerGarageOptions));
            memcpy(g_TrackGame->mode.multiplayerRacerChoice, &g_TrackGame->mode.racerChoice,
                   sizeof(g_TrackGame->mode.multiplayerRacerChoice));
            if (g_TrackGame->network->lobbyConnected) {
                EndDialog(0);
                g_TrackGame->ui->OpenExitDialog();
                return;
            }
            g_TrackGame->network->DestroyLocalPlayer();
            EndNetworkGame();
            event->dialog->EndDialog(0);
            event->handled = 1;
            g_TrackGame->ui->OpenMenu(100);
        } else if (!_stricmp("ButRdyUser", event->controlName)) {
            int tooBig = BikeClassOf(UNKNOWN_GARAGE_SETTINGS->engineSize) > g_TrackGame->mode.raceSettings.maxBikeClass;
            if (g_TrackGame->mode.lobbyPresetFlags)
                tooBig = BikeClassOf(UNKNOWN_GARAGE_SETTINGS->engineSize) > 2;
            if (!tooBig) {
                if (!g_LobbyReadyBlockReason)
                    g_LobbyLocalReady = !g_LobbyLocalReady;
            } else {
                ReportReadyCleared(1);
            }
            if (g_LobbyReadyBlockReason == 2 || g_LobbyReadyBlockReason == 3)
                ReportReadyCleared(g_LobbyReadyBlockReason);
            UIControl* button = FindControl("ButRdyUser", kControlAny);
            if (g_LobbyLocalReady) {
                char format[0x80];
                char line[0x80];
                EnableReadyControls();
                button->SetFontColor(0xffffff);
                g_TrackGame->LoadResourceString(0x14d3, format, 0x80);
                sprintf(line, format, g_TrackGame->mode.profileName);
                SendSystemChatLine(line);
            } else {
                button->SetFontColor(0x808080);
            }
        } else if (!_stricmp("Start", event->controlName)) {
            if (g_LobbyLocalReady) {
                UpdateBoundValues(1);
                if (eventPage)
                    eventPage->UpdateBoundValues(1);
                if (bikeRiderPage)
                    bikeRiderPage->UpdateBoundValues(1);
                if (optionsPage)
                    optionsPage->UpdateBoundValues(1);
                if (eventPage)
                    eventPage->UpdateBoundValues(1);
                if (g_TrackGame->mode.raceSettings.series == -1) {
                    ChoiceDlg* dialog = new(__FILE__, 0x6a4) ChoiceDlg;
                    guiManager->ShowDialog(dialog, 0, 4, 0, this, 0, 0, 1);
                    strcpy(prompt, "You must choose one of the following trial version tracks:\n"
                                   "Stunt Event: Donner Pass, or\n"
                                   "Nationals Race: A Voodoo Basin\n");
                    dialog->SetTextsOrResources("Trial Version", 0, prompt, 0, 0, 0, 0, 0x13e9, 0, 0);
                    dialog->FindControl("TxtPrompt", kControlAny)->wordWrap = 1;
                    return;
                }
                memcpy(&g_TrackGame->mode.multiplayerSettings, &g_TrackGame->mode.raceSettings,
                       sizeof(g_TrackGame->mode.multiplayerSettings));
                memcpy(g_TrackGame->mode.multiplayerGarageOptions, g_TrackGame->mode.garageOptions,
                       sizeof(g_TrackGame->mode.multiplayerGarageOptions));
                memcpy(g_TrackGame->mode.multiplayerRacerChoice, &g_TrackGame->mode.racerChoice,
                       sizeof(g_TrackGame->mode.multiplayerRacerChoice));
                SendStartMessage(1);
            }
        } else if (!_stricmp("ButChatSend", event->controlName)) {
            SendChatLine();
            guiUser->RequestFocus(FindControl("EditChat", kControlEditBox), 0, 0);
        } else if (!_stricmp("ButRdyPlayer2", event->controlName)) {
            RemoveLobbyPlayer(0);
        } else if (!_stricmp("ButRdyPlayer3", event->controlName)) {
            RemoveLobbyPlayer(1);
        } else if (!_stricmp("ButRdyPlayer4", event->controlName)) {
            RemoveLobbyPlayer(2);
        } else if (!_stricmp("ButRdyPlayer5", event->controlName)) {
            RemoveLobbyPlayer(3);
        } else if (!_stricmp("ButRdyPlayer6", event->controlName)) {
            RemoveLobbyPlayer(4);
        } else if (!_stricmp("ButRdyPlayer7", event->controlName)) {
            RemoveLobbyPlayer(5);
        } else if (!_stricmp("ButRdyPlayer8", event->controlName)) {
            RemoveLobbyPlayer(6);
        } else if (!_stricmp("Options", event->controlName)) {
            OptionsDlg* dialog = new(__FILE__, 0x6d5) OptionsDlg;
            guiManager->ShowDialog(dialog, 0, 2, 0, this, 0, 0, 1);
        } else if (!_stricmp("Joystick", event->controlName)) {
            OptionsDlg* dialog = new(__FILE__, 0x6d8) OptionsDlg;
            guiManager->ShowDialog(dialog, 0, 2, 0, this, 1, 0, 1);
        } else if (!_stricmp("Help", event->controlName)) {
            g_TrackGame->mode.OpenHelp("MCM2HELP", 0);
        }
        if (_stricmp("Back", event->controlName) && _stricmp("Start", event->controlName))
            guiUser->RequestFocus(FindControl("EditChat", kControlEditBox), 0, 0);
        break;
    case kDialogEditDone:
        _stricmp("EditChat", event->controlName);
        break;
    case 11: // UIControl::OnChar (0x00472320): event->key is the WM_CHAR character
        if (event->key == '/') {
            UIControl* focus = guiUser->focusControl;
            if (focus != FindControl("EditChat", kControlAny))
                guiUser->RequestFocus(FindControl("EditChat", kControlEditBox), 0, 0);
        }
        if (event->key == '\r') {
            FindControl("ButChatSend", kControlAny)->PlayControlSound(2, 0);
            SendChatLine();
        }
        break;
    case kDialogTimer: {
        for (i = 0; i < 7; i++)
            g_LobbyRemotePlayers[i].Clear();
        int index = 0;
        g_LobbyRemotePlayerCount = 0;
        int me = g_TrackGame->network->localPlayer;
        NetPlayer* player;
        while ((player = g_TrackGame->network->NextPlayer(&index)) != 0) {
            if (player->id != me) {
                g_LobbyRemotePlayers[g_LobbyRemotePlayerCount].id = player->id;
                COPY_TEXT(g_LobbyRemotePlayers[g_LobbyRemotePlayerCount].name, player->name, 0x10);
                lobbySlots.SetSlot(player->id, -1);
                g_LobbyRemotePlayerCount++;
            }
        }
        for (i = 0; i < 7; i++) {
            sprintf(text, "NamePlayer%d", i + 2);
            UIControl* label = FindControl(text, kControlAny);
            label->SetText(g_LobbyRemotePlayers[i].name);
        }
        for (i = 0; i < 7; i++) {
            sprintf(text, "ButRdyPlayer%d", i + 2);
            UIControl* button = FindControl(text, kControlAny);
            if (!g_LobbyRemotePlayers[i].name[0])
                button->SetFontColor(0x808080);
        }
        if (bikeRiderPage)
            bikeRiderPage->UpdateBoundValues(1);
        ResetReadyButtons();
        if (g_TrackGame->network->isHost) {
            int allReady = 1;
            UIControl* start = FindControl("Start", kControlAny);
            for (i = 0; i < g_LobbyRemotePlayerCount; i++) {
                if (!g_LobbyRemoteReady[i])
                    allReady = 0;
            }
            if (g_LobbyLocalReady && allReady && g_LobbyRemotePlayerCount >= 1)
                start->SetEnabled(1);
            else
                start->SetEnabled(0);
            lobbySlots.SetSlot(me, g_TrackGame->mode.maxAIBikes);
            SendSettings();
        }
        state.ready = g_LobbyLocalReady;
        COPY_TEXT(state.bikeModelName, g_TrackGame->mode.racerChoice.bikeModel, 0x40);
        COPY_TEXT(state.bikeName, g_TrackGame->mode.racerChoice.bikeName, 0x40);
        COPY_TEXT(state.riderName, g_TrackGame->mode.racerChoice.riderName, 0x40);
        state.bikeIndex = g_TrackGame->mode.racerChoice.bikeIndex;
        state.requestedRacers = g_TrackGame->mode.maxAIBikes;
        state.engineSize = UNKNOWN_GARAGE_SETTINGS->engineSize;
        state.fourStroke = UNKNOWN_GARAGE_SETTINGS->fourStroke;
        if (g_TrackGame->mode.lobbyRank > 0 && g_TrackGame->mode.lobbyRank < 0x65)
            g_TrackGame->mode.plateNumber = g_TrackGame->mode.lobbyRank;
        state.plateNumber = g_TrackGame->mode.plateNumber;
        state.sendTime = ReadClock();
        g_TrackGame->network->Send(kNetPlayerState, &state, sizeof(state),
                                                               g_TrackGame->network->localPlayer, 0);
        break;
    }
    case 9:
        if (event->code == 0x51) {
            if (bikeRiderPage) {
                bikeRiderPage->UpdateBoundValues(0);
                bikeRiderPage->FillBikeRiderLists();
                bikeRiderPage->ApplyChosenRider();
                bikeRiderPage->ApplyChosenBike();
            }
        } else if (event->code == 0x66) {
            static_cast<UIRadioButton*>(FindControl("EventTab", kControlRadioButton))->SelectInGroup(0);
            ShowPage(0);
        }
        break;
    case kDialogClose:
        RemoveTimers(0);
        break;
    }
}

// 0x004f57c0: reports why the ready state was cleared.
void MultiPlayerDlg::ReportReadyCleared(int reason) {
    char text[0x80];
    char value[0x80];
    char message[0x80];
    switch (reason) {
    case 1:
        g_TrackGame->LoadResourceString(0x146a, text, 0x80);
        sprintf(value, text, g_BikeClassEngineSizes[g_TrackGame->mode.raceSettings.maxBikeClass]);
        if (g_TrackGame->mode.lobbyPresetFlags)
            sprintf(value, text, g_BikeClassEngineSizes[2]);
        g_TrackGame->LoadResourceString(0x14d1, text, 0x80);
        sprintf(message, text, value);
        break;
    case 2: {
        g_TrackGame->LoadResourceString(0x14d2, text, 0x80);
        int length = strlen(text);
        int count = length > 0x7f ? 0x7f : length;
        strncpy(message, text, count);
        message[count] = 0;
        break;
    }
    case 3: {
        g_TrackGame->LoadResourceString(0x14da, text, 0x80);
        int length = strlen(text);
        int count = length > 0x7f ? 0x7f : length;
        strncpy(message, text, count);
        message[count] = 0;
        break;
    }
    }
    AddChatLine(-1, message);
    g_LobbyLocalReady = 0;
    if (reason == 2) {
        g_TrackGame->LoadResourceString(0x14d4, text, 0x80);
        sprintf(value, text, g_TrackGame->mode.profileName);
        SendSystemChatLine(value);
    } else if (reason == 3) {
        g_TrackGame->LoadResourceString(0x14db, text, 0x80);
        sprintf(value, text, g_TrackGame->mode.profileName);
        SendSystemChatLine(value);
    }
    FindControl("ButRdyUser", kControlButton)->SetFontColor(0x808080);
}

// 0x004f5a00
void MultiPlayerDlg::ShowPage(int page) {
    CameraRect area = {0x11, 0x23, 0x1aa, 0x111};
    if (eventPage && page != 0) {
        eventPage->Release();
        eventPage = 0;
    }
    if (bikeRiderPage && page != 1) {
        bikeRiderPage->Release();
        bikeRiderPage = 0;
    }
    if (raceInfoPage && page != 2) {
        raceInfoPage->Release();
        raceInfoPage = 0;
    }
    if (optionsPage && page != 3) {
        optionsPage->Release();
        optionsPage = 0;
    }
    switch (page) {
    case 0:
        if (!eventPage) {
            eventPage = new(__FILE__, 0x7a4) MPEventDlg;
            g_TrackGame->ui->gui->ShowDialog(eventPage, 0, 1, &area, this,
                                                                         0, 0, 1);
        }
        break;
    case 1:
        if (!bikeRiderPage) {
            bikeRiderPage = new(__FILE__, 0x7aa) MPBikeRiderDlg;
            g_TrackGame->ui->gui->ShowDialog(bikeRiderPage, 0, 1, &area, this,
                                                                         0, 0, 1);
        }
        break;
    case 2:
        if (!raceInfoPage) {
            raceInfoPage = new(__FILE__, 0x7b0) MPRaceInfoDlg;
            g_TrackGame->ui->gui->ShowDialog(raceInfoPage, 0, 1, &area, this,
                                                                         0, 0, 1);
        }
        break;
    case 3:
        if (!optionsPage) {
            optionsPage = new(__FILE__, 0x7b6) MPOptionsDlg;
            g_TrackGame->ui->gui->ShowDialog(optionsPage, 0, 1, &area, this,
                                                                         0, 0, 1);
        }
        break;
    }
}

// 0x004f5ca0
void MultiPlayerDlg::FollowTrackChange() {
    int value;
    int index;
    char scene[0x104];
    char path[0x104];
    EnableReadyControls();
    if (!strcmp(builtForTrack, g_TrackGame->mode.raceSettings.trackName) && builtForVariant == g_TrackGame->mode.raceSettings.trackNumber)
        return;
    g_TrackGame->mode.CopyCurrentSeriesDirectory(scene);
    g_TrackGame->mode.FindFileDirectory((int)scene, g_TrackGame->mode.raceSettings.trackName, "env", path);
    index = 0;
    value = 0;
    g_TrackGame->sceneObject->SetSceneDirectory(path);
    if (g_TrackGame->mode.GetSelectedSeries() == 1 || g_TrackGame->mode.GetSelectedSeries() == 5)
        g_TrackGame->sceneObject->ReadSceneName(sceneName, g_TrackGame->mode.raceSettings.trackName,
                                                                  g_TrackGame->mode.raceSettings.trackNumber, "scn", &index,
                                                                  &value);
    else
        g_TrackGame->sceneObject->ReadSceneName(sceneName, g_TrackGame->mode.raceSettings.trackName, 0,
                                                                  "scn", &index, &value);
    if (!_stricmp("no name", sceneName)) {
        g_LobbyReadyBlockReason = 2;
        if (g_LobbyLocalReady)
            ReportReadyCleared(2);
        g_TrackGame->LoadResourceString(0x143b, sceneName, 0x80);
    } else if (value != g_TrackGame->mode.raceSettings.trackFileSize) {
        g_LobbyReadyBlockReason = 3;
        if (g_LobbyLocalReady)
            ReportReadyCleared(3);
    } else {
        g_LobbyReadyBlockReason = 0;
    }
    if (eventPage)
        eventPage->ShowTrackPicture();
    {
        int length = strlen(g_TrackGame->mode.raceSettings.trackName);
        int count = length > 0x103 ? 0x103 : length;
        strncpy(builtForTrack, g_TrackGame->mode.raceSettings.trackName, count);
        builtForTrack[count] = 0;
    }
    builtForVariant = g_TrackGame->mode.raceSettings.trackNumber;
    {
        int length = strlen(sceneName);
        int count = length > 0x7f ? 0x7f : length;
        strncpy(g_TrackGame->mode.trackNames[g_TrackGame->mode.raceSettings.eventType], sceneName, count);
        g_TrackGame->mode.trackNames[g_TrackGame->mode.raceSettings.eventType][count] = 0;
    }
}

// 0x004f5f30
int MPEventDlg::OnNetworkMessage(int type, void* data, int from, int to, int flags) {
    char text[0x80];
    if (type == DPSYS_HOST) {
        int count = g_TrackGame->mode.raceSettings.multiplayerAiRacerCount;
        selectTrackByName = 0;
        UpdateBoundValues(0);
        ApplyEventType();
        selectTrackByName = 1;
        UpdateBoundValues(0);
        UIListBox* list = static_cast<UIListBox*>(FindControl("OpponentsListBox", kControlListBox));
        if (g_TrackGame->mode.raceSettings.eventType != kEventTag && list->rowCount - 1 != g_TrackGame->mode.maxOpponents) {
            list->RemoveAllRows();
            for (int i = 0; i <= g_TrackGame->mode.maxOpponents; i++) {
                sprintf(text, "%d", i);
                list->AddRow(text, i, 0);
            }
            if (g_TrackGame->mode.maxOpponents < count)
                list->SelectRow(g_TrackGame->mode.maxOpponents);
            else
                list->SelectRow(count);
        }
    } else if (from && type == kNetLobbySettings) {
        ShowHostSettings();
        EnableChangeableControls();
    }
    return 0;
}

// 0x004f6070
void MPEventDlg::ShowHostSettings() {
    char text[0x80];
    MultiPlayerDlg* parent = static_cast<MultiPlayerDlg*>(parentDialog);
    UIListBox* list = static_cast<UIDropDownList*>(FindControl("DDLTextBox", kControlDropDownList))->listPart;
    list->RemoveAllRows();
    list->AddRow(parent->sceneName, 0, 0);
    list->SelectRow(0);
    list = static_cast<UIDropDownList*>(FindControl("EventTypeDropDown", kControlDropDownList))->listPart;
    list->SelectRowByData(g_TrackGame->mode.raceSettings.eventType);
    list = static_cast<UIDropDownList*>(FindControl("RaceModeDropDown", kControlDropDownList))->listPart;
    list->SelectRowByData(g_TrackGame->mode.raceSettings.raceMode);
    if (g_TrackGame->mode.raceSettings.eventType == kEventTag) {
        FindControl("OpponentsControlBox", kControlStatic)->Show(0, 1);
        UIMultiState* check = static_cast<UIMultiState*>(FindControl("ChkTagBall", kControlMultiState));
        check->Show(1, 1);
        check->SetCurrentState(g_TrackGame->mode.raceSettings.tagBall);
        check = static_cast<UIMultiState*>(FindControl("ChkStuntMode", kControlMultiState));
        check->Show(1, 1);
        check->SetCurrentState(g_TrackGame->mode.raceSettings.stuntMode);
    } else {
        FindControl("OpponentsControlBox", kControlStatic)->Show(1, 1);
        UIListBox* opponents = static_cast<UIListBox*>(FindControl("OpponentsListBox", kControlListBox));
        if (opponents) {
            opponents->RemoveAllRows();
            FormatDecimal(g_TrackGame->mode.raceSettings.multiplayerAiRacerCount, text);
            opponents->AddRow(text, g_TrackGame->mode.raceSettings.multiplayerAiRacerCount, 0);
        }
        FindControl("ChkTagBall", kControlMultiState)->Show(0, 1);
        FindControl("ChkStuntMode", kControlMultiState)->Show(0, 1);
    }
    if (g_TrackGame->mode.raceSettings.raceMode != kRaceModeTournament)
        g_TrackGame->mode.championshipInProgress = 0;
    if (g_TrackGame->mode.raceSettings.eventType != kEventStunt && g_TrackGame->mode.raceSettings.eventType != kEventTag) {
        UIControl* label = FindControl("LapsLabel", kControlStaticText);
        label->SetTextFromResource(g_TrackGame->resourceInstance, 0x929);
        UIListBox* laps = static_cast<UIListBox*>(FindControl("LapsListBox", kControlListBox));
        laps->RemoveAllRows();
        FormatDecimal(g_TrackGame->mode.raceSettings.lapCount, text);
        laps->AddRow(text, g_TrackGame->mode.raceSettings.lapCount, 0);
    } else {
        UIControl* label = FindControl("LapsLabel", kControlStaticText);
        label->SetTextFromResource(g_TrackGame->resourceInstance, 0x92f);
        UIListBox* laps = static_cast<UIListBox*>(FindControl("LapsListBox", kControlListBox));
        laps->RemoveAllRows();
        FormatMinutesSeconds(text, g_TrackGame->mode.raceSettings.timeLimitMinutes * 60.0f);
        laps->AddRow(text, (int)g_TrackGame->mode.raceSettings.timeLimitMinutes, 0);
    }
    if (g_TrackGame->mode.lobbyRank > 0 && g_TrackGame->mode.lobbyRank < 0x65)
        g_TrackGame->mode.plateNumber = g_TrackGame->mode.lobbyRank;
}

// 0x004f6370
void MPEventDlg::HandleEvent(DialogEvent* event) {
    char text[0x80];
    char number[0x80];
    switch (event->kind) {
    case kDialogInit: {
        selectTrackByName = 0;
        RaceSettings* settings = &g_TrackGame->mode.raceSettings;
        UIListBox* list = static_cast<UIDropDownList*>(FindControl("EventTypeDropDown", kControlDropDownList))->listPart;
        g_TrackGame->LoadResourceString(0x13ed, text, 0x80);
        list->AddRow(text, kEventBaja, 0);
        g_TrackGame->LoadResourceString(0x13ee, text, 0x80);
        list->AddRow(text, kEventStunt, 0);
        g_TrackGame->LoadResourceString(0x13f0, text, 0x80);
        list->AddRow(text, kEventEnduro, 0);
        g_TrackGame->LoadResourceString(0x13ef, text, 0x80);
        list->AddRow(text, kEventNationals, 0);
        g_TrackGame->LoadResourceString(0x13f2, text, 0x80);
        list->AddRow(text, kEventSupercross, 0);
        g_TrackGame->LoadResourceString(0x13f1, text, 0x80);
        list->SelectRowByData(settings->eventType);
        list = static_cast<UIDropDownList*>(FindControl("RaceModeDropDown", kControlDropDownList))->listPart;
        g_TrackGame->LoadResourceString(0x13f3, text, 0x80);
        list->AddRow(text, kRaceModePractice, 0);
        g_TrackGame->LoadResourceString(0x13f4, text, 0x80);
        list->AddRow(text, kRaceModeSingleEvent, 0);
        g_TrackGame->LoadResourceString(0x13f5, text, 0x80);
        list->AddRow(text, kRaceModeTournament, 1);
        list->SelectRow(settings->raceMode);
        FindControl("ChkTagBall", kControlAny)->BindValue(&settings->tagBall);
        FindControl("ChkStuntMode", kControlAny)->BindValue(&settings->stuntMode);
        int count = g_TrackGame->mode.raceSettings.multiplayerAiRacerCount;
        UpdateBoundValues(0);
        ApplyEventType();
        EnableChangeableControls();
        UIListBox* opponents = static_cast<UIListBox*>(FindControl("OpponentsListBox", kControlListBox));
        if (g_TrackGame->network->isHost && settings->eventType != kEventTag &&
            opponents->rowCount - 1 != g_TrackGame->mode.maxOpponents) {
            opponents->RemoveAllRows();
            for (int i = 0; i <= g_TrackGame->mode.maxOpponents; i++) {
                sprintf(number, "%d", i);
                opponents->AddRow(number, i, 0);
            }
            if (g_TrackGame->mode.maxOpponents < count)
                opponents->SelectRow(g_TrackGame->mode.maxOpponents);
            else
                opponents->SelectRow(count);
        }
        if (!g_TrackGame->network->isHost)
            ShowTrackPicture();
        break;
    }
    case kDialogCommand:
        if (!_stricmp("TrackLeft", event->controlName)) {
            UIListBox* list = static_cast<UIDropDownList*>(FindControl("DDLTextBox", kControlDropDownList))->listPart;
            int rows = list->rowCount;
            list->SelectRow((list->GetSelectedRow() + rows - 1) % rows);
            list->ReportClick(0);
        } else if (!_stricmp("TrackRight", event->controlName)) {
            UIListBox* list = static_cast<UIDropDownList*>(FindControl("DDLTextBox", kControlDropDownList))->listPart;
            int rows = list->rowCount;
            list->SelectRow((list->GetSelectedRow() + 1) % rows);
            list->ReportClick(0);
        } else if (!_stricmp("RacesLeftArrow", event->controlName) || !_stricmp("RacesRightArrow", event->controlName)) {
            g_TrackGame->mode.raceSettings.races = static_cast<UIListBox*>(FindControl("RacesListBox", kControlListBox))->GetRowData(-1);
        }
        break;
    case kDialogListSelect:
        if (!_stricmp("RaceModeDropDown", event->controlName)) {
            UIListBox* list = static_cast<UIDropDownList*>(FindControl("RaceModeDropDown", kControlDropDownList))->listPart;
            g_TrackGame->mode.raceSettings.raceMode = list->GetRowData(-1);
            EnableChangeableControls();
            if (static_cast<UIListBox*>(event->control)->GetRowData(-1) != 2) {
                g_TrackGame->mode.championshipInProgress = 0;
                g_TrackGame->network->SetSessionJoinable(1);
            }
        } else if (!_stricmp("EventTypeDropDown", event->controlName)) {
            UpdateBoundValues(1);
            ApplyEventType();
            EnableChangeableControls();
        } else if (!_stricmp("DDLTextBox", event->controlName)) {
            int index = static_cast<UIListBox*>(event->control)->GetRowData(-1);
            RaceSettings* settings = &g_TrackGame->mode.raceSettings;
            g_TrackGame->mode.SelectSeries(g_TrackGame->ui->entries[index].series);
            {
                char* name = g_TrackGame->ui->entries[index].fileName;
                int length = strlen(name);
                int count = length > 0xff ? 0xff : length;
                strncpy(settings->trackName, name, count);
                settings->trackName[count] = 0;
            }
            settings->trackNumber = g_TrackGame->ui->entries[index].scene;
            settings->trackFileTime = g_TrackGame->ui->entries[index].trackFileTime;
            settings->trackFileSize = g_TrackGame->ui->entries[index].trackFileSize;
            strcpy(g_TrackGame->mode.trackNames[g_TrackGame->mode.raceSettings.eventType],
                   static_cast<UIListBox*>(event->control)->GetRowText(-1));
        }
        break;
    case kDialogClose:
        if (g_TrackGame->mode.raceSettings.eventType != kEventTag) {
            UIListBox* opponents = static_cast<UIListBox*>(FindControl("OpponentsListBox", kControlListBox));
            g_TrackGame->mode.raceSettings.multiplayerAiRacerCount = opponents->GetRowData(-1);
        } else
            g_TrackGame->mode.raceSettings.multiplayerAiRacerCount = 0;
        break;
    }
}

// 0x004f69d0: enables the controls the player may change.
void MPEventDlg::EnableChangeableControls() {
    char text[0x20];
    GameObjectIterator controls(controlContainer, 1, "UIControl");
    int enable = g_TrackGame->network->isHost && !(g_TrackGame->mode.lobbyPresetFlags & 1);
    for (GameObject* control = controls.Next(); control; control = controls.Next())
        ((UIControl*)control)->SetEnabled(enable);
    if (enable) {
        ShowGroup(0x141, 1);
        static_cast<UIDropDownList*>(FindControl("EventTypeDropDown", kControlDropDownList))->GetButtonPart()->Show(1, 1);
        static_cast<UIDropDownList*>(FindControl("RaceModeDropDown", kControlDropDownList))->GetButtonPart()->Show(1, 1);
    } else {
        ShowGroup(0x141, 0);
        static_cast<UIDropDownList*>(FindControl("EventTypeDropDown", kControlDropDownList))->GetButtonPart()->Show(0, 1);
        static_cast<UIDropDownList*>(FindControl("RaceModeDropDown", kControlDropDownList))->GetButtonPart()->Show(0, 1);
        if (g_TrackGame->network->isHost && !(g_TrackGame->mode.lobbyPresetFlags & 2)) {
            FindControl("DDLTextBox", kControlDropDownList)->SetEnabled(1);
            FindControl("TrackLeft", kControlAny)->SetEnabled(1);
            FindControl("TrackLeft", kControlAny)->Show(1, 1);
            FindControl("TrackRight", kControlAny)->SetEnabled(1);
            FindControl("TrackRight", kControlAny)->Show(1, 1);
        }
    }
    UIListBox* list = static_cast<UIDropDownList*>(FindControl("RaceModeDropDown", kControlDropDownList))->listPart;
    int mode = list->GetRowData(-1);
    UIControl* lapsBox = FindControl("LapsControlBox", kControlStatic);
    UIControl* racesBox = FindControl("RacesControlBox", kControlStatic);
    switch (mode) {
    case kRaceModePractice:
        lapsBox->Show(0, 1);
        racesBox->Show(0, 1);
        break;
    case kRaceModeSingleEvent:
        lapsBox->Show(1, 1);
        racesBox->Show(0, 1);
        break;
    case kRaceModeTournament:
        lapsBox->Show(1, 1);
        racesBox->Show(1, 1);
        break;
    }
    UIControl* racesLeft = FindControl("RacesLeftArrow", kControlScrollUp);
    UIControl* racesRight = FindControl("RacesRightArrow", kControlScrollDown);
    UIControl* opponentsLeft = FindControl("OpponentsLeftArrow", kControlAny);
    UIControl* opponentsRight = FindControl("OpponentsRightArrow", kControlAny);
    UIControl* racesLabel = FindControl("RacesLabel", kControlStaticText);
    UIListBox* races = static_cast<UIListBox*>(FindControl("RacesListBox", kControlListBox));
    UIControl* opponents = FindControl("OpponentsListBox", kControlListBox);
    int selection;
    if (g_TrackGame->network->isHost && races->rowCount)
        selection = races->GetRowData(-1);
    else
        selection = g_TrackGame->mode.raceSettings.races;
    races->RemoveAllRows();
    for (int i = 3; i <= 7; i += 2) {
        sprintf(text, "%d", i);
        races->AddRow(text, i - 1, 0);
    }
    races->SelectRowByData(selection);
    if (g_TrackGame->mode.raceSettings.raceMode == kRaceModeTournament && g_TrackGame->mode.championshipInProgress) {
        if (g_TrackGame->network->isHost) {
            opponentsLeft->Show(0, 1);
            opponentsRight->Show(0, 1);
            opponents->SetEnabled(0);
            racesLeft->Show(0, 1);
            racesRight->Show(0, 1);
        }
        racesLabel->SetTextFromResource(g_TrackGame->resourceInstance, 0x92b);
        sprintf(text, "%d/%d", g_TrackGame->eventManager->racesRun + 1, g_TrackGame->mode.raceSettings.races + 1);
        races->RemoveAllRows();
        races->AddRow(text, 0, 0);
    } else {
        if (g_TrackGame->network->isHost) {
            opponentsLeft->Show(1, 1);
            opponentsRight->Show(1, 1);
            opponents->SetEnabled(1);
            racesLeft->Show(1, 1);
            racesRight->Show(1, 1);
        }
        racesLabel->SetTextFromResource(g_TrackGame->resourceInstance, 0x92a);
    }
}

// 0x004f6e60
void MPEventDlg::ApplyEventType() {
    char text[0x100];
    if (g_TrackGame->network->isHost)
        g_LobbyReadyBlockReason = 0;
    UIListBox* list = static_cast<UIDropDownList*>(FindControl("EventTypeDropDown", kControlDropDownList))->listPart;
    int type = list->GetRowData(-1);
    int& eventType = g_TrackGame->mode.raceSettings.eventType;
    eventType = type;
    FindControl("OpponentsListBox", kControlListBox);
    UIListBox* laps = static_cast<UIListBox*>(FindControl("LapsListBox", kControlListBox));
    FindControl("RacesListBox", kControlListBox);
    UIControl* label = FindControl("LapsLabel", kControlStaticText);
    label->SetTextFromResource(g_TrackGame->resourceInstance, 0x929);
    if (type != kEventTag) {
        FindControl("OpponentsControlBox", kControlStatic)->Show(1, 1);
        FindControl("ChkTagBall", kControlMultiState)->Show(0, 1);
        FindControl("ChkStuntMode", kControlMultiState)->Show(0, 1);
    } else {
        FindControl("OpponentsControlBox", kControlStatic)->Show(0, 1);
        FindControl("ChkTagBall", kControlMultiState)->Show(1, 1);
        FindControl("ChkStuntMode", kControlMultiState)->Show(1, 1);
    }
    if (type != kEventStunt && type != kEventTag) {
        laps->RemoveAllRows();
        for (int i = type == kEventNationals || type == kEventSupercross ? 2 : 1; i <= 5; i++) {
            sprintf(text, "%d", i);
            laps->AddRow(text, i, 0);
        }
        laps->SelectRowByData(g_TrackGame->mode.raceSettings.lapCount);
    } else {
        label->SetTextFromResource(g_TrackGame->resourceInstance, 0x92f);
        laps->RemoveAllRows();
        for (int i = 2; i <= 5; i++) {
            FormatMinutesSeconds(text, i * 60.0f);
            laps->AddRow(text, i, 0);
        }
        laps->SelectRowByData((int)g_TrackGame->mode.raceSettings.timeLimitMinutes);
    }
    if (g_TrackGame->network->isHost) {
        if (eventType == 0) {
            g_TrackGame->mode.SelectSeries(0);
            FillTrackList(0, "PictureBox", "DDLTextBox", 0, this, 0);
            g_TrackGame->mode.SelectSeries(5);
            FillTrackList(0, "PictureBox", "DDLTextBox", 0, this, 1);
        } else if (eventType == 4) {
            g_TrackGame->mode.SelectSeries(4);
            FillTrackList(0, "PictureBox", "DDLTextBox", 0, this, 0);
            g_TrackGame->mode.SelectSeries(1);
            FillTrackList(0, "PictureBox", "DDLTextBox", 0, this, 1);
            g_TrackGame->mode.SelectSeries(5);
            FillTrackList(0, "PictureBox", "DDLTextBox", 0, this, 1);
            g_TrackGame->mode.SelectSeries(0);
            FillTrackList(0, "PictureBox", "DDLTextBox", 0, this, 1);
        } else {
            g_TrackGame->mode.SelectSeries(type);
            FillTrackList(0, "PictureBox", "DDLTextBox", 0, this, 0);
        }
        list = static_cast<UIDropDownList*>(FindControl("DDLTextBox", kControlDropDownList))->listPart;
        list->SelectRowByText(g_TrackGame->mode.trackNames[type]);
    } else {
        MultiPlayerDlg* parent = static_cast<MultiPlayerDlg*>(parentDialog);
        list = static_cast<UIDropDownList*>(FindControl("DDLTextBox", kControlDropDownList))->listPart;
        list->RemoveAllRows();
        list->AddRow(parent->sceneName, 0, 0);
        list->SelectRow(0);
    }
    g_TrackGame->mode.SelectSeries(g_TrackGame->mode.raceSettings.series);
}

// 0x004f7210
void MPEventDlg::SyncValues(int apply) {
    RaceSettings* settings = &g_TrackGame->mode.raceSettings;
    if (!g_TrackGame->network || !g_TrackGame->network->isHost)
        return;
    if (apply) {
        if (settings->eventType != kEventStunt && settings->eventType != kEventTag)
            settings->lapCount = static_cast<UIListBox*>(FindControl("LapsListBox", kControlListBox))->GetRowData(-1);
        else
            settings->timeLimitMinutes = (float)static_cast<UIListBox*>(FindControl("LapsListBox", kControlListBox))->GetRowData(-1);
        if (!g_TrackGame->mode.championshipInProgress)
            settings->races = static_cast<UIListBox*>(FindControl("RacesListBox", kControlListBox))->GetRowData(-1);
        strcpy(settings->trackName, "");
        UIListBox* list = static_cast<UIDropDownList*>(FindControl("DDLTextBox", kControlDropDownList))->listPart;
        int index = list->GetRowData(-1);
        {
            char* name = g_TrackGame->ui->entries[index].fileName;
            int length = strlen(name);
            int count = length > 0xff ? 0xff : length;
            strncpy(settings->trackName, name, count);
            settings->trackName[count] = 0;
        }
        g_TrackGame->mode.SelectSeries(g_TrackGame->ui->entries[index].series);
        settings->trackNumber = g_TrackGame->ui->entries[index].scene;
        settings->trackFileTime = g_TrackGame->ui->entries[index].trackFileTime;
        settings->trackFileSize = g_TrackGame->ui->entries[index].trackFileSize;
        strcpy(g_TrackGame->mode.trackNames[g_TrackGame->mode.raceSettings.eventType], list->GetRowText(-1));
        g_TrackGame->mode.trackIndices[g_TrackGame->mode.raceSettings.eventType] = g_TrackGame->mode.raceSettings.trackNumber;
        list = static_cast<UIDropDownList*>(FindControl("EventTypeDropDown", kControlDropDownList))->listPart;
        settings->eventType = list->GetRowData(-1);
        list = static_cast<UIDropDownList*>(FindControl("RaceModeDropDown", kControlDropDownList))->listPart;
        settings->raceMode = list->GetRowData(-1);
        UIListBox* opponents = static_cast<UIListBox*>(FindControl("OpponentsListBox", kControlListBox));
        if (settings->eventType != kEventTag)
            g_TrackGame->mode.raceSettings.multiplayerAiRacerCount = opponents->GetRowData(-1);
        else
            g_TrackGame->mode.raceSettings.multiplayerAiRacerCount = 0;
    } else {
        static_cast<UIListBox*>(FindControl("RacesListBox", kControlListBox))->SelectRowByData(settings->races);
        UIListBox* laps = static_cast<UIListBox*>(FindControl("LapsListBox", kControlListBox));
        if (settings->eventType != kEventStunt && settings->eventType != kEventTag)
            laps->SelectRowByData(settings->lapCount);
        else
            laps->SelectRowByData((int)settings->timeLimitMinutes);
        UIListBox* list = static_cast<UIDropDownList*>(FindControl("EventTypeDropDown", kControlDropDownList))->listPart;
        list->SelectRowByData(g_TrackGame->mode.raceSettings.eventType);
        list = static_cast<UIDropDownList*>(FindControl("RaceModeDropDown", kControlDropDownList))->listPart;
        list->SelectRowByData(g_TrackGame->mode.raceSettings.raceMode);
        if (g_TrackGame->network->lobbyConnected && selectTrackByName) {
            list = static_cast<UIDropDownList*>(FindControl("DDLTextBox", kControlDropDownList))->listPart;
            for (int i = 0; i < list->rowCount; i++) {
                int row = list->GetRowData(i);
                if (!_stricmp(g_TrackGame->ui->entries[row].fileName, settings->trackName)) {
                    list->SelectRowByData(row);
                    return;
                }
            }
        }
    }
}

// 0x004f75d0
void MPEventDlg::ShowTrackPicture() {
    char path[0x104];
    UIListBox* picture = static_cast<UIListBox*>(FindControl("PictureBox", kControlListBox));
    picture->RemoveAllRows();
    g_TrackGame->mode.FindFileDirectory(g_TrackGame->mode.currentSeriesDirectory, g_TrackGame->mode.raceSettings.trackName,
                                                      "env", path);
    LoadTrackPicture(picture, path, g_TrackGame->mode.raceSettings.trackName);
}

// 0x004f7640: loads the track's picture from `directory` (else the
// "unarts.tga" placeholder).
void MPEventDlg::LoadTrackPicture(UIControl* picture, const char* directory, const char* name) {
    char file[0x104];
    char path[0x104];
    char found[0x104];
    if (!picture)
        return;
    if (!*directory) {
        sprintf(path, "%s\\unarts.tga", "ui");
        g_TrackGame->FindDataFile(path, file);
        static_cast<UIListBox*>(picture)->AddImageFileRow(file, 0, 1, 0);
        return;
    }
    FileStream* stream = new(__FILE__, 0xa72) FileStream(g_ResourceManager);
    if (g_TrackGame->mode.raceSettings.eventType == kEventBaja || g_TrackGame->mode.raceSettings.eventType == kEventEnduro)
        sprintf(file, "%s%02ds.tga", name, g_TrackGame->mode.raceSettings.trackNumber);
    else if (g_TrackGame->mode.GetSelectedSeries() == 1 || g_TrackGame->mode.GetSelectedSeries() == 5)
        sprintf(file, "%s01s.tga", name);
    else
        sprintf(file, "%ss.tga", name);
    sprintf(path, "%s\\%s", directory, file);
    if (g_TrackGame->sceneObject->OpenArchiveFile(stream, path, "rb", (int)file)) {
        static_cast<UIListBox*>(picture)->AddImageFileRow(file, 0, 1, 0);
    } else if (g_TrackGame->FindDataFile(path, found)) {
        static_cast<UIListBox*>(picture)->AddImageFileRow(found, 0, 1, 0);
    } else {
        sprintf(path, "%s\\unarts.tga", "ui");
        g_TrackGame->FindDataFile(path, file);
        static_cast<UIListBox*>(picture)->AddImageFileRow(file, 0, 1, 0);
    }
    if (stream)
        delete stream;
}

// 0x004f78a0
void MPBikeRiderDlg::HandleEvent(DialogEvent* event) {
    char plate[12];
    char typed[12];
    char text[0x80];
    char format[0x80];
    switch (event->kind) {
    case kDialogInit: {
        previewDragged = 0;
        g_TrackGame->mode.showNewbieDialog = 0;
        riderChanged = 1;
        bikeChanged = 1;
        FillBikeRiderLists();
        UIListBox* list = static_cast<UIDropDownList*>(FindControl("DDLEngineSize", kControlDropDownList))->listPart;
        list->RemoveAllRows();
        list->AddRow("125cc 2-stroke", 0, 0);
        list->AddRow("250cc 2-stroke", BikeClassOf(g_BikeClassEngineSizes[1]), 0);
        list->AddRow("400cc 4-stroke", BikeClassOf(g_BikeClassEngineSizes[2]), 0);
        list->AddRow("500cc 2-stroke", BikeClassOf(g_BikeClassEngineSizes[3]), 0);
        list->AddRow("600cc 4-stroke", BikeClassOf(g_BikeClassEngineSizes[4]), 0);
        list->SelectRowByData(
            BikeClassOf(((TrackGameGarageOptions*)g_TrackGame->mode.garageOptions)->engineSize));
        g_TrackGame->LoadResourceString(0x146a, format, 0x80);
        list = static_cast<UIDropDownList*>(FindControl("LargestOpponentDropDown", kControlDropDownList))->listPart;
        list->RemoveAllRows();
        sprintf(text, format, g_BikeClassEngineSizes[0]);
        list->AddRow(text, 0, 0);
        sprintf(text, format, g_BikeClassEngineSizes[1]);
        list->AddRow(text, 1, 0);
        sprintf(text, format, g_BikeClassEngineSizes[2]);
        list->AddRow(text, 2, 0);
        sprintf(text, format, g_BikeClassEngineSizes[3]);
        list->AddRow(text, 3, 0);
        sprintf(text, format, g_BikeClassEngineSizes[4]);
        list->AddRow(text, 4, 0);
        list->SelectRow(g_TrackGame->mode.raceSettings.maxBikeClass);
        UIEditBox* edit = static_cast<UIEditBox*>(FindControl("EditPlateNumber", kControlEditBox));
        edit->SetAcceptedCharacters("0123456789");
        g_TrackGame->ui->ShowScene(this);
        Vector3* eye = &viewEye;
        previewArea.left = 0x1b;
        previewArea.right = 0x138;
        previewArea.top = 0x69;
        previewArea.bottom = 0xf6;
        *eye = kVec3Zero;
        float fov = 50.0f;
        Vector3* target = &viewTarget;
        viewEye.z = 15.0f;
        viewEye.y = 1.0f;
        *target = g_TrackGame->ui->garageFocus;
        viewTarget.y += 3.0f;
        g_TrackGame->ui->garageCamera->SetFrame(eye, 0, 0, 0, &fov);
        g_TrackGame->ui->garageCamera->LookAt(*target);
        g_TrackGame->ui->garageCamera->SetViewport(
            previewArea.left, previewArea.top, previewArea.right - previewArea.left,
            previewArea.bottom - previewArea.top);
        viewDistance = VectorLength(VectorDifference(*eye, g_TrackGame->ui->garageFocus));
        ApplyChosenRider();
        ApplyChosenBike();
        PaintPlateNumber(g_TrackGame->mode.plateNumber);
        srand(ReadClock());
        if (dialogBackground)
            previewRegion = dialogBackground->AllocRegion(1);
        if ((g_TrackGame->mode.lobbyPresetFlags & 4) || g_LobbyLocalReady) {
            FindControl("ButWrench", kControlAny)->SetEnabled(0);
            FindControl("DDLBikes", kControlDropDownList)->SetEnabled(0);
            FindControl("BikeLeft", kControlAny)->Show(0, 1);
            FindControl("BikeRight", kControlAny)->Show(0, 1);
            FindControl("DDLEngineSize", kControlDropDownList)->SetEnabled(0);
        }
        EnableLargestOpponent();
        break;
    }
    case kDialogListSelect:
        if (!_stricmp("DDLBikes", event->controlName)) {
            ApplyChosenBike();
            UpdateBoundValues(1);
        } else if (!_stricmp("DDLRiders", event->controlName)) {
            ApplyChosenRider();
            UpdateBoundValues(1);
        } else if (!_stricmp("DDLEngineSize", event->controlName)) {
            ApplyChosenBike();
        } else if (!_stricmp("LargestOpponentDropDown", event->controlName)) {
            if (g_TrackGame->network->isHost)
                g_TrackGame->mode.raceSettings.maxBikeClass = static_cast<UIListBox*>(event->control)->GetRowData(-1);
        }
        break;
    case kDialogCommand:
        if (!_stricmp("BikeLeft", event->controlName)) {
            UIListBox* list = static_cast<UIDropDownList*>(FindControl("DDLBikes", kControlDropDownList))->listPart;
            int rows = list->rowCount;
            list->SelectRow((list->GetSelectedRow() + rows - 1) % rows);
            list->ReportClick(0);
        } else if (!_stricmp("BikeRight", event->controlName)) {
            UIListBox* list = static_cast<UIDropDownList*>(FindControl("DDLBikes", kControlDropDownList))->listPart;
            int rows = list->rowCount;
            list->SelectRow((list->GetSelectedRow() + 1) % rows);
            list->ReportClick(0);
        } else if (!_stricmp("RiderLeft", event->controlName)) {
            UIListBox* list = static_cast<UIDropDownList*>(FindControl("DDLRiders", kControlDropDownList))->listPart;
            int rows = list->rowCount;
            list->SelectRow((list->GetSelectedRow() + rows - 1) % rows);
            list->ReportClick(0);
        } else if (!_stricmp("RiderRight", event->controlName)) {
            UIListBox* list = static_cast<UIDropDownList*>(FindControl("DDLRiders", kControlDropDownList))->listPart;
            int rows = list->rowCount;
            list->SelectRow((list->GetSelectedRow() + 1) % rows);
            list->ReportClick(0);
        } else if (!_stricmp("ButWrench", event->controlName)) {
            OptionsDlg* dialog = new(__FILE__, 0xb19) OptionsDlg;
            guiManager->ShowDialog(dialog, 0, 2, 0, parentDialog, 2, 0, 1);
        }
        break;
    case kDialogEditDone:
        if (!_stricmp("EditPlateNumber", event->controlName)) {
            static_cast<UIEditBox*>(event->control)->GetEditText(plate, 9);
            int number = atoi(plate);
            if (number < 100)
                number += 100;
            if (number >= 101) {
                if (number > 999)
                    number = 999;
            } else {
                number = 101;
            }
            g_TrackGame->mode.plateNumber = number;
            _itoa(number, plate, 10);
            static_cast<UIEditBox*>(event->control)->SetEditText(plate);
            PaintPlateNumber(number);
        }
        break;
    case kDialogEditChange:
        if (!_stricmp("EditPlateNumber", event->controlName)) {
            static_cast<UIEditBox*>(event->control)->GetEditText(typed, 9);
            int number = atoi(typed);
            if (number >= 100 && number <= 999) {
                PaintPlateNumber(number);
                g_TrackGame->mode.plateNumber = number;
            }
        }
        break;
    case kDialogClose:
        g_TrackGame->ui->HideScene();
        if (dialogBackground)
            dialogBackground->ReleaseRegion(previewRegion);
        ((RenderTarget*)renderContext)->SetCamera(0);
        break;
    }
}

// 0x004f8220: fills the bike and rider lists.
// Not exact (register choice: retail keeps the bike index in edi and KrustyUI
// in ebp; docs/SELECTGAMEPICPROCS.md).
void MPBikeRiderDlg::FillBikeRiderLists() {
    int bike = 0;
    int rider = 0;
    char text[0x80];
    MPBikeRiderDlg* self = this;
    UIListBox* list = static_cast<UIDropDownList*>(FindControl("DDLBikes", kControlDropDownList))->listPart;
    list->RemoveAllRows();
    for (int i = 0; i < g_TrackGame->ui->bikeCount; i++) {
        KrustyUIBikeRecord* entry = &g_TrackGame->ui->bikes[i];
        if (!entry->engineSizeSelectable) {
            int kind = g_TrackGame->ui->manufacturers[entry->manufacturer].availability;
            if (kind != 2 && kind != 3 && (kind != 10 || !(g_TrackGame->mode.bikeUnlockFlags & 1)))
                continue;
        }
        int flags = g_TrackGame->mode.lobbyPresetFlags;
        if (!flags) {
            sprintf(text, "%s %s", g_TrackGame->ui->manufacturers[entry->manufacturer].displayName,
                    entry->displayName);
            list->AddRow(text, i, flags);
        } else {
            if (entry->engineSizeSelectable)
                continue;
            int allowed = 0;
            int byModel = flags & 4;
            if (byModel) {
                int model = g_TrackGame->networkGameObject->bikeManufacturer;
                if ((model == entry->manufacturer || (!model && entry->manufacturer == 7)) &&
                    BikeClassOf(entry->engineSize) <= 2) {
                    allowed = 1;
                    if ((flags & 8) && i != g_TrackGame->mode.racerChoice.bikeIndex)
                        allowed = 0;
                }
            }
            if (!(flags & 8) && !byModel && BikeClassOf(entry->engineSize) <= 2)
                allowed = 1;
            if (!allowed)
                continue;
            sprintf(text, "%s %s", g_TrackGame->ui->manufacturers[entry->manufacturer].displayName,
                    entry->displayName);
            list->AddRow(text, i, 0);
        }
        if (g_TrackGame->mode.racerChoice.bikeIndex == i)
            bike = i;
    }
    if (bike)
        list->SelectRowByData(bike);
    else
        list->SelectRow(0);
    list->Sort(1);
    list = static_cast<UIDropDownList*>(self->FindControl("DDLRiders", kControlDropDownList))->listPart;
    list->RemoveAllRows();
    for (int j = 0; j < g_TrackGame->ui->riderCount; j++) {
        KrustyUIModelRecord* entry = &g_TrackGame->ui->riders[j];
        if (entry->availability == 2 || entry->availability == 3 || entry->uiModel) {
            list->AddRow(entry->displayName, j, 0);
            if (!strcmp(g_TrackGame->ui->riders[j].modelFile,
                        g_TrackGame->mode.racerChoice.riderName))
                rider = j;
        }
    }
    list->SelectRowByData(rider);
}

// 0x004f8570
void MPBikeRiderDlg::PaintPlateNumber(int number) {
    BikeNumberPainter painter(g_TrackGame->textureContext);
    for (int i = 0; i < g_TrackGame->ui->manufacturerCount; i++)
        painter.PaintNumber(
            reinterpret_cast<D3DIMSoultreeObject*>(g_TrackGame->ui->manufacturers[i].uiModel->modelNode), number);
}

// 0x004f8620
int MPBikeRiderDlg::OnNetworkMessage(int type, void* data, int from, int to, int flags) {
    if (type == DPSYS_HOST) {
        EnableLargestOpponent();
    } else if (from && type == kNetLobbySettings) {
        ApplyLargestOpponentClass();
        EnableLargestOpponent();
    }
    return 0;
}

// 0x004f8650
void MPBikeRiderDlg::ApplyLargestOpponentClass() {
    if (!g_TrackGame->network->isHost) {
        UIListBox* list = static_cast<UIDropDownList*>(FindControl("LargestOpponentDropDown", kControlDropDownList))->listPart;
        list->SelectRowByData(g_TrackGame->mode.raceSettings.maxBikeClass);
        if (BikeClassOf(((TrackGameGarageOptions*)g_TrackGame->mode.garageOptions)->engineSize) >
                g_TrackGame->mode.raceSettings.maxBikeClass &&
            g_LobbyLocalReady)
            static_cast<MultiPlayerDlg*>(parentDialog)->ReportReadyCleared(1);
    }
}

// 0x004f8700
void MPBikeRiderDlg::EnableLargestOpponent() {
    if (g_TrackGame->network->isHost) {
        FindControl("LargestOpponentDropDown", kControlAny)->SetEnabled(1);
        static_cast<UIDropDownList*>(FindControl("LargestOpponentDropDown", kControlDropDownList))->GetButtonPart()->Show(1, 1);
    } else {
        FindControl("LargestOpponentDropDown", kControlAny)->SetEnabled(0);
        static_cast<UIDropDownList*>(FindControl("LargestOpponentDropDown", kControlDropDownList))->GetButtonPart()->Show(0, 1);
    }
}

// 0x004f8780
int MPBikeRiderDlg::OnControlPress(ControlEvent* event, InputButtonState* entry) {
    if (event->kind == 1 && event->control == 0) {
        RECT area = previewArea;
        area.left += 0x32;
        area.top += 0x1e;
        area.right -= 0x32;
        area.bottom -= 0x1e;
        if (PtInRect(&area, guiUser->pointerDevice->pointerPosition)) {
            previewDragged = 1;
            previewDragging = 1;
        }
    }
    return UIDialog::OnControlPress(event, entry);
}


// 0x004f8820: as SPBikeRiderDlg slot 10 (dlgprocs.cpp 0x0044fae0).
// The (float) casts on the rotation angles emit nothing; without them each
// LookAt copy's `mov edi, esp` is scheduled early (1214/1268); docs/SELECTGAMEPICPROCS.md.
int MPBikeRiderDlg::Tick(float frameTime) {
    if (dialogBackground)
        dialogBackground->MarkAllDirty();
    Vector3 offset;
    Vector3 turned;
    GUIInputDevice* pointer = guiUser->pointerDevice;
    if (pointer && previewDragged && previewDragging) {
        float dx = (float)(pointer->pointerPosition.x - guiUser->pointerX);
        viewEye.y += (pointer->pointerPosition.y - guiUser->pointerY) * 0.1f;
        viewEye.y = __max(1.0f, __min(viewEye.y, 10.0f));
        offset = VectorDifference(viewEye, g_TrackGame->ui->garageFocus);
        D3DRMVectorRotate(&turned, &offset, (Vector3*)&kVec3YAxis, (float)(dx * 0.015707964f));
        float distance = viewDistance;
        turned *= distance;
        viewEye = VectorSum(turned, g_TrackGame->ui->garageFocus);
        g_TrackGame->ui->garageCamera->SetFrame(&viewEye, 0, 0, 0, 0);
        g_TrackGame->ui->garageCamera->LookAt(viewTarget);
        previewDragged = 1;
    } else if (!previewDragged) {
        offset = VectorDifference(viewEye, g_TrackGame->ui->garageFocus);
        D3DRMVectorRotate(&turned, &offset, (Vector3*)&kVec3YAxis, (float)(frameTime * 0.39269909f));
        turned *= viewDistance;
        viewEye = VectorSum(turned, g_TrackGame->ui->garageFocus);
        g_TrackGame->ui->garageCamera->SetFrame(&viewEye, 0, 0, 0, 0);
        g_TrackGame->ui->garageCamera->LookAt(viewTarget);
    }
    g_TrackGame->ui->riderPreview->AdvanceMotionInterpolated(frameTime, 0, 0);
    g_TrackGame->ui->garageCharacter->AdvanceMotionInterpolated(frameTime, 0, 0);
    if (idleMotionPlaying && rand() % 200 == 1) {
        UIListBox* bikes = static_cast<UIDropDownList*>(FindControl("DDLBikes", kControlDropDownList))->listPart;
        bikes->GetRowData(-1);
        switch (rand() % 3) {
        case 0:
            g_TrackGame->ui->riderPreview->SetMotionByName("LookLeftR");
            break;
        case 1:
            g_TrackGame->ui->riderPreview->SetMotionByName("LookRightR");
            break;
        case 2:
            g_TrackGame->ui->riderPreview->SetMotionByName("StretchR");
            break;
        }
        idleMotionPlaying = 0;
    }
    if (!idleMotionPlaying && g_TrackGame->ui->riderPreview->motionStopped) {
        UIListBox* bikes = static_cast<UIDropDownList*>(FindControl("DDLBikes", kControlDropDownList))->listPart;
        KrustyUI* ui = g_TrackGame->ui;
        KrustyUIModelRecord* model =
            &ui->manufacturers[ui->bikes[bikes->GetRowData(-1)].manufacturer];
        model->uiModel->SetMotionByName("WaitB");
        g_TrackGame->ui->riderPreview->SetMotionByName("WaitR");
        idleMotionPlaying = 1;
    }
    if (dialogBackground)
        dialogBackground->SetRegionRect(previewRegion, (CameraRect*)&previewArea);
    return UIDialog::Tick(frameTime);
}

// 0x004f8d20
void MPBikeRiderDlg::ApplyChosenBike() {
    char text[12];
    UIListBox* bikes = static_cast<UIDropDownList*>(FindControl("DDLBikes", kControlDropDownList))->listPart;
    KrustyUI* ui = g_TrackGame->ui;
    KrustyUIBikeRecord* bike = &ui->bikes[bikes->GetRowData(-1)];
    KrustyUIModelRecord* model = &ui->manufacturers[bike->manufacturer];
    int i;
    // Retail re-reads TrackGame's KrustyUI after each model is hidden.
    for (i = 0; i < ui->manufacturerCount; i++) {
        ui->manufacturers[i].uiModel->Disable();
        ui = g_TrackGame->ui;
    }
    model->uiModel->Enable();
    bikeChanged = 1;
    if (bike->engineSizeSelectable) {
        UIControl* engine = FindControl("DDLEngineSize", kControlAny);
        if (!engine->shown) {
            engine->Show(1, 1);
            FindControl("TxtEngineSize", kControlAny)->Show(1, 1);
            if (dialogBackground)
                dialogBackground->MarkAllDirty();
            if (g_LobbyLocalReady)
                engine->SetEnabled(0);
        }
    } else {
        UIControl* engine = FindControl("DDLEngineSize", kControlAny);
        if (engine->shown) {
            engine->Show(0, 1);
            FindControl("TxtEngineSize", kControlAny)->Show(0, 1);
            if (dialogBackground)
                dialogBackground->MarkAllDirty();
        }
    }
    g_TrackGame->mode.racerChoice.bikeIndex = bikes->GetRowData(-1);
    if (bike->engineSizeSelectable) {
        UIListBox* sizes = static_cast<UIDropDownList*>(FindControl("DDLEngineSize", kControlDropDownList))->listPart;
        int size = sizes->GetRowData(-1);
        UNKNOWN_GARAGE_SETTINGS->engineSize = g_BikeClassEngineSizes[size];
        UNKNOWN_GARAGE_SETTINGS->fourStroke = size == 2 || size == 4 ? 1 : 0;
        UNKNOWN_APPLY_BIKE_CLASS(size, i);
        g_TrackGame->ui->bikes[g_TrackGame->mode.racerChoice.bikeIndex]
            .engineSize = UNKNOWN_GARAGE_SETTINGS->engineSize;
        g_TrackGame->ui->bikes[g_TrackGame->mode.racerChoice.bikeIndex]
            .fourStroke = UNKNOWN_GARAGE_SETTINGS->fourStroke;
    } else {
        int row = bikes->GetRowData(-1);
        UNKNOWN_GARAGE_SETTINGS->engineSize = g_TrackGame->ui->bikes[row].engineSize;
        UNKNOWN_GARAGE_SETTINGS->fourStroke = g_TrackGame->ui->bikes[row].fourStroke;
        int bikeClass = BikeClassOf(UNKNOWN_GARAGE_SETTINGS->engineSize);
        UNKNOWN_APPLY_BIKE_CLASS(bikeClass, i);
    }
    UIEditBox* plate = static_cast<UIEditBox*>(FindControl("EditPlateNumber", kControlEditBox));
    if (g_TrackGame->mode.lobbyRank > 0 && g_TrackGame->mode.lobbyRank < 101) {
        g_TrackGame->mode.plateNumber = g_TrackGame->mode.lobbyRank;
        sprintf(text, "%d", g_TrackGame->mode.plateNumber);
    } else {
        _itoa(g_TrackGame->mode.plateNumber, text, 10);
    }
    plate->SetEditText(text);
}

// 0x004f91e0
void MPBikeRiderDlg::SyncValues(int apply) {
    if (!apply)
        return;
    {
        int length = strlen("");
        int count = length > 0x3f ? 0x3f : length;
        strncpy(g_TrackGame->mode.racerChoice.bikeModel, "", count);
        g_TrackGame->mode.racerChoice.bikeModel[count] = 0;
    }
    UIListBox* list = static_cast<UIDropDownList*>(FindControl("DDLBikes", kControlDropDownList))->listPart;
    int bike = list->GetRowData(-1);
    {
        KrustyUIBikeRecord* bikes = g_TrackGame->ui->bikes;
        char* name = g_TrackGame->ui->manufacturers[bikes[bike].manufacturer].modelFile;
        int length = strlen(name);
        int count = length > 0x3f ? 0x3f : length;
        strncpy(g_TrackGame->mode.racerChoice.bikeModel, name, count);
        g_TrackGame->mode.racerChoice.bikeModel[count] = 0;
    }
    {
        char* name = g_TrackGame->ui->bikes[bike].texture;
        int length = strlen(name);
        int count = length > 0x3f ? 0x3f : length;
        strncpy(g_TrackGame->mode.racerChoice.bikeName, name, count);
        g_TrackGame->mode.racerChoice.bikeName[count] = 0;
    }
    {
        int length = strlen("");
        int count = length > 0x3f ? 0x3f : length;
        strncpy(g_TrackGame->mode.racerChoice.riderName, "", count);
        g_TrackGame->mode.racerChoice.riderName[count] = 0;
    }
    list = static_cast<UIDropDownList*>(FindControl("DDLRiders", kControlDropDownList))->listPart;
    int rider = list->GetRowData(-1);
    {
        char* name = g_TrackGame->ui->riders[rider].modelFile;
        int length = strlen(name);
        int count = length > 0x3f ? 0x3f : length;
        strncpy(g_TrackGame->mode.racerChoice.riderName, name, count);
        g_TrackGame->mode.racerChoice.riderName[count] = 0;
    }
}

// 0x004f93c0
void MPOptionsDlg::HandleEvent(DialogEvent* event) {
    char text[0x80];
    switch (event->kind) {
    case kDialogCommand:
        if (!_stricmp("ChkRecordRace", event->controlName))
            event->control->SyncBoundValue(1);
        break;
    case kDialogInit: {
        FindControl("FastFinishesCheckBox", kControlAny)->BindValue(&g_TrackGame->mode.raceSettings.shortTimeLimit);
        FindControl("ChkTreeCollision", kControlAny)->BindValue(&g_TrackGame->mode.raceSettings.treeCollision);
        FindControl("ChkRiderCollision", kControlAny)->BindValue(&g_TrackGame->mode.raceSettings.riderCollision);
        FindControl("RadLODEasy", kControlAny)->BindValue(&g_TrackGame->mode.difficulty);
        FindControl("ChkRecordRace", kControlAny)->Show(0, 1);
        static_cast<UIEditBox*>(FindControl("EditMaxAIBikes", kControlEditBox))->SetAcceptedCharacters("0123456789");
        UIEditBox* edit = static_cast<UIEditBox*>(FindControl("EditMaxAIBikes", kControlEditBox));
        edit->SetEditText(_itoa(g_TrackGame->mode.maxAIBikes, text, 10));
        UpdateBoundValues(0);
        EnableHostOptions();
        break;
    }
    case kDialogClose:
    {
        UIEditBox* edit = static_cast<UIEditBox*>(FindControl("EditMaxAIBikes", kControlEditBox));
        g_TrackGame->mode.maxAIBikes = atoi(edit->GetEditText(text, 0x80));
    }
        break;
    }
}

// 0x004f9570
int MPOptionsDlg::OnNetworkMessage(int type, void* data, int from, int to, int flags) {
    if (from && type == kNetLobbySettings) {
        RefreshValues();
        EnableHostOptions();
    }
    return 0;
}

// 0x00464e80: the shared empty body.
void MPOptionsDlg::SyncValues(int) {
}

// 0x004f95a0
void MPOptionsDlg::RefreshValues() {
    UpdateBoundValues(0);
}

// 0x004f95b0
void MPOptionsDlg::EnableHostOptions() {
    EnableGroup(0x3f3, g_TrackGame->network->isHost &&
                                     !g_TrackGame->mode.lobbyPresetFlags);
    if (g_TrackGame->mode.raceSettings.eventType == kEventTag)
        FindControl("ChkRecordRace", kControlAny)->SetEnabled(0);
    else
        FindControl("ChkRecordRace", kControlAny)->SetEnabled(1);
}

// Retail's MPBikeRiderDlg vtable
// points at bodies it shares with SPBikeRiderDlg and PCCentralBikeRiderDlg
// (see SelectGamePicProcs.h). The source is the same as theirs.

// 0x0044fab0 (folded with SPBikeRiderDlg::OnControlRelease)
int MPBikeRiderDlg::OnControlRelease(ControlEvent* event, InputButtonState* entry) {
    if (event->kind == 1 && event->control == 0)
        previewDragging = 0;
    return UIDialog::OnControlRelease(event, entry);
}

// 0x004500d0 (folded with SPBikeRiderDlg::ApplyChosenRider): marks the
// rider as changed.
void MPBikeRiderDlg::ApplyChosenRider() {
    riderChanged = 1;
}

// 0x004d72a0 (folded with PCCentralBikeRiderDlg::MarkPendingRelease)
void MPBikeRiderDlg::MarkPendingRelease()
{
    g_TrackGame->ui->HideScene();
    UIDialog::MarkPendingRelease();
}

// The material replacement below consumes the canonical model declaration.
#include "D3DIMSoulTree.h"

// 0x004d77d0 (folded with PCCentralBikeRiderDlg::RenderPre3D)
int MPBikeRiderDlg::RenderPre3D()
{
    if (bikeChanged) {
        UIListBox* list = static_cast<UIDropDownList*>(FindControl("DDLBikes", kControlDropDownList))->listPart;
        KrustyUI* ui = g_TrackGame->ui;
        int bike = list->GetRowData(-1);
        KrustyUIBikeRecord* entry = &ui->bikes[bike];
        reinterpret_cast<D3DIMSoultreeObject*>(ui->manufacturers[entry->manufacturer].uiModel->modelNode)
            ->ReplaceMaterialTexture(0, entry->texture, reinterpret_cast<TextureContext*>(&g_TrackGame->textureContext));
        bikeChanged = 0;
    }
    if (riderChanged) {
        UIListBox* list = static_cast<UIDropDownList*>(FindControl("DDLRiders", kControlDropDownList))->listPart;
        KrustyUI* ui = g_TrackGame->ui;
        KrustyUIModelRecord* rider = &ui->riders[list->GetRowData(-1)];
        reinterpret_cast<D3DIMSoultreeObject*>(ui->riderPreview->modelNode)
            ->ReplaceMaterialTexture(0, rider->modelFile, reinterpret_cast<TextureContext*>(&g_TrackGame->textureContext));
        riderChanged = 0;
    }
    return UIDialog::RenderPre3D();
}
