// QuarryEvent.h
//
// The race events: BaseQuarryEvent with what its loader creates (the
// ecosystem and the fog), and the Nationals event.
#ifndef QUARRY_EVENT_H
#define QUARRY_EVENT_H

#include "GameObject.h"
#include "MatrixUtil.h"
#include "Fog.h"

class AuralScape;
class ChatOverlay;
class EcoSystem;
class InstrumentOverlay;
class LightEmitter;
class LightManager;
struct TextureContext;
class RadarOverlay;
class RenderTarget;
class Scene;
class StatsOverlay;
class TextureMapManager;
class TextQueueOverlay;
class Terrain;
class FileStream;
class BikeRace;

#include "EcoSystem.h"

#include "BaseQuarryEvent.h"

class RunwayLights;
class DropTextOverlay;

// The Nationals event: the base event with runway lights, and a text it
// drops in once when the local racer starts the last lap.
class NationalRace : public BaseQuarryEvent {
public:
    explicit NationalRace(int flags);
    virtual int Tick(float frameTime);                 // shows the finish text once
    virtual int Create3DObjects(const TextureContext* textures); // the visual cue, then the runway lights
    virtual void CreateOverlays();            // the overlays, then the drop text
    virtual void AttachOverlays();            // the overlays, then the drop text as a child
    // The base event's Create, then the runway lights follow the local
    // racer.
    NationalRace* Create(RenderTarget* target, LoadProgressFn progress);

    RunwayLights* runwayLights;
    DropTextOverlay* finishText;              // the finish text (string 0x913)
    int finishTextShown;                           // finish text shown
};

#endif
