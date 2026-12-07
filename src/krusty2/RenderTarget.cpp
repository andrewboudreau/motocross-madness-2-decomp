// RenderTarget.cpp
//
// The render target's base: its display, the current camera and the frame
// counters.
#include "RenderTarget.h"

#include "Camera.h"
#include "TrackGame.h"

RenderTarget::RenderTarget()
{
    targetDisplay = NULL;
    currentCamera = NULL;
    frameModulus = 0;
    frameIndex = 0;
    frameCount = 0;
    surfacePixelFormat = 0;
    clearTarget = 0;
    verticesDrawn = 0;
    pointsDrawn = 0;
    linesDrawn = 0;
    trianglesDrawn = 0;
}

void RenderTarget::SetDisplay(PCVideoCard* display)
{
    targetDisplay = display;
}

RenderTarget::~RenderTarget() {}

// Unless the game's display freezes it, the frame index advances modulo
// frameModulus; the frame count always does.
void RenderTarget::AdvanceFrame()
{
    if (!g_TrackGame->display->freezeFrameIndex) {
        if (++frameIndex == frameModulus)
            frameIndex = 0;
    }
    frameCount++;
}

// A camera whose cached size differs from this target's updates its
// viewport.
void RenderTarget::SetCamera(Camera* camera)
{
    currentCamera = camera;
    if (camera && (targetWidth != camera->targetWidth || targetHeight != camera->targetHeight))
        camera->UpdateViewport();
}

// The base target has no alpha test.
//! order: these two are identical-code folds, so their place is unknown -> ORIGINAL_UNITS.md#definition-order
void RenderTarget::SetAlphaTest(int) {}

void RenderTarget::DisableAlphaTest() {}
