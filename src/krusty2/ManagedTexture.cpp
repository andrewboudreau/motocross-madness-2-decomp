// ManagedTexture.cpp
//
// The textures a texture cache manages: their place on the cache's pages, the
// texture coordinates remapped to it, their residency and their use.
#include "ManagedTexture.h"

#include "D3DConstants.h"
#include "PCRenderTarget.h"
#include "TrackGame.h"

ManagedTexture::ManagedTexture(TextureMapManager* manager) : PCTextureMap(manager, 0)
{
    page = NULL;
    plannedLevel = -1;
    allocatedLevel = -1;
    region = NULL;
    pageOffsetV = 0;
    pageOffsetU = 0;
    useCount = 0;
    largestUse = 0;
    lastUseFrame = 0;
    group = NULL;
    copiedSkipLevels = 0;
    blitSkipLevels = 0;
    mapFlags |= 1;
    pageScale = 1.0f;
}

ManagedTexture::~ManagedTexture()
{
    if (group)
        group->managedTextures.Remove(this);
    if (page)
        ReleasePage();
}

void ManagedTexture::UpdatePageCoords(int level)
{
    CacheTextureRegion* placed = region;
    if (placed && page) {
        pageScale = (placed->right - placed->left) / (1 << level);
        pageOffsetU = placed->left;
        pageOffsetV = placed->top;
        allocatedLevel = placed->sizeLevel;
    }
}

void ManagedTexture::Reregister()
{
    if (group)
        group->managedTextures.Remove(this);
    if (page)
        ReleasePage();
    page = NULL;
    region = NULL;
    pageOffsetV = 0;
    pageOffsetU = 0;
    pageScale = 1.0f;
    useCount = 0;
    largestUse = 0;
    lastUseFrame = 0;
    plannedLevel = -1;
    allocatedLevel = -1;
    copiedSkipLevels = 0;
    blitSkipLevels = 0;
    group->AddTexture(this);
}

void ManagedTexture::ReleasePage()
{
    if (page) {
        page->RemoveTexture(this);
        page = NULL;
        region = NULL;
        pageOffsetV = 0;
        pageOffsetU = 0;
        pageScale = 0;
        allocatedLevel = -1;
    }
}

int ManagedTexture::CreateTextureSurface(int upload, int asRenderTarget, int localVideo)
{
    return 0;
}

int ManagedTexture::CreateOwnSurface(int upload, int asRenderTarget, int localVideo)
{
    return PCTextureMap::CreateTextureSurface(upload, asRenderTarget, localVideo);
}

void ManagedTexture::RemapTexCoords(float* scale, float* offsetU, float* offsetV, float* u, float* v,
                                           int count, unsigned int stride)
{
    unsigned int step = stride / sizeof(float);
    float ratio = pageScale / *scale;
    float du = pageOffsetU - ratio * *offsetU;
    float dv = pageOffsetV - ratio * *offsetV;
    while (count--) {
        *u = ratio * *u + du;
        *v = ratio * *v + dv;
        u += step;
        v += step;
    }
    *scale = pageScale;
    *offsetU = pageOffsetU;
    *offsetV = pageOffsetV;
}

void ManagedTexture::RecordUse(float value)
{
    if (value > 9.0f)
        value = 9.0f;
    if (value > largestUse)
        largestUse = value;
    useCount++;
    lastUseFrame = ownerManager->frameCount;
}

// With a page, applies the render states, the colour key and
// the page; otherwise the PCTextureMap behaviour.
void ManagedTexture::Bind()
{
    if (page) {
        for (int i = 0; i < statePairCount; i++)
            g_TrackGame->renderTarget->SetRenderState(statePairs[i].state, statePairs[i].value, 0);
        if (usesColorKey && page->textureSurface && page->textureSurface->SetColorKey(DDCKEY_SRCBLT, &colorKeyValue))
            return;
        page->SetAsTexture();
    } else if (textureSurface) {
        PCTextureMap::Bind();
    }
}

int ManagedTexture::SetAsTexture()
{
    if (page)
        return page->SetAsTexture();
    if (textureSurface)
        return PCTextureMap::SetAsTexture();
    return 0;
}

int ManagedTexture::RemapTexCoordsIfMoved(float* scale, float* offsetU, float* offsetV, float* u, float* v,
                                          int count, unsigned int stride)
{
    if (*scale == pageScale && *offsetU == pageOffsetU && *offsetV == pageOffsetV)
        return 0;
    RemapTexCoords(scale, offsetU, offsetV, u, v, count, stride);
    return 1;
}

int ManagedTexture::IsResident()
{
    return region != NULL;
}

int ManagedTexture::SizeLevel()
{
    int size = textureWidth;
    int level = 0;
    if (size == 1)
        return 0;
    size >>= 1;
    while (size) {
        size >>= 1;
        level++;
    }
    return level;
}

float ManagedTexture::Unhappiness()
{
    return largestUse - plannedLevel;
}
