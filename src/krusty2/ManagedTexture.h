#ifndef MANAGED_TEXTURE_H
#define MANAGED_TEXTURE_H

#include "CacheTexture.h"

// RTTI: ManagedTexture : PCTextureMap (vtable 0x00558430, 0xbc bytes; it
// overrides slots 0, 7, 8, 11 and 19). Its code sits between
// TextureMapManager.cpp's literals. A ManagedTextureGroup (+0x90) owns it;
// while placed on a CacheTexture page (+0x80) it draws from the page and
// maps its texture coordinates into the page's region.
class ManagedTexture : public PCTextureMap {
public:
    explicit ManagedTexture(TextureMapManager* manager); // sets TextureMap+0x68 bit 0
    virtual ~ManagedTexture();                // 0x005105a0 (deleting wrapper 0x00510580)
    virtual int IsResident();                 // whether it is placed (+0x94)
    virtual int CreateTextureSurface(int upload, int asRenderTarget, int localVideo); // 0
    virtual int SetAsTexture();               // binds the page or itself
    virtual void Bind();

    void UpdatePageCoords(int level);    // takes the scale and offset of its region
    void Reregister();             // resets and re-adds itself to its group
    void ReleasePage();             // leaves its page
    int CreateOwnSurface(int upload, int asRenderTarget, int localVideo); // PCTextureMap's slot 8 (its own surface, not the page's)
    // Maps `count` (u, v) pairs, `stride` bytes apart, from the
    // given scale/offset to this texture's, and returns its scale/offset.
    void RemapTexCoords(float* scale, float* offsetU, float* offsetV, float* u, float* v, int count,
                               unsigned int stride);
    void RecordUse(float value);  // records a use (value at most 9)
    // 0x00510780 unless the scale/offset are already this texture's.
    int RemapTexCoordsIfMoved(float* scale, float* offsetU, float* offsetV, float* u, float* v, int count,
                              unsigned int stride);
    int SizeLevel();              // log2 of the width
    float Unhappiness();                      // +0xa4 less +0xac; WriteDebugReport's "unhappy=%.2f"

    CacheTexture* page;                       // page it is placed on
    float pageScale;                          // scale within the page
    float pageOffsetU;                        // u offset within the page
    float pageOffsetV;                        // v offset within the page
    ManagedTextureGroup* group;
    CacheTextureRegion* region;
    int copiedSkipLevels;                     // top mip levels its last page copy left out (CopyMipLevels' level); nonzero makes the repack blit it again
    int blitSkipLevels;                       // top mip levels the partial-blit repack leaves out to keep under blitBudget
    int useCount;                             // uses (0x00510820)
    float largestUse;                         // largest recorded value (0x00510820)
    int allocatedLevel;                       // size level of its page region (+0x18), -1 when unplaced; WriteDebugReport's "Allocd=%d"
    int plannedLevel;                         // planned level (repacking)
    int wantedLevel;                          // wanted level
    int field_0xb4;
    int lastUseFrame;                         // manager frame of the last use
};

#endif
