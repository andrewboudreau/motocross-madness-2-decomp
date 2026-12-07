// NetThread.cpp
//
// The network receive thread. It drains DirectPlay's receive queue into the
// NetworkInterface's ring, passes on or acknowledges messages and receives
// files; on the keep-alive event it sends keep-alives, resends unacknowledged
// messages and, on the host, drops players that have gone quiet.

#include <windows.h>
#include <stdio.h>
#include <string.h>
#include <process.h>

#include "TrackGame.h"
#include "Net.h"
#include "NetThread.h"
#include "DirectPlayMessages.h"
#include "NetMessageType.h"

#define NET_LOCK(cs) ((CRITICAL_SECTION*)&(cs))
// DirectPlay values, named as ReportDirectPlayError (Net.cpp) prints them
// and valued as in DPLAY.H.
#define DPERR_INVALIDPARAM       0x80070057
#define DPERR_BUFFERTOOSMALL     0x8877001e
#define DPRECEIVE_ALL            0x00000001
#define DPERR_OUTOFMEMORY        0x8007000e

// Reports a DirectPlay error with its source position (Net.cpp).
void ReportDirectPlayError(long result, const char* file, int line);

// The keep-alive pass's clock, the receive buffer and the duplicate filter.
static unsigned int s_LastKeepAliveTime;              // time of the previous keep-alive pass
static unsigned int s_KeepAliveTime;              // time of the current pass
static unsigned char* s_ReceiveBuffer;
static unsigned int s_ReceiveBufferSize;          // its size; only ReceiveMessages uses it
static int s_DuplicateToggle;                       // flips on each repeat, so every other copy is dropped
//! retail-quirk: never written, so the duplicate filter never drops a message
static int g_UnknownGlobal6886e4;                       // the duplicate filter's switch

int IsKeepAliveRunning(NetworkInterface* net)
{
    EnterCriticalSection(NET_LOCK(net->keepAliveLock));
    int value = net->keepAliveRunning;
    LeaveCriticalSection(NET_LOCK(net->keepAliveLock));
    return value;
}

unsigned int __stdcall ReceiveThreadProc(void* arg)
{
    NetworkInterface* net = (NetworkInterface*)arg;
    HANDLE events[3];
    int index = 0;
    events[0] = net->receiveEvent;
    events[1] = net->keepAliveEvent;
    events[2] = net->quitEvent;
    s_ReceiveBuffer = 0;
    DWORD signalled;
    while ((signalled = WaitForMultipleObjects(3, events, FALSE, INFINITE)) != 2) {
        switch (signalled) {
        case 0: {
            long result = ReceiveMessages(ReadClock());
            if (result != 0) {
                ReportDirectPlayError(result, __FILE__, 81);
                goto done;
            }
            break;
        }
        case 1:
            index = 0;
            s_LastKeepAliveTime = s_KeepAliveTime = ReadClock();
            while (IsKeepAliveRunning(net)) {
                ReceiveMessages(ReadClock());
                if (net->isHost) {
                    EnterCriticalSection(NET_LOCK(net->keepAliveLock));
                    s_KeepAliveTime = ReadClock();
                    index = 0;
                    NetPlayer* player;
                    while ((player = net->NextPlayer(&index)) != 0) {
                        if (net->localPlayer != player->id
                            && (float)(s_KeepAliveTime - player->lastKeepAliveTime) * 0.001f
                                   > net->keepAliveTimeout) {
                            int message[2];
                            message[1] = player->id;
                            net->Send(kNetPlayerTimedOut, message, 8, net->localPlayer, 0);
                            net->RemovePlayer(player->id);
                        }
                    }
                    LeaveCriticalSection(NET_LOCK(net->keepAliveLock));
                }
                EnterCriticalSection(NET_LOCK(net->keepAliveLock));
                int message[2];
                message[1] = net->localPlayer;
                net->Send(kNetKeepAlive, message, 8, net->localPlayer, 0);
                net->ResendPending((float)(s_KeepAliveTime - s_LastKeepAliveTime) / 1000.0f);
                s_LastKeepAliveTime = s_KeepAliveTime;
                float interval = net->keepAliveInterval;
                LeaveCriticalSection(NET_LOCK(net->keepAliveLock));
                Sleep((DWORD)(interval * 1000.0f));
            }
            break;
        }
    }
done:
    EnterCriticalSection(NET_LOCK(net->lock));
    if (s_ReceiveBuffer) {
        DebugFree(s_ReceiveBuffer, __FILE__, 162);
        s_ReceiveBuffer = 0;
    }
    LeaveCriticalSection(NET_LOCK(net->lock));
    _endthreadex(0);
    return 0;
}

// Drains DirectPlay's receive queue into HandleReceivedMessage, growing the
// receive buffer when a message does not fit: the inner loop retries Receive
// while the buffer is too small, and the outer one runs while Receive
// succeeds.
//! codegen: the nested do/while loops of the SDK's DirectPlay samples -> NETTHREAD.md#receivemessages
long ReceiveMessages(unsigned int time)
{
    char text[256];
    EnterCriticalSection(NET_LOCK(g_TrackGame->network->lock));
    if (!g_TrackGame->network) {
        sprintf(text, "LpGame->LpNetworkInterface invalid = 0x%x \n",
                g_TrackGame->network);
        LeaveCriticalSection(NET_LOCK(g_TrackGame->network->lock));
        return DPERR_INVALIDPARAM;
    }
    if (!g_TrackGame->network->directPlay) {
        sprintf(text, "LpDirectPlayX invalid = 0x%x\n",
                g_TrackGame->network->directPlay);
        LeaveCriticalSection(NET_LOCK(g_TrackGame->network->lock));
        return DPERR_INVALIDPARAM;
    }
    unsigned long from, to;
    unsigned long size = s_ReceiveBufferSize;
    HRESULT hr;
    do {
        do {
            from = 0;
            to = 0;
            hr = g_TrackGame->network->directPlay->Receive(
                &from, &to, DPRECEIVE_ALL, s_ReceiveBuffer, &size);
            if (hr == DPERR_BUFFERTOOSMALL) {
                if (s_ReceiveBuffer)
                    DebugFree(s_ReceiveBuffer, __FILE__, 221);
                s_ReceiveBufferSize = 0;
                s_ReceiveBuffer = (unsigned char*)DebugMalloc(size, __FILE__, 223);
                if (!s_ReceiveBuffer)
                    hr = DPERR_OUTOFMEMORY;
                else
                    s_ReceiveBufferSize = size;
            }
        } while (hr == DPERR_BUFFERTOOSMALL);
        if (SUCCEEDED(hr) && size >= 4)
            HandleReceivedMessage(s_ReceiveBuffer, size, from, to, time);
    } while (SUCCEEDED(hr));
    LeaveCriticalSection(NET_LOCK(g_TrackGame->network->lock));
    return 0;
}

int IsSameMessage(void* data, unsigned int size, int from, int type, void* otherData,
                          unsigned int otherSize, int otherFrom, int otherType)
{
    if (size == otherSize && from == otherFrom && type == otherType
        && memcmp(data, otherData, size) == 0)
        return 1;
    s_DuplicateToggle = 0;
    return 0;
}


// One received message. Drops every other copy of a repeated message while
// the duplicate filter is on, lets the host of a routed session hold
// messages addressed to other players, acknowledges guaranteed messages
// (0x80), and handles keep-alives (0x4b), time-outs (0xcc) and file transfers
// (0xcd..0xcf) before queueing the message for the game.
//! codegen: the duplicated `to = target`, the if/else `deliver` and the shaping locals -> NETTHREAD.md#handlereceivedmessage
void HandleReceivedMessage(unsigned char* data, unsigned int size, int from, int to,
                           unsigned int time)
{
    int last = -1;
    NetworkInterface* net = g_TrackGame->network;
    if (net->nextMessage == 0) {
        if (net->ringFull != 0)
            last = 0xff;
        s_DuplicateToggle = 0;
    } else {
        last = net->nextMessage - 1;
    }
    int type;
    if (from == 0)
        type = *(int*)data;
    else
        type = data[0];
    if (last >= 0) {
        NetMessage* message = &g_TrackGame->network->messages[last];
        if (IsSameMessage(data, size, from, type, message->data,
                                  message->size, message->from, message->type)
            && g_UnknownGlobal6886e4) {
            s_DuplicateToggle = 1 - s_DuplicateToggle;
            if (s_DuplicateToggle)
                return;
        }
    }

    int sequence = 0;
    int target = 0;
    int deliver = 1;
    if (g_TrackGame->network->connectionMode == 3
        && g_TrackGame->network->isHost && from != 0 && (type & 0x20)) {
        int guaranteed;
        g_TrackGame->network->StripMessageTrailer(&data, (unsigned long*)&size,
                                                                 &guaranteed, &sequence, &target);
        unsigned char* routed = data;
        if (guaranteed) {
            from = sequence;
            to = target;
        } else {
            to = target;
        }
        if (to == 0 || to == g_TrackGame->network->localPlayer)
            deliver = 1;
        else
            deliver = 0;
        if (to != g_TrackGame->network->localPlayer) {
            NetIncomingMessage* incoming = new(__FILE__, 414) NetIncomingMessage;
            incoming->SetReceived(routed, size, from, to);
            g_TrackGame->network->heldMessages.Add(incoming);
        }
    }

    if (from == 0) {
        if (*(int*)data == DPSYS_HOST)
            g_TrackGame->network->isHost = 1;
    } else {
        if (type & kNetGuaranteed) {
            short ack[2];
            ack[1] = *(short*)(data + 2);
            int sender = g_TrackGame->network->localPlayer;
            g_TrackGame->network->SendRaw(
                kNetAcknowledge, ack, 4, *(short*)(data + 2), sender, from, 0, 0);
        }
        if (type == kNetKeepAlive) {
            unsigned char* message = data;
            EnterCriticalSection(NET_LOCK(g_TrackGame->network->keepAliveLock));
            NetPlayer* player = g_TrackGame->network->FindPlayer(*(int*)(message + 4));
            if (player)
                player->lastKeepAliveTime = ReadClock();
            LeaveCriticalSection(NET_LOCK(g_TrackGame->network->keepAliveLock));
            return;
        } else if (type == kNetPlayerTimedOut) {
            if (*(int*)(data + 4) == g_TrackGame->network->localPlayer)
                g_TrackGame->network->StopKeepAlive();
        } else if (type == kNetFileHeader) {
            NetFileHeader* header = (NetFileHeader*)data;
            NetFile* file = new(__FILE__, 484) NetFile;
            file->BeginReceive(from, header);
        } else if (type == kNetFileChunk) {
            NetFileChunk* chunk = (NetFileChunk*)data;
            for (int i = 0; i < g_TrackGame->network->files.m_count; i++) {
                NetFile* file = g_TrackGame->network->files.Get(i);
                if (file->sourceId == from)
                    file->ReceiveChunk(from, chunk);
            }
            return;
        } else if (type == kNetFileRemove) {
            for (int i = 0; i < g_TrackGame->network->files.m_count; i++) {
                NetFile* file = g_TrackGame->network->files.Get(i);
                if (file->sourceId == from) {
                    g_TrackGame->network->files.Remove(file);
                    delete file;
                }
            }
        }
    }
    if (deliver)
        g_TrackGame->network->QueueMessage(data, size, from, to, time);
}
