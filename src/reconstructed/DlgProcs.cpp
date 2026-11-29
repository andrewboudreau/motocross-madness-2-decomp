#include "BikeRaceCore.h"
#include "GUIManagerCore.h"
#include "DlgProcs.h"

#include "DialogEventKind.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "BackgroundImage.h"
#include "Camera.h"
#include "D3DIMSoulTree.h"
#include "../krusty2/motion/D3DIMSoultreeCharacter.h"
#include "DebugAlloc.h"
#include "../krusty2/math/FastMath.h"
#include "InGameProcs.h"
#include "MatrixUtil.h"
#include "MenuId.h"
#include "Net.h"
#include "NetProcs.h"
#include "OptionProcs.h"
#include "ProCircuitProcs.h"
#include "RenderTarget.h"
#include "SelectGamePicProcs.h"
#include "TrackGame.h"
#include "EventManager.h"
#include "../krusty2/vehicle/KrustyBikeCore.h"
#include "BaseQuarryEvent.h"
#include "TrackRecordDlg.h"
#include "RaceMode.h"
#include "NetMessageType.h"

// A truncating copy into a `size`-byte buffer. Retail evaluates `source`
// once for the length and again for the copy, so this is a macro.
#define COPY_TEXT(dest, source, size)                              \
    {                                                              \
        int length = strlen(source);                               \
        int copied = length > (size) - 1 ? (size) - 1 : length;    \
        strncpy(dest, source, copied);                             \
        (dest)[copied] = 0;                                        \
    }

// The four vector constants that open many retail files (see
// LightEmitter.cpp): 0x0059adc0, 0x0059add0, 0x0059adf0 and 0x0059adb0.
// Their initializers sit in the middle of this file's code
// (0x00453d50..0x00453e8b).
static const Vector3 kVec3Zero = Vector3(0.0f, 0.0f, 0.0f);
static const Vector3 kVec3XAxis = Vector3(1.0f, 0.0f, 0.0f);
static const Vector3 kVec3YAxis = Vector3(0.0f, 1.0f, 0.0f);
static const Vector3 kVec3ZAxis = Vector3(0.0f, 0.0f, 1.0f);

// d3drm.dll's D3DRMVectorRotate (declared as in FollowCamera.h): rotates
// `vector` about `axis` by `theta`.
extern "C" Vector3* __stdcall D3DRMVectorRotate(Vector3* result, Vector3* vector, Vector3* axis,
                                                float theta);

// Inline vector helpers of the bike views (D3D_OVERLOADS-style).
static inline Vector3 VectorDifference(const Vector3& a, const Vector3& b) {
    return Vector3(a.x - b.x, a.y - b.y, a.z - b.z);
}

static inline Vector3 VectorSum(const Vector3& a, const Vector3& b) {
    return Vector3(a.x + b.x, a.y + b.y, a.z + b.z);
}

static inline float VectorLength(const Vector3& v) {
    float lengthSquared = (v.x * v.x + v.y * v.y) + v.z * v.z;
    if (lengthSquared == 1.0f)
        return 1.0f;
    return FastSqrt(lengthSquared);
}

static inline Vector3& operator*=(Vector3& v, float scale) {
    v.x *= scale;
    v.y *= scale;
    v.z *= scale;
    return v;
}

// dplay.h's service provider GUIDs (Net.cpp declares them the same way).
extern "C" const GUID DPSPGUID_IPX;                     // 0x005567d0
extern "C" const GUID DPSPGUID_TCPIP;                   // 0x005567e0
extern "C" const GUID DPSPGUID_SERIAL;                  // 0x005567f0
extern "C" const GUID DPSPGUID_MODEM;                   // 0x00556800

// TrackGame's settings blocks (see OptionProcs.cpp).
static inline TrackGameInterfaceOptions* InterfaceOptionsOf(TrackGame* game) {
    return (TrackGameInterfaceOptions*)&game->mode.instrumentOverlayOn;
}

static inline TrackGameSoundOptions* SoundOptionsOf(TrackGame* game) {
    return (TrackGameSoundOptions*)&game->mode.cdAudioOn;
}

static inline TrackGameGraphicsOptions* GraphicsOptionsOf(TrackGame* game) {
    return (TrackGameGraphicsOptions*)&game->mode.displayModeIndex;
}

// 0x0059adbc: the profile row "ButRemoveProfile" asked to remove; a type 9
// event with code 0x32 then deletes that profile's directory and list row.
int g_RemoveProfileRow;
int g_LoadingTimerTicks;
int g_LoadingEventLoaded;
int g_UnknownGlobal59ae88;
int g_IntroSkipped;

// 0x00569e14: the characters a profile name may use.
static const char kProfileNameCharacters[] =
    "\xc7\xfc\xe9\xe2\xe4\xe0\xe5\xe7\xea\xeb\xe8\xef\xee\xec\xc4\xc5"
    "\xc9\xe6\xc6\xf4\xf6\xf2\xfb\xf9\xff\xd6\xdc\xe1\xed\xf3\xfa\xf1"
    "\xd1\xaa\xba\xbf\x82\x83\x84\x85\x86\x87\x88\x89\x8a\x8b\x8c\x8d"
    "\x8e\x8f\x90\x91\x92\x93\x94\x95\x96\x97\x98\x99\x9a\x9b\x9c\x9d"
    "\x9e\x9f\xa0\xa1\xa2\xa3\xa4\xa5\xa6\xa7\xa8\xa9\xab\xac\xad\xae"
    "\xaf\xb0\xb1\xb2\xb3\xb4\xb5\xb6\xb7\xb8\xb9\xba\xbb\xbc\xbd\xbe"
    "\xbf\xc0\xc1\xc2\xc3\xc4\xc5\xc6\xc7\xc8\xc9\xca\xcb\xcc\xcd\xce"
    "\xcf\xd0\xd1\xd2\xd3\xd4\xd5\xd6\xd7\xd8\xd9\xda\xdb\xdc\xdd\xde"
    "\xdf\xe0\xe1\xe2\xe3\xe4\xe5\xe6\xe7\xe8\xe9\xf0\xf5\xf7\xf8\xf9"
    "\xfd\xfe"
    "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789_-()$#@";

// 0x0044b0a0
int CompareRowNumbersAscending(const void* a, const void* b) {
    int first = atoi(((const UIListBoxRow*)a)->text);
    int second = atoi(((const UIListBoxRow*)b)->text);
    if (first < second)
        return -1;
    return first != second;
}

// 0x0044b0e0
int CompareRowNumbersDescending(const void* a, const void* b) {
    int first = atoi(((const UIListBoxRow*)a)->text);
    int second = atoi(((const UIListBoxRow*)b)->text);
    if (first > second)
        return -1;
    return first != second;
}

// 0x0044b120
int UseSelectedProfile(DialogEvent* event) {
    UIListBox* list = static_cast<UIListBox*>(event->dialog->FindControl("LstProfiles", 0));
    short selection = list->GetSelectedRow();
    if (selection != -1) {
        char name[16];
        COPY_TEXT(name, list->GetRowText(selection), 16);
        COPY_TEXT(g_TrackGame->mode.profileName, name, 16);
        g_TrackGame->mode.LoadProfile();
        return 1;
    }
    return 0;
}

// 0x0044b1f0
void CloseDialogCallback(UIDialog* dialog) {
    dialog->EndDialog(0);
}

// 0x0044b200. Not exact (962 of 5232 bytes, 5292 compiled: retail shares one
// frame slot between the two ConnectionInfoType[5] arrays, VC6 gives each its
// own, so every later frame offset differs; docs/DIALOGPROCS.md forms tried).
// The main menu's events: the single, multiplayer and option buttons and
// the connection set-up behind them.
void MainDlg::HandleEvent(DialogEvent* event) {
    char name[16];
    char path[260];
    int count;
    void* address;
    unsigned long size;
    switch (event->kind) {
    case kDialogInit:
        menuSingleAnimation = FindControl("MenuSingleAnimation", 5);
        menuMultiAnimation = FindControl("MenuMultiAnimation", 5);
        menuUserAnimation = FindControl("MenuUserAnimation", 5);
        menuSingleAnimation->Show(0, 0);
        menuMultiAnimation->Show(0, 0);
        menuUserAnimation->Show(0, 0);
        singleMenuOpen = 0;
        multiMenuOpen = 0;
        userMenuOpen = 0;
        movieRestartTime = 0.0f;
        g_TrackGame->ui->userNameDialogOpen = 0;
        g_TrackGame->mode.championshipInProgress = 0;
        FillProfileList();
        ShowCurrentProfile();
        if (g_TrackGame->profileDirectory->count >= 1 && g_TrackGame->ui->profileLoaded) {
            if (event->param == 0x63) {
                PlayerRemovedDlg* dialog = new(__FILE__, 168) PlayerRemovedDlg;
                g_TrackGame->ui->gui->ShowDialog(dialog, kMenuPlayerRemoved, 0xc, 0, this, 0, 0, 1);
            }
        } else {
            g_TrackGame->ui->OpenMenu(kMenuUserNameBba);
        }
        if (g_TrackGame->proCircuit) {
            delete g_TrackGame->proCircuit;
            g_TrackGame->proCircuit = 0;
        }
        FindControl("MenuReplay", 0)->SetEnabled(0);
        FindControl("MenuHighScore", 0)->SetEnabled(0);
        FindControl("MenuCredits", 0)->SetEnabled(0);
        FindControl("ButProCircuit", 0)->SetEnabled(0);
        movieControl = 0;
        break;
    case kDialogCommand:
        if (!_stricmp("MenuSingle", event->controlName)) {
            singleMenuOpen = singleMenuOpen == 0;
            menuSingleAnimation->Show(singleMenuOpen, 1);
            movieRestartPending = 1;
            if (singleMenuOpen) {
                movieRestartTime = 0.0f;
                if (movieControl) {
                    movieControl->moviePlayer->SetPaused(1);
                    movieControl->Show(0, 1);
                }
            } else if (movieControl) {
                movieControl->moviePlayer->SetPaused(1);
                movieControl->Show(0, 1);
            }
            if (multiMenuOpen) {
                menuMultiAnimation->Show(0, 1);
                multiMenuOpen = 0;
                EndNetworkGame();
                g_TrackGame->ui->userNameDialogOpen = 0;
            }
            if (userMenuOpen) {
                menuUserAnimation->Show(0, 1);
                userMenuOpen = 0;
            }
        } else if (!_stricmp("MenuMulti", event->controlName)) {
            multiMenuOpen = multiMenuOpen == 0;
            menuMultiAnimation->Show(multiMenuOpen, 1);
            if (singleMenuOpen) {
                menuSingleAnimation->Show(0, 1);
                singleMenuOpen = 0;
            }
            if (userMenuOpen) {
                menuUserAnimation->Show(0, 1);
                userMenuOpen = 0;
            }
            if (multiMenuOpen) {
                guiManager->RecreateCursors(guiManager->waitCursorImage, 1);
                FindControl("ButIPX", 1)->SetEnabled(0);
                FindControl("ButTCP", 1)->SetEnabled(0);
                FindControl("ButZone", 1)->SetEnabled(1);
                FindControl("ButCable", 1)->SetEnabled(0);
                FindControl("ButModem", 1)->SetEnabled(0);
                g_TrackGame->mode.multiplayerSettings.multiplayerAiRacerCount = 0;
                if (EnsureNetworkInterface()) {
                    ConnectionInfoType connections[5];
                    g_TrackGame->network->EnumConnections(connections, &count);
                    for (int i = 0; i < count; i++) {
                        if (!memcmp(connections[i].provider, &DPSPGUID_IPX, sizeof(GUID)))
                            FindControl("ButIPX", 1)->SetEnabled(1);
                        else if (!memcmp(connections[i].provider, &DPSPGUID_TCPIP, sizeof(GUID)))
                            FindControl("ButTCP", 1)->SetEnabled(1);
                        else if (!memcmp(connections[i].provider, &DPSPGUID_SERIAL, sizeof(GUID)))
                            FindControl("ButCable", 1)->SetEnabled(1);
                        else if (!memcmp(connections[i].provider, &DPSPGUID_MODEM, sizeof(GUID)))
                            FindControl("ButModem", 1)->SetEnabled(1);
                    }
                }
                guiManager->RecreateCursors(guiManager->cursorImage, 0);
            } else {
                EndNetworkGame();
                g_TrackGame->ui->userNameDialogOpen = 0;
            }
        } else if (!_stricmp("MenuUserProfile", event->controlName) || !_stricmp("ButCancelProfile", event->controlName)) {
            userMenuOpen = userMenuOpen == 0;
            menuUserAnimation->Show(userMenuOpen, 1);
            if (multiMenuOpen) {
                menuMultiAnimation->Show(0, 1);
                multiMenuOpen = 0;
                EndNetworkGame();
                g_TrackGame->ui->userNameDialogOpen = 0;
            }
            if (userMenuOpen)
                RequestHover(FindControl("LstProfiles", 3), 0, 0);
            if (singleMenuOpen) {
                menuSingleAnimation->Show(0, 1);
                singleMenuOpen = 0;
            }
        } else if (!_stricmp("MenuOptions", event->controlName)) {
            OptionsDlg* dialog = new(__FILE__, 345) OptionsDlg;
            guiManager->ShowDialog(dialog, 0, 2, 0, this, 0, 0, 1);
        } else if (!_stricmp("ButStuntQuarry", event->controlName)) {
            if (movieControl)
                movieControl->moviePlayer->Stop();
            g_TrackGame->mode.savedSettings.eventType = kEventStunt;
            g_TrackGame->mode.savedSettings.series = 0;
            g_TrackGame->mode.currentSeriesDirectory = (int)"Teraform\\Quarries";
            SinglePlayerDlg* dialog = new(__FILE__, 352) SinglePlayerDlg;
            g_TrackGame->ui->gui->ShowDialog(dialog, 0, 2, 0, 0, 0, 0, 1);
            event->dialog->EndDialog(0);
            event->handled = 1;
        } else if (!_stricmp("ButBaja", event->controlName)) {
            if (movieControl)
                movieControl->moviePlayer->Stop();
            g_TrackGame->mode.savedSettings.eventType = kEventBaja;
            g_TrackGame->mode.savedSettings.series = 1;
            g_TrackGame->mode.currentSeriesDirectory = (int)"Teraform\\Baja";
            SinglePlayerDlg* dialog = new(__FILE__, 360) SinglePlayerDlg;
            g_TrackGame->ui->gui->ShowDialog(dialog, 0, 2, 0, 0, 0, 0, 1);
            event->dialog->EndDialog(0);
            event->handled = 1;
        } else if (!_stricmp("ButSupercross", event->controlName)) {
            if (movieControl)
                movieControl->moviePlayer->Stop();
            g_TrackGame->mode.savedSettings.eventType = kEventSupercross;
            g_TrackGame->mode.savedSettings.series = 3;
            g_TrackGame->mode.currentSeriesDirectory = (int)"Teraform\\SX";
            SinglePlayerDlg* dialog = new(__FILE__, 368) SinglePlayerDlg;
            g_TrackGame->ui->gui->ShowDialog(dialog, 0, 2, 0, 0, 0, 0, 1);
            event->dialog->EndDialog(0);
            event->handled = 1;
        } else if (!_stricmp("ButEnduro", event->controlName)) {
            if (movieControl)
                movieControl->moviePlayer->Stop();
            g_TrackGame->mode.savedSettings.eventType = kEventEnduro;
            g_TrackGame->mode.savedSettings.series = 5;
            g_TrackGame->mode.currentSeriesDirectory = (int)"Teraform\\Enduro";
            SinglePlayerDlg* dialog = new(__FILE__, 376) SinglePlayerDlg;
            g_TrackGame->ui->gui->ShowDialog(dialog, 0, 2, 0, 0, 0, 0, 1);
            event->dialog->EndDialog(0);
            event->handled = 1;
        } else if (!_stricmp("ButNationals", event->controlName)) {
            if (movieControl)
                movieControl->moviePlayer->Stop();
            g_TrackGame->mode.savedSettings.eventType = kEventNationals;
            g_TrackGame->mode.savedSettings.series = 2;
            g_TrackGame->mode.currentSeriesDirectory = (int)"Teraform\\National";
            SinglePlayerDlg* dialog = new(__FILE__, 384) SinglePlayerDlg;
            g_TrackGame->ui->gui->ShowDialog(dialog, 0, 2, 0, 0, 0, 0, 1);
            event->dialog->EndDialog(0);
            event->handled = 1;
        } else if (!_stricmp("ButProCircuit", event->controlName)) {
            if (movieControl)
                movieControl->moviePlayer->Stop();
            PCStartupDlg* dialog = new(__FILE__, 389) PCStartupDlg;
            g_TrackGame->ui->gui->ShowDialog(dialog, 0, 2, 0, 0, 0, 0, 1);
            event->dialog->EndDialog(0);
            event->handled = 1;
        } else if (!_stricmp("ButLoadProfile", event->controlName)) {
            g_TrackGame->mode.SaveProfile();
            if (UseSelectedProfile(event))
                g_TrackGame->MuteSound();
            RequestHover(FindControl("LstProfiles", 3), 0, 0);
            ShowCurrentProfile();
            userMenuOpen = 0;
            menuUserAnimation->Show(0, 1);
        } else if (!_stricmp("ButNewProfile", event->controlName)) {
            g_TrackGame->mode.SaveProfile();
            g_TrackGame->ui->OpenMenu(kMenuUserNameBb9);
            RequestHover(FindControl("LstProfiles", 3), 0, 0);
            FillProfileList();
            ShowCurrentProfile();
            userMenuOpen = 0;
            menuUserAnimation->Show(0, 1);
        } else if (!_stricmp("ButRemoveProfile", event->controlName)) {
            UIListBox* list = static_cast<UIListBox*>(FindControl("LstProfiles", 0));
            short row = list->GetSelectedRow();
            if (!_stricmp(list->GetRowText(-1), g_TrackGame->mode.profileName)) {
                NoDelCurProfileDlg* dialog = new(__FILE__, 423) NoDelCurProfileDlg;
                guiManager->ShowDialog(dialog, 0, 4, 0, this, 0, 0, 1);
            } else if (row != -1) {
                g_RemoveProfileRow = row;
                RemoveProfileDlg* dialog = new(__FILE__, 426) RemoveProfileDlg;
                guiManager->ShowDialog(dialog, kMenuRemoveProfile, 4, 0, this,
                                                  (int)list->GetRowText(-1), 0, 1);
            }
            RequestHover(list, 0, 0);
            FillProfileList();
        } else if (!_stricmp("ButIPX", event->controlName)) {
            g_TrackGame->ui->userNameDialogOpen = 1;
            if (g_TrackGame->network->CreateAddress(DPSPGUID_IPX, "", "", 0, &address, &size) &&
                g_TrackGame->network->InitializeConnection(address, size, 1)) {
                DebugFree(address, __FILE__, 443);
                g_TrackGame->ui->OpenMenu(kMenuHostJoin85c);
            }
        } else if (!_stricmp("ButTCP", event->controlName)) {
            g_TrackGame->ui->userNameDialogOpen = 1;
            ChooseTCPMethodDlg* dialog = new(__FILE__, 453) ChooseTCPMethodDlg;
            guiManager->ShowDialog(dialog, 0, 4, 0, this, 0, 0, 1);
        } else if (!_stricmp("ButZone", event->controlName)) {
            g_TrackGame->openLocalizedWebPageOnExit = 1;
            event->dialog->EndDialog(0);
            event->handled = 1;
            g_TrackGame->ui->OpenExitDialog();
        } else if (!_stricmp("ButCable", event->controlName)) {
            g_TrackGame->ui->userNameDialogOpen = 1;
            g_TrackGame->ui->OpenMenu(kMenuSerialPopup);
        } else if (!_stricmp("ButModem", event->controlName)) {
            g_TrackGame->ui->userNameDialogOpen = 1;
            ConnectionInfoType connections[5];
            g_TrackGame->network->EnumConnections(connections, &count);
            for (int i = 0; i < count; i++) {
                if (!memcmp(connections[i].provider, &DPSPGUID_MODEM, sizeof(GUID))) {
                    g_TrackGame->network->directPlay->InitializeConnection(connections[i].connection, 0);
                    g_TrackGame->ui->OpenMenu(kMenuWaitOrCall);
                    return;
                }
            }
        } else if (!_stricmp("MenuReplay", event->controlName)) {
            GhostReplayDlg* dialog = new(__FILE__, 487) GhostReplayDlg;
            guiManager->ShowDialog(dialog, 0, 2, 0, 0, 0, 0, 1);
            EndDialog(0);
        } else if (!_stricmp("MenuHighScore", event->controlName)) {
            TrackRecordDlg* dialog = new(__FILE__, 492) TrackRecordDlg;
            guiManager->ShowDialog(dialog, kMenuTrackRecord911, 2, 0, 0, 0, 0, 1);
            EndDialog(0);
        } else if (!_stricmp("MenuCredits", event->controlName)) {
            CreditsVidDlg* dialog = new(__FILE__, 501) CreditsVidDlg;
            guiManager->ShowDialog(dialog, 0, 2, 0, 0, 0, 0, 1);
            EndDialog(0);
        } else if (!_stricmp("MenuHelp", event->controlName)) {
            g_TrackGame->mode.OpenHelp("MCM2HELP", 0);
        } else if (!_stricmp("MenuExit", event->controlName)) {
            EndDialog(0);
            g_TrackGame->ui->OpenExitDialog();
        }
        break;
    case 9:
        if (event->code == 0x1e || event->code == 0x32) {
            UIListBox* list = static_cast<UIListBox*>(FindControl("LstProfiles", 0));
            if (event->code == 0x1e) {
                list->AddRow(g_TrackGame->mode.profileName, 0, 0);
                list->Sort(1);
                list->SelectRowByText(g_TrackGame->mode.profileName);
            } else if (event->code == 0x32) {
                COPY_TEXT(name, list->GetRowText(g_RemoveProfileRow), 16);
                sprintf(path, "%s\\%s", "ui\\profile", name);
                if (g_TrackGame->profileDirectory->DeleteTree(path)) {
                    g_TrackGame->profileDirectory->Scan();
                    list->RemoveRow(g_RemoveProfileRow);
                }
            }
            FillProfileList();
            ShowCurrentProfile();
            if (userMenuOpen)
                RequestHover(list, 0, 0);
        }
        if (event->code == 0x1f)
            ShowCurrentProfile();
        if (event->code == 0x63) {
            event->dialog->EndDialog(0);
            event->handled = 1;
        }
        if (event->code == 0x3d)
            g_TrackGame->ui->OpenMenu(kMenuHostJoin85d);
        if (event->code == 0x3c) {
            if (g_TrackGame->network->CreateAddress(DPSPGUID_TCPIP, "", "", 0, &address, &size) &&
                g_TrackGame->network->InitializeConnection(address, size, 2)) {
                DebugFree(address, __FILE__, 596);
                g_TrackGame->ui->OpenMenu(kMenuHostJoin85c);
            }
        }
        break;
    case kDialogClose:
        userMenuOpen = 0;
        multiMenuOpen = 0;
        singleMenuOpen = 0;
        menuUserAnimation = 0;
        menuMultiAnimation = 0;
        menuSingleAnimation = 0;
        break;
    }
}

// 0x0044c6b0
int MainDlg::Tick(float frameTime) {
    if (singleMenuOpen) {
        FindControl("ScreenOverCtl", 0)->RequestRedraw();
        if (singleMenuOpen && !menuSingleAnimation->transitionState && movieRestartPending) {
            if (movieRestartTime < 4.0f) {
                movieRestartTime = g_TrackGame->frameTime + movieRestartTime;
            } else {
                movieRestartPending = 0;
                if (movieControl) {
                    movieControl->moviePlayer->Restart();
                    movieControl->moviePlayer->SetPaused(movieRestartPending);
                    movieControl->Show(1, 1);
                }
            }
        }
    }
    return UIDialog::Tick(frameTime);
}

// 0x0044c7a0
void MainDlg::FillProfileList() {
    char name[260];
    UIListBox* list = static_cast<UIListBox*>(FindControl("LstProfiles", 0));
    list->RemoveAllRows();
    g_TrackGame->profileDirectory->SetDirectory("ui\\profile");
    g_TrackGame->profileDirectory->SetPattern("*", 0);
    g_TrackGame->profileDirectory->Scan();
    g_TrackGame->profileDirectory->CurrentName(name);
    if (name[0])
        list->AddRow(name, 0, 0);
    while (g_TrackGame->profileDirectory->NextName(name)) {
        if (name[0])
            list->AddRow(name, 0, 0);
    }
    list->Sort(1);
    list->SetRowTextColor(0xfeb97a, -1);
    list->SelectRowByText(g_TrackGame->mode.profileName);
    list->SetSelectColor(0xffffff);
    list->SetSelectBoxColor(0xfeb97a);
}

// 0x0044c8c0
void MainDlg::ShowCurrentProfile() {
    char label[128];
    char text[128];
    UIControl* control = FindControl("TxtCurrentProfile", 12);
    g_TrackGame->LoadResourceString(0x1466, label, 128);
    sprintf(text, "%s %s", label, g_TrackGame->mode.profileName);
    control->SetText(text);
}

// 0x0044c930
void SetStatsButtonResources(DialogEvent* event, int resource1, int resource2, int resource3,
                             int resource4) {
    UIControl* button;
    if (resource1) {
        button = event->dialog->FindControl("ButStats1", 0);
        button->SetTextFromResource(g_TrackGame->resourceInstance, resource1);
    }
    if (resource2) {
        button = event->dialog->FindControl("ButStats2", 0);
        button->SetTextFromResource(g_TrackGame->resourceInstance, resource2);
    }
    if (resource3) {
        button = event->dialog->FindControl("ButStats3", 0);
        button->SetTextFromResource(g_TrackGame->resourceInstance, resource3);
    }
    if (resource4) {
        button = event->dialog->FindControl("ButStats4", 0);
        button->SetTextFromResource(g_TrackGame->resourceInstance, resource4);
    }
}

// 0x0044c9f0
void SetStatsButtonTexts(DialogEvent* event, const char* text1, const char* text2, const char* text3,
                         const char* text4) {
    UIControl* button;
    if (text1) {
        button = event->dialog->FindControl("ButStats1", 0);
        button->SetText(text1);
    }
    if (text2) {
        button = event->dialog->FindControl("ButStats2", 0);
        button->SetText(text2);
    }
    if (text3) {
        button = event->dialog->FindControl("ButStats3", 0);
        button->SetText(text3);
    }
    if (text4) {
        button = event->dialog->FindControl("ButStats4", 0);
        button->SetText(text4);
    }
}

// 0x0044ca80
void ClearStatsLists(DialogEvent* event) {
    static_cast<UIListBox*>(event->dialog->FindControl("LstStats1", 0))->RemoveAllRows();
    static_cast<UIListBox*>(event->dialog->FindControl("LstStats2", 0))->RemoveAllRows();
    static_cast<UIListBox*>(event->dialog->FindControl("LstStats3", 0))->RemoveAllRows();
    static_cast<UIListBox*>(event->dialog->FindControl("LstStats4", 0))->RemoveAllRows();
}

// 0x0044cae0
void AddStatsRows(DialogEvent* event, const char* row1, const char* row2, const char* row3,
                  const char* row4) {
    UIListBox* list;
    if (row1) {
        list = static_cast<UIListBox*>(event->dialog->FindControl("LstStats1", 0));
        list->AddRow(row1, 0, 0);
    }
    if (row2) {
        list = static_cast<UIListBox*>(event->dialog->FindControl("LstStats2", 0));
        list->AddRow(row2, 0, 0);
    }
    if (row3) {
        list = static_cast<UIListBox*>(event->dialog->FindControl("LstStats3", 0));
        list->AddRow(row3, 0, 0);
    }
    if (row4) {
        list = static_cast<UIListBox*>(event->dialog->FindControl("LstStats4", 0));
        list->AddRow(row4, 0, 0);
    }
}

// 0x0044cb80
void ChooseTCPMethodDlg::HandleEvent(DialogEvent* event) {
    switch (event->kind) {
    case kDialogInit: {
        UIControl* control = FindControl("ButLeft", 1);
        control->SetTextFromResource(g_TrackGame->resourceInstance, 0x13e7);
        control = FindControl("ButMiddle", 1);
        control->SetTextFromResource(g_TrackGame->resourceInstance, 0x13e6);
        control = FindControl("ButRight", 1);
        control->SetTextFromResource(g_TrackGame->resourceInstance, 0x13dc);
        control = FindControl("TitleText", 12);
        control->SetTextFromResource(g_TrackGame->resourceInstance, 0x13e8);
        UIControl* prompt = FindControl("TxtPrompt", 12);
        prompt->wordWrap = 1;
        prompt->SetTextFromResource(g_TrackGame->resourceInstance, 0x13fe);
        break;
    }
    case kDialogCommand:
        if (!_stricmp("ButLeft", event->controlName)) {
            event->dialog->EndDialog(0x3c);
            event->handled = 1;
        } else if (!_stricmp("ButMiddle", event->controlName)) {
            event->dialog->EndDialog(0x3d);
            event->handled = 1;
        } else if (!_stricmp("ButRight", event->controlName)) {
            event->dialog->EndDialog(0);
            event->handled = 1;
        }
        break;
    }
}

// 0x0044ccf0
void NewbieDlg::HandleEvent(DialogEvent* event) {
    switch (event->kind) {
    case kDialogInit: {
        UIControl* control = FindControl("ButLeft", 1);
        control->Show(0, 1);
        control->keyBind = 0;
        FindControl("ButRight", 1)->Show(0, 1);
        control = FindControl("ButMiddle", 1);
        control->SetTextFromResource(g_TrackGame->resourceInstance, 0x13e9);
        control->keyBind = 0x1c;
        control = FindControl("TitleText", 12);
        control->SetTextFromResource(g_TrackGame->resourceInstance, 0x13ea);
        UIControl* prompt = FindControl("TxtPrompt", 12);
        prompt->wordWrap = 1;
        prompt->SetTextFromResource(g_TrackGame->resourceInstance, 0x1400);
        break;
    }
    case kDialogCommand:
        if (!_stricmp("ButMiddle", event->controlName)) {
            event->dialog->EndDialog(0x33);
            event->handled = 1;
        }
        break;
    }
}

// 0x0044ce10
void NoDelCurProfileDlg::HandleEvent(DialogEvent* event) {
    switch (event->kind) {
    case kDialogInit: {
        UIControl* control = FindControl("ButLeft", 1);
        control->Show(0, 1);
        control->keyBind = 0;
        FindControl("ButRight", 1)->Show(0, 1);
        control = FindControl("ButMiddle", 1);
        control->SetTextFromResource(g_TrackGame->resourceInstance, 0x13e9);
        control->keyBind = 0x1c;
        control = FindControl("TitleText", 12);
        control->SetTextFromResource(g_TrackGame->resourceInstance, 0x146d);
        UIControl* prompt = FindControl("TxtPrompt", 12);
        prompt->wordWrap = 1;
        prompt->SetTextFromResource(g_TrackGame->resourceInstance, 0x146e);
        break;
    }
    case kDialogCommand:
        if (!_stricmp("ButMiddle", event->controlName))
            EndDialog(0);
        break;
    }
}

// 0x0044cf20
void SinglePlayerDlg::HandleEvent(DialogEvent* event) {
    switch (event->kind) {
    case kDialogInit: {
        eventPage = 0;
        bikeRiderPage = 0;
        raceInfoPage = 0;
        UIRadioButton* tab = static_cast<UIRadioButton*>(FindControl("EventTab", 4));
        tab->SetStateTextFromResource(0, g_TrackGame->resourceInstance, 0x13e3);
        tab->SetStateTextFromResource(1, g_TrackGame->resourceInstance, 0x13e3);
        tab->SetTextAlign(0x12);
        tab->SelectInGroup(0);
        tab = static_cast<UIRadioButton*>(FindControl("BikeRiderTab", 4));
        tab->SetStateTextFromResource(0, g_TrackGame->resourceInstance, 0x13e4);
        tab->SetStateTextFromResource(1, g_TrackGame->resourceInstance, 0x13e4);
        tab->SetTextAlign(0x12);
        tab = static_cast<UIRadioButton*>(FindControl("RaceInfoTab", 4));
        tab->SetStateTextFromResource(0, g_TrackGame->resourceInstance, 0x13e5);
        tab->SetStateTextFromResource(1, g_TrackGame->resourceInstance, 0x13e5);
        tab->SetTextAlign(0x12);
        memcpy(&g_TrackGame->mode.raceSettings, &g_TrackGame->mode.savedSettings,
               sizeof(g_TrackGame->mode.savedSettings));
        memcpy(g_TrackGame->mode.garageOptions, g_TrackGame->mode.optionsBackup,
               sizeof(g_TrackGame->mode.optionsBackup));
        memcpy(&g_TrackGame->mode.racerChoice, &g_TrackGame->mode.racerChoiceBackup,
               sizeof(g_TrackGame->mode.racerChoiceBackup));
        g_TrackGame->mode.difficulty = g_TrackGame->mode.savedDifficulty;
        g_TrackGame->mode.SelectSeries(g_TrackGame->mode.raceSettings.eventType);
        if (openingMenu == kMenu88e) {
            static_cast<UIRadioButton*>(FindControl("RaceInfoTab", 4))->SelectInGroup(0);
            OpenPage(2);
        } else {
            static_cast<UIRadioButton*>(FindControl("EventTab", 4))->SelectInGroup(0);
            OpenPage(0);
        }
        break;
    }
    case kDialogCommand:
        if (!_stricmp("Back", event->controlName)) {
            if (eventPage)
                eventPage->UpdateBoundValues(1);
            if (bikeRiderPage)
                bikeRiderPage->UpdateBoundValues(1);
            UpdateBoundValues(1);
            memcpy(&g_TrackGame->mode.savedSettings, &g_TrackGame->mode.raceSettings,
                   sizeof(g_TrackGame->mode.savedSettings));
            memcpy(g_TrackGame->mode.optionsBackup, g_TrackGame->mode.garageOptions,
                   sizeof(g_TrackGame->mode.optionsBackup));
            memcpy(&g_TrackGame->mode.racerChoiceBackup, &g_TrackGame->mode.racerChoice,
                   sizeof(g_TrackGame->mode.racerChoiceBackup));
            g_TrackGame->mode.savedDifficulty = g_TrackGame->mode.difficulty;
            g_TrackGame->ui->OpenMenu(kMenuMain);
            event->dialog->EndDialog(0);
            event->handled = 1;
        } else if (!_stricmp("Start", event->controlName)) {
            if (eventPage)
                eventPage->UpdateBoundValues(1);
            if (g_TrackGame->mode.raceSettings.series == -1) {
                ChoiceDlg* dialog = new(__FILE__, 1274) ChoiceDlg;
                guiManager->ShowDialog(dialog, 0, 4, 0,
                                                  this, 0, 0, 1);
                char text[1024];
                strcpy(text, "You must choose one of the following trial version tracks:\n"
                             "Stunt Event: Donner Pass, or\n"
                             "Nationals Race: A Voodoo Basin\n");
                dialog->SetTextsOrResources("Trial Version", 0, text, 0, 0, 0, 0, 0x13e9, 0, 0);
                dialog->FindControl("TxtPrompt", 0)->wordWrap = 1;
            } else if (g_TrackGame->mode.showNewbieDialog) {
                NewbieDlg* dialog = new(__FILE__, 1292) NewbieDlg;
                guiManager->ShowDialog(dialog, 0, 4, 0,
                                                  this, 0, 0, 1);
            } else {
                g_TrackGame->ui->HideScene();
                g_TrackGame->mode.raceSettings.multiplayerAiRacerCount = 0;
                if (eventPage)
                    eventPage->UpdateBoundValues(1);
                if (bikeRiderPage)
                    bikeRiderPage->UpdateBoundValues(1);
                if (raceInfoPage)
                    raceInfoPage->UpdateBoundValues(1);
                if (g_TrackGame->mode.saveReplay && g_TrackGame->mode.raceSettings.raceMode != kRaceModeGhostRace) {
                    g_TrackGame->useReplayTape = 1;
                    g_TrackGame->playingReplay = 0;
                } else {
                    g_TrackGame->useReplayTape = 0;
                    g_TrackGame->playingReplay = 0;
                }
                memcpy(&g_TrackGame->mode.savedSettings, &g_TrackGame->mode.raceSettings,
                       sizeof(g_TrackGame->mode.savedSettings));
                memcpy(g_TrackGame->mode.optionsBackup, g_TrackGame->mode.garageOptions,
                       sizeof(g_TrackGame->mode.optionsBackup));
                memcpy(&g_TrackGame->mode.racerChoiceBackup, &g_TrackGame->mode.racerChoice,
                       sizeof(g_TrackGame->mode.racerChoiceBackup));
                g_TrackGame->mode.savedDifficulty = g_TrackGame->mode.difficulty;
                if (g_TrackGame->mode.raceSettings.raceMode == kRaceModeGhostRace && g_TrackGame->mode.ghostFile[0]) {
                    // The ghost's header (KrustyUI+0x4b4) holds the settings it was raced with.
                    memcpy(&g_TrackGame->mode.raceSettings, &g_TrackGame->ui->ghostHeader.raceSettings,
                           sizeof(g_TrackGame->mode.savedSettings));
                } else {
                    g_TrackGame->mode.ghostFile[0] = 0;
                }
                LeaveMenusForRace();
                MarkPendingRelease();
            }
        } else if (!_stricmp("EventTab", event->controlName)) {
            OpenPage(0);
        } else if (!_stricmp("BikeRiderTab", event->controlName)) {
            OpenPage(1);
        } else if (!_stricmp("RaceInfoTab", event->controlName)) {
            OpenPage(2);
        } else if (!_stricmp("Options", event->controlName)) {
            OptionsDlg* dialog = new(__FILE__, 1347) OptionsDlg;
            guiManager->ShowDialog(dialog, 0, 2, 0,
                                              this, 0, 0, 1);
        } else if (!_stricmp("Joystick", event->controlName)) {
            OptionsDlg* dialog = new(__FILE__, 1350) OptionsDlg;
            guiManager->ShowDialog(dialog, 0, 2, 0,
                                              this, 1, 0, 1);
        } else if (!_stricmp("Help", event->controlName)) {
            g_TrackGame->mode.OpenHelp("MCM2HELP", 0);
        }
        break;
    case 9: {
        int code = event->code;
        if (code == 0x33) {
            static_cast<UIRadioButton*>(FindControl("BikeRiderTab", 4))->SelectInGroup(0);
            OpenPage(1);
        } else if (code == 0x51) {
            if (bikeRiderPage) {
                bikeRiderPage->UpdateBoundValues(0);
                bikeRiderPage->FillBikeRiderLists();
                bikeRiderPage->ApplyChosenRider();
                bikeRiderPage->ApplyChosenBike();
            }
        } else if (code == 0x66) {
            static_cast<UIRadioButton*>(FindControl("EventTab", 4))->SelectInGroup(0);
            OpenPage(0);
        }
        break;
    }
    case kDialogClose:
        if (parentDialog)
            parentDialog->SetShown(1);
        break;
    }
}

// 0x0044d740
void SinglePlayerDlg::OpenPage(int page) {
    CameraRect area;
    area.left = 16;
    area.top = 41;
    area.right = 626;
    area.bottom = 396;
    if (eventPage && page != 0) {
        eventPage->Release();
        eventPage = 0;
    }
    if (bikeRiderPage && page != 1) {
        bikeRiderPage->Release();
        bikeRiderPage = 0;
    }
    if (raceInfoPage && page != 2) {
        raceInfoPage->Release();
        raceInfoPage = 0;
    }
    switch (page) {
    case 0:
        if (!eventPage) {
            eventPage = new(__FILE__, 1401) SPEventDlg;
            g_TrackGame->ui->gui->ShowDialog(eventPage, 0, 1, &area, this, 0, 0, 1);
        }
        break;
    case 1:
        if (!bikeRiderPage) {
            bikeRiderPage = new(__FILE__, 1407) SPBikeRiderDlg;
            g_TrackGame->ui->gui->ShowDialog(bikeRiderPage, 0, 1, &area, this, 0, 0, 1);
        }
        break;
    case 2:
        if (!raceInfoPage) {
            raceInfoPage = new(__FILE__, 1413) SPRaceInfoDlg;
            g_TrackGame->ui->gui->ShowDialog(raceInfoPage, 0, 1, &area, this, 0, 0, 1);
        }
        break;
    }
}

// 0x0044d950
void SPEventDlg::HandleEvent(DialogEvent* event) {
    char text[128];
    switch (event->kind) {
    case kDialogInit: {
        RaceSettings* settings = &g_TrackGame->mode.raceSettings;
        UIListBox* list = static_cast<UIDropDownList*>(FindControl("EventTypeDropDown", 6))->listPart;
        g_TrackGame->LoadResourceString(0x13ed, text, 0x80);
        list->AddRow(text, kEventBaja, 0);
        g_TrackGame->LoadResourceString(0x13ee, text, 0x80);
        list->AddRow(text, kEventStunt, 0);
        g_TrackGame->LoadResourceString(0x13f0, text, 0x80);
        list->AddRow(text, kEventEnduro, 0);
        g_TrackGame->LoadResourceString(0x13ef, text, 0x80);
        list->AddRow(text, kEventNationals, 0);
        g_TrackGame->LoadResourceString(0x13f2, text, 0x80);
        list->AddRow(text, kEventSupercross, 0);
        list->SelectRowByData(settings->eventType);
        list = static_cast<UIDropDownList*>(FindControl("RaceModeDropDown", 6))->listPart;
        g_TrackGame->LoadResourceString(0x13f3, text, 0x80);
        list->AddRow(text, kRaceModePractice, 0);
        g_TrackGame->LoadResourceString(0x13f4, text, 0x80);
        list->AddRow(text, kRaceModeSingleEvent, 0);
        g_TrackGame->LoadResourceString(0x13f5, text, 0x80);
        list->AddRow(text, kRaceModeTournament, 1);
        g_TrackGame->LoadResourceString(0x13f6, text, 0x80);
        list->AddRow(text, kRaceModeGhostRace, 1);
        list->SelectRow(settings->raceMode);
        FindControl("OpponentsListBox", 0)->BindValue(&settings->aiRacerCount);
        FindControl("ChkRecordRace", 0)->Show(0, 1);
        FindControl("RadLODEasy", 0)->BindValue(&g_TrackGame->mode.difficulty);
        UIListBox* gates = static_cast<UIListBox*>(FindControl("LstNumGates", 3));
        gates->RemoveAllRows();
        for (int i = 10; i <= 30; i++) {
            _itoa(i, text, 10);
            gates->AddRow(text, i, 0);
        }
        static_cast<UIEditBox*>(FindControl("EditSeed", 0xb))->SetAcceptedCharacters("0123456789");
        UpdateBoundValues(0);
        ApplyEventType();
        ShowRaceModeControls();
        ghostHeaderCount = 0;
        ghostHeaders = 0;
        ghostPathCount = 0;
        ghostPaths = 0;
        if (g_TrackGame->mode.raceSettings.raceMode == kRaceModeGhostRace)
            ListGhosts();
        break;
    }
    case kDialogCommand:
        if (!_stricmp("ChkRandomGates", event->controlName))
            ShowRaceModeControls();
        if (!_stricmp("TrackLeft", event->controlName)) {
            UIListBox* list = static_cast<UIDropDownList*>(FindControl("DDLTextBox", 6))->listPart;
            int rows = list->rowCount;
            list->SelectRow((list->GetSelectedRow() + rows - 1) % rows);
            list->ReportClick(0);
        } else if (!_stricmp("TrackRight", event->controlName)) {
            UIListBox* list = static_cast<UIDropDownList*>(FindControl("DDLTextBox", 6))->listPart;
            int rows = list->rowCount;
            list->SelectRow((list->GetSelectedRow() + 1) % rows);
            list->ReportClick(0);
        } else if (!_stricmp("GhostLeft", event->controlName)) {
            UIListBox* list = static_cast<UIDropDownList*>(FindControl("DDLGhostRaces", 6))->listPart;
            int rows = list->rowCount;
            list->SelectRow((list->GetSelectedRow() + rows - 1) % rows);
            list->ReportClick(0);
        } else if (!_stricmp("GhostRight", event->controlName)) {
            UIListBox* list = static_cast<UIDropDownList*>(FindControl("DDLGhostRaces", 6))->listPart;
            int rows = list->rowCount;
            list->SelectRow((list->GetSelectedRow() + 1) % rows);
            list->ReportClick(0);
        } else if (!_stricmp("SeedLeft", event->controlName)) {
            char seed[32];
            UIEditBox* edit = static_cast<UIEditBox*>(FindControl("EditSeed", 0xb));
            edit->GetEditText(seed, 32);
            int value = atoi(seed) - 1;
            if (value < 0)
                value = 999;
            _itoa(value, seed, 10);
            edit->SetEditText(seed);
            guiUser->RequestFocus(edit, 0, 0);
        } else if (!_stricmp("SeedRight", event->controlName)) {
            char seed[32];
            UIEditBox* edit = static_cast<UIEditBox*>(FindControl("EditSeed", 0xb));
            edit->GetEditText(seed, 32);
            int value = atoi(seed) + 1;
            if (value > 999)
                value = 0;
            _itoa(value, seed, 10);
            edit->SetEditText(seed);
            guiUser->RequestFocus(edit, 0, 0);
        } else if (!_stricmp("OpponentsLeftArrow", event->controlName) ||
                   !_stricmp("OpponentsRightArrow", event->controlName)) {
            ShowRaceModeControls();
        }
        break;
    case kDialogListSelect:
        if (!_stricmp("RaceModeDropDown", event->controlName)) {
            if (static_cast<UIListBox*>(event->control)->GetRowData(-1) == kRaceModeGhostRace)
                ListGhosts();
            if (static_cast<UIListBox*>(event->control)->GetRowData(-1) != kRaceModeTournament) {
                g_TrackGame->mode.championshipInProgress = 0;
                g_TrackGame->eventManager->racesRun = 0;
            }
            ShowRaceModeControls();
        } else if (!_stricmp("EventTypeDropDown", event->controlName)) {
            UpdateBoundValues(1);
            ApplyEventType();
            ShowRaceModeControls();
            ListGhosts();
        } else if (!_stricmp("DDLTextBox", event->controlName)) {
            ListGhosts();
            strcpy(g_TrackGame->mode.trackNames[g_TrackGame->mode.raceSettings.eventType],
                   static_cast<UIListBox*>(event->control)->GetRowText(-1));
        }
        break;
    }
}

// 0x0044dfc0: shows the controls that apply to the chosen race mode.
void SPEventDlg::ShowRaceModeControls() {
    char text[32];
    UIControl* record = FindControl("ChkRecordRace", 0);
    UIListBox* modes = static_cast<UIDropDownList*>(FindControl("RaceModeDropDown", 6))->listPart;
    int mode = modes->GetRowData(-1);
    UIControl* lapsBox = FindControl("LapsControlBox", 5);
    UIControl* racesBox = FindControl("RacesControlBox", 5);
    UIControl* ghostBox = FindControl("GhostBox", 5);
    UIControl* opponentsBox = FindControl("OpponentsControlBox", 5);
    opponentsBox->Show(1, 1);
    record->Show(0, 1);
    ghostBox->Show(0, 1);
    ShowGroup(0x3f3, 1);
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
    case kRaceModeGhostRace:
        opponentsBox->Show(0, 1);
        lapsBox->Show(0, 1);
        racesBox->Show(0, 1);
        record->Show(0, 1);
        ghostBox->Show(1, 1);
        ShowGroup(0x3f3, 0);
        break;
    }
    UIControl* waypoints = FindControl("WaypointBox", 5);
    RaceSettings& settings = g_TrackGame->mode.raceSettings;
    if (settings.eventType == kEventBaja && modes->GetRowData(-1) != kRaceModeGhostRace) {
        waypoints->Show(1, 1);
        if (static_cast<UIMultiState*>(FindControl("ChkRandomGates", 2))->GetSelectedState()) {
            EnableGroup(0x6f, 1);
            FindControl("LstNumGates", 0)->Show(1, 1);
            FindControl("EditSeed", 0)->Show(1, 1);
        } else {
            EnableGroup(0x6f, 0);
            FindControl("LstNumGates", 0)->Show(0, 1);
            FindControl("EditSeed", 0)->Show(0, 1);
        }
    } else {
        waypoints->Show(0, 1);
    }
    UIControl* racesLeft = FindControl("RacesLeftArrow", 9);
    UIControl* racesRight = FindControl("RacesRightArrow", 0xa);
    UIControl* opponentsLeft = FindControl("OpponentsLeftArrow", 0);
    UIControl* opponentsRight = FindControl("OpponentsRightArrow", 0);
    UIControl* racesLabel = FindControl("RacesLabel", 0xc);
    UIListBox* races = static_cast<UIListBox*>(FindControl("RacesListBox", 3));
    UIControl* opponents = FindControl("OpponentsListBox", 3);
    races->RemoveAllRows();
    for (int i = 3; i <= 7; i += 2) {
        sprintf(text, "%d", i);
        races->AddRow(text, i - 1, 0);
    }
    races->SelectRowByData(g_TrackGame->mode.raceSettings.races);
    if (settings.raceMode == kRaceModeTournament && g_TrackGame->mode.championshipInProgress) {
        opponentsLeft->Show(0, 1);
        opponentsRight->Show(0, 1);
        opponents->SetEnabled(0);
        racesLeft->Show(0, 1);
        racesRight->Show(0, 1);
        racesLabel->SetTextFromResource(g_TrackGame->resourceInstance, 0x92b);
        sprintf(text, "%d/%d", g_TrackGame->eventManager->racesRun + 1,
                g_TrackGame->mode.raceSettings.races + 1);
        races->RemoveAllRows();
        races->AddRow(text, 0, 0);
    } else {
        opponentsLeft->Show(1, 1);
        opponentsRight->Show(1, 1);
        opponents->SetEnabled(1);
        racesLeft->Show(1, 1);
        racesRight->Show(1, 1);
        racesLabel->SetTextFromResource(g_TrackGame->resourceInstance, 0x92a);
    }
}

// 0x0044e3e0: fills the race mode, opponent and lap lists for the chosen
// event type and lists its tracks.
void SPEventDlg::ApplyEventType() {
    char label[64];
    char text[256];
    UIListBox* types = static_cast<UIDropDownList*>(FindControl("EventTypeDropDown", 6))->listPart;
    int type = types->GetRowData(-1);
    RaceSettings& settings = g_TrackGame->mode.raceSettings;
    settings.eventType = type;
    g_TrackGame->mode.SelectSeries(type);
    UIListBox* modes = static_cast<UIDropDownList*>(FindControl("RaceModeDropDown", 6))->listPart;
    int row = modes->FindRowByData(kRaceModeGhostRace);
    if (type == kEventStunt) {
        if (row != -1) {
            if (modes->GetSelectedRow() == row) {
                modes->SelectRowByData(kRaceModePractice);
                settings.raceMode = kRaceModePractice;
            }
            modes->RemoveRow(row);
        }
    } else if (row == -1) {
        g_TrackGame->LoadResourceString(0x13f6, label, 128);
        modes->AddRow(label, kRaceModeGhostRace, 1);
    }
    UIControl* lapsLabel = FindControl("LapsLabel", 0xc);
    UIListBox* opponents = static_cast<UIListBox*>(FindControl("OpponentsListBox", 3));
    UIListBox* laps = static_cast<UIListBox*>(FindControl("LapsListBox", 3));
    FindControl("RacesListBox", 3);
    lapsLabel->SetTextFromResource(g_TrackGame->resourceInstance, 0x929);
    opponents->RemoveAllRows();
    int i;
    for (i = 0; i <= 4; i++) {
        sprintf(text, "%d", i);
        opponents->AddRow(text, i, 0);
    }
    laps->RemoveAllRows();
    for (i = type == 2 || type == 3 ? 2 : 1; i <= 5; i++) {
        sprintf(text, "%d", i);
        laps->AddRow(text, i, 0);
    }
    laps->SelectRowByData(g_TrackGame->mode.raceSettings.lapCount);
    if (type == 0) {
        lapsLabel->SetTextFromResource(g_TrackGame->resourceInstance, 0x92f);
        laps->RemoveAllRows();
        for (i = 2; i <= 5; i++) {
            sprintf(text, "%dm", i);
            laps->AddRow(text, i, 0);
        }
        laps->SelectRowByData((int)g_TrackGame->mode.raceSettings.timeLimitMinutes);
    }
    if (settings.eventType == kEventStunt) {
        g_TrackGame->mode.SelectSeries(0);
        FillTrackList(1, "PictureBox", "DDLTextBox", 0, this, 0);
        g_TrackGame->mode.SelectSeries(5);
        FillTrackList(1, "PictureBox", "DDLTextBox", 0, this, 1);
    } else {
        FillTrackList(1, "PictureBox", "DDLTextBox", 0, this, 0);
    }
    UpdateBoundValues(0);
    g_TrackGame->mode.SelectSeries(type);
    UIListBox* tracks = static_cast<UIDropDownList*>(FindControl("DDLTextBox", 6))->listPart;
    tracks->SelectRowByText(g_TrackGame->mode.trackNames[type]);
}

// 0x0044e6c0
void SPEventDlg::SyncValues(int apply) {
    char seed[128];
    RaceSettings* settings = &g_TrackGame->mode.raceSettings;
    if (apply) {
        if (settings->eventType != kEventStunt && settings->eventType != kEventTag)
            settings->lapCount = static_cast<UIListBox*>(FindControl("LapsListBox", 3))->GetRowData(-1);
        else
            settings->timeLimitMinutes = (float)static_cast<UIListBox*>(FindControl("LapsListBox", 3))->GetRowData(-1);
        if (!g_TrackGame->mode.championshipInProgress)
            settings->races = static_cast<UIListBox*>(FindControl("RacesListBox", 3))->GetRowData(-1);
        settings->treeCollision = static_cast<UIMultiState*>(FindControl("ChkTreeCollision", 2))->GetSelectedState();
        strcpy(settings->trackName, "");
        UIListBox* list = static_cast<UIDropDownList*>(FindControl("DDLTextBox", 6))->listPart;
        int index = list->GetRowData(-1);
        {
            char* name = g_TrackGame->ui->entries[index].fileName;
            int length = strlen(name);
            int count = length > 0xff ? 0xff : length;
            strncpy(settings->trackName, name, count);
            settings->trackName[count] = 0;
        }
        g_TrackGame->mode.SelectSeries(g_TrackGame->ui->entries[index].series);
        settings->trackNumber = g_TrackGame->ui->entries[index].scene;
        strcpy(g_TrackGame->mode.trackNames[g_TrackGame->mode.raceSettings.eventType], list->GetRowText(-1));
        g_TrackGame->mode.trackIndices[g_TrackGame->mode.raceSettings.eventType] = g_TrackGame->mode.raceSettings.trackNumber;
        if (static_cast<UIMultiState*>(FindControl("ChkRandomGates", 2))->GetSelectedState())
            settings->randomGates = 1;
        else
            settings->randomGates = 0;
        settings->gateCount = static_cast<UIListBox*>(FindControl("LstNumGates", 3))->GetRowData(-1);
        static_cast<UIEditBox*>(FindControl("EditSeed", 0xb))->GetEditText(seed, 128);
        settings->gateSeed = atoi(seed);
        list = static_cast<UIDropDownList*>(FindControl("EventTypeDropDown", 6))->listPart;
        settings->eventType = list->GetRowData(-1);
        list = static_cast<UIDropDownList*>(FindControl("RaceModeDropDown", 6))->listPart;
        settings->raceMode = list->GetRowData(-1);
        list = static_cast<UIDropDownList*>(FindControl("DDLGhostRaces", 6))->listPart;
        int ghost = list->GetRowData(-1);
        if (settings->raceMode == kRaceModeGhostRace && ghost != -1) {
            COPY_TEXT(g_TrackGame->mode.ghostFile, ghostPaths[ghost], 0x104);
            // KrustyUI+0x4b4 holds the header of the ghost raced against.
            g_TrackGame->ui->ghostHeader = ghostHeaders[ghost];
        } else {
            g_TrackGame->mode.ghostFile[0] = 0;
        }
    } else {
        static_cast<UIListBox*>(FindControl("RacesListBox", 3))->SelectRowByData(settings->races);
        static_cast<UIMultiState*>(FindControl("ChkRandomGates", 2))->SetCurrentState(settings->randomGates);
        static_cast<UIListBox*>(FindControl("LstNumGates", 3))->SelectRowByData(settings->gateCount);
        _itoa(settings->gateSeed, seed, 10);
        static_cast<UIEditBox*>(FindControl("EditSeed", 0xb))->SetEditText(seed);
        UIListBox* laps = static_cast<UIListBox*>(FindControl("LapsListBox", 3));
        if (settings->eventType != kEventStunt && settings->eventType != kEventTag)
            laps->SelectRowByData(settings->lapCount);
        else
            laps->SelectRowByData((int)settings->timeLimitMinutes);
        static_cast<UIMultiState*>(FindControl("ChkTreeCollision", 2))->SetCurrentState(settings->treeCollision);
        UIListBox* list = static_cast<UIDropDownList*>(FindControl("EventTypeDropDown", 6))->listPart;
        list->SelectRowByData(g_TrackGame->mode.raceSettings.eventType);
        list = static_cast<UIDropDownList*>(FindControl("RaceModeDropDown", 6))->listPart;
        list->SelectRowByData(g_TrackGame->mode.raceSettings.raceMode);
    }
}

// 0x0044eb40
void SPEventDlg::ListGhosts() {
    char path[260];
    char label[128];
    WIN32_FIND_DATAA data;
    ForgetGhosts();
    UIListBox* list = static_cast<UIDropDownList*>(FindControl("DDLGhostRaces", 6))->listPart;
    list->RemoveAllRows();
    g_TrackGame->LoadResourceString(0x14c7, label, 128);
    list->AddRow(label, -1, 0);
    list->SelectRow(0);
    HANDLE find = FindFirstFileA("Record\\*.gho", &data);
    if (find != INVALID_HANDLE_VALUE) {
        sprintf(path, "%s\\%s", "Record", data.cFileName);
        AddGhost(path);
        while (FindNextFileA(find, &data)) {
            sprintf(path, "%s\\%s", "Record", data.cFileName);
            AddGhost(path);
        }
        FindClose(find);
    }
}

// 0x0044ec50
int SPEventDlg::AddGhost(const char* path) {
    char label[128];
    char text[128];
    int added = 0;
    KrustyVCRHeader header;
    FILE* file = fopen(path, "rb");
    if (file) {
        if (fread(&header, sizeof(header), 1, file)) {
            UIListBox* tracks = static_cast<UIDropDownList*>(FindControl("DDLTextBox", 6))->listPart;
            int row = tracks->GetRowData(-1);
            if (!_stricmp(header.raceSettings.trackName, g_TrackGame->ui->entries[row].fileName) &&
                header.lengthSeconds > 0.0f &&
                g_TrackGame->ui->entries[row].scene == header.raceSettings.trackNumber) {
                ghostHeaders = (KrustyVCRHeader*)ResizeDebugBlock(
                    ghostHeaders, (ghostHeaderCount + 1) * sizeof(KrustyVCRHeader));
                ghostHeaders[ghostHeaderCount] = header;
                ghostHeaderCount++;
                ghostPaths = (char**)ResizeDebugBlock(ghostPaths, (ghostPathCount + 1) * sizeof(char*));
                ghostPaths[ghostPathCount] = (char*)DebugMalloc(strlen(path) + 1, __FILE__, 1986);
                strcpy(ghostPaths[ghostPathCount], path);
                ghostPathCount++;
                UIListBox* list = static_cast<UIDropDownList*>(FindControl("DDLGhostRaces", 6))->listPart;
                g_TrackGame->LoadResourceString(0x14c8, label, 128);
                sprintf(text, "%s: %s", label, header.description);
                list->AddRow(text, ghostHeaderCount - 1, 0);
                added = 1;
            }
        }
        fclose(file);
    }
    return added;
}

// 0x0044eed0
void SPEventDlg::ForgetGhosts() {
    if (ghostHeaders)
        DebugFree(ghostHeaders, __FILE__, 2009);
    if (ghostPaths) {
        for (int i = 0; i < ghostPathCount; i++)
            DebugFree(ghostPaths[i], __FILE__, 2013);
        DebugFree(ghostPaths, __FILE__, 2015);
    }
    ghostHeaders = 0;
    ghostPaths = 0;
    ghostPathCount = 0;
    ghostHeaderCount = 0;
}

// 0x0044ef70
void SPBikeRiderDlg::HandleEvent(DialogEvent* event) {
    char plate[12];
    char typed[12];
    switch (event->kind) {
    case kDialogInit: {
        previewDragged = 0;
        static_cast<UIMultiState*>(FindControl("ChkAutoRotate", 2))->SetCurrentState(1);
        g_TrackGame->mode.showNewbieDialog = 0;
        riderChanged = 1;
        bikeChanged = 1;
        FillBikeRiderLists();
        UIListBox* list = static_cast<UIDropDownList*>(FindControl("DDLEngineSize", 6))->listPart;
        list->RemoveAllRows();
        list->AddRow("125cc 2-stroke", BikeClassOf(125), 0);
        list->AddRow("250cc 2-stroke", BikeClassOf(250), 0);
        list->AddRow("400cc 4-stroke", BikeClassOf(400), 0);
        list->AddRow("500cc 2-stroke", BikeClassOf(500), 0);
        list->AddRow("600cc 4-stroke", BikeClassOf(600), 0);
        list->SelectRowByData(BikeClassOf(UNKNOWN_GARAGE_SETTINGS->engineSize));
        UIEditBox* edit = static_cast<UIEditBox*>(FindControl("EditPlateNumber", 0xb));
        edit->SetAcceptedCharacters("0123456789");
        g_TrackGame->ui->ShowScene(this);
        Vector3* eye = &viewEye;
        previewArea.left = 0x5b;
        previewArea.right = 0x21f;
        previewArea.top = 0x6c;
        previewArea.bottom = 0x148;
        *eye = kVec3Zero;
        float fov = 50.0f;
        Vector3* target = &viewTarget;
        viewEye.z = 15.0f;
        viewEye.y = 1.0f;
        *target = g_TrackGame->ui->garageFocus;
        viewTarget.y += 3.0f;
        g_TrackGame->ui->garageCamera->SetFrame(eye, 0, 0, 0, &fov);
        g_TrackGame->ui->garageCamera->LookAt(*target);
        g_TrackGame->ui->garageCamera->SetViewport(
            previewArea.left, previewArea.top, previewArea.right - previewArea.left,
            previewArea.bottom - previewArea.top);
        viewDistance = VectorLength(VectorDifference(*eye, g_TrackGame->ui->garageFocus));
        ApplyChosenRider();
        ApplyChosenBike();
        PaintPlateNumber(g_TrackGame->mode.plateNumber);
        srand(ReadClock());
        if (dialogBackground)
            previewRegion = dialogBackground->AllocRegion(1);
        break;
    }
    case kDialogListSelect:
        if (!_stricmp("DDLBikes", event->controlName))
            ApplyChosenBike();
        else if (!_stricmp("DDLRiders", event->controlName))
            ApplyChosenRider();
        else if (!_stricmp("DDLEngineSize", event->controlName))
            ApplyChosenBike();
        break;
    case kDialogCommand:
        if (!_stricmp("BikeLeft", event->controlName)) {
            UIListBox* list = static_cast<UIDropDownList*>(FindControl("DDLBikes", 6))->listPart;
            int rows = list->rowCount;
            list->SelectRow((list->GetSelectedRow() + rows - 1) % rows);
            list->ReportClick(0);
        } else if (!_stricmp("BikeRight", event->controlName)) {
            UIListBox* list = static_cast<UIDropDownList*>(FindControl("DDLBikes", 6))->listPart;
            int rows = list->rowCount;
            list->SelectRow((list->GetSelectedRow() + 1) % rows);
            list->ReportClick(0);
        } else if (!_stricmp("RiderLeft", event->controlName)) {
            UIListBox* list = static_cast<UIDropDownList*>(FindControl("DDLRiders", 6))->listPart;
            int rows = list->rowCount;
            list->SelectRow((list->GetSelectedRow() + rows - 1) % rows);
            list->ReportClick(0);
        } else if (!_stricmp("RiderRight", event->controlName)) {
            UIListBox* list = static_cast<UIDropDownList*>(FindControl("DDLRiders", 6))->listPart;
            int rows = list->rowCount;
            list->SelectRow((list->GetSelectedRow() + 1) % rows);
            list->ReportClick(0);
        } else if (!_stricmp("ChkAutoRotate", event->controlName)) {
            previewDragged = !static_cast<UIMultiState*>(FindControl("ChkAutoRotate", 2))->GetSelectedState();
        } else if (!_stricmp("ButWrench", event->controlName)) {
            OptionsDlg* dialog = new(__FILE__, 2135) OptionsDlg;
            guiManager->ShowDialog(dialog, 0, 2, 0, parentDialog, 2, 0, 1);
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
            g_TrackGame->mode.plateNumber = number;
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
                g_TrackGame->mode.plateNumber = number;
            }
        }
        break;
    case kDialogClose:
        g_TrackGame->ui->HideScene();
        if (dialogBackground)
            dialogBackground->ReleaseRegion(previewRegion);
        ((RenderTarget*)renderContext)->SetCamera(0);
        break;
    }
}

// 0x0044f750
void SPBikeRiderDlg::FillBikeRiderLists() {
    int bike = 0;
    int rider = 0;
    char text[0x80];
    SPBikeRiderDlg* self = this;
    UIListBox* list = static_cast<UIDropDownList*>(FindControl("DDLBikes", 6))->listPart;
    list->RemoveAllRows();
    for (int i = 0; i < g_TrackGame->ui->bikeCount; i++) {
        if (!g_TrackGame->ui->bikes[i].engineSizeSelectable) {
            int kind = g_TrackGame->ui->manufacturers[g_TrackGame->ui->bikes[i].manufacturer].availability;
            if (kind != 2 && kind != 3 && (kind != 10 || !(g_TrackGame->mode.bikeUnlockFlags & 1)))
                continue;
        }
        KrustyUIBikeRecord* entry = &g_TrackGame->ui->bikes[i];
        KrustyUIModelRecord* model = &g_TrackGame->ui->manufacturers[entry->manufacturer];
        sprintf(text, "%s %s", model->displayName, entry->displayName);
        list->AddRow(text, i, 0);
        if (g_TrackGame->mode.racerChoice.bikeIndex == i)
            bike = i;
    }
    if (bike)
        list->SelectRowByData(bike);
    else
        list->SelectRow(0);
    list->Sort(1);
    list = static_cast<UIDropDownList*>(self->FindControl("DDLRiders", 6))->listPart;
    list->RemoveAllRows();
    for (int j = 0; j < g_TrackGame->ui->riderCount; j++) {
        KrustyUIModelRecord* model = &g_TrackGame->ui->riders[j];
        if (model->availability == 2 || model->availability == 3 || model->uiModel) {
            list->AddRow(model->displayName, j, 0);
            if (!strcmp(g_TrackGame->ui->riders[j].modelFile,
                        g_TrackGame->mode.racerChoice.riderName))
                rider = j;
        }
    }
    list->SelectRowByData(rider);
}

// 0x0044f950
void SPBikeRiderDlg::PaintPlateNumber(int number) {
    BikeNumberPainter painter(g_TrackGame->textureContext);
    for (int i = 0; i < g_TrackGame->ui->manufacturerCount; i++)
        painter.PaintNumber(
            reinterpret_cast<D3DIMSoultreeObject*>(g_TrackGame->ui->manufacturers[i].uiModel->modelNode), number);
}

// 0x0044fa00: a click inside the bike preview (inset by 50 and 30 pixels)
// starts dragging it and turns automatic rotation off.
int SPBikeRiderDlg::OnControlPress(ControlEvent* event, InputButtonState* entry) {
    if (event->kind == 1 && event->control == 0) {
        CameraRect area = previewArea;
        area.left += 50;
        area.top += 30;
        area.right -= 50;
        area.bottom -= 30;
        if (PtInRect((RECT*)&area, guiUser->pointerDevice->pointerPosition)) {
            previewDragged = 1;
            previewDragging = 1;
            static_cast<UIMultiState*>(FindControl("ChkAutoRotate", 2))->SetCurrentState(0);
        }
    }
    return UIDialog::OnControlPress(event, entry);
}

// 0x0044fab0
int SPBikeRiderDlg::OnControlRelease(ControlEvent* event, InputButtonState* entry) {
    if (event->kind == 1 && event->control == 0)
        previewDragging = 0;
    return UIDialog::OnControlRelease(event, entry);
}

// 0x004d72a0 (folded with PCCentralBikeRiderDlg::MarkPendingRelease)
void SPBikeRiderDlg::MarkPendingRelease()
{
    g_TrackGame->ui->HideScene();
    UIDialog::MarkPendingRelease();
}

// 0x0044fae0. The (float) casts on the rotation angles emit nothing; without them
// each LookAt copy's `mov edi, esp` is scheduled early (1181/1235). Inferred from
// the bytes, as ProCircuitProcs 0x004d72c0; docs/DIALOGPROCS.md.
// Turns the bike view (dragged with the pointer, else slowly by
// itself), animates the previews and now and then plays a rider idle motion.
int SPBikeRiderDlg::Tick(float frameTime) {
    if (dialogBackground)
        dialogBackground->MarkAllDirty();
    Vector3 offset;
    Vector3 turned;
    GUIInputDevice* pointer = guiUser->pointerDevice;
    if (pointer && previewDragged && previewDragging) {
        float dx = (float)(pointer->pointerPosition.x - guiUser->pointerX);
        viewEye.y += (pointer->pointerPosition.y - guiUser->pointerY) * 0.1f;
        viewEye.y = __max(1.0f, __min(viewEye.y, 10.0f));
        offset = VectorDifference(viewEye, g_TrackGame->ui->garageFocus);
        // pi/200 radians per pointer pixel.
        D3DRMVectorRotate(&turned, &offset, (Vector3*)&kVec3YAxis, (float)(dx * 0.015707964f));
        float distance = viewDistance;
        turned *= distance;
        viewEye = VectorSum(turned, g_TrackGame->ui->garageFocus);
        g_TrackGame->ui->garageCamera->SetFrame(&viewEye, 0, 0, 0, 0);
        g_TrackGame->ui->garageCamera->LookAt(viewTarget);
        previewDragged = 1;
        static_cast<UIMultiState*>(FindControl("ChkAutoRotate", 2))->SetCurrentState(0);
    } else if (!previewDragged) {
        // Auto rotation: pi/8 radians per second.
        offset = VectorDifference(viewEye, g_TrackGame->ui->garageFocus);
        D3DRMVectorRotate(&turned, &offset, (Vector3*)&kVec3YAxis, (float)(frameTime * 0.39269909f));
        turned *= viewDistance;
        viewEye = VectorSum(turned, g_TrackGame->ui->garageFocus);
        g_TrackGame->ui->garageCamera->SetFrame(&viewEye, 0, 0, 0, 0);
        g_TrackGame->ui->garageCamera->LookAt(viewTarget);
    }
    g_TrackGame->ui->riderPreview->AdvanceMotionInterpolated(frameTime, 0, 0);
    g_TrackGame->ui->garageCharacter->AdvanceMotionInterpolated(frameTime, 0, 0);
    if (idleMotionPlaying && rand() % 200 == 1) {
        UIListBox* bikes = static_cast<UIDropDownList*>(FindControl("DDLBikes", 6))->listPart;
        bikes->GetRowData(-1);
        switch (rand() % 3) {
        case 0:
            g_TrackGame->ui->riderPreview->SetMotionByName("LookLeftR");
            break;
        case 1:
            g_TrackGame->ui->riderPreview->SetMotionByName("LookRightR");
            break;
        case 2:
            g_TrackGame->ui->riderPreview->SetMotionByName("StretchR");
            break;
        }
        idleMotionPlaying = 0;
    }
    if (!idleMotionPlaying && g_TrackGame->ui->riderPreview->motionStopped) {
        UIListBox* bikes = static_cast<UIDropDownList*>(FindControl("DDLBikes", 6))->listPart;
        bikes->GetRowData(-1);
        g_TrackGame->ui->riderPreview->SetMotionByName("WaitR");
        idleMotionPlaying = 1;
    }
    if (dialogBackground)
        dialogBackground->SetRegionRect(previewRegion, &previewArea);
    return UIDialog::Tick(frameTime);
}

// 0x0044ffc0
int SPBikeRiderDlg::RenderPre3D() {
    int result = UIDialog::RenderPre3D();
    if (dialogBackground)
        dialogBackground->ReleaseDc();
    if (bikeChanged) {
        UIListBox* list = static_cast<UIDropDownList*>(FindControl("DDLBikes", 6))->listPart;
        KrustyUI* ui = g_TrackGame->ui;
        KrustyUIBikeRecord* bike = &ui->bikes[list->GetRowData(-1)];
        reinterpret_cast<D3DIMSoultreeObject*>(ui->manufacturers[bike->manufacturer].uiModel->modelNode)
            ->ReplaceMaterialTexture(0, bike->texture, reinterpret_cast<TextureContext*>(&g_TrackGame->textureContext));
        bikeChanged = 0;
    }
    if (riderChanged) {
        UIListBox* list = static_cast<UIDropDownList*>(FindControl("DDLRiders", 6))->listPart;
        KrustyUI* ui = g_TrackGame->ui;
        KrustyUIModelRecord* rider = &ui->riders[list->GetRowData(-1)];
        reinterpret_cast<D3DIMSoultreeObject*>(ui->riderPreview->modelNode)
            ->ReplaceMaterialTexture(0, rider->modelFile, reinterpret_cast<TextureContext*>(&g_TrackGame->textureContext));
        riderChanged = 0;
    }
    return result;
}

// 0x004500d0
void SPBikeRiderDlg::ApplyChosenRider() {
    riderChanged = 1;
}

// 0x004500e0: shows the chosen bike and loads its class's garage defaults.
void SPBikeRiderDlg::ApplyChosenBike() {
    char text[12];
    UIListBox* bikes = static_cast<UIDropDownList*>(FindControl("DDLBikes", 6))->listPart;
    KrustyUI* ui = g_TrackGame->ui;
    KrustyUIBikeRecord* bike = &ui->bikes[bikes->GetRowData(-1)];
    KrustyUIModelRecord* model = &ui->manufacturers[bike->manufacturer];
    int i;
    // Retail re-reads TrackGame's KrustyUI after each model is hidden.
    for (i = 0; i < ui->manufacturerCount; i++) {
        ui->manufacturers[i].uiModel->Disable();
        ui = g_TrackGame->ui;
    }
    model->uiModel->Enable();
    bikeChanged = 1;
    if (bike->engineSizeSelectable) {
        UIControl* engine = FindControl("DDLEngineSize", 0);
        if (!engine->shown) {
            engine->Show(1, 1);
            FindControl("TxtEngineSize", 0)->Show(1, 1);
            if (dialogBackground)
                dialogBackground->MarkAllDirty();
        }
    } else {
        UIControl* engine = FindControl("DDLEngineSize", 0);
        if (engine->shown) {
            engine->Show(0, 1);
            FindControl("TxtEngineSize", 0)->Show(0, 1);
            if (dialogBackground)
                dialogBackground->MarkAllDirty();
        }
    }
    g_TrackGame->mode.racerChoice.bikeIndex = bikes->GetRowData(-1);
    if (bike->engineSizeSelectable) {
        UIListBox* sizes = static_cast<UIDropDownList*>(FindControl("DDLEngineSize", 6))->listPart;
        int size = sizes->GetRowData(-1);
        int previous = BikeClassOf(UNKNOWN_GARAGE_SETTINGS->engineSize);
        UNKNOWN_GARAGE_SETTINGS->engineSize = g_BikeClassEngineSizes[size];
        UNKNOWN_GARAGE_SETTINGS->fourStroke = size == 2 || size == 4 ? 1 : 0;
        int current = BikeClassOf(UNKNOWN_GARAGE_SETTINGS->engineSize);
        if (current != previous)
            UNKNOWN_APPLY_BIKE_CLASS(current, i);
    } else {
        int row = bikes->GetRowData(-1);
        int previous = BikeClassOf(UNKNOWN_GARAGE_SETTINGS->engineSize);
        UNKNOWN_GARAGE_SETTINGS->engineSize =
            g_TrackGame->ui->bikes[row].engineSize;
        UNKNOWN_GARAGE_SETTINGS->fourStroke =
            g_TrackGame->ui->bikes[row].fourStroke;
        int current = BikeClassOf(UNKNOWN_GARAGE_SETTINGS->engineSize);
        if (current != previous)
            UNKNOWN_APPLY_BIKE_CLASS(current, i);
    }
    UIEditBox* plate = static_cast<UIEditBox*>(FindControl("EditPlateNumber", 0xb));
    _itoa(g_TrackGame->mode.plateNumber, text, 10);
    plate->SetEditText(text);
}

// 0x004505d0
void SPBikeRiderDlg::SyncValues(int apply) {
    if (!apply)
        return;
    strcpy(g_TrackGame->mode.racerChoice.bikeModel, "");
    UIListBox* list = static_cast<UIDropDownList*>(FindControl("DDLBikes", 6))->listPart;
    int bike = list->GetRowData(-1);
    {
        KrustyUIBikeRecord* bikes = g_TrackGame->ui->bikes;
        char* name = g_TrackGame->ui->manufacturers[bikes[bike].manufacturer].modelFile;
        int length = strlen(name);
        int count = length > 0x3f ? 0x3f : length;
        strncpy(g_TrackGame->mode.racerChoice.bikeModel, name, count);
        g_TrackGame->mode.racerChoice.bikeModel[count] = 0;
    }
    {
        char* name = g_TrackGame->ui->bikes[bike].texture;
        int length = strlen(name);
        int count = length > 0x3f ? 0x3f : length;
        strncpy(g_TrackGame->mode.racerChoice.bikeName, name, count);
        g_TrackGame->mode.racerChoice.bikeName[count] = 0;
    }
    {
        int length = strlen("");
        int count = length > 0x3f ? 0x3f : length;
        strncpy(g_TrackGame->mode.racerChoice.riderName, "", count);
        g_TrackGame->mode.racerChoice.riderName[count] = 0;
    }
    list = static_cast<UIDropDownList*>(FindControl("DDLRiders", 6))->listPart;
    int rider = list->GetRowData(-1);
    {
        char* name = g_TrackGame->ui->riders[rider].modelFile;
        int length = strlen(name);
        int count = length > 0x3f ? 0x3f : length;
        strncpy(g_TrackGame->mode.racerChoice.riderName, name, count);
        g_TrackGame->mode.racerChoice.riderName[count] = 0;
    }
    g_TrackGame->mode.SaveProfile();
}

// 0x004507a0. Not exact (589 of 1668 bytes, 1652 compiled: inside the per-racer loops
// retail reloads TrackGame/EventManager where VC6 keeps them live; docs/DIALOGPROCS.md forms tried).
// Fills the result lists (by event type) when the page opens;
// "ButViewReplay" plays the last race's tape.
void SPRaceInfoDlg::HandleEvent(DialogEvent* event) {
    char position[128];
    char score[128];
    char points[128];
    char title[128];
    char best[128];
    char suffix[128];
    char label[128];
    char time[128];
    switch (event->kind) {
    case kDialogInit: {
        if (g_TrackGame->ui->replayAvailable)
            FindControl("ButViewReplay", 1)->Show(1, 1);
        else
            FindControl("ButViewReplay", 1)->Show(0, 1);
        if (g_TrackGame->mode.raceSettings.raceMode == kRaceModeTournament) {
            UIControl* text = FindControl("TitleText", 0xc);
            g_TrackGame->LoadResourceString(0x93b, position, 0x80);
            sprintf(title, "%s (%d/%d)", position, g_TrackGame->eventManager->racesRun,
                    g_TrackGame->mode.raceSettings.races + 1);
            text->SetText(title);
            if (g_TrackGame->eventManager->racesRun > g_TrackGame->mode.raceSettings.races) {
                text->SetTextFromResource(g_TrackGame->resourceInstance, 0x93a);
                g_TrackGame->mode.championshipInProgress = 0;
                g_TrackGame->ui->currentMenu = 0x10e;
            }
        }
        UIControl* first = FindControl("LstStats1", 0);
        RequestHover(first, 0, 0);
        ClearStatsLists(event);
        int i;
        UIListBox* list;
        switch (g_TrackGame->mode.raceSettings.eventType) {
        case kEventBaja:
        case kEventNationals:
        case kEventSupercross:
        case kEventEnduro: {
            if (g_TrackGame->mode.raceSettings.raceMode == kRaceModeTournament)
                SetStatsButtonResources(event, 0x934, 0x935, 0, 0x938);
            else
                SetStatsButtonResources(event, 0x934, 0x935, 0, 0);
            g_TrackGame->LoadResourceString(0x936, label, 0x80);
            g_TrackGame->LoadResourceString(0x13b8, suffix, 0x80);
            sprintf(title, "%s (%s)", label, suffix);
            UIControl* button = FindControl("ButStats3", 0);
            button->SetText(title);
            for (i = 0; i < g_TrackGame->eventManager->resultCount; i++) {
                sprintf(position, "%d", g_TrackGame->eventManager->results[i].position);
                FormatLapTime(time, g_TrackGame->eventManager->results[i].fastestLap);
                if (g_TrackGame->eventManager->results[i].finished)
                    FormatLapTime(best, g_TrackGame->eventManager->results[i].totalRunningTime);
                else
                    g_TrackGame->LoadResourceString(0xff0, best, 0x80);
                sprintf(score, "%s (%s)", time, best);
                if (g_TrackGame->mode.raceSettings.raceMode == kRaceModeTournament) {
                    sprintf(points, "%d", g_TrackGame->eventManager->results[i].points);
                    AddStatsRows(event, g_TrackGame->eventManager->results[i].name, position,
                                 score, points);
                } else {
                    AddStatsRows(event, g_TrackGame->eventManager->results[i].name, position,
                                 score, 0);
                }
            }
            UIListBox* stats = static_cast<UIListBox*>(FindControl("LstStats4", 0));
            static_cast<UIButton*>(FindControl("ButStats4", 1))->SetSortList(stats);
            stats->SetSortCompare(CompareRowNumbersDescending);
            list = static_cast<UIListBox*>(FindControl("LstStats2", 0));
            static_cast<UIButton*>(FindControl("ButStats2", 1))->SetSortList(list);
            list->SetSortCompare(CompareRowNumbersAscending);
            list->Sort(1);
            break;
        }
        case kEventStunt: {
            if (g_TrackGame->mode.raceSettings.raceMode == kRaceModeTournament)
                SetStatsButtonResources(event, 0x934, 0, 0x937, 0x938);
            else
                SetStatsButtonResources(event, 0x934, 0, 0x937, 0);
            for (i = 0; i < g_TrackGame->eventManager->resultCount; i++) {
                sprintf(position, "%d", (int)g_TrackGame->eventManager->results[i].score);
                if (g_TrackGame->mode.raceSettings.raceMode == kRaceModeTournament) {
                    sprintf(score, "%d", g_TrackGame->eventManager->results[i].points);
                    AddStatsRows(event, g_TrackGame->eventManager->results[i].name, 0, position, score);
                } else {
                    AddStatsRows(event, g_TrackGame->eventManager->results[i].name, 0, position, 0);
                }
            }
            UIListBox* stats = static_cast<UIListBox*>(FindControl("LstStats4", 0));
            static_cast<UIButton*>(FindControl("ButStats4", 1))->SetSortList(stats);
            stats->SetSortCompare(CompareRowNumbersDescending);
            list = static_cast<UIListBox*>(FindControl("LstStats3", 0));
            list->SetSortCompare(CompareRowNumbersDescending);
            list->Sort(1);
            break;
        }
        }
        break;
    }
    case kDialogCommand:
        if (!_stricmp("ButViewReplay", event->controlName)) {
            KrustyVCRHeader header;
            FILE* file = fopen("VCRtape.dat", "rb");
            if (file) {
                fread(&header, sizeof(header), 1, file);
                fclose(file);
                g_TrackGame->mode.raceSettings = header.raceSettings;
                g_TrackGame->mode.SelectSeries(g_TrackGame->mode.raceSettings.eventType);
                g_TrackGame->playingReplay = 1;
                g_TrackGame->useReplayTape = 1;
                UNKNOWN_GARAGE_SETTINGS->engineSize = header.racers[0].engineSize;
                UNKNOWN_GARAGE_SETTINGS->fourStroke = header.racers[0].fourStroke;
                COPY_TEXT(g_TrackGame->mode.replayFile, "VCRtape.dat", 0x104);
                LeaveMenusForRace();
                parentDialog->MarkPendingRelease();
            } else {
                event->control->Show(0, 1);
            }
        }
        break;
    }
}

// 0x00450e30
LoadSupercrossDlg::LoadSupercrossDlg(int flags) : LoadingDlg(flags) {
    strcpy(resourceName, "LoadSX.dtm");
}

// 0x00450e80
LoadEnduroDlg::LoadEnduroDlg(int flags) : LoadingDlg(flags) {
    strcpy(resourceName, "LoadEnd.dtm");
}

// 0x00450ed0
LoadQuarryDlg::LoadQuarryDlg(int flags) : LoadingDlg(flags) {
    strcpy(resourceName, "LoadQuar.dtm");
}

// 0x00450f20
LoadNationalsDlg::LoadNationalsDlg(int flags) : LoadingDlg(flags) {
    strcpy(resourceName, "LoadNat.dtm");
}

// 0x00450f70
LoadTagDlg::LoadTagDlg(int flags) : LoadingDlg(flags) {
    strcpy(resourceName, "LoadTag.dtm");
}

// 0x00450fd0
LoadBajaDlg::LoadBajaDlg(int flags) : LoadingDlg(flags) {
    strcpy(resourceName, "LoadBaja.dtm");
}

// 0x00451020
void LoadingDlg::HandleEvent(DialogEvent* event) {
    switch (event->kind) {
    case kDialogTimer:
        if (g_TrackGame->network) {
            if (g_LoadingTimerTicks >= 10) {
                g_TrackGame->mode.field_0x6a4 = 0;
                event->dialog->EndDialog(0);
                event->handled = 1;
                g_TrackGame->eventManager->EnableRaceObjects();
            }
            g_LoadingTimerTicks++;
        } else {
            if (g_LoadingTimerTicks >= 10) {
                event->dialog->EndDialog(0);
                event->handled = 1;
                g_TrackGame->StopCDAudio();
                g_TrackGame->ResetClock();
                g_TrackGame->eventManager->FindRaceView()->ResetStartCountdown();
                if (g_TrackGame->quarryEvent)
                    reinterpret_cast<BaseQuarryEvent*>(g_TrackGame->quarryEvent)->ResetClock();
                if (g_TrackGame->tagEvent)
                    reinterpret_cast<BaseQuarryEvent*>(g_TrackGame->tagEvent)->ResetClock();
                g_TrackGame->eventManager->EnableRaceObjects();
            }
            g_LoadingTimerTicks++;
        }
        break;
    case kDialogClose:
        RemoveTimers(0);
        guiManager->ShowCursors(0);
        g_TrackGame->ui->progressDialog = 0;
        break;
    case kDialogInit: {
        UIControl* area = FindControl("StaBarRect", 5);
        UIProgressBar* bar = new(__FILE__, 2878) UIProgressBar(0, (CameraRect*)area->bounds, this);
        AddControl(bar, 0, 0);
        bar->SetName("ProgressBar");
        UIAnim* image = (UIAnim*)FindSectionObject("BlueBar");
        bar->SetBarTexture(reinterpret_cast<int>(image->GetCurrentTexture()), 0);
        bar->stepCount = 20;
        bar->showPercentage = 0;
        area->Show(0, 1);
        g_TrackGame->ui->progressDialog = this;
        g_TrackGame->ui->HideCursors();
        g_LoadingEventLoaded = 0;
        g_TrackGame->mode.SaveProfile();
        if (g_TrackGame->network)
            g_TrackGame->network->StartKeepAlive(
                g_TrackGame->eventManager->keepAliveTimeout,
                g_TrackGame->eventManager->keepAliveInterval);
        g_LoadingTimerTicks = 0;
        g_UnknownGlobal59ae88 = 0;
        framesShown = 0;
        break;
    }
    }
}

// 0x00451270
int LoadingDlg::Tick(float frameTime) {
    if (framesShown == 2 && !g_LoadingEventLoaded) {
        if (!g_TrackGame->eventManager->LoadEvent()) {
            EndDialog(0);
            if (g_TrackGame->network) {
                LoadFailedMessage message;
                message.playerId = g_TrackGame->network->localPlayer;
                g_TrackGame->network->Send(kNetPlayerTimedOut, &message, sizeof(message),
                                                                        message.playerId, 0);
                EndNetworkGame();
            }
            g_TrackGame->ui->ShowCursors();
            g_TrackGame->ui->OpenMenu(kMenuMain);
            return 1;
        }
        if (g_TrackGame->network) {
            for (int i = 0; i < g_TrackGame->mode.racerCount; i++)
                g_TrackGame->mode.racers[i].ClearLeft();
        }
        g_LoadingEventLoaded = 1;
        AddTimer(0, 100, 0);
    }
    framesShown++;
    return UIDialog::Tick(frameTime);
}

// 0x00451380
void FormatDecimal(int value, char* text) {
    _itoa(value, text, 10);
}

// 0x004513a0. Not exact (595 of 2004 bytes: inside the per-racer loops retail reloads
// TrackGame/EventManager where VC6 keeps them live; docs/DIALOGPROCS.md forms tried).
// Fills the result lists (by event type) when the page opens.
void MPRaceInfoDlg::HandleEvent(DialogEvent* event) {
    char position[128];
    char score[128];
    char points[128];
    char title[128];
    char best[128];
    char suffix[128];
    char label[128];
    char time[128];
    if (event->kind != kDialogInit)
        return;
    if (g_TrackGame->mode.raceSettings.raceMode == kRaceModeTournament) {
        UIControl* text = FindControl("TitleText", 0xc);
        g_TrackGame->LoadResourceString(0x93b, position, 0x80);
        sprintf(title, "%s (%d/%d)", position, g_TrackGame->eventManager->racesRun,
                g_TrackGame->mode.raceSettings.races + 1);
        text->SetText(title);
        if (g_TrackGame->eventManager->racesRun > g_TrackGame->mode.raceSettings.races) {
            text->SetTextFromResource(g_TrackGame->resourceInstance, 0x93a);
            g_TrackGame->mode.championshipInProgress = 0;
            g_TrackGame->ui->currentMenu = 0x10e;
        }
    }
    UIControl* first = FindControl("LstStats1", 0);
    RequestHover(first, 0, 0);
    ClearStatsLists(event);
    int i;
    UIListBox* list;
    switch (g_TrackGame->mode.raceSettings.eventType) {
    case kEventBaja:
    case kEventNationals:
    case kEventSupercross:
    case kEventEnduro: {
        if (g_TrackGame->mode.raceSettings.raceMode == kRaceModeTournament)
            SetStatsButtonResources(event, 0x934, 0x935, 0, 0x938);
        else
            SetStatsButtonResources(event, 0x934, 0x935, 0, 0);
        g_TrackGame->LoadResourceString(0x936, label, 0x80);
        g_TrackGame->LoadResourceString(0x13b8, suffix, 0x80);
        sprintf(title, "%s (%s)", label, suffix);
        UIControl* button = FindControl("ButStats3", 0);
        button->SetText(title);
        for (i = 0; i < g_TrackGame->eventManager->resultCount; i++) {
            if (!g_TrackGame->eventManager->results[i].outOfRace) {
                sprintf(position, "%d", g_TrackGame->eventManager->results[i].position);
                FormatLapTime(time, g_TrackGame->eventManager->results[i].fastestLap);
                if (g_TrackGame->eventManager->results[i].finished)
                    FormatLapTime(best, g_TrackGame->eventManager->results[i].totalRunningTime);
                else
                    g_TrackGame->LoadResourceString(0xff0, best, 0x80);
                sprintf(score, "%s (%s)", time, best);
                if (g_TrackGame->mode.raceSettings.raceMode == kRaceModeTournament) {
                    sprintf(points, "%d", g_TrackGame->eventManager->results[i].points);
                    AddStatsRows(event, g_TrackGame->eventManager->results[i].name, position, score,
                                 points);
                } else {
                    AddStatsRows(event, g_TrackGame->eventManager->results[i].name, position, score, 0);
                }
            }
        }
        UIListBox* stats = static_cast<UIListBox*>(FindControl("LstStats4", 0));
        static_cast<UIButton*>(FindControl("ButStats4", 1))->SetSortList(stats);
        stats->SetSortCompare(CompareRowNumbersDescending);
        list = static_cast<UIListBox*>(FindControl("LstStats2", 0));
        list->SetSortCompare(CompareRowNumbersAscending);
        list->Sort(1);
        break;
    }
    case kEventStunt: {
        if (g_TrackGame->mode.raceSettings.raceMode == kRaceModeTournament)
            SetStatsButtonResources(event, 0x934, 0, 0x937, 0x938);
        else
            SetStatsButtonResources(event, 0x934, 0, 0x937, 0);
        for (i = 0; i < g_TrackGame->eventManager->resultCount; i++) {
            if (!g_TrackGame->eventManager->results[i].outOfRace) {
                sprintf(position, "%d", (int)g_TrackGame->eventManager->results[i].score);
                if (g_TrackGame->mode.raceSettings.raceMode == kRaceModeTournament) {
                    sprintf(score, "%d", g_TrackGame->eventManager->results[i].points);
                    AddStatsRows(event, g_TrackGame->eventManager->results[i].name, 0, position, score);
                } else {
                    AddStatsRows(event, g_TrackGame->eventManager->results[i].name, 0, position, 0);
                }
            }
        }
        UIListBox* stats = static_cast<UIListBox*>(FindControl("LstStats4", 0));
        static_cast<UIButton*>(FindControl("ButStats4", 1))->SetSortList(stats);
        stats->SetSortCompare(CompareRowNumbersDescending);
        list = static_cast<UIListBox*>(FindControl("LstStats3", 0));
        list->SetSortCompare(CompareRowNumbersDescending);
        list->Sort(1);
        break;
    }
    case kEventTag:
        if (g_TrackGame->mode.raceSettings.stuntMode) {
            if (g_TrackGame->mode.raceSettings.raceMode == kRaceModeTournament)
            SetStatsButtonResources(event, 0x934, 0, 0x937, 0x938);
        else
            SetStatsButtonResources(event, 0x934, 0, 0x937, 0);
            for (i = 0; i < g_TrackGame->eventManager->resultCount; i++) {
                if (!g_TrackGame->eventManager->results[i].outOfRace) {
                    sprintf(position, "%d", (int)g_TrackGame->eventManager->results[i].score);
                    if (g_TrackGame->mode.raceSettings.raceMode == kRaceModeTournament) {
                        sprintf(score, "%d", g_TrackGame->eventManager->results[i].points);
                        AddStatsRows(event, g_TrackGame->eventManager->results[i].name, 0, position, score);
                    } else {
                        AddStatsRows(event, g_TrackGame->eventManager->results[i].name, 0, position, 0);
                    }
                }
            }
            UIListBox* stats = static_cast<UIListBox*>(FindControl("LstStats4", 0));
            static_cast<UIButton*>(FindControl("ButStats4", 1))->SetSortList(stats);
            stats->SetSortCompare(CompareRowNumbersDescending);
            list = static_cast<UIListBox*>(FindControl("LstStats3", 0));
            list->SetSortCompare(CompareRowNumbersDescending);
            list->Sort(1);
        } else {
            if (g_TrackGame->mode.raceSettings.raceMode == kRaceModeTournament) {
                SetStatsButtonResources(event, 0x934, 0x939, 0x938, 0);
            } else {
                g_TrackGame->LoadResourceString(0x934, position, 0x80);
                g_TrackGame->LoadResourceString(0x935, score, 0x80);
                g_TrackGame->LoadResourceString(0x939, points, 0x80);
                g_TrackGame->LoadResourceString(0x142b, title, 0x80);
                SetStatsButtonTexts(event, position, score, points, title);
            }
            for (i = 0; i < g_TrackGame->eventManager->resultCount; i++) {
                if (!g_TrackGame->eventManager->results[i].outOfRace) {
                    sprintf(position, "%d", g_TrackGame->eventManager->results[i].position);
                    FormatLapTime(score, g_TrackGame->eventManager->results[i].totalTagRun);
                    FormatLapTime(points, g_TrackGame->eventManager->results[i].bestTagRun);
                    if (g_TrackGame->mode.raceSettings.raceMode == kRaceModeTournament) {
                        sprintf(points, "%d", g_TrackGame->eventManager->results[i].points);
                        AddStatsRows(event, g_TrackGame->eventManager->results[i].name, position, score,
                                     points);
                    } else {
                        AddStatsRows(event, g_TrackGame->eventManager->results[i].name, position, score,
                                     points);
                    }
                }
            }
            list = static_cast<UIListBox*>(FindControl("LstStats2", 0));
            list->SetSortCompare(CompareRowNumbersAscending);
            list->Sort(1);
        }
        break;
    }
}

// 0x00451b80
void CreateProfile(DialogEvent* event) {
    char name[128];
    char preset[260];
    char control[260];
    UIEditBox* edit = static_cast<UIEditBox*>(event->dialog->FindControl("EditBox", 0));
    edit->GetEditText(name, 16);
    if (!strcmp(name, ""))
        return;
    if (g_TrackGame->profileDirectory->Contains(name)) {
        ProfileExistsDlg* dialog = new(__FILE__, 3416) ProfileExistsDlg;
        g_TrackGame->ui->gui->ShowDialog(dialog, 0, 4, 0, event->dialog,
                                                                     (int)name, 0, 1);
        return;
    }
    sprintf(preset, "%s\\%s", "ui\\profile", name);
    if (!CreateDirectoryA(preset, 0))
        return;
    g_TrackGame->mode.ResetDefaults();
    COPY_TEXT(g_TrackGame->mode.profileName, name, 16);
    g_TrackGame->mode.showNewbieDialog = 1;
    for (int i = 0; i < g_TrackGame->ui->bikeCount; i++) {
        if (g_TrackGame->ui->bikes[i].engineSize == 250) {
            g_TrackGame->mode.racerChoice.bikeIndex = i;
            g_TrackGame->mode.racerChoice.modelIndex =
                g_TrackGame->ui->bikes[i].manufacturer;
            strcpy(g_TrackGame->mode.racerChoice.bikeModel,
                   g_TrackGame->ui->manufacturers
                       [g_TrackGame->ui->bikes[i].manufacturer].modelFile);
            strcpy(g_TrackGame->mode.racerChoice.bikeName,
                   g_TrackGame->ui->bikes[i].texture);
            break;
        }
    }
    strcpy(g_TrackGame->mode.racerChoice.riderName,
           g_TrackGame->ui->riders[0].modelFile);
    memcpy(g_TrackGame->mode.multiplayerRacerChoice, &g_TrackGame->mode.racerChoice,
           sizeof(g_TrackGame->mode.multiplayerRacerChoice));
    memcpy(&g_TrackGame->mode.racerChoiceBackup, g_TrackGame->mode.multiplayerRacerChoice,
           sizeof(g_TrackGame->mode.racerChoiceBackup));
    for (int type = 0; type < 6; type++) {
        g_TrackGame->mode.trackNames[type][0] = 0;
        g_TrackGame->mode.trackIndices[type] = 0;
    }
    strcpy(g_TrackGame->mode.playerName, "");
    strcpy(g_TrackGame->mode.raceSettings.trackName, "");
    g_TrackGame->mode.raceSettings.eventType = kEventStunt;
    g_TrackGame->mode.raceSettings.trackNumber = 0;
    g_TrackGame->mode.raceSettings.series = 0;
    sprintf(preset, "%s\\%s", "ui", "preset.ctl");
    sprintf(control, "%s\\%s\\%s", "ui\\profile", name, "control.ctl");
    CopyFileA(preset, control, FALSE);
    g_TrackGame->mode.LoadControllerChoice();
    g_TrackGame->profileDirectory->Scan();
    g_TrackGame->mode.SaveProfile();
    g_TrackGame->controlSetup->ApplyDevice(control, -1);
    g_TrackGame->MuteSound();
    event->dialog->EndDialog(0x1e);
    event->handled = 1;
}

// 0x00451ff0
void UserNameDlg::HandleEvent(DialogEvent* event) {
    char playerName[16];
    char text[128];
    switch (event->kind) {
    case kDialogInit: {
        g_TrackGame->ui->userNameDialogOpen = 1;
        UIControl* control = FindControl("TitleText", 0);
        control->SetTextFromResource(g_TrackGame->resourceInstance, 0x926);
        control = FindControl("OKButton", 0);
        control->SetTextFromResource(g_TrackGame->resourceInstance, 0x13e9);
        control = FindControl("CancelButton", 0);
        control->SetTextFromResource(g_TrackGame->resourceInstance, 0x13dc);
        int menu = g_TrackGame->ui->currentMenu;
        if (menu == kMenuUserNameBba || menu == kMenuUserNameBbb)
            ShowGroup(0x65, 0);
        UIControl* prompt = FindControl("TxtPrompt", 12);
        prompt->wordWrap = 1;
        prompt->SetTextFromResource(g_TrackGame->resourceInstance, 0x13ae);
        UIEditBox* edit = static_cast<UIEditBox*>(FindControl("EditBox", 0));
        edit->SetCapacity(15);
        edit->SetAcceptedCharacters(kProfileNameCharacters);
        if (g_TrackGame->ui->currentMenu == kMenuUserNameBbb) {
            g_TrackGame->network->GetPlayerName(g_TrackGame->network->localPlayer,
                                                                    playerName);
            edit->SetEditText(playerName);
            edit->controlType = 12;
            CreateProfile(event);
            EndDialog(0);
            FindControl("OkButton", 0)->SetEnabled(0);
        } else {
            guiUser->RequestFocus(edit, 0, 0);
            FindControl("OkButton", 0)->SetEnabled(0);
        }
        break;
    }
    case kDialogCommand:
        if (!_stricmp("CancelButton", event->controlName))
            HandleMenuCancel(0xbb9, event);
        else if (!_stricmp("OKButton", event->controlName))
            HandleMenuOk(0xbb9, event);
        break;
    case 9:
        if (event->code == 0x1f) {
            UIEditBox* edit = static_cast<UIEditBox*>(FindControl("EditBox", 0));
            edit->GetEditText(text, 128);
            COPY_TEXT(g_TrackGame->mode.profileName, text, 16);
            g_TrackGame->mode.LoadProfile();
            EndDialog(0x1f);
        } else {
            UIEditBox* edit = static_cast<UIEditBox*>(FindControl("EditBox", 0));
            edit->SetEditText("");
            guiUser->RequestFocus(edit, 0, 0);
        }
        break;
    case kDialogEditChange: {
        UIEditBox* edit = static_cast<UIEditBox*>(FindControl("EditBox", 11));
        edit->GetEditText(text, 127);
        if (!text[0])
            FindControl("OkButton", 0)->SetEnabled(0);
        else
            FindControl("OkButton", 0)->SetEnabled(1);
        break;
    }
    case kDialogClose:
        g_TrackGame->ui->userNameDialogOpen = 0;
        break;
    }
}

// 0x00452370
void ProfileExistsDlg::HandleEvent(DialogEvent* event) {
    char label[128];
    char text[256];
    switch (event->kind) {
    case kDialogInit: {
        UIControl* title = FindControl("TitleText", 12);
        UIControl* button = FindControl("ButLeft", 1);
        button->SetTextFromResource(g_TrackGame->resourceInstance, 0x13ec);
        button->keyBind = 0;
        button = FindControl("ButRight", 1);
        button->SetTextFromResource(g_TrackGame->resourceInstance, 0x13eb);
        button->keyBind = 0;
        button = FindControl("ButMiddle", 1);
        button->Show(0, 1);
        g_TrackGame->LoadResourceString(0x13cf, label, 128);
        sprintf(text, "'%s' %s", (const char*)event->param, label);
        title->SetText(text);
        UIControl* prompt = FindControl("TxtPrompt", 12);
        prompt->wordWrap = 1;
        prompt->SetTextFromResource(g_TrackGame->resourceInstance, 0x1403);
        break;
    }
    case kDialogCommand:
        if (!_stricmp("ButLeft", event->controlName)) {
            event->dialog->EndDialog(0x1f);
            event->handled = 1;
        } else if (!_stricmp("ButRight", event->controlName)) {
            event->dialog->EndDialog(0);
            event->handled = 1;
        }
        break;
    }
}

// 0x004524f0
void RemoveProfileDlg::HandleEvent(DialogEvent* event) {
    char text[128];
    switch (event->kind) {
    case 11: // UIControl::OnChar (0x00472320): event->key is the WM_CHAR character
        if (event->key == '\x1b')
            HandleMenuCancel(0x12f, event);
        else if (event->key == '\r')
            HandleMenuOk(0x12f, event);
        break;
    case kDialogInit: {
        UIControl* title = FindControl("TitleText", 0);
        g_TrackGame->LoadResourceString(0xfef, text, 128);
        title->SetTextAlign(10);
        title->SetText(text);
        sprintf(text, "\"%s\"", (const char*)event->param);
        UIControl* prompt = FindControl("TxtPrompt", 12);
        prompt->SetText(text);
        UIControl* button = FindControl("ButLeft", 0);
        g_TrackGame->LoadResourceString(0x13e9, text, 128);
        button->SetText(text);
        button = FindControl("ButRight", 0);
        g_TrackGame->LoadResourceString(0x13dc, text, 128);
        button->SetText(text);
        button = FindControl("ButMiddle", 1);
        button->Show(0, 1);
        break;
    }
    case kDialogCommand:
        if (!_stricmp("ButRight", event->controlName))
            HandleMenuCancel(0x12f, event);
        else if (!_stricmp("ButLeft", event->controlName))
            HandleMenuOk(0x12f, event);
        break;
    }
}

// 0x004526b0
void HandleMenuCancel(int menu, DialogEvent* event) {
    switch (menu) {
    case 0xc9:
        g_TrackGame->ui->OpenMenu(kMenuOptions);
        event->dialog->EndDialog(0);
        event->handled = 1;
        break;
    case 0xca:
        g_TrackGame->ui->OpenMenu(kMenuOptions);
        event->dialog->EndDialog(0);
        event->handled = 1;
        break;
    case 0xcb:
        g_TrackGame->ui->OpenMenu(kMenuOptions);
        event->dialog->EndDialog(0);
        event->handled = 1;
        break;
    case 0xcd:
        g_TrackGame->ui->OpenMenu(g_TrackGame->ui->returnMenu);
        event->dialog->EndDialog(0);
        event->handled = 1;
        break;
    case 0xd0:
        event->dialog->EndDialog(0);
        event->handled = 1;
        break;
    case kMenuSerialPopup:
        event->dialog->EndDialog(0xe);
        event->handled = 1;
        break;
    case kMenuTCPAddress:
        event->dialog->EndDialog(0xe);
        event->handled = 1;
        break;
    case 0x104:
    case 0x105:
        g_TrackGame->ui->OpenMenu(kMenuSinglePlayer);
        event->dialog->EndDialog(0);
        event->handled = 1;
        break;
    case 0x12c:
        event->dialog->EndDialog(0x15);
        event->handled = 1;
        break;
    case kMenuRemoveProfile:
        event->dialog->EndDialog(0);
        event->handled = 1;
        break;
    case kMenuExit: {
        g_TrackGame->SetMenuOpen(0, kMenuExit, 0);
        TrackGameViewOwner* owner = g_TrackGame->tagEvent;
        if (owner && g_TrackGame->network && g_TrackGame->network->isHost &&
            owner->followedRacer && owner->raceView && owner->followedRacer == owner->raceView->localRacer) {
            KrustyBike* racer = owner->raceView->localRacer;
            if (racer)
                racer->outOfRace = 1;
            g_TrackGame->tagEvent->PickFollowedRacer();
        }
        g_TrackGame->eventManager->CloseRace(2);
        if (g_TrackGame->network) {
            g_TrackGame->network->SetSessionJoinable(1);
            if (g_TrackGame->mode.raceSettings.raceMode == kRaceModeTournament) {
                EndNetworkGame();
                g_TrackGame->eventManager->LeaveRaceForMenu(kMenuMain);
            } else {
                g_TrackGame->eventManager->LeaveRaceForMenu(kMenuMultiPlayer867);
            }
        } else if (!g_TrackGame->proCircuit) {
            g_TrackGame->eventManager->LeaveRaceForMenu(kMenuSinglePlayer);
        } else {
            g_TrackGame->eventManager->LeaveRaceForMenu(kMenuPCCentral);
        }
        break;
    }
    case kMenuConnectError:
        event->dialog->EndDialog(0);
        event->handled = 1;
        break;
    case kMenuUserNameBb9:
    case kMenuUserNameBba:
    case kMenuUserNameBbb:
        event->dialog->EndDialog(0);
        event->handled = 1;
        break;
    }
}

// 0x00452930
void HandleMenuOk(int menu, DialogEvent* event) {
    void* address;
    unsigned long size;
    char text[128];
    switch (menu) {
    case 0xc9:
        event->dialog->UpdateBoundValues(1);
        *InterfaceOptionsOf(g_TrackGame) = g_EditedGameSettings;
        g_TrackGame->ui->gui->uiAnimations = InterfaceOptionsOf(g_TrackGame)->uiAnimations;
        g_TrackGame->ui->OpenMenu(kMenuOptions);
        event->dialog->EndDialog(0);
        event->handled = 1;
        break;
    case 0xca:
        event->dialog->UpdateBoundValues(1);
        *SoundOptionsOf(g_TrackGame) = g_EditedSoundSettings;
        g_TrackGame->MuteSound();
        g_TrackGame->ui->OpenMenu(kMenuOptions);
        event->dialog->EndDialog(0);
        event->handled = 1;
        break;
    case 0xcb: {
        event->dialog->UpdateBoundValues(1);
        UIListBox* modes = static_cast<UIDropDownList*>(event->dialog->FindControl("ModeDDL", 0))->listPart;
        g_EditedGraphicsSettings.displayMode = modes->GetRowData(-1);
        *GraphicsOptionsOf(g_TrackGame) = g_EditedGraphicsSettings;
        g_TrackGame->ui->OpenMenu(kMenuOptions);
        event->dialog->EndDialog(0);
        event->handled = 1;
        break;
    }
    case 0xcd:
        if (strcmp(g_TrackGame->mode.raceSettings.trackName, "")) {
            g_TrackGame->ui->OpenMenu(0xd0);
            event->dialog->EndDialog(0);
            event->handled = 1;
        }
        break;
    case 0xd0:
        g_TrackGame->ui->OpenMenu(kMenuLoading);
        event->dialog->EndDialog(0);
        event->handled = 1;
        break;
    case kMenuSerialPopup: {
        NetComPortAddress serial;
        memset(&serial, 0, sizeof(serial));
        BuildComPortAddress(&g_SerialSettings, &serial);
        if (g_TrackGame->network->CreateAddress(DPSPGUID_SERIAL, "", "", &serial, &address,
                                                                    &size)) {
            if (g_TrackGame->network->InitializeConnection(address, size, 8)) {
                DebugFree(address, __FILE__, 3843);
                g_TrackGame->ui->OpenMenu(kMenuHostJoin85c);
                return;
            }
            event->dialog->EndDialog(0xd);
            event->handled = 1;
            DebugFree(address, __FILE__, 3850);
        } else {
            event->dialog->EndDialog(0xd);
            event->handled = 1;
        }
        break;
    }
    case kMenuTCPAddress: {
        address = 0;
        UIEditBox* edit = static_cast<UIEditBox*>(event->dialog->FindControl("EditBox", 0));
        edit->GetEditText(text, 128);
        if (!strcmp(text, "")) {
            event->dialog->EndDialog(0xe);
            event->handled = 1;
            break;
        }
        if (g_TrackGame->network->CreateAddress(DPSPGUID_TCPIP, text, "", 0, &address, &size)) {
            if (g_TrackGame->network->InitializeConnection(address, size, 4)) {
                event->dialog->EndDialog(0xf);
                event->handled = 1;
                DebugFree(address, __FILE__, 3874);
            } else {
                event->dialog->EndDialog(0xd);
                event->handled = 1;
                DebugFree(address, __FILE__, 3879);
            }
        } else {
            event->dialog->EndDialog(0xd);
            event->handled = 1;
        }
        break;
    }
    case 0x104:
    case 0x105:
        g_TrackGame->ui->returnMenu = g_TrackGame->ui->currentMenu;
        switch (g_TrackGame->mode.raceSettings.eventType) {
        case kEventStunt:
        case kEventNationals:
            event->dialog->EndDialog(0);
            event->handled = 1;
            break;
        case kEventSupercross:
            g_TrackGame->ui->OpenMenu(0xcd);
            break;
        }
        break;
    case 0x12c: {
        UIEditBox* name = static_cast<UIEditBox*>(event->dialog->FindControl("EditBox", 0));
        name->GetEditText(g_TrackGame->mode.playerName, 128);
        if (!strcmp(g_TrackGame->mode.playerName, "")) {
            char computer[16];
            size = sizeof(computer);
            GetComputerNameA(computer, &size);
            COPY_TEXT(g_TrackGame->mode.playerName, computer, 128);
            if (!strcmp(g_TrackGame->mode.playerName, "")) {
                g_TrackGame->LoadResourceString(0xbd8, text, 128);
                COPY_TEXT(g_TrackGame->mode.playerName, text, 128);
            }
        }
        event->dialog->EndDialog(0x14);
        event->handled = 1;
        break;
    }
    case kMenuRemoveProfile:
        event->dialog->EndDialog(0x32);
        event->handled = 1;
        break;
    case kMenuExit:
        g_TrackGame->SetMenuOpen(0, kMenuExit, 1);
        break;
    case kMenuConnectError:
        event->dialog->EndDialog(0);
        event->handled = 1;
        break;
    case kMenuPlayerRemoved:
        event->dialog->EndDialog(0);
        event->handled = 1;
        break;
    case kMenuUserNameBb9:
    case kMenuUserNameBba:
    case kMenuUserNameBbb:
        CreateProfile(event);
        break;
    }
}

// 0x00453090
void HandleMenuMiddle(int menu, DialogEvent* event) {
    switch (menu) {
    case kMenuWaitOrCall:
        event->dialog->EndDialog(0xe);
        event->handled = 1;
        break;
    case kMenuOptions:
        g_TrackGame->ui->OpenMenu(g_TrackGame->ui->returnMenu);
        event->dialog->EndDialog(0);
        event->handled = 1;
        break;
    case kMenuSinglePlayer:
        g_TrackGame->ui->OpenMenu(kMenuMain);
        event->dialog->EndDialog(0);
        event->handled = 1;
        break;
    case kMenuTrackRecord910:
    case kMenuTrackRecord911: {
        KrustyUI* ui = g_TrackGame->ui;
        if (ui->currentMenu == kMenuTrackRecord910)
            ui->OpenMenu(kMenuSinglePlayer);
        else if (ui->currentMenu == kMenuTrackRecord911)
            ui->OpenMenu(ui->trackRecordReturnMenu);
        event->dialog->EndDialog(0);
        event->handled = 1;
        break;
    }
    case 0x10e:
        g_TrackGame->eventManager->ResetEntries();
        if (g_TrackGame->network)
            g_TrackGame->ui->OpenMenu(kMenuMultiPlayer867);
        else
            g_TrackGame->ui->OpenMenu(kMenuSinglePlayer);
        event->dialog->EndDialog(0);
        event->handled = 1;
        break;
    case kMenuContinue:
        g_TrackGame->SetMenuOpen(0, kMenuContinue, 1);
        break;
    }
}

// 0x00453170
void CreditsVidDlg::HandleEvent(DialogEvent* event) {
    switch (event->kind) {
    case kDialogClose:
        if (!g_TrackGame->shuttingDown)
            g_TrackGame->ui->OpenMenu(kMenuMain);
        break;
    case kDialogInit: {
        CameraRect area;
        area.left = 0;
        area.top = 0;
        area.right = 640;
        area.bottom = 480;
        movieControl = new(__FILE__, 4108) UIVideoStatic(0, &area, this);
        AddControl(movieControl, 0, 1);
        movieControl->Unlink();
        movieControl->InsertBefore(FindControl("Back", 0), -1);
        if (!movieControl->PlayMovie("ui\\Credits.avi", 1, CloseDialogCallback, this))
            EndDialog(0);
        break;
    }
    case kDialogCommand:
        if (!_stricmp("Back", event->controlName))
            EndDialog(0);
        break;
    }
}

// 0x004532c0
void Intro1Dlg::HandleEvent(DialogEvent* event) {
    switch (event->kind) {
    case kDialogClose:
        if (!g_TrackGame->shuttingDown) {
            Intro2Dlg* dialog = new(__FILE__, 4217) Intro2Dlg;
            g_TrackGame->ui->gui->ShowDialog(dialog, 0, 2, 0, 0, 0, 0, 0);
        }
        break;
    case kDialogInit:
        g_TrackGame->ui->gui->ShowCursors(0);
        framesShown = 0;
        g_IntroSkipped = !g_TrackGame->mode.introMovieOn;
        break;
    }
}

// 0x004533d0
int Intro1Dlg::Tick(float frameTime) {
    if (++framesShown == 3) {
        g_TrackGame->ui->BuildGarageScene(1);
        EndDialog(0);
    }
    return UIDialog::Tick(frameTime);
}

// 0x00453420
int Intro1Dlg::OnControlPress(ControlEvent* event, InputButtonState* entry) {
    return g_IntroSkipped = 1;
}

// 0x00453430
void Intro2Dlg::HandleEvent(DialogEvent* event) {
    switch (event->kind) {
    case kDialogClose:
        if (!g_TrackGame->shuttingDown) {
            if (!g_IntroSkipped) {
                Intro3Dlg* dialog = new(__FILE__, 4256) Intro3Dlg;
                g_TrackGame->ui->gui->ShowDialog(dialog, 0, 2, 0, 0, 0, 0, 0);
            } else {
                g_TrackGame->ui->OpenMenu(kMenuMain);
                g_TrackGame->ui->gui->ShowCursors(1);
            }
        }
        break;
    case kDialogInit:
        frameRan = 0;
        secondsShown = 0.0f;
        framesShown = 0;
        g_TrackGame->ResetClock();
        break;
    }
}

// 0x00453570
int Intro2Dlg::Tick(float frameTime) {
    if (++framesShown == 3)
        g_TrackGame->ui->BuildGarageScene(2);
    secondsShown = frameTime + secondsShown;
    frameRan = 1;
    if ((g_IntroSkipped || secondsShown > 3.0f) && framesShown >= 3)
        EndDialog(0);
    return UIDialog::Tick(frameTime);
}

// 0x004535f0
int Intro2Dlg::OnControlPress(ControlEvent* event, InputButtonState* entry) {
    if (frameRan == 1)
        g_IntroSkipped = 1;
    return 1;
}

// 0x00453610
void Intro3Dlg::HandleEvent(DialogEvent* event) {
    switch (event->kind) {
    case kDialogClose:
        if (!g_TrackGame->shuttingDown) {
            g_TrackGame->ui->OpenMenu(kMenuMain);
            g_TrackGame->ui->gui->ShowCursors(1);
        }
        break;
    case kDialogInit:
        frameRan = 0;
        secondsShown = 0.0f;
        g_TrackGame->ResetClock();
        break;
    }
}

// 0x00453670
int Intro3Dlg::Tick(float frameTime) {
    secondsShown = frameTime + secondsShown;
    frameRan = 1;
    if (g_IntroSkipped || secondsShown > 3.0f)
        EndDialog(0);
    return UIDialog::Tick(frameTime);
}

// 0x004536c0
int Intro3Dlg::OnControlPress(ControlEvent* event, InputButtonState* entry) {
    if (frameRan == 1)
        g_IntroSkipped = 1;
    return 1;
}

// 0x004536e0: leaves the menus for the race: keeps a copy of the settings and
// opens the loading dialog of the event type.
void LeaveMenusForRace() {
    g_TrackGame->mode.saveReplay = 0;
    g_TrackGame->ui->field_0x4ac = 1;
    g_TrackGame->ui->playingDemo = 0;
    g_TrackGame->ui->Shutdown();
    g_TrackGame->ui->gui->ReleaseBackground();
    if (g_TrackGame->display->freezeFrameIndex)
        g_TrackGame->ui->gui->EnableWindowClipper(0);
    if (g_TrackGame->playerCount == 1 && !g_TrackGame->InProCircuitCareer() &&
        !g_TrackGame->ui->playingDemo && !g_TrackGame->playingReplay) {
        memcpy(&g_TrackGame->mode.savedSettings, &g_TrackGame->mode.raceSettings,
               sizeof(g_TrackGame->mode.savedSettings));
        memcpy(g_TrackGame->mode.optionsBackup, g_TrackGame->mode.garageOptions,
               sizeof(g_TrackGame->mode.optionsBackup));
        memcpy(&g_TrackGame->mode.racerChoiceBackup, &g_TrackGame->mode.racerChoice,
               sizeof(g_TrackGame->mode.racerChoiceBackup));
        g_TrackGame->mode.savedDifficulty = g_TrackGame->mode.difficulty;
    }
    if (g_TrackGame->playerCount > 1 && !g_TrackGame->ui->playingDemo &&
        !g_TrackGame->playingReplay) {
        memcpy(&g_TrackGame->mode.multiplayerSettings, &g_TrackGame->mode.raceSettings,
               sizeof(g_TrackGame->mode.multiplayerSettings));
        memcpy(g_TrackGame->mode.multiplayerGarageOptions, g_TrackGame->mode.garageOptions,
               sizeof(g_TrackGame->mode.multiplayerGarageOptions));
        memcpy(g_TrackGame->mode.multiplayerRacerChoice, &g_TrackGame->mode.racerChoice,
               sizeof(g_TrackGame->mode.multiplayerRacerChoice));
    }
    if (g_TrackGame->mode.raceSettings.raceMode == kRaceModeTournament && !g_TrackGame->mode.championshipInProgress) {
        g_TrackGame->mode.championshipInProgress = 1;
        g_TrackGame->eventManager->racesRun = 0;
        for (int i = 0; i < 11; i++)
            g_TrackGame->eventManager->results[i].points = 0;
    }
    g_TrackGame->ui->savedInputContext = (void*)ImmAssociateContext((HWND)g_TrackGame->windowHandle, 0);
    if (g_TrackGame->ui->gui->guiBackground)
        g_TrackGame->ui->gui->guiBackground->ReleaseDc();
    if (g_TrackGame->mode.displayModeIndex != g_TrackGame->display->currentDisplayMode)
        g_TrackGame->SwitchDisplayMode(g_TrackGame->mode.displayModeIndex);
    if (g_TrackGame->mode.raceSettings.raceMode == kRaceModeGhostRace) {
        g_TrackGame->mode.saveGhost = 0;
        g_TrackGame->mode.saveReplay = 0;
        g_TrackGame->mode.difficulty = 2;
    }
    switch (g_TrackGame->mode.raceSettings.eventType) {
    case kEventSupercross:
        g_TrackGame->ui->gui->ShowDialog(new(__FILE__, 4405) LoadSupercrossDlg(1), 0, 2, 0, 0, 0, 0, 0);
        break;
    case kEventEnduro:
        g_TrackGame->ui->gui->ShowDialog(new(__FILE__, 4408) LoadEnduroDlg(1), 0, 2, 0, 0, 0, 0, 0);
        break;
    case kEventStunt:
        g_TrackGame->ui->gui->ShowDialog(new(__FILE__, 4411) LoadQuarryDlg(1), 0, 2, 0, 0, 0, 0, 0);
        break;
    case kEventTag:
        g_TrackGame->ui->gui->ShowDialog(new(__FILE__, 4414) LoadTagDlg(1), 0, 2, 0, 0, 0, 0, 0);
        break;
    case kEventBaja:
        g_TrackGame->ui->gui->ShowDialog(new(__FILE__, 4417) LoadBajaDlg(1), 0, 2, 0, 0, 0, 0, 0);
        break;
    case kEventNationals:
        g_TrackGame->ui->gui->ShowDialog(new(__FILE__, 4420) LoadNationalsDlg(1), 0, 2, 0, 0, 0, 0, 0);
        break;
    }
}

// 0x00453b20
void GhostReplayDlg::HandleEvent(DialogEvent* event) {
    switch (event->kind) {
    case kDialogInit: {
        ghostPage = 0;
        replayPage = 0;
        UIMultiState* tab = static_cast<UIMultiState*>(FindControl("TabLeft", 4));
        tab->SetStateTextFromResource(0, g_TrackGame->resourceInstance, 0x143a);
        tab->SetStateTextFromResource(1, g_TrackGame->resourceInstance, 0x143a);
        tab->SetTextAlign(0x22);
        tab = static_cast<UIMultiState*>(FindControl("TabRight", 4));
        tab->SetStateTextFromResource(0, g_TrackGame->resourceInstance, 0x1439);
        tab->SetStateTextFromResource(1, g_TrackGame->resourceInstance, 0x1439);
        tab->SetTextAlign(0x22);
        OpenPage(1);
        static_cast<UIRadioButton*>(FindControl("TabRight", 4))->SelectInGroup(0);
        break;
    }
    case kDialogCommand:
        if (!_stricmp("Back", event->controlName)) {
            if (ghostPage) {
                ghostPage->Release();
                ghostPage = 0;
            }
            if (replayPage) {
                replayPage->Release();
                replayPage = 0;
            }
            event->dialog->EndDialog(0);
            event->handled = 1;
            g_TrackGame->ui->OpenMenu(kMenuMain);
        } else if (!_stricmp("TabLeft", event->controlName)) {
            OpenPage(0);
        } else if (!_stricmp("TabRight", event->controlName)) {
            OpenPage(1);
        } else if (!_stricmp("Help", event->controlName)) {
            g_TrackGame->mode.OpenHelp("MCM2HELP", 0);
        } else if (!_stricmp("Start", event->controlName)) {
            if (ghostPage)
                ghostPage->RaceSelectedGhost();
            else if (replayPage)
                replayPage->PlaySelectedReplay();
            EndDialog(0);
        }
        break;
    }
}

// 0x00453e90
void GhostReplayDlg::OpenPage(int page) {
    CameraRect area;
    area.left = 20;
    area.top = 35;
    area.right = 620;
    area.bottom = 395;
    if (ghostPage && page != 0) {
        ghostPage->Release();
        ghostPage = 0;
    }
    if (replayPage && page != 1) {
        replayPage->Release();
        replayPage = 0;
    }
    switch (page) {
    case 0:
        if (!ghostPage) {
            ghostPage = new(__FILE__, 4498) GhostFilesDlg;
            g_TrackGame->ui->gui->ShowDialog(ghostPage, 0, 1, &area, this, 0, 0, 1);
        }
        break;
    case 1:
        if (!replayPage) {
            replayPage = new(__FILE__, 4504) ReplayFilesDlg;
            g_TrackGame->ui->gui->ShowDialog(replayPage, 0, 1, &area, this, 0, 0, 1);
        }
        break;
    }
}

// 0x00454030
void GhostFilesDlg::HandleEvent(DialogEvent* event) {
    char text[256];
    switch (event->kind) {
    case kDialogInit:
        fileHeaderCount = 0;
        fileHeaders = 0;
        filePathCount = 0;
        filePaths = 0;
        ListGhostFiles();
        FindControl("LstLaps", 0)->Show(0, 1);
        FindControl("TxtLaps", 0)->Show(0, 1);
        break;
    case kDialogCommand:
        if (!_stricmp("ButDelete", event->controlName)) {
            if (fileHeaderCount) {
                UIListBox* list = static_cast<UIListBox*>(FindControl("LstTrack", 3));
                sprintf(text, "%s, %s", list->GetRowText(-1),
                        fileHeaders[list->GetRowData(-1)].description);
                ChoiceDlg* dialog = new(__FILE__, 4533) ChoiceDlg;
                guiManager->ShowDialog(dialog, 0, 4, 0,
                                                  this, 0, 0, 1);
                dialog->SetTextsOrResources(0, 0x143c, text, 0, 0, 0x143e, 0, 0, 0, 0x143d);
            }
        } else if (!_stricmp("ButDescription", event->controlName)) {
            if (fileHeaderCount) {
                COPY_TEXT(editedDescription, static_cast<UIListBox*>(FindControl("LstDesc", 3))->GetRowText(-1), 32);
                EditBoxDlg* dialog = new(__FILE__, 4545) EditBoxDlg;
                guiManager->ShowDialog(dialog, 0, 4, 0,
                                                  this, 0, 0, 1);
                dialog->EditWithResources(0, 0x143f, 0, 0, editedDescription, 32);
            }
        }
        break;
    case 9: {
        int code = event->code;
        if (code == 0x65) {
            UIListBox* list = static_cast<UIListBox*>(FindControl("LstTrack", 3));
            DeleteFileA(filePaths[list->GetRowData(-1)]);
            ListGhostFiles();
        } else if (code == 0xc9) {
            UIListBox* list = static_cast<UIListBox*>(FindControl("LstTrack", 3));
            KrustyVCRHeader* header = &fileHeaders[list->GetRowData(-1)];
            strcpy(header->description, editedDescription);
            char* path = filePaths[list->GetRowData(-1)];
            FILE* file = fopen(path, "rb+");
            if (file) {
                fseek(file, 0, SEEK_SET);
                fwrite(header, sizeof(KrustyVCRHeader), 1, file);
                fclose(file);
            }
            ListGhostFiles();
        }
        break;
    }
    case kDialogClose:
        if (fileHeaders)
            DebugFree(fileHeaders, __FILE__, 4580);
        if (filePaths) {
            for (int i = 0; i < filePathCount; i++)
                DebugFree(filePaths[i], __FILE__, 4584);
            DebugFree(filePaths, __FILE__, 4586);
        }
        break;
    }
}

// 0x00454470
void GhostFilesDlg::ListGhostFiles() {
    char path[260];
    WIN32_FIND_DATAA data;
    int count = 0;
    if (fileHeaders)
        DebugFree(fileHeaders, __FILE__, 4599);
    if (filePaths) {
        for (int i = 0; i < filePathCount; i++)
            DebugFree(filePaths[i], __FILE__, 4603);
        DebugFree(filePaths, __FILE__, 4605);
    }
    fileHeaders = 0;
    filePaths = 0;
    filePathCount = 0;
    fileHeaderCount = 0;
    static_cast<UIListBox*>(FindControl("LstTrack", 3))->RemoveAllRows();
    static_cast<UIListBox*>(FindControl("LstRider", 3))->RemoveAllRows();
    static_cast<UIListBox*>(FindControl("LstLength", 3))->RemoveAllRows();
    static_cast<UIListBox*>(FindControl("LstDesc", 3))->RemoveAllRows();
    HANDLE find = FindFirstFileA("Record\\*.gho", &data);
    if (find != INVALID_HANDLE_VALUE) {
        sprintf(path, "%s\\%s", "Record", data.cFileName);
        if (AddGhostFile(path))
            count++;
        while (FindNextFileA(find, &data)) {
            sprintf(path, "%s\\%s", "Record", data.cFileName);
            if (AddGhostFile(path))
                count++;
        }
        FindClose(find);
    }
    parentDialog->FindControl("Start", 0)->Show(count != 0, 1);
}

// 0x00454640
int GhostFilesDlg::AddGhostFile(const char* path) {
    char name[128];
    char text[64];
    char env[260];
    int added = 0;
    KrustyVCRHeader header;
    FILE* file = fopen(path, "rb");
    if (file) {
        if (fread(&header, sizeof(header), 1, file) && header.lengthSeconds > 0.0f) {
            fileHeaders = (KrustyVCRHeader*)ResizeDebugBlock(
                fileHeaders, (fileHeaderCount + 1) * sizeof(KrustyVCRHeader));
            fileHeaders[fileHeaderCount] = header;
            fileHeaderCount++;
            filePaths = (char**)ResizeDebugBlock(filePaths, (filePathCount + 1) * sizeof(char*));
            filePaths[filePathCount] = (char*)DebugMalloc(strlen(path) + 1, __FILE__, 4657);
            strcpy(filePaths[filePathCount], path);
            filePathCount++;
            UIListBox* track = static_cast<UIListBox*>(FindControl("LstTrack", 3));
            UIListBox* rider = static_cast<UIListBox*>(FindControl("LstRider", 3));
            UIListBox* length = static_cast<UIListBox*>(FindControl("LstLength", 3));
            UIListBox* description = static_cast<UIListBox*>(FindControl("LstDesc", 3));
            g_TrackGame->mode.SelectSeries(header.raceSettings.series);
            g_TrackGame->mode.FindFileDirectory(g_TrackGame->mode.currentSeriesDirectory,
                                                              header.raceSettings.trackName, "env", env);
            g_TrackGame->sceneObject->SetSceneDirectory(env);
            rider->AddRow(header.racers[0].name, 0, 0);
            g_TrackGame->sceneObject->ReadSceneName(text, header.raceSettings.trackName, 0, "scn", 0, 0);
            COPY_TEXT(name, text, 128);
            if (!_stricmp(name, "no name"))
                g_TrackGame->LoadResourceString(0x143b, name, 128);
            track->AddRow(name, fileHeaderCount - 1, 0);
            FormatTime(name, header.lengthSeconds);
            length->AddRow(name, 0, 0);
            description->AddRow(header.description, 0, 0);
            added = 1;
        }
        fclose(file);
    }
    return added;
}

// 0x00454970
void GhostFilesDlg::RaceSelectedGhost() {
    UIListBox* list = static_cast<UIListBox*>(FindControl("LstTrack", 3));
    KrustyVCRHeader* header = &fileHeaders[list->GetRowData(-1)];
    memcpy(&g_TrackGame->mode.raceSettings, &header->raceSettings, sizeof(g_TrackGame->mode.savedSettings));
    COPY_TEXT(g_TrackGame->mode.ghostFile, filePaths[list->GetRowData(-1)], 0x104);
    parentDialog->MarkPendingRelease();
    g_TrackGame->mode.SelectSeries(header->raceSettings.series);
    LeaveMenusForRace();
}

// 0x00454a50
void ReplayFilesDlg::HandleEvent(DialogEvent* event) {
    char text[256];
    switch (event->kind) {
    case kDialogInit:
        fileHeaderCount = 0;
        fileHeaders = 0;
        filePathCount = 0;
        filePaths = 0;
        ListReplayFiles();
        break;
    case kDialogCommand:
        if (!_stricmp("ButDelete", event->controlName)) {
            if (fileHeaderCount) {
                UIListBox* list = static_cast<UIListBox*>(FindControl("LstTrack", 3));
                sprintf(text, "%s, %s", list->GetRowText(-1),
                        fileHeaders[list->GetRowData(-1)].description);
                ChoiceDlg* dialog = new(__FILE__, 4744) ChoiceDlg;
                guiManager->ShowDialog(dialog, 0, 4, 0,
                                                  this, 0, 0, 1);
                dialog->SetTextsOrResources(0, 0x143c, text, 0, 0, 0x143e, 0, 0, 0, 0x143d);
            }
        } else if (!_stricmp("ButDescription", event->controlName)) {
            if (fileHeaderCount) {
                COPY_TEXT(editedDescription, static_cast<UIListBox*>(FindControl("LstDesc", 3))->GetRowText(-1), 32);
                EditBoxDlg* dialog = new(__FILE__, 4756) EditBoxDlg;
                guiManager->ShowDialog(dialog, 0, 4, 0,
                                                  this, 0, 0, 1);
                dialog->EditWithResources(0, 0x143f, 0, 0, editedDescription, 32);
            }
        }
        break;
    case 9: {
        int code = event->code;
        if (code == 0x65) {
            UIListBox* list = static_cast<UIListBox*>(FindControl("LstTrack", 3));
            DeleteFileA(filePaths[list->GetRowData(-1)]);
            ListReplayFiles();
        } else if (code == 0xc9) {
            UIListBox* list = static_cast<UIListBox*>(FindControl("LstTrack", 3));
            KrustyVCRHeader* header = &fileHeaders[list->GetRowData(-1)];
            COPY_TEXT(header->description, editedDescription, 32);
            char* path = filePaths[list->GetRowData(-1)];
            FILE* file = fopen(path, "rb+");
            if (file) {
                fseek(file, 0, SEEK_SET);
                fwrite(header, sizeof(KrustyVCRHeader), 1, file);
                fclose(file);
            }
            ListReplayFiles();
        }
        break;
    }
    case kDialogClose:
        if (fileHeaders)
            DebugFree(fileHeaders, __FILE__, 4791);
        if (filePaths) {
            for (int i = 0; i < filePathCount; i++)
                DebugFree(filePaths[i], __FILE__, 4795);
            DebugFree(filePaths, __FILE__, 4797);
        }
        break;
    }
}

// 0x00454e60
void ReplayFilesDlg::ListReplayFiles() {
    char path[260];
    WIN32_FIND_DATAA data;
    int count = 0;
    if (fileHeaders)
        DebugFree(fileHeaders, __FILE__, 4810);
    if (filePaths) {
        for (int i = 0; i < filePathCount; i++)
            DebugFree(filePaths[i], __FILE__, 4814);
        DebugFree(filePaths, __FILE__, 4816);
    }
    fileHeaders = 0;
    filePaths = 0;
    filePathCount = 0;
    fileHeaderCount = 0;
    static_cast<UIListBox*>(FindControl("LstTrack", 3))->RemoveAllRows();
    static_cast<UIListBox*>(FindControl("LstRider", 3))->RemoveAllRows();
    static_cast<UIListBox*>(FindControl("LstLaps", 3))->RemoveAllRows();
    static_cast<UIListBox*>(FindControl("LstLength", 3))->RemoveAllRows();
    static_cast<UIListBox*>(FindControl("LstDesc", 3))->RemoveAllRows();
    HANDLE find = FindFirstFileA("Record\\*.vcr", &data);
    if (find != INVALID_HANDLE_VALUE) {
        sprintf(path, "%s\\%s", "Record", data.cFileName);
        if (AddReplayFile(path))
            count++;
        while (FindNextFileA(find, &data)) {
            sprintf(path, "%s\\%s", "Record", data.cFileName);
            if (AddReplayFile(path))
                count++;
        }
        FindClose(find);
    }
    parentDialog->FindControl("Start", 0)->Show(count != 0, 1);
}

// 0x00455040
int ReplayFilesDlg::AddReplayFile(const char* path) {
    char name[128];
    char text[64];
    char env[260];
    int added = 0;
    KrustyVCRHeader header;
    FILE* file = fopen(path, "rb");
    if (file) {
        if (fread(&header, sizeof(header), 1, file) && header.lengthSeconds > 0.0f) {
            fileHeaders = (KrustyVCRHeader*)ResizeDebugBlock(
                fileHeaders, (fileHeaderCount + 1) * sizeof(KrustyVCRHeader));
            fileHeaders[fileHeaderCount] = header;
            fileHeaderCount++;
            filePaths = (char**)ResizeDebugBlock(filePaths, (filePathCount + 1) * sizeof(char*));
            filePaths[filePathCount] = (char*)DebugMalloc(strlen(path) + 1, __FILE__, 4870);
            strcpy(filePaths[filePathCount], path);
            filePathCount++;
            UIListBox* track = static_cast<UIListBox*>(FindControl("LstTrack", 3));
            UIListBox* rider = static_cast<UIListBox*>(FindControl("LstRider", 3));
            UIListBox* laps = static_cast<UIListBox*>(FindControl("LstLaps", 3));
            UIListBox* length = static_cast<UIListBox*>(FindControl("LstLength", 3));
            UIListBox* description = static_cast<UIListBox*>(FindControl("LstDesc", 3));
            g_TrackGame->mode.SelectSeries(header.raceSettings.series);
            g_TrackGame->mode.FindFileDirectory(g_TrackGame->mode.currentSeriesDirectory,
                                                              header.raceSettings.trackName, "env", env);
            g_TrackGame->sceneObject->SetSceneDirectory(env);
            strcpy(name, "--");
            switch (header.raceSettings.eventType) {
            case kEventSupercross:
                _itoa(header.raceSettings.lapCount, name, 10);
                break;
            case kEventNationals:
                _itoa(header.raceSettings.lapCount, name, 10);
                break;
            case kEventBaja:
                _itoa(header.raceSettings.lapCount, name, 10);
                break;
            case kEventEnduro:
                _itoa(header.raceSettings.lapCount, name, 10);
                break;
            }
            laps->AddRow(name, 0, 0);
            rider->AddRow(header.racers[0].name, 0, 0);
            g_TrackGame->sceneObject->ReadSceneName(text, header.raceSettings.trackName, header.raceSettings.trackNumber,
                                                                      "scn", 0, 0);
            if (!_stricmp(text, "no name")) {
                g_TrackGame->LoadResourceString(0x143b, name, 128);
            } else if ((header.raceSettings.eventType == kEventBaja || header.raceSettings.eventType == kEventEnduro) && header.raceSettings.randomGates) {
                g_TrackGame->sceneObject->ReadSceneName(text, header.raceSettings.trackName, 0, "scn", 0, 0);
                sprintf(name, "%s, #%d", text, header.raceSettings.gateSeed);
            } else {
                strcpy(name, text);
            }
            track->AddRow(name, fileHeaderCount - 1, 0);
            FormatTime(name, header.lengthSeconds);
            length->AddRow(name, 0, 0);
            description->AddRow(header.description, 0, 0);
            added = 1;
        }
        fclose(file);
    }
    return added;
}

// 0x00455490
void ReplayFilesDlg::PlaySelectedReplay() {
    UIListBox* list = static_cast<UIListBox*>(FindControl("LstTrack", 3));
    KrustyVCRHeader* header = &fileHeaders[list->GetRowData(-1)];
    memcpy(&g_TrackGame->mode.raceSettings, &header->raceSettings, sizeof(g_TrackGame->mode.savedSettings));
    g_TrackGame->mode.SelectSeries(header->raceSettings.series);
    g_TrackGame->playingReplay = 1;
    g_TrackGame->useReplayTape = 1;
    *(int*)&g_TrackGame->mode.garageOptions[0] = header->racers[0].engineSize;
    *(int*)&g_TrackGame->mode.garageOptions[4] = header->racers[0].fourStroke;
    COPY_TEXT(g_TrackGame->mode.replayFile, filePaths[list->GetRowData(-1)], 0x104);
    parentDialog->MarkPendingRelease();
    LeaveMenusForRace();
}

// 0x004555b0
void ChoiceDlg::HandleEvent(DialogEvent* event) {
    switch (event->kind) {
    case kDialogCommand:
        if (!_stricmp("ButLeft", event->controlName))
            EndDialog(0x65);
        else if (!_stricmp("ButMiddle", event->controlName))
            EndDialog(0x66);
        else if (!_stricmp("ButRight", event->controlName))
            EndDialog(0x67);
        break;
    }
}

// 0x00455630
void ChoiceDlg::SetTexts(const char* title, const char* prompt, const char* left,
                         const char* middle, const char* right) {
    FindControl("TitleText", 0)->SetText(title);
    FindControl("TxtPrompt", 0)->SetText(prompt);
    UIControl* button = FindControl("ButLeft", 0);
    if (left && *left)
        button->SetText(left);
    else
        button->Show(0, 1);
    button = FindControl("ButMiddle", 0);
    if (middle && *middle)
        button->SetText(middle);
    else
        button->Show(0, 1);
    button = FindControl("ButRight", 0);
    if (right && *right)
        button->SetText(right);
    else
        button->Show(0, 1);
}

// 0x00455700
void ChoiceDlg::SetTextsOrResources(const char* title, int titleId, const char* prompt, int promptId,
                                    const char* left, int leftId, const char* middle, int middleId,
                                    const char* right, int rightId) {
    char middleText[128];
    char leftText[128];
    char titleText[128];
    char rightText[128];
    char promptText[1024];
    if (titleId)
        g_TrackGame->LoadResourceString(titleId, titleText, 128);
    if (promptId)
        g_TrackGame->LoadResourceString(promptId, promptText, 128);
    if (leftId)
        g_TrackGame->LoadResourceString(leftId, leftText, 128);
    if (middleId)
        g_TrackGame->LoadResourceString(middleId, middleText, 128);
    if (rightId)
        g_TrackGame->LoadResourceString(rightId, rightText, 128);
    SetTexts(titleId ? titleText : title, promptId ? promptText : prompt,
             leftId ? leftText : left, middleId ? middleText : middle,
             rightId ? rightText : right);
}

// 0x00455840
void EditBoxDlg::HandleEvent(DialogEvent* event) {
    switch (event->kind) {
    case kDialogInit:
        editBuffer = 0;
        editBufferSize = 0;
        guiUser->RequestFocus(FindControl("EditBox", 0), 0, 0);
        break;
    case kDialogCommand:
        if (!_stricmp("OkButton", event->controlName)) {
            static_cast<UIEditBox*>(FindControl("EditBox", 11))->GetEditText(editBuffer, editBufferSize);
            EndDialog(0xc9);
        } else if (!_stricmp("CancelButton", event->controlName)) {
            EndDialog(0xca);
        }
        break;
    }
}

// 0x004558f0
void EditBoxDlg::Edit(const char* title, const char* prompt, char* buffer, int size) {
    editBufferSize = size;
    editBuffer = buffer;
    FindControl("TitleText", 0)->SetText(title);
    FindControl("TxtPrompt", 0)->SetText(prompt);
    UIEditBox* edit = static_cast<UIEditBox*>(FindControl("EditBox", 11));
    edit->SetCapacity(editBufferSize - 1);
    edit->SetEditText(editBuffer);
}

// 0x00455970
void EditBoxDlg::EditWithResources(const char* title, int titleId, const char* prompt, int promptId,
                                   char* buffer, int size) {
    char titleText[128];
    char promptText[1024];
    if (titleId)
        g_TrackGame->LoadResourceString(titleId, titleText, 128);
    if (promptId)
        g_TrackGame->LoadResourceString(promptId, promptText, 128);
    Edit(titleId ? titleText : title, promptId ? promptText : prompt, buffer, size);
}

// 0x00455a10
void DemoDlg::HandleEvent(DialogEvent* event) {
    switch (event->kind) {
    case kDialogClose:
        if (!g_TrackGame->shuttingDown) {
            g_TrackGame->eventManager->CloseRace(2);
            memcpy(&g_TrackGame->mode.raceSettings, &g_TrackGame->mode.savedSettings,
                   sizeof(g_TrackGame->mode.savedSettings));
            memcpy(g_TrackGame->mode.garageOptions, g_TrackGame->mode.optionsBackup,
                   sizeof(g_TrackGame->mode.optionsBackup));
            memcpy(&g_TrackGame->mode.racerChoice, &g_TrackGame->mode.racerChoiceBackup,
                   sizeof(g_TrackGame->mode.racerChoiceBackup));
            g_TrackGame->eventManager->LeaveRaceForMenu(kMenuMain);
            guiManager->ShowCursors(1);
        }
        break;
    case kDialogCommand:
        if (!_stricmp("Back", event->controlName))
            EndDialog(0);
        break;
    }
}

// 0x00455ae0
int DemoDlg::OnControlPress(ControlEvent* event, InputButtonState* entry) {
    BikeRace* view = g_TrackGame->eventManager->FindRaceView();
    if (view && view->isRacing)
        EndDialog(0);
    return 1;
}

// 0x00455b20
int DemoDlg::Tick(float frameTime) {
    KrustyUI* ui = g_TrackGame->ui;
    if (ui->demoEnded) {
        ui->demoEnded = 0;
        EndDialog(0);
        return 0;
    }
    return UIDialog::Tick(frameTime);
}

// 0x00455b60
void TransDlg::HandleEvent(DialogEvent* event) {
    switch (event->kind) {
    case kDialogClose:
        if (!g_TrackGame->shuttingDown) {
            g_TrackGame->ui->OpenMenu(nextMenu);
            g_TrackGame->ui->gui->ShowCursors(1);
        }
        break;
    case kDialogInit:
        nextMenu = kMenuMain;
        framesShown = 0;
        secondsShown = 0.0f;
        g_TrackGame->ResetClock();
        break;
    }
}

// 0x00455bd0
int TransDlg::Tick(float frameTime) {
    secondsShown = frameTime + secondsShown;
    framesShown++;
    if (secondsShown > 5.0f && framesShown >= 3)
        EndDialog(0);
    if (framesShown >= 3)
        g_TrackGame->ui->BuildGarageScene(-1);
    return UIDialog::Tick(frameTime);
}

// 0x00455c40
void TransDlg::SetNextMenu(int menu) {
    nextMenu = menu;
}

// 0x00455c50
void Exit1Dlg::HandleEvent(DialogEvent* event) {
    switch (event->kind) {
    case kDialogClose:
        if (!g_TrackGame->shuttingDown)
            PostMessageA((HWND)g_TrackGame->display->windowHandle, WM_CLOSE, 0, 0);
        break;
    case kDialogInit:
        frameRan = 0;
        secondsShown = 0.0f;
        framesShown = 0;
        closeRequested = 0;
        g_TrackGame->ResetClock();
        guiManager->ShowCursors(1);
        break;
    case kDialogCommand:
        if (!_stricmp("GoLink", event->controlName)) {
            g_TrackGame->openStorePageOnExit = 1;
            closeRequested = 1;
        }
        break;
    }
}

// 0x00455d00
int Exit1Dlg::Tick(float frameTime) {
    secondsShown = frameTime + secondsShown;
    framesShown++;
    frameRan = 1;
    if ((closeRequested || secondsShown > 15.0f) && framesShown >= 3)
        EndDialog(0);
    return UIDialog::Tick(frameTime);
}

// 0x00455d70
int Exit1Dlg::OnControlPress(ControlEvent* event, InputButtonState* entry) {
    if (frameRan == 1 && !event->kind)
        closeRequested = 1;
    return UIDialog::OnControlPress(event, entry);
}
