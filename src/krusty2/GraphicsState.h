#ifndef GRAPHICS_STATE_H
#define GRAPHICS_STATE_H

#include "Guid.h"

class PCVideoCard;
struct DirectDrawSurface;

// Shared storage used by camera, display enumeration and texture management.
// These declarations join confirmed addresses; the original owning TUs are
// not established by this grouping. See docs/GRAPHICS_STATE.md.
extern const float g_DefaultNearPlane;
extern const float g_DefaultFarPlane;
extern const Guid g_BladeDeviceGuid;
extern unsigned short g_GammaRamp[3][256];
extern int g_DebugCountTextureMemory;
extern DirectDrawSurface* g_SharedMipTextureSurfaces[10];
extern DirectDrawSurface* g_SharedTextureSurfaces[10];
extern PCVideoCard* g_Displays[4];
extern int g_DisplayCount;

#endif
