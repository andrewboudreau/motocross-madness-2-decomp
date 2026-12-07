#ifndef RACE_STATUS_H
#define RACE_STATUS_H

#include "RaceView.h"

// RaceStatus.cpp (literal __FILE__ at 0x00572990): the per-racer status list
// (RaceStatusNode nodes, 0x54 bytes, DebugCalloc'd) that a race view
// builds for its racers, the gate and lap counting behind it, and the race
// order. All cdecl; names are provisional. See docs/RACESTATUS.md.

class Track;

// 0x00689c30 and 0x00689c48: debug lines of the next gate (BikeRace.h
// declares them for its slot 14), set by 0x004e59c0: the diagonal of its
// box (center - halfExtents to + 2 * halfExtents) and its direction
// (center to + 10 * direction), both raised by 3.
extern Vector3 g_GateDebugBoxLine[2], g_GateDebugDirectionLine[2];
// Cleared when the list is built; set once the view's own racer
// has finished.
extern int g_ViewRacerFinished;

// 0x0047b670 (gameui.cpp): whether moving from `from` to `to` crosses
// `gate`.
int CrossesGate(Vector3* from, Vector3* to, RaceGate* gate, int direction);

// Counts a lap when `from`..`to` crosses the finish `gate`
// (or `forced` when `skipTest`): lap time, lap start times by lap % 100,
// the best lap from the second lap on, `finished` at `lapLimit` unless
// `unlimited`.
int CountLap(Vector3* from, Vector3* to, unsigned short* laps, RaceGate* gate,
                          char* finished, int lapLimit, float* lapTime, float* lapTimes, float now,
                          float* lapStart, float* bestLap, int direction, int unlimited, int skipTest,
                          int forced);
// Advances `*current` through the gate list when crossed (back
// to `first` and a lap counted after the last), records the gate time by
// gate count % 600, and points the debug arrows at the next gate.
int AdvanceGate(Vector3* from, Vector3* to, RaceGate** current, RaceGate* first,
                          int* count, int* gateIndex, float* times, float now, int direction,
                          unsigned short* laps, float* lapTime, float* bestLap, float* lapStart, char* finished,
                          int lapLimit, int unlimited, int skipTest, int forced);
// Whether `list` has a node for `racer`.
int HasStatusNode(RaceStatusNode* list, KrustyBike* racer);
// Frees the nodes of racers whose GameObject +0x25 bit 0 is
// clear, detaching them from their racers.
int PruneStatusList(RaceStatusNode** list);
// Builds `*list` for `view`: its own racer, then (in some race
// modes) the AI racers, then the other racers.
int BuildStatusList(RaceStatusNode** list, BikeRace* view);
// Frees every node of `list`.
int FreeStatusList(RaceStatusNode* list);
// Track distances to `probe`, then orders `*list` by laps and
// distance and numbers the racers' positions.
int OrderByLapDistance(RaceStatusNode** list, Track* track, RaceGate* probe);
// Orders `*list` by gates passed and distance to the next gate
// and numbers the racers' positions.
int OrderByGates(RaceStatusNode** list);
// Each racer's time behind the leader, from gate times (`mode`
// 1) or lap times.
int ComputeTimeBehind(RaceStatusNode* list, int mode);
// Ranks the view's racers by score (+0x768) and, unless
// `keepRacing`, finishes them all when the time limit is up.
int RankByScore(int keepRacing);
// Per frame for a lap race: places each unfinished racer on the
// track (leading by 3.5 times its velocity), counts laps at `finish`, fills
// in the other racers' results once the view's racer has finished, and
// orders the list.
int UpdateLapRace(RaceStatusNode** list, Track* track, float frameTime, RaceGate* start,
                          RaceGate* finish, int lapLimit, int unlimited);
// Per frame for a gate race: counts each unfinished racer's
// gates from `firstGate`, reports a changed gate of the followed racer to
// the view owner, fills in the other racers' results once the view's racer
// has finished, and orders the list.
int UpdateGateRace(RaceStatusNode** list, RaceGate* firstGate, float frameTime, int lapLimit,
                          int unlimited);

#endif
