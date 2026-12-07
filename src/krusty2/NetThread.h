// NetThread.h -- functions of D:\aardvark\VC\krusty2\NetThread.cpp
// (0x004af680..0x004aff73). Every name is provisional (tier 3); the calling
// conventions and argument order are decoded from retail call sites.
#ifndef NET_THREAD_H
#define NET_THREAD_H

// NetworkInterface+0x78 read under the +0x60 lock.
int IsKeepAliveRunning(NetworkInterface* net);

// The receive thread NetworkInterface::Initialize
// starts with _beginthreadex; it waits on the three events at +0x24/+0x2c/+0x28.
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
