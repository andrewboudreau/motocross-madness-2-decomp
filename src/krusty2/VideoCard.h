// VideoCard.h
//
// The display base class: the display mode table and the frame timing that
// every display keeps; PCVideoCard is the DirectDraw display.
#ifndef VIDEO_CARD_H
#define VIDEO_CARD_H

#include "DisplayMode.h"

// The current time stamp (also declared in Game.h).
unsigned int ReadClock();

class VideoCard {
public:
    VideoCard();
    virtual ~VideoCard();
    virtual void ReleaseResources();              // frees the mode table
    // PCGame's InitializeDisplay passes width, height, depth, 2, 0, hardware
    // and 1 (0 for the software renderer).
    virtual int SetDisplayMode(int width, int height, int bitDepth, int bufferCount, int refreshRate,
                               int hardware, int c) = 0;
    virtual int Present() = 0;                    // presents a frame
    virtual void RetryFlip(int value) = 0;           // called with 0 and 1 around a frame

    // Sorts the modes and returns the index of the matching one
    // (a zero `bufferCount`/`refreshRate` matches any mode bufferCount/refresh rate), or -1.
    int FindDisplayMode(int width, int height, int bitDepth, int bufferCount, int refreshRate);

    // Inline (PCVideoCard.cpp): time since the last present and the
    // shortest such time.
    void RecordFrameTime()
    {
        unsigned int now = ReadClock();
        lastFrameTime = now - lastPresentTime;
        lastPresentTime = now;
        if (lastFrameTime < shortestFrameTime)
            shortestFrameTime = lastFrameTime;
    }

    int displayModeCapacity;
    int displayModeCount;                      // display mode count
    int currentDisplayMode;                    // current display mode (-1: none)
    DisplayMode* displayModes;          // DebugRealloc'd mode table
    int textureKindCost[16];                      // cost per texture kind (TextureMapManager)
    int totalVideoMemory;                      // "Total VidMem"
    int textureMemory;                         // the mode's texture memory (windowed: MeasureTextureMemory)
    int nonLocalTextureMemory;                 // non-local (AGP) texture memory (windowed: ProbeNonLocalTextureMemory, else 0)
    int textureCacheLimit;                     // "TextureCacheLimit" (0x7fffffff if unset)
    int palette;                               // GUIManager::SetUp's Palette8* (KrustyUI)
    int field_0x68;
    int freezeFrameIndex;                      // freezes RenderTarget's frame index
    unsigned char use8BitTextures : 1;         // "Use8BitTextures"
    unsigned char field_0x70_bit1 : 1;
    unsigned char lastFlipFailed : 1;          // last flip failed; gates RetryFlip (Game's RenderFrame)
    unsigned char useFlipChain : 1;            // full-screen flipping chain (SetFullscreenDisplayMode)
    unsigned char field_0x70_bits : 4;
    unsigned char field_0x71[0x74 - 0x71];
    int videoMemoryBudget;                     // video memory: caps total plus the desktop
    int frameBufferCount;                      // back buffers + 1
    unsigned int lastPresentTime;              // time stamp of the last present (ReadClock)
    unsigned int lastFrameTime;                // last frame time
    unsigned int shortestFrameTime;            // shortest frame time
    int field_0x88;
    int field_0x8c;
    int field_0x90[64];
};

// qsort comparator: orders modes by depth, height, width, bufferCount, then
// refresh rate.
int CompareDisplayModes(const void* first, const void* second);

#endif
