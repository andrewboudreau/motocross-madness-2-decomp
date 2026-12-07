#pragma once

#include "BlockAllocator.h"

#include "ContainerList.h"
#include "GameObject.h"
#include "PeakHold.h"

class ManagedTexture;
class TextureMap;
class TextureMapManager;

// Intrusive list of TextureMaps through their +0x08 (next) and +0x0c
// (previous) links, with a cursor. Its methods are out of line among
// TextureMapManager.cpp's code; the original name is unknown.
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

// qsort comparators of ManagedTexture pointers (TextureCache.cpp).
int CompareTexturesByPlannedLevel(const void* first, const void* second);
int CompareTexturesByLevelSurplus(const void* first, const void* second);
int CompareTexturesByUnhappiness(const void* first, const void* second);

// 0x0050d800 (cdecl): fits a size list's planned levels into `budget` texels.
int FitTexturesToBudget(ContainerList<ManagedTexture*>* list, int budget);

class CacheTexture;
class PCRenderTarget;
class PCTextureMap;

// RTTI: ManagedTextureGroup : BaseObject (vtable 0x005583c0), 0x258 bytes.
// Its code cites TextureCache.cpp. It owns ManagedTextures (+0x44) of one
// format and the CacheTexture pages (+0x54) they are packed onto; the
// manager keeps the groups in its +0x44 and steps through them with debug
// keys (slot 23).
class ManagedTextureGroup : public BaseObject {
public:
    ManagedTextureGroup(TextureMapManager* manager, int format, int srcBlend, int destBlend);
    virtual ~ManagedTextureGroup();           // 0x0050c2e0 (deleting wrapper 0x0050c2c0)
    int SetPageCount(int count);     // sets the page count; 0 on failure
    void AddTexture(ManagedTexture* texture); // adds a texture
    void ClearUseRecords();             // clears the textures' use records
    void RestoreLostPages();             // restores lost pages
    void WriteDebugReport();             // appends a report to C:\temp\TM_debug.txt
    void RepackPages();             // repacks the pages
    void RepackWholePages();             // 0x0050c960 (not exact)
    void RepackWithPartialBlits();             // 0x0050dad0 (not exact)
    void OnOutOfPageSpace();             // 0x00464e90 (shared empty body): out of page space
    // 0x0050ef70 (manager slot 15): draws the debug-key selection into
    // `target`; 0 unless this is the manager's selected group.
    int DrawSelection(PCRenderTarget* target);

    unsigned char noRepacking;                // +0x08 toggled by debug key 0x21; set: no repacking
    int groupFormat;                          // +0x0c pixel format
    int groupSrcBlend;                       // +0x10 D3DRENDERSTATE_SRCBLEND value
    int groupDestBlend;                      // +0x14 D3DRENDERSTATE_DESTBLEND value
    int pagesByLevel[9];                      // +0x18 region slots per size level kept by the last partial-blit repack
    int pageMemory;                           // +0x3c pages' memory
    TextureMapManager* groupManager;          // +0x40
    TextureMapList managedTextures;    // +0x44 ManagedTextures, stepped through by +0x1c8
    TextureMapList cachePages;         // +0x54 CacheTexture pages, stepped through by +0x1c4
    TextureMapList field_0x64;
    int blitBudget;                           // +0x74 ctor 0x10000; the partial-blit repack lowers mip levels while more texels than this are queued
    int maxEmptiedPages;                      // +0x78 6 / bytes per pixel; the whole-page repack empties at most this many pages once every unplaced texture fits
    ContainerList<ManagedTexture*> usedTextures;     // +0x7c textures used since the last repack, at their planned level
    ContainerList<ManagedTexture*> unusedByLevel[9]; // +0x90 unused textures that still hold a region, by allocated level
    ContainerList<ManagedTexture*> blitTextures;     // +0x144 textures whose mip levels the partial-blit repack copies
    ContainerList<ManagedTexture*> unplacedTextures; // +0x158 textures without a region, placed into the emptied pages
    ContainerList<ManagedTexture*> growingTextures;  // +0x16c textures allocated below their planned level
    ContainerList<ManagedTexture*> pageTextures;     // +0x180 scratch: one page's textures while its wantedTexels is summed
    ContainerList<ManagedTexture*> evictedTextures;  // +0x194 scratch: the textures of a page being emptied
    ContainerList<ManagedTexture*> dumpTextures;     // +0x1a8 scratch: one page's textures for the debug page dump
    void* groupPalette;                       // +0x1bc palette of 8-bit groups
    PCTextureMap* surfaceTexture;             // +0x1c0 256x256 texture whose system surface the pages share
    int pageCursor;                           // +0x1c4 debug key cursor (pages)
    int textureCursor;                        // +0x1c8 debug key cursor (textures)
    int placePasses;                          // +0x1cc PlaceTextures calls in the last repack
    int texelsBlitted;                        // +0x1d0 "TexMem Blted" (x bytes/pixel); CacheTexture adds each blit rect's area
    PeakHold texelsBlittedHistory;            // +0x1d4 peak of +0x1d0 (5000 hold); "TexMem Blted"'s peak
    PeakHold blitTimeHistory;                 // +0x1e0 peak of now - +0x250; "BltTime"'s (%d)
    PeakHold texturesBlittedHistory;          // +0x1ec peak of the blitted count; "Textures Blted %d (%d)"
    void* gdiObject;                          // +0x1f8 GDI object (DeleteObject)
    int requestedBySize[9];                   // +0x1fc per size level; "Size Requested Granted" column 1
    int grantedBySize[9];                     // +0x220 per planned level; "Size Requested Granted" column 2
    int texelsRequested;                      // +0x244 "TexMemRequested"; sum of the requested levels' areas
    int texelsGranted;                        // +0x248 "TexMemGranted"; sum of the planned levels' areas
    int texelsManaged;                        // +0x24c "TexMemManaged"; sum of the textures' full-size areas
    int blitStartTime;                        // +0x250 clock before the blits; "BltTime" prints now minus it
    int debugPage;                            // +0x254 debug overlay page (-1 until NewPage), titled "TextureManager ..."
};

// RTTI: TextureMapManager : GameObject (vtable 0x0055848c; 0x7c bytes, the
// size Game's initialiser allocates). Its code sits among
// TextureMapManager.cpp's literals. Names are provisional.
class TextureMapManager : public GameObject {
public:
    TextureMapManager();
    virtual ~TextureMapManager();             // 0x00510cf0 (deleting wrapper 0x00510cd0)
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
    void CountTextureMemory();             // 0x00511580 (PCTextureMap slot 12 and destructor)
    // 0x00511310 / 0x00511370: grow-only scratch buffers of at least
    // `bytes`; 0 when the allocation fails.
    void* GrowScratchBuffer(unsigned int bytes);
    void* GrowSecondScratchBuffer(unsigned int bytes);

    TextureMapList allTextures;        // +0x2c every registered texture
    ManagedTextureGroup* debugGroup;          // +0x3c cache selected by the debug keys
    int debugGroupIndex;                      // +0x40 its index in +0x44
    ContainerList<ManagedTextureGroup*> groups; // +0x44  ManagedTextureGroups: CreateGroup adds, the group destructor removes, ShareCacheLimit and the debug keys walk them
    int debugKeyMode;                         // +0x58 debug key mode (0-2)
    void* scratchBuffer;                      // +0x5c scratch buffer (0x00511310)
    void* secondScratchBuffer;                // +0x60 scratch buffer (0x00511370)
    unsigned int scratchBufferSize;           // +0x64 +0x5c's size
    unsigned int secondScratchBufferSize;     // +0x68 +0x60's size
    int field_0x6c;
    BlockAllocator* regionAllocator;          // +0x70 0x30-byte region blocks
    int frameCount;                           // +0x74 frame count (slot 10)
    int field_0x78;
};
