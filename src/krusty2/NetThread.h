// NetThread.h
//
// The network receive thread: it reads DirectPlay's messages into the
// NetworkInterface's ring as they arrive and runs the keep-alive pass.
#ifndef NET_THREAD_H
#define NET_THREAD_H

// NetworkInterface::keepAliveRunning, read under keepAliveLock.
int IsKeepAliveRunning(NetworkInterface* net);

// The receive thread NetworkInterface::Initialize starts with
// _beginthreadex; it waits on the receive, keep-alive and quit events.
unsigned int __stdcall ReceiveThreadProc(void* net);

// Drains the DirectPlay receive queue; returns an HRESULT.
long ReceiveMessages(unsigned int time);

// Whether a received message equals a stored NetMessage.
int IsSameMessage(void* data, unsigned int size, int from, int type, void* otherData,
                          unsigned int otherSize, int otherFrom, int otherType);

// Routes or handles one received message.
void HandleReceivedMessage(unsigned char* data, unsigned int size, int from, int to,
                           unsigned int time);

#endif
