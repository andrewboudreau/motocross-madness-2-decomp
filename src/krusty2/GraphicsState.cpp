// GraphicsState.cpp
//
// Graphics globals that several units share: the blade device and the
// detail-level presets.
#include "GraphicsState.h"
#include "SoultreeLodSettings.h"

// The blade renderer's device.
const Guid g_BladeDeviceGuid = {
    0x706e9520, 0x6db1, 0x11d2, {0xb9, 0x01, 0x00, 0x10, 0x4b, 0x36, 0xae, 0x4b}
};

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
