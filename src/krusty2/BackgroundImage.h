// BackgroundImage.h
//
// An image drawn behind the scene into the render target. It keeps an
// off-screen copy of the background and tracks the rectangles other objects
// draw over in each of the target's buffered frames, so that it can restore
// them.
#ifndef BACKGROUND_IMAGE_H
#define BACKGROUND_IMAGE_H

#include "GameObject.h"
#include "PCRenderTarget.h"
#include "PCTextureMap.h"

// A tracked region; regionTable holds them.
struct BackgroundRegion {
    int framesLeft;              // frames left (the target's frameModulus plus one); 0 when free
    CameraRect frameRects[3];    // the region per buffered frame
    int pendingFrame;            // frame whose rectangle is pending reset, or -1
    int lastFrameCount;          // the target's frame count when last set
    int owner;                   // owner value; nonzero regions are not blitted
};

class BackgroundImage : public GameObject {
public:
    explicit BackgroundImage(int flags);
    virtual ~BackgroundImage();           // releases the held DC, the copy, the image and the regions

    virtual GameObject* SetRenderContext(RenderTarget* context);    // creates the off-screen copy
    virtual int RenderPre3D();            // restores the background
    virtual int RenderPost3D();           // draws the image
    virtual int OnActivate();
    // Draws the background into `surface` (the off-screen copy, or the
    // render surface for a full restore); this class draws nothing.
    virtual int DrawBackground(IDirectDrawSurface7* surface);

    void SetImage(PCTextureMap* image);                // sets the image
    int AllocRegion(int owner);               // allocates a region
    void ReleaseRegion(int index);              // releases a region
    void SetRegionRect(int index, CameraRect* rect);
    int RestoreRegions();                               // restores the regions
    int ClearRegionDepth();                             // clears their depth
    int DrawImage(PCTextureMap* image, CameraRect* rect, void* sourceRect, int flags, int index,
                              int dirty, int* frames, int skip); // draws an image
    // Copies `rect` of `image` to (x, y) (the cursor's drawing).
    int DrawImageRect(PCTextureMap* image, int x, int y, CameraRect* rect, int flags, int index,
                              int dirty, int* frames, unsigned char* table);
    // A DC clipped to `rect` (the dialogs' control drawing).
    int GetDc(void** dc, CameraRect* rect, int index, int dirty, int* frames, int* more,
                              CameraRect* clip);
    // Region `index`'s rectangle for the target's current frame.
    CameraRect& CurrentRegionRect(int index)
    {
        return regionTable[index].frameRects[((PCRenderTarget*)renderContext)->frameIndex];
    }
    int ReleaseDc();                        // releases the DC
    void MarkRegionPending(int index);
    void ResetPendingRects();                           // resets pending rectangles
    void ClearRegionRect(int index);
    void MarkAllDirty();                       // marks everything dirty

    PCTextureMap* currentImage;               // SetImage's image (released by the destructor); RenderPost3D draws it full size
    int imageVisible;                      // visible
    int imageRegion;                       // the image's region
    int fullRedrawsOwed;                   // full redraws the image still owes
    IDirectDrawSurface7* offscreenCopy; // off-screen copy
    int copyValid;                         // the copy holds the background
    int field_0x44;
    int regionCapacity;                    // regions allocated
    int regionCount;                       // regions in use
    BackgroundRegion* regionTable;
    int field_0x54;
    int fullRestoreFrames;                 // frames left to restore fully
    int drawnBefore;                       // RenderPost3D passes it as DrawImage's `dirty`, then sets it
    int copyDcNext;                           // GetDc with the copy current alternates: set, the next DC is the off-screen copy's, else the back buffer's
    int lastDcRegion;                         // GetDc's last dirty region handed out (-1 after the last)
    int lastDcRegionCopied;                   // GetDc: lastDcRegion's copy DC was handed out after its back-buffer DC
    IDirectDrawSurface7* heldDcSurface; // surface whose DC is held
    void* heldDc;                          // the DC
};

#endif
