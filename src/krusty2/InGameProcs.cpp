// InGameProcs.cpp
//
// The dialogs shown during a race: the exit menu, the pause box and the
// replay controls.

#include "BikeRaceCore.h"
#include "KrustyVCR.h"
#include "InGameProcs.h"

#include "DialogEventKind.h"
#include "UIControlType.h"
#include "DialogShowFlags.h"

#include <float.h>
#include <stdio.h>
#include <string.h>

#include "DebugAlloc.h"
#include "FollowCamera.h"
#include "Net.h"
#include "TrackGame.h"
#include "EventManager.h"
#include "KrustyBikeCore.h"
#include "MenuId.h"
#include "RaceMode.h"
#include "CameraState.h"
#include "NetMessageType.h"

// What a network player sends (kNetLeaveRace) when it leaves the race;
// the event manager marks the sender done.
struct LeaveRaceMessage {
    int header;
    char playerName[16];
};

void ExitDlg::HandleEvent(DialogEvent* event)
{
    switch (event->kind) {
    case kDialogCommand:
        if (!_stricmp("ButMiddle", event->controlName)) {
            guiManager->ShowCursors(0);
            if (!g_TrackGame->uiInteractionBlocked) {
                BikeRace* view = g_TrackGame->eventManager->FindRaceView();
                if (view && !view->localRacer->hasFinished) {
                    view->RestartRace(1, NULL, NULL);
                    g_TrackGame->SetMenuOpen(0, kMenuExit, 1);
                }
            }
        } else if (!_stricmp("ButLeft", event->controlName)) {
            BikeRace* view = g_TrackGame->eventManager->FindRaceView();
            if (view && g_TrackGame->mode.raceSettings.raceMode == kRaceModeGhostRace && view->ghostLap > 0) {
                ChoiceDlg* dialog = new(__FILE__, 66) ChoiceDlg;
                guiManager->ShowDialog(dialog, 0, kShowModalGrab, NULL,
                                                  this, 0, NULL, 1);
                dialog->SetTextsOrResources(NULL, 0x1440, NULL, 0, NULL, 0x143e, NULL, 0, NULL, 0x143d);
            } else {
                if (g_TrackGame->network) {
                    char name[128];
                    LeaveRaceMessage message;
                    NetworkInterface* network = g_TrackGame->network;
                    int player = network->localPlayer;
                    network->GetPlayerName(player, name);
                    if (strcmp(name, "") != 0) {
                        int length = strlen(name);
                        int count = length > 15 ? 15 : length;
                        strncpy(message.playerName, name, count);
                        message.playerName[count] = 0;
                        g_TrackGame->network->Send(
                            kNetLeaveRace, &message, sizeof(message), player, 0);
                    }
                }
                guiManager->ShowCursors(0);
                HandleMenuCancel(0x191, event);
            }
        } else if (!_stricmp("ButRight", event->controlName)) {
            guiManager->ShowCursors(0);
            HandleMenuOk(0x191, event);
            g_TrackGame->ResetClock();
        }
        break;
    case kDialogInit: {
        UIControl* control = FindControl("TitleText", kControlStaticText);
        control->SetTextFromResource(g_TrackGame->resourceInstance, 0x13d9);
        control = FindControl("ButMiddle", kControlButton);
        control->SetTextFromResource(g_TrackGame->resourceInstance, 0x13da);
        BikeRace* view = g_TrackGame->eventManager->FindRaceView();
        if (g_TrackGame->network || view->localRacer->hasFinished ||
            g_TrackGame->mode.raceSettings.raceMode == kRaceModeGhostRace)
            control->Show(0, 1);
        control = FindControl("ButLeft", kControlButton);
        control->SetTextFromResource(g_TrackGame->resourceInstance, 0x13db);
        control = FindControl("ButRight", kControlButton);
        control->SetTextFromResource(g_TrackGame->resourceInstance, 0x13dc);
        guiManager->ShowCursors(1);
        break;
    }
    case 9:
        if (event->code == 0x65) {
            g_TrackGame->mode.saveGhost = 1;
            guiManager->ShowCursors(0);
            HandleMenuCancel(0x191, event);
        } else if (event->code == 0x67) {
            g_TrackGame->mode.saveGhost = 0;
            guiManager->ShowCursors(0);
            HandleMenuCancel(0x191, event);
        }
        break;
    }
}

void ContinueDlg::HandleEvent(DialogEvent* event)
{
    switch (event->kind) {
    case kDialogCommand:
        if (!_stricmp("ButMiddle", event->controlName)) {
            guiManager->ShowCursors(0);
            HandleMenuMiddle(0x190, event);
            g_TrackGame->ResetClock();
        }
        break;
    case kDialogInit: {
        UIControl* control = FindControl("TitleText", kControlAny);
        control->SetTextFromResource(g_TrackGame->resourceInstance, 0x8ff);
        control = FindControl("ButMiddle", kControlButton);
        control->SetTextFromResource(g_TrackGame->resourceInstance, 0x916);
        control->keyBind = 0x1c;
        control = FindControl("ButLeft", kControlButton);
        control->Show(0, 1);
        control->keyBind = 0;
        FindControl("ButRight", kControlAny)->Show(0, 1);
        break;
    }
    }
}

void FormatTime(char* text, float seconds)
{
    if (seconds == 0.0f || seconds == FLT_MAX) {
        strcpy(text, "00:00:00.00");
        return;
    }
    int hours = (int)(seconds / 3600.0f);
    int minutes = (int)(seconds / 60.0f);
    sprintf(text, "%02d:%02d:%05.2f", hours, minutes, seconds - hours * 3600 - minutes * 60);
}

void VCRDlg::HandleEvent(DialogEvent* event)
{
    BikeRace* view = g_TrackGame->eventManager->FindRaceView();
    switch (event->kind) {
    case kDialogInit:
        leftForMenu = 0;
        static_cast<UIScrollBar*>(FindControl("SliderTime", kControlHScrollBar))->SetScrollRange(1000);
        FindControl("ButSave", kControlAny)->Show(0, 1);
        if (!g_TrackGame->GetRegistryFlag("AllowVCRControls", 0)) {
            FindControl("TogFF", kControlAny)->Show(0, 1);
            FindControl("TogFFF", kControlAny)->Show(0, 1);
            FindControl("TogReverse", kControlAny)->Show(0, 1);
            FindControl("ButBeginning", kControlAny)->Show(0, 1);
            FindControl("ButEnd", kControlAny)->Show(0, 1);
            FindControl("ButFrame", kControlAny)->Show(0, 1);
            FindControl("TogFF", kControlAny)->SetEnabled(0);
            FindControl("TogFFF", kControlAny)->SetEnabled(0);
            FindControl("TogReverse", kControlAny)->SetEnabled(0);
            FindControl("ButBeginning", kControlAny)->SetEnabled(0);
            FindControl("ButEnd", kControlAny)->SetEnabled(0);
            FindControl("SliderTime", kControlHScrollBar)->SetEnabled(0);
            FindControl("ButFrame", kControlAny)->SetEnabled(0);
        }
        break;
    case kDialogCommand:
        if (!_stricmp("TogPlay", event->controlName)) {
            if (view->lastRecordKind != -2) {
                view->ToggleReplayPause(1);
                view->ToggleReplayPause(0);
                view->replayMode = 4;
                g_TrackGame->replaySpeed = 1.0f;
            }
        } else if (!_stricmp("TogPause", event->controlName)) {
            if (view->lastRecordKind != -2) {
                view->ToggleReplayPause(0);
                view->replayMode = 4;
                g_TrackGame->replaySpeed = 1.0f;
            }
        } else if (!_stricmp("TogFF", event->controlName)) {
            if (view->lastRecordKind != -2) {
                if (static_cast<UIMultiState*>(event->control)->GetSelectedState() == 1) {
                    if (view->replayPaused)
                        view->ToggleReplayPause(0);
                    view->replayMode = 8;
                    g_TrackGame->replaySpeed = 2.0f;
                } else {
                    view->ToggleReplayPause(1);
                    view->replayMode = 4;
                    g_TrackGame->replaySpeed = 1.0f;
                }
            }
        } else if (!_stricmp("TogFFF", event->controlName)) {
            if (view->lastRecordKind != -2) {
                if (static_cast<UIMultiState*>(event->control)->GetSelectedState() == 1) {
                    if (view->replayPaused)
                        view->ToggleReplayPause(0);
                    view->replayMode = 9;
                    g_TrackGame->replaySpeed = 8.0f;
                } else {
                    view->ToggleReplayPause(1);
                    view->replayMode = 4;
                    g_TrackGame->replaySpeed = 1.0f;
                }
            }
        } else if (!_stricmp("TogReverse", event->controlName)) {
            if (static_cast<UIMultiState*>(event->control)->GetSelectedState() == 1) {
                if (view->replayMode != 14) {
                    if (view->replayPaused)
                        view->ToggleReplayPause(0);
                    view->replayMode = 11;
                    g_TrackGame->replaySpeed = 0.0f;
                }
            } else {
                view->ToggleReplayPause(1);
                view->replayMode = 4;
                g_TrackGame->replaySpeed = 1.0f;
            }
        } else if (!_stricmp("ButFrame", event->controlName)) {
            if (view->lastRecordKind != -2) {
                if (view->replayPaused)
                    view->ToggleReplayPause(0);
                view->replayStepFrame = 1;
                g_TrackGame->stepOneFrame = 1;
            }
        } else if (!_stricmp("ButBeginning", event->controlName)) {
            if (view->replayPaused)
                view->ToggleReplayPause(0);
            view->replayMode = 12;
        } else if (!_stricmp("ButEnd", event->controlName)) {
            if (view->lastRecordKind != -2) {
                if (view->replayPaused)
                    view->ToggleReplayPause(0);
                view->replayMode = 9;
                g_TrackGame->replaySpeed = 30.0f;
            }
        } else if (!_stricmp("ButCamera", event->controlName)) {
            TrackGameViewOwner* owner = g_TrackGame->eventManager->FindRaceMode();
            if (owner->raceCamera->cameraState == kCameraBirdsEye) {
                owner->raceCamera->cameraState = owner->raceCamera->savedCameraState;
                owner->raceCamera->targetFieldOfView = owner->raceCamera->savedFieldOfView;
                owner->raceCamera->ShowCameraStateName();
            } else {
                owner->raceCamera->SelectNextCameraState();
            }
        } else if (!_stricmp("ButPrevRider", event->controlName) ||
                   !_stricmp("ButNextRider", event->controlName)) {
            BikeRace* racers =
                g_TrackGame->eventManager->FindRaceMode()->raceView;
            if (!_stricmp("ButPrevRider", event->controlName))
                racers->NextCameraTarget(1, 1, 0);
            else
                racers->NextCameraTarget(0, 1, 0);
        } else if (!_stricmp("ButExit", event->controlName)) {
            event->dialog->EndDialog(0);
            event->handled = 1;
            memcpy(&g_TrackGame->mode.raceSettings, &g_TrackGame->mode.savedSettings,
                   sizeof(g_TrackGame->mode.savedSettings));
            memcpy(g_TrackGame->mode.garageOptions, g_TrackGame->mode.optionsBackup,
                   sizeof(g_TrackGame->mode.optionsBackup));
            memcpy(&g_TrackGame->mode.racerChoice, &g_TrackGame->mode.racerChoiceBackup,
                   sizeof(g_TrackGame->mode.racerChoiceBackup));
            g_TrackGame->eventManager->CloseRace(2);
            g_TrackGame->eventManager->LeaveRaceForMenu(kMenuMain);
            guiManager->ShowCursors(1);
            leftForMenu = 1;
            break;
        }
        ShowReplayMode();
        break;
    case 16:
        if (!_stricmp("SliderTime", event->controlName)) {
            float fraction = static_cast<UIScrollBar*>(event->control)->GetScrollValue() / 1000.0f;
            BikeRace* replay = g_TrackGame->eventManager->FindRaceView();
            replay->replaySeekTarget = fraction * replay->replayVcr->header.lengthSeconds;
        }
        break;
    case kDialogClose:
        if (!g_TrackGame->shuttingDown && !leftForMenu)
            guiManager->ShowCursors(0);
        break;
    }
}

//! retail-quirk: calls GameObject's version, skipping UIDialog's -> DIALOGPROCS.md#vcrdlgoncontrolpress
int VCRDlg::OnControlPress(ControlEvent* event, InputButtonState* entry)
{
    return GameObject::OnControlPress(event, entry);
}

int VCRDlg::Tick(float frameTime)
{
    char text[32];
    guiManager->ShowCursors(1);
    UIScrollBar* slider = static_cast<UIScrollBar*>(FindControl("SliderTime", kControlHScrollBar));
    BikeRace* view = g_TrackGame->eventManager->FindRaceView();
    UIControl* control = FindControl("TxtTime", kControlStaticText);
    FormatTime(text, view->replayTime);
    control->SetText(text);
    control = FindControl("TxtTimeEnd", kControlStaticText);
    FormatTime(text, view->replayVcr->header.lengthSeconds);
    control->SetText(text);
    if (view->replaySeekTarget == -1.0f)
        slider->SetThumbPosition((int)(view->replayTime * 1000.0f),
                                      (int)(view->replayVcr->header.lengthSeconds * 1000.0f));
    ShowReplayMode();
    return UIDialog::Tick(frameTime);
}

void VCRDlg::ShowReplayMode()
{
    BikeRace* view = g_TrackGame->eventManager->FindRaceView();
    UIMultiState* play = static_cast<UIMultiState*>(FindControl("TogPlay", kControlMultiState));
    UIMultiState* pause = static_cast<UIMultiState*>(FindControl("TogPause", kControlMultiState));
    UIMultiState* reverse = static_cast<UIMultiState*>(FindControl("TogReverse", kControlMultiState));
    UIMultiState* fastForward = static_cast<UIMultiState*>(FindControl("TogFF", kControlMultiState));
    UIMultiState* fasterForward = static_cast<UIMultiState*>(FindControl("TogFFF", kControlMultiState));
    if (view->replayPaused) {
        play->SetCurrentState(0);
        pause->SetCurrentState(1);
        reverse->SetCurrentState(0);
        fastForward->SetCurrentState(0);
        fasterForward->SetCurrentState(0);
        return;
    }
    switch (view->replayMode) {
    case 4:
        play->SetCurrentState(1);
        pause->SetCurrentState(0);
        reverse->SetCurrentState(0);
        fastForward->SetCurrentState(0);
        fasterForward->SetCurrentState(0);
        break;
    case 8:
        play->SetCurrentState(0);
        pause->SetCurrentState(0);
        reverse->SetCurrentState(0);
        fastForward->SetCurrentState(1);
        fasterForward->SetCurrentState(0);
        break;
    case 9:
        play->SetCurrentState(0);
        pause->SetCurrentState(0);
        reverse->SetCurrentState(0);
        fastForward->SetCurrentState(0);
        fasterForward->SetCurrentState(1);
        break;
    case 11:
        play->SetCurrentState(0);
        pause->SetCurrentState(0);
        reverse->SetCurrentState(1);
        fastForward->SetCurrentState(0);
        fasterForward->SetCurrentState(0);
        break;
    case 14:
        play->SetCurrentState(0);
        pause->SetCurrentState(0);
        reverse->SetCurrentState(0);
        fastForward->SetCurrentState(0);
        fasterForward->SetCurrentState(0);
        break;
    }
}
