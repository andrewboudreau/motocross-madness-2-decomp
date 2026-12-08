// PCTextureMap.h
//
// The PC texture class of PCTexMap.cpp, with the debug switches and shared
// surfaces it uses.
#ifndef PC_TEXTURE_MAP_H
#define PC_TEXTURE_MAP_H

#include "MemTag.h"
#include "RenderInterfaces.h"
#include "Pixtrans.h"
#include "TextureMap.h"
#include "VfwDeco.h"   // VfwDecompressor, the video decoder

// A debug switch: when set, PCTextureMap has the manager recount texture
// memory after it releases or recreates a surface. GraphicsState.cpp
// defines it.
extern int g_DebugCountTextureMemory;

#include "Lzw.h"

// bmpfile.cpp describes and writes the 8-bit level dumps.
#include "bmpfile.h"

// Shared texture surfaces reused across textures, indexed by mip count: the
// first for mipmapped textures, the second for single-level 555 and 565 ones.
// CreateSurface reuses and AddRefs them; TextureMapManager clears and
// releases them.
extern IDirectDrawSurface7* g_SharedMipTextureSurfaces[10];
extern IDirectDrawSurface7* g_SharedTextureSurfaces[10];

// A debug switch: when set, CreateSurface dumps the first level of every
// texture with DumpLevel. PCTexMap.cpp defines it.
extern int g_DebugDumpTextureLevels;

// Formats the name of a DirectDraw result; callers pass their __FILE__ and
// __LINE__.
void ReportDirectDrawError(long result, const char* file, int line);

// A texture on the PC: the bitmap in a system-memory surface with its mip
// levels, and the texture surface the device draws from.
class PCTextureMap : public TextureMap {
public:
    PCTextureMap(TextureMapManager* manager, int value);
    virtual ~PCTextureMap();
    // Creates the surfaces from `bits`.
    virtual int CreateSurface(void* bits, int width, int height, int stride, int minimumSize,
                              int sourceFormat, int format, ColorMapper* palette,
                              int flags, void* surfacePalette, int checkMemory, int unused,
                              int srcBlend, int destBlend, TextureContext* choice,
                              int alphaThreshold, unsigned int key);
    // Reads the texture from `stream`, then creates it through CreateSurface.
    virtual int LoadSurface(FileStream* stream, int width, int height, int minimumSize,
                            int fileFormat, int dataSize, int format, ColorMapper* palette,
                            int flags, void* surfacePalette, int srcBlend, int destBlend,
                            TextureContext* choice, int alphaThreshold, unsigned int key);
    virtual TextureMap* Clone();               // a copy of the texture
    virtual int IsResident();                 // whether the texture surface exists
    // Creates the texture surface from the system surface (or shares it).
    virtual int CreateTextureSurface(int upload, int asRenderTarget, int localVideo);
    // Uploads the system surface into the texture surface, level by level.
    virtual int Upload(struct Win32Rect* rect, int mode);
    virtual void ReleaseTextureSurface();     // releases the texture surface
    virtual int SetAsTexture();               // sets it as texture stage 0
    virtual void RecreateIfLost();            // restores a lost surface
    virtual void* LockSurface(void* rect, long* pitch, int flags);          // locks the system surface
    virtual int UnlockSurface(void* rect);        // unlocks it
    virtual int BuildMipLevels(int filter);       // builds the mip levels
    virtual void* LockLevel(int level);            // locks a mip level
    virtual int UnlockLevel(int level);          // unlocks it
    virtual int ApplyColorKey(unsigned int color);        // colour-keys every level
    virtual void Bind();                      // binds and applies the render states
    virtual int DumpAllLevels();              // dumps every mip level

    int RestoreTextureSurface();              // recreates a lost texture surface
    // Copies `rect` of the system surface to (x, y) in `destination`,
    // blending through `table` when given.
    int CopyRectTo(unsigned long x, unsigned long y, IDirectDrawSurface7* destination,
                              struct Win32Rect* rect, int flags, unsigned char* table);
    // Blits the system surface into `destination` unless `skip`.
    int BlitTo(void* destinationRect, IDirectDrawSurface7* destination,
                              void* sourceRect, int flags, int skip);
    // The mip level whose width is `width`, or 0.
    IDirectDrawSurface7* FindMipLevel(int width);
    int DumpLevel(IDirectDrawSurface7* surface, const char* name);             // dumps a level
    void SetColorKey(unsigned int color);           // sets the colour key
    int ColorKeyLevel(IDirectDrawSurface7* surface, unsigned int color);         // keys a level
    // Creates the system surface in the first of `formats` (0-terminated)
    // the device accepts.
    int CreateSystemSurface(DDSurfaceDesc2* desc, int flags, int* formats);
    void WriteLevel(DDSurfaceDesc2* desc, const char* name);            // writes a level

    IDirectDrawSurface7* systemSurface;    // system-memory surface (counted in DirectX memory)
    IDirectDrawSurface7* textureSurface;   // texture surface
    void* texturePalette;                      // palette for 8-bit textures
    VfwDecompressor* videoDecoder;
};

#endif
