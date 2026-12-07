// FontTexture.cpp
//
// Bitmap fonts: a font's character cells and texture, read from a cell file
// and a texture once and kept in the list of loaded fonts.
#include <string.h>

#include "FontTexture.h"

#include "DebugAlloc.h"
#include "TextureMap.h"
#include "TrackOverlay.h"
#include "ResourceEntry.h"

LoadedFontTextureManager FontTexture::s_loadedFonts;

FontTexture::FontTexture(unsigned int count, const char* name)
    : fontName(NULL), cells(new(__FILE__, 22) EArray<CharacterCell*>(count)), texture(NULL)
{
    int length;
    unsigned int i;

    length = strlen(name);
    fontName = new(__FILE__, 25) char[length + 1];
    strcpy(fontName, name);
    for (i = 0; i < count; i++)
        (*cells)[i] = 0;
}

void FontTexture::Destroy(FontTexture* font)
{
    if (font)
        delete font;
}

FontTexture::~FontTexture()
{
    unsigned int count;
    unsigned int i;

    s_loadedFonts.DeleteFont(this);
    count = cells->Count();
    for (i = 0; i < count; i++) {
        if ((*cells)[i]) {
            CharacterCell* cell = (*cells)[i];
            (*cells)[i] = 0;
            delete cell;
        }
    }
    delete fontName;
    fontName = NULL;
    delete cells;
    cells = NULL;
    if (texture) {
        texture->Release();
        texture = NULL;
    }
}

// The cell with character code `code`, or 0.
//! codegen: `while (1)` with breaks keeps the end test at the top -> FONTTEXTURE.md#fonttexturefindcell
CharacterCell* FontTexture::FindCell(int code)
{
    unsigned int i = 0;

    while (1) {
        if (i >= cells->Count())
            break;
        if (code == (*cells)[i]->code)
            return (*cells)[i];
        i++;
    }
    return NULL;
}

void FontTexture::SetCell(unsigned int index, CharacterCell* cell)
{
    (*cells)[index] = cell;
}

void FontTexture::SetTexture(TextureMap* newTexture)
{
    texture = newTexture;
}

const char* FontTexture::GetFontName()
{
    return fontName;
}

TextureMap* FontTexture::GetTexture()
{
    return texture;
}

// The cell file holds the count, then per cell its code and four rectangle
// values.
//! codegen: the lookup hit and the load share one return -> FONTTEXTURE.md#fonttextureload
FontTexture* FontTexture::Load(const char* name, const char* path, const char* textureName,
                                                int format, TextureMapManager* manager, TextureContext* textures)
{
    FontTextureNode* node;
    FileStream* stream;
    unsigned int count;
    FontTexture* font;
    unsigned int i;
    TextureMap* texture;

    node = s_loadedFonts.FindFont(name);
    if (node && node->font) {
        font = node->font;
    } else {
        count = 0;
        stream = new(__FILE__, 138) FileStream(g_ResourceManager);
        stream->Open(path, "rb", 0);
        stream->Read(&count, 4, 1);
        font = new(__FILE__, 152) FontTexture(count, name);
        int code = 0;
        float rect[4] = {0, 0, 0, 0};
        for (i = 0; i < count; i++) {
            stream->Read(&code, 4, 1);
            stream->Read(rect, 4, 4);
            font->SetCell(i, new(__FILE__, 166) CharacterCell(code,
                Rectangle2D(rect[g_UnknownGlobal57972c], rect[g_UnknownGlobal568468], rect[g_UnknownGlobal56846c],
                            rect[g_UnknownGlobal568470])));
        }
        texture = TerrainLoadTexture(manager, textureName, format, NULL, 0, 5, 6, textures, 0x80, 0xff00ff, 1, 0);
        if (texture) {
            texture->CreateTextureSurface(1, 0, 0);
            font->SetTexture(texture);
            s_loadedFonts.AddFont(font);
        } else {
            delete font;
            font = NULL;
        }
        delete stream;
    }
    return font;
}
