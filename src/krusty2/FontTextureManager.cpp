// FontTextureManager.cpp
//
// The list of fonts that holds the loaded ones.
#include <string.h>

#include "FontTextureManager.h"

#include "DebugAlloc.h"
#include "FontTexture.h"

LoadedFontTextureManager::LoadedFontTextureManager()
{
}

FontTextureManager::FontTextureManager()
{
    firstNode = NULL;
    nodeCount = 0;
}

FontTextureManager::~FontTextureManager()
{
    DeleteFonts();
}

void FontTextureManager::AddFont(FontTexture* font)
{
    FontTextureNode* last = NULL;
    FontTextureNode* node;

    for (node = firstNode; node; node = node->next)
        last = node;
    if (!last)
        firstNode = new(__FILE__, 25) FontTextureNode(font);
    else
        last->next = new(__FILE__, 29) FontTextureNode(font);
    nodeCount++;
}

// Unlinks and frees the node holding `font`, then deletes the font.
//! codegen: each branch of the unlink ends in its own `delete node` -> FONTTEXTURE.md#fonttexturemanagerdeletefont
void FontTextureManager::DeleteFont(FontTexture* font)
{
    FontTextureNode* previous = NULL;
    FontTextureNode* node;

    for (node = firstNode; node; node = node->next) {
        if (font == node->font) {
            if (!previous) {
                firstNode = node->next;
                delete node;
            } else {
                previous->next = node->next;
                delete node;
            }
            FontTexture::Destroy(font);
            nodeCount--;
            return;
        }
        previous = node;
    }
}

void FontTextureManager::DeleteFonts()
{
    FontTextureNode* node;

    while ((node = firstNode) != NULL) {
        firstNode = node->next;
        FontTexture::Destroy(node->font);
        delete node;
        nodeCount--;
    }
}

// The node whose font is named `name`, or 0.
//! codegen: `while (1)` with breaks keeps the end test at the top -> FONTTEXTURE.md#fonttexturemanagerfindfont
FontTextureNode* FontTextureManager::FindFont(const char* name)
{
    FontTextureNode* node = firstNode;

    while (1) {
        if (!node)
            break;
        if (strcmp(name, node->font->GetFontName()) == 0)
            break;
        node = node->next;
    }
    return node;
}
