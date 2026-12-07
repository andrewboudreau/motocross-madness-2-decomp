// Overlay.h
//
// The base of the screen overlays of overlay.cpp: a textured quad drawn over
// the scene, laid out from a screen rectangle and an optional source
// rectangle, with its fonts and icons.
#ifndef OVERLAY_H
#define OVERLAY_H

#include "GameObject.h"
#include "OverlayIconService.h"
#include "OverlayRect.h"
#include "RenderTarget.h"
#include "TextService.h"
#include "TextureMap.h"

// TLVertex and the overlay's text, TextService, are declared in
// TextService.h.

// A textured quad over the scene. It adds no virtual methods.
class Overlay : public GameObject {
public:
    // With `layOutOnRender` set, Render3D lays the quad out first.
    Overlay(int flags, int layOutOnRender);
    virtual ~Overlay();                       // the last overlay to release the shared texture forgets it
    virtual int Tick(float frameTime);
    virtual int Render3D();       // draws the overlay quad

    // Binds the render target, the overlay texture, the screen rectangle
    // and an optional source rectangle; with `withText` it loads the fonts.
    Overlay* Attach(RenderTarget* target, TextureMap* texture,
                                   const OverlayRect* rect, int scaleRect,
                                   const OverlayRect* source, float depth,
                                   char withText, const char* textArchive, const char** fontNames,
                                   int fontCount, int textFormat, TextureContext* textures);

    // Copies `rect` of the backing texture into the overlay texture
    // (ChatOverlay calls it before redrawing a line); 0 when either texture
    // does not lock.
    int RestoreRect(const OverlayRect* rect);

    // Lays the four vertices of the overlay quad out from the
    // screen and source rectangles, clipped to the camera viewport.
    void LayOutQuad();

    // For `count` rows from `row`, every texel of the shared texture whose
    // low 15 bits are set is replaced by `color` in the overlay texture
    // (16-bit formats 4444 and 1555 only) and cleared.
    int TintRows(int row, int count, unsigned short color);

    RenderTarget* Target() const { return (RenderTarget*)renderContext; }

    TextureMap* overlayTexture;               // released by derived destructors
    TextureMap* backingTexture;               // copied back by RestoreRect; RadarOverlay: the map
    TextureMap* sharedTexture;                // the 256x256 texture all overlays share
    TextService* textService;          // fonts for the overlay, or 0
    OverlayIconService* iconService;
    int pixelFormat;                          // Attach copies the target's surfacePixelFormat
    TLVertex quadVertices[5];     // cleared by the constructor
    int scaleRect;                            // ctor 1, Attach's argument: LayOutQuad scales screenRect from 640x480 to the viewport
    OverlayRect screenRect;            // screen rectangle
    OverlayRect sourceRect;            // source rectangle
    int hasSourceRect;                        // has a source rectangle
    int overlayAlpha;                         // alpha, 0xff
    int alphaBlended;                         // alpha-blended
    float overlayDepth;                       // depth
    int layOutOnRender;                       // constructor argument; Render3D calls LayOutQuad first when set
};

#endif
