#ifndef PC_TEXTURE_MAP_H
#define PC_TEXTURE_MAP_H

#include "MemTag.h"
#include "RenderInterfaces.h"
#include "Pixtrans.h"
#include "TextureMap.h"
#include "VfwDeco.h"   // VfwDecompressor at PCTextureMap+0x7c

// 0x00689964 (.bss, read 4 times, never written): when set, PCTextureMap
// has the manager recount texture memory (0x00511580) after it releases or
// recreates a surface. Storage is supplied by GraphicsState.cpp.
extern int g_DebugCountTextureMemory;

#include "Lzw.h"

// bmpfile.cpp (cdecl): 0x004245f0 describes an 8-bit bitmap and 0x00424380
// writes it (the level dump).
#include "bmpfile.h"

// Shared texture surfaces reused across textures, indexed by mip count: 0x0068a36c
// for mipmapped, 0x0068a394 for single-level 555/565 textures (CreateSurface reuses
// and AddRefs them; TextureMapManager clears and releases them).
extern DirectDrawSurface* g_SharedMipTextureSurfaces[10];
extern DirectDrawSurface* g_SharedTextureSurfaces[10];

// 0x00689968 (writable loader-zero storage, DWORD read at 0x004c7096):
// when set, CreateSurface dumps the first level with DumpLevel (0x004c84e0).
// TextureSurfaceState.cpp supplies storage; no other direct address reference found.
extern int g_DebugDumpTextureLevels;

// cdecl 0x004c86e0: formats a DirectDraw result with the caller's __FILE__
// and __LINE__.
void ReportDirectDrawError(long result, const char* file, int line);

// RTTI: PCTextureMap : TextureMap (vtable 0x00555fec; its code sits among
// PCTexMap.cpp's literals). Names are provisional.
class PCTextureMap : public TextureMap {
public:
    PCTextureMap(TextureMapManager* manager, int value);
    virtual ~PCTextureMap();                  // 0x004c5f50 (deleting wrapper 0x004c5f30)
    // Creates the surfaces from `bits`.
    virtual int CreateSurface(void* bits, int width, int height, int stride, int minimumSize,
                              int sourceFormat, int format, ColorMapper* palette,
                              int flags, void* surfacePalette, int checkMemory, int unused,
                              int srcBlend, int destBlend, TextureContext* choice,
                              int alphaThreshold, unsigned int key);
    // Reads the texture from `stream`, then creates it through slot 4.
    virtual int LoadSurface(FileStream* stream, int width, int height, int minimumSize,
                            int fileFormat, int dataSize, int format, ColorMapper* palette,
                            int flags, void* surfacePalette, int srcBlend, int destBlend,
                            TextureContext* choice, int alphaThreshold, unsigned int key);
    virtual TextureMap* Clone();               // a copy of the texture
    virtual int IsResident();                 // whether +0x74 exists
    // Creates the texture surface from +0x70 (or shares it).
    virtual int CreateTextureSurface(int upload, int asRenderTarget, int localVideo);
    // Uploads +0x70 into +0x74, level by level.
    virtual int Upload(struct Win32Rect* rect, int mode);
    virtual void ReleaseTextureSurface();     // releases the texture surface
    virtual int SetAsTexture();               // sets it as texture stage 0
    virtual void RecreateIfLost();            // restores a lost surface
    virtual void* LockSurface(void* rect, long* pitch, int flags);          // locks +0x70
    virtual int UnlockSurface(void* rect);        // unlocks +0x70
    virtual int BuildMipLevels(int filter);       // builds the mip levels
    virtual void* LockLevel(int level);            // locks a mip level
    virtual int UnlockLevel(int level);          // unlocks it
    virtual int ApplyColorKey(unsigned int color);        // colour-keys every level
    virtual void Bind();                      // binds and applies the render states
    virtual int DumpAllLevels();              // dumps every mip level

    int RestoreTextureSurface();              // recreates a lost texture surface
    // Copies `rect` of +0x70 to (x, y) in `destination`,
    // blending through `table` when given.
    int CopyRectTo(unsigned long x, unsigned long y, DirectDrawSurface* destination,
                              struct Win32Rect* rect, int flags, unsigned char* table);
    // Blits +0x70 into `destination` unless `skip`.
    int BlitTo(void* destinationRect, DirectDrawSurface* destination,
                              void* sourceRect, int flags, int skip);
    // The mip level whose width is `width`, or 0.
    DirectDrawSurface* FindMipLevel(int width);
    int DumpLevel(DirectDrawSurface* surface, const char* name);             // dumps a level
    void SetColorKey(unsigned int color);           // sets the colour key
    int ColorKeyLevel(DirectDrawSurface* surface, unsigned int color);         // keys a level
    // Creates +0x70 with the first of `formats` (0-terminated)
    // the device accepts.
    int CreateSystemSurface(DDSurfaceDesc2* desc, int flags, int* formats);
    void WriteLevel(DDSurfaceDesc2* desc, const char* name);            // writes a level

    DirectDrawSurface* systemSurface;    // system-memory surface (counted in DirectX memory)
    DirectDrawSurface* textureSurface;   // texture surface
    void* texturePalette;                      // palette for 8-bit textures
    VfwDecompressor* videoDecoder;
};

#endif
