// ImeUiState.cpp
//
// Keeps the IME status window's setting across the game's display switches.
// The video card saves it before each change of cooperative level and
// restores it after, and the window procedure restores it when the game is
// activated; both only when the IME library is loaded.
#include <windows.h>

// winuser.h defines these only for Windows 98 and NT 4 targets.
#ifndef SPI_GETSHOWIMEUI
#define SPI_GETSHOWIMEUI 0x006E
#define SPI_SETSHOWIMEUI 0x006F
#endif

static BOOL g_savedShowImeUi;
static int g_showImeUiSaved;

// Remembers whether the IME status window is shown.
void SaveImeStatus()
{
    SystemParametersInfoA(SPI_GETSHOWIMEUI, 0, &g_savedShowImeUi, 0);
    g_showImeUiSaved = 1;
}

// Drains the message queue, then restores the remembered
// IME status-window setting.
void RestoreImeStatus()
{
    if (g_showImeUiSaved) {
        MSG msg;
        while (PeekMessageA(&msg, NULL, 0, 0, PM_REMOVE)) {
            TranslateMessage(&msg);
            DispatchMessageA(&msg);
        }
        SystemParametersInfoA(SPI_SETSHOWIMEUI, g_savedShowImeUi, NULL, 0);
    }
}
