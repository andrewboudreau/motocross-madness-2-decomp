// NetProcs.h
//
// The network game's set-up dialogs: hosting or joining a session, the
// serial and TCP/IP connection settings, waiting for a call or making one,
// and the connection messages.
#ifndef NET_PROCS_H
#define NET_PROCS_H

#include "DialogProc.h"

// The serial settings SerialPopupDlg's selectors write. Each field is the
// selected state index of the control the procedure binds to it;
// HandleMenuOk passes the record to BuildComPortAddress, which converts it
// to DirectPlay serial values.
struct SerialSettings {
    int port;                                 // "ButPort"
    int baudRate;                             // "ButBaud"
    int stopBits;                             // "ButStop"
    int parity;                               // "ButParity"
    int flowControl;                          // "ButFlow"
};
extern SerialSettings g_SerialSettings;

// The session count NetworkInterface::EnumSessions fills.
extern int g_SessionListCount;

// Net.cpp's DirectPlay error report.
void ReportDirectPlayError(long result, const char* file, int line);

// Joins the session selected in "LstSessions" (on a double click there, or
// from HostJoinDlg's Join button).
void JoinSelectedSession(DialogEvent* event);

// 1 when the network object exists or can be created; otherwise ends the
// network game and returns 0.
int EnsureNetworkInterface();

// Hosts a network session, or joins one from the session list.
class HostJoinDlg : public UIDialog {
public:
    HostJoinDlg() : UIDialog(1, "HostJoin.dtm") {}
    void HandleEvent(DialogEvent* event);
};

// The serial connection's settings: port, speed, stop bits, parity and flow
// control.
class SerialPopupDlg : public UIDialog {
public:
    SerialPopupDlg() : UIDialog(1, "SerPopup.dtm") {}
    void HandleEvent(DialogEvent* event);
};

// Asks for the address of the TCP/IP session to join.
class TCPAddressDlg : public UIDialog {
public:
    TCPAddressDlg() : UIDialog(1, "messbox1.dtm") {}
    void HandleEvent(DialogEvent* event);
};

// Waits for a call, which hosts a session, or makes one, which joins it.
class WaitOrCallDlg : public UIDialog {
public:
    WaitOrCallDlg() : UIDialog(1, "messbox2.dtm") {}
    void HandleEvent(DialogEvent* event);
};

// Says the connection failed.
class ConnectErrorDlg : public UIDialog {
public:
    ConnectErrorDlg() : UIDialog(1, "messbox2.dtm") {}
    void HandleEvent(DialogEvent* event);
};

// Tells a player removed from the session; OK ends the network game.
class PlayerRemovedDlg : public UIDialog {
public:
    PlayerRemovedDlg() : UIDialog(1, "messbox2.dtm") {}
    void HandleEvent(DialogEvent* event);
};

#endif
