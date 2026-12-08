// VideoCard.cpp
//
// The display base class and the display list: freeing the displays, and
// sorting and finding display modes.
#include <stdlib.h>
#include <string.h>

#include "VideoCard.h"

#include "DebugAlloc.h"
#include "PCVideoCard.h"
#include "Game.h"

// The displays PCVideoCard.h declares, zero at start: the enumeration fills
// at most four.
PCVideoCard* g_Displays[4];
int g_DisplayCount;

void DeleteDisplays()
{
    for (int i = 0; i < g_DisplayCount; i++) {
        if (g_Displays[i]) {
            delete g_Displays[i];
            g_Displays[i] = NULL;
        }
    }
    g_DisplayCount = 0;
}

int CompareDisplayModes(const void* first, const void* second)
{
    const DisplayMode* a = (const DisplayMode*)first;
    const DisplayMode* b = (const DisplayMode*)second;
    if (a->bitDepth != b->bitDepth)
        return a->bitDepth - b->bitDepth;
    if (a->height != b->height)
        return a->height - b->height;
    if (a->width != b->width)
        return a->width - b->width;
    if (a->bufferCount != b->bufferCount)
        return a->bufferCount - b->bufferCount;
    if (a->refreshRate != b->refreshRate)
        return a->refreshRate - b->refreshRate;
    return 0;
}

//! codegen: the flip flag and field_0x68 cleared before the two frame times -> PCVIDEOCARD.md#videocard-constructor
VideoCard::VideoCard()
{
    lastFlipFailed = 0;
    field_0x68 = 0;
    lastFrameTime = 0x7fffffff;
    shortestFrameTime = 0x7fffffff;
    palette = 0;
    currentDisplayMode = -1;
    field_0x88 = 0;
    frameBufferCount = 0;
    displayModeCapacity = 0;
    displayModes = NULL;
    lastPresentTime = 0;
    textureMemory = 0;
    nonLocalTextureMemory = 0;
    memset(field_0x90, 0, sizeof(field_0x90));
    field_0x8c = 0;
    use8BitTextures = 0;
    freezeFrameIndex = 0;
    totalVideoMemory = 0;
}

void VideoCard::ReleaseResources()
{
    if (displayModes)
        DebugFree(displayModes, __FILE__, 63);
}

VideoCard::~VideoCard()
{
    ReleaseResources();
}

int VideoCard::FindDisplayMode(int width, int height, int bitDepth, int bufferCount, int refreshRate)
{
    qsort(displayModes, displayModeCount, sizeof(DisplayMode), CompareDisplayModes);
    for (int i = 0; i < displayModeCount; i++) {
        DisplayMode* mode = &displayModes[i];
        if (mode->bitDepth == bitDepth && mode->height == height && mode->width == width &&
            (!bufferCount || mode->bufferCount == bufferCount) && (!refreshRate || mode->refreshRate == refreshRate))
            return i;
    }
    return -1;
}
