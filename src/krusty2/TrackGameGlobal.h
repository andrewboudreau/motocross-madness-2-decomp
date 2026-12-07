// TrackGameGlobal.h
//
// The pointer to the game object, declared without the TrackGame class for
// files that need only the pointer. MSZoneInterface.cpp defines it.
#ifndef TRACK_GAME_GLOBAL_H
#define TRACK_GAME_GLOBAL_H

class TrackGame;
extern TrackGame* g_TrackGame;

#endif
