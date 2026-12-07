#pragma once

#include "Game.h"
#include "PCRenderTarget.h"

// Minimal Win32 shapes PCGame keeps by value.
struct Win32Rect {
    long left;
    long top;
    long right;
    long bottom;
};

struct OSVersionInfo {               // OSVERSIONINFOA (0x94 bytes)
    unsigned long size;
    unsigned long majorVersion;
    unsigned long minorVersion;
    unsigned long buildNumber;
    unsigned long platformId;
    char servicePack[128];
};

// RTTI: PCGame : Game (vtable 0x00555e50, 38 slots). Its functions pass the
// literal __FILE__ "D:\\aardvark\\VC\\krusty2\\PCGame.cpp". The Windows layer
// of the game: window and instance handles, cursor and IME handling, and
// the Rainbow Studios registry names. Names are provisional.
class PCGame : public Game {
public:
    PCGame();
    virtual ~PCGame();                        // 0x004bfc20 (deleting wrapper 0x004bfc00)
    virtual int Initialize();                 // Game's slot 2
    virtual int OnActivate();                 // restores lost surfaces, then the root's slot 18
    virtual int OnDeactivate();
    virtual int SetRenderStates();            // sets the render states
    virtual int OnControlRelease(ControlEvent* event, InputButtonState* entry);
    virtual int OnControlPress(ControlEvent* event, InputButtonState* entry);
    virtual int Shutdown();                   // shutdown, then shows the cursor
    virtual int SwitchDisplayMode(int mode);    // changes the display mode
    // Settings under HKEY_LOCAL_MACHINE\<+0x4b8>; "Sub\\Value" names a subkey.
    virtual int GetRegistryInt(const char* name, int defaultValue);       // DWORD
    virtual float GetRegistryFloat(const char* name, float defaultValue); // float
    virtual int GetRegistryFlag(const char* name, int defaultValue);      // flag
    virtual int GetRegistryString(const char* name, const char* defaultValue, char* buffer,
                                  unsigned long* size);                     // string
    virtual int GetRegistryBinary(const char* name, void* data, unsigned long* size); // binary
    virtual int SetRegistryInt(const char* name, int value);              // write DWORD
    virtual int SetRegistryFloat(const char* name, int value);            // 0x004c2240 (folded)
    virtual int SetRegistryFlag(const char* name, int value);             // 0x004c2240 (folded)
    virtual int SetRegistryString(const char* name, const char* value);   // write string
    virtual int SetRegistryBinary(const char* name, const void* data, unsigned long size);
    virtual RenderTarget* CreateRenderTarget();   // creates the render target
    virtual int InitializeDisplay();          // sets the display mode
    virtual int FilterDisplayModes(PCVideoCard* display);   // filters display modes
    virtual int OnChar(int character);               // root slot 20 unless input is held
    virtual int OnKeyDown(int key);            // root slot 21 unless input is held
    virtual int CheckLobbyLaunch();           // the "lobby" command-line switch

    // Game+0x10 is always the PCRenderTarget that slot 31 creates.
    PCRenderTarget* PCTarget() { return (PCRenderTarget*)renderTarget; }

    void SetWindowRect(const Win32Rect* rect);
    // In full screen, marks modes larger than width x height
    // unusable (unless the display keeps them).
    int LimitDisplayModes(PCVideoCard* display, int width, int height);
    // PCGame's start-up before Game's initialiser; fills
    // `message` on failure.
    int StartUp(char* message);
    int ProfileDisplays();                               // profiles the displays, returns 1 (near miss, samples/game)
    int SaveDisplayProfile(PCVideoCard* display);     // saves its profile
    int ProfileEveryDisplay();                           // profiles every display
    int IsAnyProfileStale();                             // 1 if any profile is stale
    int DeleteDisplayProfiles();                         // deletes the profiles
    int LoadDisplayProfile(PCVideoCard* display);     // loads its profile

    Guid deviceGuid;                   // Direct3D device GUID ("Renderer" setting)
    Win32Rect windowRect;                    // +0x308: window rectangle (slot 32)
    void* instanceHandle;                      // +0x318: instance handle
    void* windowHandle;                        // +0x31c: window handle
    char companyName[0x80];                   // "Rainbow Studios"
    char applicationName[0x80];                // +0x3a0: "Rainbow Demo"
    void* resourceInstance;                    // +0x420: string resource instance (defaults to +0x318)
    OSVersionInfo osVersion;            // +0x424
    char registryKey[0x80];                    // +0x4b8: "SOFTWARE\\Rainbow Studios\\Demo"
    void* imeLibrary;                          // +0x538: IMM32.DLL
    void* inputContext;                        // +0x53c: created input context
    void* previousInputContext;                // +0x540: previous input context (ImmAssociateContext result)
    int bladeLoaded;                          // +0x544 GetDXVersion's third result: "Blade.dll" loaded; disables the 0x004ccd60 first argument. Tier 2
    unsigned char displayProfilesStale : 1;    // +0x548 bit 0
    int magFilter;                            // texture stage 0 D3DTSS_MAGFILTER (slot 7)
    int minFilter;                            // D3DTSS_MINFILTER
    int mipFilter;                            // D3DTSS_MIPFILTER
};
