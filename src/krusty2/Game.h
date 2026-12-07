// Game.h
//
// The game: the root objects, the display, sound, input and network
// interfaces, the frame clock and tick, and the registry settings. PCGame
// and TrackGame derive from it.
#ifndef GAME_H
#define GAME_H

#include "PCVideoCard.h"
#include "FontTextureManager.h"
#include "GameObject.h"
#include "Net.h"
#include "RenderTarget.h"

class ControlInterface;
class DebugOverlay;
class SoundInterface;
class TextureMapManager;
struct ControlEvent;
struct InputButtonState;

// The HiResMeter g_HiResMeter points at (GUIManager.h's
// g_HiResMeterInstance), seen as a GameObject with its counterUsable flag.
// CreateObjects adds it under the root and enables it when counterUsable is
// set.
//! codegen: a view, not HiResMeter: retyping the pointer changes code in other files -> GAME.md#gamehiresmeterview
class GameHiResMeterView : public GameObject {
public:

    unsigned char counterUsable;              // HiResMeter's counterUsable
};
extern GameHiResMeterView* g_HiResMeter;

// Fills the math lookup tables (the constructor calls it).
void InitFastMath();

// The current time stamp.
unsigned int ReadClock();

// VideoCard.cpp: deletes the displays EnumerateDisplays collected into
// g_Displays and zeroes g_DisplayCount; Game's shutdown calls it last.
void DeleteDisplays();

// The game. It owns the root objects and the interfaces, ticks and renders
// the frames, and passes input and network messages down the object tree.
class Game {
public:
    Game();
    virtual ~Game();
    virtual int Startup();
    virtual int Initialize();                 // creates the controls
    virtual int OpenResources();
    virtual int CreateGameObjects();
    virtual int OnActivate();
    virtual int OnDeactivate();
    virtual int SetRenderStates() = 0;       // render state setup (PCGame)
    virtual int RenderFrame();                // renders a frame
    virtual int PresentFrame();
    virtual int Tick();                       // input, network, the root's tick, render and present
    virtual int SetInputSuspended(int value);
    virtual int OnInputEvent(int value);
    virtual int OnControlRelease(ControlEvent* event, InputButtonState* entry);
    virtual int OnControlPress(ControlEvent* event, InputButtonState* entry);
    virtual int Shutdown();                   // shutdown
    virtual int CreateNetworkInterface(int value); // creates the NetworkInterface in `network`
    // Network messages; NetworkInterface passes a NetMessage's type, data,
    // from, to and flags.
    virtual int OnNetworkMessage(int type, void* data, int from, int to, int flags);
    virtual int FindDataFile(const char* name, char* path);
    virtual int SwitchDisplayMode(int mode) = 0;
    // PCGame's registry settings under its key: a DWORD, a float, a DWORD as
    // a flag, a string and binary data, and their setters. The Int, Float and
    // Flag setters all write a DWORD.
    virtual int GetRegistryInt(const char* name, int defaultValue) = 0; // "VideoMemoryMB"
    virtual float GetRegistryFloat(const char* name, float defaultValue) = 0;
    // Named setting (JoystickDevice asks for "JoyDirectionFlipped").
    virtual int GetRegistryFlag(const char* name, int defaultValue) = 0;
    virtual int GetRegistryString(const char* name, const char* defaultValue, char* buffer,
                                  unsigned long* size) = 0;
    virtual int GetRegistryBinary(const char* name, void* data, unsigned long* size) = 0;
    virtual int SetRegistryInt(const char* name, int value) = 0;
    // No caller is known, so the value keeps SetRegistryInt's int.
    virtual int SetRegistryFloat(const char* name, int value) = 0;
    virtual int SetRegistryFlag(const char* name, int value) = 0;
    virtual int SetRegistryString(const char* name, const char* value) = 0;
    virtual int SetRegistryBinary(const char* name, const void* data, unsigned long size) = 0;
    virtual int GetStringResource(int id, char* text);
    virtual RenderTarget* CreateRenderTarget() = 0;
    virtual int InitializeDisplay() = 0;
    virtual int AttachRenderTarget();
    virtual int FilterDisplayModes(PCVideoCard* display) = 0;   // filters display modes

    // Creates the root objects, sound, textures and (with the
    // "DebugOverlay" registry flag) the debug overlay.
    int CreateObjects(char* message);
    void ResetClock();             // restarts the frame clock

    SoundInterface* soundInterface;           // a PCSoundInterface (CreateObjects)
    NetworkInterface* network;                // created by CreateNetworkInterface, deleted by NetProcs.cpp's EndNetworkGame
    PCVideoCard* display;                  // video card and modes (RenderFrame's profile page)
    RenderTarget* renderTarget;               // a PCRenderTarget (PCGame's CreateRenderTarget)
    ControlInterface* controlInterface;       // a PCControlInterface (Initialize)
    int playerCount;                          // 1 initially; KrustyBikeCamera's UpdateTurnYaw tests > 1
    // A texture context, laid out like TextureContext (TextureMap.h): the
    // manager, two groups, two formats and the halvings. The UI painters and
    // ReplaceMaterialTexture take its address (krustyui.cpp copies all six).
    //! codegen: these six as members, not one TextureContext -> GAME.md#the-texture-context
    TextureMapManager* textureContext;
    int textureOpaqueGroup;                   // TextureContext's opaqueGroup; 0 after initialisation
    int textureAlphaGroup;                    // TextureContext's alphaGroup; 0 after initialisation
    int textureOpaqueFormat;                  // TextureContext's opaqueFormat: the render target's pixel format
    int textureAlphaFormat;                   // TextureContext's alphaFormat: 0x115c, i.e. 4444
    int textureHalvings;                      // TextureContext's halvings; 0 after initialisation
    GameObject* childRoot;                    // second root object (CreateObjects)
    DebugOverlay* debugOverlay;               // created with the "DebugOverlay" registry flag
    TextureMapManager* textureManager;
    char field_0x40[0x1c4 - 0x40];            // empty string initially
    int paused;                               // Ctrl+F toggles it (debug keys); BikeRace mirrors its replay pause here
    int stepOneFrame;                         // set by E while paused and by the replay ButFrame
    char workingDirectory[0x2d0 - 0x1cc];     // the current directory at startup (PCGame's constructor, WinMain); FindDataFile builds paths under it
    int bladeRenderer;                        // the "Renderer" setting is "Blade" (PCGame's StartUp), or ChooseDisplay picked one; selects g_BladeDeviceGuid, software paths test it
    unsigned char allowFreezeCamera : 1;      // registry "AllowFreezeCamera"; FollowCamera's OnControlPress key handling
    unsigned char fullScreen : 1;             // registry "FullScreen" (1 initially)
    unsigned char testKey : 1;                // registry "TestKey" (debug input, overlay)
    unsigned char allowDither : 1;            // "DriverInfo\<guid>\AllowDither" (D3DRENDERSTATE_DITHERENABLE)
    unsigned char allowMipMapping : 1;        // "AllowMipMapping" (mip filter)
    unsigned char allowBilinear : 1;          // "AllowBiLinear" (linear mag/min filters)
    unsigned char allowSortIndependentAntialiasing : 1; // "AllowSortIndependantAntiAliasing"
    unsigned char allowTrilinear : 1;         // "AllowTriLinear" (linear mip filter)
    unsigned char inputSuspended : 1;         // set by SetInputSuspended; OnControlRelease, OnControlPress and PCGame's OnChar and OnKeyDown then ignore input
    unsigned char shuttingDown : 1;           // set by Shutdown; dialogs then skip releasing their resources
    unsigned char texturesCached : 1;         // debug overlay label "TexturesCached"; set by the constructor, cleared by the quarry loader when texture memory suffices
    unsigned char useZBuffer : 1;             // set by the constructor; Z enable/write and the render target's z-buffer
    unsigned char field_0x2d5_bits : 4;
    unsigned char field_0x02d6[2];
    unsigned int frameClock;                  // ReadClock ms at the start of this frame's tick; ResetClock sets both stamps
    unsigned int previousFrameClock;          // frameClock of the previous tick (0 until the first one); frameTime is the difference
    float replaySpeed;                        // 1.0 normal; the replay dialog sets 2/8 for TogFF/TogFFF, 0 reversing, 30 for ButEnd; scales replay time
    float field_0x2e4;
    float field_0x2e8;
    float field_0x2ec;
    float frameTime;                          // seconds since the previous frame (Tick stores it; KeyboardDevice and Net.cpp timers add it)
    GameObject* rootObject;                   // root object; most methods forward to it
};

#endif
