// SoultreeMaterial.cpp (literal __FILE__ "D:\aardvark\VC\krusty2\SoultreeMaterial.cpp",
// 0x005740d8): a scene material that loads its texture and sets the render
// target's blend and texture-stage states.
//
// RTTI: SoultreeMaterial : GameObject (single base, mdisp 0), vtable 0x00557cb0
// with GameObject's 27 slots; only slot 0 (scalar deleting destructor
// 0x004ff090) is its own. TU code 0x004fefe0..0x00500214: after soultree.cpp's
// $E initializers and its out-of-line 3x3 transpose (0x004fefb0), and before
// SoulTreePhysics.cpp's first function (0x00500220). The material keys come
// from the parser's literals ("TextureMap", "MappingType", "SourceBlend", ...).
// Field and member names are provisional; offsets are decoded.
#ifndef SOULTREE_MATERIAL_H
#define SOULTREE_MATERIAL_H

#include "GameObject.h"
#include "ManagedTexture.h"
#include "Parameterblocks.h"
#include "PCRenderTarget.h"
#include "TextureMapManager.h"

#include "SurfaceMap.h"

// The material's texture context (+0x74) goes to the texture loader; its
// ManagedTextureGroups receive the procedural managed textures (0x0050c6c0)
// by whether the format has alpha (0x00511ad0).
#include "TextureLoader.h"

class SoultreeMaterial : public GameObject {
public:
    explicit SoultreeMaterial(int flags);
    virtual ~SoultreeMaterial();               // 0x004ff120 (deleting wrapper 0x004ff090)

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
                                              // (D3DIMSoulTree 0x00440810); SelectLod scales the texture size by it
};

#endif
