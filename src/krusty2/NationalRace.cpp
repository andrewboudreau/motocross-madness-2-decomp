// NationalRace.cpp
//
// The Nationals event (QuarryEvent.h): the base event's world with the
// runway lights, and the text it drops in once when the local racer starts
// the last lap.
#include <stdio.h>

#include "QuarryEvent.h"

#include "DebugAlloc.h"
#include "BikeRaceCore.h"
#include "RaceView.h"
#include "RenderTarget.h"
#include "TrackGame.h"
#include "EventManager.h"
#include "KrustyBikeCore.h"
#include "TrackOverlay.h"
#include "Krusty3DObjects.h"   // RunwayLights
#include "RaceMode.h"

NationalRace::NationalRace(int flags) : BaseQuarryEvent(flags)
{
    runwayLights = NULL;
    finishTextShown = 0;
    finishText = NULL;
}

NationalRace* NationalRace::Create(RenderTarget* target, LoadProgressFn progress)
{
    if (!BaseQuarryEvent::Create(target, progress))
        return NULL;
    if (runwayLights)
        runwayLights->SetRacer(raceView->localRacer);
    return this;
}

int NationalRace::Create3DObjects(const TextureContext* textures)
{
    char message[0x104];

    if (!BaseQuarryEvent::Create3DObjects(textures))
        return 0;
    runwayLights = (new (__FILE__, 53) RunwayLights(g_TrackGame->mode.visualCuesOn))
                     ->SetupLights(renderContext, lightManager, textures, eventTerrain);
    if (!AppendChild(runwayLights, -1)) {
        sprintf(message, "Runway Lights not loaded.\n");
        return 0;
    }
    return 1;
}

void NationalRace::CreateOverlays()
{
    char name[128];
    char message[128];

    BaseQuarryEvent::CreateOverlays();
    g_TrackGame->LoadResourceString(0x913, name, sizeof(name));
    finishText = new (__FILE__, 71) DropTextOverlay(1);
    finishText = finishText->Setup(renderContext, g_TrackGame->textureManager, 3.0f, 0, sizeof(name), name);
    if (!finishText)
        sprintf(message, "Drop Text Overlay not created.\n");
}

void NationalRace::AttachOverlays()
{
    BaseQuarryEvent::AttachOverlays();
    AppendChild(finishText, -1);
}

int NationalRace::Tick(float frameTime)
{
    BaseQuarryEvent::Tick(frameTime);
    if (g_TrackGame->mode.raceSettings.raceMode && g_TrackGame->mode.raceSettings.raceMode != kRaceModeGhostRace &&
        !g_TrackGame->uiInteractionBlocked && !finishTextShown) {
        if (raceView->localRacer->lapCount + 1 == g_TrackGame->mode.raceSettings.lapCount &&
            raceView->isRacing) {
            if (finishText)
                finishText->ReshowText();
            finishTextShown = 1;
        }
    }
    return 1;
}
