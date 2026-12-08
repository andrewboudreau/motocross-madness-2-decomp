// TextureMapManager.cpp
//
// The texture manager: the list of textures, the texture caches it creates
// and shares the cache limit among, the loaders' scratch buffers and the
// debug keys.
#include "TextureMapManager.h"

#include <stdio.h>
#include <string.h>

#include "DebugAlloc.h"
#include "ManagedTexture.h"
#include "PCRenderTarget.h"
#include "TrackGame.h"
#include "InputModifier.h"
#include "DIKeyCodes.h"

TextureMapList::TextureMapList()
{
    m_cursor = NULL;
    m_tail = NULL;
    m_head = NULL;
    m_count = 0;
}

TextureMapList::~TextureMapList()
{
    for (m_cursor = m_head; m_cursor;) {
        TextureMap* next = m_cursor->nextTexture;
        m_cursor->nextTexture = NULL;
        m_cursor->previousTexture = NULL;
        m_cursor = next;
    }
}

TextureMap* TextureMapList::First()
{
    return m_cursor = m_head;
}

TextureMap* TextureMapList::Last()
{
    return m_cursor = m_tail;
}

TextureMap* TextureMapList::Next()
{
    if (m_cursor)
        m_cursor = m_cursor->nextTexture;
    return m_cursor;
}

TextureMap* TextureMapList::Previous()
{
    if (m_cursor)
        m_cursor = m_cursor->previousTexture;
    return m_cursor;
}

void TextureMapList::Append(TextureMap* texture)
{
    if (!m_head) {
        m_tail = texture;
        m_head = texture;
        texture->previousTexture = NULL;
        texture->nextTexture = NULL;
        m_count++;
    } else {
        m_tail->nextTexture = texture;
        texture->previousTexture = m_tail;
        texture->nextTexture = NULL;
        m_tail = texture;
        m_count++;
    }
}

void TextureMapList::Remove(TextureMap* texture)
{
    if (texture->previousTexture)
        texture->previousTexture->nextTexture = texture->nextTexture;
    if (texture->nextTexture)
        texture->nextTexture->previousTexture = texture->previousTexture;
    if (m_head == texture)
        m_head = texture->nextTexture;
    if (m_tail == texture)
        m_tail = texture->previousTexture;
    m_count--;
}

void TextureMapList::AppendList(TextureMapList* other)
{
    TextureMap* head = other->First();
    if (head) {
        TextureMap* tail = other->Last();
        int count = other->m_count;
        other->m_tail = NULL;
        other->m_head = NULL;
        if (!m_head) {
            m_tail = tail;
            m_count += count;
            m_head = head;
        } else {
            m_tail->nextTexture = head;
            head->previousTexture = m_tail;
            m_tail = tail;
            m_count += count;
        }
    }
}

// The shared system-memory texture surfaces PCTextureMap.h declares, one per
// mip count and zero at start: the texture maps reuse them, the constructor
// clears them and the destructor releases ten of each.
IDirectDrawSurface7* g_SharedMipTextureSurfaces[10];
IDirectDrawSurface7* g_SharedTextureSurfaces[10];

TextureMapManager::TextureMapManager() : GameObject(1)
{
    debugKeyMode = 0;
    scratchBuffer = NULL;
    scratchBufferSize = 0;
    secondScratchBuffer = NULL;
    secondScratchBufferSize = 0;
    field_0x78 = 0;
    frameCount = 0;
    groups.Init(4, 4);
    debugGroup = NULL;
    debugGroupIndex = 0;
    regionAllocator = new(__FILE__, 125) BlockAllocator(0x30, 0x1800);
    memset(g_SharedMipTextureSurfaces, 0, sizeof(g_SharedMipTextureSurfaces));
    memset(g_SharedTextureSurfaces, 0, sizeof(g_SharedTextureSurfaces));
}

// Frees the scratch buffers and the block pool and releases the
// shared texture surfaces.
TextureMapManager::~TextureMapManager()
{
    if (scratchBuffer)
        DebugFree(scratchBuffer, __FILE__, 143);
    if (secondScratchBuffer)
        DebugFree(secondScratchBuffer, __FILE__, 144);
    if (regionAllocator)
        delete regionAllocator;
    for (int i = 0; i < 10; i++) {
        if (g_SharedTextureSurfaces[i])
            g_SharedTextureSurfaces[i]->Release();
        if (g_SharedMipTextureSurfaces[i])
            g_SharedMipTextureSurfaces[i]->Release();
    }
}

int TextureMapManager::Tick(float frameTime)
{
    frameCount++;
    return GameObject::Tick(frameTime);
}

int TextureMapManager::PrepareGeometry()
{
    for (int i = 0; i < groups.m_count; i++) {
        ManagedTextureGroup* cache = groups.Get(i);
        if (cache)
            cache->ClearUseRecords();
    }
    return GameObject::PrepareGeometry();
}

// Nothing to do with AGP textures.
int TextureMapManager::RenderPre3D()
{
    if (LpGame->display->isAGP)
        return 1;
    for (int i = 0; i < groups.m_count; i++) {
        ManagedTextureGroup* cache = groups.Get(i);
        if (cache)
            cache->RepackPages();
    }
    return GameObject::RenderPre3D();
}

int TextureMapManager::RenderPost3D()
{
    if (LpGame->testKey) {
        for (int i = 0; i < groups.m_count; i++) {
            ManagedTextureGroup* cache = groups.Get(i);
            if (cache)
                cache->DrawSelection(static_cast<PCRenderTarget*>(renderContext));
        }
    }
    return GameObject::RenderPost3D();
}

// With the "TestKey" debug input, T cycles the mode, F stops or restarts
// the selected cache's repacking, ] and [ step forwards and backwards
// (through the cache's textures or pages, or through the caches) and Y
// writes the cache's debug report.
//! retail-quirk: [ from the first cache selects one past the last, none, and the keys stop -> TEXTUREMAPMANAGER.md#texturemapmanageroncontrolpress
int TextureMapManager::OnControlPress(ControlEvent* event, InputButtonState* entry)
{
    int handled = 0;
    if (GameObject::OnControlPress(event, entry))
        return 1;
    if (LpGame->testKey && debugGroup) {
        handled = 1;
        if (TestInputEvent(DIK_T, 0, event, kModifierDebug)) {
            if (++debugKeyMode > 2)
                debugKeyMode = 0;
            if (!debugGroup->managedTextures.m_count && debugKeyMode == 1)
                debugKeyMode = 2;
            if (!debugGroup->cachePages.m_count && debugKeyMode == 2)
                debugKeyMode = 0;
        } else if (TestInputEvent(DIK_F, 0, event, kModifierDebug)) {
            debugGroup->noRepacking ^= 1;
        } else if (TestInputEvent(DIK_RBRACKET, 0, event, kModifierDebug)) {
            if (debugKeyMode == 1) {
                if (++debugGroup->textureCursor >= debugGroup->managedTextures.m_count)
                    debugGroup->textureCursor = 0;
            } else if (debugKeyMode == 2) {
                if (++debugGroup->pageCursor >= debugGroup->cachePages.m_count)
                    debugGroup->pageCursor = 0;
            } else if (debugKeyMode == 0) {
                if (++debugGroupIndex >= groups.m_count)
                    debugGroupIndex = 0;
                debugGroup = groups.Get(debugGroupIndex);
            }
        } else if (TestInputEvent(DIK_LBRACKET, 0, event, kModifierDebug)) {
            if (debugKeyMode == 1) {
                if (--debugGroup->textureCursor < 0)
                    debugGroup->textureCursor = debugGroup->managedTextures.m_count - 1;
            } else if (debugKeyMode == 2) {
                if (--debugGroup->pageCursor < 0)
                    debugGroup->pageCursor = debugGroup->cachePages.m_count - 1;
            } else if (debugKeyMode == 0) {
                if (--debugGroupIndex < 0)
                    debugGroupIndex = groups.m_count;
                debugGroup = groups.Get(debugGroupIndex);
            }
        } else if (TestInputEvent(DIK_Y, 0, event, kModifierDebug)) {
            if (debugGroup)
                debugGroup->WriteDebugReport();
        } else {
            handled = 0;
        }
    }
    return handled;
}

ManagedTextureGroup* TextureMapManager::CreateGroup(int format, int pages, int srcBlend, int destBlend)
{
    ManagedTextureGroup* cache = new(__FILE__, 431) ManagedTextureGroup(this, format, srcBlend, destBlend);
    cache->SetPageCount(pages);
    groups.Add(cache);
    if (!debugGroup)
        debugGroup = cache;
    return cache;
}

int TextureMapManager::OnActivate()
{
    for (TextureMap* texture = allTextures.First(); texture; texture = allTextures.Next())
        texture->RecreateIfLost();
    for (int i = 0; i < groups.m_count; i++) {
        ManagedTextureGroup* cache = groups.Get(i);
        if (cache)
            cache->RestoreLostPages();
    }
    return GameObject::OnActivate();
}

void TextureMapManager::RegisterTexture(TextureMap* texture)
{
    allTextures.Append(texture);
}

void TextureMapManager::UnregisterTexture(TextureMap* texture)
{
    allTextures.Remove(texture);
}

void* TextureMapManager::GrowScratchBuffer(unsigned int bytes)
{
    if (scratchBufferSize < bytes) {
        if (scratchBuffer) {
            DebugFree(scratchBuffer, __FILE__, 497);
            scratchBuffer = NULL;
        }
        scratchBuffer = DebugMalloc(bytes, __FILE__, 500);
        if (!scratchBuffer)
            return NULL;
        scratchBufferSize = bytes;
    }
    return scratchBuffer;
}

void* TextureMapManager::GrowSecondScratchBuffer(unsigned int bytes)
{
    if (secondScratchBufferSize < bytes) {
        if (secondScratchBuffer) {
            DebugFree(secondScratchBuffer, __FILE__, 512);
            secondScratchBuffer = NULL;
        }
        secondScratchBuffer = DebugMalloc(bytes, __FILE__, 515);
        if (!secondScratchBuffer)
            return NULL;
        secondScratchBufferSize = bytes;
    }
    return secondScratchBuffer;
}

// On AGP displays, restores every grouped texture; otherwise hands out the
// "TextureCacheLimit" a page at a time (256x256 at 16 bits with its mip
// levels), each to the group with the fewest pages for its texture count.
int TextureMapManager::ShareCacheLimit()
{
    int count = groups.m_count;
    int* steps = new(__FILE__, 531) int[count];
    int* sizes = new(__FILE__, 532) int[count];
    int i;
    for (i = 0; i < count; i++) {
        ManagedTextureGroup* group = groups.Get(i);
        steps[i] = 0;
        sizes[i] = group->managedTextures.m_count;
        if (!sizes[i])
            sizes[i] = 1;
    }
    if (LpGame->display->isAGP) {
        for (i = 0; i < count; i++) {
            TextureMapList* textures = &groups.Get(i)->managedTextures;
            for (TextureMap* texture = textures->First(); texture; texture = textures->Next())
                static_cast<ManagedTexture*>(texture)->CreateOwnSurface(1, 0, 0);
        }
    } else {
        int total = 0;
        for (;;) {
            int best = -1;
            float bestShare = 1.0f;
            for (i = 0; i < count; i++) {
                float share = (float)steps[i] / sizes[i];
                if (share < bestShare) {
                    bestShare = share;
                    best = i;
                }
            }
            if (best == -1)
                break;
            total += 0x2aaaa;
            if (total > LpGame->display->textureCacheLimit)
                break;
            if (!groups.Get(best)->SetPageCount(steps[best] + 1))
                break;
            steps[best]++;
        }
    }
    delete steps;
    delete sizes;
    return 1;
}

// Counts the 32-256 pixel textures and their bytes (with mip
// levels), and the display's figure for each kind of texture, and formats
// them and the card's reported texture memory (the text is not output).
void TextureMapManager::CountTextureMemory()
{
    char text[128];
    DDSCaps2 caps;
    unsigned long totalMemory;
    unsigned long freeMemory;
    TextureMap* texture = allTextures.First();
    memset(&caps, 0, sizeof(caps));
    caps.caps = 0x1000;
    int count32 = 0;
    int count64 = 0;
    int count128 = 0;
    int count256 = 0;
    int cost = 0;
    LpGame->display->directDraw->GetAvailableVidMem(&caps, &totalMemory, &freeMemory);
    int bytes = 0;
    for (; texture; texture = allTextures.Next()) {
        int kind = 0;
        if (static_cast<PCTextureMap*>(texture)->textureSurface) {
            if (texture->textureWidth == 32) {
                count32++;
                kind |= 6;
            }
            if (texture->textureWidth == 64) {
                count64++;
                kind |= 4;
            }
            if (texture->textureWidth == 128) {
                count128++;
                kind |= 2;
            }
            if (texture->textureWidth == 256)
                count256++;
            kind |= texture->textureWidth > texture->minimumMipSize;
            kind |= PixelFormatBytesPerPixel(texture->mapFormat) == 1 ? 8 : 0;
            int pixels = 0;
            for (int width = texture->textureWidth, height = texture->textureHeight; width >= texture->minimumMipSize;
                 width /= 2, height /= 2)
                pixels += height * width;
            bytes += PixelFormatBytesPerPixel(texture->mapFormat) * pixels;
            cost += LpGame->display->textureKindCost[kind];
        }
    }
    sprintf(text, "\nTexture Memory 32x32 = %d, 64x64 = %d, 128x128 = %d, 256x256 = %d, total = %d \n", count32,
            count64, count128, count256, bytes);
    sprintf(text, "Card reports - totalTextureMemory = %d, freeTextureMemory = %d \n ", totalMemory, freeMemory);
}
