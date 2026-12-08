// Compile-only access-boundary layout checks in the caller's actual include view.
#include "KrustyBike.h"
#include "../../src/krusty2/Net.h"
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include "../../src/krusty2/Recorder.h"
#include "../../src/krusty2/EventManager.h"
#include "../../src/krusty2/TrackGame.h"
#include <stddef.h>
#define CHECK(n,x) typedef char n[(x)?1:-1]
CHECK(game_network,offsetof(TrackGame,LpNetworkInterface)==8);
CHECK(game_session,offsetof(TrackGame,eventManager)==0x570);
CHECK(recorder_pointer,offsetof(KrustyBike,netRecorder)==0x13fc);
CHECK(owner_racer,offsetof(TrackGameViewOwner,followedRacer)==0xa8);
CHECK(owner_ghost,offsetof(TrackGameViewOwner,ball)==0xdc);
CHECK(network_host,offsetof(NetworkInterface,isHost)==0x10);
extern "C" int BikeRecorderPrimary() {
    return (int)static_cast<GameObject*>(reinterpret_cast<VCRInterface*>(0x1000))-0x1000;
}
