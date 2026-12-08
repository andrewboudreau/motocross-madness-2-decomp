// MSZoneInterface.cpp
//
// The MSN Gaming Zone side of a game a lobby launched: TrackGame's
// networkGameObject asks the lobby for the race preset and the player's rank
// and reports the race's scores to the Zone. The file also defines the game's
// TrackGame.

#include <string.h>
#include <windows.h>

#include "TrackGame.h"

#include "DebugAlloc.h"
#include "SdkCompat.h"

// The zero vector and the three unit axes, the set Math3D.h gives every unit
// that includes it.
static const Vector3 kVec3Zero = Vector3(0.0f, 0.0f, 0.0f);
static const Vector3 kVec3XAxis = Vector3(1.0f, 0.0f, 0.0f);
static const Vector3 kVec3YAxis = Vector3(0.0f, 1.0f, 0.0f);
static const Vector3 kVec3ZAxis = Vector3(0.0f, 0.0f, 1.0f);

// The score object's interface and class (for CoCreateInstance), the player
// GUID sent with both queries, the application GUID (Net.cpp's too) and the
// two property tags, defined in NetworkGuids.cpp.
extern const GUID g_ZoneScoreInterfaceGuid;
extern const GUID g_ZoneScoreClassGuid;
extern const GUID g_LobbyQueryPlayerGuid;
extern const GUID g_NetApplicationGuid;
extern const GUID g_LobbyPresetPropertyGuid;  // GetLobbyPreset's
extern const GUID g_LobbyRankPropertyGuid;    // GetLobbyRank's

// Lobby system messages DPLMSG_GETPROPERTY and DPLMSG_GETPROPERTYRESPONSE
// (dplobby.h layout).
struct DPLMsgGetProperty {
    unsigned long type;
    unsigned long requestId;
    GUID player;
    GUID property;
};

struct DPLMsgGetPropertyResponse {
    unsigned long type;
    unsigned long requestId;
    GUID player;
    GUID property;
    long result;
    unsigned long dataSize;
    char data[1];
};

// The Zone's score object, which SubmitScores creates.
struct ZoneScoreInterface {
    virtual long __stdcall QueryInterface(const GUID& iid, void** result);
    virtual unsigned long __stdcall AddRef();
    virtual unsigned long __stdcall Release();
    virtual long __stdcall Initialize(const GUID* application, unsigned long count, int a, int b,
                                      int c);
    virtual long __stdcall SetPlayerResult(unsigned long index, const char* name, double score,
                                           int a, int flags);
    virtual long __stdcall UnknownMethod5();
    virtual long __stdcall SetResultData(void* a, void* b);
    virtual long __stdcall UnknownMethod7();
    virtual long __stdcall UnknownMethod8();
    virtual long __stdcall UnknownMethod9();
    virtual long __stdcall UnknownMethod10();
    virtual long __stdcall UnknownMethod11();
    virtual long __stdcall UnknownMethod12();
    virtual long __stdcall UnknownMethod13();
    virtual long __stdcall UnknownMethod14();
    virtual long __stdcall SendThroughLobby(DirectPlayLobby3A* lobby);
};

// MSZoneInterfaceBase's constructor, which TrackGame::CreateGameObjects runs
// on the networkGameObject it allocates.
//! order: an identical-code fold, so its place is unknown -> ORIGINAL_UNITS.md#definition-order
MSZoneInterfaceBase::MSZoneInterfaceBase()
{
    directPlay = NULL;
    lobby = NULL;
}

void MSZoneInterface::SetDirectPlay(DirectPlay4A* a, DirectPlayLobby3A* b)
{
    directPlay = a;
    lobby = b;
}

// Sends a GETPROPERTY request for the preset and waits up to 15 seconds for
// the answer. Returns 0 on failure; 1 otherwise (also when another message
// arrives first).
//! codegen: the response checks as separate `goto failed` tests -> LIGHTEMITTER.md#the-lobby-queries
int MSZoneInterface::GetLobbyPreset(char* buffer, unsigned int size)
{
    DPLMsgGetPropertyResponse* response;
    DPLMsgGetProperty request;
    unsigned long flags = 0;
    unsigned long responseSize = 0;
    long result;
    unsigned int start;

    response = (DPLMsgGetPropertyResponse*)DebugMalloc(0x1000, __FILE__, 57);
    responseSize = 4;
    request.type = DPLSYS_GETPROPERTY;
    request.requestId = 1;
    request.player = g_LobbyQueryPlayerGuid;
    request.property = g_LobbyPresetPropertyGuid;
    result = lobby->SendLobbyMessage(DPLMSG_STANDARD, 0, &request, sizeof(request));
    start = ReadClock();
    while (ReadClock() - start < 15000) {
        result = lobby->ReceiveLobbyMessage(0, 0, &flags, response, &responseSize);
        if (result >= 0)
            break;
        Sleep(100);
    }
    if (result < 0)
        goto failed;
    if (response->type == DPLSYS_GETPROPERTYRESPONSE) {
        if (response->result != 0)
            goto failed;
        if (response->requestId != 1)
            goto failed;
        if (memcmp(&response->property, &g_LobbyPresetPropertyGuid, sizeof(GUID)) != 0)
            goto failed;
        if (response->dataSize > size) {
failed:
            DebugFree(response, __FILE__, 118);
            return 0;
        }
        memcpy(buffer, response->data, response->dataSize);
        SendDebugMessage("\nGot Preset from The Zone\n%s\n", response->data);
    }
    DebugFree(response, __FILE__, 114);
    return 1;
}

// The same for the rank property.
//! codegen: the response checks as separate `goto failed` tests -> LIGHTEMITTER.md#the-lobby-queries
int MSZoneInterface::GetLobbyRank(char* buffer, unsigned int size)
{
    DPLMsgGetPropertyResponse* response;
    DPLMsgGetProperty request;
    unsigned long flags = 0;
    unsigned long responseSize = 0;
    long result;
    unsigned int start;

    response = (DPLMsgGetPropertyResponse*)DebugMalloc(0x1000, __FILE__, 135);
    responseSize = 4;
    request.type = DPLSYS_GETPROPERTY;
    request.requestId = 2;
    request.player = g_LobbyQueryPlayerGuid;
    request.property = g_LobbyRankPropertyGuid;
    result = lobby->SendLobbyMessage(DPLMSG_STANDARD, 0, &request, sizeof(request));
    start = ReadClock();
    while (ReadClock() - start < 15000) {
        result = lobby->ReceiveLobbyMessage(0, 0, &flags, response, &responseSize);
        if (result >= 0)
            break;
        Sleep(100);
    }
    if (result < 0)
        goto failed;
    if (response->type == DPLSYS_GETPROPERTYRESPONSE) {
        if (response->result != 0)
            goto failed;
        if (response->requestId != 2)
            goto failed;
        if (memcmp(&response->property, &g_LobbyRankPropertyGuid, sizeof(GUID)) != 0)
            goto failed;
        if (response->dataSize > size) {
failed:
            DebugFree(response, __FILE__, 198);
            return 0;
        }
        memcpy(buffer, response->data, response->dataSize);
        SendDebugMessage("\nGot Rank# from The Zone\n%s\n", response->data);
    }
    DebugFree(response, __FILE__, 194);
    return 1;
}

// Creates the score object, adds `count` players and sends the
// result through the lobby.
int MSZoneInterface::SubmitScores(unsigned int count, void* a, void* b)
{
    ZoneScoreInterface* score = NULL;
    unsigned int i;
    int flags;

    if (CoCreateInstance(g_ZoneScoreClassGuid, NULL, CLSCTX_INPROC_SERVER, g_ZoneScoreInterfaceGuid, (void**)&score) < 0)
        return 0;
    if (score->Initialize(&g_NetApplicationGuid, count, 0, 0, 0x1000) < 0)
        goto failed;
    SendDebugMessage("\nSending The RaceStatus to the Zone\n");
    for (i = 0; i < count; i++) {
        if (players[i].position == 1)
            flags = 2;
        else
            flags = players[i].position ? 4 : 16;
        if (score->SetPlayerResult(i, players[i].name, players[i].score, 0, flags) < 0)
            goto failed;
        SendDebugMessage("\nPlayer %s:%d,%d\n", players[i].name, players[i].position,
                              players[i].score);
    }
    if (score->SetResultData(a, b) < 0)
        goto failed;
    if (score->SendThroughLobby(lobby) < 0)
        goto failed;
    SendDebugMessage("Sent The Final Score to the Zone successfully\n");
    score->Release();
    return 1;

failed:
    score->Release();
    return 0;
}

// The game, and the pointer through which every unit reaches it.
//! codegen: these two after the functions, where retail initialises them -> LIGHTEMITTER.md#the-trackgame-instance
TrackGame g_TrackGameInstance;
TrackGame* g_TrackGame = &g_TrackGameInstance;
