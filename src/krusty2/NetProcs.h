#ifndef NET_PROCS_H
#define NET_PROCS_H

#include "DialogProc.h"

// NetProcs.cpp (__FILE__ 0x0056eb2c): the network setup dialogs' message
// procedures (their vtable slot 29) and two helpers that drop or check the
// network object. Names are provisional; the dialog classes are RTTI names.

// The serial settings SerialPopupDlg's selectors write (0x006886b8, in
// NetProcs.cpp's .bss between Net.cpp's 0x006886b4 and NetThread.cpp's
// 0x006886d0). Each field is the selected state index of the control the
// procedure binds to it; dlgprocs.cpp 0x00452b09 passes the record to
// 0x004ae410, which converts it to DirectPlay serial values.
struct SerialSettings {
    int port;                                 // "ButPort"
    int baudRate;                             // "ButBaud"
    int stopBits;                             // "ButStop"
    int parity;                               // "ButParity"
    int flowControl;                          // "ButFlow"
};
extern SerialSettings g_SerialSettings;

// Session count filled by NetworkInterface 0x004adff0.
extern int g_SessionListCount;

// Net.cpp's error report (0x004ad5a0).
void ReportDirectPlayError(long result, const char* file, int line);

// cdecl 0x004ae460: joins the session selected in "LstSessions" (the
// HostJoinDlg procedure calls it for a kind 13 message).
void JoinSelectedSession(DialogEvent* event);

// cdecl 0x004aefa0: 1 when the network object exists or Game slot 16
// creates it; otherwise drops it (0x004aef40) and returns 0.
int EnsureNetworkInterface();

// RTTI: HostJoinDlg : UIDialog (vtable 0x00554b98). +0xc4 is 0x85d when the
// dialog is the host variant.
class HostJoinDlg : public UIDialog {
public:
    HostJoinDlg() : UIDialog(1, "HostJoin.dtm") {} // inline (KrustyUI 0x00499b20)
    void HandleEvent(DialogEvent* event);
};

// RTTI: SerialPopupDlg : UIDialog (vtable 0x00554eb0).
class SerialPopupDlg : public UIDialog {
public:
    SerialPopupDlg() : UIDialog(1, "SerPopup.dtm") {} // inline (KrustyUI 0x00499b20)
    void HandleEvent(DialogEvent* event);
};

// RTTI: TCPAddressDlg : UIDialog (vtable 0x00554e2c).
class TCPAddressDlg : public UIDialog {
public:
    TCPAddressDlg() : UIDialog(1, "messbox1.dtm") {} // inline (KrustyUI 0x00499b20)
    void HandleEvent(DialogEvent* event);
};

// RTTI: WaitOrCallDlg : UIDialog (vtable 0x00554da8).
class WaitOrCallDlg : public UIDialog {
public:
    WaitOrCallDlg() : UIDialog(1, "messbox2.dtm") {} // inline (KrustyUI 0x00499b20)
    void HandleEvent(DialogEvent* event);
};

// RTTI: ConnectErrorDlg : UIDialog (vtable 0x00554c1c).
class ConnectErrorDlg : public UIDialog {
public:
    ConnectErrorDlg() : UIDialog(1, "messbox2.dtm") {} // inline (KrustyUI 0x00499b20)
    void HandleEvent(DialogEvent* event);
};

// RTTI: PlayerRemovedDlg : UIDialog (vtable 0x00551b9c).
class PlayerRemovedDlg : public UIDialog {
public:
    PlayerRemovedDlg() : UIDialog(1, "messbox2.dtm") {} // inline (KrustyUI 0x00499b20)
    void HandleEvent(DialogEvent* event);
};

#endif
