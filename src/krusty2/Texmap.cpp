// Texmap.cpp
//
// The texture base class, and the texture loader, which shares textures
// through the resource manager.
#include "TextureMap.h"

#include "DebugAlloc.h"
#include "ManagedTexture.h"
#include "MatrixUtil.h"
#include "Palette8.h"
#include "D3DConstants.h"
#include "Pixtrans.h"
#include "Tgafile.h"
#include "ResourceEntry.h"

// The unit's vector constants, which nothing here reads.
static const Vector3 kVec3Zero = Vector3(0.0f, 0.0f, 0.0f);
static const Vector3 kVec3XAxis = Vector3(1.0f, 0.0f, 0.0f);
static const Vector3 kVec3YAxis = Vector3(0.0f, 1.0f, 0.0f);
static const Vector3 kVec3ZAxis = Vector3(0.0f, 0.0f, 1.0f);

TextureMap::TextureMap(TextureMapManager* manager, int registered)
{
    nextTexture = NULL;
    previousTexture = NULL;
    ownerManager = manager;
    mipCount = 0;
    textureWidth = 0;
    textureHeight = 0;
    mapFormat = 0;
    if (registered && manager)
        manager->RegisterTexture(this);
    statePairCount = 0;
    usesColorKey = 0;
    sourcePalette = NULL;
    field_0x40 = 0;
    mapFlags = 0;
    halvings = 0;
}

// The texture `name` in format `format`, shared through the resource
// manager (AddRef on reuse when `addRef`). With an archive entry and
// `fromArchive` it reads the file format, data size, width, height and a
// palette name from the entry's stream and loads it with LoadSurface;
// otherwise it loads the TGA file with LoadFile, halves it while wider
// than 32 up to the choice's `halvings` times and loads it with
// CreateSurface. A ManagedTexture when `choice` has a cache for the
// format, else a PCTextureMap; 0 on failure.
//! codegen: one `goto failed`, so the header reads share the name read's `return 0` -> TEXMAP.md#terrainloadtexture
TextureMap* TerrainLoadTexture(TextureMapManager* manager, const char* name, int format,
                                  Palette8* palette, int flags, int srcBlend, int destBlend,
                                  TextureContext* choice, int alphaThreshold,
                                  unsigned int key, int addRef, int fromArchive)
{
    char* paletteName = NULL;
    ColorMapper* texturePalette = NULL;
    int fromFile = 1;
    void* surfacePalette = NULL;
    TgaFile* file = NULL;
    int width;
    int height;
    int fileFormat;
    int dataSize;
    if (choice)
        manager = choice->manager;
    ResourceItem* entry = g_ResourceManager->FindItem(name, 0);
    if (entry) {
        if (entry->object) {
            if (addRef)
                ((TextureMap*)entry->object)->AddRef();
            return (TextureMap*)entry->object;
        }
        entry->archive->Seek(entry->offset, 0, 0);
    }
    if (entry && fromArchive) {
        fromFile = 0;
        int nameSize;
        if (entry->archive->Read(&fileFormat, 4, 1) != 1
            || entry->archive->Read(&dataSize, 4, 1) != 1
            || entry->archive->Read(&width, 4, 1) != 1
            || entry->archive->Read(&height, 4, 1) != 1
            || entry->archive->Read(&nameSize, 4, 1) != 1
            || (paletteName = (char*)DebugRealloc(NULL, nameSize, __FILE__, 123)) == NULL)
            goto failed;
        if (entry->archive->Read(paletteName, nameSize, 1) == 1) {
            if (format == 8 && !palette && *paletteName) {
                int position = entry->archive->Tell();
                char mode = entry->archive->GetTextMode();
                palette = Palette8::LoadShared(paletteName);
                if (!palette) {
                    texturePalette = NULL;
                    surfacePalette = NULL;
                } else {
                    texturePalette = palette->colorMapper;
                    surfacePalette = palette->ddPalette;
                }
                entry->archive->Seek(position, 0, 0);
                entry->archive->SetTextMode(mode);
            }
        } else {
            DebugFree(paletteName, __FILE__, 138);
failed:
            return NULL;
        }
    } else {
        file = LoadFile(name, NULL, (int)g_ResourceManager);
        if (!file)
            return NULL;
        width = file->width;
        height = file->height;
    }

    int alpha = IsFormat4444Or8888(format);
    TextureMap* map;
    if (choice && (alpha && choice->alphaGroup || !alpha && choice->opaqueGroup))
        map = new(__FILE__, 207) ManagedTexture(manager);
    else
        map = new(__FILE__, 213) PCTextureMap(manager, 1);
    int minimumSize = (flags & 2) ? 1 : width;
    if (choice) {
        if (alpha) {
            if (choice->alphaGroup)
                choice->alphaGroup->AddTexture((ManagedTexture*)map);
        } else if (choice->opaqueGroup) {
            choice->opaqueGroup->AddTexture((ManagedTexture*)map);
        }
    }
    if (palette) {
        texturePalette = palette->colorMapper;
        surfacePalette = palette->ddPalette;
        map->sourcePalette = palette;
        if (addRef)
            palette->AddRef();
    }
    if (file && choice) {
        int halvings = choice->halvings;
        while (width > 32 && halvings--) {
            int sourceFormat = file->bitsPerPixel == 16 ? 0x22b : (file->bitsPerPixel == 24 ? 0x378 : 0x22b8);
            if (Downsample(file->bits, file->bits, width / 2, height / 2, width / 2, width, 1,
                                      sourceFormat, texturePalette, 2)) {
                width /= 2;
                height /= 2;
            }
        }
    }
    if (fromFile) {
        int sourceFormat = file->bitsPerPixel == 16 ? 0x22b : (file->bitsPerPixel == 24 ? 0x378 : 0x22b8);
        map->CreateSurface(file->bits, width, height, width, minimumSize, sourceFormat, format,
                           texturePalette, flags, surfacePalette, 1, 0, srcBlend, destBlend, choice,
                           alphaThreshold, key);
        FreeFile(file);
        if (!entry)
            g_ResourceManager->AddObject(name, map);
    } else if (map->LoadSurface(entry->archive, width, height, minimumSize, fileFormat, dataSize,
                                format, texturePalette, flags, surfacePalette, srcBlend, destBlend,
                                choice, alphaThreshold, key)) {
        g_ResourceManager->SetItemObject(entry, map);
    }
    if (paletteName)
        DebugFree(paletteName, __FILE__, 320);
    return map;
}

// Releases the source palette, unregisters from the manager and drops the
// resource manager's entry for the texture.
TextureMap::~TextureMap()
{
    if (sourcePalette)
        sourcePalette->Release();
    if (ownerManager)
        ownerManager->UnregisterTexture(this);
    void* entry = g_ResourceManager->FindItemByObject(this);
    if (entry)
        g_ResourceManager->SetItemObject(entry, NULL);
}

int TextureMap::SetBlendModes(int srcBlend, int destBlend)
{
    if (IsFormat4444Or8888(mapFormat)) {
        for (int i = 0; i < statePairCount; i++) {
            if (statePairs[i].state == D3DRENDERSTATE_SRCBLEND)
                statePairs[i].value = srcBlend;
            else if (statePairs[i].state == D3DRENDERSTATE_DESTBLEND)
                statePairs[i].value = destBlend;
        }
        return 1;
    }
    return 0;
}
