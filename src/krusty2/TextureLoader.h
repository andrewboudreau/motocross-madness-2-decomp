// TextureLoader.h
//
// The texture loader of Texmap.cpp and the format choice it loads with.
#ifndef TEXTURE_LOADER_H
#define TEXTURE_LOADER_H

class TextureMap;
class TextureMapManager;
class Palette8;
class ManagedTextureGroup;

// The texture loader's format choice: the manager to load with, the texture
// caches for textures without and with alpha, the formats CreateSurface
// and LoadSurface pick between, and how many times LoadSurface halves
// textures wider than 32.
struct TextureContext {
    TextureMapManager* manager;               // the manager the loader loads with
    ManagedTextureGroup* opaqueGroup;         // the cache for textures without alpha
    ManagedTextureGroup* alphaGroup;          // the cache for 4444 and 8888 textures
    int opaqueFormat;                         // the format picked for a request without alpha
    int alphaFormat;                          // the format picked for a 4444 or 8888 request
    int halvings;                             // times a texture wider than 32 is halved; the loader sets 0..2 from memory
};

// Loads the texture `name` in format `format`, shared through the resource
// manager: a ManagedTexture or a PCTextureMap, 0 on failure.
TextureMap* TerrainLoadTexture(TextureMapManager* manager, const char* name, int format,
                              Palette8* palette, int flags, int srcBlend, int destBlend,
                              TextureContext* choice, int alphaThreshold,
                              unsigned int key, int addRef, int fromArchive);

#endif
