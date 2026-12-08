// PCTexMap.cpp
//
// The PC texture. Its bitmap and mip chain live in a system-memory
// DirectDraw surface; the device draws from a texture surface made from it
// in video memory (or the system surface itself), uploaded level by level
// and recreated when lost. Loading from a file, the format conversion, the
// mip levels, the colour keys and the level dumps are here too.

#include "PCTextureMap.h"

#include <stdio.h>
#include <string.h>

#include "DebugAlloc.h"
#include "PCRenderTarget.h"
#include "TrackGame.h"
#include "ManagedTexture.h"
#include "D3DConstants.h"
#include "Quantize.h"
#include "SdkCompat.h"

// The texture debug switches PCTextureMap.h declares, both zero at load. When
// the first is set, the manager recounts its texture memory each time a
// surface is created or released; when the second is, CreateSurface dumps the
// first level of every texture.
int g_DebugCountTextureMemory;
int g_DebugDumpTextureLevels;

PCTextureMap::PCTextureMap(TextureMapManager* manager, int value) : TextureMap(manager, value)
{
    systemSurface = NULL;
    textureSurface = NULL;
    texturePalette = NULL;
    videoDecoder = NULL;
}

// Frees the decoder, takes the system-memory surface's size
// (bytes per pixel x height x width, 4/3 more with mip levels) off the
// DirectX memory count and releases it, then releases the texture surface.
PCTextureMap::~PCTextureMap()
{
    if (videoDecoder) {
        delete videoDecoder;
        videoDecoder = NULL;
    }
    if (systemSurface) {
        float scale = 1.0f;
        if (mipCount != 1)
            scale = 4.0f / 3.0f;
        g_MemTagStack->SubtractDirectXBytes(
            (int)(PixelFormatBytesPerPixel(mapFormat) * textureHeight * textureWidth * scale));
        systemSurface->Release();
        systemSurface = NULL;
    }
    if (textureSurface) {
        textureSurface->Release();
        textureSurface = NULL;
        if (g_DebugCountTextureMemory)
            ownerManager->CountTextureMemory();
    }
}

void PCTextureMap::RecreateIfLost()
{
    if (textureSurface && textureSurface->IsLost()) {
        ReleaseTextureSurface();
        CreateTextureSurface(1, 0, 0);
        if (g_DebugCountTextureMemory)
            ownerManager->CountTextureMemory();
    }
}

// The larger of two formats' pixel sizes.
//! codegen: the larger size re-evaluated, max-macro style -> PCTEXTUREMAP.md#loadsurface
static inline int LargerPixelSize(int first, int second)
{
    return PixelFormatBytesPerPixel(first) > PixelFormatBytesPerPixel(second) ? PixelFormatBytesPerPixel(first)
                                                                         : PixelFormatBytesPerPixel(second);
}

// Reads `rows` rows of `rowSize` bytes; whether they were all read.
static inline int ReadRows(FileStream* stream, void* bits, int rowSize, int rows)
{
    return stream->Read(bits, rowSize, rows) == rows;
}

// Reads the texture from `stream`. Files with mip levels hold a
// table of level offsets (relative to where each entry is read) and the
// levels from 1x1 up, each either raw or compressed (a zero size means the
// size follows); levels at least `minimumSize` wide are converted into the
// surfaces CreateSurface makes, larger levels than the choice allows are
// skipped. Other files hold one image, which is halved as the choice asks
// and handed to CreateSurface.
int PCTextureMap::LoadSurface(FileStream* stream, int width, int height, int minimumSize,
                              int fileFormat, int dataSize, int format, ColorMapper* palette,
                              int flags, void* surfacePalette, int srcBlend, int destBlend,
                              TextureContext* choice, int alphaThreshold, unsigned int key)
{
    int offsets[12];
    DDSCaps2 caps;
    DDSurfaceDesc2 desc;
    int sourceFormat = DecodedFormat(fileFormat);
    if (choice) {
        format = IsFormat4444Or8888(format) ? choice->alphaFormat : choice->opaqueFormat;
        halvings = choice->halvings;
    } else {
        halvings = 0;
    }
    void* buffer = ownerManager->GrowScratchBuffer(LargerPixelSize(sourceFormat, format) * width * height);
    if (!buffer)
        return 0;
    void* bits = ownerManager->GrowSecondScratchBuffer(LargerPixelSize(sourceFormat, format) * width * height + 4);
    if (!bits)
        return 0;
    if (HasMipLevels(fileFormat)) {
        int levelWidth = width;
        if (choice) {
            for (int i = 0; i < choice->halvings && levelWidth > 32; i++) {
                levelWidth >>= 1;
                height >>= 1;
            }
        }
        if (!CreateSurface(NULL, levelWidth, height, levelWidth, minimumSize, sourceFormat, format, palette,
                           flags, surfacePalette, 1, 0, srcBlend, destBlend, NULL, alphaThreshold, key))
            return 0;

        int side = 1;
        int level = 0;
        int position;
        do {
            position = stream->Tell();
            if (stream->Read(&offsets[level], 4, 1) != 1)
                return 0;
            offsets[level] += position;
            side <<= 1;
            level++;
        } while (side <= width);
        position = stream->Tell();
        if (stream->Read(&offsets[level], 4, 1) != 1)
            return 0;
        offsets[level] += position;

        int levelSide = 1;
        int levelHeight = 1;
        level = 0;
        do {
            dataSize = offsets[level + 1] - offsets[level];
            if (IsCompressedFormat(fileFormat) &&
                dataSize != BytesPerPixel(fileFormat) * levelHeight * levelSide) {
                if (!dataSize && stream->Read(&dataSize, 4, 1) != 1)
                    return 0;
                if (stream->Read(buffer, 1, dataSize) != dataSize)
                    return 0;
                switch (fileFormat) {
                case 0x15:
                case 0x16:
                case 0x17:
                case 0x18:
                case 0x19:
                case 0x1a:
                case 0x1b:
                    ExpandLzw(static_cast<unsigned char*>(bits), buffer, BytesPerPixel(fileFormat) * levelHeight * levelSide);
                    break;
                case 0x14:
                    bits = ownerManager->GrowSecondScratchBuffer(PixelFormatBytesPerPixel(sourceFormat) * levelHeight *
                                                               levelSide + 4);
                    if (!bits)
                        return 0;
                    break;
                }
            } else if (!ReadRows(stream, bits, BytesPerPixel(fileFormat) * levelSide, levelHeight)) {
                return 0;
            }
            if (levelSide >= minimumSize) {
                memset(&caps, 0, sizeof(caps));
                caps.caps = DDSCAPS_TEXTURE | DDSCAPS_MIPMAP;
                int surfaceSide = levelWidth;
                IDirectDrawSurface7* surface = systemSurface;
                for (; surfaceSide > levelSide; surfaceSide /= 2) {
                    IDirectDrawSurface7* next;
                    long result = surface->GetAttachedSurface(&caps, &next);
                    if (result && result != (long)DDERR_NOTFOUND)
                        return 0;
                    surface = next;
                }
                if (surfaceSide == levelSide) {
                    memset(&desc, 0, sizeof(desc));
                    desc.size = sizeof(desc);
                    if (surface->Lock(NULL, &desc, DDLOCK_WAIT | DDLOCK_NOSYSLOCK, NULL))
                        return 0;
                    int stride = desc.pitch / PixelFormatBytesPerPixel(format);
                    ConvertPixels(desc.surface, bits, levelSide, levelHeight, stride, levelSide, mapFormat,
                                          sourceFormat, 0, palette, alphaThreshold, key);
                    if (surface->Unlock(NULL))
                        return 0;
                }
            }
            levelSide <<= 1;
            levelHeight <<= 1;
            level++;
        } while (levelSide <= levelWidth);

        if (levelWidth < width) {
            do {
                dataSize = offsets[level + 1] - offsets[level];
                if (IsCompressedFormat(fileFormat) &&
                    dataSize != BytesPerPixel(fileFormat) * levelHeight * levelSide) {
                    if (!dataSize && stream->Read(&dataSize, 4, 1) != 1)
                        return 0;
                    if (stream->Read(buffer, 1, dataSize) != dataSize)
                        return 0;
                } else if (!ReadRows(stream, bits, BytesPerPixel(fileFormat) * levelSide, levelHeight)) {
                    return 0;
                }
                level++;
                levelSide <<= 1;
                levelHeight <<= 1;
            } while (levelSide <= width);
        }
        return 1;
    }

    if (IsCompressedFormat(fileFormat) && dataSize != BytesPerPixel(fileFormat) * width * height) {
        if (!dataSize && stream->Read(&dataSize, 4, 1) != 1)
            return 0;
        if (stream->Read(buffer, 1, dataSize) != dataSize)
            return 0;
        switch (fileFormat) {
        case 6:
        case 7:
        case 8:
        case 9:
        case 10:
        case 11:
        case 12:
            ExpandLzw(static_cast<unsigned char*>(bits), buffer, BytesPerPixel(fileFormat) * width * height);
            break;
        case 5:
            bits = ownerManager->GrowSecondScratchBuffer(PixelFormatBytesPerPixel(sourceFormat) * width * height + 4);
            if (!bits)
                return 0;
            break;
        }
    } else {
        dataSize = BytesPerPixel(fileFormat) * width * height;
        if (stream->Read(bits, 1, dataSize) != dataSize)
            return 0;
    }
    if (choice) {
        int count = choice->halvings;
        while (width > 32 && count--) {
            if (Downsample(buffer, bits, width / 2, height / 2, width / 2, width, 1, sourceFormat,
                                      palette, 2)) {
                width /= 2;
                height /= 2;
                memcpy(bits, buffer, PixelFormatBytesPerPixel(sourceFormat) * width * height);
            }
        }
    }
    return CreateSurface(bits, width, height, width, minimumSize, sourceFormat, format, palette, flags,
                         surfacePalette, 1, 0, srcBlend, destBlend, NULL, alphaThreshold, key);
}

// Tries `formats` in turn (0-terminated) until the display creates the
// system surface from `desc` in one the render target accepts (flag 4 skips
// that check), then counts the surface (4/3 more with mip levels) in DirectX
// memory.
int PCTextureMap::CreateSystemSurface(DDSurfaceDesc2* desc, int flags, int* formats)
{
    for (; *formats; formats++) {
        mapFormat = *formats;
        if (desc->flags & 0x1000)
            FillPixelFormat(mapFormat, &desc->pixelFormat);
        if ((flags & 4 || LpGame->renderTarget->SupportsTextureFormat(mapFormat)) &&
            !LpGame->display->directDraw->CreateSurface(desc, &systemSurface, NULL)) {
            float scale = 1.0f;
            if (mipCount != 1)
                scale = 4.0f / 3.0f;
            g_MemTagStack->AddDirectXBytes(
                (int)(PixelFormatBytesPerPixel(mapFormat) * textureHeight * textureWidth * scale));
            return 1;
        }
    }
    return 0;
}

// Appends a render-state pair for Bind to apply.
static inline void AppendRenderStatePair(TextureMap* map, int state, int value)
{
    map->statePairs[map->statePairCount].state = state;
    map->statePairs[map->statePairCount].value = value;
    map->statePairCount++;
}

// Sets the texture up from `bits` (or empty): picks the format,
// counts the mip levels down to `minimumSize`, reuses a shared surface or
// creates one (trying formats in order), converts the bits into it, builds
// the mip levels and records the alpha or colour-key render states.
//! nonmatching -> PCTEXTUREMAP.md#createsurface
int PCTextureMap::CreateSurface(void* bits, int width, int height, int stride, int minimumSize,
                                int sourceFormat, int format, ColorMapper* palette,
                                int flags, void* surfacePalette, int checkMemory, int unused,
                                int srcBlend, int destBlend, TextureContext* choice,
                                int alphaThreshold, unsigned int key)
{
    int mipmapped;
    DDSurfaceDesc2 desc;
    unsigned char pixelFormat[0x20];
    DDSCaps2 caps;
    int shared;
    textureWidth = width;
    textureHeight = height;
    minimumMipSize = minimumSize;
    colorMapper = palette;
    texturePalette = surfacePalette;
    if (choice)
        format = IsFormat4444Or8888(format) ? choice->alphaFormat : choice->opaqueFormat;
    mapFormat = format;
    FillPixelFormat(format, pixelFormat);
    mipmapped = flags & 2;
    mipCount = 1;
    if (!mipmapped) {
        minimumMipSize = width;
        if (!systemSurface) {
            memset(&desc, 0, sizeof(desc));
            desc.size = sizeof(desc);
            desc.height = height;
            desc.width = width;
            memcpy(&desc.pixelFormat, pixelFormat, sizeof(pixelFormat));
            desc.flags = (~flags & 4) << 10 | 7;
            shared = 0;
            if (flags & 4) {
                desc.caps[0] = DDSCAPS_SYSTEMMEMORY;
            } else {
                desc.caps[0] = DDSCAPS_TEXTURE;
                if (!(flags & 8) && !LpGame->bladeRenderer &&
                    !(LpGame->texturesCached) &&
                    (mapFormat == 555 || mapFormat == 565)) {
                    shared = 1;
                    if (g_SharedTextureSurfaces[mipCount]) {
                        systemSurface = g_SharedTextureSurfaces[mipCount];
                        systemSurface->AddRef();
                    } else {
                        desc.caps[0] = DDSCAPS_SYSTEMMEMORY | DDSCAPS_TEXTURE;
                    }
                } else {
                    desc.caps[0] = DDSCAPS_SYSTEMMEMORY | DDSCAPS_TEXTURE;
                }
            }
            if (!systemSurface) {
                if (mapFormat == 4444) {
                    int formats[] = {mapFormat, 1555, 555, 565, 0};
                    if (!CreateSystemSurface(&desc, flags, formats))
                        goto failed;
                } else if (mapFormat == 1555) {
                    int formats[] = {mapFormat, 555, 565, 0};
                    if (!CreateSystemSurface(&desc, flags, formats))
                        goto failed;
                } else if (mapFormat == 8) {
                    int formats[] = {mapFormat, 555, 565, 0};
                    if (!CreateSystemSurface(&desc, flags, formats))
                        goto failed;
                } else if (mapFormat == 555) {
                    int formats[] = {mapFormat, 565, 0};
                    if (!CreateSystemSurface(&desc, flags, formats))
                        goto failed;
                } else if (mapFormat == 565) {
                    int formats[] = {mapFormat, 555, 0};
                    if (!CreateSystemSurface(&desc, flags, formats))
                        goto failed;
                } else if (LpGame->display->directDraw->CreateSurface(&desc, &systemSurface, NULL)) {
                    goto failed;
                }
            }
            if (shared) {
                g_SharedTextureSurfaces[mipCount] = systemSurface;
                systemSurface->AddRef();
            }
            if (texturePalette && mapFormat == 8 && systemSurface->SetPalette(texturePalette))
                goto failed;
        }
    } else {
        int levelWidth = width;
        int levelHeight = height;
        for (;;) {
            levelWidth >>= 1;
            levelHeight >>= 1;
            if (levelWidth < minimumSize && levelHeight < minimumSize)
                break;
            mipCount++;
        }
        if (bits && sourceFormat != mapFormat &&
            (!checkMemory || PixelFormatBytesPerPixel(565) > PixelFormatBytesPerPixel(sourceFormat)) &&
            !ownerManager->GrowSecondScratchBuffer(PixelFormatBytesPerPixel(565) * width * height))
            return 0;
        if (!systemSurface) {
            memset(&desc, 0, sizeof(desc));
            desc.size = sizeof(desc);
            desc.height = height;
            desc.width = width;
            desc.mipMapCount = mipCount;
            memcpy(&desc.pixelFormat, pixelFormat, sizeof(pixelFormat));
            shared = 0;
            desc.flags = DDSD_CAPS | DDSD_HEIGHT | DDSD_WIDTH | DDSD_PIXELFORMAT | DDSD_MIPMAPCOUNT;
            if (flags & 4) {
                desc.caps[0] = DDSCAPS_MIPMAP | DDSCAPS_COMPLEX | DDSCAPS_SYSTEMMEMORY;
            } else {
                desc.caps[0] = DDSCAPS_TEXTURE | DDSCAPS_MIPMAP | DDSCAPS_COMPLEX;
                if (!(flags & 8) && !LpGame->bladeRenderer &&
                    !(LpGame->texturesCached) &&
                    (mapFormat == 555 || mapFormat == 565)) {
                    shared = 1;
                    if (g_SharedMipTextureSurfaces[mipCount]) {
                        systemSurface = g_SharedMipTextureSurfaces[mipCount];
                        systemSurface->AddRef();
                    } else {
                        desc.caps[0] = DDSCAPS_TEXTURE | DDSCAPS_MIPMAP | DDSCAPS_COMPLEX | DDSCAPS_SYSTEMMEMORY;
                    }
                } else {
                    desc.caps[0] = DDSCAPS_TEXTURE | DDSCAPS_MIPMAP | DDSCAPS_COMPLEX | DDSCAPS_SYSTEMMEMORY;
                }
            }
            if (!systemSurface) {
                if (mapFormat == 4444) {
                    int formats[] = {mapFormat, 1555, 555, 565, 0};
                    if (!CreateSystemSurface(&desc, flags, formats))
                        goto failed;
                } else if (mapFormat == 1555) {
                    int formats[] = {mapFormat, 555, 565, 0};
                    if (!CreateSystemSurface(&desc, flags, formats))
                        goto failed;
                } else if (mapFormat == 8) {
                    int formats[] = {mapFormat, 555, 565, 0};
                    if (!CreateSystemSurface(&desc, flags, formats))
                        goto failed;
                } else if (mapFormat == 555) {
                    int formats[] = {mapFormat, 565, 0};
                    if (!CreateSystemSurface(&desc, flags, formats))
                        goto failed;
                } else if (mapFormat == 565) {
                    int formats[] = {mapFormat, 555, 0};
                    if (!CreateSystemSurface(&desc, flags, formats))
                        goto failed;
                }
            }
            if (shared) {
                g_SharedMipTextureSurfaces[mipCount] = systemSurface;
                systemSurface->AddRef();
            }
            if (texturePalette && mapFormat == 8 && systemSurface->SetPalette(texturePalette))
                goto failed;
        }
    }
    if (systemSurface->GetCaps(&caps))
        goto failed;
    if (bits) {
        memset(&desc, 0, sizeof(desc));
        desc.size = sizeof(desc);
        if (systemSurface->Lock(NULL, &desc, DDLOCK_WAIT | DDLOCK_NOSYSLOCK, NULL))
            goto failed;
        void* destination = desc.surface;
        int bytesPerPixel = PixelFormatBytesPerPixel(mapFormat);
        ConvertPixels(destination, bits, width, height, desc.pitch / bytesPerPixel, stride, mapFormat,
                              sourceFormat, 0, palette, alphaThreshold, key);
        if (!(flags & 4))
            averageColor = AverageColor(destination, desc.width, desc.height, desc.pitch / bytesPerPixel,
                                               mapFormat, palette);
        if (systemSurface->Unlock(NULL))
            goto failed;
        if (mipmapped && !BuildMipLevels(2))
            goto failed;
    }
    if (g_DebugDumpTextureLevels)
        DumpLevel(systemSurface, NULL);
    if (IsFormat4444Or8888(format) & !IsFormat4444Or8888(mapFormat)) {
        ApplyColorKey(0xff00ff);
        return 1;
    }
    if (IsFormat4444Or8888(mapFormat)) {
        AppendRenderStatePair(this, 0x29, 0);
        AppendRenderStatePair(this, 0x1b, 1);
        AppendRenderStatePair(this, 0x13, srcBlend);
        AppendRenderStatePair(this, 0x14, destBlend);
    } else {
        AppendRenderStatePair(this, 0x29, 0);
        AppendRenderStatePair(this, 0x1b, 0);
    }
    return 1;
failed:
    return 0;
}

// A copy of the texture (a ManagedTexture registered with this one's cache,
// or a PCTextureMap of the game's manager), filled from the system surface
// through its CreateSurface and given the same colour key; 0 on failure.
//! nonmatching -> PCTEXTUREMAP.md#clone
TextureMap* PCTextureMap::Clone()
{
    TextureMap* copy;
    TextureMapManager* manager;
    int cached = (mapFlags & 1) != 0;
    if (cached) {
        manager = ownerManager;
        copy = new(__FILE__, 976) ManagedTexture(manager);
        copy->mapFlags |= 1;
        ((ManagedTexture*)this)->group->AddTexture((ManagedTexture*)copy);
    } else {
        manager = LpGame->textureManager;
        copy = new(__FILE__, 986) PCTextureMap(manager, 1);
    }
    if (systemSurface) {
        DDSurfaceDesc2 desc;
        memset(&desc, 0, sizeof(desc));
        desc.size = sizeof(desc);
        if (!systemSurface->Lock(NULL, &desc, DDLOCK_WAIT | DDLOCK_READONLY | DDLOCK_NOSYSLOCK, NULL)) {
            int systemMemory = 0;
            int noAlpha = 0;
            if (!(desc.caps[0] & 0x30000000))
                systemMemory = 8;
            if (!(desc.caps[0] & 0x1000))
                noAlpha = 4;
            int created = copy->CreateSurface(desc.surface, textureWidth, textureHeight,
                                              desc.pitch / PixelFormatBytesPerPixel(mapFormat), minimumMipSize,
                                              mapFormat, mapFormat, colorMapper, noAlpha | systemMemory,
                                              texturePalette, 0, 0, 2, 1, NULL, 0x80, 0xff00ff);
            if (!systemSurface->Unlock(NULL) && created) {
                if (usesColorKey) {
                    if (mapFormat == 8) {
                        copy->ApplyColorKey((colorMapper->entries[colorKeyValue][0] << 8 |
                                             colorMapper->entries[colorKeyValue][1]) << 8 |
                                                   colorMapper->entries[colorKeyValue][2]);
                    } else {
                        unsigned int key = colorKeyValue;
                        unsigned int color;
                        if (mapFormat == 555)
                            color = (key & 0x7c00) << 9 | (key & 0x3e0) << 6 | (key & 0x1f) << 3;
                        else
                            color = (key & 0xf800) << 8 | (key & 0x7e0) << 5 | (key & 0x1f) << 3;
                        copy->ApplyColorKey(color);
                    }
                }
                return copy;
            }
        }
    }
    delete copy;
    return NULL;
}

int PCTextureMap::RestoreTextureSurface()
{
    if (textureSurface && textureSurface->IsLost()) {
        textureSurface->Release();
        if (systemSurface == textureSurface)
            systemSurface = NULL;
        textureSurface = NULL;
        return CreateTextureSurface(1, 0, 0);
    }
    return 1;
}

int PCTextureMap::IsResident()
{
    return textureSurface != NULL;
}

// Creates the texture surface from the system surface (or shares the system
// surface when it is already in non-local video memory and `localVideo` is
// clear, or when the game draws through the Blade renderer); `asRenderTarget`
// adds DDSCAPS_3DDEVICE, and `upload` then has Upload fill it.
int PCTextureMap::CreateTextureSurface(int upload, int asRenderTarget, int localVideo)
{
    if (textureSurface)
        goto done;
    if (systemSurface) {
        DDSCaps2 caps;
        if (systemSurface->GetCaps(&caps))
            goto failed;
        if (caps.caps & DDSCAPS_NONLOCALVIDMEM && !localVideo || LpGame->bladeRenderer) {
            textureSurface = systemSurface;
            systemSurface->AddRef();
        } else {
            DDSurfaceDesc2 desc;
            memset(&desc, 0, sizeof(desc));
            desc.size = sizeof(desc);
            if (systemSurface->GetSurfaceDesc(&desc))
                goto failed;
            desc.flags &= 0x3f087;
            desc.caps[0] = desc.caps[0] & 0xcffff7ff | (asRenderTarget ? DDSCAPS_3DDEVICE : 0) | DDSCAPS_VIDEOMEMORY;
            if (LpGame->display->isAGP && localVideo)
                desc.caps[0] |= DDSCAPS_LOCALVIDMEM;
            desc.pitch = 0;
            if (!textureSurface &&
                LpGame->display->directDraw->CreateSurface(&desc, &textureSurface, NULL))
                goto failed;
            if (texturePalette && mapFormat == 8 && textureSurface->SetPalette(texturePalette))
                goto failed;
            if (g_DebugCountTextureMemory)
                ownerManager->CountTextureMemory();
        }
    }
    if (upload && textureSurface != systemSurface)
        Upload(NULL, -1);
    if (!textureSurface)
        goto failed;
done:
    return 1;
failed:
    return 0;
}

void PCTextureMap::ReleaseTextureSurface()
{
    if (textureSurface) {
        textureSurface->Release();
        textureSurface = NULL;
        if (g_DebugCountTextureMemory)
            ownerManager->CountTextureMemory();
    }
}

// Copies the system surface into the texture surface with BltFast, level by
// level down the mip chain, halving the rectangle each time: `rect` when the
// display can blit part of a texture, else the whole texture. Then sets the
// colour key. A `mode` of 0 or below -1 on a display that can blit part of a
// texture has the device Load it instead.
//! codegen: the level loop's two size tests as separate breaks -> PCTEXTUREMAP.md#upload
int PCTextureMap::Upload(Win32Rect* rect, int mode)
{
    if (!systemSurface || !textureSurface)
        return 0;
    IDirectDrawSurface7* source = systemSurface;
    IDirectDrawSurface7* destination = textureSurface;
    if (mode > 0 || mode == -1 && LpGame->display->partialTextureUploadResult > 0 ||
        LpGame->display->partialTextureUploadResult <= 0) {
        Win32Rect area;
        if (rect && LpGame->display->partialTextureUploadResult > 0) {
            area = *rect;
        } else {
            area.left = 0;
            area.top = 0;
            area.right = textureWidth;
            area.bottom = textureHeight;
        }
        DDSCaps2 caps;
        memset(&caps, 0, sizeof(caps));
        caps.caps = DDSCAPS_TEXTURE | DDSCAPS_MIPMAP;
        while (1) {
            if (area.right - area.left <= 0)
                break;
            if (area.bottom - area.top <= 0)
                break;
            if (destination->BltFast(area.left, area.top, source, &area, DDBLTFAST_WAIT))
                return 0;
            IDirectDrawSurface7* nextSource;
            IDirectDrawSurface7* nextDestination;
            long sourceResult = source->GetAttachedSurface(&caps, &nextSource);
            long destinationResult = destination->GetAttachedSurface(&caps, &nextDestination);
            if (sourceResult || destinationResult)
                break;
            source = nextSource;
            destination = nextDestination;
            area.top >>= 1;
            area.left >>= 1;
            area.bottom >>= 1;
            area.right >>= 1;
        }
        if (usesColorKey && textureSurface->SetColorKey(DDCKEY_SRCBLT, &colorKeyValue))
            return 0;
        return 1;
    }
    if (destination != source)
        ((PCRenderTarget*)LpGame->renderTarget)
            ->device->Load(destination, NULL, source, NULL, 0);
    return 0;
}

// Fills each mip level by downsampling the level above it.
int PCTextureMap::BuildMipLevels(int filter)
{
    IDirectDrawSurface7* level;
    void* sourceBits;
    int bytesPerPixel;
    int stride;
    long result;
    DDSCaps2 caps;
    DDSurfaceDesc2 desc;
    memset(&caps, 0, sizeof(caps));
    caps.caps = DDSCAPS_TEXTURE | DDSCAPS_MIPMAP;
    bytesPerPixel = PixelFormatBytesPerPixel(mapFormat);
    IDirectDrawSurface7* parent = systemSurface;
    memset(&desc, 0, sizeof(desc));
    desc.size = sizeof(desc);
    if (parent->Lock(NULL, &desc, DDLOCK_WAIT | DDLOCK_NOSYSLOCK, NULL))
        goto failed;
    stride = desc.pitch / bytesPerPixel;
    sourceBits = desc.surface;
    result = parent->GetAttachedSurface(&caps, &level);
    while (!result) {
        memset(&desc, 0, sizeof(desc));
        desc.size = sizeof(desc);
        if (level->Lock(NULL, &desc, DDLOCK_WAIT | DDLOCK_NOSYSLOCK, NULL))
            goto failed;
        int sourceStride = stride;
        stride = desc.pitch / bytesPerPixel;
        Downsample(desc.surface, sourceBits, desc.width, desc.height, stride, sourceStride, 1,
                              mapFormat, colorMapper, filter);
        if (parent->Unlock(NULL))
            goto failed;
        sourceBits = desc.surface;
        parent = level;
        result = parent->GetAttachedSurface(&caps, &level);
    }
    if (result != (long)DDERR_NOTFOUND) {
        ReportDirectDrawError(result, __FILE__, 1421);
        return 0;
    }
    if (parent->Unlock(NULL))
        goto failed;
    return 1;
failed:
    return 0;
}

int PCTextureMap::SetAsTexture()
{
    if (textureSurface &&
        !((PCRenderTarget*)LpGame->renderTarget)->device->SetTexture(0, textureSurface))
        return 1;
    return 0;
}

void PCTextureMap::Bind()
{
    SetAsTexture();
    for (int i = 0; i < statePairCount; i++)
        LpGame->renderTarget->SetRenderState(statePairs[i].state, statePairs[i].value, 0);
}

void* PCTextureMap::LockSurface(void* rect, long* pitch, int flags)
{
    DDSurfaceDesc2 desc;
    memset(&desc, 0, sizeof(desc));
    desc.size = sizeof(desc);
    if (systemSurface->Lock(rect, &desc, flags, NULL))
        return NULL;
    if (pitch)
        *pitch = desc.pitch;
    return desc.surface;
}

int PCTextureMap::UnlockSurface(void* rect)
{
    return !systemSurface->Unlock(rect);
}

void* PCTextureMap::LockLevel(int level)
{
    IDirectDrawSurface7* surface = FindMipLevel(level);
    if (surface) {
        DDSurfaceDesc2 desc;
        memset(&desc, 0, sizeof(desc));
        desc.size = sizeof(desc);
        if (!surface->Lock(NULL, &desc, DDLOCK_WAIT | DDLOCK_NOSYSLOCK, NULL))
            return desc.surface;
    }
    return NULL;
}

int PCTextureMap::UnlockLevel(int level)
{
    IDirectDrawSurface7* surface = FindMipLevel(level);
    if (surface && !surface->Unlock(NULL))
        return 1;
    return 0;
}

int PCTextureMap::BlitTo(void* destinationRect, IDirectDrawSurface7* destination,
                                        void* sourceRect, int flags, int skip)
{
    if (!skip)
        return !destination->Blt(destinationRect, systemSurface, sourceRect, flags, NULL);
    return 0;
}

// Copies `rect` of the system surface to (x, y) in `destination`. Without a
// table this is BltFast; with one, both surfaces are locked and each
// destination pixel becomes table[source << 8 | destination], clipped to
// the destination. Every non-8-bit format takes the 16-bit path, which
// reads a byte at the address held in the destination pixel (a low value
// faults).
//! nonmatching -> TEXTURE_RECT_COPY.md#source-form-and-access-order
int PCTextureMap::CopyRectTo(unsigned long x, unsigned long y, IDirectDrawSurface7* destination,
                                        Win32Rect* rect, int flags, unsigned char* table)
{
    DDSurfaceDesc2 source;
    DDSurfaceDesc2 target;
    long left, top, right, bottom;
    if (!table) {
        if (destination->BltFast(x, y, systemSurface, rect, flags))
            goto failed;
        return 1;
    }
    memset(&source, 0, sizeof(source));
    source.size = sizeof(source);
    if (systemSurface->Lock(NULL, &source, DDLOCK_WAIT | DDLOCK_READONLY | DDLOCK_NOSYSLOCK, NULL))
        goto failed;
    memset(&target, 0, sizeof(target));
    target.size = sizeof(target);
    if (destination->Lock(NULL, &target, DDLOCK_WAIT | DDLOCK_READONLY | DDLOCK_NOSYSLOCK, NULL))
        goto failed;
    top = rect->top;
    bottom = rect->bottom;
    left = rect->left;
    right = rect->right;
    if (x < target.width && y < target.height) {
        if (right - left + x + 1 >= target.width)
            right = target.width - x + left - 2;
        if (bottom - top + y + 1 >= target.height)
            bottom = target.height - y + top - 2;
        if (target.pixelFormat.bitCount == 8) {
            unsigned char* from = (unsigned char*)source.surface + source.pitch * top + left;
            unsigned char* to = (unsigned char*)target.surface + target.pitch * y + x;
            for (long row = top; row <= bottom; row++) {
                unsigned char* pixel = to;
                unsigned char* line = from - left;
                for (long column = left; column <= right; column++, pixel++)
                    *pixel = table[(line[column] << 8) + *pixel];
                from += source.pitch;
                to += target.pitch;
            }
        } else {
            unsigned short* from = (unsigned short*)source.surface + source.pitch * top / 2 + left;
            unsigned short* to = (unsigned short*)target.surface + target.pitch * y / 2 + x;
            for (long row = top; row <= bottom; row++) {
                unsigned short* pixel = to;
                unsigned short* sourcePixel = from;
                for (long column = left; column <= right; column++, pixel++, sourcePixel++)
                    *pixel = table[(*sourcePixel << 8) + *(unsigned char*)*pixel];
                from += source.pitch / 2;
                to += target.pitch / 2;
            }
        }
    }
    if (destination->Unlock(NULL))
        goto failed;
    if (systemSurface->Unlock(NULL))
        goto failed;
    return 1;
failed:
    return 0;
}

// Sets render state `state` to `value` in the texture's list, appending it
// when absent.
static inline void SetRenderStatePair(TextureMap* map, int state, int value)
{
    int i;
    for (i = 0; i < map->statePairCount; i++) {
        if (map->statePairs[i].state == state)
            break;
    }
    if (i < map->statePairCount) {
        map->statePairs[i].value = value;
    } else {
        map->statePairs[map->statePairCount].state = state;
        map->statePairs[map->statePairCount].value = value;
        map->statePairCount++;
    }
}

// Converts a 24-bit colour to the texture's format (555, 565 or
// a palette index) and stores it as the colour key.
void PCTextureMap::SetColorKey(unsigned int color)
{
    int key;
    if (mapFormat == 555)
        key = Pack555(color);
    else if (mapFormat == 565)
        key = Pack565(color);
    else if (mapFormat == 8)
        key = colorMapper->indexFrom555[Pack555(color)];
    else
        key = color;
    colorKeyValue = colorKeyHighValue = key;
}

// Replaces magenta in `surface` with `color` and makes `color`
// (converted to the texture's format) the colour key. Magenta itself only
// sets the key, except in format 8888, where the key pixels also lose
// their alpha.
int PCTextureMap::ColorKeyLevel(IDirectDrawSurface7* surface, unsigned int color)
{
    if (color == 0xff00ff && mapFormat != 8888) {
        SetColorKey(color);
        return 1;
    }
    DDSurfaceDesc2 desc;
    memset(&desc, 0, sizeof(desc));
    desc.size = sizeof(desc);
    if (surface->Lock(NULL, &desc, DDLOCK_WAIT | DDLOCK_NOSYSLOCK, NULL))
        goto failed;
    if (mapFormat == 8888) {
        RgbaPixel from;
        RgbaPixel to;
        colorKeyValue = colorKeyHighValue = color;
        from.red = 0xff;
        from.green = 0;
        from.blue = 0xff;
        from.alpha = 0xff;
        to.red = (unsigned char)(color >> 16);
        to.green = (unsigned char)(color >> 8);
        to.blue = (unsigned char)color;
        to.alpha = 0;
        ReplaceColor32(desc.surface, from, to, desc.width, desc.height,
                              desc.pitch / PixelFormatBytesPerPixel(8888));
    }
    if (mapFormat == 888) {
        RgbPixel from;
        RgbPixel to;
        colorKeyValue = colorKeyHighValue = color;
        from.red = 0xff;
        from.green = 0;
        from.blue = 0xff;
        to.red = (unsigned char)(color >> 16);
        to.green = (unsigned char)(color >> 8);
        to.blue = (unsigned char)color;
        ReplaceColor24(desc.surface, from, to, desc.width, desc.height,
                              desc.pitch / PixelFormatBytesPerPixel(888));
    }
    if (mapFormat == 555 || mapFormat == 1555) {
        colorKeyValue = colorKeyHighValue = Pack555(color);
        ReplaceColor16(desc.surface, 0x7c1f, Pack555(color), desc.width, desc.height,
                              desc.pitch / PixelFormatBytesPerPixel(mapFormat));
    } else if (mapFormat == 565) {
        colorKeyValue = colorKeyHighValue = Pack565(color);
        ReplaceColor16(desc.surface, 0xf81f, Pack565(color), desc.width, desc.height,
                              desc.pitch / PixelFormatBytesPerPixel(565));
    } else if (mapFormat == 8) {
        colorKeyValue = colorKeyHighValue = colorMapper->indexFrom555[Pack555(color)];
        ReplaceColor8(desc.surface, colorMapper->indexFrom555[0x7c1f],
                              colorMapper->indexFrom555[Pack555(color)], desc.width, desc.height, desc.pitch);
    }
    if (surface->Unlock(NULL))
        goto failed;
    return 1;
failed:
    return 0;
}

// For 555, 565, 24-bit and 1555 formats, applies colour `color` as the
// key on every level with ColorKeyLevel, re-uploads, sets the surfaces'
// colour key and records render states 0x29 = 1 and 0x1b = 0.
int PCTextureMap::ApplyColorKey(unsigned int color)
{
    if (mapFormat != 555 && mapFormat != 565 && mapFormat != 888 && mapFormat != 1555)
        return 0;
    if (systemSurface) {
        ColorKeyLevel(systemSurface, color);
        if (mipCount > 1) {
            IDirectDrawSurface7* surface;
            DDSCaps2 caps;
            IDirectDrawSurface7* top = systemSurface;
            memset(&caps, 0, sizeof(caps));
            caps.caps = DDSCAPS_TEXTURE | DDSCAPS_MIPMAP;
            long result = top->GetAttachedSurface(&caps, &surface);
            while (!result) {
                ColorKeyLevel(surface, color);
                result = surface->GetAttachedSurface(&caps, &surface);
            }
            if (result != (long)DDERR_NOTFOUND) {
                ReportDirectDrawError(result, __FILE__, 1811);
                return 0;
            }
        }
    }
    if ((color != 0xff00ff || mapFormat == 8888) && textureSurface)
        Upload(NULL, -1);
    if (mapFormat == 1555)
        return 1;
    if (systemSurface && systemSurface->SetColorKey(DDCKEY_SRCBLT, &colorKeyValue) ||
        textureSurface && textureSurface->SetColorKey(DDCKEY_SRCBLT, &colorKeyValue))
        return 0;
    usesColorKey = 1;
    SetRenderStatePair(this, 0x29, 1);
    SetRenderStatePair(this, 0x1b, 0);
    return 1;
}

// Follows the attached mip surfaces, halving the width, until it
// reaches `width`.
//! codegen: a separate `next` local, which shares the dead parameter's stack slot -> PCTEXTUREMAP.md#findmiplevel
IDirectDrawSurface7* PCTextureMap::FindMipLevel(int width)
{
    DDSCaps2 caps;
    memset(&caps, 0, sizeof(caps));
    int size = textureWidth;
    IDirectDrawSurface7* surface = systemSurface;
    caps.caps = DDSCAPS_TEXTURE | DDSCAPS_MIPMAP;
    long result = 0;
    while (size != width) {
        IDirectDrawSurface7* next;
        result = surface->GetAttachedSurface(&caps, &next);
        if (result)
            break;
        surface = next;
        size /= 2;
    }
    if (result && result != (long)DDERR_NOTFOUND)
        ReportDirectDrawError(result, __FILE__, 2034);
    else if (size == width)
        return surface;
    return NULL;
}

// Dumps every mip level with DumpLevel.
int PCTextureMap::DumpAllLevels()
{
    if (systemSurface) {
        DumpLevel(systemSurface, NULL);
        if (mipCount > 1) {
            IDirectDrawSurface7* surface;
            DDSCaps2 caps;
            IDirectDrawSurface7* top = systemSurface;
            memset(&caps, 0, sizeof(caps));
            caps.caps = DDSCAPS_TEXTURE | DDSCAPS_MIPMAP;
            long result = top->GetAttachedSurface(&caps, &surface);
            while (!result) {
                DumpLevel(surface, NULL);
                result = surface->GetAttachedSurface(&caps, &surface);
            }
            if (result != (long)DDERR_NOTFOUND) {
                ReportDirectDrawError(result, __FILE__, 2084);
                return 0;
            }
        }
    }
    return 1;
}

// Locks a level and writes it to a file with WriteLevel.
int PCTextureMap::DumpLevel(IDirectDrawSurface7* surface, const char* name)
{
    DDSurfaceDesc2 desc;
    memset(&desc, 0, sizeof(desc));
    desc.size = sizeof(desc);
    surface->Lock(NULL, &desc, DDLOCK_WAIT | DDLOCK_READONLY | DDLOCK_NOSYSLOCK, NULL);
    WriteLevel(&desc, name);
    surface->Unlock(NULL);
    return 1;
}

// Writes a locked level to C:\temp\<name><nnn>.bmp (8-bit) or
// .tga (anything else, converted to 32-bit first), taking the first number
// with no existing file. `name` defaults to "tex".
//! codegen: the 8-bit branch reads the description through a const reference -> PCTEXTUREMAP.md#writelevel
void PCTextureMap::WriteLevel(DDSurfaceDesc2* desc, const char* name)
{
    char path[260];
    BitmapFile bitmap;
    const char* extension = desc->pixelFormat.bitCount == 8 ? ".bmp" : ".tga";
    int number = 0;
    if (!name)
        name = "tex";
    FILE* file = NULL;
    do {
        if (file)
            fclose(file);
        sprintf(path, "C:\\temp\\%s%03d%s", name, number, extension);
        file = fopen(path, "r");
        number++;
    } while (file);
    if (desc->pixelFormat.bitCount == 8) {
        const DDSurfaceDesc2& level = *desc;
        DescribeBitmap8(&bitmap, level.surface, colorMapper->entries, level.width, level.height);
        int length = strlen(path);
        int count = length > 0x7f ? 0x7f : length;
        strncpy(bitmap.name, path, count);
        bitmap.name[count] = 0;
        WriteBitmap(&bitmap);
    } else {
        void* pixels = DebugMalloc(desc->width * desc->height * sizeof(unsigned int), __FILE__, 2149);
        ConvertPixels(pixels, desc->surface, desc->width, desc->height, desc->width,
                              desc->pitch / PixelFormatBytesPerPixel(mapFormat), 8888, mapFormat, 0, NULL, 0x80,
                              0xff00ff);
        WriteTga32(pixels, desc->width, desc->height, 0, path, 32);
        DebugFree(pixels, __FILE__, 2154);
    }
}

// Formats the name of a DirectDraw result into a local buffer.
//! retail-quirk: nothing reads the text, `file` or `line` -> PCTEXTUREMAP.md#reportdirectdrawerror
void ReportDirectDrawError(long result, const char* file, int line)
{
    char text[256];
    switch (result) {
    case DDERR_NOTINITIALIZED:
        sprintf(text, "DDERR_NOTINITIALIZED");
        break;
    case DDERR_GENERIC:
        sprintf(text, "DDERR_GENERIC");
        break;
    case DDERR_UNSUPPORTED:
        sprintf(text, "DDERR_UNSUPPORTED");
        break;
    case DDERR_OUTOFMEMORY:
        sprintf(text, "DDERR_OUTOFMEMORY");
        break;
    case DDERR_ALREADYINITIALIZED:
        sprintf(text, "DDERR_ALREADYINITIALIZED");
        break;
    case DDERR_INVALIDPARAMS:
        sprintf(text, "DDERR_INVALIDPARAMS");
        break;
    case DDERR_CANNOTATTACHSURFACE:
        sprintf(text, "DDERR_CANNOTATTACHSURFACE");
        break;
    case DDERR_CANNOTDETACHSURFACE:
        sprintf(text, "DDERR_CANNOTDETACHSURFACE");
        break;
    case DDERR_CURRENTLYNOTAVAIL:
        sprintf(text, "DDERR_CURRENTLYNOTAVAIL");
        break;
    case DDERR_EXCEPTION:
        sprintf(text, "DDERR_EXCEPTION");
        break;
    case DDERR_HEIGHTALIGN:
        sprintf(text, "DDERR_HEIGHTALIGN");
        break;
    case DDERR_INCOMPATIBLEPRIMARY:
        sprintf(text, "DDERR_INCOMPATIBLEPRIMARY");
        break;
    case DDERR_INVALIDCAPS:
        sprintf(text, "DDERR_INVALIDCAPS");
        break;
    case DDERR_INVALIDCLIPLIST:
        sprintf(text, "DDERR_INVALIDCLIPLIST");
        break;
    case DDERR_INVALIDMODE:
        sprintf(text, "DDERR_INVALIDMODE");
        break;
    case DDERR_INVALIDOBJECT:
        sprintf(text, "DDERR_INVALIDOBJECT");
        break;
    case DDERR_INVALIDPIXELFORMAT:
        sprintf(text, "DDERR_INVALIDPIXELFORMAT");
        break;
    case DDERR_INVALIDRECT:
        sprintf(text, "DDERR_INVALIDRECT");
        break;
    case DDERR_LOCKEDSURFACES:
        sprintf(text, "DDERR_LOCKEDSURFACES");
        break;
    case DDERR_NO3D:
        sprintf(text, "DDERR_NO3D");
        break;
    case DDERR_NOALPHAHW:
        sprintf(text, "DDERR_NOALPHAHW");
        break;
    case DDERR_NOCLIPLIST:
        sprintf(text, "DDERR_NOCLIPLIST");
        break;
    case DDERR_NOCOLORCONVHW:
        sprintf(text, "DDERR_NOCOLORCONVHW");
        break;
    case DDERR_NOCOOPERATIVELEVELSET:
        sprintf(text, "DDERR_NOCOOPERATIVELEVELSET");
        break;
    case DDERR_NOCOLORKEY:
        sprintf(text, "DDERR_NOCOLORKEY");
        break;
    case DDERR_NOCOLORKEYHW:
        sprintf(text, "DDERR_NOCOLORKEYHW");
        break;
    case DDERR_NODIRECTDRAWSUPPORT:
        sprintf(text, "DDERR_NODIRECTDRAWSUPPORT");
        break;
    case DDERR_NOEXCLUSIVEMODE:
        sprintf(text, "DDERR_NOEXCLUSIVEMODE");
        break;
    case DDERR_NOFLIPHW:
        sprintf(text, "DDERR_NOFLIPHW");
        break;
    case DDERR_NOGDI:
        sprintf(text, "DDERR_NOGDI");
        break;
    case DDERR_NOMIRRORHW:
        sprintf(text, "DDERR_NOMIRRORHW");
        break;
    case DDERR_NOTFOUND:
        sprintf(text, "DDERR_NOTFOUND");
        break;
    case DDERR_NOOVERLAYHW:
        sprintf(text, "DDERR_NOOVERLAYHW");
        break;
    case DDERR_OVERLAPPINGRECTS:
        sprintf(text, "DDERR_OVERLAPPINGRECTS");
        break;
    case DDERR_NORASTEROPHW:
        sprintf(text, "DDERR_NORASTEROPHW");
        break;
    case DDERR_NOROTATIONHW:
        sprintf(text, "DDERR_NOROTATIONHW");
        break;
    case DDERR_NOSTRETCHHW:
        sprintf(text, "DDERR_NOSTRETCHHW");
        break;
    case DDERR_NOT4BITCOLOR:
        sprintf(text, "DDERR_NOT4BITCOLOR");
        break;
    case DDERR_NOT4BITCOLORINDEX:
        sprintf(text, "DDERR_NOT4BITCOLORINDEX");
        break;
    case DDERR_NOT8BITCOLOR:
        sprintf(text, "DDERR_NOT8BITCOLOR");
        break;
    case DDERR_NOTEXTUREHW:
        sprintf(text, "DDERR_NOTEXTUREHW");
        break;
    case DDERR_NOVSYNCHW:
        sprintf(text, "DDERR_NOVSYNCHW");
        break;
    case DDERR_NOZBUFFERHW:
        sprintf(text, "DDERR_NOZBUFFERHW");
        break;
    case DDERR_NOZOVERLAYHW:
        sprintf(text, "DDERR_NOZOVERLAYHW");
        break;
    case DDERR_OUTOFCAPS:
        sprintf(text, "DDERR_OUTOFCAPS");
        break;
    case DDERR_OUTOFVIDEOMEMORY:
        sprintf(text, "DDERR_OUTOFVIDEOMEMORY");
        break;
    case DDERR_OVERLAYCANTCLIP:
        sprintf(text, "DDERR_OVERLAYCANTCLIP");
        break;
    case DDERR_OVERLAYCOLORKEYONLYONEACTIVE:
        sprintf(text, "DDERR_OVERLAYCOLORKEYONLYONEACTIVE");
        break;
    case DDERR_PALETTEBUSY:
        sprintf(text, "DDERR_PALETTEBUSY");
        break;
    case DDERR_COLORKEYNOTSET:
        sprintf(text, "DDERR_COLORKEYNOTSET");
        break;
    case DDERR_SURFACEALREADYATTACHED:
        sprintf(text, "DDERR_SURFACEALREADYATTACHED");
        break;
    case DDERR_SURFACEALREADYDEPENDENT:
        sprintf(text, "DDERR_SURFACEALREADYDEPENDENT");
        break;
    case DDERR_SURFACEBUSY:
        sprintf(text, "DDERR_SURFACEBUSY");
        break;
    case DDERR_CANTLOCKSURFACE:
        sprintf(text, "DDERR_CANTLOCKSURFACE");
        break;
    case DDERR_SURFACEISOBSCURED:
        sprintf(text, "DDERR_SURFACEISOBSCURED");
        break;
    case DDERR_SURFACELOST:
        sprintf(text, "DDERR_SURFACELOST");
        break;
    case DDERR_SURFACENOTATTACHED:
        sprintf(text, "DDERR_SURFACENOTATTACHED");
        break;
    case DDERR_TOOBIGHEIGHT:
        sprintf(text, "DDERR_TOOBIGHEIGHT");
        break;
    case DDERR_TOOBIGSIZE:
        sprintf(text, "DDERR_TOOBIGSIZE");
        break;
    case DDERR_TOOBIGWIDTH:
        sprintf(text, "DDERR_TOOBIGWIDTH");
        break;
    case DDERR_UNSUPPORTEDFORMAT:
        sprintf(text, "DDERR_UNSUPPORTEDFORMAT");
        break;
    case DDERR_UNSUPPORTEDMASK:
        sprintf(text, "DDERR_UNSUPPORTEDMASK");
        break;
    case DDERR_INVALIDSTREAM:
        sprintf(text, "DDERR_INVALIDSTREAM");
        break;
    case DDERR_VERTICALBLANKINPROGRESS:
        sprintf(text, "DDERR_VERTICALBLANKINPROGRESS");
        break;
    case DDERR_WASSTILLDRAWING:
        sprintf(text, "DDERR_WASSTILLDRAWING");
        break;
    case DDERR_XALIGN:
        sprintf(text, "DDERR_XALIGN");
        break;
    case DDERR_INVALIDDIRECTDRAWGUID:
        sprintf(text, "DDERR_INVALIDDIRECTDRAWGUID");
        break;
    case DDERR_DIRECTDRAWALREADYCREATED:
        sprintf(text, "DDERR_DIRECTDRAWALREADYCREATED");
        break;
    case DDERR_NODIRECTDRAWHW:
        sprintf(text, "DDERR_NODIRECTDRAWHW");
        break;
    case DDERR_PRIMARYSURFACEALREADYEXISTS:
        sprintf(text, "DDERR_PRIMARYSURFACEALREADYEXISTS");
        break;
    case DDERR_NOEMULATION:
        sprintf(text, "DDERR_NOEMULATION");
        break;
    case DDERR_REGIONTOOSMALL:
        sprintf(text, "DDERR_REGIONTOOSMALL");
        break;
    case DDERR_CLIPPERISUSINGHWND:
        sprintf(text, "DDERR_CLIPPERISUSINGHWND");
        break;
    case DDERR_NOCLIPPERATTACHED:
        sprintf(text, "DDERR_NOCLIPPERATTACHED");
        break;
    case DDERR_NOHWND:
        sprintf(text, "DDERR_NOHWND");
        break;
    case DDERR_HWNDSUBCLASSED:
        sprintf(text, "DDERR_HWNDSUBCLASSED");
        break;
    case DDERR_HWNDALREADYSET:
        sprintf(text, "DDERR_HWNDALREADYSET");
        break;
    case DDERR_NOPALETTEATTACHED:
        sprintf(text, "DDERR_NOPALETTEATTACHED");
        break;
    case DDERR_NOPALETTEHW:
        sprintf(text, "DDERR_NOPALETTEHW");
        break;
    case DDERR_BLTFASTCANTCLIP:
        sprintf(text, "DDERR_BLTFASTCANTCLIP");
        break;
    case DDERR_NOBLTHW:
        sprintf(text, "DDERR_NOBLTHW");
        break;
    case DDERR_NODDROPSHW:
        sprintf(text, "DDERR_NODDROPSHW");
        break;
    case DDERR_OVERLAYNOTVISIBLE:
        sprintf(text, "DDERR_OVERLAYNOTVISIBLE");
        break;
    case DDERR_NOOVERLAYDEST:
        sprintf(text, "DDERR_NOOVERLAYDEST");
        break;
    case DDERR_INVALIDPOSITION:
        sprintf(text, "DDERR_INVALIDPOSITION");
        break;
    case DDERR_NOTAOVERLAYSURFACE:
        sprintf(text, "DDERR_NOTAOVERLAYSURFACE");
        break;
    case DDERR_EXCLUSIVEMODEALREADYSET:
        sprintf(text, "DDERR_EXCLUSIVEMODEALREADYSET");
        break;
    case DDERR_NOTFLIPPABLE:
        sprintf(text, "DDERR_NOTFLIPPABLE");
        break;
    case DDERR_CANTDUPLICATE:
        sprintf(text, "DDERR_CANTDUPLICATE");
        break;
    case DDERR_NOTLOCKED:
        sprintf(text, "DDERR_NOTLOCKED");
        break;
    case DDERR_CANTCREATEDC:
        sprintf(text, "DDERR_CANTCREATEDC");
        break;
    case DDERR_NODC:
        sprintf(text, "DDERR_NODC");
        break;
    case DDERR_WRONGMODE:
        sprintf(text, "DDERR_WRONGMODE");
        break;
    case DDERR_IMPLICITLYCREATED:
        sprintf(text, "DDERR_IMPLICITLYCREATED");
        break;
    case DDERR_NOTPALETTIZED:
        sprintf(text, "DDERR_NOTPALETTIZED");
        break;
    case DDERR_UNSUPPORTEDMODE:
        sprintf(text, "DDERR_UNSUPPORTEDMODE");
        break;
    case DDERR_NOMIPMAPHW:
        sprintf(text, "DDERR_NOMIPMAPHW");
        break;
    case DDERR_INVALIDSURFACETYPE:
        sprintf(text, "DDERR_INVALIDSURFACETYPE");
        break;
    case DDERR_NOOPTIMIZEHW:
        sprintf(text, "DDERR_NOOPTIMIZEHW");
        break;
    case DDERR_NOTLOADED:
        sprintf(text, "DDERR_NOTLOADED");
        break;
    case DDERR_NOFOCUSWINDOW:
        sprintf(text, "DDERR_NOFOCUSWINDOW");
        break;
    case DDERR_DCALREADYCREATED:
        sprintf(text, "DDERR_DCALREADYCREATED");
        break;
    case DDERR_NONONLOCALVIDMEM:
        sprintf(text, "DDERR_NONONLOCALVIDMEM");
        break;
    case DDERR_CANTPAGELOCK:
        sprintf(text, "DDERR_CANTPAGELOCK");
        break;
    case DDERR_CANTPAGEUNLOCK:
        sprintf(text, "DDERR_CANTPAGEUNLOCK");
        break;
    case DDERR_NOTPAGELOCKED:
        sprintf(text, "DDERR_NOTPAGELOCKED");
        break;
    case DDERR_MOREDATA:
        sprintf(text, "DDERR_MOREDATA");
        break;
    case DDERR_EXPIRED:
        sprintf(text, "DDERR_EXPIRED");
        break;
    case DDERR_VIDEONOTACTIVE:
        sprintf(text, "DDERR_VIDEONOTACTIVE");
        break;
    case DDERR_DEVICEDOESNTOWNSURFACE:
        sprintf(text, "DDERR_DEVICEDOESNTOWNSURFACE");
        break;
    default:
        sprintf(text, "Unknown Error");
        break;
    }
}
