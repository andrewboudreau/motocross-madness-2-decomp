// PCGame.h
//
// The game on Windows: the window, the cursor and the IME, the display
// profiles, the render states and the registry settings.
#ifndef PC_GAME_H
#define PC_GAME_H

#include "Game.h"
#include "PCRenderTarget.h"

// Minimal Win32 shapes PCGame keeps by value.
struct Win32Rect {
    long left;
    long top;
    long right;
    long bottom;
};

struct OSVersionInfo {               // OSVERSIONINFOA
    unsigned long size;
    unsigned long majorVersion;
    unsigned long minorVersion;
    unsigned long buildNumber;
    unsigned long platformId;
    char servicePack[128];
};

// The Windows layer of the game: the window and instance handles, the
// cursor and IME handling, and the Rainbow Studios registry names.
class PCGame : public Game {
public:
    PCGame();
    virtual ~PCGame();
    virtual int Initialize();
    virtual int OnActivate();                 // restores lost surfaces, then passes the activation down the tree
    virtual int OnDeactivate();
    virtual int SetRenderStates();            // sets the render states
    virtual int OnControlRelease(ControlEvent* event, InputButtonState* entry);
    virtual int OnControlPress(ControlEvent* event, InputButtonState* entry);
    virtual int Shutdown();                   // shutdown, then shows the cursor
    virtual int SwitchDisplayMode(int mode);    // changes the display mode
    // Settings under HKEY_LOCAL_MACHINE\<registryKey>; "Sub\\Value" names a subkey.
    virtual int GetRegistryInt(const char* name, int defaultValue);       // DWORD
    virtual float GetRegistryFloat(const char* name, float defaultValue); // float
    virtual int GetRegistryFlag(const char* name, int defaultValue);      // flag
    virtual int GetRegistryString(const char* name, const char* defaultValue, char* buffer,
                                  unsigned long* size);                     // string
    virtual int GetRegistryBinary(const char* name, void* data, unsigned long* size); // binary
    virtual int SetRegistryInt(const char* name, int value);              // write DWORD
    virtual int SetRegistryFloat(const char* name, int value);            // write DWORD
    virtual int SetRegistryFlag(const char* name, int value);             // write DWORD
    virtual int SetRegistryString(const char* name, const char* value);   // write string
    virtual int SetRegistryBinary(const char* name, const void* data, unsigned long size);
    virtual RenderTarget* CreateRenderTarget();   // creates the render target
    virtual int InitializeDisplay();          // sets the display mode
    virtual int FilterDisplayModes(PCVideoCard* display);   // filters display modes
    virtual int OnChar(int character);               // passed down the tree unless input is suspended
    virtual int OnKeyDown(int key);            // passed down the tree unless input is suspended
    virtual int CheckLobbyLaunch();           // the "lobby" command-line switch

    // renderTarget is always the PCRenderTarget that CreateRenderTarget makes.
    PCRenderTarget* PCTarget() { return (PCRenderTarget*)renderTarget; }

    void SetWindowRect(const Win32Rect* rect);
    // In full screen, marks modes larger than width x height
    // unusable (unless the display keeps them).
    int LimitDisplayModes(PCVideoCard* display, int width, int height);
    // PCGame's start-up before Game's initialiser; fills
    // `message` on failure.
    int StartUp(char* message);
    int ProfileDisplays();                               // profiles the displays, returns 1
    int SaveDisplayProfile(PCVideoCard* display);     // saves its profile
    int ProfileEveryDisplay();                           // profiles every display
    int IsAnyProfileStale();                             // 1 if any profile is stale
    int DeleteDisplayProfiles();                         // deletes the profiles
    int LoadDisplayProfile(PCVideoCard* display);     // loads its profile

    Guid deviceGuid;                   // Direct3D device GUID ("Renderer" setting)
    Win32Rect windowRect;                    // window rectangle (InitializeDisplay)
    void* instanceHandle;                      // instance handle
    void* windowHandle;                        // window handle
    char companyName[0x80];                   // "Rainbow Studios"
    char applicationName[0x80];                // "Rainbow Demo"
    void* resourceInstance;                    // string resource instance (defaults to instanceHandle)
    OSVersionInfo osVersion;
    char registryKey[0x80];                    // "SOFTWARE\\Rainbow Studios\\Demo"
    void* imeLibrary;                          // IMM32.DLL
    void* inputContext;                        // created input context
    void* previousInputContext;                // previous input context (ImmAssociateContext result)
    int bladeLoaded;                          // GetDXVersion's third result: "Blade.dll" loaded; clears ChooseDisplay's first argument
    unsigned char displayProfilesStale : 1;
    int magFilter;                            // texture stage 0 D3DTSS_MAGFILTER (SetRenderStates)
    int minFilter;                            // D3DTSS_MINFILTER
    int mipFilter;                            // D3DTSS_MIPFILTER
};

#endif
