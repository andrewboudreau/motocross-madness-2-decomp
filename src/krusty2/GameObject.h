// GameObject.h
//
// GameObject, the node of the object tree the game updates and draws.
#ifndef GAME_OBJECT_H
#define GAME_OBJECT_H

struct ControlEvent;
struct InputButtonState;
class RenderTarget;

#include "BaseObject.h"

// The number of running GameObjectIterators (each start adds
// one, Stop or running out subtracts it); while nonzero, Release, the
// sibling release and the relinking calls return 0.
extern int g_ActiveGameObjectIterators;

// Everything the game updates and draws is a GameObject in one tree: the
// race, its racers, the cameras, overlays, sounds and dialogs. Most virtuals
// pass the call down to the children, gated by the flags the children add to
// childFlags and by each child's own state bits.
class GameObject : public BaseObject {
public:
    // Only the low bit of flags is used: it starts the object enabled.
    explicit GameObject(int flags);
    virtual ~GameObject();
    virtual int Release(); // also releases the children and unlinks the object

    // Turn the object off and on: Disable clears isEnabled and
    // receivesNetworkMessages and Enable sets them, then OnDisable or
    // OnEnable passes the call to the children.
    virtual void Disable();
    virtual void Enable();
    virtual void OnDisable();
    virtual void OnEnable();
    // Stores the render target the object draws with and returns this, so a
    // caller can set an object up and append it in one expression.
    virtual GameObject* SetRenderContext(RenderTarget* context);
    // Tick's walk of the children without the display check; nothing calls it.
    virtual int PreTick(int value);
    // Once a frame, with the clamped frame time (Game::Tick).
    virtual int Tick(float frameTime);
    // One simulation step: the wrecker steps its gravity model, rigid body
    // and collision model by the sub-step, and the physics models step
    // themselves from Tick. The base ignores the time and returns 1.
    virtual int Step(float frameTime);
    // The passes of Game::RenderFrame, in this order; Render3D runs between
    // BeginScene and EndScene.
    virtual int PrepareGeometry();
    virtual int RenderPre3D();
    virtual int Render3D();
    virtual int RenderPost3D();
    // Stores isPaused and passes it down; Game::SetInputSuspended pauses the
    // whole tree, and SoundGroup pauses its sounds.
    virtual int SetPaused(int value);
    // The game's window losing and regaining the focus (PCGame).
    virtual int OnDeactivate();
    virtual int OnActivate();
    // Game::OnInputEvent's event, passed down until a child takes it.
    virtual int OnInputEvent(int value);
    // Character and key messages from the game's window (PCGame).
    virtual int OnChar(int character);
    virtual int OnKeyDown(int key);
    // Input events from the game, passed down the children.
    virtual int OnControlRelease(ControlEvent* event, InputButtonState* entry);
    virtual int OnControlPress(ControlEvent* event, InputButtonState* entry);
    // Network messages the game forwards from the network interface.
    virtual int OnNetworkMessage(int type, void* data, int from, int to, int flags);
    // Hands the render target to every child, then keeps it
    // (Game::AttachRenderTarget gives the root the game's).
    virtual int AttachRenderContext(RenderTarget* context);
    // Marks the object and its subtree for release (pendingRelease).
    virtual void MarkPendingRelease();


    // Appends `child` (and its later siblings) to the children,
    // sets their parent and `child`'s ownFlags; returns `child`.
    int AppendChild(GameObject* child, int value);
    int AppendSibling(GameObject* child); // no caller
    // Appends `child` (and its later siblings) after the last sibling, under
    // the same parent; GUIManager.cpp and KrustyUI pass -1 as the flags.
    int AppendSibling(GameObject* child, int value);
    // Moves this object in front of another one (GUIManager.cpp puts the
    // input devices and the background before the dialogs).
    int InsertBefore(GameObject* parent, int value);
    // Finds an object whose classNames or RTTI name
    // matches `name`, among the children (mode 0), descendants (1),
    // siblings (2), parent (3) or ancestors (4). GUIManager.cpp passes 1,
    // "GroundFog".
    GameObject* FindByClassName(int mode, const char* name);
    // Unlinks this object from its siblings and parent and
    // recomputes the root's flags; returns 1 (0 while the global is set).
    int Unlink();
    // Releases this object and every later sibling, back to front.
    int ReleaseSiblings();
    // Appends the RTTI class name of `object` to classNames.
    void AppendClassName(GameObject* object);
    // ORs `flags` into childFlags and propagates the result up
    // through every parent (each adds its own ownFlags).
    void AddFlags(unsigned int flags);
    // Recomputes childFlags from the children; returns it with
    // ownFlags added.
    unsigned int RecomputeFlags();
    // Unlinks and releases every descendant marked pendingRelease.
    void ReleaseDetached();

protected:
    // Disable or Enable every descendant whose class is `name`; TrackGame
    // turns the "RaceSound" child off and on through these.
    void DisableByClassName(const char* name);
    void EnableByClassName(const char* name);

    friend class GameObjectIterator; // gameobj.cpp walks the links and names
    friend class Game;      // reads its DebugOverlay's isEnabled
    friend class TrackGame; // SetMenuOpen reads the race view's and race mode's isEnabled
    friend class EventManager; // CheckRaceOver reads a race-mode object's isEnabled
    friend class Sound;     // PlayWithOptions reads its SoundGroup's isPaused
    friend class NameOverlay; // Render3D reads its racer's isEnabled
    friend class StatsOverlay; // DrawStandings reads its racers' isEnabled
    friend class RadarOverlay; // DrawRacers reads its racers' isEnabled
    friend class VisualCue; // OnControlPress counts its enabled racers
    friend class Wrecker;   // turns its rigid body's isEnabled off and on
    friend class BikeRace; // Tick toggles named sound and effect children
    friend class RaceSound; // AssignChannels turns the "SoundGroup" children off
    friend class GUIManager; // AttachDialog reads a dialog's isEnabled
    friend class GUIUser;   // RequestHover and SetHoverControl read a control's pendingRelease and classNames
    friend class UICtlContainer; // OnControlPress walks its children back to front
    friend class UIControl; // PreviousFocusableControl walks its siblings
    friend class UIDialog;  // UpdatePointerHover reads its control container's first child
    // RaceStatus.cpp: both read their racers' isEnabled.
    friend int PruneStatusList(struct RaceStatusNode** list);
    friend int RankByScore(int keepRacing);

    // The tree: children are reached through firstChild and chained
    // through their nextSibling.
    GameObject* prevSibling;                  // previous sibling
    GameObject* nextSibling;                  // next sibling
    GameObject* firstChild;                   // first child
public:
    // Read by the hierarchy helpers outside the class.
    GameObject* parent;                       // parent
protected:
    RenderTarget* renderContext;              // the render target the object draws with (SetRenderContext, AttachRenderContext)
    int ownFlags;                             // flags this object adds to its parent's childFlags (AddFlags, RecomputeFlags)
    unsigned int childFlags;                  // OR of the children's ownFlags and childFlags; each bit gates one of the child walks (RecomputeFlags)
    unsigned char field_0x24;
    // The object's state. The gated child walks pass a call only to an
    // enabled child, and no walk visits a child pending release.
public:
    // Read directly by the collision queries outside the class.
    //! codegen: these four are bitfields: the constructor sets them in one store -> GAMEOBJECT.md#fields
    unsigned char isEnabled : 1;              // cleared by Disable, set by Enable
protected:
    unsigned char receivesNetworkMessages : 1; // set and cleared with isEnabled; gates OnNetworkMessage
    unsigned char isPaused : 1;               // stored by SetPaused; PreTick and Tick skip a paused child
    unsigned char pendingRelease : 1;         // set by MarkPendingRelease; ReleaseDetached releases the marked children
    char* classNames;                         // the RTTI class names of each constructor level, each followed by a comma (AppendClassName)
};

#endif
