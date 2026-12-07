// TextService.h
//
// Text in bitmap fonts: the fonts of a screen, text laid out as textured
// quads, and text drawn straight into a texture.
#ifndef TEXT_SERVICE_H
#define TEXT_SERVICE_H

#include "OverlayRect.h"
#include "Rectangle2D.h"

template <class T> class EArray;
class FontTexture;
class RenderTarget;
class TextureMap;
class TextureMapManager;
struct TextureContext;

// A pre-transformed, lit vertex (D3DTLVERTEX), as DrawVertices passes them to
// the render target's DrawPrimitive.
struct TLVertex {
    float sx;
    float sy;
    float sz;
    float rhw;
    unsigned int color;
    unsigned int specular;
    float tu;
    float tv;
};

// The pixel helpers of PixelBlend.cpp. ConvertColorToFormat converts a
// 32-bit colour to texture format `format`; the others blend a font texel
// over a destination texel with `color`, in 32-bit, 4444 and 1555 texels.
unsigned short ConvertColorToFormat(unsigned int color, int format);
unsigned int BlendFontTexel32(unsigned int texel, unsigned int dest, unsigned int color);
unsigned short BlendFontTexel4444(unsigned short texel, unsigned short dest, unsigned short color);
unsigned short BlendFontTexel1555(unsigned short texel, unsigned short dest, unsigned short color);

// The fonts of a screen and the text drawn with them: a list of fonts, the
// selected one, and room for 24 characters of laid-out quads. Overlay keeps
// one.
class TextService {
public:
    // Room for `count` fonts; the rectangle (x, y)-(x + width,
    // y + height).
    TextService(unsigned int count, float x, float y, float width, float height);
    ~TextService();                    // releases the fonts

    // Adds the archive `archive`, then loads the `count` fonts `names` (cell
    // file "<name>.cell", texture "<name>.tga") and selects the first.
    static TextService* Create(const char* archive, const char** names, int count,
                                                     int format, TextureMapManager* manager, float x,
                                                     float y, float width, float height, TextureContext* textures);

    void SelectFont(const char* font);            // selects the font named `font`
    void SetFont(unsigned int index, FontTexture* font);

    // Draws `text` at (x, y) into `texture`, wrapping at its width; returns
    // the x past its end. DrawText4444 and DrawText1555 are the versions for
    // 16-bit textures; they take the colour already converted.
    int DrawTextInto(TextureMap* texture, int x, int y, const char* text, int color);
    int DrawText4444(TextureMap* texture, int x, int y, const char* text, unsigned short color);
    int DrawText1555(TextureMap* texture, int x, int y, const char* text, unsigned short color);

    // Lays `text` out from the top left of `rect` as two
    // triangles per character; returns the vertices, their count in *count.
    void* LayoutText(const OverlayRect* rect, const char* text,
                     unsigned int color, int* count);
    // Draws vertices laid out by LayoutText.
    void DrawVertices(RenderTarget* target, void* vertices, int count);

    FontTexture* currentFont;                 // selected font
    EArray<FontTexture*>* fonts;              // fonts
    float field_0x08;                         // 0.2
    float vertexDepth;                        // 0.001: vertex depth
    Rectangle2D bounds;                       // (x, y)-(x + width, y + height) from the constructor
    TLVertex vertices[24 * 6];                // LayoutText fills and returns them
};

#endif
