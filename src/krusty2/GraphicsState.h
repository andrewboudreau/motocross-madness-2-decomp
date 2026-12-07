// GraphicsState.h
//
// The globals GraphicsState.cpp defines, which the camera, the display
// enumeration and the texture management share.
#ifndef GRAPHICS_STATE_H
#define GRAPHICS_STATE_H

#include "Guid.h"

class PCVideoCard;
struct DirectDrawSurface;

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
