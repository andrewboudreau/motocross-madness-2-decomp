// SurfaceMap.h
//
// A surface: a texture and the material it is drawn with.
#ifndef SURFACE_MAP_H
#define SURFACE_MAP_H

#include "BaseObject.h"

class TextureMap;

// The material, in D3DMATERIAL7's layout: diffuse, ambient, specular, emissive
// and power.
struct SurfaceMaterial {
    float diffuse[4];
    float ambient[4];
    float specular[4];
    float emissive[4];
    float power;
};

class SurfaceMap : public BaseObject {
public:
    SurfaceMap(TextureMap* texture, const SurfaceMaterial* material);
    virtual ~SurfaceMap();
    void SetTexture(TextureMap* texture);
    int Apply();
    void Select();

    TextureMap* texture;                  // reference-counted
    SurfaceMaterial material;
    // SoultreeMaterial allocates its surfaces with this tail, which these
    // methods leave alone.
    unsigned char field_0x50[0x70 - 0x50];
};

#endif
