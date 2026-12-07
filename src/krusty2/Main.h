// Main.h
//
// The program entry: WinMain's start-up checks, the main window and its
// window procedure.
#ifndef MAIN_H
#define MAIN_H

#include <windows.h>

// EnumWindows callback; restores a window titled like the game
// and sets *(int*)lParam (another instance runs).
BOOL CALLBACK RestoreRunningInstanceProc(HWND window, LPARAM found);
// Start-up checks, the main window and the message loop.
int WINAPI WinMainBody(HINSTANCE instance, HINSTANCE previous, LPSTR commandLine,
                                 int showCommand);
// Registers the window class and creates the full-screen window.
int CreateMainWindow(HINSTANCE instance, int showCommand);
// The main window's window procedure.
LRESULT CALLBACK MainWindowProc(HWND window, UINT message, WPARAM wParam,
                                         LPARAM lParam);

extern HWND g_MainWindow;
extern int g_MainWindowShown;        // set before the message loop
extern int g_AppActive;              // WM_ACTIVATEAPP state, 1 initially
// The lowest DirectX version the game accepts from GetDXVersion.
extern unsigned long g_RequiredDXVersion;

#endif
