// FontTexture.h
//
// A bitmap font: the rectangles of its characters in one texture, read from
// a cell file. The fonts loaded so far are listed, so that each is read once.
#ifndef FONT_TEXTURE_H
#define FONT_TEXTURE_H

#include "EArray.h"
#include "FontTextureManager.h"
#include "Rectangle2D.h"

class TextureMap;
class TextureMapManager;
struct TextureContext;

// A character of a font: its code and its rectangle in the font's texture.
// FontTexture's loader makes them.
class CharacterCell {
public:
    CharacterCell(int code, const Rectangle2D& cellRect) : code(code), rect(cellRect) {}
    virtual ~CharacterCell() {}

    // A copy of the rectangle (TextService's blitters scale it by the font
    // texture's width and height).
    Rectangle2D GetRect() { return rect; }

    int code;                                 // character code
    Rectangle2D rect;                         // the cell in texture coordinates (0..1)
};

// A named font: its character cells and the texture they index.
class FontTexture {
public:
    FontTexture(unsigned int count, const char* name); // room for `count` cells
    virtual ~FontTexture();                   // unlists the font, frees its cells, releases the texture

    // Deletes `font` if there is one.
    static void Destroy(FontTexture* font);
    CharacterCell* FindCell(int code);              // the cell for `code`, or 0
    void SetCell(unsigned int index, CharacterCell* cell);
    void SetTexture(TextureMap* texture);
    const char* GetFontName();      // the name
    TextureMap* GetTexture();                 // the texture
    // The font `name`: the one already loaded, or one read from the cell
    // file `path` with its texture `textureName`.
    static FontTexture* Load(const char* name, const char* path, const char* textureName,
                                              int format, TextureMapManager* manager, TextureContext* textures);

    // The fonts loaded so far; the game's shutdown deletes them.
    //! codegen: a class static, so its atexit destructor is guarded by a flag -> FONTTEXTURE.md#fonttextures_loadedfonts
    static LoadedFontTextureManager s_loadedFonts;

    char* fontName;                           // name
    EArray<CharacterCell*>* cells;            // cells
    TextureMap* texture;
};

#endif
