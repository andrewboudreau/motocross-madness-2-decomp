#include "GUIManagerCore.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "OptionProcs.h"

#include "DialogEventKind.h"
#include "UIControlType.h"
#include "UITextAlign.h"
#include "DialogShowFlags.h"
#include "PCAudio.h"
#include "MouseDevice.h"
#include "PCJoystickDevice.h"
#include "TrackGame.h"
#include "MatrixUtil.h"
#include "DebugAlloc.h"
#include "InputModifier.h"

// The four vector constants that open many retail files (see
// LightEmitter.cpp): 0x00688788, 0x006887c8, 0x006887f8 and 0x00688778,
// initialised by 0x004b1ec0..0x004b1ffb, just before this file's first
// procedure.
static const Vector3 kVec3Zero = Vector3(0.0f, 0.0f, 0.0f);
static const Vector3 kVec3XAxis = Vector3(1.0f, 0.0f, 0.0f);
static const Vector3 kVec3YAxis = Vector3(0.0f, 1.0f, 0.0f);
static const Vector3 kVec3ZAxis = Vector3(0.0f, 0.0f, 1.0f);

TrackGameInterfaceOptions g_EditedGameSettings;
TrackGameSoundOptions g_EditedSoundSettings;
TrackGameGraphicsOptions g_EditedGraphicsSettings;
TrackGameControlOptions g_EditedControlSettings;
TrackGameGarageOptions g_EditedGarageSettings;
char g_EditedMessages[10][128];

// The list box of a drop-down list control.
static inline UIListBox* DropDownListBox(UIControl* dropDown)
{
    return static_cast<UIDropDownList*>(dropDown)->listPart;
}

// 0x004b2000
void OptGameSettingsDlg::HandleEvent(DialogEvent* event)
{
    switch (event->kind) {
    case kDialogInit: {
        FindControl("RiderPositionCheckBox", kControlAny)->BindValue(&g_EditedGameSettings.showRiderPositions);
        FindControl("RaceStatsCheckBox", kControlAny)->BindValue(&g_EditedGameSettings.showRaceStatistics);
        FindControl("GuagesCheckBox", kControlAny)->BindValue(&g_EditedGameSettings.instrumentOverlayOn);
        FindControl("ChkUIAnims", kControlAny)->BindValue(&g_EditedGameSettings.uiAnimations);
        FindControl("OverviewCheckBox", kControlAny)->BindValue(&g_EditedGameSettings.showNameTags);
        FindControl("RiderNamesCheckBox", kControlAny)->BindValue(&g_EditedGameSettings.showRiderNames);
        FindControl("ChkPodiums", kControlAny)->BindValue(&g_EditedGameSettings.showPodiums);
        FindControl("ChkIntroMovie", kControlAny)->BindValue(&g_EditedGameSettings.introMovieOn);
        FindControl("ChkPlayerIndicator", kControlAny)->BindValue(&g_EditedGameSettings.playerIndicator);
        FindControl("ChkToolTips", kControlAny)->BindValue(&g_EditedGameSettings.toolTips);
        FindControl("ChkWreckResetOnTrack", kControlAny)->BindValue(&g_EditedGameSettings.wreckResetOnTrack);
        UIMultiState* chat = static_cast<UIMultiState*>(FindControl("MultChatMode", kControlMultiState));
        chat->SetStateCount(3);
        chat->SetStateTextFromResource(0, g_TrackGame->resourceInstance, 0x140b);
        chat->SetStateTextFromResource(1, g_TrackGame->resourceInstance, 0x140a);
        chat->SetStateTextFromResource(2, g_TrackGame->resourceInstance, 0x140c);
        UIControl* pid = FindControl("TxtPID", kControlStaticText);
        unsigned long size;
        char value[128];
        char label[128];
        char text[256];
        size = sizeof(value);
        g_TrackGame->LoadResourceString(0x13b7, label, 128);
        g_TrackGame->GetRegistryString("PID", "", value, &size);
        sprintf(text, "%s: %s", label, value);
        pid->SetText(text);
        UpdateBoundValues(0);
        break;
    }
    case kDialogCommand:
        if (_stricmp("ChkToolTips", event->controlName) == 0) {
            if (static_cast<UIMultiState*>(event->control)->GetSelectedState())
                guiManager->GetUser(0)->userToolTip->enabled = 1;
            else
                guiManager->GetUser(0)->userToolTip->enabled = 0;
        }
        break;
    }
}

// 0x004b22d0
void OptGameSettingsDlg::SyncValues(int save)
{
    if (save) {
        switch (static_cast<UIMultiState*>(FindControl("MultChatMode", kControlMultiState))->GetSelectedState()) {
        case 1:
            g_EditedGameSettings.chatInputLine = 1;
            break;
        case 2:
            g_EditedGameSettings.chatInputLine = 2;
            break;
        default:
            g_EditedGameSettings.chatInputLine = 0;
            break;
        }
        if (!g_TrackGame->shuttingDown) {
            if (static_cast<UIMultiState*>(FindControl("ChkToolTips", kControlMultiState))->GetSelectedState())
                guiManager->GetUser(0)->userToolTip->enabled = 1;
            else
                guiManager->GetUser(0)->userToolTip->enabled = 0;
        }
    } else {
        UIMultiState* chat = static_cast<UIMultiState*>(FindControl("MultChatMode", kControlMultiState));
        switch (g_EditedGameSettings.chatInputLine) {
        case 1:
            chat->SetCurrentState(1);
            break;
        case 2:
            chat->SetCurrentState(2);
            break;
        default:
            chat->SetCurrentState(0);
            break;
        }
    }
}

// 0x004b23b0
void OptGraphicsDlg::HandleEvent(DialogEvent* event)
{
    char text[128];
    switch (event->kind) {
    case kDialogInit: {
        FindControl("ShadowsCheckBox", kControlAny)->BindValue(&g_EditedGraphicsSettings.shadows);
        FindControl("ParticlesCheckBox", kControlAny)->BindValue(&g_EditedGraphicsSettings.particles);
        FindControl("SkyCheckBox", kControlAny)->BindValue(&g_EditedGraphicsSettings.skyCube);
        FindControl("TerrainQualitySliderBar", kControlAny)->BindValue(&g_EditedGraphicsSettings.detailLevel);
        UIDropDownList* dropDown = static_cast<UIDropDownList*>(FindControl("DisplayResolutionDropDown", kControlAny));
        dropDown->SetFontColor(0xffffff);
        dropDown->SetTextAlign(kTextAlignCenter | kTextAlignMiddle);
        UIListBox* list = dropDown->listPart;
        int i = 0;
        if (g_TrackGame->fullScreen) {
            if (g_TrackGame->bladeRenderer) {
                for (; i < g_TrackGame->display->displayModeCount; i++) {
                    DisplayMode* mode = &g_TrackGame->display->displayModes[i];
                    if (mode->bladeUsable == 1) {
                        sprintf(text, "%d X %d", mode->width, mode->height);
                        list->AddRow(text, i, 0);
                    }
                }
            } else {
                for (; i < g_TrackGame->display->displayModeCount; i++) {
                    DisplayMode* mode = &g_TrackGame->display->displayModes[i];
                    int usable = g_TrackGame->display->displayModes[i].hardwareUsable;
                    if (usable == 1) {
                        sprintf(text, "%d X %d", mode->width, mode->height);
                        list->AddRow(text, i, 0);
                    }
                }
            }
        }
        list->SelectRowByData(g_EditedGraphicsSettings.displayMode);
        UpdateBoundValues(0);
        break;
    }
    case 3:
        if (_stricmp("DisplayResolutionDropDown", event->controlName) != 0) {
            Sound* sound = FindSectionObject("Ratchet03");
            sound->SetVolume(guiManager->soundVolume, 0);
            if (sound)
                sound->PlayWithOptions(0, 0, 0);
        }
        if (_stricmp("TerrainQualitySliderBar", event->controlName) == 0) {
            int value = static_cast<UIScrollBar*>(event->control)->GetScrollValue();
            g_EditedGraphicsSettings.detailLevel = value;
            g_TrackGame->mode.videoSettings[1] = value;
            g_TrackGame->mode.videoSettings[3] = value;
            g_TrackGame->mode.videoSettings[2] = value;
            g_TrackGame->mode.videoSettings[4] = value;
        }
        break;
    case 16:
    case 17:
        if (_stricmp("DisplayResolutionDropDown", event->controlName) != 0) {
            Sound* sound = FindSectionObject("Ratchet03");
            if (sound)
                sound->Stop(0);
        }
        break;
    }
}

// 0x004b2670
void OptGraphicsDlg::SyncValues(int save)
{
    if (save)
        g_EditedGraphicsSettings.displayMode = DropDownListBox(FindControl("DisplayResolutionDropDown", kControlDropDownList))->GetRowData(-1);
    else
        DropDownListBox(FindControl("DisplayResolutionDropDown", kControlDropDownList))->SelectRowByData(g_EditedGraphicsSettings.displayMode);
}

// 0x004b26c0
void OptAdvancedGraphicsDlg::HandleEvent(DialogEvent* event)
{
    int* settings = g_TrackGame->mode.videoSettings;
    char key[1024];
    switch (event->kind) {
    case kDialogClose: {
        int showPicker = static_cast<UIMultiState*>(FindControl("ChkShowPick3D", kControlMultiState))->GetSelectedState();
        g_TrackGame->SetRegistryFlag("UseLastVideoCard", showPicker == 0);
        int method;
        if (static_cast<UIRadioButton*>(FindControl("RadTerrSingle", kControlRadioButton))->GetSelectedState())
            method = 2;
        else
            method = static_cast<UIRadioButton*>(FindControl("RadTerrDual", kControlRadioButton))->GetSelectedState() != 0;
        sprintf(key, "DriverInfo\\%s\\TerrainDetailTextureMethod", g_TrackGame->display->driverGuidText);
        g_TrackGame->SetRegistryInt(key, method);
        g_EditedGraphicsSettings.detailLevel = (settings[4] + settings[3] + settings[2] + settings[1]) / 4;
        break;
    }
    case kDialogInit: {
        FindControl("ChkForceVideoMem", kControlAny)->BindValue(&settings[0]);
        FindControl("SldEcosystem", kControlAny)->BindValue(&settings[1]);
        FindControl("SldObjects", kControlAny)->BindValue(&settings[2]);
        FindControl("SldTerrain", kControlAny)->BindValue(&settings[3]);
        FindControl("SldVisibility", kControlAny)->BindValue(&settings[4]);
        if (g_TrackGame->bladeRenderer)
            FindControl("Txt3DCard", kControlStaticText)->SetTextFromResource(g_TrackGame->resourceInstance, 0x1463);
        else
            FindControl("Txt3DCard", kControlStaticText)->SetText(g_TrackGame->display->deviceIdentifier.description);
        int useLast = g_TrackGame->GetRegistryFlag("UseLastVideoCard", 1);
        static_cast<UIMultiState*>(FindControl("ChkShowPick3D", kControlMultiState))->SetCurrentState(useLast == 0);
        sprintf(key, "DriverInfo\\%s\\TerrainDetailTextureMethod", g_TrackGame->display->driverGuidText);
        int method = g_TrackGame->GetRegistryInt(key, -1);
        sprintf(key, "DriverInfo\\%s\\CanRenderDualTextureInSinglePass", g_TrackGame->display->driverGuidText);
        int dual = g_TrackGame->GetRegistryInt(key, 0);
        if (method == -1 || (method == 2 && !dual)) {
            if (dual == 1)
                method = 2;
            else
                method = 1;
        }
        if (method == 0)
            static_cast<UIRadioButton*>(FindControl("RadTerrNone", kControlRadioButton))->SelectInGroup(method);
        else if (method == 1)
            static_cast<UIRadioButton*>(FindControl("RadTerrDual", kControlRadioButton))->SelectInGroup(0);
        else if (method == 2)
            static_cast<UIRadioButton*>(FindControl("RadTerrSingle", kControlRadioButton))->SelectInGroup(0);
        if (!dual)
            FindControl("RadTerrSingle", kControlRadioButton)->SetEnabled(dual);
        static_cast<UIMultiState*>(FindControl("ChkFilterInput", kControlMultiState))->SetCurrentState(
            g_TrackGame->GetRegistryFlag("JoystickFilter", 0));
        static_cast<UIMultiState*>(FindControl("ChkShowPickController", kControlMultiState))->SetCurrentState(
            g_TrackGame->GetRegistryFlag("UseLastController", 0) == 0);
        UpdateBoundValues(0);
        break;
    }
    case kDialogCommand:
        if (_stricmp("Back", event->controlName) == 0) {
            EndDialog(0x52);
        } else if (_stricmp("ChkFilterInput", event->controlName) == 0) {
            int filter = static_cast<UIMultiState*>(event->control)->GetSelectedState();
            g_TrackGame->SetRegistryFlag("JoystickFilter", filter);
            if (g_TrackGame->controlInterface->activeJoystick)
                ((PCJoystickDevice*)g_TrackGame->controlInterface->activeJoystick)->SetJoystickFilter(filter);
        } else if (_stricmp("ChkShowPickController", event->controlName) == 0) {
            int useLast = static_cast<UIMultiState*>(event->control)->GetSelectedState() == 0;
            g_TrackGame->SetRegistryFlag("UseLastController", useLast);
            g_TrackGame->SetRegistryFlag("PresetSelected", 0);
        } else if (_stricmp("Help", event->controlName) == 0) {
            g_TrackGame->mode.OpenHelp("MCM2HELP", 0);
        }
        break;
    }
}

// 0x004b2b20
void OptSoundDlg::HandleEvent(DialogEvent* event)
{
    switch (event->kind) {
    case kDialogInit:
        FindControl("InGameSoundEffectsCheck", kControlAny)->BindValue(&g_EditedSoundSettings.soundOn);
        FindControl("SoundHardwareCheckBox", kControlAny)->BindValue(&g_EditedSoundSettings.soundHardware);
        FindControl("UserInterfaceSoundsCheckBox", kControlAny)->BindValue(&g_EditedSoundSettings.uiSounds);
        FindControl("ChkEAX", kControlAny)->BindValue(&g_EditedSoundSettings.eaxEnabled);
        FindControl("ChkWaypointChime", kControlAny)->BindValue(&g_EditedSoundSettings.positionSounds);
        FindControl("UserInterfaceVolumeSlider", kControlAny)->BindValue(&g_EditedSoundSettings.uiVolume);
        FindControl("InGameVolumeSlider", kControlAny)->BindValue(&g_EditedSoundSettings.soundVolume);
        FindControl("Rad16Bit", kControlRadioButton)->SetEnabled(0);
        static_cast<UIRadioButton*>(FindControl("Rad8Bit", kControlRadioButton))->SelectInGroup(0);
        UpdateBoundValues(0);
        break;
    case 3: {
        Sound* sound = FindSectionObject("Ratchet03");
        sound->SetVolume(guiManager->soundVolume, 0);
        if (sound)
            sound->PlayWithOptions(0, 0, 0);
        ApplySoundSettings();
        break;
    }
    case 16:
    case 17: {
        Sound* sound = FindSectionObject("Ratchet03");
        if (sound)
            sound->Stop(0);
    }
        // fall through
    case kDialogCommand:
        ApplySoundSettings();
        break;
    }
}

// 0x004b2ce0
void OptSoundDlg::SyncValues(int save)
{
    if (save) {
        g_EditedSoundSettings.use16BitSound = static_cast<UIRadioButton*>(FindControl("Rad16Bit", kControlRadioButton))->GetGroupSelection() - 1;
    } else if (g_EditedSoundSettings.use16BitSound) {
        static_cast<UIRadioButton*>(FindControl("Rad16Bit", kControlRadioButton))->SelectInGroup(0);
    } else {
        static_cast<UIRadioButton*>(FindControl("Rad8Bit", kControlRadioButton))->SelectInGroup(0);
    }
}

// 0x004b2d40
void OptSoundDlg::ApplySoundSettings()
{
    UpdateBoundValues(1);
    if (g_TrackGame->soundInterface) {
        ((PCSoundInterface*)g_TrackGame->soundInterface)->allowSoundHardware = g_EditedSoundSettings.soundHardware;
        ((PCSoundInterface*)g_TrackGame->soundInterface)->allowEAXExtension = g_EditedSoundSettings.eaxEnabled;
        ((PCSoundInterface*)g_TrackGame->soundInterface)->SetPrimaryFormat(22050, 1, g_EditedSoundSettings.use16BitSound ? 16 : 8);
    }
    guiManager->soundVolume = (g_EditedSoundSettings.uiSounds ? (g_EditedSoundSettings.uiVolume - 100) * 25 : -10000) - 200;
}

// 0x004b2e00
void OptControlsDlg::HandleEvent(DialogEvent* event)
{
    char text[128];
    char path[260];
    int i;
    switch (event->kind) {
    case kDialogInit: {
        waitingForInput = 0;
        inputWaitPending = 0;
        joystickIsKind3 = 0;
        FindControl("ForceFeedCheck", kControlAny)->BindValue(&g_EditedControlSettings.joystickOn);
        FindControl("SteeringSlider", kControlAny)->BindValue(&g_EditedControlSettings.responseSliders[0]);
        FindControl("CrossupSlider", kControlAny)->BindValue(&g_EditedControlSettings.responseSliders[1]);
        FindControl("PitchSlider", kControlAny)->BindValue(&g_EditedControlSettings.responseSliders[2]);
        FindControl("PressThrottleSlider", kControlAny)->BindValue(&g_EditedControlSettings.responseSliders[3]);
        FindControl("PressBrakesSlider", kControlAny)->BindValue(&g_EditedControlSettings.responseSliders[4]);
        FindControl("ReleaseThrottleSlider", kControlAny)->BindValue(&g_EditedControlSettings.responseSliders[5]);
        FindControl("ReleaseBrakesSlider", kControlAny)->BindValue(&g_EditedControlSettings.responseSliders[6]);
        FindControl("FeedbackSlider", kControlAny)->BindValue(&g_EditedControlSettings.feedback);
        FindControl("ChkGasGyro", kControlAny)->BindValue(&g_EditedControlSettings.gasGyro);
        FindControl("ChkBrakeGyro", kControlAny)->BindValue(&g_EditedControlSettings.brakeGyro);
        UIListBox* actions = static_cast<UIListBox*>(FindControl("ActionListBox", kControlAny));
        for (i = 0; i < 14; i++) {
            g_TrackGame->LoadResourceString(0x192 + i, text, 128);
            actions->AddRow(text, i, 0);
        }
        UIListBox* devices = DropDownListBox(FindControl("InputDeviceDDL", kControlDropDownList));
        devices->RemoveAllRows();
        for (i = 0; i < 8; i++) {
            g_TrackGame->LoadResourceString(0x1cc + i, text, 128);
            devices->AddRow(text, i, 0);
        }
        ListMappedKeys();
        UIListBox* keys = static_cast<UIListBox*>(FindControl("MapKeyListBox", kControlAny));
        for (i = 0; i < 14; i++) {
            g_TrackGame->controlSetup->GetAssignmentName(g_TrackGame->controlSetup->currentDevice, i, text);
            keys->AddRow(text, i, 0);
        }
        ColorListRows();
        UIControl* analog = FindControl("ChkAnalogAxes", kControlAny);
        analog->BindValue(&g_EditedControlSettings.analogAxes);
        if (g_TrackGame->controlInterface->activeJoystick)
            g_TrackGame->controlInterface->activeJoystick->IsDeviceSubtype(4);
        analog->Show(0, 1);
        joystickIsKind3 = 0;
        if (g_TrackGame->controlInterface->activeJoystick)
            joystickIsKind3 = g_TrackGame->controlInterface->activeJoystick->deviceKind == 3;
        ShowGroup(0x12f, joystickIsKind3);
        UpdateBoundValues(0);
        inputWaitPending = 0;
        UpdateBoundValues(0);
        break;
    }
    case 11: // UIControl::OnChar (0x00472320): event->key is the WM_CHAR character
    case 12: // UIControl::OnKeyDown (0x004723d0): event->key is the WM_KEYDOWN virtual key
        event->param = 0;
        break;
    case 3:
        if (_stricmp("InputDeviceDDL", event->controlName) != 0 && _stricmp("ListboxScroll", event->controlName) != 0) {
            Sound* sound = FindSectionObject("Ratchet03");
            sound->SetVolume(guiManager->soundVolume, 0);
            if (sound)
                sound->PlayWithOptions(0, 0, 0);
        }
        break;
    case 16:
    case 17:
        if (_stricmp("InputDeviceDDL", event->controlName) != 0 && _stricmp("ListboxScroll", event->controlName) != 0) {
            Sound* sound = FindSectionObject("Ratchet03");
            if (sound)
                sound->Stop(0);
        }
        break;
    case kDialogListSelect:
        if (waitingForInput || inputWaitPending)
            break;
        if (_stricmp("InputDeviceDDL", event->controlName) == 0) {
            g_TrackGame->controlSetup->currentDevice =
                DropDownListBox(FindControl("InputDeviceDDL", kControlDropDownList))->GetRowData(-1);
            ListMappedKeys();
        } else if (_stricmp("MapKeyListBox", event->controlName) == 0 || _stricmp("ActionListBox", event->controlName) == 0) {
            int row = static_cast<UIListBox*>(event->control)->GetSelectedRow();
            UIListBox* keys = static_cast<UIListBox*>(FindControl("MapKeyListBox", kControlListBox));
            g_TrackGame->LoadResourceString(0x1c2, text, 128);
            keys->SetRowText(row, text);
            EnableGroup(0x65, 0);
            EnableGroup(0xca, 0);
            EnableGroup(0x12f, 0);
            if (g_TrackGame->controlInterface->activeJoystick) {
                for (i = 0; i < 6; i++)
                    axisValuesAtWait[i] = g_TrackGame->controlInterface->activeJoystick->GetAxisValue(i);
            }
            inputWaitPending = 1;
            AddTimer(0, 0xfa, 0);
        }
        break;
    case kDialogTimer:
        inputWaitPending = 0;
        if (!waitingForInput)
            waitingForInput = 1;
        MapMovedInput();
        break;
    case kDialogClose:
        sprintf(path, "%s\\%s\\%s", "ui\\profile", g_TrackGame->mode.profileName, "control.ctl");
        g_TrackGame->controlSetup->ApplyDevice(path, -1);
        break;
    }
}

// 0x004b3410
void OptControlsDlg::ListMappedKeys()
{
    char text[128];
    UIListBox* keys = static_cast<UIListBox*>(FindControl("MapKeyListBox", kControlListBox));
    keys->RemoveAllRows();
    for (int i = 0; i < 14; i++) {
        g_TrackGame->controlSetup->GetAssignmentName(g_TrackGame->controlSetup->currentDevice, i, text);
        keys->AddRow(text, i, 0);
    }
}

// 0x004b3470
void OptControlsDlg::SyncValues(int save)
{
    if (save) {
        if (g_TrackGame->controlSetup)
            g_TrackGame->controlSetup->currentDevice =
                DropDownListBox(FindControl("InputDeviceDDL", kControlDropDownList))->GetRowData(-1);
    } else if (g_TrackGame->controlSetup) {
        DropDownListBox(FindControl("InputDeviceDDL", kControlDropDownList))->SelectRowByData(g_TrackGame->controlSetup->currentDevice);
        ListMappedKeys();
    }
}

// 0x004b3500
void OptGarageDlg::HandleEvent(DialogEvent* event)
{
    switch (event->kind) {
    case kDialogInit: {
        FindControl("TxtUnused", kControlAny)->wordWrap = 1;
        FillCurveList();
        ShowCurve();
        UpdateBoundValues(0);
        GameObjectIterator controls(controlContainer, 1, "UIControl");
        GameObject* control;
        while ((control = controls.Next()) != 0)
            ((UIControl*)control)->SetEnabled(0);
        break;
    }
    case kDialogCommand:
        if (_stricmp("CurveLeft", event->controlName) == 0) {
            UIListBox* curves = DropDownListBox(FindControl("DDLCurves", kControlDropDownList));
            int rows = curves->rowCount;
            curves->SelectRow((curves->GetSelectedRow() + rows - 1) % rows);
            curves->ReportClick(0);
        } else if (_stricmp("CurveRight", event->controlName) == 0) {
            UIListBox* curves = DropDownListBox(FindControl("DDLCurves", kControlDropDownList));
            int rows = curves->rowCount;
            curves->SelectRow((curves->GetSelectedRow() + 1) % rows);
            curves->ReportClick(0);
        }
        break;
    case kDialogListSelect:
        if (_stricmp("DDLCurves", event->controlName) == 0) {
            int curve = static_cast<UIListBox*>(event->control)->GetRowData(-1);
            (&g_EditedGameSettings.garageCurveChoice.curve125cc)[BikeClassOf(g_EditedGarageSettings.engineSize)] = curve;
            TrackGame* game = g_TrackGame;
            for (int band = 0; band < 11; band++) {
                if (curve < 3)
                    g_EditedGarageSettings.eqBands[band] =
                        game->ui->standardCurves[BikeClassOf(g_EditedGarageSettings.engineSize)][curve][band];
                else
                    g_EditedGarageSettings.eqBands[band] =
                        game->mode.customGarageCurves[BikeClassOf(g_EditedGarageSettings.engineSize)][curve - 3][band];
            }
            ShowCurve();
        }
        break;
    case 3:
        if (_stricmp("DDLCurves", event->controlName) != 0) {
            Sound* sound = FindSectionObject("Ratchet03");
            sound->SetVolume(guiManager->soundVolume, 0);
            if (sound)
                sound->PlayWithOptions(0, 0, 0);
            if (strlen(event->controlName) > 5 && _strnicmp(event->controlName, "SldEQ", 5) == 0)
                EqSliderMoved(event->control);
        }
        break;
    case 16:
    case 17:
        if (_stricmp("DDLCurves", event->controlName) != 0) {
            Sound* sound = FindSectionObject("Ratchet03");
            if (sound)
                sound->Stop(0);
            if (strlen(event->controlName) > 5 && _strnicmp(event->controlName, "SldEQ", 5) == 0)
                EqSliderMoved(event->control);
        }
        break;
    }
}

// 0x004b38f0
void OptGarageDlg::FillCurveList()
{
    char format[32];
    char text[128];
    char engine[128];
    char standard[128];
    char custom[128];
    g_TrackGame->LoadResourceString(0x146a, format, 127);
    sprintf(engine, format, g_BikeClassEngineSizes[BikeClassOf(g_EditedGarageSettings.engineSize)]);
    g_TrackGame->LoadResourceString(0x146b, standard, 127);
    g_TrackGame->LoadResourceString(0x146c, custom, 127);
    UIListBox* curves = DropDownListBox(FindControl("DDLCurves", kControlDropDownList));
    curves->RemoveAllRows();
    for (int i = 0; i < 6; i++) {
        if (i < 3)
            sprintf(text, "%dcc (%s) %s #%d", g_EditedGarageSettings.engineSize, engine, standard, i + 1);
        else
            sprintf(text, "%dcc (%s) %s #%d", g_EditedGarageSettings.engineSize, engine, custom, i - 2);
        curves->AddRow(text, i, 0);
    }
    curves->SelectRowByData((&g_EditedGameSettings.garageCurveChoice.curve125cc)[BikeClassOf(g_EditedGarageSettings.engineSize)]);
}

// 0x004b3aa0
void OptGarageDlg::EqSliderMoved(UIControl* slider)
{
    int bikeClass = BikeClassOf(g_EditedGarageSettings.engineSize);
    int band = slider->attachId;
    int value = static_cast<UIScrollBar*>(slider)->ScaleThumbPosition(g_TrackGame->ui->maxRange[bikeClass] - g_TrackGame->ui->minRange[bikeClass]);
    value += g_TrackGame->ui->minRange[bikeClass];
    int level = __min(g_EditedGarageSettings.eqBands[band] + (g_TrackGame->ui->hpSum[bikeClass] - curveSum),
                      __min(value, g_TrackGame->ui->bandMaxima[bikeClass][band]));
    g_EditedGarageSettings.eqBands[band] = level;
    int custom = DropDownListBox(FindControl("DDLCurves", kControlDropDownList))->GetRowData(-1) - 3;
    g_TrackGame->mode.customGarageCurves[bikeClass][custom][band] = level;
    ShowCurve();
}

// 0x004b3bc0
void OptGarageDlg::ShowCurve()
{
    char name[128];
    char text[128];
    int bikeClass = BikeClassOf(g_EditedGarageSettings.engineSize);
    curveSum = 0;
    int curve = DropDownListBox(FindControl("DDLCurves", kControlDropDownList))->GetRowData(-1);
    if (curve < 3) {
        FindControl("TxtUnused", kControlAny)->Show(0, 1);
        FindControl("HPUnused", kControlAny)->Show(0, 1);
    } else {
        FindControl("TxtUnused", kControlAny)->Show(1, 1);
        FindControl("HPUnused", kControlAny)->Show(1, 1);
    }
    int* level;
    int i;
    for (i = 1, level = g_EditedGarageSettings.eqBands; i - 1 < 11; i++, level++) {
        sprintf(name, "Txt%d", i);
        sprintf(text, "%2.1fk", ((i - 1) * g_EditedGarageSettings.bandStep + g_EditedGarageSettings.firstBand) * 0.001f);
        FindControl(name, kControlAny)->SetText(text);
        sprintf(name, "SldEQ%d", i);
        UIScrollBar* slider = static_cast<UIScrollBar*>(FindControl(name, kControlHScrollBar));
        slider->reversed = 1;
        slider->SetSnapStepCount(g_TrackGame->ui->maxRange[bikeClass] - g_TrackGame->ui->minRange[bikeClass] + 1);
        slider->SetThumbPosition(*level - g_TrackGame->ui->minRange[bikeClass],
                                      g_TrackGame->ui->maxRange[bikeClass] - g_TrackGame->ui->minRange[bikeClass]);
        if (curve < 3)
            slider->SetEnabled(0);
        else
            slider->SetEnabled(1);
        curveSum += *level;
        sprintf(name, "HP%d", i);
        sprintf(text, "%d", *level);
        FindControl(name, kControlAny)->SetText(text);
    }
    sprintf(text, "%d", g_TrackGame->ui->hpSum[bikeClass] - curveSum);
    FindControl("HPUnused", kControlAny)->SetText(text);
}

// 0x004b3e70
void OptGarageDlg::SyncValues(int save)
{
    if (save) {
        g_EditedGarageSettings.suspension[0] = (unsigned int)static_cast<UIScrollBar*>(FindControl("SldFrontComp", kControlHScrollBar))->GetScrollValue() * 0.01f;
        g_EditedGarageSettings.suspension[1] = (unsigned int)static_cast<UIScrollBar*>(FindControl("SldFrontDecomp", kControlHScrollBar))->GetScrollValue() * 0.01f;
        g_EditedGarageSettings.suspension[2] = (unsigned int)static_cast<UIScrollBar*>(FindControl("SldRearComp", kControlHScrollBar))->GetScrollValue() * 0.01f;
        g_EditedGarageSettings.suspension[3] = (unsigned int)static_cast<UIScrollBar*>(FindControl("SldRearDecomp", kControlHScrollBar))->GetScrollValue() * 0.01f;
        g_EditedGarageSettings.suspension[4] = (unsigned int)static_cast<UIScrollBar*>(FindControl("SldFrontDamp", kControlHScrollBar))->GetScrollValue() * 0.01f;
        g_EditedGarageSettings.suspension[5] = (unsigned int)static_cast<UIScrollBar*>(FindControl("SldRearDamp", kControlHScrollBar))->GetScrollValue() * 0.01f;
    } else {
        static_cast<UIScrollBar*>(FindControl("SldFrontComp", kControlHScrollBar))->SetThumbPosition((int)(g_EditedGarageSettings.suspension[0] * 100.0f), 100);
        static_cast<UIScrollBar*>(FindControl("SldFrontDecomp", kControlHScrollBar))->SetThumbPosition((int)(g_EditedGarageSettings.suspension[1] * 100.0f), 100);
        static_cast<UIScrollBar*>(FindControl("SldRearComp", kControlHScrollBar))->SetThumbPosition((int)(g_EditedGarageSettings.suspension[2] * 100.0f), 100);
        static_cast<UIScrollBar*>(FindControl("SldRearDecomp", kControlHScrollBar))->SetThumbPosition((int)(g_EditedGarageSettings.suspension[3] * 100.0f), 100);
        static_cast<UIScrollBar*>(FindControl("SldFrontDamp", kControlHScrollBar))->SetThumbPosition((int)(g_EditedGarageSettings.suspension[4] * 100.0f), 100);
        static_cast<UIScrollBar*>(FindControl("SldRearDamp", kControlHScrollBar))->SetThumbPosition((int)(g_EditedGarageSettings.suspension[5] * 100.0f), 100);
    }
}

// 0x004b40a0
void OptMessagesDlg::HandleEvent(DialogEvent* event)
{
    if (event->kind == kDialogInit) {
        static_cast<UIEditBox*>(FindControl("Message1", kControlEditBox))->BindTextBuffer(g_EditedMessages[1], 128);
        static_cast<UIEditBox*>(FindControl("Message2", kControlEditBox))->BindTextBuffer(g_EditedMessages[2], 128);
        static_cast<UIEditBox*>(FindControl("Message3", kControlEditBox))->BindTextBuffer(g_EditedMessages[3], 128);
        static_cast<UIEditBox*>(FindControl("Message4", kControlEditBox))->BindTextBuffer(g_EditedMessages[4], 128);
        static_cast<UIEditBox*>(FindControl("Message5", kControlEditBox))->BindTextBuffer(g_EditedMessages[5], 128);
        static_cast<UIEditBox*>(FindControl("Message6", kControlEditBox))->BindTextBuffer(g_EditedMessages[6], 128);
        static_cast<UIEditBox*>(FindControl("Message7", kControlEditBox))->BindTextBuffer(g_EditedMessages[7], 128);
        static_cast<UIEditBox*>(FindControl("Message8", kControlEditBox))->BindTextBuffer(g_EditedMessages[8], 128);
        static_cast<UIEditBox*>(FindControl("Message9", kControlEditBox))->BindTextBuffer(g_EditedMessages[9], 128);
        static_cast<UIEditBox*>(FindControl("Message0", kControlEditBox))->BindTextBuffer(g_EditedMessages[0], 128);
        UpdateBoundValues(0);
        GameObjectIterator controls(controlContainer, 1, "UIControl");
        GameObject* control;
        while ((control = controls.Next()) != 0)
            ((UIControl*)control)->SetEnabled(0);
    }
}

// TrackGame's settings blocks (see OptionProcs.h).
static inline TrackGameInterfaceOptions* InterfaceOptionsOf(TrackGame* game)
{
    return (TrackGameInterfaceOptions*)((char*)game + 0xc24);
}

static inline TrackGameSoundOptions* SoundOptionsOf(TrackGame* game)
{
    return (TrackGameSoundOptions*)((char*)game + 0xf98);
}

static inline TrackGameGraphicsOptions* GraphicsOptionsOf(TrackGame* game)
{
    return (TrackGameGraphicsOptions*)&game->mode.displayModeIndex;
}

static inline TrackGameControlOptions* ControlOptionsOf(TrackGame* game)
{
    return (TrackGameControlOptions*)((char*)game + 0xfe0);
}

static inline TrackGameGarageOptions* GarageOptionsOf(TrackGame* game)
{
    return (TrackGameGarageOptions*)game->mode.garageOptions;
}

static inline char (*UnknownMessagesOf(TrackGame* game))[128]
{
    return (char (*)[128])((char*)game + 0x19d4);
}

// 0x004b4280
void OptionsDlg::HandleEvent(DialogEvent* event)
{
    switch (event->kind) {
    case kDialogInit: {
        TrackGame* game = g_TrackGame;
        g_EditedGarageSettings = *GarageOptionsOf(game);
        g_EditedGameSettings = *InterfaceOptionsOf(game);
        g_EditedSoundSettings = *SoundOptionsOf(game);
        g_EditedGraphicsSettings = *GraphicsOptionsOf(game);
        g_EditedControlSettings = *ControlOptionsOf(game);
        memcpy(g_EditedMessages, UnknownMessagesOf(game), sizeof(g_EditedMessages));
        gameSettingsPage = 0;
        graphicsPage = 0;
        soundPage = 0;
        controlsPage = 0;
        messagesPage = 0;
        garagePage = 0;
        UIMultiState* tab = static_cast<UIMultiState*>(FindControl("GameSettings", kControlRadioButton));
        tab->SetStateTextFromResource(0, g_TrackGame->resourceInstance, 0x13dd);
        tab->SetStateTextFromResource(1, g_TrackGame->resourceInstance, 0x13dd);
        tab->SetTextAlign(kTextAlignCenter | kTextAlignBottom);
        tab = static_cast<UIMultiState*>(FindControl("Graphics", kControlRadioButton));
        tab->SetStateTextFromResource(0, g_TrackGame->resourceInstance, 0x13de);
        tab->SetStateTextFromResource(1, g_TrackGame->resourceInstance, 0x13de);
        tab->SetTextAlign(kTextAlignCenter | kTextAlignBottom);
        tab = static_cast<UIMultiState*>(FindControl("Sound", kControlRadioButton));
        tab->SetStateTextFromResource(0, g_TrackGame->resourceInstance, 0x13df);
        tab->SetStateTextFromResource(1, g_TrackGame->resourceInstance, 0x13df);
        tab->SetTextAlign(kTextAlignCenter | kTextAlignBottom);
        tab = static_cast<UIMultiState*>(FindControl("Controls", kControlRadioButton));
        tab->SetStateTextFromResource(0, g_TrackGame->resourceInstance, 0x13e0);
        tab->SetStateTextFromResource(1, g_TrackGame->resourceInstance, 0x13e0);
        tab->SetTextAlign(kTextAlignCenter | kTextAlignBottom);
        tab = static_cast<UIMultiState*>(FindControl("Messages", kControlRadioButton));
        tab->SetStateTextFromResource(0, g_TrackGame->resourceInstance, 0x13e1);
        tab->SetStateTextFromResource(1, g_TrackGame->resourceInstance, 0x13e1);
        tab->SetTextAlign(kTextAlignCenter | kTextAlignBottom);
        tab = static_cast<UIMultiState*>(FindControl("Garage", kControlRadioButton));
        tab->SetStateTextFromResource(0, g_TrackGame->resourceInstance, 0x13e2);
        tab->SetStateTextFromResource(1, g_TrackGame->resourceInstance, 0x13e2);
        tab->SetTextAlign(kTextAlignCenter | kTextAlignBottom);
        if (event->param == 1) {
            OpenPage(3);
            static_cast<UIRadioButton*>(FindControl("Controls", kControlRadioButton))->SelectInGroup(0);
        } else if (event->param == 2) {
            OpenPage(5);
            static_cast<UIRadioButton*>(FindControl("Garage", kControlRadioButton))->SelectInGroup(0);
        } else {
            OpenPage(0);
            static_cast<UIRadioButton*>(FindControl("GameSettings", kControlRadioButton))->SelectInGroup(0);
        }
        if (g_TrackGame->InProCircuitCareer())
            FindControl("Restore", kControlAny)->Show(0, 1);
        break;
    }
    case kDialogCommand:
        if (_stricmp("Back", event->controlName) == 0) {
            if (gameSettingsPage) {
                gameSettingsPage->Release();
                gameSettingsPage = 0;
            }
            if (graphicsPage) {
                graphicsPage->Release();
                graphicsPage = 0;
            }
            if (soundPage) {
                soundPage->Release();
                soundPage = 0;
            }
            if (controlsPage) {
                controlsPage->Release();
                controlsPage = 0;
            }
            if (messagesPage) {
                messagesPage->Release();
                messagesPage = 0;
            }
            if (garagePage) {
                garagePage->Release();
                garagePage = 0;
            }
            event->dialog->EndDialog(0);
            event->handled = 1;
        } else if (_stricmp("GameSettings", event->controlName) == 0) {
            OpenPage(0);
        } else if (_stricmp("Graphics", event->controlName) == 0) {
            OpenPage(1);
        } else if (_stricmp("Sound", event->controlName) == 0) {
            OpenPage(2);
        } else if (_stricmp("Controls", event->controlName) == 0) {
            OpenPage(3);
        } else if (_stricmp("Messages", event->controlName) == 0) {
            OpenPage(4);
        } else if (_stricmp("Garage", event->controlName) == 0) {
            OpenPage(5);
        } else if (_stricmp("Restore", event->controlName) == 0) {
            GlobalSettingsDlg* dialog = new(__FILE__, 979) GlobalSettingsDlg;
            event->gui->ShowDialog(dialog, 0, kShowModalGrab | kShowDim, 0, this, 0, 0, 1);
        } else if (_stricmp("Help", event->controlName) == 0) {
            g_TrackGame->mode.OpenHelp("MCM2HELP", 0);
        } else if (_stricmp("Advanced", event->controlName) == 0) {
            if (graphicsPage)
                graphicsPage->UpdateBoundValues(1);
            OptAdvancedGraphicsDlg* dialog = new(__FILE__, 987) OptAdvancedGraphicsDlg;
            event->gui->ShowDialog(dialog, 0, kShowModalGrab | kShowDim, 0, this, 0, 0, 1);
        }
        break;
    case 9:
        if (event->code == 0x51) {
            TrackGame* game = g_TrackGame;
            g_EditedGarageSettings = *GarageOptionsOf(game);
            g_EditedGameSettings = *InterfaceOptionsOf(game);
            g_EditedSoundSettings = *SoundOptionsOf(game);
            g_EditedGraphicsSettings = *GraphicsOptionsOf(game);
            g_EditedControlSettings = *ControlOptionsOf(game);
            memcpy(g_EditedMessages, UnknownMessagesOf(game), sizeof(g_EditedMessages));
            if (gameSettingsPage)
                gameSettingsPage->UpdateBoundValues(0);
            if (graphicsPage)
                graphicsPage->UpdateBoundValues(0);
            if (soundPage) {
                soundPage->UpdateBoundValues(0);
                soundPage->ApplySoundSettings();
            }
            if (controlsPage)
                controlsPage->UpdateBoundValues(0);
            if (messagesPage)
                messagesPage->UpdateBoundValues(0);
            if (garagePage) {
                garagePage->UpdateBoundValues(0);
                garagePage->FillCurveList();
                garagePage->ShowCurve();
            }
            KrustyUI* ui = g_TrackGame->ui;
            int count = ui->bikeCount;
            for (int i = 0; i < count; i++) {
                if (((OptionsBikeRecord*)ui->bikes)[i].engineSize == 0xfa) {
                    g_TrackGame->mode.racerChoice.bikeIndex = i; // TrackGame+0x1fb0
                    break;
                }
            }
            NotifyParent(0x51, 9);
        } else if (event->code == 0x52) {
            if (graphicsPage)
                graphicsPage->UpdateBoundValues(0);
        }
        break;
    case kDialogClose:
        *GarageOptionsOf(g_TrackGame) = g_EditedGarageSettings;
        *InterfaceOptionsOf(g_TrackGame) = g_EditedGameSettings;
        *SoundOptionsOf(g_TrackGame) = g_EditedSoundSettings;
        *GraphicsOptionsOf(g_TrackGame) = g_EditedGraphicsSettings;
        *ControlOptionsOf(g_TrackGame) = g_EditedControlSettings;
        memcpy(UnknownMessagesOf(g_TrackGame), g_EditedMessages, sizeof(g_EditedMessages));
        guiManager->uiAnimations = g_EditedGameSettings.uiAnimations;
        if (parentDialog)
            parentDialog->animatesControls = g_EditedGameSettings.uiAnimations;
        break;
    }
}

// 0x004b4ab0
void OptionsDlg::OpenPage(int page)
{
    CameraRect area;
    area.left = 20;
    area.top = 35;
    area.right = 620;
    area.bottom = 395;
    if (gameSettingsPage && page != 0) {
        gameSettingsPage->Release();
        gameSettingsPage = 0;
    }
    if (graphicsPage && page != 1) {
        graphicsPage->Release();
        graphicsPage = 0;
    }
    if (soundPage && page != 2) {
        soundPage->Release();
        soundPage = 0;
    }
    if (controlsPage && page != 3) {
        controlsPage->Release();
        controlsPage = 0;
    }
    if (messagesPage && page != 4) {
        messagesPage->Release();
        messagesPage = 0;
    }
    if (garagePage && page != 5) {
        garagePage->Release();
        garagePage = 0;
    }
    switch (page) {
    case 0:
        if (!gameSettingsPage) {
            gameSettingsPage = new(__FILE__, 1066) OptGameSettingsDlg;
            g_TrackGame->ui->gui->ShowDialog(gameSettingsPage, 0, kShowInParent, &area, this, 0, 0, 1);
        }
        break;
    case 1:
        if (!graphicsPage) {
            graphicsPage = new(__FILE__, 1072) OptGraphicsDlg;
            g_TrackGame->ui->gui->ShowDialog(graphicsPage, 0, kShowInParent, &area, this, 0, 0, 1);
        }
        break;
    case 2:
        if (!soundPage) {
            soundPage = new(__FILE__, 1078) OptSoundDlg;
            g_TrackGame->ui->gui->ShowDialog(soundPage, 0, kShowInParent, &area, this, 0, 0, 1);
        }
        break;
    case 3:
        if (!controlsPage) {
            controlsPage = new(__FILE__, 1084) OptControlsDlg;
            g_TrackGame->ui->gui->ShowDialog(controlsPage, 0, kShowInParent, &area, this, 0, 0, 1);
        }
        break;
    case 4:
        if (!messagesPage) {
            messagesPage = new(__FILE__, 1090) OptMessagesDlg;
            g_TrackGame->ui->gui->ShowDialog(messagesPage, 0, kShowInParent, &area, this, 0, 0, 1);
        }
        break;
    case 5:
        if (!garagePage) {
            garagePage = new(__FILE__, 1096) OptGarageDlg;
            g_TrackGame->ui->gui->ShowDialog(garagePage, 0, kShowInParent, &area, this, 0, 0, 1);
        }
        break;
    }
}

extern "C" __declspec(dllimport) int __stdcall CopyFileA(const char* from, const char* to, int failIfExists);

// 0x004b4e70
void GlobalSettingsDlg::HandleEvent(DialogEvent* event)
{
    switch (event->kind) {
    case 9:
        if (event->code == 0x60) {
            char name[128];
            char profile[260];
            char preset[260];
            int choice = static_cast<UIRadioButton*>(FindControl("ButFactory", kControlRadioButton))->GetGroupSelection();
            strcpy(name, g_TrackGame->mode.profileName);
            if (choice == 1) {
                g_TrackGame->mode.ResetDefaults();
                sprintf(preset, "%s\\%s", "ui", "preset.ctl");
                sprintf(profile, "%s\\%s\\%s", "ui\\profile", name, "control.ctl");
                CopyFileA(preset, profile, 0);
                g_TrackGame->mode.LoadControllerChoice();
                g_TrackGame->mode.SaveProfile();
                g_TrackGame->controlSetup->ApplyDevice(profile, -1);
            } else if (choice == 2) {
                UIListBox* profiles = static_cast<UIListBox*>(FindControl("LstProfiles", kControlListBox));
                UIListBoxRow* entry = &profiles->rowTable[profiles->GetSelectedRow()];
                strcpy(g_TrackGame->mode.profileName, entry->text);
                g_TrackGame->mode.LoadProfile();
            }
            strcpy(g_TrackGame->mode.profileName, name);
            EndDialog(0x51);
        } else if (event->code == 0x61) {
            EndDialog(0);
        }
        break;
    case kDialogInit:
        ListOtherProfiles();
        FindControl("LstProfiles", kControlListBox)->Show(0, 1);
        break;
    case kDialogCommand:
        if (_stricmp("ButFactory", event->controlName) == 0) {
            FindControl("LstProfiles", kControlListBox)->Show(0, 1);
        } else if (_stricmp("ButCopyUser", event->controlName) == 0) {
            FindControl("LstProfiles", kControlListBox)->Show(1, 1);
        } else if (_stricmp("ButCancel", event->controlName) == 0) {
            EndDialog(0);
        } else if (_stricmp("ButLoad", event->controlName) == 0) {
            ConfirmRestoreDlg* dialog = new(__FILE__, 1123) ConfirmRestoreDlg;
            guiManager->ShowDialog(dialog, 0, kShowModalGrab | kShowDim, 0,
                                              this, 0, 0, 1);
        }
        break;
    }
}

// 0x004b51a0
void GlobalSettingsDlg::ListOtherProfiles()
{
    char name[260];
    int count = 0;
    UIListBox* profiles = static_cast<UIListBox*>(FindControl("LstProfiles", kControlAny));
    profiles->RemoveAllRows();
    g_TrackGame->profileDirectory->SetDirectory("ui\\profile");
    g_TrackGame->profileDirectory->SetPattern("*", 0);
    g_TrackGame->profileDirectory->Scan();
    g_TrackGame->profileDirectory->CurrentName(name);
    if (name[0] && strcmp(g_TrackGame->mode.profileName, name) != 0) {
        profiles->AddRow(name, 0, 0);
        count = 1;
    }
    while (g_TrackGame->profileDirectory->NextName(name)) {
        if (name[0] && strcmp(g_TrackGame->mode.profileName, name) != 0) {
            profiles->AddRow(name, 0, 0);
            count++;
        }
    }
    profiles->Sort(1);
    profiles->SetRowTextColor(0xfeb97a, -1);
    profiles->SetSelectColor(0xffffff);
    profiles->SetSelectBoxColor(0xfeb97a);
    if (count) {
        profiles->SelectRowByText(g_TrackGame->mode.profileName);
    } else {
        UIControl* copy = FindControl("ButCopyUser", kControlRadioButton);
        copy->SetEnabled(0);
        copy->SetFontColor(0x757575);
    }
}

// 0x004b5380
void ConfirmRestoreDlg::HandleEvent(DialogEvent* event)
{
    switch (event->kind) {
    case kDialogInit: {
        UIControl* control = FindControl("ButLeft", kControlAny);
        control->SetTextFromResource(g_TrackGame->resourceInstance, 0x13e9);
        control = FindControl("ButRight", kControlAny);
        control->SetTextFromResource(g_TrackGame->resourceInstance, 0x13dc);
        control = FindControl("ButMiddle", kControlButton);
        control->Show(0, 1);
        control = FindControl("TitleText", kControlStaticText);
        control->SetTextFromResource(g_TrackGame->resourceInstance, 0x14c9);
        UIControl* prompt = FindControl("TxtPrompt", kControlStaticText);
        prompt->wordWrap = 1;
        prompt->SetTextFromResource(g_TrackGame->resourceInstance, 0x14ca);
        break;
    }
    case kDialogCommand:
        if (_stricmp("ButLeft", event->controlName) == 0) {
            event->dialog->EndDialog(0x60);
            event->handled = 1;
        } else if (_stricmp("ButRight", event->controlName) == 0) {
            event->dialog->EndDialog(0x61);
            event->handled = 1;
        }
        break;
    }
}

// 0x004b54c0
void OptControlsDlg::ColorListRows()
{
    UIListBox* list;
    int i;
    if (g_TrackGame->controlSetup->currentDevice == 1) {
        list = static_cast<UIListBox*>(FindControl("MapKeyListBox", kControlListBox));
        for (i = 0; i < 4; i++)
            list->SetItemBoxColor(0x5555ff, i);
        list = static_cast<UIListBox*>(FindControl("ActionListBox", kControlListBox));
        for (i = 0; i < 4; i++)
            list->SetItemBoxColor(0x5555ff, i);
    } else {
        list = static_cast<UIListBox*>(FindControl("MapKeyListBox", kControlListBox));
        for (i = 0; i < 4; i++)
            list->SetItemBoxColor(0xff000000, i);
        list = static_cast<UIListBox*>(FindControl("ActionListBox", kControlListBox));
        for (i = 0; i < 4; i++)
            list->SetItemBoxColor(0xff000000, i);
    }
}

// 0x004b5570
int GetInputText(int row, int kind, int code, char* text)
{
    strcpy(text, "");
    if (row < 4 && kind != 0)
        return 0;
    return g_TrackGame->controlSetup->FormatAssignmentName(kind, code, text);
}

// 0x004b55d0
int OptControlsDlg::OnControlPress(ControlEvent* event, InputButtonState* entry)
{
    if (!waitingForInput)
        return GameObject::OnControlPress(event, entry);
    return 1;
}

// 0x004b5600
int OptControlsDlg::OnControlRelease(ControlEvent* event, InputButtonState* entry)
{
    int other;
    char text[128];
    if (!waitingForInput)
        return GameObject::OnControlRelease(event, entry);
    if (event->kind == 0 && event->control == 1) {
        UIListBox* keys = static_cast<UIListBox*>(FindControl("MapKeyListBox", kControlListBox));
        int row = keys->GetSelectedRow();
        g_TrackGame->controlSetup->GetAssignmentName(g_TrackGame->controlSetup->currentDevice, row, text);
        keys->SetRowText(row, text);
        EndInputWait();
        return 1;
    } else {
        UIListBox* keys = static_cast<UIListBox*>(FindControl("MapKeyListBox", kControlListBox));
        int row = keys->GetSelectedRow();
        if (!GetInputText(row, event->kind, event->control, text))
            return 1;
        if (g_TrackGame->controlSetup->FindDuplicateAssignment(row, event->kind, event->control, &other)) {
            keys->SetRowText(other, "");
            g_TrackGame->controlSetup->SetAssignment(g_TrackGame->controlSetup->currentDevice, other, -1, 0);
        }
        keys->SetRowText(row, text);
        g_TrackGame->controlSetup->SetAssignment(g_TrackGame->controlSetup->currentDevice, row, event->kind, event->control);
    }
    EndInputWait();
    return 1;
}

// 0x004b5760
void OptControlsDlg::MapMovedInput()
{
    JoystickDevice* joystick = g_TrackGame->controlInterface->activeJoystick;
    MouseDevice* mouse = g_TrackGame->controlInterface->mouse;
    UIListBox* keys = static_cast<UIListBox*>(FindControl("MapKeyListBox", kControlListBox));
    int row = keys->GetSelectedRow();
    int code;
    int kind;
    int other;
    char text[128];
    if (row >= 5)
        return;
    if (joystick) {
        for (int i = 0; i < 6; i++) {
            float delta = joystick->GetAxisValue(i) - axisValuesAtWait[i];
            if (delta < 0.0f)
                delta = -delta;
            if (delta > 16384.0f) {
                switch (i) {
                case 0:
                    code = -3;
                    break;
                case 1:
                    code = -5;
                    break;
                case 2:
                    code = -7;
                    break;
                case 3:
                    code = -9;
                    break;
                case 4:
                    code = -11;
                    break;
                case 5:
                    code = -13;
                    break;
                }
                kind = 2;
                goto found;
            }
        }
    }
    if (!mouse)
        return;
    if (mouse->IsControlDown(-3, kModifierAny, 0) || mouse->IsControlDown(-2, kModifierAny, 0)) {
        code = -3;
        kind = 1;
    } else if (mouse->IsControlDown(-5, kModifierAny, 0) || mouse->IsControlDown(-4, kModifierAny, 0)) {
        code = -5;
        kind = 1;
    } else {
        return;
    }
found:
    if (row % 2)
        row--;
    if (g_TrackGame->controlSetup->FindDuplicateAssignment(row, kind, code, &other)) {
        keys->SetRowText(other, "");
        g_TrackGame->controlSetup->SetAssignment(g_TrackGame->controlSetup->currentDevice, other, -1, 0);
        if (other < 4) {
            g_TrackGame->controlSetup->SetAssignment(g_TrackGame->controlSetup->currentDevice, other + 1, -1, 0);
            keys->SetRowText(other + 1, "");
        }
    }
    g_TrackGame->controlSetup->SetAssignment(g_TrackGame->controlSetup->currentDevice, row, kind, code);
    g_TrackGame->controlSetup->GetAssignmentName(g_TrackGame->controlSetup->currentDevice, row, text);
    keys->SetRowText(row, text);
    if (row < 4) {
        g_TrackGame->controlSetup->SetAssignment(g_TrackGame->controlSetup->currentDevice, row + 1, kind, code);
        keys->SetRowText(row + 1, text);
    }
    EndInputWait();
}

// 0x004b5a20
void OptControlsDlg::EndInputWait()
{
    waitingForInput = 0;
    RemoveTimers(0);
    EnableGroup(0x65, 1);
    EnableGroup(0xca, 1);
    EnableGroup(0x12f, 1);
}
