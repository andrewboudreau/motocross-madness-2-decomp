// SelectGamePicProcs.cpp
//
// The multiplayer lobby: MultiPlayerDlg with its Event, Bike & Rider and
// Options pages, the lobby's network messages, the racer slots and the
// starting grid.
#include "GUIManagerCore.h"

#include "SelectGamePicProcs.h"
#include "D3DIMSoultreeCharacter.h"

#include "DialogEventKind.h"
#include "UIControlType.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "BackgroundImage.h"
#include "Camera.h"
#include "DebugAlloc.h"
#include "DlgProcs.h" // MainDlg, built inline by OnNetworkMessage
#include "EventManager.h"
#include "FastMath.h"
#include "MatrixUtil.h"
#include "Net.h"
#include "TextureMap.h"
#include "Track.h"
#include "TrackGame.h"
#include "DirectPlayMessages.h"   // DPMsgDestroyPlayerOrGroup
#include "TrackOverlay.h"   // ChatMessage (0x85)
#include "RaceMode.h"
#include "NetMessageType.h"

// A truncating copy into a `size`-byte buffer (as in dlgprocs.cpp).
#define COPY_TEXT(dest, source, size)                              \
    {                                                              \
        int length = strlen(source);                               \
        int copied = length > (size) - 1 ? (size) - 1 : length;    \
        strncpy(dest, source, copied);                             \
        (dest)[copied] = 0;                                        \
    }

// The four vector constants many files declare.
static const Vector3 kVec3Zero = Vector3(0.0f, 0.0f, 0.0f);
static const Vector3 kVec3XAxis = Vector3(1.0f, 0.0f, 0.0f);
static const Vector3 kVec3YAxis = Vector3(0.0f, 1.0f, 0.0f);
static const Vector3 kVec3ZAxis = Vector3(0.0f, 0.0f, 1.0f);

// The seven remote players' records.
PlayerInfoType g_LobbyRemotePlayers[7];

// d3drm.dll's D3DRMVectorRotate (declared as in FollowCamera.h): rotates
// `vector` about `axis` by `theta`.
extern "C" Vector3* __stdcall D3DRMVectorRotate(Vector3* result, Vector3* vector, Vector3* axis,
                                                float theta);

// Inline vector helpers of the bike views (as in dlgprocs.cpp).
static inline Vector3 VectorDifference(const Vector3& a, const Vector3& b)
{
    return Vector3(a.x - b.x, a.y - b.y, a.z - b.z);
}

static inline Vector3 VectorSum(const Vector3& a, const Vector3& b)
{
    return Vector3(a.x + b.x, a.y + b.y, a.z + b.z);
}

// The bike view's length; a unit vector skips the square root.
//! codegen: the squares summed one statement at a time -> SELECTGAMEPICPROCS.md#vectorlength
static inline float VectorLength(const Vector3& v)
{
    float lengthSquared = v.x * v.x;
    lengthSquared += v.y * v.y;
    lengthSquared += v.z * v.z;
    if (lengthSquared == 1.0f)
        return 1.0f;
    return FastSqrt(lengthSquared);
}

static inline Vector3& operator*=(Vector3& v, float scale)
{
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

// A player's state (type 2); OnNetworkMessage stores it in the sender's
// racer slot.
struct PlayerStateMessage {
    unsigned char type;                       // SendRaw writes the type byte here
    unsigned char ready;                      // ready
    char bikeName[0x40];                      // bike name
    char bikeModelName[0x40];                 // bike model name
    char riderName[0x40];                     // rider name
    unsigned char bikeIndex;                  // the racer's bikeIndex
    unsigned char requestedRacers;            // requested racers
    int sendTime;                             // send time
    int engineSize;                           // engine size
    unsigned char fourStroke;                 // four-stroke
    unsigned char hasMprSkin;                 // the racer's hasMprSkin
    int plateNumber;                          // plate number
};

// The player removal message (type 0x8e).
struct RemovePlayerMessage {
    int header;                               // SendRaw writes the type byte and the sequence number here
    int playerId;                             // player id
};

// A racer's random grid key (SendStartMessage sorts them).
struct GridDrawKey {
    int playerId;                             // player id
    float key;                                // random key
    char racerIndex;                          // racer index
};

// The lobby start message (type 0x83): the race settings and the racers.
struct LobbyStartMessage {
    int header;                               // SendRaw writes the type byte and the sequence number here
    short start;                              // start
    RaceSettings raceSettings; // the race settings
    int difficulty;                           // the game's difficulty
    int plateNumbers[8];                      // per racer: plate number
    char playerNames[8][0x10];                // name
    char bikeModelNames[8][0x40];             // bike model name
    char bikeNames[8][0x40];                  // bike name
    char riderNames[8][0x40];                 // rider name
    int engineSizes[8];                       // engine size
    int fourStrokes[8];                       // four-stroke
};

int FillFileList(DirectoryList* directories, const char* directory, const char* pattern, const char* kind,
                 int largePictures, const char* picture, const char* listName, char* name, int* value,
                 UIDialog* dialog, int b, int append)
{
    char first[260];
    char second[260];
    char fallback[260];
    char selected[260];
    char found[260];
    char path[260];
    char file[260];
    char entry[260];
    char text[64];
    UIListBox* list = NULL;
    int index = 0;
    if (!dialog)
        dialog = LpGame->ui->gui->FindInputDialog();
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
        LpGame->ui->ClearEntries();
    COPY_TEXT(selected, name, 260);
    strcpy(name, "");
    if (value)
        *value = 0;
    sprintf(first, "%s\\%s", LpGame->mode.installDirectory, directory);
    sprintf(second, "%s\\%s", LpGame->mode.cdDataDirectory, directory);
    ((CombinedDirectoryList*)directories)->SetDirectories(first, second);
    directories->SetPattern(pattern, 1);
    directories->Scan();
    if (!directories->GetCount())
        return 1;
    if (largePictures) {
        sprintf(path, "%s\\%s", "ui", "unart.tga");
        LpGame->FindDataFile(path, fallback);
    } else {
        sprintf(path, "%s\\%s", "ui", "unarts.tga");
        LpGame->FindDataFile(path, fallback);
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
                if (!_stricmp(entry, LpGame->mode.bonusTrackNames[i])) {
                    if (!LpGame->mode.bonusTrackUnlocked[i])
                        goto next;
                    break;
                }
            }
            LpGame->mode.FindFileDirectory((int)directory, entry, kind, found);
            LpGame->sceneObject->SetSceneDirectory(found);
            series = LpGame->mode.GetSelectedSeries();
            if (_strnicmp(entry, "Quarry01.env", strlen(entry)) && _strnicmp(entry, "Nat04.env", strlen(entry)))
                series = -1;
            if (LpGame->mode.raceSettings.eventType != kEventBaja &&
                LpGame->mode.raceSettings.eventType != kEventEnduro) {
                LpGame->sceneObject->ReadSceneName(text, entry, 0, "scn", &x, &y);
                int row;
                if (LpGame->LpNetworkInterface && LpGame->LpNetworkInterface->isHost)
                    row = LpGame->ui->AddEntry(index, 0, series, entry, x, y);
                else
                    row = LpGame->ui->AddEntry(index, 0, series, entry, 0, 0);
                if (LpGame->mode.GetSelectedSeries() == 1 ||
                    LpGame->mode.GetSelectedSeries() == 5) {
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
                if (LpGame->sceneObject->OpenArchiveFile(stream, path, "rb", (int)file))
                    pictures->AddImageFileRow(file, row, 1, 0);
                else if (LpGame->FindDataFile(path, found))
                    pictures->AddImageFileRow(found, row, 0, 0);
                else
                    pictures->AddImageFileRow(fallback, row, 0, 0);
                if (!_stricmp("no name", text))
                    LpGame->LoadResourceString(0x143b, text, 128);
                list->AddRow(text, row, 0);
            } else {
                LpGame->sceneObject->ReadSceneName(text, entry, 1, "scn", NULL, NULL);
                int count = LpGame->sceneObject->waypointRaceCount;
                for (int scene = 1; scene <= count; scene++) {
                    LpGame->sceneObject->ReadSceneName(text, entry, scene, "scn", &x, &y);
                    int row;
                    if (LpGame->LpNetworkInterface && LpGame->LpNetworkInterface->isHost)
                        row = LpGame->ui->AddEntry(index, scene, series, entry, x, y);
                    else
                        row = LpGame->ui->AddEntry(index, scene, series, entry, 0, 0);
                    if (largePictures)
                        sprintf(file, "%s%02d.tga", entry, scene);
                    else
                        sprintf(file, "%s%02ds.tga", entry, scene);
                    sprintf(path, "%s\\%s", directory, file);
                    if (LpGame->sceneObject->OpenArchiveFile(stream, path, "rb", (int)file))
                        pictures->AddImageFileRow(file, row, 1, 0);
                    else if (LpGame->FindDataFile(path, found))
                        pictures->AddImageFileRow(found, row, 0, 0);
                    else
                        pictures->AddImageFileRow(fallback, row, 0, 0);
                    if (!_stricmp("no name", text))
                        LpGame->LoadResourceString(0x143b, text, 128);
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
        LpGame->sceneObject->SelectScene(selected, "scn", 0);
        if (LpGame->sceneObject->sceneNamed) {
            LpGame->sceneObject->ReadCurrentSceneName(text, LpGame->sceneObject->sceneFile, b);
            list->SelectRowByText(text);
            int row = list->GetSelectedRow();
            if (value)
                *value = row;
        }
    }
    int row = list->GetRowData(-1);
    directories->Scan();
    directories->GetEntryStem(LpGame->ui->entries[row].directoryIndex, name);
    delete stream;
    return 1;
}

// qsort order of the grid entries, by the points, largest first.
int CompareGridEntries(const void* a, const void* b)
{
    unsigned char x = ((const GridEntry*)a)->points;
    unsigned char y = ((const GridEntry*)b)->points;
    if (x > y)
        return -1;
    return x != y;
}

// qsort order of the grid draws, by the key, largest first.
int CompareGridDraws(const void* a, const void* b)
{
    const GridDrawKey* x = (const GridDrawKey*)a;
    const GridDrawKey* y = (const GridDrawKey*)b;
    if (x->key > y->key)
        return -1;
    if (x->key == y->key)
        return 0;
    return 1;
}

void MultiPlayerDlg::FillRacerSlots()
{
    int player = LpGame->LpNetworkInterface->localPlayer;
    LpGame->playerCount = LpGame->mode.raceSettings.networkPlayerCount;
    LpGame->networkAiRacerCount = LpGame->mode.raceSettings.multiplayerAiRacerCount;
    LpGame->mode.racerCount = LpGame->networkAiRacerCount + LpGame->playerCount;
    for (int i = 0; i < LpGame->playerCount - 1; i++) {
        LpGame->mode.racers[i + 1].networkPlayerId = g_LobbyRemotePlayers[i].id;
        LpGame->mode.racers[i + 1].racerIndex = 0;
        int length = strlen(g_LobbyRemotePlayers[i].name);
        int count = min(0xf, length);
        strncpy(LpGame->mode.racers[i + 1].playerName, g_LobbyRemotePlayers[i].name, count);
        LpGame->mode.racers[i + 1].playerName[count] = 0;
    }
    LpGame->mode.racers[0].networkPlayerId = player;
    {
        int length = strlen(LpGame->mode.profileName);
        int count = min(0xf, length);
        strncpy(LpGame->mode.racers[0].playerName, LpGame->mode.profileName, count);
        LpGame->mode.racers[0].playerName[count] = 0;
    }
    LpGame->mode.racers[0].racerIndex = 0;
    LpGame->mode.racers[0].SetBikeAndRiderNames(
        LpGame->mode.racerChoice.bikeModel, LpGame->mode.racerChoice.bikeName,
        LpGame->mode.racerChoice.riderName);
    LpGame->mode.racers[0].bikeIndex =
        LpGame->mode.racerChoice.bikeIndex;
    if (LpGame->mode.lobbyRank > 0 && LpGame->mode.lobbyRank < 0x65)
        LpGame->mode.plateNumber = LpGame->mode.lobbyRank;
    LpGame->mode.racers[0].plateNumber = LpGame->mode.plateNumber;
    int racer = g_LobbyRemotePlayerCount + 1;
    for (int j = 0; j < 8; j++) {
        for (int k = 0; k < lobbySlots.slots[j].grantedRacers; k++) {
            LpGame->mode.racers[racer].networkPlayerId = lobbySlots.slots[j].playerId;
            LpGame->mode.racers[racer].racerIndex = racer;
            racer++;
        }
        if (lobbySlots.slots[j].playerId == player)
            LpGame->mode.raceSettings.aiRacerCount = lobbySlots.slots[j].grantedRacers;
    }
    LpGame->LpNetworkInterface->SetSessionJoinable(0);
    if (LpGame->ui->gui) {
        if (LpGame->mode.saveReplay) {
            if (LpGame->mode.raceSettings.eventType != kEventTag) {
                LpGame->useReplayTape = 1;
                LpGame->playingReplay = 0;
            } else {
                LpGame->mode.saveReplay = 0;
            }
        }
        LeaveMenusForRace();
        MarkPendingRelease();
    }
}

// A random value in [0, 1) (as in krustyui.cpp).
static inline float RandomUnit()
{
    return (float)(rand() * (1.0f / 32768));
}

// Sends the lobby start message; with `start` it first draws
// the AI racers and the starting grid.
//! nonmatching -> SELECTGAMEPICPROCS.md#multiplayerdlgsendstartmessage
void MultiPlayerDlg::SendStartMessage(short start)
{
    int i;
    LpGame->mode.raceSettings.networkPlayerCount = g_LobbyRemotePlayerCount + 1;
    LpGame->playerCount = LpGame->mode.raceSettings.networkPlayerCount;
    LpGame->networkAiRacerCount = LpGame->mode.raceSettings.multiplayerAiRacerCount;
    LpGame->mode.racerCount = LpGame->networkAiRacerCount + LpGame->playerCount;
    int total = LpGame->mode.racerCount;
    LpGame->mode.maxOpponents =
        lobbySlots.GrantRacers(g_LobbyRemotePlayerCount + 1, LpGame->mode.raceSettings.multiplayerAiRacerCount);
    if (LpGame->mode.maxOpponents < LpGame->mode.raceSettings.multiplayerAiRacerCount)
        LpGame->mode.raceSettings.multiplayerAiRacerCount = LpGame->mode.maxOpponents;
    if (start) {
        int* bikes = (int*)DebugCalloc(total, 4, __FILE__, 500);
        int* riders = (int*)DebugCalloc(total, 4, __FILE__, 501);
        const char** names = (const char**)DebugMalloc(total * 4, __FILE__, 502);
        LpGame->ui->PickRandomRacers(bikes, total, riders);
        LpGame->ui->MakeRandomNames(names, total);
        for (i = 0; i < LpGame->playerCount - 1; i++) {
            LpGame->mode.racers[i + 1].networkPlayerId = g_LobbyRemotePlayers[i].id;
            LpGame->mode.racers[i + 1].racerIndex = 0;
        }
        LpGame->mode.racers[0].networkPlayerId = LpGame->LpNetworkInterface->localPlayer;
        LpGame->mode.racers[0].racerIndex = 0;
        int racer = g_LobbyRemotePlayerCount + 1;
        for (int j = 0; j < 8; j++) {
            for (int k = 0; k < lobbySlots.slots[j].grantedRacers; k++) {
                LpGame->mode.racers[racer].networkPlayerId = lobbySlots.slots[j].playerId;
                LpGame->mode.racers[racer].racerIndex = racer;
                COPY_TEXT(LpGame->mode.racers[racer].playerName, names[racer], 0x10);
                LpGame->mode.racers[racer].plateNumber = 100 - (int)(RandomUnit() * -899.0f);
                COPY_TEXT(LpGame->mode.racers[racer].bikeModelName,
                          LpGame->ui->manufacturers
                              [LpGame->ui->bikes[bikes[racer]].manufacturer]
                                  .modelFile,
                          0x40);
                COPY_TEXT(LpGame->mode.racers[racer].bikeName,
                          LpGame->ui->bikes[bikes[racer]].texture, 0x40);
                COPY_TEXT(LpGame->mode.racers[racer].riderName,
                          LpGame->ui->riders[riders[racer]].modelFile, 0x40);
                LpGame->mode.racers[racer].engineSize =
                    LpGame->ui->bikes[bikes[racer]].engineSize;
                LpGame->mode.racers[racer].fourStroke =
                    LpGame->ui->bikes[bikes[racer]].fourStroke;
                racer++;
            }
        }
        LpGame->mode.ResetSettingsEntries();
        if (LpGame->mode.raceSettings.raceMode == kRaceModeTournament && LpGame->eventManager->racesRun > 0) {
            // By the championship points.
            for (i = 0; i < racer; i++) {
                GridEntry entry;
                entry.playerId = LpGame->mode.racers[i].networkPlayerId;
                entry.points = LpGame->eventManager->results[i].points;
                entry.racerIndex = LpGame->mode.racers[i].racerIndex;
                LpGame->mode.raceSettings.gridOrder[i] = entry;
            }
            qsort(LpGame->mode.raceSettings.gridOrder, racer, sizeof(GridEntry),
                  CompareGridEntries);
        } else {
            // At random.
            GridDrawKey draws[8];
            for (i = 0; i < racer; i++) {
                GridDrawKey draw;
                draw.key = RandomUnit() * 10.0f;
                draw.playerId = LpGame->mode.racers[i].networkPlayerId;
                draw.racerIndex = LpGame->mode.racers[i].racerIndex;
                draws[i] = draw;
            }
            qsort(draws, racer, sizeof(GridDrawKey), CompareGridDraws);
            for (i = 0; i < racer; i++) {
                GridEntry entry;
                entry.playerId = draws[i].playerId;
                entry.racerIndex = draws[i].racerIndex;
                LpGame->mode.raceSettings.gridOrder[i] = entry;
            }
        }
        // bikes and riders are never freed.
        if (names)
            DebugFree(names, __FILE__, 574);
    }
    LobbyStartMessage message;
    message.start = start;
    message.raceSettings = LpGame->mode.raceSettings;
    message.difficulty = LpGame->mode.difficulty;
    memcpy(message.raceSettings.lobbySlots, lobbySlots.slots, sizeof(lobbySlots.slots));
    if (start) {
        char name[0x80];
        message.plateNumbers[0] = LpGame->mode.plateNumber;
        LpGame->LpNetworkInterface->GetPlayerName(LpGame->LpNetworkInterface->localPlayer, name);
        strcpy(message.playerNames[0], name);
        int humans = g_LobbyRemotePlayerCount + 1;
        for (i = 1; i < humans; i++) {
            message.plateNumbers[i] = LpGame->mode.racers[i].plateNumber;
            strcpy(message.playerNames[i], LpGame->mode.racers[i].playerName);
        }
        for (i = humans; i < total; i++) {
            message.plateNumbers[i] = LpGame->mode.racers[i].plateNumber;
            strcpy(message.playerNames[i], LpGame->mode.racers[i].playerName);
            strcpy(message.bikeModelNames[i], LpGame->mode.racers[i].bikeModelName);
            strcpy(message.bikeNames[i], LpGame->mode.racers[i].bikeName);
            strcpy(message.riderNames[i], LpGame->mode.racers[i].riderName);
            message.engineSizes[i] = LpGame->mode.racers[i].engineSize;
            message.fourStrokes[i] = LpGame->mode.racers[i].fourStroke;
        }
    }
    LpGame->LpNetworkInterface->Send(kNetLobbyStart, &message, sizeof(message), LpGame->LpNetworkInterface->localPlayer, 0);
    if (start)
        FillRacerSlots();
}

// SendSettings sends the lobby settings only when the incremented counter
// reaches 2, then clears it. HandleEvent sets it to 2 as it resets the
// network race, so the next call sends.
static int s_settingsSendCounter = 2;

void MultiPlayerDlg::SendSettings()
{
    LobbySlotTable* slots = &lobbySlots;
    LpGame->mode.maxOpponents = slots->GrantRacers(g_LobbyRemotePlayerCount + 1, LpGame->mode.raceSettings.multiplayerAiRacerCount);
    if (LpGame->mode.maxOpponents < LpGame->mode.raceSettings.multiplayerAiRacerCount)
        LpGame->mode.raceSettings.multiplayerAiRacerCount = LpGame->mode.maxOpponents;
    if (eventPage) {
        UIListBox* list = static_cast<UIListBox*>(eventPage->FindControl("OpponentsListBox", kControlAny));
        if (list && list->rowCount - 1 != LpGame->mode.maxOpponents) {
            int selection = list->GetSelectedRow();
            list->RemoveAllRows();
            for (int i = 0; i <= LpGame->mode.maxOpponents; i++) {
                char text[0x80];
                sprintf(text, "%d", i);
                list->AddRow(text, i, 0);
            }
            if (LpGame->mode.maxOpponents < selection)
                list->SelectRow(LpGame->mode.maxOpponents);
            else
                list->SelectRow(selection);
        }
    }
    if (++s_settingsSendCounter >= 2) {
        LpGame->mode.raceSettings.networkPlayerCount = g_LobbyRemotePlayerCount + 1;
        LpGame->playerCount = LpGame->mode.raceSettings.networkPlayerCount;
        LpGame->networkAiRacerCount = LpGame->mode.raceSettings.multiplayerAiRacerCount;
        LpGame->mode.racerCount = LpGame->networkAiRacerCount + LpGame->playerCount;
        if (eventPage)
            eventPage->UpdateBoundValues(1);
        if (optionsPage)
            optionsPage->UpdateBoundValues(1);
        TrackGame* game = LpGame;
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
        LpGame->LpNetworkInterface->Send(kNetLobbySettings, &message, sizeof(message),
                                                                   LpGame->LpNetworkInterface->localPlayer, 0);
        s_settingsSendCounter = 0;
    }
}

int MultiPlayerDlg::CreateLobbyPlayer()
{
    UIControl* button = FindControl("ButRdyUser", kControlButton);
    button->SetFontColor(0x808080);
    return LpGame->LpNetworkInterface->CreateLocalPlayer(LpGame->mode.profileName) != 0;
}

LobbySlotTable::LobbySlotTable()
{
    for (int i = 0; i < 8; i++) {
        slots[i].playerId = 0;
        slots[i].requestedRacers = 0;
        slots[i].grantedRacers = 0;
    }
}

void LobbySlotTable::SetSlot(int id, int value)
{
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

void LobbySlotTable::FreeSlot(int id)
{
    for (int i = 0; i < 8; i++) {
        if (slots[i].playerId == id) {
            slots[i].playerId = 0;
            slots[i].requestedRacers = 0;
            slots[i].grantedRacers = 0;
            return;
        }
    }
}

// qsort order, by the request, smallest first.
static int CompareRequestedRacers(const void* a, const void* b)
{
    int x = ((const LobbySlot*)a)->requestedRacers;
    int y = ((const LobbySlot*)b)->requestedRacers;
    if (x < y)
        return -1;
    return x != y;
}

// Grants the first `count` slots up to `limit` racers in
// turn; returns the requested total, at most 8 - `count`.
int LobbySlotTable::GrantRacers(int count, int limit)
{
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

void FillTrackList(int largePictures, const char* picture, const char* listName, int* value, UIDialog* dialog, int append)
{
    char name[0x80];
    if (!dialog)
        dialog = LpGame->ui->gui->FindInputDialog();
    name[0] = 0;
    switch (LpGame->mode.raceSettings.eventType) {
    case kEventSupercross:
        FillFileList(LpGame->mode.trackDirectoryList, "Teraform\\SX", "*.env", "env", largePictures, picture,
                     listName, name, value, dialog, 0, 0);
        break;
    case kEventBaja:
        FillFileList(LpGame->mode.trackDirectoryList, "Teraform\\Baja", "*.env", "env", largePictures, picture,
                     listName, name, value, dialog, LpGame->mode.trackIndices[1], 0);
        break;
    case kEventEnduro:
        FillFileList(LpGame->mode.trackDirectoryList, "Teraform\\Enduro", "*.env", "env", largePictures, picture,
                     listName, name, value, dialog, LpGame->mode.trackIndices[5], 0);
        break;
    case kEventStunt:
    case kEventTag:
        FillFileList(LpGame->mode.trackDirectoryList, (const char*)LpGame->mode.currentSeriesDirectory,
                     "*.env", "env", largePictures, picture, listName, name, value, dialog, 0, append);
        break;
    case kEventNationals:
        FillFileList(LpGame->mode.trackDirectoryList, "Teraform\\National", "*.env", "env", largePictures, picture,
                     listName, name, value, dialog, 0, 0);
        break;
    }
}

// Enables the controls for the ready state.
void MultiPlayerDlg::EnableReadyControls()
{
    if (LpGame->LpNetworkInterface->isHost) {
        if (eventPage)
            eventPage->EnableChangeableControls();
        if (!strcmp(LpGame->mode.raceSettings.trackName, ""))
            EnableGroup(0x514, 1);
        EnableGroup(0x3e8, 1);
    } else {
        if (BikeClassOf(((TrackGameGarageOptions*)LpGame->mode.garageOptions)->engineSize) >
                LpGame->mode.raceSettings.maxBikeClass &&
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
            if (LpGame->LpNetworkInterface->isHost) {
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
            if (LpGame->LpNetworkInterface->isHost) {
                bikeRiderPage->FindControl("LargestOpponentDropDown", kControlAny)->SetEnabled(1);
                static_cast<UIDropDownList*>(bikeRiderPage->FindControl("LargestOpponentDropDown", kControlAny))->GetButtonPart()
                    ->Show(1, 1);
            }
        }
    }
}

void MultiPlayerDlg::ResetReadyButtons()
{
    char text[0x80];
    char name[0x80];
    if (LpGame->LpNetworkInterface->isHost) {
        ShowGroup(0x514, 1);
        FindControl("Start", kControlAny)->SetEnabled(1);
    } else {
        ShowGroup(0x514, 0);
    }
    EnableReadyControls();
    LpGame->LoadResourceString(0x610, text, 0x80);
    UIControl* button = FindControl("ButRdyUser", kControlButton);
    button->SetText(text);
    if (LpGame->LpNetworkInterface->isHost)
        LpGame->LoadResourceString(0x925, text, 0x80);
    for (int i = 0; i < 7; i++) {
        sprintf(name, "ButRdyPlayer%d", i + 2);
        button = FindControl(name, kControlButton);
        button->SetText(text);
    }
}

// Adds a chat line to "ListChat"; -1 is a system message.
//! retail-quirk: a system message goes through the colour pass too -> SELECTGAMEPICPROCS.md#multiplayerdlgaddchatline
void MultiPlayerDlg::AddChatLine(int player, const char* text)
{
    char line[0x60];
    char name[0x80];
    char system[0x80];
    UIListBox* list = static_cast<UIListBox*>(FindControl("ListChat", kControlListBox));
    if (!list)
        return;
    if (player != -1 && !LpGame->LpNetworkInterface->GetPlayerName(player, name))
        return;
    if (player == -1) {
        LpGame->LoadResourceString(0x14ba, system, 0x80);
        if (!LpGame->imeLibrary)
            sprintf(line, "~5%s: %s", system, text);
        else
            sprintf(line, "%s: %s", system, text);
    } else {
        sprintf(line, "%s: %s", name, text);
    }
    if (!LpGame->imeLibrary) {
        if (LpGame->LpNetworkInterface->localPlayer == player) {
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

void MultiPlayerDlg::SendChatLine()
{
    ChatMessage message;
    UIEditBox* edit = static_cast<UIEditBox*>(FindControl("EditChat", kControlEditBox));
    int length = strlen("");
    int count = min(0x49, length);
    strncpy(message.text, "", count);
    message.text[count] = 0;
    edit->GetEditText(message.text, 0x4a);
    if (strcmp(message.text, "")) {
        NetworkInterface* network = LpGame->LpNetworkInterface;
        int player = network->localPlayer;
        network->Send(kNetChat, &message, 0x4e, player, 0);
        edit->SetEditText("");
        AddChatLine(player, message.text);
    }
    guiUser->RequestFocus(edit, NULL, 0);
}

void MultiPlayerDlg::SendSystemChatLine(const char* text)
{
    ChatMessage message;
    int length = strlen(text);
    int count = min(0x49, length);
    strncpy(message.text, text, count);
    message.text[count] = 0;
    LpGame->LpNetworkInterface->Send(
        kNetSystemChat, &message, 0x4e, LpGame->LpNetworkInterface->localPlayer, 0);
    AddChatLine(-1, message.text);
    guiUser->RequestFocus(FindControl("EditChat", kControlEditBox), NULL, 0);
}

void MultiPlayerDlg::RemoveLobbyPlayer(int index)
{
    int player = g_LobbyRemotePlayers[index].id;
    if (player && player != LpGame->LpNetworkInterface->localPlayer) {
        RemovePlayerMessage message;
        NetworkInterface* network = LpGame->LpNetworkInterface;
        message.playerId = player;
        network->Send(kNetRemovePlayer, &message, sizeof(message), network->localPlayer, player);
        lobbySlots.FreeSlot(message.playerId);
    }
}

// The lobby's network messages.
//! retail-quirk: the player-state loop reads eight records, one past the array -> SELECTGAMEPICPROCS.md#multiplayerdlgonnetworkmessage
int MultiPlayerDlg::OnNetworkMessage(int type, void* data, int from, int to, int flags)
{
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
                        LpGame->LoadResourceString(0x14d5, text, 0x80);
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
            LpGame->mode.racers[i + 1].networkPlayerId = g_LobbyRemotePlayers[i].id;
            LpGame->mode.racers[i + 1].racerIndex = 0;
            COPY_TEXT(LpGame->mode.racers[i + 1].playerName, g_LobbyRemotePlayers[i].name, 0x10);
            LpGame->mode.racers[i + 1].SetBikeAndRiderNames(state->bikeModelName, state->bikeName,
                                                                                 state->riderName);
            LpGame->mode.racers[i + 1].engineSize = state->engineSize;
            LpGame->mode.racers[i + 1].fourStroke = state->fourStroke;
            LpGame->mode.racers[i + 1].hasMprSkin = state->hasMprSkin;
            LpGame->mode.racers[i + 1].plateNumber = state->plateNumber;
            LpGame->mode.racers[i + 1].bikeIndex = state->bikeIndex;
            float delay = ((float)(unsigned int)flags - (float)(unsigned int)state->sendTime);
            if (delay < LpGame->mode.racers[i + 1].lowestMessageDelay)
                LpGame->mode.racers[i + 1].lowestMessageDelay = delay;
            lobbySlots.SetSlot(from, state->requestedRacers);
            if (LpGame->LpNetworkInterface->isHost && eventPage) {
                UIListBox* list = static_cast<UIListBox*>(eventPage->FindControl("OpponentsListBox", kControlAny));
                if (list && list->rowCount - 1 != LpGame->mode.maxOpponents) {
                    int selection = list->GetSelectedRow();
                    list->RemoveAllRows();
                    for (int j = 0; j <= LpGame->mode.maxOpponents; j++) {
                        char number[0x80];
                        sprintf(number, "%d", j);
                        list->AddRow(number, j, 0);
                    }
                    if (LpGame->mode.maxOpponents < selection)
                        list->SelectRow(LpGame->mode.maxOpponents);
                    else
                        list->SelectRow(selection);
                }
            }
        }
    } else if (from && type == kNetLobbyStart) {
        LobbyStartMessage* start = (LobbyStartMessage*)data;
        LpGame->mode.raceSettings = start->raceSettings;
        LpGame->mode.difficulty = start->difficulty;
        int total = LpGame->mode.raceSettings.networkPlayerCount + LpGame->mode.raceSettings.multiplayerAiRacerCount;
        if (start->start) {
            for (i = LpGame->mode.raceSettings.networkPlayerCount; i < total; i++) {
                LpGame->mode.racers[i].plateNumber = start->plateNumbers[i];
                COPY_TEXT(LpGame->mode.racers[i].playerName, start->playerNames[i], 0x10);
                LpGame->mode.racers[i].racerIndex = i;
                COPY_TEXT(LpGame->mode.racers[i].bikeModelName, start->bikeModelNames[i], 0x40);
                COPY_TEXT(LpGame->mode.racers[i].bikeName, start->bikeNames[i], 0x40);
                COPY_TEXT(LpGame->mode.racers[i].riderName, start->riderNames[i], 0x40);
                LpGame->mode.racers[i].engineSize = start->engineSizes[i];
                LpGame->mode.racers[i].fourStroke = start->fourStrokes[i];
            }
            memcpy(lobbySlots.slots, start->raceSettings.lobbySlots, sizeof(lobbySlots.slots));
            FillRacerSlots();
        } else {
            FollowTrackChange();
        }
    } else if (from && type == kNetLobbySettings) {
        LobbySettingsMessage* settings = (LobbySettingsMessage*)data;
        LpGame->mode.raceSettings.timeLimitMinutes = settings->minutes;
        LpGame->mode.raceSettings.eventType = settings->eventType;
        LpGame->mode.raceSettings.raceMode = settings->raceMode;
        LpGame->mode.raceSettings.series = settings->series;
        LpGame->mode.raceSettings.lapCount = settings->laps;
        LpGame->mode.raceSettings.multiplayerAiRacerCount = settings->opponents;
        LpGame->mode.raceSettings.networkPlayerCount = settings->players;
        LpGame->mode.raceSettings.races = settings->races;
        LpGame->mode.raceSettings.tagBall = settings->tagBall;
        LpGame->mode.raceSettings.stuntMode = settings->stuntMode;
        LpGame->mode.raceSettings.treeCollision = settings->treeCollision;
        LpGame->mode.raceSettings.riderCollision = settings->riderCollision;
        LpGame->mode.raceSettings.shortTimeLimit = settings->fastFinishes;
        LpGame->mode.raceSettings.maxBikeClass = settings->bikeClass;
        LpGame->mode.raceSettings.trackNumber = settings->trackNumber;
        LpGame->mode.raceSettings.trackFileTime = settings->trackFileTime;
        LpGame->mode.raceSettings.trackFileSize = settings->trackFileSize;
        LpGame->mode.difficulty = settings->difficulty;
        LpGame->mode.SelectSeries(LpGame->mode.raceSettings.series);
        LpGame->mode.raceSettings.trackName[0] = 0;
        strncat(LpGame->mode.raceSettings.trackName, settings->trackName, 0x3f);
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
            if (LpGame->LpNetworkInterface->isHost && list &&
                list->rowCount - 1 != LpGame->mode.maxOpponents) {
                int selection = list->GetSelectedRow();
                list->RemoveAllRows();
                for (int j = 0; j <= LpGame->mode.maxOpponents; j++) {
                    char number[0x80];
                    sprintf(number, "%d", j);
                    list->AddRow(number, j, 0);
                }
                if (LpGame->mode.maxOpponents < selection)
                    list->SelectRow(LpGame->mode.maxOpponents);
                else
                    list->SelectRow(selection);
            }
        }
    } else if (from && type == kNetRemovePlayer) {
        RemovePlayerMessage* kick = (RemovePlayerMessage*)data;
        int player = LpGame->LpNetworkInterface->localPlayer;
        if (kick->playerId == player) {
            if (LpGame->LpNetworkInterface->lobbyConnected) {
                EndDialog(0);
                LpGame->ui->OpenExitDialog();
                return 1;
            }
            EndDialog(0);
            LpGame->ui->gui->ShowDialog(new(__FILE__, 1335) MainDlg, 0x64, 2, NULL, NULL, 0x63,
                                                                         NULL, 1);
            return 1;
        }
        lobbySlots.FreeSlot(kick->playerId);
        if (eventPage) {
            UIListBox* list = static_cast<UIListBox*>(eventPage->FindControl("OpponentsListBox", kControlAny));
            if (LpGame->LpNetworkInterface->isHost && list &&
                list->rowCount - 1 != LpGame->mode.maxOpponents) {
                int selection = list->GetSelectedRow();
                list->RemoveAllRows();
                for (int j = 0; j <= LpGame->mode.maxOpponents; j++) {
                    char number[0x80];
                    sprintf(number, "%d", j);
                    list->AddRow(number, j, 0);
                }
                if (LpGame->mode.maxOpponents < selection)
                    list->SelectRow(LpGame->mode.maxOpponents);
                else
                    list->SelectRow(selection);
            }
        }
    }
    return GameObject::OnNetworkMessage(type, data, from, to, flags);
}

// Only written (by HandleEvent).
int g_UnknownGlobal689e04;

// The lobby's dialog procedure.
void MultiPlayerDlg::HandleEvent(DialogEvent* event)
{
    char name[0x10];
    char text[0x80];
    PlayerStateMessage state;
    char prompt[1024];
    int i;
    switch (event->kind) {
    case kDialogInit: {
        eventPage = NULL;
        bikeRiderPage = NULL;
        raceInfoPage = NULL;
        optionsPage = NULL;
        sceneName[0] = 0;
        UIMultiState* tab = static_cast<UIMultiState*>(FindControl("EventTab", kControlRadioButton));
        tab->SetStateTextFromResource(0, LpGame->resourceInstance, 0x13e3);
        tab->SetStateTextFromResource(1, LpGame->resourceInstance, 0x13e3);
        tab->SetTextAlign(0x22);
        tab = static_cast<UIMultiState*>(FindControl("BikeRiderTab", kControlRadioButton));
        tab->SetStateTextFromResource(0, LpGame->resourceInstance, 0x13e4);
        tab->SetStateTextFromResource(1, LpGame->resourceInstance, 0x13e4);
        tab->SetTextAlign(0x22);
        tab = static_cast<UIMultiState*>(FindControl("RaceInfoTab", kControlRadioButton));
        tab->SetStateTextFromResource(0, LpGame->resourceInstance, 0x13e5);
        tab->SetStateTextFromResource(1, LpGame->resourceInstance, 0x13e5);
        tab->SetTextAlign(0x22);
        tab = static_cast<UIMultiState*>(FindControl("OptionsTab", kControlRadioButton));
        tab->SetStateTextFromResource(0, LpGame->resourceInstance, 0x1468);
        tab->SetStateTextFromResource(1, LpGame->resourceInstance, 0x1468);
        tab->SetTextAlign(0x22);
        memcpy(&LpGame->mode.raceSettings, &LpGame->mode.multiplayerSettings,
               sizeof(LpGame->mode.raceSettings));
        memcpy(LpGame->mode.garageOptions, LpGame->mode.multiplayerGarageOptions,
               sizeof(LpGame->mode.garageOptions));
        memcpy(&LpGame->mode.racerChoice, LpGame->mode.multiplayerRacerChoice,
               sizeof(LpGame->mode.racerChoice));
        strcpy(builtForTrack, "");
        builtForVariant = 0;
        LpGame->fullNetPacketIntervalSeconds =
            LpGame->GetRegistryInt("IntervalBetweenFullPacketsMS", -1000) * 0.001f;
        if (LpGame->fullNetPacketIntervalSeconds < 0.0f)
            LpGame->fullNetPacketIntervalSeconds = 2.0f;
        else if (LpGame->fullNetPacketIntervalSeconds < 2.0)
            LpGame->fullNetPacketIntervalSeconds = 2.0f;
        else if (LpGame->fullNetPacketIntervalSeconds > 4.0f)
            LpGame->fullNetPacketIntervalSeconds = 4.0f;
        LpGame->shortNetPacketIntervalSeconds =
            LpGame->GetRegistryInt("IntervalBetweenShortPacketsMS", -1000) * 0.001f;
        if (LpGame->shortNetPacketIntervalSeconds < 0.0f) {
            int connection = LpGame->LpNetworkInterface->providerKind;
        char address[0x80];
        char line[0x80];
            if (connection == 1 || connection == 2 || connection == 8)
                LpGame->shortNetPacketIntervalSeconds = 0.067f;
            else
                LpGame->shortNetPacketIntervalSeconds = 0.2f;
        } else if (LpGame->shortNetPacketIntervalSeconds < 0.067f) {
            LpGame->shortNetPacketIntervalSeconds = 0.067f;
        } else if (LpGame->shortNetPacketIntervalSeconds > 0.2f) {
            LpGame->shortNetPacketIntervalSeconds = 0.2f;
        }
        s_settingsSendCounter = 2;
        LpGame->mode.ResetNetworkRace();
        if (openingMenu != 0x868)
            LpGame->eventManager->ResetEntries();
        LpGame->mode.raceSettings.randomGates = 0;
        g_LobbyReadyBlockReason = LpGame->LpNetworkInterface->isHost == 0;
        g_UnknownGlobal689e04 = 2;
        if (LpGame->mode.raceSettings.eventType == kEventTag) {
            g_UnknownGlobal689e04 = 0;
            LpGame->mode.raceSettings.raceMode = kRaceModePractice;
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
        if (LpGame->ui->currentMenu == 0x866 && !LpGame->LpNetworkInterface->lobbyConnected)
            CreateLobbyPlayer();
        g_LobbyLocalReady = 0;
        UIControl* user = FindControl("UserName", kControlStaticText);
        LpGame->LpNetworkInterface->GetPlayerName(LpGame->LpNetworkInterface->localPlayer, name);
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
        if (LpGame->LpNetworkInterface->lobbyConnected) {
            if (LpGame->mode.lobbyPresetFlags == -1) {
                LpGame->networkGameObject->ReadLobbyPreset(&LpGame->mode.lobbyPresetFlags);
                LpGame->networkGameObject->WaitForLobbyRank();
                if (eventPage) {
                    eventPage->UpdateBoundValues(0);
                    eventPage->ApplyEventType();
                    eventPage->UpdateBoundValues(0);
                }
            }
        } else {
            LpGame->mode.lobbyPresetFlags = 0;
        }
        if (openingMenu == 0x88e || openingMenu == 0x868) {
            static_cast<UIRadioButton*>(FindControl("RaceInfoTab", kControlRadioButton))->SelectInGroup(0);
            ShowPage(2);
        } else {
            static_cast<UIRadioButton*>(FindControl("EventTab", kControlRadioButton))->SelectInGroup(0);
            ShowPage(0);
        }
        textColors[0] = 0xfeb97a;
        int connection = LpGame->LpNetworkInterface->providerKind;
        char address[0x80];
        char line[0x80];
        if ((connection == 4 || connection == 2) && LpGame->LpNetworkInterface->isHost) {
            LpGame->LoadResourceString(0x14b9, text, 0x80);
            LpGame->LpNetworkInterface->GetLocalAddress(address);
            sprintf(line, "%s %s", text, address);
            AddChatLine(-1, line);
        }
        AddTimer(0, 0x3e8, 0);
        guiUser->RequestFocus(FindControl("EditChat", kControlEditBox), NULL, 0);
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
            memcpy(&LpGame->mode.multiplayerSettings, &LpGame->mode.raceSettings,
                   sizeof(LpGame->mode.multiplayerSettings));
            memcpy(LpGame->mode.multiplayerGarageOptions, LpGame->mode.garageOptions,
                   sizeof(LpGame->mode.multiplayerGarageOptions));
            memcpy(LpGame->mode.multiplayerRacerChoice, &LpGame->mode.racerChoice,
                   sizeof(LpGame->mode.multiplayerRacerChoice));
            if (LpGame->LpNetworkInterface->lobbyConnected) {
                EndDialog(0);
                LpGame->ui->OpenExitDialog();
                return;
            }
            LpGame->LpNetworkInterface->DestroyLocalPlayer();
            EndNetworkGame();
            event->dialog->EndDialog(0);
            event->handled = 1;
            LpGame->ui->OpenMenu(100);
        } else if (!_stricmp("ButRdyUser", event->controlName)) {
            int tooBig = BikeClassOf(GARAGE_SETTINGS->engineSize) > LpGame->mode.raceSettings.maxBikeClass;
            if (LpGame->mode.lobbyPresetFlags)
                tooBig = BikeClassOf(GARAGE_SETTINGS->engineSize) > 2;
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
                LpGame->LoadResourceString(0x14d3, format, 0x80);
                sprintf(line, format, LpGame->mode.profileName);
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
                if (LpGame->mode.raceSettings.series == -1) {
                    ChoiceDlg* dialog = new(__FILE__, 1700) ChoiceDlg;
                    guiManager->ShowDialog(dialog, 0, 4, NULL, this, 0, NULL, 1);
                    strcpy(prompt, "You must choose one of the following trial version tracks:\n"
                                   "Stunt Event: Donner Pass, or\n"
                                   "Nationals Race: A Voodoo Basin\n");
                    dialog->SetTextsOrResources("Trial Version", 0, prompt, 0, NULL, 0, NULL, 0x13e9, NULL, 0);
                    dialog->FindControl("TxtPrompt", kControlAny)->wordWrap = 1;
                    return;
                }
                memcpy(&LpGame->mode.multiplayerSettings, &LpGame->mode.raceSettings,
                       sizeof(LpGame->mode.multiplayerSettings));
                memcpy(LpGame->mode.multiplayerGarageOptions, LpGame->mode.garageOptions,
                       sizeof(LpGame->mode.multiplayerGarageOptions));
                memcpy(LpGame->mode.multiplayerRacerChoice, &LpGame->mode.racerChoice,
                       sizeof(LpGame->mode.multiplayerRacerChoice));
                SendStartMessage(1);
            }
        } else if (!_stricmp("ButChatSend", event->controlName)) {
            SendChatLine();
            guiUser->RequestFocus(FindControl("EditChat", kControlEditBox), NULL, 0);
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
            OptionsDlg* dialog = new(__FILE__, 1749) OptionsDlg;
            guiManager->ShowDialog(dialog, 0, 2, NULL, this, 0, NULL, 1);
        } else if (!_stricmp("Joystick", event->controlName)) {
            OptionsDlg* dialog = new(__FILE__, 1752) OptionsDlg;
            guiManager->ShowDialog(dialog, 0, 2, NULL, this, 1, NULL, 1);
        } else if (!_stricmp("Help", event->controlName)) {
            LpGame->mode.OpenHelp("MCM2HELP", NULL);
        }
        if (_stricmp("Back", event->controlName) && _stricmp("Start", event->controlName))
            guiUser->RequestFocus(FindControl("EditChat", kControlEditBox), NULL, 0);
        break;
    case kDialogEditDone:
        _stricmp("EditChat", event->controlName);
        break;
    case 11: // UIControl::OnChar: event->key is the WM_CHAR character
        if (event->key == '/') {
            UIControl* focus = guiUser->focusControl;
            if (focus != FindControl("EditChat", kControlAny))
                guiUser->RequestFocus(FindControl("EditChat", kControlEditBox), NULL, 0);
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
        int me = LpGame->LpNetworkInterface->localPlayer;
        NetPlayer* player;
        while ((player = LpGame->LpNetworkInterface->NextPlayer(&index)) != NULL) {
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
        if (LpGame->LpNetworkInterface->isHost) {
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
            lobbySlots.SetSlot(me, LpGame->mode.maxAIBikes);
            SendSettings();
        }
        state.ready = g_LobbyLocalReady;
        COPY_TEXT(state.bikeModelName, LpGame->mode.racerChoice.bikeModel, 0x40);
        COPY_TEXT(state.bikeName, LpGame->mode.racerChoice.bikeName, 0x40);
        COPY_TEXT(state.riderName, LpGame->mode.racerChoice.riderName, 0x40);
        state.bikeIndex = LpGame->mode.racerChoice.bikeIndex;
        state.requestedRacers = LpGame->mode.maxAIBikes;
        state.engineSize = GARAGE_SETTINGS->engineSize;
        state.fourStroke = GARAGE_SETTINGS->fourStroke;
        if (LpGame->mode.lobbyRank > 0 && LpGame->mode.lobbyRank < 0x65)
            LpGame->mode.plateNumber = LpGame->mode.lobbyRank;
        state.plateNumber = LpGame->mode.plateNumber;
        state.sendTime = ReadClock();
        LpGame->LpNetworkInterface->Send(kNetPlayerState, &state, sizeof(state),
                                                               LpGame->LpNetworkInterface->localPlayer, 0);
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

// Reports why the ready state was cleared.
void MultiPlayerDlg::ReportReadyCleared(int reason)
{
    char text[0x80];
    char value[0x80];
    char message[0x80];
    switch (reason) {
    case 1:
        LpGame->LoadResourceString(0x146a, text, 0x80);
        sprintf(value, text, g_BikeClassEngineSizes[LpGame->mode.raceSettings.maxBikeClass]);
        if (LpGame->mode.lobbyPresetFlags)
            sprintf(value, text, g_BikeClassEngineSizes[2]);
        LpGame->LoadResourceString(0x14d1, text, 0x80);
        sprintf(message, text, value);
        break;
    case 2: {
        LpGame->LoadResourceString(0x14d2, text, 0x80);
        int length = strlen(text);
        int count = min(0x7f, length);
        strncpy(message, text, count);
        message[count] = 0;
        break;
    }
    case 3: {
        LpGame->LoadResourceString(0x14da, text, 0x80);
        int length = strlen(text);
        int count = min(0x7f, length);
        strncpy(message, text, count);
        message[count] = 0;
        break;
    }
    }
    AddChatLine(-1, message);
    g_LobbyLocalReady = 0;
    if (reason == 2) {
        LpGame->LoadResourceString(0x14d4, text, 0x80);
        sprintf(value, text, LpGame->mode.profileName);
        SendSystemChatLine(value);
    } else if (reason == 3) {
        LpGame->LoadResourceString(0x14db, text, 0x80);
        sprintf(value, text, LpGame->mode.profileName);
        SendSystemChatLine(value);
    }
    FindControl("ButRdyUser", kControlButton)->SetFontColor(0x808080);
}

void MultiPlayerDlg::ShowPage(int page)
{
    CameraRect area = {0x11, 0x23, 0x1aa, 0x111};
    if (eventPage && page != 0) {
        eventPage->Release();
        eventPage = NULL;
    }
    if (bikeRiderPage && page != 1) {
        bikeRiderPage->Release();
        bikeRiderPage = NULL;
    }
    if (raceInfoPage && page != 2) {
        raceInfoPage->Release();
        raceInfoPage = NULL;
    }
    if (optionsPage && page != 3) {
        optionsPage->Release();
        optionsPage = NULL;
    }
    switch (page) {
    case 0:
        if (!eventPage) {
            eventPage = new(__FILE__, 1956) MPEventDlg;
            LpGame->ui->gui->ShowDialog(eventPage, 0, 1, &area, this,
                                                                         0, NULL, 1);
        }
        break;
    case 1:
        if (!bikeRiderPage) {
            bikeRiderPage = new(__FILE__, 1962) MPBikeRiderDlg;
            LpGame->ui->gui->ShowDialog(bikeRiderPage, 0, 1, &area, this,
                                                                         0, NULL, 1);
        }
        break;
    case 2:
        if (!raceInfoPage) {
            raceInfoPage = new(__FILE__, 1968) MPRaceInfoDlg;
            LpGame->ui->gui->ShowDialog(raceInfoPage, 0, 1, &area, this,
                                                                         0, NULL, 1);
        }
        break;
    case 3:
        if (!optionsPage) {
            optionsPage = new(__FILE__, 1974) MPOptionsDlg;
            LpGame->ui->gui->ShowDialog(optionsPage, 0, 1, &area, this,
                                                                         0, NULL, 1);
        }
        break;
    }
}

void MultiPlayerDlg::FollowTrackChange()
{
    int value;
    int index;
    char scene[0x104];
    char path[0x104];
    EnableReadyControls();
    if (!strcmp(builtForTrack, LpGame->mode.raceSettings.trackName) && builtForVariant == LpGame->mode.raceSettings.trackNumber)
        return;
    LpGame->mode.CopyCurrentSeriesDirectory(scene);
    LpGame->mode.FindFileDirectory((int)scene, LpGame->mode.raceSettings.trackName, "env", path);
    index = 0;
    value = 0;
    LpGame->sceneObject->SetSceneDirectory(path);
    if (LpGame->mode.GetSelectedSeries() == 1 || LpGame->mode.GetSelectedSeries() == 5)
        LpGame->sceneObject->ReadSceneName(sceneName, LpGame->mode.raceSettings.trackName,
                                                                  LpGame->mode.raceSettings.trackNumber, "scn", &index,
                                                                  &value);
    else
        LpGame->sceneObject->ReadSceneName(sceneName, LpGame->mode.raceSettings.trackName, 0,
                                                                  "scn", &index, &value);
    if (!_stricmp("no name", sceneName)) {
        g_LobbyReadyBlockReason = 2;
        if (g_LobbyLocalReady)
            ReportReadyCleared(2);
        LpGame->LoadResourceString(0x143b, sceneName, 0x80);
    } else if (value != LpGame->mode.raceSettings.trackFileSize) {
        g_LobbyReadyBlockReason = 3;
        if (g_LobbyLocalReady)
            ReportReadyCleared(3);
    } else {
        g_LobbyReadyBlockReason = 0;
    }
    if (eventPage)
        eventPage->ShowTrackPicture();
    {
        int length = strlen(LpGame->mode.raceSettings.trackName);
        int count = min(0x103, length);
        strncpy(builtForTrack, LpGame->mode.raceSettings.trackName, count);
        builtForTrack[count] = 0;
    }
    builtForVariant = LpGame->mode.raceSettings.trackNumber;
    {
        int length = strlen(sceneName);
        int count = min(0x7f, length);
        strncpy(LpGame->mode.trackNames[LpGame->mode.raceSettings.eventType], sceneName, count);
        LpGame->mode.trackNames[LpGame->mode.raceSettings.eventType][count] = 0;
    }
}

int MPEventDlg::OnNetworkMessage(int type, void* data, int from, int to, int flags)
{
    char text[0x80];
    if (type == DPSYS_HOST) {
        int count = LpGame->mode.raceSettings.multiplayerAiRacerCount;
        selectTrackByName = 0;
        UpdateBoundValues(0);
        ApplyEventType();
        selectTrackByName = 1;
        UpdateBoundValues(0);
        UIListBox* list = static_cast<UIListBox*>(FindControl("OpponentsListBox", kControlListBox));
        if (LpGame->mode.raceSettings.eventType != kEventTag && list->rowCount - 1 != LpGame->mode.maxOpponents) {
            list->RemoveAllRows();
            for (int i = 0; i <= LpGame->mode.maxOpponents; i++) {
                sprintf(text, "%d", i);
                list->AddRow(text, i, 0);
            }
            if (LpGame->mode.maxOpponents < count)
                list->SelectRow(LpGame->mode.maxOpponents);
            else
                list->SelectRow(count);
        }
    } else if (from && type == kNetLobbySettings) {
        ShowHostSettings();
        EnableChangeableControls();
    }
    return 0;
}

void MPEventDlg::ShowHostSettings()
{
    char text[0x80];
    MultiPlayerDlg* parent = static_cast<MultiPlayerDlg*>(parentDialog);
    UIListBox* list = static_cast<UIDropDownList*>(FindControl("DDLTextBox", kControlDropDownList))->listPart;
    list->RemoveAllRows();
    list->AddRow(parent->sceneName, 0, 0);
    list->SelectRow(0);
    list = static_cast<UIDropDownList*>(FindControl("EventTypeDropDown", kControlDropDownList))->listPart;
    list->SelectRowByData(LpGame->mode.raceSettings.eventType);
    list = static_cast<UIDropDownList*>(FindControl("RaceModeDropDown", kControlDropDownList))->listPart;
    list->SelectRowByData(LpGame->mode.raceSettings.raceMode);
    if (LpGame->mode.raceSettings.eventType == kEventTag) {
        FindControl("OpponentsControlBox", kControlStatic)->Show(0, 1);
        UIMultiState* check = static_cast<UIMultiState*>(FindControl("ChkTagBall", kControlMultiState));
        check->Show(1, 1);
        check->SetCurrentState(LpGame->mode.raceSettings.tagBall);
        check = static_cast<UIMultiState*>(FindControl("ChkStuntMode", kControlMultiState));
        check->Show(1, 1);
        check->SetCurrentState(LpGame->mode.raceSettings.stuntMode);
    } else {
        FindControl("OpponentsControlBox", kControlStatic)->Show(1, 1);
        UIListBox* opponents = static_cast<UIListBox*>(FindControl("OpponentsListBox", kControlListBox));
        if (opponents) {
            opponents->RemoveAllRows();
            FormatDecimal(LpGame->mode.raceSettings.multiplayerAiRacerCount, text);
            opponents->AddRow(text, LpGame->mode.raceSettings.multiplayerAiRacerCount, 0);
        }
        FindControl("ChkTagBall", kControlMultiState)->Show(0, 1);
        FindControl("ChkStuntMode", kControlMultiState)->Show(0, 1);
    }
    if (LpGame->mode.raceSettings.raceMode != kRaceModeTournament)
        LpGame->mode.championshipInProgress = 0;
    if (LpGame->mode.raceSettings.eventType != kEventStunt && LpGame->mode.raceSettings.eventType != kEventTag) {
        UIControl* label = FindControl("LapsLabel", kControlStaticText);
        label->SetTextFromResource(LpGame->resourceInstance, 0x929);
        UIListBox* laps = static_cast<UIListBox*>(FindControl("LapsListBox", kControlListBox));
        laps->RemoveAllRows();
        FormatDecimal(LpGame->mode.raceSettings.lapCount, text);
        laps->AddRow(text, LpGame->mode.raceSettings.lapCount, 0);
    } else {
        UIControl* label = FindControl("LapsLabel", kControlStaticText);
        label->SetTextFromResource(LpGame->resourceInstance, 0x92f);
        UIListBox* laps = static_cast<UIListBox*>(FindControl("LapsListBox", kControlListBox));
        laps->RemoveAllRows();
        FormatMinutesSeconds(text, LpGame->mode.raceSettings.timeLimitMinutes * 60.0f);
        laps->AddRow(text, (int)LpGame->mode.raceSettings.timeLimitMinutes, 0);
    }
    if (LpGame->mode.lobbyRank > 0 && LpGame->mode.lobbyRank < 0x65)
        LpGame->mode.plateNumber = LpGame->mode.lobbyRank;
}

void MPEventDlg::HandleEvent(DialogEvent* event)
{
    char text[0x80];
    char number[0x80];
    switch (event->kind) {
    case kDialogInit: {
        selectTrackByName = 0;
        RaceSettings* settings = &LpGame->mode.raceSettings;
        UIListBox* list = static_cast<UIDropDownList*>(FindControl("EventTypeDropDown", kControlDropDownList))->listPart;
        LpGame->LoadResourceString(0x13ed, text, 0x80);
        list->AddRow(text, kEventBaja, 0);
        LpGame->LoadResourceString(0x13ee, text, 0x80);
        list->AddRow(text, kEventStunt, 0);
        LpGame->LoadResourceString(0x13f0, text, 0x80);
        list->AddRow(text, kEventEnduro, 0);
        LpGame->LoadResourceString(0x13ef, text, 0x80);
        list->AddRow(text, kEventNationals, 0);
        LpGame->LoadResourceString(0x13f2, text, 0x80);
        list->AddRow(text, kEventSupercross, 0);
        LpGame->LoadResourceString(0x13f1, text, 0x80);
        list->SelectRowByData(settings->eventType);
        list = static_cast<UIDropDownList*>(FindControl("RaceModeDropDown", kControlDropDownList))->listPart;
        LpGame->LoadResourceString(0x13f3, text, 0x80);
        list->AddRow(text, kRaceModePractice, 0);
        LpGame->LoadResourceString(0x13f4, text, 0x80);
        list->AddRow(text, kRaceModeSingleEvent, 0);
        LpGame->LoadResourceString(0x13f5, text, 0x80);
        list->AddRow(text, kRaceModeTournament, 1);
        list->SelectRow(settings->raceMode);
        FindControl("ChkTagBall", kControlAny)->BindValue(&settings->tagBall);
        FindControl("ChkStuntMode", kControlAny)->BindValue(&settings->stuntMode);
        int count = LpGame->mode.raceSettings.multiplayerAiRacerCount;
        UpdateBoundValues(0);
        ApplyEventType();
        EnableChangeableControls();
        UIListBox* opponents = static_cast<UIListBox*>(FindControl("OpponentsListBox", kControlListBox));
        if (LpGame->LpNetworkInterface->isHost && settings->eventType != kEventTag &&
            opponents->rowCount - 1 != LpGame->mode.maxOpponents) {
            opponents->RemoveAllRows();
            for (int i = 0; i <= LpGame->mode.maxOpponents; i++) {
                sprintf(number, "%d", i);
                opponents->AddRow(number, i, 0);
            }
            if (LpGame->mode.maxOpponents < count)
                opponents->SelectRow(LpGame->mode.maxOpponents);
            else
                opponents->SelectRow(count);
        }
        if (!LpGame->LpNetworkInterface->isHost)
            ShowTrackPicture();
        break;
    }
    case kDialogCommand:
        if (!_stricmp("TrackLeft", event->controlName)) {
            UIListBox* list = static_cast<UIDropDownList*>(FindControl("DDLTextBox", kControlDropDownList))->listPart;
            int rows = list->rowCount;
            list->SelectRow((list->GetSelectedRow() + rows - 1) % rows);
            list->ReportClick(NULL);
        } else if (!_stricmp("TrackRight", event->controlName)) {
            UIListBox* list = static_cast<UIDropDownList*>(FindControl("DDLTextBox", kControlDropDownList))->listPart;
            int rows = list->rowCount;
            list->SelectRow((list->GetSelectedRow() + 1) % rows);
            list->ReportClick(NULL);
        } else if (!_stricmp("RacesLeftArrow", event->controlName) || !_stricmp("RacesRightArrow", event->controlName)) {
            LpGame->mode.raceSettings.races = static_cast<UIListBox*>(FindControl("RacesListBox", kControlListBox))->GetRowData(-1);
        }
        break;
    case kDialogListSelect:
        if (!_stricmp("RaceModeDropDown", event->controlName)) {
            UIListBox* list = static_cast<UIDropDownList*>(FindControl("RaceModeDropDown", kControlDropDownList))->listPart;
            LpGame->mode.raceSettings.raceMode = list->GetRowData(-1);
            EnableChangeableControls();
            if (static_cast<UIListBox*>(event->control)->GetRowData(-1) != 2) {
                LpGame->mode.championshipInProgress = 0;
                LpGame->LpNetworkInterface->SetSessionJoinable(1);
            }
        } else if (!_stricmp("EventTypeDropDown", event->controlName)) {
            UpdateBoundValues(1);
            ApplyEventType();
            EnableChangeableControls();
        } else if (!_stricmp("DDLTextBox", event->controlName)) {
            int index = static_cast<UIListBox*>(event->control)->GetRowData(-1);
            RaceSettings* settings = &LpGame->mode.raceSettings;
            LpGame->mode.SelectSeries(LpGame->ui->entries[index].series);
            {
                char* name = LpGame->ui->entries[index].fileName;
                int length = strlen(name);
                int count = min(0xff, length);
                strncpy(settings->trackName, name, count);
                settings->trackName[count] = 0;
            }
            settings->trackNumber = LpGame->ui->entries[index].scene;
            settings->trackFileTime = LpGame->ui->entries[index].trackFileTime;
            settings->trackFileSize = LpGame->ui->entries[index].trackFileSize;
            strcpy(LpGame->mode.trackNames[LpGame->mode.raceSettings.eventType],
                   static_cast<UIListBox*>(event->control)->GetRowText(-1));
        }
        break;
    case kDialogClose:
        if (LpGame->mode.raceSettings.eventType != kEventTag) {
            UIListBox* opponents = static_cast<UIListBox*>(FindControl("OpponentsListBox", kControlListBox));
            LpGame->mode.raceSettings.multiplayerAiRacerCount = opponents->GetRowData(-1);
        } else
            LpGame->mode.raceSettings.multiplayerAiRacerCount = 0;
        break;
    }
}

// Enables the controls the player may change.
void MPEventDlg::EnableChangeableControls()
{
    char text[0x20];
    GameObjectIterator controls(controlContainer, 1, "UIControl");
    int enable = LpGame->LpNetworkInterface->isHost && !(LpGame->mode.lobbyPresetFlags & 1);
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
        if (LpGame->LpNetworkInterface->isHost && !(LpGame->mode.lobbyPresetFlags & 2)) {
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
    if (LpGame->LpNetworkInterface->isHost && races->rowCount)
        selection = races->GetRowData(-1);
    else
        selection = LpGame->mode.raceSettings.races;
    races->RemoveAllRows();
    for (int i = 3; i <= 7; i += 2) {
        sprintf(text, "%d", i);
        races->AddRow(text, i - 1, 0);
    }
    races->SelectRowByData(selection);
    if (LpGame->mode.raceSettings.raceMode == kRaceModeTournament && LpGame->mode.championshipInProgress) {
        if (LpGame->LpNetworkInterface->isHost) {
            opponentsLeft->Show(0, 1);
            opponentsRight->Show(0, 1);
            opponents->SetEnabled(0);
            racesLeft->Show(0, 1);
            racesRight->Show(0, 1);
        }
        racesLabel->SetTextFromResource(LpGame->resourceInstance, 0x92b);
        sprintf(text, "%d/%d", LpGame->eventManager->racesRun + 1, LpGame->mode.raceSettings.races + 1);
        races->RemoveAllRows();
        races->AddRow(text, 0, 0);
    } else {
        if (LpGame->LpNetworkInterface->isHost) {
            opponentsLeft->Show(1, 1);
            opponentsRight->Show(1, 1);
            opponents->SetEnabled(1);
            racesLeft->Show(1, 1);
            racesRight->Show(1, 1);
        }
        racesLabel->SetTextFromResource(LpGame->resourceInstance, 0x92a);
    }
}

void MPEventDlg::ApplyEventType()
{
    char text[0x100];
    if (LpGame->LpNetworkInterface->isHost)
        g_LobbyReadyBlockReason = 0;
    UIListBox* list = static_cast<UIDropDownList*>(FindControl("EventTypeDropDown", kControlDropDownList))->listPart;
    int type = list->GetRowData(-1);
    int& eventType = LpGame->mode.raceSettings.eventType;
    eventType = type;
    FindControl("OpponentsListBox", kControlListBox);
    UIListBox* laps = static_cast<UIListBox*>(FindControl("LapsListBox", kControlListBox));
    FindControl("RacesListBox", kControlListBox);
    UIControl* label = FindControl("LapsLabel", kControlStaticText);
    label->SetTextFromResource(LpGame->resourceInstance, 0x929);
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
        laps->SelectRowByData(LpGame->mode.raceSettings.lapCount);
    } else {
        label->SetTextFromResource(LpGame->resourceInstance, 0x92f);
        laps->RemoveAllRows();
        for (int i = 2; i <= 5; i++) {
            FormatMinutesSeconds(text, i * 60.0f);
            laps->AddRow(text, i, 0);
        }
        laps->SelectRowByData((int)LpGame->mode.raceSettings.timeLimitMinutes);
    }
    if (LpGame->LpNetworkInterface->isHost) {
        if (eventType == 0) {
            LpGame->mode.SelectSeries(0);
            FillTrackList(0, "PictureBox", "DDLTextBox", NULL, this, 0);
            LpGame->mode.SelectSeries(5);
            FillTrackList(0, "PictureBox", "DDLTextBox", NULL, this, 1);
        } else if (eventType == 4) {
            LpGame->mode.SelectSeries(4);
            FillTrackList(0, "PictureBox", "DDLTextBox", NULL, this, 0);
            LpGame->mode.SelectSeries(1);
            FillTrackList(0, "PictureBox", "DDLTextBox", NULL, this, 1);
            LpGame->mode.SelectSeries(5);
            FillTrackList(0, "PictureBox", "DDLTextBox", NULL, this, 1);
            LpGame->mode.SelectSeries(0);
            FillTrackList(0, "PictureBox", "DDLTextBox", NULL, this, 1);
        } else {
            LpGame->mode.SelectSeries(type);
            FillTrackList(0, "PictureBox", "DDLTextBox", NULL, this, 0);
        }
        list = static_cast<UIDropDownList*>(FindControl("DDLTextBox", kControlDropDownList))->listPart;
        list->SelectRowByText(LpGame->mode.trackNames[type]);
    } else {
        MultiPlayerDlg* parent = static_cast<MultiPlayerDlg*>(parentDialog);
        list = static_cast<UIDropDownList*>(FindControl("DDLTextBox", kControlDropDownList))->listPart;
        list->RemoveAllRows();
        list->AddRow(parent->sceneName, 0, 0);
        list->SelectRow(0);
    }
    LpGame->mode.SelectSeries(LpGame->mode.raceSettings.series);
}

void MPEventDlg::SyncValues(int apply)
{
    RaceSettings* settings = &LpGame->mode.raceSettings;
    if (!LpGame->LpNetworkInterface || !LpGame->LpNetworkInterface->isHost)
        return;
    if (apply) {
        if (settings->eventType != kEventStunt && settings->eventType != kEventTag)
            settings->lapCount = static_cast<UIListBox*>(FindControl("LapsListBox", kControlListBox))->GetRowData(-1);
        else
            settings->timeLimitMinutes = (float)static_cast<UIListBox*>(FindControl("LapsListBox", kControlListBox))->GetRowData(-1);
        if (!LpGame->mode.championshipInProgress)
            settings->races = static_cast<UIListBox*>(FindControl("RacesListBox", kControlListBox))->GetRowData(-1);
        strcpy(settings->trackName, "");
        UIListBox* list = static_cast<UIDropDownList*>(FindControl("DDLTextBox", kControlDropDownList))->listPart;
        int index = list->GetRowData(-1);
        {
            char* name = LpGame->ui->entries[index].fileName;
            int length = strlen(name);
            int count = min(0xff, length);
            strncpy(settings->trackName, name, count);
            settings->trackName[count] = 0;
        }
        LpGame->mode.SelectSeries(LpGame->ui->entries[index].series);
        settings->trackNumber = LpGame->ui->entries[index].scene;
        settings->trackFileTime = LpGame->ui->entries[index].trackFileTime;
        settings->trackFileSize = LpGame->ui->entries[index].trackFileSize;
        strcpy(LpGame->mode.trackNames[LpGame->mode.raceSettings.eventType], list->GetRowText(-1));
        LpGame->mode.trackIndices[LpGame->mode.raceSettings.eventType] = LpGame->mode.raceSettings.trackNumber;
        list = static_cast<UIDropDownList*>(FindControl("EventTypeDropDown", kControlDropDownList))->listPart;
        settings->eventType = list->GetRowData(-1);
        list = static_cast<UIDropDownList*>(FindControl("RaceModeDropDown", kControlDropDownList))->listPart;
        settings->raceMode = list->GetRowData(-1);
        UIListBox* opponents = static_cast<UIListBox*>(FindControl("OpponentsListBox", kControlListBox));
        if (settings->eventType != kEventTag)
            LpGame->mode.raceSettings.multiplayerAiRacerCount = opponents->GetRowData(-1);
        else
            LpGame->mode.raceSettings.multiplayerAiRacerCount = 0;
    } else {
        static_cast<UIListBox*>(FindControl("RacesListBox", kControlListBox))->SelectRowByData(settings->races);
        UIListBox* laps = static_cast<UIListBox*>(FindControl("LapsListBox", kControlListBox));
        if (settings->eventType != kEventStunt && settings->eventType != kEventTag)
            laps->SelectRowByData(settings->lapCount);
        else
            laps->SelectRowByData((int)settings->timeLimitMinutes);
        UIListBox* list = static_cast<UIDropDownList*>(FindControl("EventTypeDropDown", kControlDropDownList))->listPart;
        list->SelectRowByData(LpGame->mode.raceSettings.eventType);
        list = static_cast<UIDropDownList*>(FindControl("RaceModeDropDown", kControlDropDownList))->listPart;
        list->SelectRowByData(LpGame->mode.raceSettings.raceMode);
        if (LpGame->LpNetworkInterface->lobbyConnected && selectTrackByName) {
            list = static_cast<UIDropDownList*>(FindControl("DDLTextBox", kControlDropDownList))->listPart;
            for (int i = 0; i < list->rowCount; i++) {
                int row = list->GetRowData(i);
                if (!_stricmp(LpGame->ui->entries[row].fileName, settings->trackName)) {
                    list->SelectRowByData(row);
                    return;
                }
            }
        }
    }
}

void MPEventDlg::ShowTrackPicture()
{
    char path[0x104];
    UIListBox* picture = static_cast<UIListBox*>(FindControl("PictureBox", kControlListBox));
    picture->RemoveAllRows();
    LpGame->mode.FindFileDirectory(LpGame->mode.currentSeriesDirectory, LpGame->mode.raceSettings.trackName,
                                                      "env", path);
    LoadTrackPicture(picture, path, LpGame->mode.raceSettings.trackName);
}

// Loads the track's picture from `directory` (else the
// "unarts.tga" placeholder).
void MPEventDlg::LoadTrackPicture(UIControl* picture, const char* directory, const char* name)
{
    char file[0x104];
    char path[0x104];
    char found[0x104];
    if (!picture)
        return;
    if (!*directory) {
        sprintf(path, "%s\\unarts.tga", "ui");
        LpGame->FindDataFile(path, file);
        static_cast<UIListBox*>(picture)->AddImageFileRow(file, 0, 1, 0);
        return;
    }
    FileStream* stream = new(__FILE__, 2674) FileStream(g_ResourceManager);
    if (LpGame->mode.raceSettings.eventType == kEventBaja || LpGame->mode.raceSettings.eventType == kEventEnduro)
        sprintf(file, "%s%02ds.tga", name, LpGame->mode.raceSettings.trackNumber);
    else if (LpGame->mode.GetSelectedSeries() == 1 || LpGame->mode.GetSelectedSeries() == 5)
        sprintf(file, "%s01s.tga", name);
    else
        sprintf(file, "%ss.tga", name);
    sprintf(path, "%s\\%s", directory, file);
    if (LpGame->sceneObject->OpenArchiveFile(stream, path, "rb", (int)file)) {
        static_cast<UIListBox*>(picture)->AddImageFileRow(file, 0, 1, 0);
    } else if (LpGame->FindDataFile(path, found)) {
        static_cast<UIListBox*>(picture)->AddImageFileRow(found, 0, 1, 0);
    } else {
        sprintf(path, "%s\\unarts.tga", "ui");
        LpGame->FindDataFile(path, file);
        static_cast<UIListBox*>(picture)->AddImageFileRow(file, 0, 1, 0);
    }
    if (stream)
        delete stream;
}

void MPBikeRiderDlg::HandleEvent(DialogEvent* event)
{
    char plate[12];
    char typed[12];
    char text[0x80];
    char format[0x80];
    switch (event->kind) {
    case kDialogInit: {
        previewDragged = 0;
        LpGame->mode.showNewbieDialog = 0;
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
            BikeClassOf(((TrackGameGarageOptions*)LpGame->mode.garageOptions)->engineSize));
        LpGame->LoadResourceString(0x146a, format, 0x80);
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
        list->SelectRow(LpGame->mode.raceSettings.maxBikeClass);
        UIEditBox* edit = static_cast<UIEditBox*>(FindControl("EditPlateNumber", kControlEditBox));
        edit->SetAcceptedCharacters("0123456789");
        LpGame->ui->ShowScene(this);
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
        *target = LpGame->ui->garageFocus;
        viewTarget.y += 3.0f;
        LpGame->ui->garageCamera->SetFrame(eye, NULL, NULL, NULL, &fov);
        LpGame->ui->garageCamera->LookAt(*target);
        LpGame->ui->garageCamera->SetViewport(
            previewArea.left, previewArea.top, previewArea.right - previewArea.left,
            previewArea.bottom - previewArea.top);
        viewDistance = VectorLength(VectorDifference(*eye, LpGame->ui->garageFocus));
        ApplyChosenRider();
        ApplyChosenBike();
        PaintPlateNumber(LpGame->mode.plateNumber);
        srand(ReadClock());
        if (dialogBackground)
            previewRegion = dialogBackground->AllocRegion(1);
        if ((LpGame->mode.lobbyPresetFlags & 4) || g_LobbyLocalReady) {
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
            if (LpGame->LpNetworkInterface->isHost)
                LpGame->mode.raceSettings.maxBikeClass = static_cast<UIListBox*>(event->control)->GetRowData(-1);
        }
        break;
    case kDialogCommand:
        if (!_stricmp("BikeLeft", event->controlName)) {
            UIListBox* list = static_cast<UIDropDownList*>(FindControl("DDLBikes", kControlDropDownList))->listPart;
            int rows = list->rowCount;
            list->SelectRow((list->GetSelectedRow() + rows - 1) % rows);
            list->ReportClick(NULL);
        } else if (!_stricmp("BikeRight", event->controlName)) {
            UIListBox* list = static_cast<UIDropDownList*>(FindControl("DDLBikes", kControlDropDownList))->listPart;
            int rows = list->rowCount;
            list->SelectRow((list->GetSelectedRow() + 1) % rows);
            list->ReportClick(NULL);
        } else if (!_stricmp("RiderLeft", event->controlName)) {
            UIListBox* list = static_cast<UIDropDownList*>(FindControl("DDLRiders", kControlDropDownList))->listPart;
            int rows = list->rowCount;
            list->SelectRow((list->GetSelectedRow() + rows - 1) % rows);
            list->ReportClick(NULL);
        } else if (!_stricmp("RiderRight", event->controlName)) {
            UIListBox* list = static_cast<UIDropDownList*>(FindControl("DDLRiders", kControlDropDownList))->listPart;
            int rows = list->rowCount;
            list->SelectRow((list->GetSelectedRow() + 1) % rows);
            list->ReportClick(NULL);
        } else if (!_stricmp("ButWrench", event->controlName)) {
            OptionsDlg* dialog = new(__FILE__, 2841) OptionsDlg;
            guiManager->ShowDialog(dialog, 0, 2, NULL, parentDialog, 2, NULL, 1);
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
            LpGame->mode.plateNumber = number;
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
                LpGame->mode.plateNumber = number;
            }
        }
        break;
    case kDialogClose:
        LpGame->ui->HideScene();
        if (dialogBackground)
            dialogBackground->ReleaseRegion(previewRegion);
        renderContext->SetCamera(NULL);
        break;
    }
}

// Fills the bike and rider lists.
//! nonmatching -> SELECTGAMEPICPROCS.md#mpbikeriderdlgfillbikeriderlists
void MPBikeRiderDlg::FillBikeRiderLists()
{
    int bike = 0;
    int rider = 0;
    char text[0x80];
    MPBikeRiderDlg* self = this;
    UIListBox* list = static_cast<UIDropDownList*>(FindControl("DDLBikes", kControlDropDownList))->listPart;
    list->RemoveAllRows();
    for (int i = 0; i < LpGame->ui->bikeCount; i++) {
        KrustyUIBikeRecord* entry = &LpGame->ui->bikes[i];
        if (!entry->engineSizeSelectable) {
            int kind = LpGame->ui->manufacturers[entry->manufacturer].availability;
            if (kind != 2 && kind != 3 && (kind != 10 || !(LpGame->mode.bikeUnlockFlags & 1)))
                continue;
        }
        int flags = LpGame->mode.lobbyPresetFlags;
        if (!flags) {
            sprintf(text, "%s %s", LpGame->ui->manufacturers[entry->manufacturer].displayName,
                    entry->displayName);
            list->AddRow(text, i, flags);
        } else {
            if (entry->engineSizeSelectable)
                continue;
            int allowed = 0;
            int byModel = flags & 4;
            if (byModel) {
                int model = LpGame->networkGameObject->bikeManufacturer;
                if ((model == entry->manufacturer || (!model && entry->manufacturer == 7)) &&
                    BikeClassOf(entry->engineSize) <= 2) {
                    allowed = 1;
                    if ((flags & 8) && i != LpGame->mode.racerChoice.bikeIndex)
                        allowed = 0;
                }
            }
            if (!(flags & 8) && !byModel && BikeClassOf(entry->engineSize) <= 2)
                allowed = 1;
            if (!allowed)
                continue;
            sprintf(text, "%s %s", LpGame->ui->manufacturers[entry->manufacturer].displayName,
                    entry->displayName);
            list->AddRow(text, i, 0);
        }
        if (LpGame->mode.racerChoice.bikeIndex == i)
            bike = i;
    }
    if (bike)
        list->SelectRowByData(bike);
    else
        list->SelectRow(0);
    list->Sort(1);
    list = static_cast<UIDropDownList*>(self->FindControl("DDLRiders", kControlDropDownList))->listPart;
    list->RemoveAllRows();
    for (int j = 0; j < LpGame->ui->riderCount; j++) {
        KrustyUIModelRecord* entry = &LpGame->ui->riders[j];
        if (entry->availability == 2 || entry->availability == 3 || entry->uiModel) {
            list->AddRow(entry->displayName, j, 0);
            if (!strcmp(LpGame->ui->riders[j].modelFile,
                        LpGame->mode.racerChoice.riderName))
                rider = j;
        }
    }
    list->SelectRowByData(rider);
}

void MPBikeRiderDlg::PaintPlateNumber(int number)
{
    BikeNumberPainter painter(LpGame->textureContext);
    for (int i = 0; i < LpGame->ui->manufacturerCount; i++)
        painter.PaintNumber(
            reinterpret_cast<D3DIMSoultreeObject*>(LpGame->ui->manufacturers[i].uiModel->modelNode), number);
}

int MPBikeRiderDlg::OnNetworkMessage(int type, void* data, int from, int to, int flags)
{
    if (type == DPSYS_HOST) {
        EnableLargestOpponent();
    } else if (from && type == kNetLobbySettings) {
        ApplyLargestOpponentClass();
        EnableLargestOpponent();
    }
    return 0;
}

void MPBikeRiderDlg::ApplyLargestOpponentClass()
{
    if (!LpGame->LpNetworkInterface->isHost) {
        UIListBox* list = static_cast<UIDropDownList*>(FindControl("LargestOpponentDropDown", kControlDropDownList))->listPart;
        list->SelectRowByData(LpGame->mode.raceSettings.maxBikeClass);
        if (BikeClassOf(((TrackGameGarageOptions*)LpGame->mode.garageOptions)->engineSize) >
                LpGame->mode.raceSettings.maxBikeClass &&
            g_LobbyLocalReady)
            static_cast<MultiPlayerDlg*>(parentDialog)->ReportReadyCleared(1);
    }
}

void MPBikeRiderDlg::EnableLargestOpponent()
{
    if (LpGame->LpNetworkInterface->isHost) {
        FindControl("LargestOpponentDropDown", kControlAny)->SetEnabled(1);
        static_cast<UIDropDownList*>(FindControl("LargestOpponentDropDown", kControlDropDownList))->GetButtonPart()->Show(1, 1);
    } else {
        FindControl("LargestOpponentDropDown", kControlAny)->SetEnabled(0);
        static_cast<UIDropDownList*>(FindControl("LargestOpponentDropDown", kControlDropDownList))->GetButtonPart()->Show(0, 1);
    }
}

int MPBikeRiderDlg::OnControlPress(ControlEvent* event, InputButtonState* entry)
{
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


// Turns the bike view, as SPBikeRiderDlg's Tick does.
//! codegen: (float) casts on the rotation angles -> SELECTGAMEPICPROCS.md#mpbikeriderdlgtick
int MPBikeRiderDlg::Tick(float frameTime)
{
    if (dialogBackground)
        dialogBackground->MarkAllDirty();
    Vector3 offset;
    Vector3 turned;
    GUIInputDevice* pointer = guiUser->pointerDevice;
    if (pointer && previewDragged && previewDragging) {
        float dx = (float)(pointer->pointerPosition.x - guiUser->pointerX);
        viewEye.y += (pointer->pointerPosition.y - guiUser->pointerY) * 0.1f;
        viewEye.y = __max(1.0f, __min(viewEye.y, 10.0f));
        offset = VectorDifference(viewEye, LpGame->ui->garageFocus);
        D3DRMVectorRotate(&turned, &offset, (Vector3*)&kVec3YAxis, (float)(dx * 0.015707964f));
        float distance = viewDistance;
        turned *= distance;
        viewEye = VectorSum(turned, LpGame->ui->garageFocus);
        LpGame->ui->garageCamera->SetFrame(&viewEye, NULL, NULL, NULL, NULL);
        LpGame->ui->garageCamera->LookAt(viewTarget);
        previewDragged = 1;
    } else if (!previewDragged) {
        offset = VectorDifference(viewEye, LpGame->ui->garageFocus);
        D3DRMVectorRotate(&turned, &offset, (Vector3*)&kVec3YAxis, (float)(frameTime * 0.39269909f));
        turned *= viewDistance;
        viewEye = VectorSum(turned, LpGame->ui->garageFocus);
        LpGame->ui->garageCamera->SetFrame(&viewEye, NULL, NULL, NULL, NULL);
        LpGame->ui->garageCamera->LookAt(viewTarget);
    }
    LpGame->ui->riderPreview->AdvanceMotionInterpolated(frameTime, 0, NULL);
    LpGame->ui->garageCharacter->AdvanceMotionInterpolated(frameTime, 0, NULL);
    if (idleMotionPlaying && rand() % 200 == 1) {
        UIListBox* bikes = static_cast<UIDropDownList*>(FindControl("DDLBikes", kControlDropDownList))->listPart;
        bikes->GetRowData(-1);
        switch (rand() % 3) {
        case 0:
            LpGame->ui->riderPreview->SetMotionByName("LookLeftR");
            break;
        case 1:
            LpGame->ui->riderPreview->SetMotionByName("LookRightR");
            break;
        case 2:
            LpGame->ui->riderPreview->SetMotionByName("StretchR");
            break;
        }
        idleMotionPlaying = 0;
    }
    if (!idleMotionPlaying && LpGame->ui->riderPreview->motionStopped) {
        UIListBox* bikes = static_cast<UIDropDownList*>(FindControl("DDLBikes", kControlDropDownList))->listPart;
        KrustyUI* ui = LpGame->ui;
        KrustyUIModelRecord* model =
            &ui->manufacturers[ui->bikes[bikes->GetRowData(-1)].manufacturer];
        model->uiModel->SetMotionByName("WaitB");
        LpGame->ui->riderPreview->SetMotionByName("WaitR");
        idleMotionPlaying = 1;
    }
    if (dialogBackground)
        dialogBackground->SetRegionRect(previewRegion, (CameraRect*)&previewArea);
    return UIDialog::Tick(frameTime);
}

//! codegen: KrustyUI read again after each model is hidden -> SELECTGAMEPICPROCS.md#mpbikeriderdlgapplychosenbike
void MPBikeRiderDlg::ApplyChosenBike()
{
    char text[12];
    UIListBox* bikes = static_cast<UIDropDownList*>(FindControl("DDLBikes", kControlDropDownList))->listPart;
    KrustyUI* ui = LpGame->ui;
    KrustyUIBikeRecord* bike = &ui->bikes[bikes->GetRowData(-1)];
    KrustyUIModelRecord* model = &ui->manufacturers[bike->manufacturer];
    int i;
    for (i = 0; i < ui->manufacturerCount; i++) {
        ui->manufacturers[i].uiModel->Disable();
        ui = LpGame->ui;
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
    LpGame->mode.racerChoice.bikeIndex = bikes->GetRowData(-1);
    if (bike->engineSizeSelectable) {
        UIListBox* sizes = static_cast<UIDropDownList*>(FindControl("DDLEngineSize", kControlDropDownList))->listPart;
        int size = sizes->GetRowData(-1);
        GARAGE_SETTINGS->engineSize = g_BikeClassEngineSizes[size];
        GARAGE_SETTINGS->fourStroke = size == 2 || size == 4 ? 1 : 0;
        APPLY_BIKE_CLASS(size, i);
        LpGame->ui->bikes[LpGame->mode.racerChoice.bikeIndex]
            .engineSize = GARAGE_SETTINGS->engineSize;
        LpGame->ui->bikes[LpGame->mode.racerChoice.bikeIndex]
            .fourStroke = GARAGE_SETTINGS->fourStroke;
    } else {
        int row = bikes->GetRowData(-1);
        GARAGE_SETTINGS->engineSize = LpGame->ui->bikes[row].engineSize;
        GARAGE_SETTINGS->fourStroke = LpGame->ui->bikes[row].fourStroke;
        int bikeClass = BikeClassOf(GARAGE_SETTINGS->engineSize);
        APPLY_BIKE_CLASS(bikeClass, i);
    }
    UIEditBox* plate = static_cast<UIEditBox*>(FindControl("EditPlateNumber", kControlEditBox));
    if (LpGame->mode.lobbyRank > 0 && LpGame->mode.lobbyRank < 101) {
        LpGame->mode.plateNumber = LpGame->mode.lobbyRank;
        sprintf(text, "%d", LpGame->mode.plateNumber);
    } else {
        _itoa(LpGame->mode.plateNumber, text, 10);
    }
    plate->SetEditText(text);
}

void MPBikeRiderDlg::SyncValues(int apply)
{
    if (!apply)
        return;
    {
        int length = strlen("");
        int count = min(0x3f, length);
        strncpy(LpGame->mode.racerChoice.bikeModel, "", count);
        LpGame->mode.racerChoice.bikeModel[count] = 0;
    }
    UIListBox* list = static_cast<UIDropDownList*>(FindControl("DDLBikes", kControlDropDownList))->listPart;
    int bike = list->GetRowData(-1);
    {
        KrustyUIBikeRecord* bikes = LpGame->ui->bikes;
        char* name = LpGame->ui->manufacturers[bikes[bike].manufacturer].modelFile;
        int length = strlen(name);
        int count = min(0x3f, length);
        strncpy(LpGame->mode.racerChoice.bikeModel, name, count);
        LpGame->mode.racerChoice.bikeModel[count] = 0;
    }
    {
        char* name = LpGame->ui->bikes[bike].texture;
        int length = strlen(name);
        int count = min(0x3f, length);
        strncpy(LpGame->mode.racerChoice.bikeName, name, count);
        LpGame->mode.racerChoice.bikeName[count] = 0;
    }
    {
        int length = strlen("");
        int count = min(0x3f, length);
        strncpy(LpGame->mode.racerChoice.riderName, "", count);
        LpGame->mode.racerChoice.riderName[count] = 0;
    }
    list = static_cast<UIDropDownList*>(FindControl("DDLRiders", kControlDropDownList))->listPart;
    int rider = list->GetRowData(-1);
    {
        char* name = LpGame->ui->riders[rider].modelFile;
        int length = strlen(name);
        int count = min(0x3f, length);
        strncpy(LpGame->mode.racerChoice.riderName, name, count);
        LpGame->mode.racerChoice.riderName[count] = 0;
    }
}

void MPOptionsDlg::HandleEvent(DialogEvent* event)
{
    char text[0x80];
    switch (event->kind) {
    case kDialogCommand:
        if (!_stricmp("ChkRecordRace", event->controlName))
            event->control->SyncBoundValue(1);
        break;
    case kDialogInit: {
        FindControl("FastFinishesCheckBox", kControlAny)->BindValue(&LpGame->mode.raceSettings.shortTimeLimit);
        FindControl("ChkTreeCollision", kControlAny)->BindValue(&LpGame->mode.raceSettings.treeCollision);
        FindControl("ChkRiderCollision", kControlAny)->BindValue(&LpGame->mode.raceSettings.riderCollision);
        FindControl("RadLODEasy", kControlAny)->BindValue(&LpGame->mode.difficulty);
        FindControl("ChkRecordRace", kControlAny)->Show(0, 1);
        static_cast<UIEditBox*>(FindControl("EditMaxAIBikes", kControlEditBox))->SetAcceptedCharacters("0123456789");
        UIEditBox* edit = static_cast<UIEditBox*>(FindControl("EditMaxAIBikes", kControlEditBox));
        edit->SetEditText(_itoa(LpGame->mode.maxAIBikes, text, 10));
        UpdateBoundValues(0);
        EnableHostOptions();
        break;
    }
    case kDialogClose:
    {
        UIEditBox* edit = static_cast<UIEditBox*>(FindControl("EditMaxAIBikes", kControlEditBox));
        LpGame->mode.maxAIBikes = atoi(edit->GetEditText(text, 0x80));
    }
        break;
    }
}

int MPOptionsDlg::OnNetworkMessage(int type, void* data, int from, int to, int flags)
{
    if (from && type == kNetLobbySettings) {
        RefreshValues();
        EnableHostOptions();
    }
    return 0;
}

// Does nothing.
//! order: an identical-code fold, so its place is unknown -> UNITS.md#definition-order
void MPOptionsDlg::SyncValues(int)
{
}

void MPOptionsDlg::RefreshValues()
{
    UpdateBoundValues(0);
}

void MPOptionsDlg::EnableHostOptions()
{
    EnableGroup(0x3f3, LpGame->LpNetworkInterface->isHost &&
                                     !LpGame->mode.lobbyPresetFlags);
    if (LpGame->mode.raceSettings.eventType == kEventTag)
        FindControl("ChkRecordRace", kControlAny)->SetEnabled(0);
    else
        FindControl("ChkRecordRace", kControlAny)->SetEnabled(1);
}

// These four are the same as SPBikeRiderDlg's and PCCentralBikeRiderDlg's.

//! order: an identical-code fold, so its place is unknown -> UNITS.md#definition-order
int MPBikeRiderDlg::OnControlRelease(ControlEvent* event, InputButtonState* entry)
{
    if (event->kind == 1 && event->control == 0)
        previewDragging = 0;
    return UIDialog::OnControlRelease(event, entry);
}

// Marks the rider as changed.
//! order: an identical-code fold, so its place is unknown -> UNITS.md#definition-order
void MPBikeRiderDlg::ApplyChosenRider()
{
    riderChanged = 1;
}

//! order: an identical-code fold, so its place is unknown -> UNITS.md#definition-order
void MPBikeRiderDlg::MarkPendingRelease()
{
    LpGame->ui->HideScene();
    UIDialog::MarkPendingRelease();
}

// D3DIMSoultreeObject, for RenderPre3D's texture replacement below.
#include "D3DIMSoulTree.h"

//! order: an identical-code fold, so its place is unknown -> UNITS.md#definition-order
int MPBikeRiderDlg::RenderPre3D()
{
    if (bikeChanged) {
        UIListBox* list = static_cast<UIDropDownList*>(FindControl("DDLBikes", kControlDropDownList))->listPart;
        KrustyUI* ui = LpGame->ui;
        int bike = list->GetRowData(-1);
        KrustyUIBikeRecord* entry = &ui->bikes[bike];
        reinterpret_cast<D3DIMSoultreeObject*>(ui->manufacturers[entry->manufacturer].uiModel->modelNode)
            ->ReplaceMaterialTexture(0, entry->texture, reinterpret_cast<TextureContext*>(&LpGame->textureContext));
        bikeChanged = 0;
    }
    if (riderChanged) {
        UIListBox* list = static_cast<UIDropDownList*>(FindControl("DDLRiders", kControlDropDownList))->listPart;
        KrustyUI* ui = LpGame->ui;
        KrustyUIModelRecord* rider = &ui->riders[list->GetRowData(-1)];
        reinterpret_cast<D3DIMSoultreeObject*>(ui->riderPreview->modelNode)
            ->ReplaceMaterialTexture(0, rider->modelFile, reinterpret_cast<TextureContext*>(&LpGame->textureContext));
        riderChanged = 0;
    }
    return UIDialog::RenderPre3D();
}
