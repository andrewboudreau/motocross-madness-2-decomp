// TextureMapManager.h
//
// The texture manager, with which every texture registers, and the texture
// caches it keeps (ManagedTextureGroup, defined in TextureCache.cpp).
#ifndef TEXTURE_MAP_MANAGER_H
#define TEXTURE_MAP_MANAGER_H

#include "BlockAllocator.h"

#include "ContainerList.h"
#include "GameObject.h"
#include "PeakHold.h"

class ManagedTexture;
class TextureMap;
class TextureMapManager;

// An intrusive list of TextureMaps through their nextTexture and
// previousTexture links, with a cursor.
class TextureMapList {
public:
    TextureMapList();
    ~TextureMapList();                 // unlinks every texture
    TextureMap* First();
    TextureMap* Last();
    TextureMap* Next();
    TextureMap* Previous();
    void Append(TextureMap* texture);
    void Remove(TextureMap* texture);
    void AppendList(TextureMapList* other); // moves `other`'s textures here

    TextureMap* m_head;
    TextureMap* m_tail;
    TextureMap* m_cursor;
    int m_count;
};

// qsort comparators of ManagedTexture pointers, defined in TextureCache.cpp.
int CompareTexturesByPlannedLevel(const void* first, const void* second);
int CompareTexturesByLevelSurplus(const void* first, const void* second);
int CompareTexturesByUnhappiness(const void* first, const void* second);

// Lowers the planned levels of a size list until they fit `budget` texels.
int FitTexturesToBudget(ContainerList<ManagedTexture*>* list, int budget);

class CacheTexture;
class PCRenderTarget;
class PCTextureMap;

// A texture cache: the ManagedTextures of one format and the CacheTexture
// pages they are packed onto. The manager keeps the groups and steps
// through them with its debug keys.
class ManagedTextureGroup : public BaseObject {
public:
    ManagedTextureGroup(TextureMapManager* manager, int format, int srcBlend, int destBlend);
    virtual ~ManagedTextureGroup();
    int SetPageCount(int count);     // sets the page count; 0 on failure
    void AddTexture(ManagedTexture* texture); // adds a texture
    void ClearUseRecords();             // clears the textures' use records
    void RestoreLostPages();             // restores lost pages
    void WriteDebugReport();             // appends a report to C:\temp\TM_debug.txt
    void RepackPages();             // repacks the pages
    void RepackWholePages();             // repacks by emptying whole pages
    void RepackWithPartialBlits();             // repacks with partial texture blits
    void OnOutOfPageSpace();             // a texture found no page space
    // Draws the debug-key selection into `target` (the manager's
    // RenderPost3D); 0 unless this is the manager's selected group.
    int DrawSelection(PCRenderTarget* target);

    unsigned char noRepacking;                // toggled by the F debug key; set: no repacking
    int groupFormat;                          // pixel format
    int groupSrcBlend;                       // D3DRENDERSTATE_SRCBLEND value
    int groupDestBlend;                      // D3DRENDERSTATE_DESTBLEND value
    int pagesByLevel[9];                      // region slots per size level kept by the last partial-blit repack
    int pageMemory;                           // pages' memory
    TextureMapManager* groupManager;
    TextureMapList managedTextures;    // ManagedTextures, stepped through by textureCursor
    TextureMapList cachePages;         // CacheTexture pages, stepped through by pageCursor
    TextureMapList field_0x64;
    int blitBudget;                           // ctor 0x10000; the partial-blit repack lowers mip levels while more texels than this are queued
    int maxEmptiedPages;                      // 6 / bytes per pixel; the whole-page repack empties at most this many pages once every unplaced texture fits
    ContainerList<ManagedTexture*> usedTextures;     // textures used since the last repack, at their planned level
    ContainerList<ManagedTexture*> unusedByLevel[9]; // unused textures that still hold a region, by allocated level
    ContainerList<ManagedTexture*> blitTextures;     // textures whose mip levels the partial-blit repack copies
    ContainerList<ManagedTexture*> unplacedTextures; // textures without a region, placed into the emptied pages
    ContainerList<ManagedTexture*> growingTextures;  // textures allocated below their planned level
    ContainerList<ManagedTexture*> pageTextures;     // scratch: one page's textures while its wantedTexels is summed
    ContainerList<ManagedTexture*> evictedTextures;  // scratch: the textures of a page being emptied
    ContainerList<ManagedTexture*> dumpTextures;     // scratch: one page's textures for the debug page dump
    void* groupPalette;                       // palette of 8-bit groups
    PCTextureMap* surfaceTexture;             // 256x256 texture whose system surface the pages share
    int pageCursor;                           // debug key cursor (pages)
    int textureCursor;                        // debug key cursor (textures)
    int placePasses;                          // PlaceTextures calls in the last repack
    int texelsBlitted;                        // "TexMem Blted" (x bytes/pixel); CacheTexture adds each blit rect's area
    PeakHold texelsBlittedHistory;            // peak of texelsBlitted (5000 hold); "TexMem Blted"'s peak
    PeakHold blitTimeHistory;                 // peak of now - blitStartTime; "BltTime"'s (%d)
    PeakHold texturesBlittedHistory;          // peak of the blitted count; "Textures Blted %d (%d)"
    void* gdiObject;                          // GDI object (DeleteObject)
    int requestedBySize[9];                   // per size level; "Size Requested Granted" column 1
    int grantedBySize[9];                     // per planned level; "Size Requested Granted" column 2
    int texelsRequested;                      // "TexMemRequested"; sum of the requested levels' areas
    int texelsGranted;                        // "TexMemGranted"; sum of the planned levels' areas
    int texelsManaged;                        // "TexMemManaged"; sum of the textures' full-size areas
    int blitStartTime;                        // clock before the blits; "BltTime" prints now minus it
    int debugPage;                            // debug overlay page (-1 until NewPage), titled "TextureManager ..."
};

// The texture manager. Every texture registers with it; it keeps the
// texture caches, the loaders' scratch buffers and the pool of page
// regions, and with the "TestKey" debug input steps through the caches.
class TextureMapManager : public GameObject {
public:
    TextureMapManager();
    virtual ~TextureMapManager();
    virtual int Tick(float frameTime);                 // counts frames
    virtual int PrepareGeometry();
    virtual int RenderPre3D();
    virtual int RenderPost3D();
    virtual int OnActivate();                 // restores every texture
    // Debug keys stepping through the texture caches.
    virtual int OnControlPress(ControlEvent* event, InputButtonState* entry);

    // Creates and registers a texture group with `pages` pages.
    ManagedTextureGroup* CreateGroup(int format, int pages, int srcBlend, int destBlend);
    void RegisterTexture(TextureMap* texture); // registers a texture
    void UnregisterTexture(TextureMap* texture); // unregisters it
    // Shares the texture cache limit out among the groups (on
    // AGP displays it restores every grouped texture instead).
    int ShareCacheLimit();
    void CountTextureMemory();             // counts texture memory (PCTextureMap's debug switch)
    // Grow-only scratch buffers of at least `bytes`; 0 when the allocation
    // fails.
    void* GrowScratchBuffer(unsigned int bytes);
    void* GrowSecondScratchBuffer(unsigned int bytes);

    TextureMapList allTextures;        // every registered texture
    ManagedTextureGroup* debugGroup;          // cache selected by the debug keys
    int debugGroupIndex;                      // its index in groups
    ContainerList<ManagedTextureGroup*> groups; // ManagedTextureGroups: CreateGroup adds, the group destructor removes, ShareCacheLimit and the debug keys walk them
    int debugKeyMode;                         // debug key mode (0-2)
    void* scratchBuffer;                      // GrowScratchBuffer's buffer
    void* secondScratchBuffer;                // GrowSecondScratchBuffer's buffer
    unsigned int scratchBufferSize;           // scratchBuffer's size
    unsigned int secondScratchBufferSize;     // secondScratchBuffer's size
    int field_0x6c;
    BlockAllocator* regionAllocator;          // CacheTexture page regions
    int frameCount;                           // frame count (Tick)
    int field_0x78;
};

#endif
