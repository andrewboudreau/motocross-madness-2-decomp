// BaseQuarryEvent.h
//
// The race event: it loads the event's world (audio, camera, scene,
// terrain, sky, shadows, ecosystem, the race and its overlays), runs the
// race clock and the "Atmosphere" debug page, and keeps what it created.
#ifndef BASE_QUARRY_EVENT_H
#define BASE_QUARRY_EVENT_H

#include "GameObject.h"

class AuralScape;
class ChatOverlay;
class EcoSystem;
class InstrumentOverlay;
class LightEmitter;
class LightManager;
class ParticleManager;
struct TextureContext;
class RadarOverlay;
class RenderTarget;
class Scene;
class StatsOverlay;
class TextQueueOverlay;
class Terrain;
class FileStream;
class VisualCue;
class Fog;
class BikeRace;
class KrustyBikeCamera;

// The progress callback the events' loaders take (EventManager passes
// LoadProgressCallback).
typedef void (*LoadProgressFn)(int* step);

// A race event (NationalRace derives from it). TrackGame holds the events
// through its TrackGameViewOwner view.
class BaseQuarryEvent : public GameObject {
public:
    explicit BaseQuarryEvent(int flags);
    virtual ~BaseQuarryEvent();
    virtual int Tick(float frameTime);
    virtual int PrepareGeometry();            // the "Atmosphere" debug page
    virtual int Render3D();
    virtual int OnActivate();
    virtual int OnControlPress(ControlEvent* event, InputButtonState* entry);
    virtual int OnNetworkMessage(int type, void* data, int from, int to, int flags);
    // The event's own virtuals (NationalRace overrides Create3DObjects,
    // CreateOverlays and AttachOverlays).
    virtual int Create3DObjects(const TextureContext* textures); // creates the visual cue
    virtual void UnknownVirtualSlot28();
    // Creates the instrument, chat, radar, stats and
    // text-queue overlays; LoadEventObjects calls it.
    virtual void CreateOverlays();
    // Appends those overlays as children.
    virtual void AttachOverlays();
    // LoadEventObjects calls these at its stages: PrepareEvent3DObjects under
    // "3DObjects" before the race, CreateEventCollision under "Collision",
    // OnRaceViewAttached with the race view just after appending it and
    // CreateRacer3DObjects with the local racer; a 0 from
    // CreateEventCollision or PrepareEvent3DObjects aborts the load. The base
    // event's bodies are empty or return 1.
    virtual int CreateEventCollision();
    virtual void OnRaceViewAttached(int value);
    virtual void CreateRacer3DObjects(int value);
    virtual void UnknownVirtualSlot34(int a, int b, int c);
    virtual int PrepareEvent3DObjects();

    // Sets the render context, then loads the event; on failure it
    // releases itself and returns 0, else returns this.
    BaseQuarryEvent* Create(RenderTarget* target, LoadProgressFn progress);
    // Create's only callee that can fail: picks the texture detail from the
    // video memory, then creates the audio, camera, scene, quadtree, fog and
    // sky, terrain, shadows, ecosystem, race and collision links (the
    // MemTagStack tags "Audio" .. "Collision"), calling `progress` between
    // stages.
    int LoadEventObjects(LoadProgressFn progress);
    // Memory estimates in bytes, which LoadEventObjects sums and compares
    // against the free video memory: the terrain by its width, the cube, the
    // model textures by the per-width counts from Scene::CountTextures, and
    // the race's bikes.
    int EstimateTerrainBytes(int width);
    int EstimateCubeBytes();
    int EstimateModelTextureBytes(int* counts);
    int EstimateRaceBytes();
    // Shows "<string id> <on/off>" (strings 0x1407/0x1408) in
    // the text queue.
    void ShowOnOffMessage(int id, int on);
    void ResetClock();             // clears the clock

    Scene* eventScene;
    void* skyCube;                         // SkyCube
    BikeRace* raceView;
    VisualCue* visualCue;
    KrustyBikeCamera* raceCamera;
    Terrain* eventTerrain;                          // src/krusty2/Terrain.h
    FileStream* terrainStream;        // opened on the env's terrain file and handed to the terrain loader; the destructor deletes it
    EcoSystem* ecoSystem;
    void* field_0x4c;
    int loaded;                                 // 0 in the constructor, 1 when LoadEventObjects completes (no reader found here)
    void* terrainShadow;                         // TerrainShadow
    void* projectedShadow;                         // ProjectedShadow
    StatsOverlay* statsOverlay;
    RadarOverlay* radarOverlay;
    ChatOverlay* chatOverlay;
    InstrumentOverlay* instrumentOverlay;
    TextQueueOverlay* textQueue;
    float clockMinutes;                         // race clock, minutes
    float clockSeconds;                         // race clock, seconds
    ParticleManager* particleManager;
    LightManager* lightManager;
    LightEmitter* sunLight;                 // sun
    LightEmitter* ambientLight;                 // ambient
    Fog* eventFog;
    unsigned char field_0x8c[0x94 - 0x8c];
    GameObject* opaqueTextureGroup;             // the textureManager's group for the surface format when texturesCached; the texture contexts' opaqueGroup
    GameObject* alphaTextureGroup;              // its group for format 0x115c; the texture contexts' alphaGroup
    AuralScape* auralScape;
    int auralScapeListener;                           // AuralScape listener
};

#endif
