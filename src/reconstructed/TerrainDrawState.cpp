// Writable grid/terrain counters and feature state confirmed from retail.
// Data grouping only: original translation-unit ownership is not established.
// Existing scalar declarations are in Griddraw.cpp and broadphase/Terrain.cpp.

int g_terrainDebugPage = -1;        // 0x00574714, file-backed sentinel

// Retail .data virtual tail: loader-zeroed, with ordinary runtime writers.
int g_terrainCacheBytes;
int g_gridDrawMemoryPeak;
int g_gridDrawMemory;
int g_gridDrawFrameCount;
int g_terrainAgeTime0;
int g_terrainAgeTime1;
int g_terrainCacheCount;
int g_terrainPrepareGeometryTicks;
int g_terrainRender3DTicks;
int g_terrainTotalTicks;
int g_terrainDualTextureProbed;
