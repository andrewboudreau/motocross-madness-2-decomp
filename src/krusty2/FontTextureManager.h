// FontTextureManager.h
//
// A singly linked list of fonts, and the cache of the loaded fonts built on
// it.
#ifndef FONT_TEXTURE_MANAGER_H
#define FONT_TEXTURE_MANAGER_H

class FontTexture;

// A node of the list.
struct FontTextureNode {
    FontTextureNode(FontTexture* font) : font(font), next(0) {}

    FontTexture* font;
    FontTextureNode* next;
};

// A singly linked list of fonts.
class FontTextureManager {
public:
    FontTextureManager();
    ~FontTextureManager();                   // deletes every font

    void AddFont(FontTexture* font); // appends
    // Unlinks `font` and deletes it; nothing when it is not listed.
    void DeleteFont(FontTexture* font);
    void DeleteFonts();             // deletes every font
    // The node of the font named `name`, or 0.
    FontTextureNode* FindFont(const char* name);

    FontTextureNode* firstNode;        // first node
    int nodeCount;                            // node count
};

// The cache of the loaded fonts (FontTexture::s_loadedFonts): FontTexture's
// loader looks a font up here before reading it and adds the new one, a
// deleted font unlists itself, TextService's destructor unlists its fonts,
// and the game's shutdown deletes them all.
class LoadedFontTextureManager : public FontTextureManager {
public:
    LoadedFontTextureManager();
};

#endif
