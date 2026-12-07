// SoultreeMaterial.h
//
// A scene material: it loads its texture and sets the render target's blend
// and texture-stage states for the surfaces that use it.
#ifndef SOULTREE_MATERIAL_H
#define SOULTREE_MATERIAL_H

#include "GameObject.h"
#include "ManagedTexture.h"
#include "Parameterblocks.h"
#include "PCRenderTarget.h"
#include "TextureMapManager.h"

#include "SurfaceMap.h"

// The material's texture options go to the texture loader, whose texture
// groups take the procedural textures by whether their format has alpha.
#include "TextureLoader.h"

class SoultreeMaterial : public GameObject {
public:
    explicit SoultreeMaterial(int flags);
    virtual ~SoultreeMaterial();

    // Attaches the render target and the texture options.
    SoultreeMaterial* Attach(RenderTarget* target, const TextureContext* options,
                               TextureMapManager* manager, int format);
    void ApplyRenderStates();                 // sets the render states
    void RestoreRenderStates();               // restores them
    void ReadSaved(FileStream* stream);             // reads a saved material
    void LoadTexture();                       // (re)loads the texture
    // Reads the material keys; loads the texture when `load`.
    void ReadKeys(ParameterBlock* block, int load);
    void MakeUntextured();                    // an untextured "NONE" material
    void CopyFrom(const SoultreeMaterial* other);              // copies `other`

    char textureName[0x40];                   // texture name ("TextureMap")
    TextureMapManager* textureManager;        // loads named textures
    SurfaceMap* surfaceMap;                   // holds the loaded texture (LoadTexture)
    TextureContext textureOptions;            // copied by Attach; passed to the texture loader
    int textureFormat;                        // "TextureFormat"
    unsigned int colorKey;                    // colour key, 0x00rrggbb ("ColorKey")
    int sourceBlend;                          // "SourceBlend" (1 ZERO .. 13 BOTHINVSRCALPHA)
    int destBlend;                            // "DestBlend"
    int hasTextureName;                       // has a texture name
    int useVertexColor;                       // "UseVertexColor"
    int mipMapped;                            // "MipMapped" (default 1)
    int hasColorKey;                          // colour key given
    int hasSourceBlend;                       // source blend given
    int hasDestBlend;                         // dest blend given
    int clampTexture;                         // "ClampTexture"
    int field_0xb8;                           // 1 after construction
    int hasAlpha;                             // alpha given
    float materialAlpha;                      // "Alpha" (default 1.0)
    float textureSpeed;                       // "TextureSpeed"
    unsigned short mappingType;                      // "MappingType" (0 STANDARD .. 9 NONE)
    int texelRatio;                           // float bits: the largest edge/UV ratio over the texture height
                                              // (UpdateMaterialTexelRatios); SelectLod scales the texture size by it
};

#endif
