// ZoneInterfaceLifetime.cpp
//
// MSZoneInterfaceBase's constructor, which TrackGame::CreateGameObjects runs
// on the networkGameObject it allocates.

#include "TrackGame.h"

MSZoneInterfaceBase::MSZoneInterfaceBase()
{
    directPlay = 0;
    lobby = 0;
}
