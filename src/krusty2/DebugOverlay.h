// DebugOverlay.h
//
// The debug overlay: pages of text rows drawn over the scene in a small
// Courier font. The game's profilers print to it, a page each, and one
// page is shown at a time.
#ifndef DEBUG_OVERLAY_H
#define DEBUG_OVERLAY_H

#include "GameObject.h"

class PCTextureMap;
class RenderTarget;
class TextureMapManager;

// Keeps the main window's handle.
extern void* g_StoredMainWindow;
void StoreMainWindow(void* window);

// One text row of the overlay.
struct DebugOverlayRow {
    int x;                                    // left, relative to rowsLeft
    int y;                                    // top, relative to rowsTop
    int right;                                // Setup sets 256
    int bottom;                               // y + line height
    char text[0x80];
    int highlighted;                          // drawn in the second (red) pass when set
    unsigned int color;                       // 0xffffff
};

// A character cell of the font texture in texture coordinates, indexed by
// the (signed) character.
struct DebugOverlayGlyph {
    float u0;
    float v0;
    float u1;
    float v1;
};

class DebugOverlay : public GameObject {
public:
    explicit DebugOverlay(int flags);
    virtual ~DebugOverlay();
    virtual int Render3D();                   // draws the rows
    virtual int AttachRenderContext(RenderTarget* context);    // rebuilds a lost font texture

    // Sets the overlay up; returns it, or 0.
    DebugOverlay* Setup(RenderTarget* target, TextureMapManager* textures,
                        int height, int left, int top);
    // Loads "DebugOverlayText.tga", or renders the font
    // ("Courier", height fontHeight) into a new 256x256 texture through GDI.
    int LoadFont();
    // Sets the text of row `row` when it changed.
    void SetRowText(int row, const char* text, int flag);
    int ShowNextPage();                                        // next page
    // Format a row onto page `page` when the overlay is enabled and shows
    // that page; Title's row is highlighted.
    void Print(int page, const char* format, ...);
    void Title(int page, const char* format, ...);
    // Sets `highlighted` of row `row` on a shown page.
    void SetRowHighlight(int page, int row, int flag);
    // Draws `length` characters of `text` at (x, y).
    void DrawString(int x, int y, const char* text, int length, unsigned int color);
    int NewPage() { return nextPage++; }

    char rowText[0x80];                       // formatted row
    int pageRowCount;                         // rows on the shown page
    int field_0xb0;
    DebugOverlayRow rows[64];                 // SetRowText / Print rows, drawn by Render3D
    int lineHeight;                           // line height
    int rowsLeft;                             // left of the rows
    int rowsTop;                              // top of the rows
    int nextPage;                             // next page number
    int shownPage;                            // page shown; Print/Title only format onto it, ShowNextPage advances it
    int rowLimit;                             // row limit
    float vertexZ;                            // vertex z, 0.001
    DebugOverlayGlyph glyphs[256];            // font cells, filled by LoadFont
    int fontHeight;                           // font height
    TextureMapManager* textureManager;        // Setup's manager; LoadFont creates the font PCTextureMap with it
    PCTextureMap* fontTexture;                // font texture
    int drawTime;                             // ReadClock ticks Render3D took; Game::RenderFrame prints it as "[this overlay %d]"
};

#endif
