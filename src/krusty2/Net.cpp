// Net.cpp
//
// The network game's DirectPlay layer: starting DirectPlay from a lobby or
// the network dialogs, sessions, players and groups, the ring of received
// messages, guaranteed delivery with acknowledgements, keep-alives, file
// transfers and the enumerations the network dialogs list. It also holds the
// WinSock client that sends debug messages.

#include <windows.h>
#include <stdio.h>
#include <string.h>
#include <process.h>

#include "TrackGame.h"
#include "Net.h"
#include "DirectPlayMessages.h"
#include "NetMessageType.h"
#include "SdkCompat.h"

#define NET_LOCK(cs) ((CRITICAL_SECTION*)&(cs))

// The zero vector and the three unit axes. Nothing in this file reads them.
//! codegen: unused; these four give retail's initializers -> NET.md#the-vector-constants
struct NetConstVec3 {
    float x, y, z;
    NetConstVec3(float x_, float y_, float z_) { x = x_; y = y_; z = z_; }
};
static const NetConstVec3 kVec3Zero = NetConstVec3(0.0f, 0.0f, 0.0f);
static const NetConstVec3 kVec3XAxis = NetConstVec3(1.0f, 0.0f, 0.0f);
static const NetConstVec3 kVec3YAxis = NetConstVec3(0.0f, 1.0f, 0.0f);
static const NetConstVec3 kVec3ZAxis = NetConstVec3(0.0f, 0.0f, 1.0f);

// Reports a DirectPlay error with its source position.
void ReportDirectPlayError(long result, const char* file, int line);

// The receive thread (NetThread.cpp).
unsigned int __stdcall ReceiveThreadProc(void* net);

// dplay.h/dplobby.h GUIDs.
extern "C" const GUID CLSID_DirectPlay;
extern "C" const GUID IID_IDirectPlay4A;
extern "C" const GUID IID_IDirectPlayLobby3A;
extern "C" const GUID DPSPGUID_IPX;
extern "C" const GUID DPSPGUID_TCPIP;
extern "C" const GUID DPSPGUID_SERIAL;
extern "C" const GUID DPSPGUID_MODEM;
extern "C" const GUID DPAID_INet;
extern "C" const GUID DPAID_ServiceProvider;
extern "C" const GUID DPAID_Modem;
extern "C" const GUID DPAID_Phone;
extern "C" const GUID DPAID_INetPort;
extern "C" const GUID DPAID_ComPort;

// One element of a DirectPlay address (DPCOMPOUNDADDRESSELEMENT).
struct NetAddressElement {
    GUID type;
    unsigned long size;
    void* data;
};

// The application GUID passed to Open and EnumConnections.
extern const GUID g_NetApplicationGuid;

int __stdcall EnumConnectionsCallback(const GUID* provider, void* connection, unsigned long size,
                                    const NetName* name, unsigned long flags, void* context);
int __stdcall EnumSessionsCallback(const NetSessionDesc* desc, unsigned long* timeout,
                                    unsigned long flags, void* context);
int __stdcall EnumPlayersCallback(unsigned long id, unsigned long type, const NetName* name,
                                    unsigned long flags, void* context);

// EnumAddress callback; copies the INet address string.
int __stdcall EnumAddressCallback(const GUID& type, unsigned long size, const void* data,
                                    void* context)
{
    if (type == DPAID_INet)
        strcpy((char*)context, (const char*)data);
    return 1;
}

NetMessage::NetMessage()
{
    type = 0;
    from = 0;
    to = 0;
    flags = 0;
    size = 0;
    memset(data, 0, sizeof(data));
}

void NetMessage::Set(void* source, unsigned int length, int sender, int receiver, int messageFlags)
{
    char text[256];

    if (!sender)
        type = *(int*)source;
    else
        type = *(unsigned char*)source;
    from = sender;
    to = receiver;
    flags = messageFlags;
    size = length;
    memcpy(data, source, length);
    if (length >= NET_MAX_GENERIC_MSG_SIZE)
        sprintf(text, "dwMsgSize (%d)NET_MAX_GENERIC_MSG_SIZE not large enough\n", length);
}

NetIncomingMessage::NetIncomingMessage()
{
}

void NetIncomingMessage::SetReceived(void* source, unsigned int length, int sender, int receiver)
{
    Set(source, length, sender, receiver, 0);
}

NetPendingMessage::NetPendingMessage()
{
    memset(this, 0, sizeof(NetMessage));
    sendSize = 0;
    resendTimer = 0;
    next = NULL;
    field_0x900 = 0;
}

// data[2..3] carry the sequence number.
int NetPendingMessage::SetPending(int messageType, short sequence, void* source,
                                  unsigned int length, int sender, int receiver)
{
    Set(source, length, sender, receiver, 0);
    type = messageType;
    short* header = (short*)data;
    header[1] = sequence;
    sendSize = length;
    resendTimer = 0;
    next = NULL;
    return 1;
}

NetPendingList::NetPendingList()
{
    head = NULL;
}

NetPendingList::~NetPendingList()
{
    NetPendingMessage* message = head;
    while (message) {
        NetPendingMessage* current = message;
        message = message->next;
        delete current;
    }
}

// Appends a guaranteed message.
void NetPendingList::Append(int type, short sequence, void* data,
                                           unsigned int size, int from, int to)
{
    if (!head) {
        NetPendingMessage* message = new(__FILE__, 209) NetPendingMessage;
        if (message && message->SetPending(type, sequence, data, size, from, to))
            head = message;
        return;
    }
    NetPendingMessage* last;
    for (NetPendingMessage* message = head; message; message = message->next)
        last = message;
    last->next = new(__FILE__, 218) NetPendingMessage;
    if (last->next)
        last->next->SetPending(type, sequence, data, size, from, to);
}

// Resends every message unacknowledged for four seconds.
long NetPendingList::ResendExpired(NetworkInterface* net, float elapsed)
{
    long result = 0;
    for (NetPendingMessage* message = head; message; message = message->next) {
        message->resendTimer += LpGame->frameTime;
        if (message->resendTimer > 4.0f) {
            result = net->LpDirectPlayX->SendEx(message->from, message->to,
                                             DPSEND_ASYNC | DPSEND_NOSENDCOMPLETEMSG, message->data,
                                             message->sendSize, 0, 0, NULL, NULL);
            if (result == DPERR_INVALIDPLAYER)
                return DPERR_INVALIDPLAYER;
            if (result != 0 && result != DPERR_PENDING)
                ReportDirectPlayError(result, __FILE__, 269);
            message->resendTimer = 0;
        }
    }
    return result;
}

// Drops the acknowledged message.
void NetPendingList::Acknowledge(short sequence)
{
    if (!head)
        return;
    NetPendingMessage* message = head;
    NetPendingMessage* previous = message;
    while (message) {
        if (*(short*)&message->data[2] == sequence)
            break;
        previous = message;
        message = message->next;
    }
    if (!message)
        return;
    if (head == message) {
        head = message->next;
        delete message;
    } else {
        previous->next = message->next;
        delete message;
    }
}

NetPlayer::NetPlayer(int playerId, const char* playerName)
{
    id = playerId;
    int length = strlen(playerName);
    int count = min(15, length);
    strncpy(name, playerName, count);
    name[count] = 0;
    pending = new(__FILE__, 314) NetPendingList;
    lastKeepAliveTime = 0;
    next = NULL;
}

NetPlayer::~NetPlayer()
{
    if (pending)
        delete pending;
}

NetFile::NetFile()
{
    data = NULL;
    chunkReceived = NULL;
    size = 0;
    strcpy(name, "");
    sourceId = 0;
    destination = 0;
    chunkCount = 0;
    chunksDone = 0;
    onComplete = NULL;
    onCompleteContext = NULL;
    sending = 0;
    receiving = 0;
    sent = 0;
    received = 0;
}

NetFile::~NetFile()
{
    if (data)
        DebugFree(data, __FILE__, 347);
    if (chunkReceived)
        delete chunkReceived;
}

void NetFile::Update(float elapsed)
{
    if (sending)
        SendNextChunk();
}

// Sends the next chunk.
void NetFile::SendNextChunk()
{
    NetFileChunk chunk;

    sourceId = 0;
    int offset = chunksDone * sizeof(chunk.data);
    int count = size - offset;
    if (count >= (int)sizeof(chunk.data))
        count = sizeof(chunk.data);
    chunk.byteCount = count;
    memcpy(chunk.data, data + offset, count);
    chunk.index = chunksDone;
    LpGame->LpNetworkInterface->Send(kNetFileChunk, &chunk, sizeof(chunk), 0,
                                                             destination);
    chunksDone++;
    if (chunksDone >= chunkCount) {
        sending = 0;
        sent = 1;
        onComplete(onCompleteContext);
    }
}

// Starts receiving the announced file.
void NetFile::BeginReceive(int id, NetFileHeader* header)
{
    sourceId = id;
    int length = strlen(header->name);
    int count = min(0x103, length);
    strncpy(name, header->name, count);
    name[count] = 0;
    size = header->size;
    if (data)
        DebugFree(data, __FILE__, 497);
    data = (char*)DebugMalloc(size, __FILE__, 499);
    chunkCount = size / (int)sizeof(((NetFileChunk*)NULL)->data) + 1;
    chunksDone = 0;
    chunkReceived = new(__FILE__, 503) int[chunkCount];
    for (int i = 0; i < chunkCount; i++)
        chunkReceived[i] = 0;
    receiving = 1;
}

// Stores a received chunk.
void NetFile::ReceiveChunk(int id, NetFileChunk* chunk)
{
    if (sourceId != id)
        return;
    if (chunkReceived[chunk->index])
        return;
    chunkReceived[chunk->index] = 1;
    memcpy(data + chunk->index * sizeof(chunk->data), chunk->data,
           chunk->byteCount);
    chunksDone++;
    if (chunksDone == chunkCount) {
        receiving = 0;
        Save();
        DebugFree(data, __FILE__, 534);
        data = NULL;
        received = 1;
    }
}

// Writes the received file.
void NetFile::Save()
{
    FILE* file = fopen(name, "wb");
    if (file) {
        fwrite(data, 1, size, file);
        fclose(file);
    }
}

NetworkInterface::NetworkInterface()
{
    LpDirectPlayX = NULL;
    lobby = NULL;
    localPlayer = 0;
    isHost = 0;
    lobbyConnected = 0;
    connectionMode = 0;
    receiveThread = NULL;
    receiveThreadId = 0;
    receiveEvent = NULL;
    quitEvent = NULL;
    keepAliveEvent = NULL;
    players = NULL;
    messages = NULL;
    ringFull = 0;
    wrappedMessages = 0;
    nextMessage = 0;
    nextSequence = 0;
    InitializeCriticalSection(NET_LOCK(lock));
    InitializeCriticalSection(NET_LOCK(keepAliveLock));
    keepAliveRunning = 0;
    keepAliveTimeout = 0;
    keepAliveInterval = 0;
    for (int i = 0; i < 8; i++)
        removedPlayers[i] = 0;
    memset(&guaranteedCaps, 0, sizeof(guaranteedCaps));
    memset(&caps, 0, sizeof(caps));
    providerKind = 0;
    serverPlayer = 0;
    group = 0;
}

NetworkInterface::~NetworkInterface()
{
    Shutdown();
    EnterCriticalSection(NET_LOCK(lock));
    NetPlayer* player = players;
    while (player) {
        NetPlayer* current = player;
        player = player->next;
        delete current;
    }
    if (messages) {
        delete messages;
        messages = NULL;
    }
    for (int i = 0; i < files.m_count; i++) {
        NetFile* file = files.Get(i);
        if (file)
            delete file;
    }
    files.Clear();
    LeaveCriticalSection(NET_LOCK(lock));
    DeleteCriticalSection(NET_LOCK(lock));
    DeleteCriticalSection(NET_LOCK(keepAliveLock));
}

// Starts DirectPlay in connection `mode` (1..4); 0 or an HRESULT.
long NetworkInterface::Initialize(int mode)
{
    PlayerInfoType found[7];
    int count;
    long result;

    connectionMode = mode;
    receiveEvent = CreateEventA(NULL, FALSE, FALSE, NULL);
    quitEvent = CreateEventA(NULL, FALSE, FALSE, NULL);
    keepAliveEvent = CreateEventA(NULL, FALSE, FALSE, NULL);
    if (!receiveEvent || !quitEvent || !keepAliveEvent)
        goto outOfMemory;
    messages = new(__FILE__, 650) NetMessage[0x100];
    if (!messages)
        goto outOfMemory;
    receiveThread = (void*)_beginthreadex(NULL, 0, ReceiveThreadProc, this, 0, &receiveThreadId);
    if (!receiveThread)
        goto outOfMemory;
    result = ConnectUsingLobby();
    if (result < 0 && (mode == 4 || result != DPERR_NOTLOBBIED))
        goto failed;
    if (!lobbyConnected) {
        result = CoCreateInstance(CLSID_DirectPlay, NULL, CLSCTX_INPROC_SERVER, IID_IDirectPlay4A,
                                  (void**)&LpDirectPlayX);
        if (result < 0)
            goto failed;
    }
    if (lobbyConnected) {
        if (isHost) {
            if (!CreateGroup(localPlayer))
                goto failed;
        } else {
            if (!FindGroup())
                goto failed;
        }
    }
    if (EnumPlayers(NULL, found, &count) >= 0) {
        for (int i = 0; i < count; i++)
            AddPlayer(found[i].id, found[i].name);
    }
    if (connectionMode == 3 && isHost)
        heldMessages.Init(16, 16);
    files.Init(2, 1);
    return 0;

outOfMemory:
    result = DPERR_OUTOFMEMORY;
failed:
    Shutdown();
    return result;
}

// DirectPlay's lobby factory, imported from DPLAYX.DLL.
extern "C" long __stdcall DirectPlayLobbyCreateA(GUID* provider,
                                                 IDirectPlayLobby3A** lobby,
                                                 void* outer, void* data,
                                                 unsigned long dataSize);

// Copies a literal error text into `error`, truncated to 255 characters.
#define NET_ERROR_TEXT(error, text)                                      \
    {                                                                    \
        int length = strlen(text);                                       \
        int count = length > 255 ? 255 : length;                         \
        strncpy(error, text, count);                                     \
        error[count] = 0;                                                \
    }

// Connects with the settings of a lobby that launched the game.
//! codegen: the size query's own failure test; the interfaces in retail's zero-store order -> NET.md#networkinterfaceconnectusinglobby
long NetworkInterface::ConnectUsingLobby()
{
    IDirectPlay4A* baseDirectPlay = NULL;
    IDirectPlay4A* directPlay4 = NULL;
    IDirectPlayLobby3A* baseLobby = NULL;
    NetConnection* connection = NULL;
    unsigned long size;
    unsigned long flags;
    char error[256];
    long result;

    strcpy(error, "");
    result = DirectPlayLobbyCreateA(NULL, &baseLobby, NULL, NULL, 0);
    if (result < 0) {
        NET_ERROR_TEXT(error, "Error: ConnectUsingLobby::DirectPlayLobbyCreate");
        goto failed;
    }
    result = baseLobby->QueryInterface(IID_IDirectPlayLobby3A, (void**)&lobby);
    if (result < 0) {
        NET_ERROR_TEXT(error, "Error: ConnectUsingLobby::QueryInterface");
        goto failed;
    }
    result = lobby->GetConnectionSettings(0, NULL, &size);
    if (result < 0 && result != DPERR_BUFFERTOOSMALL) {
        NET_ERROR_TEXT(error, "Error: ConnectUsingLobby::GetConnectionSettings");
        goto failed;
    }
    connection = (NetConnection*)DebugMalloc(size, __FILE__, 778);
    if (!connection) {
        result = DPERR_OUTOFMEMORY;
        NET_ERROR_TEXT(error, "DPERR_OUTOFMEMORY");
        goto failed;
    }
    result = lobby->GetConnectionSettings(0, connection, &size);
    if (result < 0) {
        NET_ERROR_TEXT(error, "Error: ConnectUsingLobby::GetConnectionSettings");
        goto failed;
    }
    GetSessionFlags(&flags);
    connection->session->flags = flags;
    connection->session->maxPlayers = 8;
    result = lobby->SetConnectionSettings(0, 0, connection);
    if (result < 0) {
        NET_ERROR_TEXT(error, "Error: ConnectUsingLobby::SetConnectionSettings");
        goto failed;
    }
    result = lobby->Connect(0, &baseDirectPlay, NULL);
    if (result < 0) {
        NET_ERROR_TEXT(error, "Error: ConnectUsingLobby::Connect");
        goto failed;
    }
    result = baseDirectPlay->QueryInterface(IID_IDirectPlay4A, (void**)&directPlay4);
    if (result < 0) {
        NET_ERROR_TEXT(error, "Error: ConnectUsingLobby::QueryInterface");
        goto failed;
    }
    EnterCriticalSection(NET_LOCK(lock));
    LpDirectPlayX = directPlay4;
    isHost = (connection->flags >> 1) & 1;              // DPLCONNECTION_CREATESESSION
    ReadProviderCaps((const GUID*)connection->provider);
    if (connectionMode == 2 && isHost)
        result = LpDirectPlayX->CreatePlayer((unsigned long*)&localPlayer, connection->playerName,
                                          receiveEvent, NULL, 0, DPPLAYER_SERVERPLAYER);
    else
        result = LpDirectPlayX->CreatePlayer((unsigned long*)&localPlayer, connection->playerName,
                                          receiveEvent, NULL, 0, 0);
    if (result < 0) {
        LeaveCriticalSection(NET_LOCK(lock));
        NET_ERROR_TEXT(error, "Error: ConnectUsingLobby::CreatePlayer");
        goto failed;
    }
    AddPlayer(localPlayer, connection->playerName->shortName);
    lobbyConnected = 1;
    LeaveCriticalSection(NET_LOCK(lock));
    if (baseDirectPlay) {
        baseDirectPlay->Release();
        baseDirectPlay = NULL;
    }
    if (baseLobby) {
        baseLobby->Release();
        baseLobby = NULL;
    }
    DebugFree(connection, __FILE__, 867);
    return 0;

failed:
    ReportDirectPlayError(result, __FILE__, 887);
    if (baseDirectPlay) {
        baseDirectPlay->Release();
        baseDirectPlay = NULL;
    }
    if (directPlay4) {
        directPlay4->Release();
        directPlay4 = NULL;
    }
    if (baseLobby) {
        baseLobby->Release();
        baseLobby = NULL;
    }
    if (connection)
        DebugFree(connection, __FILE__, 892);
    return result;
}

// Strips the routing trailer that SendRaw appends to a message the host is
// to pass on.
void NetworkInterface::StripMessageTrailer(unsigned char** data, unsigned long* size,
                                             int* guaranteed, int* sequence, int* target)
{
    unsigned char* message = *data;
    message[0] &= ~0x20;
    *guaranteed = message[0] >> 7;
    int trailerSize = *guaranteed ? 8 : 4;
    int* trailer = (int*)(*data - trailerSize + *size);
    *target = trailer[0];
    *sequence = *guaranteed ? trailer[0] + 1 : 0;
    *data = (unsigned char*)DebugMalloc(*size - trailerSize, __FILE__, 927);
    memcpy(*data, message, *size - trailerSize);
    DebugFree(message, __FILE__, 929);
    *size -= trailerSize;
}

// Initializes the service provider connection.
int NetworkInterface::InitializeConnection(void* connection, int, int kind)
{
    if (LpDirectPlayX->InitializeConnection(connection, 0))
        return 0;
    guaranteedCaps.size = sizeof(guaranteedCaps);
    if (LpDirectPlayX->GetCaps(&guaranteedCaps, DPGETCAPS_GUARANTEED) < 0)
        memset(&guaranteedCaps, 0, sizeof(guaranteedCaps));
    caps.size = sizeof(caps);
    if (LpDirectPlayX->GetCaps(&caps, 0) < 0)
        memset(&caps, 0, sizeof(caps));
    providerKind = kind;
    return 1;
}

// Stops the thread and releases DirectPlay.
long NetworkInterface::Shutdown()
{
    if (keepAliveRunning)
        StopKeepAlive();
    if (receiveThread) {
        SetEvent(quitEvent);
        WaitForSingleObject(receiveThread, INFINITE);
    }
    if (receiveThread) {
        CloseHandle(receiveThread);
        receiveThread = NULL;
    }
    if (receiveEvent) {
        CloseHandle(receiveEvent);
        receiveEvent = NULL;
    }
    if (quitEvent) {
        CloseHandle(quitEvent);
        quitEvent = NULL;
    }
    if (keepAliveEvent) {
        CloseHandle(keepAliveEvent);
        keepAliveEvent = NULL;
    }
    if (LpDirectPlayX) {
        if (localPlayer) {
            LpDirectPlayX->DestroyPlayer(localPlayer);
            localPlayer = 0;
        }
        LpDirectPlayX->Close();
        if (LpDirectPlayX) {
            LpDirectPlayX->Release();
            LpDirectPlayX = NULL;
        }
    }
    return 0;
}

// Builds a DirectPlay address for `provider`. The TCP/IP port element points
// at a WORD port number.
//! codegen: the port number in a WORD local, which leaves `port` unaliased -> NET.md#networkinterfacecreateaddress
int NetworkInterface::CreateAddress(GUID provider, char* address, char* port,
                                    void* comPort, void** result,
                                    unsigned long* resultSize)
{
    NetAddressElement elements[3];
    unsigned long size = 0;
    int count;
    void* buffer;

    if (provider == DPSPGUID_IPX) {
        elements[0].type = DPAID_ServiceProvider;
        elements[0].size = sizeof(GUID);
        elements[0].data = (void*)&DPSPGUID_IPX;
        count = 1;
    } else if (provider == DPSPGUID_TCPIP) {
        elements[0].type = DPAID_ServiceProvider;
        elements[0].size = sizeof(GUID);
        elements[0].data = (void*)&DPSPGUID_TCPIP;
        elements[1].type = DPAID_INet;
        elements[1].size = lstrlenA(address) + 1;
        elements[1].data = address;
        count = 2;
        if (strcmp(port, "")) {
            WORD number;
            elements[2].type = DPAID_INetPort;
            elements[2].size = 2;
            number = atoi(port);
            elements[2].data = &number;
            count = 3;
        }
    } else if (provider == DPSPGUID_MODEM) {
        elements[0].type = DPAID_ServiceProvider;
        elements[0].size = sizeof(GUID);
        elements[0].data = (void*)&DPSPGUID_MODEM;
        count = 1;
        if (strcmp(port, "")) {
            elements[1].type = DPAID_Modem;
            elements[1].size = lstrlenA(port) + 1;
            elements[1].data = port;
            count = 2;
        }
        elements[count].type = DPAID_Phone;
        elements[count].size = lstrlenA(address) + 1;
        elements[count].data = address;
        count++;
    } else if (provider == DPSPGUID_SERIAL && comPort) {
        elements[0].type = DPAID_ServiceProvider;
        elements[0].size = sizeof(GUID);
        elements[0].data = (void*)&DPSPGUID_SERIAL;
        elements[1].type = DPAID_ComPort;
        elements[1].size = 0x14;
        elements[1].data = comPort;
        count = 2;
    } else {
        return 0;
    }
    if (lobby->CreateCompoundAddress(elements, count, NULL, &size) != DPERR_BUFFERTOOSMALL)
        goto failed;
    buffer = DebugMalloc(size, __FILE__, 1115);
    if (!buffer)
        goto failed;
    if (lobby->CreateCompoundAddress(elements, count, buffer, &size) < 0) {
        DebugFree(buffer, __FILE__, 1135);
        goto failed;
    }
    *result = buffer;
    *resultSize = size;
    return 1;
failed:
    return 0;
}

// The local player's INet address.
int NetworkInterface::GetLocalAddress(char* address)
{
    strcpy(address, "");
    if (!(providerKind & 6))
        return 0;
    unsigned long size;
    long result = LpDirectPlayX->GetPlayerAddress(localPlayer, NULL, &size);
    if (result != DPERR_BUFFERTOOSMALL) {
        ReportDirectPlayError(result, __FILE__, 1158);
        return 0;
    }
    void* data = DebugMalloc(size, __FILE__, 1162);
    if (LpDirectPlayX->GetPlayerAddress(localPlayer, data, &size))
        goto failed;
    if (lobby->EnumAddress(EnumAddressCallback, data, size, address))
        goto failed;
    DebugFree(data, __FILE__, 1172);
    return 1;
failed:
    return 0;
}

// Creates and opens a session named `name`.
int NetworkInterface::CreateSession(char* name, unsigned long flags)
{
    if (!LpDirectPlayX)
        return 0;
    unsigned long sessionFlags;
    NetSessionDesc desc;
    GetSessionFlags(&sessionFlags);
    memset(&desc, 0, sizeof(desc));
    desc.size = sizeof(desc);
    desc.flags = sessionFlags;
    *(GUID*)desc.application = g_NetApplicationGuid;
    desc.maxPlayers = 8;
    desc.sessionName = name;
    if (LpDirectPlayX->Open(&desc, flags | DPOPEN_CREATE)) {
        LpDirectPlayX->Close();
        return 0;
    }
    isHost = 1;
    return 1;
}

// Joins the session `instance`.
int NetworkInterface::JoinSession(const GUID* instance, unsigned long flags)
{
    if (!LpDirectPlayX)
        return 0;
    NetSessionDesc desc;
    memset(&desc, 0, sizeof(desc));
    desc.size = sizeof(desc);
    *(GUID*)desc.instance = *instance;
    if (LpDirectPlayX->Open(&desc, flags | DPOPEN_JOIN))
        goto failed;
    isHost = 0;
    if (!FindGroup())
        goto failed;
    return 1;
failed:
    LpDirectPlayX->Close();
    return 0;
}

// Closes (value 0) or opens the session to new players.
int NetworkInterface::SetSessionJoinable(int value)
{
    unsigned long size;

    if (!LpDirectPlayX || !isHost)
        return 0;
    NetSessionDesc* desc = NULL;
    long result = LpDirectPlayX->GetSessionDesc(desc, &size);
    if (result == DPERR_BUFFERTOOSMALL) {
        desc = (NetSessionDesc*)DebugMalloc(size, __FILE__, 1254);
        if (!desc)
            return 0;
        if (LpDirectPlayX->GetSessionDesc(desc, &size))
            goto failed;
    }
    if (value)
        desc->flags &= ~DPSESSION_NEWPLAYERSDISABLED;
    else
        desc->flags |= DPSESSION_NEWPLAYERSDISABLED;
    if (LpDirectPlayX->SetSessionDesc(desc, 0))
        goto failed;
    DebugFree(desc, __FILE__, 1274);
    return 1;
failed:
    if (desc)
        DebugFree(desc, __FILE__, 1279);
    return 0;
}

// Creates the local player and joins or creates the group.
int NetworkInterface::CreateLocalPlayer(char* name)
{
    unsigned long player;

    if (!CreatePlayer(name, &player))
        goto failed;
    localPlayer = player;
    if (isHost) {
        if (!CreateGroup(player))
            goto failed;
    } else {
        FindGroup();
    }
    return 1;
failed:
    return 0;
}

int NetworkInterface::DestroyLocalPlayer()
{
    if (localPlayer) {
        int result = DestroyPlayer(localPlayer);
        localPlayer = 0;
        return result;
    }
    return 0;
}

int NetworkInterface::CreatePlayer(char* name, unsigned long* player)
{
    NetName playerName;

    if (!LpDirectPlayX)
        return 0;
    memset(&playerName, 0, sizeof(playerName));
    playerName.size = sizeof(playerName);
    playerName.shortName = name;
    playerName.longName = NULL;
    if (isHost && connectionMode == 2) {
        if (LpDirectPlayX->CreatePlayer(player, &playerName, receiveEvent, NULL, 0, DPPLAYER_SERVERPLAYER))
            goto failed;
    } else {
        if (LpDirectPlayX->CreatePlayer(player, &playerName, receiveEvent, NULL, 0, 0))
            goto failed;
    }
    return 1;
failed:
    return 0;
}

int NetworkInterface::DestroyPlayer(unsigned long player)
{
    if (LpDirectPlayX && player && LpDirectPlayX->DestroyPlayer(player) == 0)
        return 1;
    return 0;
}

int NetworkInterface::GetPlayerName(int player, char* name)
{
    strcpy(name, "");
    NetName* playerName = NULL;
    if (!QueryPlayerName(player, &playerName))
        goto failed;
    strncpy(name, playerName->shortName, 16);
    DebugFree(playerName, __FILE__, 1365);
    return 1;
failed:
    if (playerName)
        DebugFree(playerName, __FILE__, 1370);
    return 0;
}

// The player at *index, advancing *index.
NetPlayer* NetworkInterface::NextPlayer(int* index)
{
    if (!players)
        return NULL;
    NetPlayer* player = players;
    for (int i = 0; i != *index; i++) {
        if (!player)
            return NULL;
        player = player->next;
    }
    if (!player)
        return NULL;
    (*index)++;
    return player;
}

NetPlayer* NetworkInterface::FindPlayer(int id)
{
    NetPlayer* player = players;
    if (!player)
        return NULL;
    while (player) {
        if (player->id == id)
            break;
        player = player->next;
    }
    if (!player)
        return NULL;
    return player;
}

// Sends a message; types with bit 7 set are guaranteed.
int NetworkInterface::Send(int type, void* data, int size, int from, int to)
{
    if (!from)
        from = localPlayer;
    if (type & kNetGuaranteed) {
        SendGuaranteed(type, data, size, from);
    } else if (connectionMode == 3 && !isHost) {
        int target = to;
        if (!SendRaw(type, data, size, 0, from, serverPlayer, &target, sizeof(target)))
            return 0;
    } else {
        if (!SendRaw(type, data, size, 0, from, to, NULL, 0))
            return 0;
    }
    return 1;
}

int NetworkInterface::StartKeepAlive(float timeout, float interval)
{
    EnterCriticalSection(NET_LOCK(keepAliveLock));
    keepAliveRunning = 1;
    keepAliveTimeout = timeout;
    keepAliveInterval = interval;
    int index = 0;
    unsigned int time = ReadClock();
    NetPlayer* player;
    while ((player = NextPlayer(&index)) != NULL)
        player->lastKeepAliveTime = time;
    LeaveCriticalSection(NET_LOCK(keepAliveLock));
    SetEvent(keepAliveEvent);
    return 1;
}

int NetworkInterface::StopKeepAlive()
{
    EnterCriticalSection(NET_LOCK(keepAliveLock));
    keepAliveRunning = 0;
    LeaveCriticalSection(NET_LOCK(keepAliveLock));
    return 1;
}

// Adds a player unless known or removed.
void NetworkInterface::AddPlayer(int id, const char* name)
{
    for (int i = 0; i < 8; i++) {
        if (id == removedPlayers[i])
            return;
    }
    if (!players) {
        players = new(__FILE__, 1595) NetPlayer(id, name);
        return;
    }
    NetPlayer* last;
    NetPlayer* player = players;
    while (player) {
        if (player->id == id)
            return;
        last = player;
        player = player->next;
    }
    last->next = new(__FILE__, 1603) NetPlayer(id, name);
}

// Removes a player and remembers its id.
void NetworkInterface::RemovePlayer(int id)
{
    if (!players)
        return;
    NetPlayer* player = players;
    NetPlayer* previous = player;
    while (player) {
        if (player->id == id)
            break;
        previous = player;
        player = player->next;
    }
    if (!player)
        return;
    if (players == player)
        players = player->next;
    else
        previous->next = player->next;
    for (int i = 0; i < 8; i++) {
        if (!removedPlayers[i]) {
            removedPlayers[i] = player->id;
            break;
        }
    }
    delete player;
}

// Stores a received message in the next free ring slot.
void NetworkInterface::QueueMessage(void* data, unsigned int size, int from, int to,
                                             int flags)
{
    int tries = 0;
    while (messages[nextMessage].type & 0x80) {
        nextMessage++;
        if (++tries >= 0x100) {
            ringFull = 1;
            return;
        }
        if (nextMessage >= 0x100) {
            nextMessage = 0;
            wrappedMessages = 0x100;
            ringFull = 1;
        }
    }
    if (!from)
        messages[nextMessage].Set(data, size, 0, to, flags);
    else
        messages[nextMessage].Set(data, size, from, to, flags);
    nextMessage++;
    if (nextMessage >= 0x100) {
        nextMessage = 0;
        wrappedMessages = 0x100;
        ringFull = 1;
    }
}

// Sends a guaranteed message to every other player.
void NetworkInterface::SendGuaranteed(int type, void* data, int size, int from)
{
    EnterCriticalSection(NET_LOCK(lock));
    for (NetPlayer* player = players; player; player = player->next) {
        if (player->id && localPlayer != player->id) {
            SendRaw(type, data, size, nextSequence, from, player->id, NULL, 0);
            player->pending->Append(type, nextSequence, data, size, from,
                                                      player->id);
            nextSequence++;
        }
    }
    LeaveCriticalSection(NET_LOCK(lock));
}

// Resends pending messages; drops a player DirectPlay no longer knows.
// `elapsed` is Update's frame time or the receive thread's seconds since its
// last keep-alive pass. lostPlayer is set only when a player is lost.
//! codegen: lostPlayer left uninitialised, for retail's load of the argument -> NET.md#networkinterfaceresendpending
void NetworkInterface::ResendPending(float elapsed)
{
    int lost = 0;
    NetPlayer* player = players;
    if (!player)
        return;
    int lostPlayer;
    for (; player; player = player->next) {
        if (player->pending->ResendExpired(this, elapsed) == DPERR_INVALIDPLAYER) {
            lostPlayer = player->id;
            lost = 1;
        }
    }
    if (lost)
        RemovePlayer(lostPlayer);
}

// An acknowledgement for `sequence`.
void NetworkInterface::AcknowledgeMessage(short sequence)
{
    for (NetPlayer* player = players; player; player = player->next) {
        if (localPlayer != player->id)
            player->pending->Acknowledge(sequence);
    }
}

// The host creates the group and joins it.
int NetworkInterface::CreateGroup(unsigned long player)
{
    if (LpDirectPlayX->CreateGroup(&group, NULL, NULL, 0, 0))
        goto failed;
    if (LpDirectPlayX->AddPlayerToGroup(group, player))
        goto failed;
    serverPlayer = player;
    return 1;
failed:
    return 0;
}

// A client finds the group and its server player.
int NetworkInterface::FindGroup()
{
    if (LpDirectPlayX->EnumGroups(NULL, (void*)EnumGroupsCallback, this, 0))
        goto failed;
    if (group &&
        LpDirectPlayX->EnumGroupPlayers(group, NULL, (void*)EnumGroupPlayersCallback, this, 0))
        goto failed;
    return 1;
failed:
    return 0;
}

int __stdcall NetworkInterface::EnumGroupsCallback(unsigned long id, unsigned long type,
                                                      const NetName* name, unsigned long flags,
                                                      void* context)
{
    ((NetworkInterface*)context)->group = id;
    return 1;
}

int __stdcall NetworkInterface::EnumGroupPlayersCallback(unsigned long id, unsigned long type,
                                                      const NetName* name, unsigned long flags,
                                                      void* context)
{
    ((NetworkInterface*)context)->serverPlayer = id;
    return 1;
}

// DPSESSION flags for the connection mode.
void NetworkInterface::GetSessionFlags(unsigned long* flags)
{
    *flags = DPSESSION_KEEPALIVE | DPSESSION_DIRECTPLAYPROTOCOL | DPSESSION_OPTIMIZELATENCY;
    switch (connectionMode) {
    case 1:
    case 4:
        *flags = DPSESSION_MIGRATEHOST | DPSESSION_KEEPALIVE | DPSESSION_DIRECTPLAYPROTOCOL |
                 DPSESSION_OPTIMIZELATENCY;
        break;
    case 2:
        *flags = DPSESSION_KEEPALIVE | DPSESSION_CLIENTSERVER | DPSESSION_DIRECTPLAYPROTOCOL |
                 DPSESSION_OPTIMIZELATENCY;
        break;
    }
}

// The per-frame update.
int NetworkInterface::Update(float elapsed)
{
    EnterCriticalSection(NET_LOCK(lock));
    DispatchMessages(elapsed);
    if (connectionMode == 3 && isHost)
        FlushHeldMessages(elapsed);
    for (int i = 0; i < files.m_count; i++) {
        NetFile* file = files.Get(i);
        file->Update(elapsed);
        if (file->sent || file->received) {
            files.Remove(file);
            if (file)
                delete file;
        }
    }
    LeaveCriticalSection(NET_LOCK(lock));
    return 1;
}

// The ring slot at a byte offset into the received messages.
//! codegen: the slot as messages plus a byte offset, for retail's address order -> NET.md#networkinterfacedispatchmessages
static inline NetMessage& MessageAt(NetMessage* messages, int offset)
{
    return *(NetMessage*)((char*)messages + offset);
}

// Dispatches the received messages in ring order.
//! nonmatching -> NET.md#networkinterfacedispatchmessages
void NetworkInterface::DispatchMessages(float elapsed)
{
    char name[16];
    char systemName[16];
    int index;
    int last;
    int more;

    ResendPending(elapsed);
    if (nextMessage || wrappedMessages) {
        if (!wrappedMessages) {
            index = 0;
            last = nextMessage - 1;
        } else {
            index = nextMessage;
            last = nextMessage - 1;
            if (last < 0)
                last = 0xff;
        }
        do {
            more = index != last;
            int offset = index * sizeof(NetMessage);
            if (MessageAt(messages, offset).from && !FindPlayer(MessageAt(messages, offset).from) &&
                GetPlayerName(MessageAt(messages, offset).from, name))
                AddPlayer(MessageAt(messages, offset).from, name);
            if (MessageAt(messages, offset).type == kNetAcknowledge) {
                AcknowledgeMessage(*(short*)(MessageAt(messages, offset).data + 2));
            } else {
                LpGame->OnNetworkMessage(
                    MessageAt(messages, offset).type, MessageAt(messages, offset).data,
                    MessageAt(messages, offset).from, MessageAt(messages, offset).to,
                    MessageAt(messages, offset).flags);
                NetMessage* message = &messages[index];
                if (!message->from) {
                    // DirectPlay system message: type, player type, player id.
                    int* system = (int*)message->data;
                    switch (message->type) {
                    case DPSYS_CREATEPLAYERORGROUP:
                        if (system[2] && system[1] == DPPLAYERTYPE_PLAYER) {
                            GetPlayerName(system[2], systemName);
                            AddPlayer(system[2], systemName);
                        }
                        break;
                    case DPSYS_DESTROYPLAYERORGROUP:
                        RemovePlayer(system[2]);
                        break;
                    }
                }
            }
            MessageAt(messages, offset).type = 0;
            if (++index >= 0x100)
                index = 0;
        } while (more);
        nextMessage = 0;
        wrappedMessages = 0;
    }
    ringFull = 0;
}

// Sends the held messages to the group.
void NetworkInterface::FlushHeldMessages(float)
{
    for (int i = 0; i < heldMessages.m_count; i++) {
        NetIncomingMessage* message = heldMessages.Get(i);
        SendRaw(message->type, message->data, message->size, 0,
                              localPlayer, message->to, NULL, 0);
        delete message;
    }
    heldMessages.Clear();
}

// The player's DPNAME, allocated; 0 on failure.
int NetworkInterface::QueryPlayerName(int player, NetName** name)
{
    if (!LpDirectPlayX)
        return 0;
    unsigned long size;
    void* data;
    if (LpDirectPlayX->GetPlayerName(player, NULL, &size) != DPERR_BUFFERTOOSMALL)
        goto failed;
    data = DebugMalloc(size, __FILE__, 1999);
    if (!data)
        goto failed;
    if (LpDirectPlayX->GetPlayerName(player, data, &size)) {
        DebugFree(data, __FILE__, 2015);
        goto failed;
    }
    *name = (NetName*)data;
    return 1;
failed:
    return 0;
}

// Reads the session caps and the service provider kind.
void NetworkInterface::ReadProviderCaps(const GUID* provider)
{
    memset(&guaranteedCaps, 0, sizeof(guaranteedCaps));
    memset(&caps, 0, sizeof(caps));
    guaranteedCaps.size = sizeof(guaranteedCaps);
    if (LpDirectPlayX->GetCaps(&guaranteedCaps, DPGETCAPS_GUARANTEED) < 0)
        memset(&guaranteedCaps, 0, sizeof(guaranteedCaps));
    caps.size = sizeof(caps);
    if (LpDirectPlayX->GetCaps(&caps, 0) < 0) {
        memset(&caps, 0, sizeof(caps));
        return;
    }
    if (*provider == DPSPGUID_IPX)
        providerKind = 1;
    else if (*provider == DPSPGUID_MODEM)
        providerKind = 0x10;
    else if (*provider == DPSPGUID_TCPIP)
        providerKind = 4;
    else if (*provider == DPSPGUID_SERIAL)
        providerKind = 8;
}

// Sends `data`, appending `extra` when given.
int NetworkInterface::SendRaw(int type, void* data, int size, short sequence,
                                            int from, int to, void* extra, int extraSize)
{
    if (!from)
        return 1;
    unsigned char* message = (unsigned char*)data;
    long result;
    message[0] = (unsigned char)type;
    if (type & kNetGuaranteed)
        *(short*)(message + 2) = sequence;
    if (extra) {
        message[0] = (unsigned char)(type | 0x20);
        int total = size + extraSize;
        unsigned char* buffer = (unsigned char*)DebugMalloc(total, __FILE__, 2156);
        memcpy(buffer, data, size);
        memcpy(buffer + size, extra, extraSize);
        result = LpDirectPlayX->SendEx(from, to, DPSEND_ASYNC | DPSEND_NOSENDCOMPLETEMSG, buffer, total,
                                    0, 0, NULL, NULL);
        DebugFree(buffer, __FILE__, 2182);
    } else {
        result = LpDirectPlayX->SendEx(from, to, DPSEND_ASYNC | DPSEND_NOSENDCOMPLETEMSG, data, size,
                                    0, 0, NULL, NULL);
    }
    if (result && result != DPERR_PENDING) {
        ReportDirectPlayError(result, __FILE__, 2264);
        return 0;
    }
    return 1;
}

// The number of entries the enumeration callbacks have filled.
int g_EnumConnectionCount;
int g_EnumSessionCount;
int g_EnumPlayerCount;

// A WinSock stream client for debug messages (g_DebugSocket, TrackGame.h).
DebugSocket::DebugSocket()
{
    socketHandle = 0;
    field_0x08 = 1000;
    isConnected = 0;
}

DebugSocket::~DebugSocket()
{
    closesocket(socketHandle);
}

// Connects to `address`:`port`, retrying for two seconds.
int DebugSocket::Connect(const char* address, int port)
{
    sockaddr_in socketAddress;
    unsigned long nonBlocking;
    WSADATA data;

    socketPort = port;
    WSAStartup(MAKEWORD(1, 1), &data);
    socketHandle = socket(AF_INET, SOCK_STREAM, 0);
    hostent* host = gethostbyname(address);
    if (!host) {
        socketAddress.sin_family = AF_INET;
        socketAddress.sin_port = htons((unsigned short)socketPort);
        socketAddress.sin_addr.s_addr = inet_addr(address);
    } else {
        socketAddress.sin_family = AF_INET;
        socketAddress.sin_port = htons((unsigned short)socketPort);
        socketAddress.sin_addr.S_un.S_un_b.s_b1 = host->h_addr_list[0][0];
        socketAddress.sin_addr.S_un.S_un_b.s_b2 = host->h_addr_list[0][1];
        socketAddress.sin_addr.S_un.S_un_b.s_b3 = host->h_addr_list[0][2];
        socketAddress.sin_addr.S_un.S_un_b.s_b4 = host->h_addr_list[0][3];
    }
    isConnected = 0;
    lastResult = SOCKET_ERROR;
    int now = ReadClock();
    int start = now;
    while (lastResult == SOCKET_ERROR) {
        lastResult = connect(socketHandle, (sockaddr*)&socketAddress, sizeof(socketAddress));
        if (lastResult == SOCKET_ERROR)
            now = ReadClock();
        if (now - start > 2000)
            return 1;
    }
    isConnected = 1;
    lastResult = ioctlsocket(socketHandle, FIONBIO, NULL);
    nonBlocking = 1;
    lastResult = ioctlsocket(socketHandle, FIONBIO, &nonBlocking);
    return lastResult == SOCKET_ERROR;
}

// Sends `length` bytes; 0 when all were sent.
int DebugSocket::SendData(const char* data, int length)
{
    lastResult = send(socketHandle, data, length, 0);
    if (lastResult == SOCKET_ERROR) {
        lastResult = WSAGetLastError();
        return lastResult;
    }
    return lastResult == length ? 0 : -1;
}

// Sends a string.
int DebugSocket::SendText(const char* text)
{
    return SendData(text, strlen(text));
}

// Formats a DirectPlay error report.
//! retail-quirk: the report is formatted and never shown -> NET.md#reportdirectplayerror
void ReportDirectPlayError(long result, const char* file, int line)
{
    char name[256];
    char message[1024];

    switch (result) {
    case 0:
        return;
    case DPERR_UNSUPPORTED:
        sprintf(name, "DPERR_UNSUPPORTED");
        break;
    case DPERR_PENDING:
        sprintf(name, "DPERR_PENDING");
        break;
    case DPERR_NOINTERFACE:
        sprintf(name, "DPERR_NOINTERFACE");
        break;
    case DPERR_GENERIC:
        sprintf(name, "DPERR_GENERIC");
        break;
    case DPERR_NOMEMORY:
        sprintf(name, "DPERR_NOMEMORY");
        break;
    case DPERR_ACCESSDENIED:
        sprintf(name, "DPERR_ACCESSDENIED");
        break;
    case DPERR_ALREADYINITIALIZED:
        sprintf(name, "DPERR_ALREADYINITIALIZED");
        break;
    case DPERR_INVALIDPARAM:
        sprintf(name, "DPERR_INVALIDPARAM");
        break;
    case DPERR_ACTIVEPLAYERS:
        sprintf(name, "DPERR_ACTIVEPLAYERS");
        break;
    case DPERR_BUFFERTOOSMALL:
        sprintf(name, "DPERR_BUFFERTOOSMALL");
        break;
    case DPERR_CANTADDPLAYER:
        sprintf(name, "DPERR_CANTADDPLAYER");
        break;
    case DPERR_CANTCREATEGROUP:
        sprintf(name, "DPERR_CANTCREATEGROUP");
        break;
    case DPERR_CANTCREATEPLAYER:
        sprintf(name, "DPERR_CANTCREATEPLAYER");
        break;
    case DPERR_CANTCREATESESSION:
        sprintf(name, "DPERR_CANTCREATESESSION");
        break;
    case DPERR_CAPSNOTAVAILABLEYET:
        sprintf(name, "DPERR_CAPSNOTAVAILABLEYET");
        break;
    case DPERR_EXCEPTION:
        sprintf(name, "DPERR_EXCEPTION");
        break;
    case DPERR_INVALIDFLAGS:
        sprintf(name, "DPERR_INVALIDFLAGS");
        break;
    case DPERR_INVALIDOBJECT:
        sprintf(name, "DPERR_INVALIDOBJECT");
        break;
    case DPERR_INVALIDPLAYER:
        sprintf(name, "DPERR_INVALIDPLAYER");
        break;
    case DPERR_INVALIDGROUP:
        sprintf(name, "DPERR_INVALIDGROUP");
        break;
    case DPERR_NOCAPS:
        sprintf(name, "DPERR_NOCAPS");
        break;
    case DPERR_NOCONNECTION:
        sprintf(name, "DPERR_NOCONNECTION");
        break;
    case DPERR_NOMESSAGES:
        sprintf(name, "DPERR_NOMESSAGES");
        break;
    case DPERR_NONAMESERVERFOUND:
        sprintf(name, "DPERR_NONAMESERVERFOUND");
        break;
    case DPERR_NOPLAYERS:
        sprintf(name, "DPERR_NOPLAYERS");
        break;
    case DPERR_NOSESSIONS:
        sprintf(name, "DPERR_NOSESSIONS");
        break;
    case DPERR_SENDTOOBIG:
        sprintf(name, "DPERR_SENDTOOBIG");
        break;
    case DPERR_TIMEOUT:
        sprintf(name, "DPERR_TIMEOUT");
        break;
    case DPERR_UNAVAILABLE:
        sprintf(name, "DPERR_UNAVAILABLE");
        break;
    case DPERR_BUSY:
        sprintf(name, "DPERR_BUSY");
        break;
    case DPERR_USERCANCEL:
        sprintf(name, "DPERR_USERCANCEL");
        break;
    case DPERR_CANNOTCREATESERVER:
        sprintf(name, "DPERR_CANNOTCREATESERVER");
        break;
    case DPERR_PLAYERLOST:
        sprintf(name, "DPERR_PLAYERLOST");
        break;
    case DPERR_SESSIONLOST:
        sprintf(name, "DPERR_SESSIONLOST");
        break;
    case DPERR_UNINITIALIZED:
        sprintf(name, "DPERR_UNINITIALIZED");
        break;
    case DPERR_NONEWPLAYERS:
        sprintf(name, "DPERR_NONEWPLAYERS");
        break;
    case DPERR_INVALIDPASSWORD:
        sprintf(name, "DPERR_INVALIDPASSWORD");
        break;
    case DPERR_CONNECTING:
        sprintf(name, "DPERR_CONNECTING");
        break;
    case DPERR_CONNECTIONLOST:
        sprintf(name, "DPERR_CONNECTIONLOST");
        break;
    case DPERR_UNKNOWNMESSAGE:
        sprintf(name, "DPERR_UNKNOWNMESSAGE");
        break;
    case DPERR_CANCELFAILED:
        sprintf(name, "DPERR_CANCELFAILED");
        break;
    case DPERR_INVALIDPRIORITY:
        sprintf(name, "DPERR_INVALIDPRIORITY");
        break;
    case DPERR_ABORTED:
        sprintf(name, "DPERR_ABORTED");
        break;
    case DPERR_CANCELLED:
        sprintf(name, "DPERR_CANCELLED");
        break;
    case DPERR_NOTHANDLED:
        sprintf(name, "DPERR_NOTHANDLED");
        break;
    case DPERR_BUFFERTOOLARGE:
        sprintf(name, "DPERR_BUFFERTOOLARGE");
        break;
    case DPERR_INVALIDINTERFACE:
        sprintf(name, "DPERR_INVALIDINTERFACE");
        break;
    case DPERR_APPNOTSTARTED:
        sprintf(name, "DPERR_APPNOTSTARTED");
        break;
    case DPERR_CANTCREATEPROCESS:
        sprintf(name, "DPERR_CANTCREATEPROCESS");
        break;
    case DPERR_NOSERVICEPROVIDER:
        sprintf(name, "DPERR_NOSERVICEPROVIDER");
        break;
    case DPERR_SERVICEPROVIDERLOADED:
        sprintf(name, "DPERR_SERVICEPROVIDERLOADED");
        break;
    case DPERR_NOTLOBBIED:
        sprintf(name, "DPERR_NOTLOBBIED");
        break;
    case DPERR_UNKNOWNAPPLICATION:
        sprintf(name, "DPERR_UNKNOWNAPPLICATION");
        break;
    case DPERR_ALREADYREGISTERED:
        sprintf(name, "DPERR_ALREADYREGISTERED");
        break;
    case DPERR_CANTLOADSSPI:
        sprintf(name, "DPERR_CANTLOADSSPI");
        break;
    case DPERR_AUTHENTICATIONFAILED:
        sprintf(name, "DPERR_AUTHENTICATIONFAILED");
        break;
    case DPERR_NOTREGISTERED:
        sprintf(name, "DPERR_NOTREGISTERED");
        break;
    case DPERR_ENCRYPTIONFAILED:
        sprintf(name, "DPERR_ENCRYPTIONFAILED");
        break;
    case DPERR_ENCRYPTIONNOTSUPPORTED:
        sprintf(name, "DPERR_ENCRYPTIONNOTSUPPORTED");
        break;
    case DPERR_CANTLOADSECURITYPACKAGE:
        sprintf(name, "DPERR_CANTLOADSECURITYPACKAGE");
        break;
    case DPERR_SIGNFAILED:
        sprintf(name, "DPERR_SIGNFAILED");
        break;
    case DPERR_CANTLOADCAPI:
        sprintf(name, "DPERR_CANTLOADCAPI");
        break;
    case DPERR_LOGONDENIED:
        sprintf(name, "DPERR_LOGONDENIED");
        break;
    case DPERR_NOTLOGGEDIN:
        sprintf(name, "DPERR_NOTLOGGEDIN");
        break;
    default:
        sprintf(name, "Unknown Error");
        break;
    }
    sprintf(message, "\nERROR: DirectPlay (%s) in file %s at line %d\n", name, file, line);
}

void SessionInfoType::Clear()
{
    name[0] = 0;
    if (instance) {
        DebugFree(instance, __FILE__, 2472);
        instance = NULL;
    }
}

//! codegen: out of line, as SelectGamePicProcs.cpp calls it -> NET.md#playerinfotypeclear
void PlayerInfoType::Clear()
{
    id = 0;
    name[0] = 0;
}

//! codegen: out of line; the dialogs pass its address to the vector constructor -> NET.md#connectioninfotype-constructor
ConnectionInfoType::ConnectionInfoType()
{
    name[0] = 0;
    connection = NULL;
    owner = NULL;
}

void ConnectionInfoType::Reset(NetworkInterface* networkInterface)
{
    name[0] = 0;
    connection = NULL;
    owner = networkInterface;
}

// Lists up to five service provider connections.
long NetworkInterface::EnumConnections(ConnectionInfoType* connections, int* count)
{
    for (int i = 0; i < 5; i++)
        connections[i].Reset(this);
    if (!LpDirectPlayX)
        return DPERR_INVALIDOBJECT;
    g_EnumConnectionCount = 0;
    long result = LpDirectPlayX->EnumConnections(&g_NetApplicationGuid, EnumConnectionsCallback,
                                              connections, 0);
    *count = g_EnumConnectionCount;
    return result;
}

// EnumConnections callback; records connections that initialize.
int __stdcall EnumConnectionsCallback(const GUID* provider, void* connection, unsigned long size,
                                    const NetName* name, unsigned long, void* context)
{
    ConnectionInfoType* connections = (ConnectionInfoType*)context;
    IDirectPlay4A* directPlay = NULL;
    long result = 0;

    if ((*provider == DPSPGUID_IPX || *provider == DPSPGUID_MODEM ||
         *provider == DPSPGUID_TCPIP || *provider == DPSPGUID_SERIAL) &&
        *provider != DPSPGUID_SERIAL) {
        void* address;
        unsigned long addressSize;
        if (!connections->owner)
            goto failed;
        if (!connections->owner->CreateAddress(*provider, "", "", NULL, &address,
                                                             &addressSize))
            goto failed;
        result = CoCreateInstance(CLSID_DirectPlay, NULL, CLSCTX_INPROC_SERVER, IID_IDirectPlay4A,
                                  (void**)&directPlay);
        if (result)
            goto failed;
        result = directPlay->InitializeConnection(address, 0);
        if (result)
            goto failed;
    }
    {
        ConnectionInfoType* entry;
        int length = strlen(name->shortName);
        int count = min(0x103, length);
        strncpy(connections[g_EnumConnectionCount].name, name->shortName, count);
        connections[g_EnumConnectionCount].name[count] = 0;
        connections[g_EnumConnectionCount].connection = DebugMalloc(size, __FILE__, 2553);
        if (!connections[g_EnumConnectionCount].connection)
            goto failed;
        memcpy(connections[g_EnumConnectionCount].connection, connection, size);
        entry = &connections[g_EnumConnectionCount];
        *(GUID*)entry->provider = *provider;
        if (++g_EnumConnectionCount >= 5)
            return 0;
    }
failed:
    ReportDirectPlayError(result, __FILE__, 2564);
    if (directPlay)
        directPlay->Release();
    return 1;
}

// Lists up to five sessions.
long NetworkInterface::EnumSessions(SessionInfoType* sessions, int* count,
                                             unsigned long flags)
{
    if (sessions) {
        for (int i = 0; i < 5; i++)
            sessions[i].Clear();
    }
    if (!LpDirectPlayX)
        return DPERR_INVALIDOBJECT;
    NetSessionDesc desc;
    memset(&desc, 0, sizeof(desc));
    desc.size = sizeof(desc);
    *(GUID*)desc.application = g_NetApplicationGuid;
    g_EnumSessionCount = 0;
    long result = LpDirectPlayX->EnumSessions(&desc, 0, EnumSessionsCallback, sessions, flags);
    while (result == DPERR_CONNECTING)
        result = LpDirectPlayX->EnumSessions(&desc, 0, EnumSessionsCallback, sessions, flags);
    *count = g_EnumSessionCount;
    if (result < 0) {
        ReportDirectPlayError(result, __FILE__, 2665);
        return result;
    }
    return 0;
}

// EnumSessions callback.
int __stdcall EnumSessionsCallback(const NetSessionDesc* desc, unsigned long*,
                                    unsigned long flags, void* context)
{
    if (flags & DPESC_TIMEDOUT)
        return 0;
    SessionInfoType* sessions = (SessionInfoType*)context;
    if (sessions) {
        if (!desc->sessionName)
            return 0;
        int length = strlen(desc->sessionName);
        int count = min(0x103, length);
        strncpy(sessions[g_EnumSessionCount].name, desc->sessionName, count);
        sessions[g_EnumSessionCount].name[count] = 0;
        sessions[g_EnumSessionCount].instance = DebugMalloc(sizeof(GUID), __FILE__, 2616);
        GUID* instance = (GUID*)sessions[g_EnumSessionCount].instance;
        if (instance) {
            *instance = *(const GUID*)desc->instance;
            if (++g_EnumSessionCount >= 5)
                return 0;
        }
    }
    return 1;
}

// Lists up to seven players of `session`.
long NetworkInterface::EnumPlayers(GUID* session, PlayerInfoType* entries, int* count)
{
    for (int i = 0; i < 7; i++)
        entries[i].Clear();
    if (!LpDirectPlayX)
        return DPERR_INVALIDOBJECT;
    g_EnumPlayerCount = 0;
    long result = LpDirectPlayX->EnumPlayers(session, EnumPlayersCallback, entries, DPENUMPLAYERS_REMOTE);
    *count = g_EnumPlayerCount;
    return result;
}

// EnumPlayers callback.
int __stdcall EnumPlayersCallback(unsigned long id, unsigned long, const NetName* name,
                                    unsigned long, void* context)
{
    PlayerInfoType* players = (PlayerInfoType*)context;
    players[g_EnumPlayerCount].id = id;
    int length = strlen(name->shortName);
    int count = min(15, length);
    strncpy(players[g_EnumPlayerCount].name, name->shortName, count);
    players[g_EnumPlayerCount].name[count] = 0;
    return ++g_EnumPlayerCount < 7;
}
