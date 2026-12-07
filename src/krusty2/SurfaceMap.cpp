// SurfaceMap.cpp
//
// The surface maps: a material and an optional texture, which Select sets on
// the device, turning texturing off when there is no texture.
#include "SurfaceMap.h"
#include "TextureMap.h"
#include "Game.h"
#include "PCRenderTarget.h"
#include "TrackGameGlobal.h"
#include "D3DConstants.h"

SurfaceMap::SurfaceMap(TextureMap* tex, const SurfaceMaterial* mat)
{
    texture = tex;
    if (tex)
        tex->AddRef();
    if (mat) {
        material = *mat;
    } else {
        material.specular[0] = 0.0f;
        material.diffuse[0] = 1.0f;
        material.diffuse[1] = 1.0f;
        material.diffuse[2] = 1.0f;
        material.diffuse[3] = 1.0f;
        material.ambient[0] = 1.0f;
        material.ambient[1] = 1.0f;
        material.ambient[2] = 1.0f;
        material.ambient[3] = 1.0f;
        material.specular[1] = 0.0f;
        material.specular[2] = 0.0f;
        material.specular[3] = 0.0f;
        material.emissive[0] = 0.0f;
        material.emissive[1] = 0.0f;
        material.emissive[2] = 0.0f;
        material.emissive[3] = 0.0f;
        material.power = 0.0f;
    }
    Apply();
}

void SurfaceMap::SetTexture(TextureMap* tex)
{
    if (texture)
        texture->Release();
    texture = tex;
    if (tex)
        tex->AddRef();
    Apply();
}

int SurfaceMap::Apply()
{
    return static_cast<PCRenderTarget*>(reinterpret_cast<Game*>(g_TrackGame)->renderTarget)->device->SetMaterial(&material) == 0;
}

void SurfaceMap::Select()
{
    Apply();
    if (texture) {
        texture->Bind();
        return;
    }
    reinterpret_cast<Game*>(g_TrackGame)->renderTarget->SetTextureStageState(0, D3DTSS_COLOROP, D3DTOP_DISABLE);
    reinterpret_cast<Game*>(g_TrackGame)->renderTarget->SetTextureStageState(0, D3DTSS_ALPHAOP, D3DTOP_DISABLE);
}

SurfaceMap::~SurfaceMap()
{
    if (texture)
        texture->Release();
}
