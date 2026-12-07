#ifndef TEXTURE_MAP_H
#define TEXTURE_MAP_H

#include <stdio.h>

#include "BaseObject.h"
#include "TextureMapManager.h"
#include "Tgafile.h"

class ColorMapper;  // Quantize.h: the palette at TextureMap+0x2c

// TextureContext, the loader's format choice, is declared with the loader.
#include "TextureLoader.h"

#include "FileStream.h"

// A render state and its value (RenderTarget slot 8).
struct TextureRenderState {
    int state;
    int value;
};

// RTTI: TextureMap : BaseObject (vtable 0x00558354; its code sits among
// Texmap.cpp's literals). Slots 4-20 are pure (`_purecall`); they are named after
// PCTextureMap's overrides (DirectDraw/Direct3D calls in PCTexMap.cpp), and
// slots 4/5/8/19 agree with the krusty2 TerrainSurfaceBase and shadow views.
class TextureMap : public BaseObject {
public:
    // Registers with `manager` (0x005112f0) when `registered`.
    TextureMap(TextureMapManager* manager, int registered);
    virtual ~TextureMap();                            // 0x0050ab40 (deleting wrapper 0x0050a570)
    virtual int CreateSurface(void* bits, int width, int height, int stride, int minimumSize,
                              int sourceFormat, int format, ColorMapper* palette,
                              int flags, void* surfacePalette, int checkMemory, int unused,
                              int srcBlend, int destBlend, TextureContext* choice,
                              int alphaThreshold, unsigned int key) = 0;
    virtual int LoadSurface(FileStream* stream, int width, int height, int minimumSize,
                            int fileFormat, int dataSize, int format, ColorMapper* palette,
                            int flags, void* surfacePalette, int srcBlend, int destBlend,
                            TextureContext* choice, int alphaThreshold, unsigned int key) = 0;
    virtual TextureMap* Clone() = 0;
    virtual int IsResident() = 0;
    virtual int CreateTextureSurface(int upload, int asRenderTarget, int localVideo) = 0;
    virtual int Upload(struct Win32Rect* rect, int mode) = 0;
    virtual void ReleaseTextureSurface() = 0;
    virtual int SetAsTexture() = 0;
    virtual void RecreateIfLost() = 0;
    virtual void* LockSurface(void* rect, long* pitch, int flags) = 0;
    virtual int UnlockSurface(void* rect) = 0;
    virtual int BuildMipLevels(int filter) = 0;
    virtual void* LockLevel(int level) = 0;
    virtual int UnlockLevel(int level) = 0;
    virtual int ApplyColorKey(unsigned int color) = 0;
    virtual void Bind() = 0;
    virtual int DumpAllLevels() = 0;

    // Sets the SRCBLEND/DESTBLEND render states (0x13, 0x14) of an
    // alpha texture; 0 for other formats.
    int SetBlendModes(int srcBlend, int destBlend);

    TextureMap* nextTexture;                  // next in the manager's list
    TextureMap* previousTexture;              // previous in the manager's list
    TextureMapManager* ownerManager;          // manager (constructor argument)
    int textureWidth;                         // width
    int textureHeight;                        // height
    int minimumMipSize;                       // CreateSurface's minimum size: the load argument, or the width without mips
    int mapFormat;                            // pixel format
    int mipCount;                             // mip level count
    BaseObject* sourcePalette;                // released by the destructor
    ColorMapper* colorMapper;       // CreateSurface's palette; handed to the Pixtrans converters
    int usesColorKey;                         // has a colour key
    int colorKeyValue;                        // colour key (DDCOLORKEY low; high +0x38)
    int colorKeyHighValue;
    int averageColor;                         // Pixtrans AverageColor 0x004d24d0 (slot 4); Terrain.h's name
    int field_0x40;
    int statePairCount;                       // render-state pair count
    TextureRenderState statePairs[4];     // applied by slot 19 (length not established)
    int mapFlags;                             // bit 0: a ManagedTexture
    int halvings;                             // the format choice's halvings (slot 5)
};

#endif
