// TextureMap.h
//
// TextureMap, the base of every texture (Texmap.cpp).
#ifndef TEXTURE_MAP_H
#define TEXTURE_MAP_H

#include <stdio.h>

#include "BaseObject.h"
#include "TextureMapManager.h"
#include "Tgafile.h"

class ColorMapper;  // Quantize.h: a texture's colorMapper

// TextureContext, the loader's format choice, is declared with the loader.
#include "TextureLoader.h"

#include "FileStream.h"

// A render state and its value, for RenderTarget's SetRenderState.
struct TextureRenderState {
    int state;
    int value;
};

// The base of every texture: its size, pixel format, mip levels, palette and
// colour key, the render states it sets and its links in the manager's
// list. The surface methods are pure; PCTextureMap implements them.
class TextureMap : public BaseObject {
public:
    // Registers with `manager` when `registered`.
    TextureMap(TextureMapManager* manager, int registered);
    virtual ~TextureMap();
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
    int colorKeyValue;                        // colour key (DDCOLORKEY low; the high value follows)
    int colorKeyHighValue;
    int averageColor;                         // set by CreateSurface from Pixtrans's AverageColor
    int field_0x40;
    int statePairCount;                       // render-state pair count
    TextureRenderState statePairs[4];     // applied by Bind
    int mapFlags;                             // bit 0: a ManagedTexture
    int halvings;                             // the format choice's halvings (LoadSurface)
};

#endif
