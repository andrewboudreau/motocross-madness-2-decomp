// DeviceSetup.cpp (provisional name). The control-layout unit
// 0x00448960..0x00449e60, after the DirectX probe 0x00448560 and before
// dirlist.cpp (0x00449ea6). No __FILE__ or RTTI: the file name and the
// function names are ours. The object is TrackGame+0x33fc
// (ControlSetup, TrackGame.h); its control file is the
// profile's "control.ctl" (UiInfo.cpp).

#include <windows.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "DeviceSetup.h"

#include "ControlInterface.h"
#include "JoystickDevice.h"
#include "KeyboardDevice.h"
#include "MouseDevice.h"
#include "TrackGame.h"

// 0x00448960
ControlSetup::ControlSetup()
{
    for (int device = 0; device < 8; device++) {
        for (int row = 0; row < 14; row++) {
            assignments[device][row].kind = -1;
            assignments[device][row].code = -1;
        }
    }
}

// 0x00448990: reads the current device and every assignment.
void ControlSetup::LoadControlFile(const char* path)
{
    currentDevice = ReadIniInt("Setup", "CurrentInputDevice", 0, path);
    for (int device = 0; device < 8; device++)
        for (int row = 0; row < 14; row++)
            LoadAssignment(device, row, path);
}

// 0x004489e0: writes the current device and every assignment.
void ControlSetup::SaveControlFile(const char* path)
{
    char value[0x80];

    sprintf(value, "%d", currentDevice);
    WriteIniString("Setup", "CurrentInputDevice", value, path);
    for (int device = 0; device < 8; device++)
        for (int row = 0; row < 14; row++)
            SaveAssignment(device, row, path);
}

// 0x00448a50: an assignment is "<kind digit>,<code>"; "NONE" or empty
// leaves it unassigned.
void ControlSetup::LoadAssignment(int device, int row, const char* path)
{
    char value[0x80];
    char key[0x80];
    char section[0x80];
    char kind[0x80];

    sprintf(section, "Controller%d", device);
    sprintf(key, "Key%d", row);
    ReadIniString(section, key, "NONE", value, 0x80, path);
    if (strcmp(value, "NONE") == 0 || strcmp(value, "") == 0) {
        assignments[device][row].kind = -1;
        assignments[device][row].code = 0;
        return;
    }
    sprintf(kind, "%c", value[0]);
    assignments[device][row].kind = atoi(kind);
    assignments[device][row].code = atoi(strchr(value, ',') + 1);
}

// 0x00448bc0
void ControlSetup::SaveAssignment(int device, int row, const char* path)
{
    char value[0x80];
    char key[0x80];
    char section[0x80];

    if (assignments[device][row].kind == -1)
        strcpy(value, "");
    else
        sprintf(value, "%d,%d", assignments[device][row].kind, assignments[device][row].code);
    sprintf(section, "Controller%d", device);
    sprintf(key, "Key%d", row);
    WriteIniString(section, key, value, path);
}

// 0x00448c90
void ControlSetup::SetAssignment(int device, int row, int kind, int code)
{
    assignments[device][row].kind = kind;
    assignments[device][row].code = code;
}

// 0x00448cc0: whether another row of the current device already has this
// assignment (its row in `other`).
int ControlSetup::FindDuplicateAssignment(int row, int kind, int code, int* other)
{
    if (assignments[currentDevice][row].kind == kind && assignments[currentDevice][row].code == code)
        return 0;
    for (int i = 0; i < 14; i++) {
        if (assignments[currentDevice][i].kind == kind && assignments[currentDevice][i].code == code) {
            *other = i;
            return 1;
        }
    }
    return 0;
}

// 0x00448d30
int ControlSetup::BindAxis(ControlBinding* binding, int kind,
                                                      int code, int code2)
{
    if (code == -1)
        return 0;
    if (code2 == -1)
        return 0;
    switch (kind) {
    case 2:
        if (g_TrackGame->controlInterface->activeJoystick)
            g_TrackGame->controlInterface->activeJoystick->AttachAxisBinding(binding, 0.018f,
                                                                                0.01f);
        break;
    case 1:
        if (g_TrackGame->controlInterface->mouse) {
            switch (code) {
            case -3:
                g_TrackGame->controlInterface->mouse->AttachBinding(binding);
                return 1;
            case -5:
                g_TrackGame->controlInterface->mouse->AttachBinding(binding);
                return 1;
            }
            return 1;
        }
        break;
    case 0:
        g_TrackGame->controlInterface->keyboard->BindKeys(binding, code, code2, 0.018f,
                                                                      0.01f);
        return 1;
    }
    return 0;
}

// 0x00448df0
int ControlSetup::BindButton(int control, int code, int kind)
{
    if (code == -1 || code < 0)
        return 0;
    switch (kind) {
    case 2: {
        ControlInterface* controls = g_TrackGame->controlInterface;
        if (controls->activeJoystick)
            g_TrackGame->controlMapping->SetJoystickButton(control, code,
                                                               controls->activeJoystickIndex);
        break;
    }
    case 1:
        if (g_TrackGame->controlInterface->mouse)
            g_TrackGame->controlMapping->SetMouseButton(control, code);
        break;
    case 0:
        g_TrackGame->controlMapping->SetKey(control, code);
        break;
    }
    return 0;
}

// Joystick axis of an axis direction code (-3 ... -13).
static inline int AxisOfCode(int code)
{
    switch (code) {
    case -3:
        return 0;
    case -5:
        return 1;
    case -7:
        return 2;
    case -9:
        return 3;
    case -11:
        return 4;
    case -13:
        return 5;
    }
    return 1;
}

// 0x00448e90: installs the assignments of device `device` (the current one
// when -1): the steering and throttle bindings, an optional third axis and
// the button mapping of rows 4-13.
void ControlSetup::ApplyDevice(const char* path, int device)
{
    if (g_TrackGame->controlMapping)
        g_TrackGame->controlMapping->Clear();
    if (device != -1)
        currentDevice = device;
    g_TrackGame->steerBinding.Unbind();
    g_TrackGame->leanBinding.Unbind();
    g_TrackGame->throttleBinding.Unbind();

    g_TrackGame->steerBinding =
        ControlBinding(-1.0f, 1.0f, 0.0f, g_TrackGame->controlInterface->NextBindingId(),
                              AxisOfCode(assignments[currentDevice][0].code), 0.04f);
    g_TrackGame->leanBinding =
        ControlBinding(-1.0f, 1.0f, 0.0f, g_TrackGame->controlInterface->NextBindingId(),
                              AxisOfCode(assignments[currentDevice][2].code), 0.0f);
    BindAxis(&g_TrackGame->steerBinding, assignments[currentDevice][0].kind,
                          assignments[currentDevice][0].code, assignments[currentDevice][1].code);
    BindAxis(&g_TrackGame->leanBinding, assignments[currentDevice][2].kind,
                          assignments[currentDevice][2].code, assignments[currentDevice][3].code);

    if (assignments[currentDevice][4].kind == 2 && assignments[currentDevice][4].code < 0) {
        if (assignments[currentDevice][4].code == -6 || assignments[currentDevice][4].code == -7) {
            g_TrackGame->throttleBinding = ControlBinding(
                0.0f, 1.0f, 0.0f, g_TrackGame->controlInterface->NextBindingId(), 2, 0.0f);
            BindAxis(&g_TrackGame->throttleBinding, assignments[currentDevice][4].kind, -7, -6);
        }
        if (assignments[currentDevice][4].code == -12 || assignments[currentDevice][4].code == -13) {
            g_TrackGame->throttleBinding = ControlBinding(
                1.0f, 1.0f, 0.0f, g_TrackGame->controlInterface->NextBindingId(), 5, 0.0f);
            BindAxis(&g_TrackGame->throttleBinding, assignments[currentDevice][4].kind, -13,
                                  -12);
        }
    }

    for (int row = 4; row < 14; row++)
        BindButton(row, assignments[currentDevice][row].code, assignments[currentDevice][row].kind);
}

// 0x00449220: picks the default device for the active joystick (3 or 4 by
// its subtype, else 1 with at least four buttons, else 0); 6 without one.
int ControlSetup::ChooseDefaultDevice()
{
    ControlInterface* controls = g_TrackGame->controlInterface;
    if (controls->joystickCount && controls->activeJoystick) {
        JoystickDevice* joystick = controls->activeJoystick;
        if (joystick->deviceSubtype == 4)
            currentDevice = 3;
        else if (joystick->deviceSubtype == 6)
            currentDevice = 4;
        else
            currentDevice = joystick->buttonCount >= 4;
    } else {
        currentDevice = 6;
    }
    return currentDevice;
}

// 0x00449270
int FormatKeyName(int code, char* text)
{
    char name[0x80];
    char prefix[0x80];
    long keyData = code << 16;

    if (code > 0x80)
        keyData = (keyData & ~0x800000) | 0x1000000;
    if (TranslatePc98ScanCode(code) != code)
        keyData = ((ValueUnlessPc98(code, 0) << 8) + TranslatePc98ScanCode(code)) << 16;
    if (!GetKeyNameText(keyData, name, 0x80)) {
        strcpy(text, "Unknown");
        return 0;
    }
    g_TrackGame->LoadResourceString(0x1406, prefix, 0x80);
    sprintf(text, "%s %s", prefix, name);
    return 1;
}

// 0x00449350
void ControlSetup::GetAssignmentName(int device, int row, char* text)
{
    FormatAssignmentName(assignments[device][row].kind, assignments[device][row].code, text);
}

// The DirectInput key codes FormatAssignmentName names (DX5 DINPUT.H
// values; PCInputDevice.h already has the modifier keys and DIK_GRAVE).
enum DeviceSetupKeyCode {
    DIK_1 = 0x02, DIK_2 = 0x03, DIK_3 = 0x04, DIK_4 = 0x05, DIK_5 = 0x06,
    DIK_6 = 0x07, DIK_7 = 0x08, DIK_8 = 0x09, DIK_9 = 0x0a, DIK_0 = 0x0b,
    DIK_BACK = 0x0e, DIK_Q = 0x10, DIK_W = 0x11, DIK_E = 0x12, DIK_R = 0x13,
    DIK_T = 0x14, DIK_Y = 0x15, DIK_U = 0x16, DIK_I = 0x17, DIK_O = 0x18,
    DIK_P = 0x19, DIK_LBRACKET = 0x1a, DIK_RBRACKET = 0x1b, DIK_RETURN = 0x1c,
    DIK_A = 0x1e, DIK_S = 0x1f, DIK_D = 0x20, DIK_F = 0x21, DIK_G = 0x22,
    DIK_H = 0x23, DIK_J = 0x24, DIK_K = 0x25, DIK_L = 0x26,
    DIK_SEMICOLON = 0x27, DIK_APOSTROPHE = 0x28, DIK_BACKSLASH = 0x2b,
    DIK_Z = 0x2c, DIK_X = 0x2d, DIK_C = 0x2e, DIK_V = 0x2f, DIK_B = 0x30,
    DIK_M = 0x32, DIK_MULTIPLY = 0x37, DIK_SPACE = 0x39, DIK_F13 = 0x64,
    DIK_F14 = 0x65, DIK_F15 = 0x66, DIK_NUMPADCOMMA = 0xb3, DIK_DIVIDE = 0xb5,
    DIK_UP = 0xc8, DIK_LEFT = 0xcb, DIK_RIGHT = 0xcd, DIK_DOWN = 0xd0
};

// 0x00449380: the display name of an assignment.
int ControlSetup::FormatAssignmentName(int kind, int code, char* text)
{
    char name[0x80];

    strcpy(text, "");
    if (kind == 0) {
        switch (code) {
        case DIK_1: return FormatKeyName(DIK_1, text);
        case DIK_2: return FormatKeyName(DIK_2, text);
        case DIK_3: return FormatKeyName(DIK_3, text);
        case DIK_4: return FormatKeyName(DIK_4, text);
        case DIK_5: return FormatKeyName(DIK_5, text);
        case DIK_6: return FormatKeyName(DIK_6, text);
        case DIK_7: return FormatKeyName(DIK_7, text);
        case DIK_8: return FormatKeyName(DIK_8, text);
        case DIK_9: return FormatKeyName(DIK_9, text);
        case DIK_0: return FormatKeyName(DIK_0, text);
        case DIK_BACK: return FormatKeyName(DIK_BACK, text);
        case DIK_Q: return FormatKeyName(DIK_Q, text);
        case DIK_W: return FormatKeyName(DIK_W, text);
        case DIK_E: return FormatKeyName(DIK_E, text);
        case DIK_R: return FormatKeyName(DIK_R, text);
        case DIK_T: return FormatKeyName(DIK_T, text);
        case DIK_Y: return FormatKeyName(DIK_Y, text);
        case DIK_U: return FormatKeyName(DIK_U, text);
        case DIK_I: return FormatKeyName(DIK_I, text);
        case DIK_O: return FormatKeyName(DIK_O, text);
        case DIK_P: return FormatKeyName(DIK_P, text);
        case DIK_LBRACKET: return FormatKeyName(DIK_LBRACKET, text);
        case DIK_RBRACKET: return FormatKeyName(DIK_RBRACKET, text);
        case DIK_RETURN: return FormatKeyName(DIK_RETURN, text);
        case DIK_LCONTROL:
            g_TrackGame->LoadResourceString(0x13c7, text, 0x80);
            return 1;
        case DIK_A: return FormatKeyName(DIK_A, text);
        case DIK_S: return FormatKeyName(DIK_S, text);
        case DIK_D: return FormatKeyName(DIK_D, text);
        case DIK_F: return FormatKeyName(DIK_F, text);
        case DIK_G: return FormatKeyName(DIK_G, text);
        case DIK_H: return FormatKeyName(DIK_H, text);
        case DIK_J: return FormatKeyName(DIK_J, text);
        case DIK_K: return FormatKeyName(DIK_K, text);
        case DIK_L: return FormatKeyName(DIK_L, text);
        case DIK_SEMICOLON: return FormatKeyName(DIK_SEMICOLON, text);
        case DIK_APOSTROPHE: return FormatKeyName(DIK_APOSTROPHE, text);
        case DIK_GRAVE: return FormatKeyName(DIK_GRAVE, text);
        case DIK_LSHIFT:
            g_TrackGame->LoadResourceString(0x13c5, text, 0x80);
            return 1;
        case DIK_BACKSLASH: return FormatKeyName(DIK_BACKSLASH, text);
        case DIK_Z: return FormatKeyName(DIK_Z, text);
        case DIK_X: return FormatKeyName(DIK_X, text);
        case DIK_C: return FormatKeyName(DIK_C, text);
        case DIK_V: return FormatKeyName(DIK_V, text);
        case DIK_B: return FormatKeyName(DIK_B, text);
        case DIK_M: return FormatKeyName(DIK_M, text);
        case DIK_RSHIFT:
            g_TrackGame->LoadResourceString(0x13c6, text, 0x80);
            return 1;
        case DIK_MULTIPLY: return FormatKeyName(DIK_MULTIPLY, text);
        case DIK_LMENU:
            g_TrackGame->LoadResourceString(0x13c3, text, 0x80);
            return 1;
        case DIK_SPACE: return FormatKeyName(DIK_SPACE, text);
        case DIK_F13: return FormatKeyName(DIK_F13, text);
        case DIK_F14: return FormatKeyName(DIK_F14, text);
        case DIK_F15: return FormatKeyName(DIK_F15, text);
        case DIK_RCONTROL:
            g_TrackGame->LoadResourceString(0x13c8, text, 0x80);
            return 1;
        case DIK_NUMPADCOMMA: return FormatKeyName(DIK_NUMPADCOMMA, text);
        case DIK_DIVIDE: return FormatKeyName(DIK_DIVIDE, text);
        case DIK_RMENU:
            g_TrackGame->LoadResourceString(0x13c4, text, 0x80);
            return 1;
        case DIK_UP: return FormatKeyName(DIK_UP, text);
        case DIK_LEFT: return FormatKeyName(DIK_LEFT, text);
        case DIK_RIGHT: return FormatKeyName(DIK_RIGHT, text);
        case DIK_DOWN: return FormatKeyName(DIK_DOWN, text);
        }
    } else if (kind == 1) {
        if (code < 0) {
            switch (code) {
            case -3:
                g_TrackGame->LoadResourceString(0xfe1, text, 0x80);
                return 1;
            case -5:
                g_TrackGame->LoadResourceString(0xfe2, text, 0x80);
                return 1;
            }
        } else {
            g_TrackGame->LoadResourceString(0xfe3, name, 0x80);
            sprintf(text, "%s %d", name, code + 1);
            return 1;
        }
    } else if (kind == 2) {
        if (code < 0) {
            switch (code) {
            case -3:
                g_TrackGame->LoadResourceString(0xfe4, text, 0x80);
                return 1;
            case -5:
                g_TrackGame->LoadResourceString(0xfe5, text, 0x80);
                return 1;
            case -7:
                g_TrackGame->LoadResourceString(0xfe6, text, 0x80);
                return 1;
            case -9:
                g_TrackGame->LoadResourceString(0xfe7, text, 0x80);
                return 1;
            case -11:
                g_TrackGame->LoadResourceString(0xfe8, text, 0x80);
                return 1;
            case -13:
                g_TrackGame->LoadResourceString(0xfe9, text, 0x80);
                return 1;
            default:
                return 0;
            }
        } else {
            g_TrackGame->LoadResourceString(0xfea, name, 0x80);
            sprintf(text, "%s %d", name, code + 1);
            return 1;
        }
    }
    return 0;
}

// The NEC PC-98 scan code table (.data 0x00568df8, 256 entries, -1 where the
// code has no translation) and the detected layout (0x005691f8, initialised
// to -1) and platform (.bss 0x0059ada8). DeviceSetupState.cpp supplies them.
extern int g_Pc98ScanCodes[256];
extern int g_KeyboardSubtype;
extern int g_IsWindowsNT;

// 0x00449d40
int TranslatePc98ScanCode(int code)
{
    int translated = code;

    if (code >= 0 && code <= 0xff) {
        DetectKeyboardLayout();
        if (g_KeyboardSubtype == 0x62 && !g_IsWindowsNT)
            translated = g_Pc98ScanCodes[code];
        return translated == -1 ? code : translated;
    }
    return code;
}

// 0x00449d90
void DetectKeyboardLayout()
{
    if (g_KeyboardSubtype == -1) {
        g_KeyboardSubtype = GetJapaneseKeyboardSubtype();
        g_IsWindowsNT = IsWindowsNTPlatform();
    }
}

// 0x00449db0
int IsWindowsNTPlatform()
{
    OSVERSIONINFO info;

    info.dwOSVersionInfoSize = sizeof(info);
    GetVersionEx(&info);
    return info.dwPlatformId == VER_PLATFORM_WIN32_NT;
}

// 0x00449de0: GetKeyboardType(0) 7 is a Japanese keyboard; the high byte of
// GetKeyboardType(1) is the OEM (0x0d NEC) and the low byte the subtype.
int GetJapaneseKeyboardSubtype()
{
    int subtype = 0;

    if (GetKeyboardType(0) == 7) {
        switch ((GetKeyboardType(1) >> 8) & 0xff) {
        case 0x0d:
            subtype = (BYTE)GetKeyboardType(1) == 5 ? 0x6a : 0x62;
            break;
        case 0:
            subtype = (BYTE)GetKeyboardType(1) ? 0x6a : 0x65;
            break;
        }
    }
    return subtype;
}

// 0x00449e30
int ValueUnlessPc98(int code, int value)
{
    int result = value;

    DetectKeyboardLayout();
    if (g_KeyboardSubtype == 0x62 && !g_IsWindowsNT)
        result = 0;
    return result;
}
