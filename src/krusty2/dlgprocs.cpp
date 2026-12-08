// dlgprocs.cpp
//
// The front-end dialogs: the main menu, the single player pages, the profile,
// intro, credits and loading screens, the ghost and replay files, and their
// message boxes.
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
#include "D3DIMSoultreeCharacter.h"
#include "DebugAlloc.h"
#include "FastMath.h"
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
#include "KrustyBikeCore.h"
#include "BaseQuarryEvent.h"
#include "TrackRecordDlg.h"
#include "RaceMode.h"
#include "NetMessageType.h"

// A truncating copy into a `size`-byte buffer.
//! codegen: a macro, so that `source` is evaluated for the length and again for the copy -> DIALOGPROCS.md#copy_text
#define COPY_TEXT(dest, source, size)                              \
    {                                                              \
        int length = strlen(source);                               \
        int copied = length > (size) - 1 ? (size) - 1 : length;    \
        strncpy(dest, source, copied);                             \
        (dest)[copied] = 0;                                        \
    }

// The zero vector and the three unit axes.
static const Vector3 kVec3Zero = Vector3(0.0f, 0.0f, 0.0f);
static const Vector3 kVec3XAxis = Vector3(1.0f, 0.0f, 0.0f);
static const Vector3 kVec3YAxis = Vector3(0.0f, 1.0f, 0.0f);
static const Vector3 kVec3ZAxis = Vector3(0.0f, 0.0f, 1.0f);

// d3drm.dll's D3DRMVectorRotate (declared as in FollowCamera.h): rotates
// `vector` about `axis` by `theta`.
extern "C" Vector3* __stdcall D3DRMVectorRotate(Vector3* result, Vector3* vector, Vector3* axis,
                                                float theta);

// Inline vector helpers of the bike views (D3D_OVERLOADS-style).
static inline Vector3 VectorDifference(const Vector3& a, const Vector3& b)
{
    return Vector3(a.x - b.x, a.y - b.y, a.z - b.z);
}

static inline Vector3 VectorSum(const Vector3& a, const Vector3& b)
{
    return Vector3(a.x + b.x, a.y + b.y, a.z + b.z);
}

static inline float VectorLength(const Vector3& v)
{
    float lengthSquared = (v.x * v.x + v.y * v.y) + v.z * v.z;
    if (lengthSquared == 1.0f)
        return 1.0f;
    return FastSqrt(lengthSquared);
}

static inline Vector3& operator*=(Vector3& v, float scale)
{
    v.x *= scale;
    v.y *= scale;
    v.z *= scale;
    return v;
}

// dplay.h's service provider GUIDs (Net.cpp declares them the same way).
extern "C" const GUID DPSPGUID_IPX;
extern "C" const GUID DPSPGUID_TCPIP;
extern "C" const GUID DPSPGUID_SERIAL;
extern "C" const GUID DPSPGUID_MODEM;

// TrackGame's settings blocks (see OptionProcs.cpp).
static inline TrackGameInterfaceOptions* InterfaceOptionsOf(TrackGame* game)
{
    return (TrackGameInterfaceOptions*)&game->mode.instrumentOverlayOn;
}

static inline TrackGameSoundOptions* SoundOptionsOf(TrackGame* game)
{
    return (TrackGameSoundOptions*)&game->mode.cdAudioOn;
}

static inline TrackGameGraphicsOptions* GraphicsOptionsOf(TrackGame* game)
{
    return (TrackGameGraphicsOptions*)&game->mode.displayModeIndex;
}

// The profile row "ButRemoveProfile" asked to remove; a type 9
// event with code 0x32 then deletes that profile's directory and list row.
int g_RemoveProfileRow;
int g_LoadingTimerTicks;
int g_LoadingEventLoaded;
int g_UnknownGlobal59ae88;
int g_IntroSkipped;

// The characters a profile name may use.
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

int CompareRowNumbersAscending(const void* a, const void* b)
{
    int first = atoi(((const UIListBoxRow*)a)->text);
    int second = atoi(((const UIListBoxRow*)b)->text);
    if (first < second)
        return -1;
    return first != second;
}

int CompareRowNumbersDescending(const void* a, const void* b)
{
    int first = atoi(((const UIListBoxRow*)a)->text);
    int second = atoi(((const UIListBoxRow*)b)->text);
    if (first > second)
        return -1;
    return first != second;
}

int UseSelectedProfile(DialogEvent* event)
{
    UIListBox* list = static_cast<UIListBox*>(event->dialog->FindControl("LstProfiles", 0));
    short selection = list->GetSelectedRow();
    if (selection != -1) {
        char name[16];
        COPY_TEXT(name, list->GetRowText(selection), 16);
        COPY_TEXT(LpGame->mode.profileName, name, 16);
        LpGame->mode.LoadProfile();
        return 1;
    }
    return 0;
}

void CloseDialogCallback(UIDialog* dialog)
{
    dialog->EndDialog(0);
}

// The main menu's events: the single, multiplayer and option buttons and
// the connection set-up behind them.
//! nonmatching -> DIALOGPROCS.md#maindlghandleevent
void MainDlg::HandleEvent(DialogEvent* event)
{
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
        LpGame->ui->userNameDialogOpen = 0;
        LpGame->mode.championshipInProgress = 0;
        FillProfileList();
        ShowCurrentProfile();
        if (LpGame->profileDirectory->count >= 1 && LpGame->ui->profileLoaded) {
            if (event->param == 0x63) {
                PlayerRemovedDlg* dialog = new(__FILE__, 168) PlayerRemovedDlg;
                LpGame->ui->gui->ShowDialog(dialog, kMenuPlayerRemoved, 0xc, NULL, this, 0, NULL, 1);
            }
        } else {
            LpGame->ui->OpenMenu(kMenuUserNameBba);
        }
        if (LpGame->proCircuit) {
            delete LpGame->proCircuit;
            LpGame->proCircuit = NULL;
        }
        FindControl("MenuReplay", 0)->SetEnabled(0);
        FindControl("MenuHighScore", 0)->SetEnabled(0);
        FindControl("MenuCredits", 0)->SetEnabled(0);
        FindControl("ButProCircuit", 0)->SetEnabled(0);
        movieControl = NULL;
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
                LpGame->ui->userNameDialogOpen = 0;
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
                LpGame->mode.multiplayerSettings.multiplayerAiRacerCount = 0;
                if (EnsureNetworkInterface()) {
                    ConnectionInfoType connections[5];
                    LpGame->LpNetworkInterface->EnumConnections(connections, &count);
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
                LpGame->ui->userNameDialogOpen = 0;
            }
        } else if (!_stricmp("MenuUserProfile", event->controlName) || !_stricmp("ButCancelProfile", event->controlName)) {
            userMenuOpen = userMenuOpen == 0;
            menuUserAnimation->Show(userMenuOpen, 1);
            if (multiMenuOpen) {
                menuMultiAnimation->Show(0, 1);
                multiMenuOpen = 0;
                EndNetworkGame();
                LpGame->ui->userNameDialogOpen = 0;
            }
            if (userMenuOpen)
                RequestHover(FindControl("LstProfiles", 3), 0, 0);
            if (singleMenuOpen) {
                menuSingleAnimation->Show(0, 1);
                singleMenuOpen = 0;
            }
        } else if (!_stricmp("MenuOptions", event->controlName)) {
            OptionsDlg* dialog = new(__FILE__, 345) OptionsDlg;
            guiManager->ShowDialog(dialog, 0, 2, NULL, this, 0, NULL, 1);
        } else if (!_stricmp("ButStuntQuarry", event->controlName)) {
            if (movieControl)
                movieControl->moviePlayer->Stop();
            LpGame->mode.savedSettings.eventType = kEventStunt;
            LpGame->mode.savedSettings.series = 0;
            LpGame->mode.currentSeriesDirectory = (int)"Teraform\\Quarries";
            SinglePlayerDlg* dialog = new(__FILE__, 352) SinglePlayerDlg;
            LpGame->ui->gui->ShowDialog(dialog, 0, 2, NULL, NULL, 0, NULL, 1);
            event->dialog->EndDialog(0);
            event->handled = 1;
        } else if (!_stricmp("ButBaja", event->controlName)) {
            if (movieControl)
                movieControl->moviePlayer->Stop();
            LpGame->mode.savedSettings.eventType = kEventBaja;
            LpGame->mode.savedSettings.series = 1;
            LpGame->mode.currentSeriesDirectory = (int)"Teraform\\Baja";
            SinglePlayerDlg* dialog = new(__FILE__, 360) SinglePlayerDlg;
            LpGame->ui->gui->ShowDialog(dialog, 0, 2, NULL, NULL, 0, NULL, 1);
            event->dialog->EndDialog(0);
            event->handled = 1;
        } else if (!_stricmp("ButSupercross", event->controlName)) {
            if (movieControl)
                movieControl->moviePlayer->Stop();
            LpGame->mode.savedSettings.eventType = kEventSupercross;
            LpGame->mode.savedSettings.series = 3;
            LpGame->mode.currentSeriesDirectory = (int)"Teraform\\SX";
            SinglePlayerDlg* dialog = new(__FILE__, 368) SinglePlayerDlg;
            LpGame->ui->gui->ShowDialog(dialog, 0, 2, NULL, NULL, 0, NULL, 1);
            event->dialog->EndDialog(0);
            event->handled = 1;
        } else if (!_stricmp("ButEnduro", event->controlName)) {
            if (movieControl)
                movieControl->moviePlayer->Stop();
            LpGame->mode.savedSettings.eventType = kEventEnduro;
            LpGame->mode.savedSettings.series = 5;
            LpGame->mode.currentSeriesDirectory = (int)"Teraform\\Enduro";
            SinglePlayerDlg* dialog = new(__FILE__, 376) SinglePlayerDlg;
            LpGame->ui->gui->ShowDialog(dialog, 0, 2, NULL, NULL, 0, NULL, 1);
            event->dialog->EndDialog(0);
            event->handled = 1;
        } else if (!_stricmp("ButNationals", event->controlName)) {
            if (movieControl)
                movieControl->moviePlayer->Stop();
            LpGame->mode.savedSettings.eventType = kEventNationals;
            LpGame->mode.savedSettings.series = 2;
            LpGame->mode.currentSeriesDirectory = (int)"Teraform\\National";
            SinglePlayerDlg* dialog = new(__FILE__, 384) SinglePlayerDlg;
            LpGame->ui->gui->ShowDialog(dialog, 0, 2, NULL, NULL, 0, NULL, 1);
            event->dialog->EndDialog(0);
            event->handled = 1;
        } else if (!_stricmp("ButProCircuit", event->controlName)) {
            if (movieControl)
                movieControl->moviePlayer->Stop();
            PCStartupDlg* dialog = new(__FILE__, 389) PCStartupDlg;
            LpGame->ui->gui->ShowDialog(dialog, 0, 2, NULL, NULL, 0, NULL, 1);
            event->dialog->EndDialog(0);
            event->handled = 1;
        } else if (!_stricmp("ButLoadProfile", event->controlName)) {
            LpGame->mode.SaveProfile();
            if (UseSelectedProfile(event))
                LpGame->MuteSound();
            RequestHover(FindControl("LstProfiles", 3), 0, 0);
            ShowCurrentProfile();
            userMenuOpen = 0;
            menuUserAnimation->Show(0, 1);
        } else if (!_stricmp("ButNewProfile", event->controlName)) {
            LpGame->mode.SaveProfile();
            LpGame->ui->OpenMenu(kMenuUserNameBb9);
            RequestHover(FindControl("LstProfiles", 3), 0, 0);
            FillProfileList();
            ShowCurrentProfile();
            userMenuOpen = 0;
            menuUserAnimation->Show(0, 1);
        } else if (!_stricmp("ButRemoveProfile", event->controlName)) {
            UIListBox* list = static_cast<UIListBox*>(FindControl("LstProfiles", 0));
            short row = list->GetSelectedRow();
            if (!_stricmp(list->GetRowText(-1), LpGame->mode.profileName)) {
                NoDelCurProfileDlg* dialog = new(__FILE__, 423) NoDelCurProfileDlg;
                guiManager->ShowDialog(dialog, 0, 4, NULL, this, 0, NULL, 1);
            } else if (row != -1) {
                g_RemoveProfileRow = row;
                RemoveProfileDlg* dialog = new(__FILE__, 426) RemoveProfileDlg;
                guiManager->ShowDialog(dialog, kMenuRemoveProfile, 4, NULL, this,
                                                  (int)list->GetRowText(-1), NULL, 1);
            }
            RequestHover(list, 0, 0);
            FillProfileList();
        } else if (!_stricmp("ButIPX", event->controlName)) {
            LpGame->ui->userNameDialogOpen = 1;
            if (LpGame->LpNetworkInterface->CreateAddress(DPSPGUID_IPX, "", "", NULL, &address, &size) &&
                LpGame->LpNetworkInterface->InitializeConnection(address, size, 1)) {
                DebugFree(address, __FILE__, 443);
                LpGame->ui->OpenMenu(kMenuHostJoin85c);
            }
        } else if (!_stricmp("ButTCP", event->controlName)) {
            LpGame->ui->userNameDialogOpen = 1;
            ChooseTCPMethodDlg* dialog = new(__FILE__, 453) ChooseTCPMethodDlg;
            guiManager->ShowDialog(dialog, 0, 4, NULL, this, 0, NULL, 1);
        } else if (!_stricmp("ButZone", event->controlName)) {
            LpGame->openLocalizedWebPageOnExit = 1;
            event->dialog->EndDialog(0);
            event->handled = 1;
            LpGame->ui->OpenExitDialog();
        } else if (!_stricmp("ButCable", event->controlName)) {
            LpGame->ui->userNameDialogOpen = 1;
            LpGame->ui->OpenMenu(kMenuSerialPopup);
        } else if (!_stricmp("ButModem", event->controlName)) {
            LpGame->ui->userNameDialogOpen = 1;
            ConnectionInfoType connections[5];
            LpGame->LpNetworkInterface->EnumConnections(connections, &count);
            for (int i = 0; i < count; i++) {
                if (!memcmp(connections[i].provider, &DPSPGUID_MODEM, sizeof(GUID))) {
                    LpGame->LpNetworkInterface->LpDirectPlayX->InitializeConnection(connections[i].connection, 0);
                    LpGame->ui->OpenMenu(kMenuWaitOrCall);
                    return;
                }
            }
        } else if (!_stricmp("MenuReplay", event->controlName)) {
            GhostReplayDlg* dialog = new(__FILE__, 487) GhostReplayDlg;
            guiManager->ShowDialog(dialog, 0, 2, NULL, NULL, 0, NULL, 1);
            EndDialog(0);
        } else if (!_stricmp("MenuHighScore", event->controlName)) {
            TrackRecordDlg* dialog = new(__FILE__, 492) TrackRecordDlg;
            guiManager->ShowDialog(dialog, kMenuTrackRecord911, 2, NULL, NULL, 0, NULL, 1);
            EndDialog(0);
        } else if (!_stricmp("MenuCredits", event->controlName)) {
            CreditsVidDlg* dialog = new(__FILE__, 501) CreditsVidDlg;
            guiManager->ShowDialog(dialog, 0, 2, NULL, NULL, 0, NULL, 1);
            EndDialog(0);
        } else if (!_stricmp("MenuHelp", event->controlName)) {
            LpGame->mode.OpenHelp("MCM2HELP", NULL);
        } else if (!_stricmp("MenuExit", event->controlName)) {
            EndDialog(0);
            LpGame->ui->OpenExitDialog();
        }
        break;
    case 9:
        if (event->code == 0x1e || event->code == 0x32) {
            UIListBox* list = static_cast<UIListBox*>(FindControl("LstProfiles", 0));
            if (event->code == 0x1e) {
                list->AddRow(LpGame->mode.profileName, 0, 0);
                list->Sort(1);
                list->SelectRowByText(LpGame->mode.profileName);
            } else if (event->code == 0x32) {
                char name[16];
                COPY_TEXT(name, list->GetRowText(g_RemoveProfileRow), 16);
                char path[260];
                sprintf(path, "%s\\%s", "ui\\profile", name);
                if (LpGame->profileDirectory->DeleteTree(path)) {
                    LpGame->profileDirectory->Scan();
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
            LpGame->ui->OpenMenu(kMenuHostJoin85d);
        if (event->code == 0x3c) {
            if (LpGame->LpNetworkInterface->CreateAddress(DPSPGUID_TCPIP, "", "", NULL, &address, &size) &&
                LpGame->LpNetworkInterface->InitializeConnection(address, size, 2)) {
                DebugFree(address, __FILE__, 596);
                LpGame->ui->OpenMenu(kMenuHostJoin85c);
            }
        }
        break;
    case kDialogClose:
        userMenuOpen = 0;
        multiMenuOpen = 0;
        singleMenuOpen = 0;
        menuUserAnimation = NULL;
        menuMultiAnimation = NULL;
        menuSingleAnimation = NULL;
        break;
    }
}

int MainDlg::Tick(float frameTime)
{
    if (singleMenuOpen) {
        FindControl("ScreenOverCtl", 0)->RequestRedraw();
        if (singleMenuOpen && !menuSingleAnimation->transitionState && movieRestartPending) {
            if (movieRestartTime < 4.0f) {
                movieRestartTime = LpGame->frameTime + movieRestartTime;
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

void MainDlg::FillProfileList()
{
    char name[260];
    UIListBox* list = static_cast<UIListBox*>(FindControl("LstProfiles", 0));
    list->RemoveAllRows();
    LpGame->profileDirectory->SetDirectory("ui\\profile");
    LpGame->profileDirectory->SetPattern("*", 0);
    LpGame->profileDirectory->Scan();
    LpGame->profileDirectory->CurrentName(name);
    if (name[0])
        list->AddRow(name, 0, 0);
    while (LpGame->profileDirectory->NextName(name)) {
        if (name[0])
            list->AddRow(name, 0, 0);
    }
    list->Sort(1);
    list->SetRowTextColor(0xfeb97a, -1);
    list->SelectRowByText(LpGame->mode.profileName);
    list->SetSelectColor(0xffffff);
    list->SetSelectBoxColor(0xfeb97a);
}

void MainDlg::ShowCurrentProfile()
{
    char label[128];
    char text[128];
    UIControl* control = FindControl("TxtCurrentProfile", 12);
    LpGame->LoadResourceString(0x1466, label, 128);
    sprintf(text, "%s %s", label, LpGame->mode.profileName);
    control->SetText(text);
}

void SetStatsButtonResources(DialogEvent* event, int resource1, int resource2, int resource3,
                             int resource4)
{
    UIControl* button;
    if (resource1) {
        button = event->dialog->FindControl("ButStats1", 0);
        button->SetTextFromResource(LpGame->resourceInstance, resource1);
    }
    if (resource2) {
        button = event->dialog->FindControl("ButStats2", 0);
        button->SetTextFromResource(LpGame->resourceInstance, resource2);
    }
    if (resource3) {
        button = event->dialog->FindControl("ButStats3", 0);
        button->SetTextFromResource(LpGame->resourceInstance, resource3);
    }
    if (resource4) {
        button = event->dialog->FindControl("ButStats4", 0);
        button->SetTextFromResource(LpGame->resourceInstance, resource4);
    }
}

void SetStatsButtonTexts(DialogEvent* event, const char* text1, const char* text2, const char* text3,
                         const char* text4)
{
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

void ClearStatsLists(DialogEvent* event)
{
    static_cast<UIListBox*>(event->dialog->FindControl("LstStats1", 0))->RemoveAllRows();
    static_cast<UIListBox*>(event->dialog->FindControl("LstStats2", 0))->RemoveAllRows();
    static_cast<UIListBox*>(event->dialog->FindControl("LstStats3", 0))->RemoveAllRows();
    static_cast<UIListBox*>(event->dialog->FindControl("LstStats4", 0))->RemoveAllRows();
}

void AddStatsRows(DialogEvent* event, const char* row1, const char* row2, const char* row3,
                  const char* row4)
{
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

void ChooseTCPMethodDlg::HandleEvent(DialogEvent* event)
{
    switch (event->kind) {
    case kDialogInit: {
        UIControl* control = FindControl("ButLeft", 1);
        control->SetTextFromResource(LpGame->resourceInstance, 0x13e7);
        control = FindControl("ButMiddle", 1);
        control->SetTextFromResource(LpGame->resourceInstance, 0x13e6);
        control = FindControl("ButRight", 1);
        control->SetTextFromResource(LpGame->resourceInstance, 0x13dc);
        control = FindControl("TitleText", 12);
        control->SetTextFromResource(LpGame->resourceInstance, 0x13e8);
        UIControl* prompt = FindControl("TxtPrompt", 12);
        prompt->wordWrap = 1;
        prompt->SetTextFromResource(LpGame->resourceInstance, 0x13fe);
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

void NewbieDlg::HandleEvent(DialogEvent* event)
{
    switch (event->kind) {
    case kDialogInit: {
        UIControl* control = FindControl("ButLeft", 1);
        control->Show(0, 1);
        control->keyBind = 0;
        FindControl("ButRight", 1)->Show(0, 1);
        control = FindControl("ButMiddle", 1);
        control->SetTextFromResource(LpGame->resourceInstance, 0x13e9);
        control->keyBind = 0x1c;
        control = FindControl("TitleText", 12);
        control->SetTextFromResource(LpGame->resourceInstance, 0x13ea);
        UIControl* prompt = FindControl("TxtPrompt", 12);
        prompt->wordWrap = 1;
        prompt->SetTextFromResource(LpGame->resourceInstance, 0x1400);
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

void NoDelCurProfileDlg::HandleEvent(DialogEvent* event)
{
    switch (event->kind) {
    case kDialogInit: {
        UIControl* control = FindControl("ButLeft", 1);
        control->Show(0, 1);
        control->keyBind = 0;
        FindControl("ButRight", 1)->Show(0, 1);
        control = FindControl("ButMiddle", 1);
        control->SetTextFromResource(LpGame->resourceInstance, 0x13e9);
        control->keyBind = 0x1c;
        control = FindControl("TitleText", 12);
        control->SetTextFromResource(LpGame->resourceInstance, 0x146d);
        UIControl* prompt = FindControl("TxtPrompt", 12);
        prompt->wordWrap = 1;
        prompt->SetTextFromResource(LpGame->resourceInstance, 0x146e);
        break;
    }
    case kDialogCommand:
        if (!_stricmp("ButMiddle", event->controlName))
            EndDialog(0);
        break;
    }
}

void SinglePlayerDlg::HandleEvent(DialogEvent* event)
{
    switch (event->kind) {
    case kDialogInit: {
        eventPage = NULL;
        bikeRiderPage = NULL;
        raceInfoPage = NULL;
        UIRadioButton* tab = static_cast<UIRadioButton*>(FindControl("EventTab", 4));
        tab->SetStateTextFromResource(0, LpGame->resourceInstance, 0x13e3);
        tab->SetStateTextFromResource(1, LpGame->resourceInstance, 0x13e3);
        tab->SetTextAlign(0x12);
        tab->SelectInGroup(0);
        tab = static_cast<UIRadioButton*>(FindControl("BikeRiderTab", 4));
        tab->SetStateTextFromResource(0, LpGame->resourceInstance, 0x13e4);
        tab->SetStateTextFromResource(1, LpGame->resourceInstance, 0x13e4);
        tab->SetTextAlign(0x12);
        tab = static_cast<UIRadioButton*>(FindControl("RaceInfoTab", 4));
        tab->SetStateTextFromResource(0, LpGame->resourceInstance, 0x13e5);
        tab->SetStateTextFromResource(1, LpGame->resourceInstance, 0x13e5);
        tab->SetTextAlign(0x12);
        memcpy(&LpGame->mode.raceSettings, &LpGame->mode.savedSettings,
               sizeof(LpGame->mode.savedSettings));
        memcpy(LpGame->mode.garageOptions, LpGame->mode.optionsBackup,
               sizeof(LpGame->mode.optionsBackup));
        memcpy(&LpGame->mode.racerChoice, &LpGame->mode.racerChoiceBackup,
               sizeof(LpGame->mode.racerChoiceBackup));
        LpGame->mode.difficulty = LpGame->mode.savedDifficulty;
        LpGame->mode.SelectSeries(LpGame->mode.raceSettings.eventType);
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
            memcpy(&LpGame->mode.savedSettings, &LpGame->mode.raceSettings,
                   sizeof(LpGame->mode.savedSettings));
            memcpy(LpGame->mode.optionsBackup, LpGame->mode.garageOptions,
                   sizeof(LpGame->mode.optionsBackup));
            memcpy(&LpGame->mode.racerChoiceBackup, &LpGame->mode.racerChoice,
                   sizeof(LpGame->mode.racerChoiceBackup));
            LpGame->mode.savedDifficulty = LpGame->mode.difficulty;
            LpGame->ui->OpenMenu(kMenuMain);
            event->dialog->EndDialog(0);
            event->handled = 1;
        } else if (!_stricmp("Start", event->controlName)) {
            if (eventPage)
                eventPage->UpdateBoundValues(1);
            if (LpGame->mode.raceSettings.series == -1) {
                ChoiceDlg* dialog = new(__FILE__, 1274) ChoiceDlg;
                guiManager->ShowDialog(dialog, 0, 4, NULL,
                                                  this, 0, NULL, 1);
                char text[1024];
                strcpy(text, "You must choose one of the following trial version tracks:\n"
                             "Stunt Event: Donner Pass, or\n"
                             "Nationals Race: A Voodoo Basin\n");
                dialog->SetTextsOrResources("Trial Version", 0, text, 0, NULL, 0, NULL, 0x13e9, NULL, 0);
                dialog->FindControl("TxtPrompt", 0)->wordWrap = 1;
            } else if (LpGame->mode.showNewbieDialog) {
                NewbieDlg* dialog = new(__FILE__, 1292) NewbieDlg;
                guiManager->ShowDialog(dialog, 0, 4, NULL,
                                                  this, 0, NULL, 1);
            } else {
                LpGame->ui->HideScene();
                LpGame->mode.raceSettings.multiplayerAiRacerCount = 0;
                if (eventPage)
                    eventPage->UpdateBoundValues(1);
                if (bikeRiderPage)
                    bikeRiderPage->UpdateBoundValues(1);
                if (raceInfoPage)
                    raceInfoPage->UpdateBoundValues(1);
                if (LpGame->mode.saveReplay && LpGame->mode.raceSettings.raceMode != kRaceModeGhostRace) {
                    LpGame->useReplayTape = 1;
                    LpGame->playingReplay = 0;
                } else {
                    LpGame->useReplayTape = 0;
                    LpGame->playingReplay = 0;
                }
                memcpy(&LpGame->mode.savedSettings, &LpGame->mode.raceSettings,
                       sizeof(LpGame->mode.savedSettings));
                memcpy(LpGame->mode.optionsBackup, LpGame->mode.garageOptions,
                       sizeof(LpGame->mode.optionsBackup));
                memcpy(&LpGame->mode.racerChoiceBackup, &LpGame->mode.racerChoice,
                       sizeof(LpGame->mode.racerChoiceBackup));
                LpGame->mode.savedDifficulty = LpGame->mode.difficulty;
                if (LpGame->mode.raceSettings.raceMode == kRaceModeGhostRace && LpGame->mode.ghostFile[0]) {
                    // The ghost's header holds the settings it was raced with.
                    memcpy(&LpGame->mode.raceSettings, &LpGame->ui->ghostHeader.raceSettings,
                           sizeof(LpGame->mode.savedSettings));
                } else {
                    LpGame->mode.ghostFile[0] = 0;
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
            guiManager->ShowDialog(dialog, 0, 2, NULL,
                                              this, 0, NULL, 1);
        } else if (!_stricmp("Joystick", event->controlName)) {
            OptionsDlg* dialog = new(__FILE__, 1350) OptionsDlg;
            guiManager->ShowDialog(dialog, 0, 2, NULL,
                                              this, 1, NULL, 1);
        } else if (!_stricmp("Help", event->controlName)) {
            LpGame->mode.OpenHelp("MCM2HELP", NULL);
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

void SinglePlayerDlg::OpenPage(int page)
{
    CameraRect area;
    area.left = 16;
    area.top = 41;
    area.right = 626;
    area.bottom = 396;
    if (eventPage && page != 0) {
        eventPage->Release();
        eventPage = NULL;
    }
    if (bikeRiderPage && page != 1) {
        bikeRiderPage->Release();
        bikeRiderPage = NULL;
    }
    if (raceInfoPage && page != 2) {
        raceInfoPage->Release();
        raceInfoPage = NULL;
    }
    switch (page) {
    case 0:
        if (!eventPage) {
            eventPage = new(__FILE__, 1401) SPEventDlg;
            LpGame->ui->gui->ShowDialog(eventPage, 0, 1, &area, this, 0, NULL, 1);
        }
        break;
    case 1:
        if (!bikeRiderPage) {
            bikeRiderPage = new(__FILE__, 1407) SPBikeRiderDlg;
            LpGame->ui->gui->ShowDialog(bikeRiderPage, 0, 1, &area, this, 0, NULL, 1);
        }
        break;
    case 2:
        if (!raceInfoPage) {
            raceInfoPage = new(__FILE__, 1413) SPRaceInfoDlg;
            LpGame->ui->gui->ShowDialog(raceInfoPage, 0, 1, &area, this, 0, NULL, 1);
        }
        break;
    }
}

void SPEventDlg::HandleEvent(DialogEvent* event)
{
    char text[128];
    switch (event->kind) {
    case kDialogInit: {
        RaceSettings* settings = &LpGame->mode.raceSettings;
        UIListBox* list = static_cast<UIDropDownList*>(FindControl("EventTypeDropDown", 6))->listPart;
        LpGame->LoadResourceString(0x13ed, text, 0x80);
        list->AddRow(text, kEventBaja, 0);
        LpGame->LoadResourceString(0x13ee, text, 0x80);
        list->AddRow(text, kEventStunt, 0);
        LpGame->LoadResourceString(0x13f0, text, 0x80);
        list->AddRow(text, kEventEnduro, 0);
        LpGame->LoadResourceString(0x13ef, text, 0x80);
        list->AddRow(text, kEventNationals, 0);
        LpGame->LoadResourceString(0x13f2, text, 0x80);
        list->AddRow(text, kEventSupercross, 0);
        list->SelectRowByData(settings->eventType);
        list = static_cast<UIDropDownList*>(FindControl("RaceModeDropDown", 6))->listPart;
        LpGame->LoadResourceString(0x13f3, text, 0x80);
        list->AddRow(text, kRaceModePractice, 0);
        LpGame->LoadResourceString(0x13f4, text, 0x80);
        list->AddRow(text, kRaceModeSingleEvent, 0);
        LpGame->LoadResourceString(0x13f5, text, 0x80);
        list->AddRow(text, kRaceModeTournament, 1);
        LpGame->LoadResourceString(0x13f6, text, 0x80);
        list->AddRow(text, kRaceModeGhostRace, 1);
        list->SelectRow(settings->raceMode);
        FindControl("OpponentsListBox", 0)->BindValue(&settings->aiRacerCount);
        FindControl("ChkRecordRace", 0)->Show(0, 1);
        FindControl("RadLODEasy", 0)->BindValue(&LpGame->mode.difficulty);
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
        ghostHeaders = NULL;
        ghostPathCount = 0;
        ghostPaths = NULL;
        if (LpGame->mode.raceSettings.raceMode == kRaceModeGhostRace)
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
            list->ReportClick(NULL);
        } else if (!_stricmp("TrackRight", event->controlName)) {
            UIListBox* list = static_cast<UIDropDownList*>(FindControl("DDLTextBox", 6))->listPart;
            int rows = list->rowCount;
            list->SelectRow((list->GetSelectedRow() + 1) % rows);
            list->ReportClick(NULL);
        } else if (!_stricmp("GhostLeft", event->controlName)) {
            UIListBox* list = static_cast<UIDropDownList*>(FindControl("DDLGhostRaces", 6))->listPart;
            int rows = list->rowCount;
            list->SelectRow((list->GetSelectedRow() + rows - 1) % rows);
            list->ReportClick(NULL);
        } else if (!_stricmp("GhostRight", event->controlName)) {
            UIListBox* list = static_cast<UIDropDownList*>(FindControl("DDLGhostRaces", 6))->listPart;
            int rows = list->rowCount;
            list->SelectRow((list->GetSelectedRow() + 1) % rows);
            list->ReportClick(NULL);
        } else if (!_stricmp("SeedLeft", event->controlName)) {
            char seed[32];
            UIEditBox* edit = static_cast<UIEditBox*>(FindControl("EditSeed", 0xb));
            edit->GetEditText(seed, 32);
            int value = atoi(seed) - 1;
            if (value < 0)
                value = 999;
            _itoa(value, seed, 10);
            edit->SetEditText(seed);
            guiUser->RequestFocus(edit, NULL, 0);
        } else if (!_stricmp("SeedRight", event->controlName)) {
            char seed[32];
            UIEditBox* edit = static_cast<UIEditBox*>(FindControl("EditSeed", 0xb));
            edit->GetEditText(seed, 32);
            int value = atoi(seed) + 1;
            if (value > 999)
                value = 0;
            _itoa(value, seed, 10);
            edit->SetEditText(seed);
            guiUser->RequestFocus(edit, NULL, 0);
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
                LpGame->mode.championshipInProgress = 0;
                LpGame->eventManager->racesRun = 0;
            }
            ShowRaceModeControls();
        } else if (!_stricmp("EventTypeDropDown", event->controlName)) {
            UpdateBoundValues(1);
            ApplyEventType();
            ShowRaceModeControls();
            ListGhosts();
        } else if (!_stricmp("DDLTextBox", event->controlName)) {
            ListGhosts();
            strcpy(LpGame->mode.trackNames[LpGame->mode.raceSettings.eventType],
                   static_cast<UIListBox*>(event->control)->GetRowText(-1));
        }
        break;
    }
}

// Shows the controls that apply to the chosen race mode.
void SPEventDlg::ShowRaceModeControls()
{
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
    RaceSettings& settings = LpGame->mode.raceSettings;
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
    races->SelectRowByData(LpGame->mode.raceSettings.races);
    if (settings.raceMode == kRaceModeTournament && LpGame->mode.championshipInProgress) {
        opponentsLeft->Show(0, 1);
        opponentsRight->Show(0, 1);
        opponents->SetEnabled(0);
        racesLeft->Show(0, 1);
        racesRight->Show(0, 1);
        racesLabel->SetTextFromResource(LpGame->resourceInstance, 0x92b);
        sprintf(text, "%d/%d", LpGame->eventManager->racesRun + 1,
                LpGame->mode.raceSettings.races + 1);
        races->RemoveAllRows();
        races->AddRow(text, 0, 0);
    } else {
        opponentsLeft->Show(1, 1);
        opponentsRight->Show(1, 1);
        opponents->SetEnabled(1);
        racesLeft->Show(1, 1);
        racesRight->Show(1, 1);
        racesLabel->SetTextFromResource(LpGame->resourceInstance, 0x92a);
    }
}

// Fills the race mode, opponent and lap lists for the chosen
// event type and lists its tracks.
void SPEventDlg::ApplyEventType()
{
    char label[64];
    char text[256];
    UIListBox* types = static_cast<UIDropDownList*>(FindControl("EventTypeDropDown", 6))->listPart;
    int type = types->GetRowData(-1);
    RaceSettings& settings = LpGame->mode.raceSettings;
    settings.eventType = type;
    LpGame->mode.SelectSeries(type);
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
        LpGame->LoadResourceString(0x13f6, label, 128);
        modes->AddRow(label, kRaceModeGhostRace, 1);
    }
    UIControl* lapsLabel = FindControl("LapsLabel", 0xc);
    UIListBox* opponents = static_cast<UIListBox*>(FindControl("OpponentsListBox", 3));
    UIListBox* laps = static_cast<UIListBox*>(FindControl("LapsListBox", 3));
    FindControl("RacesListBox", 3);
    lapsLabel->SetTextFromResource(LpGame->resourceInstance, 0x929);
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
    laps->SelectRowByData(LpGame->mode.raceSettings.lapCount);
    if (type == 0) {
        lapsLabel->SetTextFromResource(LpGame->resourceInstance, 0x92f);
        laps->RemoveAllRows();
        for (i = 2; i <= 5; i++) {
            sprintf(text, "%dm", i);
            laps->AddRow(text, i, 0);
        }
        laps->SelectRowByData((int)LpGame->mode.raceSettings.timeLimitMinutes);
    }
    if (settings.eventType == kEventStunt) {
        LpGame->mode.SelectSeries(0);
        FillTrackList(1, "PictureBox", "DDLTextBox", NULL, this, 0);
        LpGame->mode.SelectSeries(5);
        FillTrackList(1, "PictureBox", "DDLTextBox", NULL, this, 1);
    } else {
        FillTrackList(1, "PictureBox", "DDLTextBox", NULL, this, 0);
    }
    UpdateBoundValues(0);
    LpGame->mode.SelectSeries(type);
    UIListBox* tracks = static_cast<UIDropDownList*>(FindControl("DDLTextBox", 6))->listPart;
    tracks->SelectRowByText(LpGame->mode.trackNames[type]);
}

void SPEventDlg::SyncValues(int apply)
{
    char seed[128];
    RaceSettings* settings = &LpGame->mode.raceSettings;
    if (apply) {
        if (settings->eventType != kEventStunt && settings->eventType != kEventTag)
            settings->lapCount = static_cast<UIListBox*>(FindControl("LapsListBox", 3))->GetRowData(-1);
        else
            settings->timeLimitMinutes = (float)static_cast<UIListBox*>(FindControl("LapsListBox", 3))->GetRowData(-1);
        if (!LpGame->mode.championshipInProgress)
            settings->races = static_cast<UIListBox*>(FindControl("RacesListBox", 3))->GetRowData(-1);
        settings->treeCollision = static_cast<UIMultiState*>(FindControl("ChkTreeCollision", 2))->GetSelectedState();
        strcpy(settings->trackName, "");
        UIListBox* list = static_cast<UIDropDownList*>(FindControl("DDLTextBox", 6))->listPart;
        int index = list->GetRowData(-1);
        {
            char* name = LpGame->ui->entries[index].fileName;
            int length = strlen(name);
            int count = min(0xff, length);
            strncpy(settings->trackName, name, count);
            settings->trackName[count] = 0;
        }
        LpGame->mode.SelectSeries(LpGame->ui->entries[index].series);
        settings->trackNumber = LpGame->ui->entries[index].scene;
        strcpy(LpGame->mode.trackNames[LpGame->mode.raceSettings.eventType], list->GetRowText(-1));
        LpGame->mode.trackIndices[LpGame->mode.raceSettings.eventType] = LpGame->mode.raceSettings.trackNumber;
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
            COPY_TEXT(LpGame->mode.ghostFile, ghostPaths[ghost], 0x104);
            // KrustyUI keeps the chosen ghost's header for the race.
            LpGame->ui->ghostHeader = ghostHeaders[ghost];
        } else {
            LpGame->mode.ghostFile[0] = 0;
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
        list->SelectRowByData(LpGame->mode.raceSettings.eventType);
        list = static_cast<UIDropDownList*>(FindControl("RaceModeDropDown", 6))->listPart;
        list->SelectRowByData(LpGame->mode.raceSettings.raceMode);
    }
}

void SPEventDlg::ListGhosts()
{
    char path[260];
    char label[128];
    WIN32_FIND_DATAA data;
    ForgetGhosts();
    UIListBox* list = static_cast<UIDropDownList*>(FindControl("DDLGhostRaces", 6))->listPart;
    list->RemoveAllRows();
    LpGame->LoadResourceString(0x14c7, label, 128);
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

int SPEventDlg::AddGhost(const char* path)
{
    char label[128];
    char text[128];
    int added = 0;
    KrustyVCRHeader header;
    FILE* file = fopen(path, "rb");
    if (file) {
        if (fread(&header, sizeof(header), 1, file)) {
            UIListBox* tracks = static_cast<UIDropDownList*>(FindControl("DDLTextBox", 6))->listPart;
            int row = tracks->GetRowData(-1);
            if (!_stricmp(header.raceSettings.trackName, LpGame->ui->entries[row].fileName) &&
                header.lengthSeconds > 0.0f &&
                LpGame->ui->entries[row].scene == header.raceSettings.trackNumber) {
                ghostHeaders = (KrustyVCRHeader*)ResizeDebugBlock(
                    ghostHeaders, (ghostHeaderCount + 1) * sizeof(KrustyVCRHeader));
                ghostHeaders[ghostHeaderCount] = header;
                ghostHeaderCount++;
                ghostPaths = (char**)ResizeDebugBlock(ghostPaths, (ghostPathCount + 1) * sizeof(char*));
                ghostPaths[ghostPathCount] = (char*)DebugMalloc(strlen(path) + 1, __FILE__, 1986);
                strcpy(ghostPaths[ghostPathCount], path);
                ghostPathCount++;
                UIListBox* list = static_cast<UIDropDownList*>(FindControl("DDLGhostRaces", 6))->listPart;
                LpGame->LoadResourceString(0x14c8, label, 128);
                sprintf(text, "%s: %s", label, header.description);
                list->AddRow(text, ghostHeaderCount - 1, 0);
                added = 1;
            }
        }
        fclose(file);
    }
    return added;
}

void SPEventDlg::ForgetGhosts()
{
    if (ghostHeaders)
        DebugFree(ghostHeaders, __FILE__, 2009);
    if (ghostPaths) {
        for (int i = 0; i < ghostPathCount; i++)
            DebugFree(ghostPaths[i], __FILE__, 2013);
        DebugFree(ghostPaths, __FILE__, 2015);
    }
    ghostHeaders = NULL;
    ghostPaths = NULL;
    ghostPathCount = 0;
    ghostHeaderCount = 0;
}

void SPBikeRiderDlg::HandleEvent(DialogEvent* event)
{
    char plate[12];
    char typed[12];
    switch (event->kind) {
    case kDialogInit: {
        previewDragged = 0;
        static_cast<UIMultiState*>(FindControl("ChkAutoRotate", 2))->SetCurrentState(1);
        LpGame->mode.showNewbieDialog = 0;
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
        LpGame->ui->ShowScene(this);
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
        *target = LpGame->ui->garageFocus;
        viewTarget.y += 3.0f;
        LpGame->ui->garageCamera->SetFrame(eye, NULL, NULL, NULL, &fov);
        LpGame->ui->garageCamera->LookAt(*target);
        LpGame->ui->garageCamera->SetViewport(
            previewArea.left, previewArea.top, previewArea.right - previewArea.left,
            previewArea.bottom - previewArea.top);
        viewDistance = VectorLength(VectorDifference(*eye, LpGame->ui->garageFocus));
        ApplyChosenRider();
        ApplyChosenBike();
        PaintPlateNumber(LpGame->mode.plateNumber);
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
            list->ReportClick(NULL);
        } else if (!_stricmp("BikeRight", event->controlName)) {
            UIListBox* list = static_cast<UIDropDownList*>(FindControl("DDLBikes", 6))->listPart;
            int rows = list->rowCount;
            list->SelectRow((list->GetSelectedRow() + 1) % rows);
            list->ReportClick(NULL);
        } else if (!_stricmp("RiderLeft", event->controlName)) {
            UIListBox* list = static_cast<UIDropDownList*>(FindControl("DDLRiders", 6))->listPart;
            int rows = list->rowCount;
            list->SelectRow((list->GetSelectedRow() + rows - 1) % rows);
            list->ReportClick(NULL);
        } else if (!_stricmp("RiderRight", event->controlName)) {
            UIListBox* list = static_cast<UIDropDownList*>(FindControl("DDLRiders", 6))->listPart;
            int rows = list->rowCount;
            list->SelectRow((list->GetSelectedRow() + 1) % rows);
            list->ReportClick(NULL);
        } else if (!_stricmp("ChkAutoRotate", event->controlName)) {
            previewDragged = !static_cast<UIMultiState*>(FindControl("ChkAutoRotate", 2))->GetSelectedState();
        } else if (!_stricmp("ButWrench", event->controlName)) {
            OptionsDlg* dialog = new(__FILE__, 2135) OptionsDlg;
            guiManager->ShowDialog(dialog, 0, 2, NULL, parentDialog, 2, NULL, 1);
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
            LpGame->mode.plateNumber = number;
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
                LpGame->mode.plateNumber = number;
            }
        }
        break;
    case kDialogClose:
        LpGame->ui->HideScene();
        if (dialogBackground)
            dialogBackground->ReleaseRegion(previewRegion);
        ((RenderTarget*)renderContext)->SetCamera(NULL);
        break;
    }
}

void SPBikeRiderDlg::FillBikeRiderLists()
{
    int bike = 0;
    int rider = 0;
    char text[0x80];
    SPBikeRiderDlg* self = this;
    UIListBox* list = static_cast<UIDropDownList*>(FindControl("DDLBikes", 6))->listPart;
    list->RemoveAllRows();
    for (int i = 0; i < LpGame->ui->bikeCount; i++) {
        if (!LpGame->ui->bikes[i].engineSizeSelectable) {
            int kind = LpGame->ui->manufacturers[LpGame->ui->bikes[i].manufacturer].availability;
            if (kind != 2 && kind != 3 && (kind != 10 || !(LpGame->mode.bikeUnlockFlags & 1)))
                continue;
        }
        KrustyUIBikeRecord* entry = &LpGame->ui->bikes[i];
        KrustyUIModelRecord* model = &LpGame->ui->manufacturers[entry->manufacturer];
        sprintf(text, "%s %s", model->displayName, entry->displayName);
        list->AddRow(text, i, 0);
        if (LpGame->mode.racerChoice.bikeIndex == i)
            bike = i;
    }
    if (bike)
        list->SelectRowByData(bike);
    else
        list->SelectRow(0);
    list->Sort(1);
    list = static_cast<UIDropDownList*>(self->FindControl("DDLRiders", 6))->listPart;
    list->RemoveAllRows();
    for (int j = 0; j < LpGame->ui->riderCount; j++) {
        KrustyUIModelRecord* model = &LpGame->ui->riders[j];
        if (model->availability == 2 || model->availability == 3 || model->uiModel) {
            list->AddRow(model->displayName, j, 0);
            if (!strcmp(LpGame->ui->riders[j].modelFile,
                        LpGame->mode.racerChoice.riderName))
                rider = j;
        }
    }
    list->SelectRowByData(rider);
}

void SPBikeRiderDlg::PaintPlateNumber(int number)
{
    BikeNumberPainter painter(LpGame->textureContext);
    for (int i = 0; i < LpGame->ui->manufacturerCount; i++)
        painter.PaintNumber(
            reinterpret_cast<D3DIMSoultreeObject*>(LpGame->ui->manufacturers[i].uiModel->modelNode), number);
}

// A click inside the bike preview (inset by 50 and 30 pixels)
// starts dragging it and turns automatic rotation off.
int SPBikeRiderDlg::OnControlPress(ControlEvent* event, InputButtonState* entry)
{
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

int SPBikeRiderDlg::OnControlRelease(ControlEvent* event, InputButtonState* entry)
{
    if (event->kind == 1 && event->control == 0)
        previewDragging = 0;
    return UIDialog::OnControlRelease(event, entry);
}

// Hides the garage scene as the dialog goes.
//! order: an identical-code fold with PCCentralBikeRiderDlg's, so its place is unknown -> ORIGINAL_UNITS.md#definition-order
void SPBikeRiderDlg::MarkPendingRelease()
{
    LpGame->ui->HideScene();
    UIDialog::MarkPendingRelease();
}

// Turns the bike view (dragged with the pointer, else slowly by
// itself), animates the previews and now and then plays a rider idle motion.
//! codegen: the (float) casts on the rotation angles -> DIALOGPROCS.md#spbikeriderdlgtick
int SPBikeRiderDlg::Tick(float frameTime)
{
    if (dialogBackground)
        dialogBackground->MarkAllDirty();
    Vector3 offset;
    Vector3 turned;
    GUIInputDevice* pointer = guiUser->pointerDevice;
    if (pointer && previewDragged && previewDragging) {
        float dx = (float)(pointer->pointerPosition.x - guiUser->pointerX);
        viewEye.y += (pointer->pointerPosition.y - guiUser->pointerY) * 0.1f;
        viewEye.y = __max(1.0f, __min(viewEye.y, 10.0f));
        offset = VectorDifference(viewEye, LpGame->ui->garageFocus);
        // pi/200 radians per pointer pixel.
        D3DRMVectorRotate(&turned, &offset, (Vector3*)&kVec3YAxis, (float)(dx * 0.015707964f));
        float distance = viewDistance;
        turned *= distance;
        viewEye = VectorSum(turned, LpGame->ui->garageFocus);
        LpGame->ui->garageCamera->SetFrame(&viewEye, NULL, NULL, NULL, NULL);
        LpGame->ui->garageCamera->LookAt(viewTarget);
        previewDragged = 1;
        static_cast<UIMultiState*>(FindControl("ChkAutoRotate", 2))->SetCurrentState(0);
    } else if (!previewDragged) {
        // Auto rotation: pi/8 radians per second.
        offset = VectorDifference(viewEye, LpGame->ui->garageFocus);
        D3DRMVectorRotate(&turned, &offset, (Vector3*)&kVec3YAxis, (float)(frameTime * 0.39269909f));
        turned *= viewDistance;
        viewEye = VectorSum(turned, LpGame->ui->garageFocus);
        LpGame->ui->garageCamera->SetFrame(&viewEye, NULL, NULL, NULL, NULL);
        LpGame->ui->garageCamera->LookAt(viewTarget);
    }
    LpGame->ui->riderPreview->AdvanceMotionInterpolated(frameTime, 0, NULL);
    LpGame->ui->garageCharacter->AdvanceMotionInterpolated(frameTime, 0, NULL);
    if (idleMotionPlaying && rand() % 200 == 1) {
        UIListBox* bikes = static_cast<UIDropDownList*>(FindControl("DDLBikes", 6))->listPart;
        bikes->GetRowData(-1);
        switch (rand() % 3) {
        case 0:
            LpGame->ui->riderPreview->SetMotionByName("LookLeftR");
            break;
        case 1:
            LpGame->ui->riderPreview->SetMotionByName("LookRightR");
            break;
        case 2:
            LpGame->ui->riderPreview->SetMotionByName("StretchR");
            break;
        }
        idleMotionPlaying = 0;
    }
    if (!idleMotionPlaying && LpGame->ui->riderPreview->motionStopped) {
        UIListBox* bikes = static_cast<UIDropDownList*>(FindControl("DDLBikes", 6))->listPart;
        bikes->GetRowData(-1);
        LpGame->ui->riderPreview->SetMotionByName("WaitR");
        idleMotionPlaying = 1;
    }
    if (dialogBackground)
        dialogBackground->SetRegionRect(previewRegion, &previewArea);
    return UIDialog::Tick(frameTime);
}

int SPBikeRiderDlg::RenderPre3D()
{
    int result = UIDialog::RenderPre3D();
    if (dialogBackground)
        dialogBackground->ReleaseDc();
    if (bikeChanged) {
        UIListBox* list = static_cast<UIDropDownList*>(FindControl("DDLBikes", 6))->listPart;
        KrustyUI* ui = LpGame->ui;
        KrustyUIBikeRecord* bike = &ui->bikes[list->GetRowData(-1)];
        reinterpret_cast<D3DIMSoultreeObject*>(ui->manufacturers[bike->manufacturer].uiModel->modelNode)
            ->ReplaceMaterialTexture(0, bike->texture, reinterpret_cast<TextureContext*>(&LpGame->textureContext));
        bikeChanged = 0;
    }
    if (riderChanged) {
        UIListBox* list = static_cast<UIDropDownList*>(FindControl("DDLRiders", 6))->listPart;
        KrustyUI* ui = LpGame->ui;
        KrustyUIModelRecord* rider = &ui->riders[list->GetRowData(-1)];
        reinterpret_cast<D3DIMSoultreeObject*>(ui->riderPreview->modelNode)
            ->ReplaceMaterialTexture(0, rider->modelFile, reinterpret_cast<TextureContext*>(&LpGame->textureContext));
        riderChanged = 0;
    }
    return result;
}

void SPBikeRiderDlg::ApplyChosenRider()
{
    riderChanged = 1;
}

// Shows the chosen bike and loads its class's garage defaults.
void SPBikeRiderDlg::ApplyChosenBike()
{
    char text[12];
    UIListBox* bikes = static_cast<UIDropDownList*>(FindControl("DDLBikes", 6))->listPart;
    KrustyUI* ui = LpGame->ui;
    KrustyUIBikeRecord* bike = &ui->bikes[bikes->GetRowData(-1)];
    KrustyUIModelRecord* model = &ui->manufacturers[bike->manufacturer];
    int i;
    // TrackGame's KrustyUI is read again after each model is hidden.
    for (i = 0; i < ui->manufacturerCount; i++) {
        ui->manufacturers[i].uiModel->Disable();
        ui = LpGame->ui;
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
    LpGame->mode.racerChoice.bikeIndex = bikes->GetRowData(-1);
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
            LpGame->ui->bikes[row].engineSize;
        UNKNOWN_GARAGE_SETTINGS->fourStroke =
            LpGame->ui->bikes[row].fourStroke;
        int current = BikeClassOf(UNKNOWN_GARAGE_SETTINGS->engineSize);
        if (current != previous)
            UNKNOWN_APPLY_BIKE_CLASS(current, i);
    }
    UIEditBox* plate = static_cast<UIEditBox*>(FindControl("EditPlateNumber", 0xb));
    _itoa(LpGame->mode.plateNumber, text, 10);
    plate->SetEditText(text);
}

void SPBikeRiderDlg::SyncValues(int apply)
{
    if (!apply)
        return;
    strcpy(LpGame->mode.racerChoice.bikeModel, "");
    UIListBox* list = static_cast<UIDropDownList*>(FindControl("DDLBikes", 6))->listPart;
    int bike = list->GetRowData(-1);
    {
        KrustyUIBikeRecord* bikes = LpGame->ui->bikes;
        char* name = LpGame->ui->manufacturers[bikes[bike].manufacturer].modelFile;
        int length = strlen(name);
        int count = min(0x3f, length);
        strncpy(LpGame->mode.racerChoice.bikeModel, name, count);
        LpGame->mode.racerChoice.bikeModel[count] = 0;
    }
    {
        char* name = LpGame->ui->bikes[bike].texture;
        int length = strlen(name);
        int count = min(0x3f, length);
        strncpy(LpGame->mode.racerChoice.bikeName, name, count);
        LpGame->mode.racerChoice.bikeName[count] = 0;
    }
    {
        int length = strlen("");
        int count = min(0x3f, length);
        strncpy(LpGame->mode.racerChoice.riderName, "", count);
        LpGame->mode.racerChoice.riderName[count] = 0;
    }
    list = static_cast<UIDropDownList*>(FindControl("DDLRiders", 6))->listPart;
    int rider = list->GetRowData(-1);
    {
        char* name = LpGame->ui->riders[rider].modelFile;
        int length = strlen(name);
        int count = min(0x3f, length);
        strncpy(LpGame->mode.racerChoice.riderName, name, count);
        LpGame->mode.racerChoice.riderName[count] = 0;
    }
    LpGame->mode.SaveProfile();
}

// Fills the result lists (by event type) when the page opens;
// "ButViewReplay" plays the last race's tape.
//! codegen: the race-time loop declares `time` and `best` in its body -> DIALOGPROCS.md#spraceinfodlghandleevent
void SPRaceInfoDlg::HandleEvent(DialogEvent* event)
{
    char position[128];
    char score[128];
    char points[128];
    char title[128];
    char suffix[128];
    char label[128];
    switch (event->kind) {
    case kDialogInit: {
        if (LpGame->ui->replayAvailable)
            FindControl("ButViewReplay", 1)->Show(1, 1);
        else
            FindControl("ButViewReplay", 1)->Show(0, 1);
        if (LpGame->mode.raceSettings.raceMode == kRaceModeTournament) {
            UIControl* text = FindControl("TitleText", 0xc);
            LpGame->LoadResourceString(0x93b, position, 0x80);
            sprintf(title, "%s (%d/%d)", position, LpGame->eventManager->racesRun,
                    LpGame->mode.raceSettings.races + 1);
            text->SetText(title);
            if (LpGame->eventManager->racesRun > LpGame->mode.raceSettings.races) {
                text->SetTextFromResource(LpGame->resourceInstance, 0x93a);
                LpGame->mode.championshipInProgress = 0;
                LpGame->ui->currentMenu = 0x10e;
            }
        }
        UIControl* first = FindControl("LstStats1", 0);
        RequestHover(first, 0, 0);
        ClearStatsLists(event);
        int i;
        UIListBox* list;
        switch (LpGame->mode.raceSettings.eventType) {
        case kEventBaja:
        case kEventNationals:
        case kEventSupercross:
        case kEventEnduro: {
            if (LpGame->mode.raceSettings.raceMode == kRaceModeTournament)
                SetStatsButtonResources(event, 0x934, 0x935, 0, 0x938);
            else
                SetStatsButtonResources(event, 0x934, 0x935, 0, 0);
            LpGame->LoadResourceString(0x936, label, 0x80);
            LpGame->LoadResourceString(0x13b8, suffix, 0x80);
            sprintf(title, "%s (%s)", label, suffix);
            UIControl* button = FindControl("ButStats3", 0);
            button->SetText(title);
            for (i = 0; i < LpGame->eventManager->resultCount; i++) {
                char time[128];
                char best[128];
                sprintf(position, "%d", LpGame->eventManager->results[i].position);
                FormatLapTime(time, LpGame->eventManager->results[i].fastestLap);
                if (LpGame->eventManager->results[i].finished)
                    FormatLapTime(best, LpGame->eventManager->results[i].totalRunningTime);
                else
                    LpGame->LoadResourceString(0xff0, best, 0x80);
                sprintf(score, "%s (%s)", time, best);
                if (LpGame->mode.raceSettings.raceMode == kRaceModeTournament) {
                    sprintf(points, "%d", LpGame->eventManager->results[i].points);
                    AddStatsRows(event, LpGame->eventManager->results[i].name, position,
                                 score, points);
                } else {
                    AddStatsRows(event, LpGame->eventManager->results[i].name, position,
                                 score, NULL);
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
            if (LpGame->mode.raceSettings.raceMode == kRaceModeTournament)
                SetStatsButtonResources(event, 0x934, 0, 0x937, 0x938);
            else
                SetStatsButtonResources(event, 0x934, 0, 0x937, 0);
            for (i = 0; i < LpGame->eventManager->resultCount; i++) {
                sprintf(position, "%d", (int)LpGame->eventManager->results[i].score);
                if (LpGame->mode.raceSettings.raceMode == kRaceModeTournament) {
                    sprintf(score, "%d", LpGame->eventManager->results[i].points);
                    AddStatsRows(event, LpGame->eventManager->results[i].name, NULL, position, score);
                } else {
                    AddStatsRows(event, LpGame->eventManager->results[i].name, NULL, position, NULL);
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
                LpGame->mode.raceSettings = header.raceSettings;
                LpGame->mode.SelectSeries(LpGame->mode.raceSettings.eventType);
                LpGame->playingReplay = 1;
                LpGame->useReplayTape = 1;
                UNKNOWN_GARAGE_SETTINGS->engineSize = header.racers[0].engineSize;
                UNKNOWN_GARAGE_SETTINGS->fourStroke = header.racers[0].fourStroke;
                COPY_TEXT(LpGame->mode.replayFile, "VCRtape.dat", 0x104);
                LeaveMenusForRace();
                parentDialog->MarkPendingRelease();
            } else {
                event->control->Show(0, 1);
            }
        }
        break;
    }
}

LoadSupercrossDlg::LoadSupercrossDlg(int flags) : LoadingDlg(flags)
{
    strcpy(resourceName, "LoadSX.dtm");
}

LoadEnduroDlg::LoadEnduroDlg(int flags) : LoadingDlg(flags)
{
    strcpy(resourceName, "LoadEnd.dtm");
}

LoadQuarryDlg::LoadQuarryDlg(int flags) : LoadingDlg(flags)
{
    strcpy(resourceName, "LoadQuar.dtm");
}

LoadNationalsDlg::LoadNationalsDlg(int flags) : LoadingDlg(flags)
{
    strcpy(resourceName, "LoadNat.dtm");
}

LoadTagDlg::LoadTagDlg(int flags) : LoadingDlg(flags)
{
    strcpy(resourceName, "LoadTag.dtm");
}

LoadBajaDlg::LoadBajaDlg(int flags) : LoadingDlg(flags)
{
    strcpy(resourceName, "LoadBaja.dtm");
}

void LoadingDlg::HandleEvent(DialogEvent* event)
{
    switch (event->kind) {
    case kDialogTimer:
        if (LpGame->LpNetworkInterface) {
            if (g_LoadingTimerTicks >= 10) {
                LpGame->mode.field_0x6a4 = 0;
                event->dialog->EndDialog(0);
                event->handled = 1;
                LpGame->eventManager->EnableRaceObjects();
            }
            g_LoadingTimerTicks++;
        } else {
            if (g_LoadingTimerTicks >= 10) {
                event->dialog->EndDialog(0);
                event->handled = 1;
                LpGame->StopCDAudio();
                LpGame->ResetClock();
                LpGame->eventManager->FindRaceView()->ResetStartCountdown();
                if (LpGame->quarryEvent)
                    reinterpret_cast<BaseQuarryEvent*>(LpGame->quarryEvent)->ResetClock();
                if (LpGame->tagEvent)
                    reinterpret_cast<BaseQuarryEvent*>(LpGame->tagEvent)->ResetClock();
                LpGame->eventManager->EnableRaceObjects();
            }
            g_LoadingTimerTicks++;
        }
        break;
    case kDialogClose:
        RemoveTimers(0);
        guiManager->ShowCursors(0);
        LpGame->ui->progressDialog = NULL;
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
        LpGame->ui->progressDialog = this;
        LpGame->ui->HideCursors();
        g_LoadingEventLoaded = 0;
        LpGame->mode.SaveProfile();
        if (LpGame->LpNetworkInterface)
            LpGame->LpNetworkInterface->StartKeepAlive(
                LpGame->eventManager->keepAliveTimeout,
                LpGame->eventManager->keepAliveInterval);
        g_LoadingTimerTicks = 0;
        g_UnknownGlobal59ae88 = 0;
        framesShown = 0;
        break;
    }
    }
}

int LoadingDlg::Tick(float frameTime)
{
    if (framesShown == 2 && !g_LoadingEventLoaded) {
        if (!LpGame->eventManager->LoadEvent()) {
            EndDialog(0);
            if (LpGame->LpNetworkInterface) {
                LoadFailedMessage message;
                message.playerId = LpGame->LpNetworkInterface->localPlayer;
                LpGame->LpNetworkInterface->Send(kNetPlayerTimedOut, &message, sizeof(message),
                                                                        message.playerId, 0);
                EndNetworkGame();
            }
            LpGame->ui->ShowCursors();
            LpGame->ui->OpenMenu(kMenuMain);
            return 1;
        }
        if (LpGame->LpNetworkInterface) {
            for (int i = 0; i < LpGame->mode.racerCount; i++)
                LpGame->mode.racers[i].ClearLeft();
        }
        g_LoadingEventLoaded = 1;
        AddTimer(0, 100, 0);
    }
    framesShown++;
    return UIDialog::Tick(frameTime);
}

void FormatDecimal(int value, char* text)
{
    _itoa(value, text, 10);
}

// Fills the result lists (by event type) when the page opens.
//! codegen: the race-time loop declares `time` and `best` in the block of racers still in the race -> DIALOGPROCS.md#mpraceinfodlghandleevent
void MPRaceInfoDlg::HandleEvent(DialogEvent* event)
{
    char position[128];
    char score[128];
    char points[128];
    char title[128];
    char suffix[128];
    char label[128];
    if (event->kind != kDialogInit)
        return;
    if (LpGame->mode.raceSettings.raceMode == kRaceModeTournament) {
        UIControl* text = FindControl("TitleText", 0xc);
        LpGame->LoadResourceString(0x93b, position, 0x80);
        sprintf(title, "%s (%d/%d)", position, LpGame->eventManager->racesRun,
                LpGame->mode.raceSettings.races + 1);
        text->SetText(title);
        if (LpGame->eventManager->racesRun > LpGame->mode.raceSettings.races) {
            text->SetTextFromResource(LpGame->resourceInstance, 0x93a);
            LpGame->mode.championshipInProgress = 0;
            LpGame->ui->currentMenu = 0x10e;
        }
    }
    UIControl* first = FindControl("LstStats1", 0);
    RequestHover(first, 0, 0);
    ClearStatsLists(event);
    int i;
    UIListBox* list;
    switch (LpGame->mode.raceSettings.eventType) {
    case kEventBaja:
    case kEventNationals:
    case kEventSupercross:
    case kEventEnduro: {
        if (LpGame->mode.raceSettings.raceMode == kRaceModeTournament)
            SetStatsButtonResources(event, 0x934, 0x935, 0, 0x938);
        else
            SetStatsButtonResources(event, 0x934, 0x935, 0, 0);
        LpGame->LoadResourceString(0x936, label, 0x80);
        LpGame->LoadResourceString(0x13b8, suffix, 0x80);
        sprintf(title, "%s (%s)", label, suffix);
        UIControl* button = FindControl("ButStats3", 0);
        button->SetText(title);
        for (i = 0; i < LpGame->eventManager->resultCount; i++) {
            if (!LpGame->eventManager->results[i].outOfRace) {
                char time[128];
                char best[128];
                sprintf(position, "%d", LpGame->eventManager->results[i].position);
                FormatLapTime(time, LpGame->eventManager->results[i].fastestLap);
                if (LpGame->eventManager->results[i].finished)
                    FormatLapTime(best, LpGame->eventManager->results[i].totalRunningTime);
                else
                    LpGame->LoadResourceString(0xff0, best, 0x80);
                sprintf(score, "%s (%s)", time, best);
                if (LpGame->mode.raceSettings.raceMode == kRaceModeTournament) {
                    sprintf(points, "%d", LpGame->eventManager->results[i].points);
                    AddStatsRows(event, LpGame->eventManager->results[i].name, position, score,
                                 points);
                } else {
                    AddStatsRows(event, LpGame->eventManager->results[i].name, position, score, NULL);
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
        if (LpGame->mode.raceSettings.raceMode == kRaceModeTournament)
            SetStatsButtonResources(event, 0x934, 0, 0x937, 0x938);
        else
            SetStatsButtonResources(event, 0x934, 0, 0x937, 0);
        for (i = 0; i < LpGame->eventManager->resultCount; i++) {
            if (!LpGame->eventManager->results[i].outOfRace) {
                sprintf(position, "%d", (int)LpGame->eventManager->results[i].score);
                if (LpGame->mode.raceSettings.raceMode == kRaceModeTournament) {
                    sprintf(score, "%d", LpGame->eventManager->results[i].points);
                    AddStatsRows(event, LpGame->eventManager->results[i].name, NULL, position, score);
                } else {
                    AddStatsRows(event, LpGame->eventManager->results[i].name, NULL, position, NULL);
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
        if (LpGame->mode.raceSettings.stuntMode) {
            if (LpGame->mode.raceSettings.raceMode == kRaceModeTournament)
            SetStatsButtonResources(event, 0x934, 0, 0x937, 0x938);
        else
            SetStatsButtonResources(event, 0x934, 0, 0x937, 0);
            for (i = 0; i < LpGame->eventManager->resultCount; i++) {
                if (!LpGame->eventManager->results[i].outOfRace) {
                    sprintf(position, "%d", (int)LpGame->eventManager->results[i].score);
                    if (LpGame->mode.raceSettings.raceMode == kRaceModeTournament) {
                        sprintf(score, "%d", LpGame->eventManager->results[i].points);
                        AddStatsRows(event, LpGame->eventManager->results[i].name, NULL, position, score);
                    } else {
                        AddStatsRows(event, LpGame->eventManager->results[i].name, NULL, position, NULL);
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
            if (LpGame->mode.raceSettings.raceMode == kRaceModeTournament) {
                SetStatsButtonResources(event, 0x934, 0x939, 0x938, 0);
            } else {
                LpGame->LoadResourceString(0x934, position, 0x80);
                LpGame->LoadResourceString(0x935, score, 0x80);
                LpGame->LoadResourceString(0x939, points, 0x80);
                LpGame->LoadResourceString(0x142b, title, 0x80);
                SetStatsButtonTexts(event, position, score, points, title);
            }
            for (i = 0; i < LpGame->eventManager->resultCount; i++) {
                if (!LpGame->eventManager->results[i].outOfRace) {
                    sprintf(position, "%d", LpGame->eventManager->results[i].position);
                    FormatLapTime(score, LpGame->eventManager->results[i].totalTagRun);
                    FormatLapTime(points, LpGame->eventManager->results[i].bestTagRun);
                    if (LpGame->mode.raceSettings.raceMode == kRaceModeTournament) {
                        sprintf(points, "%d", LpGame->eventManager->results[i].points);
                        AddStatsRows(event, LpGame->eventManager->results[i].name, position, score,
                                     points);
                    } else {
                        AddStatsRows(event, LpGame->eventManager->results[i].name, position, score,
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

void CreateProfile(DialogEvent* event)
{
    char name[128];
    char preset[260];
    char control[260];
    UIEditBox* edit = static_cast<UIEditBox*>(event->dialog->FindControl("EditBox", 0));
    edit->GetEditText(name, 16);
    if (!strcmp(name, ""))
        return;
    if (LpGame->profileDirectory->Contains(name)) {
        ProfileExistsDlg* dialog = new(__FILE__, 3416) ProfileExistsDlg;
        LpGame->ui->gui->ShowDialog(dialog, 0, 4, NULL, event->dialog,
                                                                     (int)name, NULL, 1);
        return;
    }
    sprintf(preset, "%s\\%s", "ui\\profile", name);
    if (!CreateDirectoryA(preset, NULL))
        return;
    LpGame->mode.ResetDefaults();
    COPY_TEXT(LpGame->mode.profileName, name, 16);
    LpGame->mode.showNewbieDialog = 1;
    for (int i = 0; i < LpGame->ui->bikeCount; i++) {
        if (LpGame->ui->bikes[i].engineSize == 250) {
            LpGame->mode.racerChoice.bikeIndex = i;
            LpGame->mode.racerChoice.modelIndex =
                LpGame->ui->bikes[i].manufacturer;
            strcpy(LpGame->mode.racerChoice.bikeModel,
                   LpGame->ui->manufacturers
                       [LpGame->ui->bikes[i].manufacturer].modelFile);
            strcpy(LpGame->mode.racerChoice.bikeName,
                   LpGame->ui->bikes[i].texture);
            break;
        }
    }
    strcpy(LpGame->mode.racerChoice.riderName,
           LpGame->ui->riders[0].modelFile);
    memcpy(LpGame->mode.multiplayerRacerChoice, &LpGame->mode.racerChoice,
           sizeof(LpGame->mode.multiplayerRacerChoice));
    memcpy(&LpGame->mode.racerChoiceBackup, LpGame->mode.multiplayerRacerChoice,
           sizeof(LpGame->mode.racerChoiceBackup));
    for (int type = 0; type < 6; type++) {
        LpGame->mode.trackNames[type][0] = 0;
        LpGame->mode.trackIndices[type] = 0;
    }
    strcpy(LpGame->mode.playerName, "");
    strcpy(LpGame->mode.raceSettings.trackName, "");
    LpGame->mode.raceSettings.eventType = kEventStunt;
    LpGame->mode.raceSettings.trackNumber = 0;
    LpGame->mode.raceSettings.series = 0;
    sprintf(preset, "%s\\%s", "ui", "preset.ctl");
    sprintf(control, "%s\\%s\\%s", "ui\\profile", name, "control.ctl");
    CopyFileA(preset, control, FALSE);
    LpGame->mode.LoadControllerChoice();
    LpGame->profileDirectory->Scan();
    LpGame->mode.SaveProfile();
    LpGame->controlSetup->ApplyDevice(control, -1);
    LpGame->MuteSound();
    event->dialog->EndDialog(0x1e);
    event->handled = 1;
}

void UserNameDlg::HandleEvent(DialogEvent* event)
{
    char playerName[16];
    char text[128];
    switch (event->kind) {
    case kDialogInit: {
        LpGame->ui->userNameDialogOpen = 1;
        UIControl* control = FindControl("TitleText", 0);
        control->SetTextFromResource(LpGame->resourceInstance, 0x926);
        control = FindControl("OKButton", 0);
        control->SetTextFromResource(LpGame->resourceInstance, 0x13e9);
        control = FindControl("CancelButton", 0);
        control->SetTextFromResource(LpGame->resourceInstance, 0x13dc);
        int menu = LpGame->ui->currentMenu;
        if (menu == kMenuUserNameBba || menu == kMenuUserNameBbb)
            ShowGroup(0x65, 0);
        UIControl* prompt = FindControl("TxtPrompt", 12);
        prompt->wordWrap = 1;
        prompt->SetTextFromResource(LpGame->resourceInstance, 0x13ae);
        UIEditBox* edit = static_cast<UIEditBox*>(FindControl("EditBox", 0));
        edit->SetCapacity(15);
        edit->SetAcceptedCharacters(kProfileNameCharacters);
        if (LpGame->ui->currentMenu == kMenuUserNameBbb) {
            LpGame->LpNetworkInterface->GetPlayerName(LpGame->LpNetworkInterface->localPlayer,
                                                                    playerName);
            edit->SetEditText(playerName);
            edit->controlType = 12;
            CreateProfile(event);
            EndDialog(0);
            FindControl("OkButton", 0)->SetEnabled(0);
        } else {
            guiUser->RequestFocus(edit, NULL, 0);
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
            COPY_TEXT(LpGame->mode.profileName, text, 16);
            LpGame->mode.LoadProfile();
            EndDialog(0x1f);
        } else {
            UIEditBox* edit = static_cast<UIEditBox*>(FindControl("EditBox", 0));
            edit->SetEditText("");
            guiUser->RequestFocus(edit, NULL, 0);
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
        LpGame->ui->userNameDialogOpen = 0;
        break;
    }
}

void ProfileExistsDlg::HandleEvent(DialogEvent* event)
{
    char label[128];
    char text[256];
    switch (event->kind) {
    case kDialogInit: {
        UIControl* title = FindControl("TitleText", 12);
        UIControl* button = FindControl("ButLeft", 1);
        button->SetTextFromResource(LpGame->resourceInstance, 0x13ec);
        button->keyBind = 0;
        button = FindControl("ButRight", 1);
        button->SetTextFromResource(LpGame->resourceInstance, 0x13eb);
        button->keyBind = 0;
        button = FindControl("ButMiddle", 1);
        button->Show(0, 1);
        LpGame->LoadResourceString(0x13cf, label, 128);
        sprintf(text, "'%s' %s", (const char*)event->param, label);
        title->SetText(text);
        UIControl* prompt = FindControl("TxtPrompt", 12);
        prompt->wordWrap = 1;
        prompt->SetTextFromResource(LpGame->resourceInstance, 0x1403);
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

void RemoveProfileDlg::HandleEvent(DialogEvent* event)
{
    char text[128];
    switch (event->kind) {
    case 11: // UIControl::OnChar: event->key is the WM_CHAR character
        if (event->key == '\x1b')
            HandleMenuCancel(0x12f, event);
        else if (event->key == '\r')
            HandleMenuOk(0x12f, event);
        break;
    case kDialogInit: {
        UIControl* title = FindControl("TitleText", 0);
        LpGame->LoadResourceString(0xfef, text, 128);
        title->SetTextAlign(10);
        title->SetText(text);
        sprintf(text, "\"%s\"", (const char*)event->param);
        UIControl* prompt = FindControl("TxtPrompt", 12);
        prompt->SetText(text);
        UIControl* button = FindControl("ButLeft", 0);
        LpGame->LoadResourceString(0x13e9, text, 128);
        button->SetText(text);
        button = FindControl("ButRight", 0);
        LpGame->LoadResourceString(0x13dc, text, 128);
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

void HandleMenuCancel(int menu, DialogEvent* event)
{
    switch (menu) {
    case 0xc9:
        LpGame->ui->OpenMenu(kMenuOptions);
        event->dialog->EndDialog(0);
        event->handled = 1;
        break;
    case 0xca:
        LpGame->ui->OpenMenu(kMenuOptions);
        event->dialog->EndDialog(0);
        event->handled = 1;
        break;
    case 0xcb:
        LpGame->ui->OpenMenu(kMenuOptions);
        event->dialog->EndDialog(0);
        event->handled = 1;
        break;
    case 0xcd:
        LpGame->ui->OpenMenu(LpGame->ui->returnMenu);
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
        LpGame->ui->OpenMenu(kMenuSinglePlayer);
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
        LpGame->SetMenuOpen(0, kMenuExit, 0);
        TrackGameViewOwner* owner = LpGame->tagEvent;
        if (owner && LpGame->LpNetworkInterface && LpGame->LpNetworkInterface->isHost &&
            owner->followedRacer && owner->raceView && owner->followedRacer == owner->raceView->localRacer) {
            KrustyBike* racer = owner->raceView->localRacer;
            if (racer)
                racer->outOfRace = 1;
            LpGame->tagEvent->PickFollowedRacer();
        }
        LpGame->eventManager->CloseRace(2);
        if (LpGame->LpNetworkInterface) {
            LpGame->LpNetworkInterface->SetSessionJoinable(1);
            if (LpGame->mode.raceSettings.raceMode == kRaceModeTournament) {
                EndNetworkGame();
                LpGame->eventManager->LeaveRaceForMenu(kMenuMain);
            } else {
                LpGame->eventManager->LeaveRaceForMenu(kMenuMultiPlayer867);
            }
        } else if (!LpGame->proCircuit) {
            LpGame->eventManager->LeaveRaceForMenu(kMenuSinglePlayer);
        } else {
            LpGame->eventManager->LeaveRaceForMenu(kMenuPCCentral);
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

void HandleMenuOk(int menu, DialogEvent* event)
{
    void* address;
    unsigned long size;
    char text[128];
    switch (menu) {
    case 0xc9:
        event->dialog->UpdateBoundValues(1);
        *InterfaceOptionsOf(LpGame) = g_EditedGameSettings;
        LpGame->ui->gui->uiAnimations = InterfaceOptionsOf(LpGame)->uiAnimations;
        LpGame->ui->OpenMenu(kMenuOptions);
        event->dialog->EndDialog(0);
        event->handled = 1;
        break;
    case 0xca:
        event->dialog->UpdateBoundValues(1);
        *SoundOptionsOf(LpGame) = g_EditedSoundSettings;
        LpGame->MuteSound();
        LpGame->ui->OpenMenu(kMenuOptions);
        event->dialog->EndDialog(0);
        event->handled = 1;
        break;
    case 0xcb: {
        event->dialog->UpdateBoundValues(1);
        UIListBox* modes = static_cast<UIDropDownList*>(event->dialog->FindControl("ModeDDL", 0))->listPart;
        g_EditedGraphicsSettings.displayMode = modes->GetRowData(-1);
        *GraphicsOptionsOf(LpGame) = g_EditedGraphicsSettings;
        LpGame->ui->OpenMenu(kMenuOptions);
        event->dialog->EndDialog(0);
        event->handled = 1;
        break;
    }
    case 0xcd:
        if (strcmp(LpGame->mode.raceSettings.trackName, "")) {
            LpGame->ui->OpenMenu(0xd0);
            event->dialog->EndDialog(0);
            event->handled = 1;
        }
        break;
    case 0xd0:
        LpGame->ui->OpenMenu(kMenuLoading);
        event->dialog->EndDialog(0);
        event->handled = 1;
        break;
    case kMenuSerialPopup: {
        NetComPortAddress serial;
        memset(&serial, 0, sizeof(serial));
        BuildComPortAddress(&g_SerialSettings, &serial);
        if (LpGame->LpNetworkInterface->CreateAddress(DPSPGUID_SERIAL, "", "", &serial, &address,
                                                                    &size)) {
            if (LpGame->LpNetworkInterface->InitializeConnection(address, size, 8)) {
                DebugFree(address, __FILE__, 3843);
                LpGame->ui->OpenMenu(kMenuHostJoin85c);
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
        address = NULL;
        UIEditBox* edit = static_cast<UIEditBox*>(event->dialog->FindControl("EditBox", 0));
        edit->GetEditText(text, 128);
        if (!strcmp(text, "")) {
            event->dialog->EndDialog(0xe);
            event->handled = 1;
            break;
        }
        if (LpGame->LpNetworkInterface->CreateAddress(DPSPGUID_TCPIP, text, "", NULL, &address, &size)) {
            if (LpGame->LpNetworkInterface->InitializeConnection(address, size, 4)) {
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
        LpGame->ui->returnMenu = LpGame->ui->currentMenu;
        switch (LpGame->mode.raceSettings.eventType) {
        case kEventStunt:
        case kEventNationals:
            event->dialog->EndDialog(0);
            event->handled = 1;
            break;
        case kEventSupercross:
            LpGame->ui->OpenMenu(0xcd);
            break;
        }
        break;
    case 0x12c: {
        UIEditBox* name = static_cast<UIEditBox*>(event->dialog->FindControl("EditBox", 0));
        name->GetEditText(LpGame->mode.playerName, 128);
        if (!strcmp(LpGame->mode.playerName, "")) {
            char computer[16];
            size = sizeof(computer);
            GetComputerNameA(computer, &size);
            COPY_TEXT(LpGame->mode.playerName, computer, 128);
            if (!strcmp(LpGame->mode.playerName, "")) {
                LpGame->LoadResourceString(0xbd8, text, 128);
                COPY_TEXT(LpGame->mode.playerName, text, 128);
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
        LpGame->SetMenuOpen(0, kMenuExit, 1);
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

void HandleMenuMiddle(int menu, DialogEvent* event)
{
    switch (menu) {
    case kMenuWaitOrCall:
        event->dialog->EndDialog(0xe);
        event->handled = 1;
        break;
    case kMenuOptions:
        LpGame->ui->OpenMenu(LpGame->ui->returnMenu);
        event->dialog->EndDialog(0);
        event->handled = 1;
        break;
    case kMenuSinglePlayer:
        LpGame->ui->OpenMenu(kMenuMain);
        event->dialog->EndDialog(0);
        event->handled = 1;
        break;
    case kMenuTrackRecord910:
    case kMenuTrackRecord911: {
        KrustyUI* ui = LpGame->ui;
        if (ui->currentMenu == kMenuTrackRecord910)
            ui->OpenMenu(kMenuSinglePlayer);
        else if (ui->currentMenu == kMenuTrackRecord911)
            ui->OpenMenu(ui->trackRecordReturnMenu);
        event->dialog->EndDialog(0);
        event->handled = 1;
        break;
    }
    case 0x10e:
        LpGame->eventManager->ResetEntries();
        if (LpGame->LpNetworkInterface)
            LpGame->ui->OpenMenu(kMenuMultiPlayer867);
        else
            LpGame->ui->OpenMenu(kMenuSinglePlayer);
        event->dialog->EndDialog(0);
        event->handled = 1;
        break;
    case kMenuContinue:
        LpGame->SetMenuOpen(0, kMenuContinue, 1);
        break;
    }
}

void CreditsVidDlg::HandleEvent(DialogEvent* event)
{
    switch (event->kind) {
    case kDialogClose:
        if (!LpGame->shuttingDown)
            LpGame->ui->OpenMenu(kMenuMain);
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

void Intro1Dlg::HandleEvent(DialogEvent* event)
{
    switch (event->kind) {
    case kDialogClose:
        if (!LpGame->shuttingDown) {
            Intro2Dlg* dialog = new(__FILE__, 4217) Intro2Dlg;
            LpGame->ui->gui->ShowDialog(dialog, 0, 2, NULL, NULL, 0, NULL, 0);
        }
        break;
    case kDialogInit:
        LpGame->ui->gui->ShowCursors(0);
        framesShown = 0;
        g_IntroSkipped = !LpGame->mode.introMovieOn;
        break;
    }
}

int Intro1Dlg::Tick(float frameTime)
{
    if (++framesShown == 3) {
        LpGame->ui->BuildGarageScene(1);
        EndDialog(0);
    }
    return UIDialog::Tick(frameTime);
}

int Intro1Dlg::OnControlPress(ControlEvent* event, InputButtonState* entry)
{
    return g_IntroSkipped = 1;
}

void Intro2Dlg::HandleEvent(DialogEvent* event)
{
    switch (event->kind) {
    case kDialogClose:
        if (!LpGame->shuttingDown) {
            if (!g_IntroSkipped) {
                Intro3Dlg* dialog = new(__FILE__, 4256) Intro3Dlg;
                LpGame->ui->gui->ShowDialog(dialog, 0, 2, NULL, NULL, 0, NULL, 0);
            } else {
                LpGame->ui->OpenMenu(kMenuMain);
                LpGame->ui->gui->ShowCursors(1);
            }
        }
        break;
    case kDialogInit:
        frameRan = 0;
        secondsShown = 0.0f;
        framesShown = 0;
        LpGame->ResetClock();
        break;
    }
}

int Intro2Dlg::Tick(float frameTime)
{
    if (++framesShown == 3)
        LpGame->ui->BuildGarageScene(2);
    secondsShown = frameTime + secondsShown;
    frameRan = 1;
    if ((g_IntroSkipped || secondsShown > 3.0f) && framesShown >= 3)
        EndDialog(0);
    return UIDialog::Tick(frameTime);
}

int Intro2Dlg::OnControlPress(ControlEvent* event, InputButtonState* entry)
{
    if (frameRan == 1)
        g_IntroSkipped = 1;
    return 1;
}

void Intro3Dlg::HandleEvent(DialogEvent* event)
{
    switch (event->kind) {
    case kDialogClose:
        if (!LpGame->shuttingDown) {
            LpGame->ui->OpenMenu(kMenuMain);
            LpGame->ui->gui->ShowCursors(1);
        }
        break;
    case kDialogInit:
        frameRan = 0;
        secondsShown = 0.0f;
        LpGame->ResetClock();
        break;
    }
}

int Intro3Dlg::Tick(float frameTime)
{
    secondsShown = frameTime + secondsShown;
    frameRan = 1;
    if (g_IntroSkipped || secondsShown > 3.0f)
        EndDialog(0);
    return UIDialog::Tick(frameTime);
}

int Intro3Dlg::OnControlPress(ControlEvent* event, InputButtonState* entry)
{
    if (frameRan == 1)
        g_IntroSkipped = 1;
    return 1;
}

// Leaves the menus for the race: keeps a copy of the settings and
// opens the loading dialog of the event type.
void LeaveMenusForRace()
{
    LpGame->mode.saveReplay = 0;
    LpGame->ui->field_0x4ac = 1;
    LpGame->ui->playingDemo = 0;
    LpGame->ui->Shutdown();
    LpGame->ui->gui->ReleaseBackground();
    if (LpGame->display->freezeFrameIndex)
        LpGame->ui->gui->EnableWindowClipper(0);
    if (LpGame->playerCount == 1 && !LpGame->InProCircuitCareer() &&
        !LpGame->ui->playingDemo && !LpGame->playingReplay) {
        memcpy(&LpGame->mode.savedSettings, &LpGame->mode.raceSettings,
               sizeof(LpGame->mode.savedSettings));
        memcpy(LpGame->mode.optionsBackup, LpGame->mode.garageOptions,
               sizeof(LpGame->mode.optionsBackup));
        memcpy(&LpGame->mode.racerChoiceBackup, &LpGame->mode.racerChoice,
               sizeof(LpGame->mode.racerChoiceBackup));
        LpGame->mode.savedDifficulty = LpGame->mode.difficulty;
    }
    if (LpGame->playerCount > 1 && !LpGame->ui->playingDemo &&
        !LpGame->playingReplay) {
        memcpy(&LpGame->mode.multiplayerSettings, &LpGame->mode.raceSettings,
               sizeof(LpGame->mode.multiplayerSettings));
        memcpy(LpGame->mode.multiplayerGarageOptions, LpGame->mode.garageOptions,
               sizeof(LpGame->mode.multiplayerGarageOptions));
        memcpy(LpGame->mode.multiplayerRacerChoice, &LpGame->mode.racerChoice,
               sizeof(LpGame->mode.multiplayerRacerChoice));
    }
    if (LpGame->mode.raceSettings.raceMode == kRaceModeTournament && !LpGame->mode.championshipInProgress) {
        LpGame->mode.championshipInProgress = 1;
        LpGame->eventManager->racesRun = 0;
        for (int i = 0; i < 11; i++)
            LpGame->eventManager->results[i].points = 0;
    }
    LpGame->ui->savedInputContext = (void*)ImmAssociateContext((HWND)LpGame->windowHandle, 0);
    if (LpGame->ui->gui->guiBackground)
        LpGame->ui->gui->guiBackground->ReleaseDc();
    if (LpGame->mode.displayModeIndex != LpGame->display->currentDisplayMode)
        LpGame->SwitchDisplayMode(LpGame->mode.displayModeIndex);
    if (LpGame->mode.raceSettings.raceMode == kRaceModeGhostRace) {
        LpGame->mode.saveGhost = 0;
        LpGame->mode.saveReplay = 0;
        LpGame->mode.difficulty = 2;
    }
    switch (LpGame->mode.raceSettings.eventType) {
    case kEventSupercross:
        LpGame->ui->gui->ShowDialog(new(__FILE__, 4405) LoadSupercrossDlg(1), 0, 2, NULL, NULL, 0, NULL, 0);
        break;
    case kEventEnduro:
        LpGame->ui->gui->ShowDialog(new(__FILE__, 4408) LoadEnduroDlg(1), 0, 2, NULL, NULL, 0, NULL, 0);
        break;
    case kEventStunt:
        LpGame->ui->gui->ShowDialog(new(__FILE__, 4411) LoadQuarryDlg(1), 0, 2, NULL, NULL, 0, NULL, 0);
        break;
    case kEventTag:
        LpGame->ui->gui->ShowDialog(new(__FILE__, 4414) LoadTagDlg(1), 0, 2, NULL, NULL, 0, NULL, 0);
        break;
    case kEventBaja:
        LpGame->ui->gui->ShowDialog(new(__FILE__, 4417) LoadBajaDlg(1), 0, 2, NULL, NULL, 0, NULL, 0);
        break;
    case kEventNationals:
        LpGame->ui->gui->ShowDialog(new(__FILE__, 4420) LoadNationalsDlg(1), 0, 2, NULL, NULL, 0, NULL, 0);
        break;
    }
}

void GhostReplayDlg::HandleEvent(DialogEvent* event)
{
    switch (event->kind) {
    case kDialogInit: {
        ghostPage = NULL;
        replayPage = NULL;
        UIMultiState* tab = static_cast<UIMultiState*>(FindControl("TabLeft", 4));
        tab->SetStateTextFromResource(0, LpGame->resourceInstance, 0x143a);
        tab->SetStateTextFromResource(1, LpGame->resourceInstance, 0x143a);
        tab->SetTextAlign(0x22);
        tab = static_cast<UIMultiState*>(FindControl("TabRight", 4));
        tab->SetStateTextFromResource(0, LpGame->resourceInstance, 0x1439);
        tab->SetStateTextFromResource(1, LpGame->resourceInstance, 0x1439);
        tab->SetTextAlign(0x22);
        OpenPage(1);
        static_cast<UIRadioButton*>(FindControl("TabRight", 4))->SelectInGroup(0);
        break;
    }
    case kDialogCommand:
        if (!_stricmp("Back", event->controlName)) {
            if (ghostPage) {
                ghostPage->Release();
                ghostPage = NULL;
            }
            if (replayPage) {
                replayPage->Release();
                replayPage = NULL;
            }
            event->dialog->EndDialog(0);
            event->handled = 1;
            LpGame->ui->OpenMenu(kMenuMain);
        } else if (!_stricmp("TabLeft", event->controlName)) {
            OpenPage(0);
        } else if (!_stricmp("TabRight", event->controlName)) {
            OpenPage(1);
        } else if (!_stricmp("Help", event->controlName)) {
            LpGame->mode.OpenHelp("MCM2HELP", NULL);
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

void GhostReplayDlg::OpenPage(int page)
{
    CameraRect area;
    area.left = 20;
    area.top = 35;
    area.right = 620;
    area.bottom = 395;
    if (ghostPage && page != 0) {
        ghostPage->Release();
        ghostPage = NULL;
    }
    if (replayPage && page != 1) {
        replayPage->Release();
        replayPage = NULL;
    }
    switch (page) {
    case 0:
        if (!ghostPage) {
            ghostPage = new(__FILE__, 4498) GhostFilesDlg;
            LpGame->ui->gui->ShowDialog(ghostPage, 0, 1, &area, this, 0, NULL, 1);
        }
        break;
    case 1:
        if (!replayPage) {
            replayPage = new(__FILE__, 4504) ReplayFilesDlg;
            LpGame->ui->gui->ShowDialog(replayPage, 0, 1, &area, this, 0, NULL, 1);
        }
        break;
    }
}

void GhostFilesDlg::HandleEvent(DialogEvent* event)
{
    char text[256];
    switch (event->kind) {
    case kDialogInit:
        fileHeaderCount = 0;
        fileHeaders = NULL;
        filePathCount = 0;
        filePaths = NULL;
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
                guiManager->ShowDialog(dialog, 0, 4, NULL,
                                                  this, 0, NULL, 1);
                dialog->SetTextsOrResources(NULL, 0x143c, text, 0, NULL, 0x143e, NULL, 0, NULL, 0x143d);
            }
        } else if (!_stricmp("ButDescription", event->controlName)) {
            if (fileHeaderCount) {
                COPY_TEXT(editedDescription, static_cast<UIListBox*>(FindControl("LstDesc", 3))->GetRowText(-1), 32);
                EditBoxDlg* dialog = new(__FILE__, 4545) EditBoxDlg;
                guiManager->ShowDialog(dialog, 0, 4, NULL,
                                                  this, 0, NULL, 1);
                dialog->EditWithResources(NULL, 0x143f, NULL, 0, editedDescription, 32);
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

void GhostFilesDlg::ListGhostFiles()
{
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
    fileHeaders = NULL;
    filePaths = NULL;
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

int GhostFilesDlg::AddGhostFile(const char* path)
{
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
            LpGame->mode.SelectSeries(header.raceSettings.series);
            LpGame->mode.FindFileDirectory(LpGame->mode.currentSeriesDirectory,
                                                              header.raceSettings.trackName, "env", env);
            LpGame->sceneObject->SetSceneDirectory(env);
            rider->AddRow(header.racers[0].name, 0, 0);
            LpGame->sceneObject->ReadSceneName(text, header.raceSettings.trackName, 0, "scn", NULL, NULL);
            COPY_TEXT(name, text, 128);
            if (!_stricmp(name, "no name"))
                LpGame->LoadResourceString(0x143b, name, 128);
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

void GhostFilesDlg::RaceSelectedGhost()
{
    UIListBox* list = static_cast<UIListBox*>(FindControl("LstTrack", 3));
    KrustyVCRHeader* header = &fileHeaders[list->GetRowData(-1)];
    memcpy(&LpGame->mode.raceSettings, &header->raceSettings, sizeof(LpGame->mode.savedSettings));
    COPY_TEXT(LpGame->mode.ghostFile, filePaths[list->GetRowData(-1)], 0x104);
    parentDialog->MarkPendingRelease();
    LpGame->mode.SelectSeries(header->raceSettings.series);
    LeaveMenusForRace();
}

void ReplayFilesDlg::HandleEvent(DialogEvent* event)
{
    char text[256];
    switch (event->kind) {
    case kDialogInit:
        fileHeaderCount = 0;
        fileHeaders = NULL;
        filePathCount = 0;
        filePaths = NULL;
        ListReplayFiles();
        break;
    case kDialogCommand:
        if (!_stricmp("ButDelete", event->controlName)) {
            if (fileHeaderCount) {
                UIListBox* list = static_cast<UIListBox*>(FindControl("LstTrack", 3));
                sprintf(text, "%s, %s", list->GetRowText(-1),
                        fileHeaders[list->GetRowData(-1)].description);
                ChoiceDlg* dialog = new(__FILE__, 4744) ChoiceDlg;
                guiManager->ShowDialog(dialog, 0, 4, NULL,
                                                  this, 0, NULL, 1);
                dialog->SetTextsOrResources(NULL, 0x143c, text, 0, NULL, 0x143e, NULL, 0, NULL, 0x143d);
            }
        } else if (!_stricmp("ButDescription", event->controlName)) {
            if (fileHeaderCount) {
                COPY_TEXT(editedDescription, static_cast<UIListBox*>(FindControl("LstDesc", 3))->GetRowText(-1), 32);
                EditBoxDlg* dialog = new(__FILE__, 4756) EditBoxDlg;
                guiManager->ShowDialog(dialog, 0, 4, NULL,
                                                  this, 0, NULL, 1);
                dialog->EditWithResources(NULL, 0x143f, NULL, 0, editedDescription, 32);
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

void ReplayFilesDlg::ListReplayFiles()
{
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
    fileHeaders = NULL;
    filePaths = NULL;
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

int ReplayFilesDlg::AddReplayFile(const char* path)
{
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
            LpGame->mode.SelectSeries(header.raceSettings.series);
            LpGame->mode.FindFileDirectory(LpGame->mode.currentSeriesDirectory,
                                                              header.raceSettings.trackName, "env", env);
            LpGame->sceneObject->SetSceneDirectory(env);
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
            LpGame->sceneObject->ReadSceneName(text, header.raceSettings.trackName, header.raceSettings.trackNumber,
                                                                      "scn", NULL, NULL);
            if (!_stricmp(text, "no name")) {
                LpGame->LoadResourceString(0x143b, name, 128);
            } else if ((header.raceSettings.eventType == kEventBaja || header.raceSettings.eventType == kEventEnduro) && header.raceSettings.randomGates) {
                LpGame->sceneObject->ReadSceneName(text, header.raceSettings.trackName, 0, "scn", NULL, NULL);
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

void ReplayFilesDlg::PlaySelectedReplay()
{
    UIListBox* list = static_cast<UIListBox*>(FindControl("LstTrack", 3));
    KrustyVCRHeader* header = &fileHeaders[list->GetRowData(-1)];
    memcpy(&LpGame->mode.raceSettings, &header->raceSettings, sizeof(LpGame->mode.savedSettings));
    LpGame->mode.SelectSeries(header->raceSettings.series);
    LpGame->playingReplay = 1;
    LpGame->useReplayTape = 1;
    *(int*)&LpGame->mode.garageOptions[0] = header->racers[0].engineSize;
    *(int*)&LpGame->mode.garageOptions[4] = header->racers[0].fourStroke;
    COPY_TEXT(LpGame->mode.replayFile, filePaths[list->GetRowData(-1)], 0x104);
    parentDialog->MarkPendingRelease();
    LeaveMenusForRace();
}

void ChoiceDlg::HandleEvent(DialogEvent* event)
{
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

void ChoiceDlg::SetTexts(const char* title, const char* prompt, const char* left,
                         const char* middle, const char* right)
{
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

void ChoiceDlg::SetTextsOrResources(const char* title, int titleId, const char* prompt, int promptId,
                                    const char* left, int leftId, const char* middle, int middleId,
                                    const char* right, int rightId)
{
    char middleText[128];
    char leftText[128];
    char titleText[128];
    char rightText[128];
    char promptText[1024];
    if (titleId)
        LpGame->LoadResourceString(titleId, titleText, 128);
    if (promptId)
        LpGame->LoadResourceString(promptId, promptText, 128);
    if (leftId)
        LpGame->LoadResourceString(leftId, leftText, 128);
    if (middleId)
        LpGame->LoadResourceString(middleId, middleText, 128);
    if (rightId)
        LpGame->LoadResourceString(rightId, rightText, 128);
    SetTexts(titleId ? titleText : title, promptId ? promptText : prompt,
             leftId ? leftText : left, middleId ? middleText : middle,
             rightId ? rightText : right);
}

void EditBoxDlg::HandleEvent(DialogEvent* event)
{
    switch (event->kind) {
    case kDialogInit:
        editBuffer = NULL;
        editBufferSize = 0;
        guiUser->RequestFocus(FindControl("EditBox", 0), NULL, 0);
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

void EditBoxDlg::Edit(const char* title, const char* prompt, char* buffer, int size)
{
    editBufferSize = size;
    editBuffer = buffer;
    FindControl("TitleText", 0)->SetText(title);
    FindControl("TxtPrompt", 0)->SetText(prompt);
    UIEditBox* edit = static_cast<UIEditBox*>(FindControl("EditBox", 11));
    edit->SetCapacity(editBufferSize - 1);
    edit->SetEditText(editBuffer);
}

void EditBoxDlg::EditWithResources(const char* title, int titleId, const char* prompt, int promptId,
                                   char* buffer, int size)
{
    char titleText[128];
    char promptText[1024];
    if (titleId)
        LpGame->LoadResourceString(titleId, titleText, 128);
    if (promptId)
        LpGame->LoadResourceString(promptId, promptText, 128);
    Edit(titleId ? titleText : title, promptId ? promptText : prompt, buffer, size);
}

void DemoDlg::HandleEvent(DialogEvent* event)
{
    switch (event->kind) {
    case kDialogClose:
        if (!LpGame->shuttingDown) {
            LpGame->eventManager->CloseRace(2);
            memcpy(&LpGame->mode.raceSettings, &LpGame->mode.savedSettings,
                   sizeof(LpGame->mode.savedSettings));
            memcpy(LpGame->mode.garageOptions, LpGame->mode.optionsBackup,
                   sizeof(LpGame->mode.optionsBackup));
            memcpy(&LpGame->mode.racerChoice, &LpGame->mode.racerChoiceBackup,
                   sizeof(LpGame->mode.racerChoiceBackup));
            LpGame->eventManager->LeaveRaceForMenu(kMenuMain);
            guiManager->ShowCursors(1);
        }
        break;
    case kDialogCommand:
        if (!_stricmp("Back", event->controlName))
            EndDialog(0);
        break;
    }
}

int DemoDlg::OnControlPress(ControlEvent* event, InputButtonState* entry)
{
    BikeRace* view = LpGame->eventManager->FindRaceView();
    if (view && view->isRacing)
        EndDialog(0);
    return 1;
}

int DemoDlg::Tick(float frameTime)
{
    KrustyUI* ui = LpGame->ui;
    if (ui->demoEnded) {
        ui->demoEnded = 0;
        EndDialog(0);
        return 0;
    }
    return UIDialog::Tick(frameTime);
}

void TransDlg::HandleEvent(DialogEvent* event)
{
    switch (event->kind) {
    case kDialogClose:
        if (!LpGame->shuttingDown) {
            LpGame->ui->OpenMenu(nextMenu);
            LpGame->ui->gui->ShowCursors(1);
        }
        break;
    case kDialogInit:
        nextMenu = kMenuMain;
        framesShown = 0;
        secondsShown = 0.0f;
        LpGame->ResetClock();
        break;
    }
}

int TransDlg::Tick(float frameTime)
{
    secondsShown = frameTime + secondsShown;
    framesShown++;
    if (secondsShown > 5.0f && framesShown >= 3)
        EndDialog(0);
    if (framesShown >= 3)
        LpGame->ui->BuildGarageScene(-1);
    return UIDialog::Tick(frameTime);
}

void TransDlg::SetNextMenu(int menu)
{
    nextMenu = menu;
}

void Exit1Dlg::HandleEvent(DialogEvent* event)
{
    switch (event->kind) {
    case kDialogClose:
        if (!LpGame->shuttingDown)
            PostMessageA((HWND)LpGame->display->windowHandle, WM_CLOSE, 0, 0);
        break;
    case kDialogInit:
        frameRan = 0;
        secondsShown = 0.0f;
        framesShown = 0;
        closeRequested = 0;
        LpGame->ResetClock();
        guiManager->ShowCursors(1);
        break;
    case kDialogCommand:
        if (!_stricmp("GoLink", event->controlName)) {
            LpGame->openStorePageOnExit = 1;
            closeRequested = 1;
        }
        break;
    }
}

int Exit1Dlg::Tick(float frameTime)
{
    secondsShown = frameTime + secondsShown;
    framesShown++;
    frameRan = 1;
    if ((closeRequested || secondsShown > 15.0f) && framesShown >= 3)
        EndDialog(0);
    return UIDialog::Tick(frameTime);
}

int Exit1Dlg::OnControlPress(ControlEvent* event, InputButtonState* entry)
{
    if (frameRan == 1 && !event->kind)
        closeRequested = 1;
    return UIDialog::OnControlPress(event, entry);
}
