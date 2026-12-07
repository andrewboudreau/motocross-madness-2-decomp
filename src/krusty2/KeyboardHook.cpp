// KeyboardHook.cpp
//
// The Alt-Tab / Alt-Esc keyboard hook: while task switching is not allowed,
// the hook procedure swallows Tab and Escape pressed with Alt, so the game
// cannot be switched away from. KrustyUI's shutdown step calls
// SetTaskSwitchAllowed with 0.

#include <windows.h>

static int g_taskSwitchAllowed = 1;
static HHOOK g_taskSwitchHook;

static int InstallTaskSwitchHook();
static void RemoveTaskSwitchHook();

// Records the flag and installs or removes the hook accordingly.
void SetTaskSwitchAllowed(int allowed)
{
    g_taskSwitchAllowed = allowed;
    if (allowed) {
        RemoveTaskSwitchHook();
    } else {
        InstallTaskSwitchHook();
    }
}

// The WH_KEYBOARD hook procedure; the key flags are the high word of lParam.
//! codegen: `(WORD)` of the signed shift, and not static, so it keeps its place -> KEYBOARD_HOOK.md#taskswitchhookproc
LRESULT CALLBACK TaskSwitchHookProc(int code, WPARAM wParam, LPARAM lParam)
{
    if (!g_taskSwitchAllowed && code >= 0 && (wParam == VK_TAB || wParam == VK_ESCAPE)) {
        if ((WORD)(lParam >> 16) & KF_ALTDOWN) {
            return 1;
        }
    }
    return CallNextHookEx(g_taskSwitchHook, code, wParam, lParam);
}

// Installs the hook once while task switching is disallowed;
// returns whether a hook is installed.
static int InstallTaskSwitchHook()
{
    if (!g_taskSwitchHook && !g_taskSwitchAllowed) {
        g_taskSwitchHook = SetWindowsHookEx(WH_KEYBOARD, TaskSwitchHookProc, NULL, 0);
    }
    return g_taskSwitchHook != NULL;
}

static void RemoveTaskSwitchHook()
{
    if (g_taskSwitchHook) {
        UnhookWindowsHookEx(g_taskSwitchHook);
    }
    g_taskSwitchHook = NULL;
}
