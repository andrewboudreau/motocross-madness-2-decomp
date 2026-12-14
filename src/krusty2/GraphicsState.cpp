// GraphicsState.cpp
//
// Graphics globals that several units share: the detail-level presets.
#include "GraphicsState.h"
#include "SoultreeLodSettings.h"

// The detail-level presets of the hardware and the blade renderers; Scene and
// BikeRace select a table.
SoultreeLodSetting g_NonBladeLodSettings[10] = {
    {5.5f, 1, 1, 1}, {5.0f, 1, 1, 1}, {4.5f, 1, 1, 1}, {4.0f, 1, 1, 1},
    {3.5f, 1, 1, 1}, {3.0f, 1, 1, 1}, {2.0f, 1, 1, 1}, {1.5f, 1, 1, 1},
    {1.0f, 1, 1, 1}, {1.0f, 1, 1, 1},
};
SoultreeLodSetting g_BladeLodSettings[10] = {
    {7.0f, 0, 0, 0}, {7.0f, 0, 0, 0}, {6.0f, 0, 0, 0}, {6.0f, 0, 0, 1},
    {5.0f, 0, 0, 1}, {4.0f, 1, 0, 1}, {4.0f, 1, 1, 1}, {3.0f, 1, 1, 1},
    {2.0f, 1, 1, 1}, {1.0f, 1, 1, 1},
};
SoultreeLodSetting* g_ActiveLodSettings; // selected at runtime
