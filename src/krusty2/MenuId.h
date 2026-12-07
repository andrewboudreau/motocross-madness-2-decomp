// MenuId.h
//
// The menus KrustyUI::OpenMenu opens, each named after the dialog it shows;
// the menus' button handlers switch on them too. Ids that share a dialog keep
// their number as a suffix.
#ifndef MENU_ID_H
#define MENU_ID_H

enum KrustyMenuId {
    kMenuMain = 100,              // MainDlg
    kMenuSinglePlayer = 101,      // SinglePlayerDlg
    kMenuOptions = 102,           // OptionsDlg
    kMenuLoading = 104,           // LoadingDlg, with flags 1
    kMenuSerialPopup = 0xd8,      // SerialPopupDlg
    kMenuTCPAddress = 0xd9,       // TCPAddressDlg
    kMenuWaitOrCall = 0xfc,       // WaitOrCallDlg
    kMenuRemoveProfile = 0x12f,   // RemoveProfileDlg
    kMenuContinue = 0x190,        // ContinueDlg (TrackGame::OnControlPress toggles it)
    kMenuExit = 0x191,            // ExitDlg (TrackGame::OnControlPress opens it)
    kMenuConnectError = 0x1f9,    // ConnectErrorDlg
    kMenuPlayerRemoved = 0x1fa,   // PlayerRemovedDlg
    kMenuHostJoin85c = 0x85c,     // HostJoinDlg
    kMenuHostJoin85d = 0x85d,     // HostJoinDlg
    kMenuMultiPlayer866 = 0x866,  // MultiPlayerDlg
    kMenuMultiPlayer867 = 0x867,  // MultiPlayerDlg
    kMenuMultiPlayer868 = 0x868,  // MultiPlayerDlg
    kMenu88e = 0x88e,             // PCLastRaceDlg or PCCentralDlg with a pro
                                  // circuit, else SinglePlayerDlg or MultiPlayerDlg
    kMenuPCCentral = 0x88f,       // PCCentralDlg (only with a pro circuit)
    kMenuTrackRecord910 = 0x910,  // TrackRecordDlg; closing it opens kMenuSinglePlayer
    kMenuTrackRecord911 = 0x911,  // TrackRecordDlg; closing it opens trackRecordReturnMenu
    kMenuUserNameBb9 = 0xbb9,     // UserNameDlg
    kMenuUserNameBba = 0xbba,     // UserNameDlg
    kMenuUserNameBbb = 0xbbb      // UserNameDlg
};

#endif
