// GameUiHelpers.h
//
// Small helpers the race and the menus share: the gate crossing test, a 2-D
// line intersection, and reading and writing profile values. The callers'
// own headers (RaceStatus.h, EcoSystem.h, DeviceSetup.h) declare them too.
#ifndef GAME_UI_HELPERS_H
#define GAME_UI_HELPERS_H

#include "MatrixUtil.h"

struct RaceGate;

// Whether moving from `from` to `to` crosses `gate` (a box of
// BikeRace.h's RaceGate kind): the x/z segment must cut the
// gate's across line within both, the height at the crossing must be within
// the gate's height, and with `direction` the move must go along the gate's
// facing. A gate at the origin never matches.
int CrossesGate(Vector3* from, Vector3* to, RaceGate* gate, int direction);

// Intersects the segment p0 + t * d0 with p1 + u * d1 (2-D),
// writing the parameters. 0 when the lines are parallel or a pointer is null.
int IntersectLines(float p0x, float p0y, float d0x, float d0y,
                          float p1x, float p1y, float d1x, float d1y,
                          float* t, float* u);

// A profile value as a float, `defaultValue` when the key is
// missing ("NONE").
float ReadIniFloat(const char* section, const char* key, double defaultValue,
                            const char* path);

// The profile API on `file`, joined to the current directory ("%s\\%s")
// unless it already holds a backslash.
void ReadIniString(const char* section, const char* key, const char* defaultValue,
                           char* buffer, int size, const char* file);
int ReadIniInt(const char* section, const char* key, int defaultValue,
                          const char* file);
void WriteIniString(const char* section, const char* key, const char* value,
                           const char* file);

#endif
