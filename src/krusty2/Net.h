// Net.h
//
// The network game's DirectPlay layer: the DirectPlay interfaces and
// structures it calls, the messages it receives and resends, the players and
// files it keeps, the entries the network dialogs list, and NetworkInterface,
// which ties them together. It relies on Game.h for <windows.h>.
#ifndef NET_H
#define NET_H

#include "ContainerList.h"

struct _GUID;

// DirectPlay's IDirectPlay4A and IDirectPlayLobby3A, declared here because
// VC6's DPLAY.H predates IDirectPlay4.
struct IDirectPlay4A {
    virtual long __stdcall QueryInterface(const _GUID& iid, void** result);
    virtual unsigned long __stdcall AddRef();
    virtual unsigned long __stdcall Release();
    virtual long __stdcall AddPlayerToGroup(unsigned long group, unsigned long player);
    virtual long __stdcall Close();
    virtual long __stdcall CreateGroup(unsigned long* group, struct NetName* name, void* data,
                                       unsigned long dataSize, unsigned long flags);
    virtual long __stdcall CreatePlayer(unsigned long* player, struct NetName* name, void* event,
                                        void* data, unsigned long dataSize, unsigned long flags);
    virtual long __stdcall DeletePlayerFromGroup(unsigned long group, unsigned long player);
    virtual long __stdcall DestroyGroup(unsigned long group);
    virtual long __stdcall DestroyPlayer(unsigned long player);
    virtual long __stdcall EnumGroupPlayers(unsigned long group, _GUID* instance, void* callback,
                                            void* context, unsigned long flags);
    virtual long __stdcall EnumGroups(_GUID* instance, void* callback, void* context,
                                      unsigned long flags);
    virtual long __stdcall EnumPlayers(_GUID* instance, void* callback, void* context,
                                       unsigned long flags);
    virtual long __stdcall EnumSessions(void* desc, unsigned long timeout, void* callback,
                                        void* context, unsigned long flags);
    virtual long __stdcall GetCaps(struct NetCaps* caps, unsigned long flags);
    virtual long __stdcall GetGroupData(unsigned long group, void* data, unsigned long* size,
                                        unsigned long flags);
    virtual long __stdcall GetGroupName(unsigned long group, void* data, unsigned long* size);
    virtual long __stdcall GetMessageCount(unsigned long player, unsigned long* count);
    virtual long __stdcall GetPlayerAddress(unsigned long player, void* data, unsigned long* size);
    virtual long __stdcall GetPlayerCaps(unsigned long player, struct NetCaps* caps,
                                         unsigned long flags);
    virtual long __stdcall GetPlayerData(unsigned long player, void* data, unsigned long* size,
                                         unsigned long flags);
    virtual long __stdcall GetPlayerName(unsigned long player, void* data, unsigned long* size);
    virtual long __stdcall GetSessionDesc(void* data, unsigned long* size);
    virtual long __stdcall Initialize(_GUID* guid);
    virtual long __stdcall Open(struct NetSessionDesc* desc, unsigned long flags);
    virtual long __stdcall Receive(unsigned long* from, unsigned long* to, unsigned long flags,
                                   void* data, unsigned long* size);
    virtual long __stdcall Send(unsigned long from, unsigned long to, unsigned long flags,
                                void* data, unsigned long size);
    virtual long __stdcall SetGroupData(unsigned long group, void* data, unsigned long size,
                                        unsigned long flags);
    virtual long __stdcall SetGroupName(unsigned long group, struct NetName* name,
                                        unsigned long flags);
    virtual long __stdcall SetPlayerData(unsigned long player, void* data, unsigned long size,
                                         unsigned long flags);
    virtual long __stdcall SetPlayerName(unsigned long player, struct NetName* name,
                                         unsigned long flags);
    virtual long __stdcall SetSessionDesc(void* desc, unsigned long flags);
    virtual long __stdcall AddGroupToGroup(unsigned long parent, unsigned long group);
    virtual long __stdcall CreateGroupInGroup(unsigned long parent, unsigned long* group,
                                              struct NetName* name, void* data,
                                              unsigned long dataSize, unsigned long flags);
    virtual long __stdcall DeleteGroupFromGroup(unsigned long parent, unsigned long group);
    virtual long __stdcall EnumConnections(const _GUID* application, void* callback,
                                           void* context, unsigned long flags);
    virtual long __stdcall EnumGroupsInGroup(unsigned long group, _GUID* instance,
                                             void* callback, void* context, unsigned long flags);
    virtual long __stdcall GetGroupConnectionSettings(unsigned long flags, unsigned long group,
                                                      void* data, unsigned long* size);
    virtual long __stdcall InitializeConnection(void* connection, unsigned long flags);
    virtual long __stdcall SecureOpen(struct NetSessionDesc* desc, unsigned long flags,
                                      void* security, void* credentials);
    virtual long __stdcall SendChatMessage(unsigned long from, unsigned long to,
                                           unsigned long flags, void* chat);
    virtual long __stdcall SetGroupConnectionSettings(unsigned long flags, unsigned long group,
                                                      void* connection);
    virtual long __stdcall StartSession(unsigned long flags, unsigned long group);
    virtual long __stdcall GetGroupFlags(unsigned long group, unsigned long* flags);
    virtual long __stdcall GetGroupParent(unsigned long group, unsigned long* parent);
    virtual long __stdcall GetPlayerAccount(unsigned long player, unsigned long flags,
                                            void* data, unsigned long* size);
    virtual long __stdcall GetPlayerFlags(unsigned long player, unsigned long* flags);
    virtual long __stdcall GetGroupOwner(unsigned long group, unsigned long* owner);
    virtual long __stdcall SetGroupOwner(unsigned long group, unsigned long owner);
    virtual long __stdcall SendEx(unsigned long from, unsigned long to, unsigned long flags,
                                  void* data, unsigned long size, unsigned long priority,
                                  unsigned long timeout, void* context, unsigned long* messageId);
};

struct IDirectPlayLobby3A {
    virtual long __stdcall QueryInterface(const _GUID& iid, void** result);
    virtual unsigned long __stdcall AddRef();
    virtual unsigned long __stdcall Release();
    virtual long __stdcall Connect(unsigned long flags, IDirectPlay4A** result, void* outer);
    virtual long __stdcall CreateAddress(const _GUID& provider, const _GUID& dataType,
                                         const void* data, unsigned long dataSize, void* address,
                                         unsigned long* addressSize);
    virtual long __stdcall EnumAddress(void* callback, const void* address,
                                       unsigned long addressSize, void* context);
    virtual long __stdcall EnumAddressTypes(void* callback, const _GUID& provider, void* context,
                                            unsigned long flags);
    virtual long __stdcall EnumLocalApplications(void* callback, void* context,
                                                 unsigned long flags);
    virtual long __stdcall GetConnectionSettings(unsigned long application, void* data,
                                                 unsigned long* size);
    virtual long __stdcall ReceiveLobbyMessage(unsigned long flags, unsigned long application,
                                               unsigned long* messageFlags, void* data,
                                               unsigned long* size);
    virtual long __stdcall RunApplication(unsigned long flags, unsigned long* application,
                                          void* connection, void* event);
    virtual long __stdcall SendLobbyMessage(unsigned long flags, unsigned long application,
                                            void* data, unsigned long size);
    virtual long __stdcall SetConnectionSettings(unsigned long flags, unsigned long application,
                                                 void* connection);
    virtual long __stdcall SetLobbyMessageEvent(unsigned long flags, unsigned long application,
                                                void* event);
    virtual long __stdcall CreateCompoundAddress(const void* elements, unsigned long count,
                                                 void* address, unsigned long* addressSize);
};

// A player's name (DPNAME).
struct NetName {
    unsigned long size;
    unsigned long flags;
    char* shortName;
    char* longName;
};

// The session's capabilities (DPCAPS).
struct NetCaps {
    unsigned long size;
    unsigned long flags;
    unsigned long maxBufferSize;
    unsigned long maxQueueSize;
    unsigned long maxPlayers;
    unsigned long hundredBaud;
    unsigned long latency;
    unsigned long maxLocalPlayers;
    unsigned long headerLength;
    unsigned long timeout;
};

// A session's description (DPSESSIONDESC2).
struct NetSessionDesc {
    unsigned long size;
    unsigned long flags;
    unsigned char instance[16];
    unsigned char application[16];
    unsigned long maxPlayers;
    unsigned long currentPlayers;
    char* sessionName;
    char* password;
    unsigned long reserved1;
    unsigned long reserved2;
    unsigned long user1;
    unsigned long user2;
    unsigned long user3;
    unsigned long user4;
};

// The connection settings of the lobby that launched the game
// (DPLCONNECTION).
struct NetConnection {
    unsigned long size;
    unsigned long flags;                                // 2: create the session
    NetSessionDesc* session;
    NetName* playerName;
    unsigned char provider[16];                         // service provider GUID
    void* address;
    unsigned long addressSize;
};

// Win32 CRITICAL_SECTION layout; Net.cpp casts it.
struct NetCriticalSection {
    void* debugInfo;
    long lockCount;
    long recursionCount;
    void* owningThread;
    void* lockSemaphore;
    unsigned long spinCount;
};

#define NET_MAX_GENERIC_MSG_SIZE 0x8de

// A received or queued message. For a DirectPlay system message (from 0)
// the type is the first dword of the data, otherwise its first byte.
class NetMessage {
public:
    NetMessage();
    void Set(void* source, unsigned int length, int sender, int receiver, int messageFlags);

    int type;
    int from;                                     // sender
    int to;                                     // receiver
    int flags;
    unsigned int size;                            // data size
    unsigned char data[NET_MAX_GENERIC_MSG_SIZE];
};

// A message the host of a routed session passes on: NetThread.cpp's receive
// loop allocates it and appends it to NetworkInterface::heldMessages.
class NetIncomingMessage : public NetMessage {
public:
    NetIncomingMessage();
    void SetReceived(void* source, unsigned int length, int sender, int receiver);
};

// A guaranteed message awaiting acknowledgement: data[2..3] carry the
// sequence number that NetPendingList::Acknowledge matches.
class NetPendingMessage : public NetMessage {
public:
    NetPendingMessage();
    int SetPending(int messageType, short sequence, void* source, unsigned int length, int sender,
                              int receiver);

    unsigned int sendSize;                           // data size
    float resendTimer;                                  // time since the last send
    NetPendingMessage* next;
    int field_0x900;
};

class NetworkInterface;

// A player's guaranteed messages that are still awaiting acknowledgement.
class NetPendingList {
public:
    NetPendingList();
    ~NetPendingList();
    void Append(int type, short sequence, void* data, unsigned int size, int from,
                               int to);
    long ResendExpired(NetworkInterface* net, float elapsed);  // elapsed unused (the timers advance by LpGame->frameTime)
    void Acknowledge(short sequence);

    NetPendingMessage* head;
};

// A player of the session, in NetworkInterface::players' singly linked list.
class NetPlayer {
public:
    NetPlayer(int playerId, const char* playerName);
    ~NetPlayer();

    int id;                                     // DirectPlay id
    char name[16];
    NetPendingList* pending;
    unsigned int lastKeepAliveTime;                            // StartKeepAlive and each keep-alive message stamp it
    NetPlayer* next;
};

// A file chunk message (type 0xcf).
struct NetFileChunk {
    int header;                                       // SendRaw writes the type byte (0xcf) here
    char data[0x8ce];
    int byteCount;
    int index;                                    // chunk index
};

// The file announcement NetFile::BeginReceive reads.
struct NetFileHeader {
    int messageHeader;                                // the message type byte (0xcd) and sequence
    char name[0x104];                             // file name
    int size;
};

// A file sent to another player or received from one, a chunk at a time.
class NetFile {
public:
    NetFile();
    ~NetFile();
    void Update(float elapsed);  // elapsed unused
    void SendNextChunk();
    void BeginReceive(int id, NetFileHeader* header);
    void ReceiveChunk(int id, NetFileChunk* chunk);
    void Save();

    char* data;                                   // file data
    int* chunkReceived;                                    // a flag per chunk
    int size;                                     // file size
    char name[0x104];                             // file name
    int sourceId;
    int destination;                                    // destination player
    int chunkCount;
    int chunksDone;
    void (*onComplete)(void* context);                 // called when the last chunk is sent
    void* onCompleteContext;
    unsigned char sending : 1;
    unsigned char receiving : 1;
    unsigned char sent : 1;
    unsigned char received : 1;
};

// An entry of a DirectPlay enumeration, as the network dialogs list them;
// Clear empties it.
class InfoType {
public:
    virtual ~InfoType() {}
    virtual void Clear() {}
};

// A player of a session; NetworkInterface::Initialize builds seven of them.
class PlayerInfoType : public InfoType {
public:
    PlayerInfoType()
    {
        id = 0;
        name[0] = 0;
    }
    virtual void Clear();

    int id;                                     // DirectPlay id
    char name[16];
};

// A service provider connection.
class ConnectionInfoType : public InfoType {
public:
    ConnectionInfoType();

    void Reset(NetworkInterface* networkInterface);

    char name[0x104];
    unsigned long provider[4];                       // service provider GUID
    void* connection;                                  // DirectPlay connection data
    NetworkInterface* owner;
};

// A session that can be joined.
class SessionInfoType : public InfoType {
public:
    SessionInfoType()
    {
        name[0] = 0;
        instance = NULL;
    }
    virtual void Clear();

    char name[0x104];
    void* instance;
};

// The game's link to the other players (Game::network): DirectPlay and its
// lobby, the players, the ring of received messages, guaranteed delivery,
// keep-alives and file transfers.
class NetworkInterface {
public:
    NetworkInterface();
    ~NetworkInterface();
    virtual void FlushHeldMessages(float elapsed);    // elapsed unused

    long Initialize(int mode);
    long ConnectUsingLobby();
    void StripMessageTrailer(unsigned char** data, unsigned long* size, int* guaranteed,
                               int* sequence, int* target);
    int InitializeConnection(void* connection, int unused, int kind);
    long Shutdown();
    int CreateAddress(_GUID provider, char* address, char* port, void* comPort,
                              void** result, unsigned long* resultSize);
    int GetLocalAddress(char* address);
    int CreateSession(char* name, unsigned long flags);
    int JoinSession(const _GUID* instance, unsigned long flags);
    int SetSessionJoinable(int value);
    int CreateLocalPlayer(char* name);
    int DestroyLocalPlayer();
    int CreatePlayer(char* name, unsigned long* player);
    int DestroyPlayer(unsigned long player);
    int GetPlayerName(int player, char* name);  // the player's name; 0 if none
    NetPlayer* NextPlayer(int* index);
    int QueryPlayerName(int player, NetName** name);
    NetPlayer* FindPlayer(int player);
    int Send(int type, void* data, int size, int from, int to);
    int StartKeepAlive(float timeout, float interval);
    int StopKeepAlive();
    void AddPlayer(int player, const char* name);
    void RemovePlayer(int player);
    void QueueMessage(void* data, unsigned int size, int from, int to, int flags);
    void SendGuaranteed(int type, void* data, int size, int from);
    void ResendPending(float elapsed);
    void AcknowledgeMessage(short sequence);
    int CreateGroup(unsigned long player);
    int FindGroup();
    void GetSessionFlags(unsigned long* flags);
    int Update(float elapsed);  // Game::Tick passes its clamped frame time
    void DispatchMessages(float elapsed);
    static int __stdcall EnumGroupsCallback(unsigned long id, unsigned long type,
                                               const NetName* name, unsigned long flags,
                                               void* context);
    static int __stdcall EnumGroupPlayersCallback(unsigned long id, unsigned long type,
                                               const NetName* name, unsigned long flags,
                                               void* context);
    int SendRaw(int type, void* data, int size, short sequence, int from, int to,
                              void* extra, int extraSize);
    void ReadProviderCaps(const _GUID* provider);
    long EnumConnections(ConnectionInfoType* connections, int* count);
    long EnumSessions(SessionInfoType* sessions, int* count, unsigned long flags);
    long EnumPlayers(_GUID* session, PlayerInfoType* entries, int* count);

    IDirectPlay4A* LpDirectPlayX;
    IDirectPlayLobby3A* lobby;
    int localPlayer;                                     // local player id
    int isHost;                                         // 1 after CreateSession or a DPSYS_HOST message (KrustyUI::OnNetworkMessage); 0 after JoinSession
    int lobbyConnected;                                     // 1 once ConnectUsingLobby connects; TrackGame::CreateGameObjects reads it
    int connectionMode;                                     // connection mode 1..4
    void* receiveThread;                                   // the receive thread (NetThread.cpp)
    unsigned int receiveThreadId;                            // its thread id
    void* receiveEvent;                                   // events
    void* quitEvent;
    void* keepAliveEvent;
    NetPlayer* players;
    NetMessage* messages;                             // the ring of 256 received messages
    int ringFull;                             // QueueMessage sets it when the ring wraps or has no free slot; DispatchMessages clears it; the receive thread then takes the ring's last slot as the newest
    int wrappedMessages;                      // 0x100 once QueueMessage's index wraps (DispatchMessages then starts at nextMessage); 0 after dispatch
    int nextMessage;
    unsigned short nextSequence;                          // guaranteed-message sequence
    NetCriticalSection lock;
    NetCriticalSection keepAliveLock;
    int keepAliveRunning;
    float keepAliveTimeout;
    float keepAliveInterval;
    int removedPlayers[8];                                  // ids of removed players
    NetCaps guaranteedCaps;
    NetCaps caps;
    int providerKind;
    unsigned long serverPlayer;                           // server player id
    unsigned long group;                           // group id
    ContainerList<NetIncomingMessage*> heldMessages;
    ContainerList<NetFile*> files;
};

#endif
