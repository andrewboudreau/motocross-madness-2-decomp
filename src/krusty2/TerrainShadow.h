// TerrainShadow.h
//
// The receiver that puts a projected shadow on the terrain: it finds the
// terrain cells under the shadow and draws their triangles with the shadow
// texture. D3DIMSoultreeShadow does the same on a model.
#ifndef TERRAIN_SHADOW_H
#define TERRAIN_SHADOW_H

#include "ProjectedShadow.h"
#include "Terrain.h"

// A lit vertex, in D3DLVERTEX's layout, as Render3D draws them.
struct TerrainShadowVertex {
    float x, y, z;
    int reserved;
    unsigned int diffuse;
    unsigned int specular;
    float tu, tv;
};

class TerrainShadow : public ShadowReceiver {
public:
    explicit TerrainShadow(int flags);
    virtual ~TerrainShadow();
    TerrainShadow* Attach(RenderTarget* host, Terrain* terrain, ProjectedShadow* shadow);  // like D3DIMSoultreeShadow's
    virtual int Render3D();
    virtual int IsShadowVisible();
    virtual int UpdateTexelSize();
    virtual int NeedsShadowRender();
    virtual void BuildShadowVertices();

    Terrain* caster;               // the terrain, from Attach; NeedsShadowRender finds the cells in its height field
    ProjectedShadow* shadow;       // Attach stores it and registers this receiver with it
    TerrainShadowVertex vertices[0x300];  // Render3D draws vertexCount of them with indexTable
    char pad_0x6034[0x6054 - 0x6034];
    unsigned short indexTable[0x300];       // the constructor fills it with 0, 1, 2, ...
    int vertexCount;               // NeedsShadowRender clears it when its cell list fills; Render3D draws that many
    int minX;                      // the grid rectangle the light's rays hit, from IsShadowVisible
    int maxX;
    int minZ;
    int maxZ;
    float screenMinX;              // the screen rectangle of the hits: IsShadowVisible keeps the smallest x
    float screenMaxX;              // largest projected x (compared with the viewer width)
    float screenMinY;              // smallest projected y
    float screenMaxY;              // largest projected y (compared with the viewer height)
    int cellCount;                 // the keys in cellKeys
    void* cellKeys[0x40];          // NeedsShadowRender's cells, each once, at most 64
    float texelSize;               // 1/128 to begin with; UpdateTexelSize sets texelScale / texture size (as D3DIMSoultreeShadow's g_d3dimShadowTexel), BuildShadowVertices scales tu/tv by it
};

#endif
