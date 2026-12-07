// Writable bike controls confirmed from retail storage and decoded callers.
// This data-only grouping does not establish original TU ownership.
// Scalar declarations are shared with KrustyBikeTypes.h; this storage-only
// source does not need its class and per-TU vector-initializer dependencies.

// File-backed initial values; race setup subsequently reloads these controls.
int g_kbLatencyHiding = 1;
int g_kbRateLimiting = 1;
int g_kbAllowWarping = 1;
int g_kbUseExtrapLimit = 1;
float g_kbExtrapLimit = 0.5f;    // setup's 100 ms default is a later write
float g_kbLatencyThreshold = 0.5f;
float g_kbWarpThreshold = 0.2f;
int g_kbUseTimeReceived = 1;
int g_kbAllowNegative = 1;
int g_kbInterpolate = 1;
float g_kbStallThreshold = 1.0f; // remote-bike interval at which the stall hold starts
float g_kbStallHoldSec = 3.0f;   // length of that hold

// Loader-zeroed retail storage, not file-backed initialized words.
int g_kbUseLatencyThreshold;
int g_kbPadActive;
