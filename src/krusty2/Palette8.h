// Palette8.h
//
// The 8-bit palette of Palette8.cpp.
#ifndef PALETTE8_H
#define PALETTE8_H

#include "BaseObject.h"

class ColorMapper;
class FileStream;
struct IDirectDrawPalette;

// PALETTEENTRY-shaped (red, green, blue, flags); passed to
// GetSystemPaletteEntries and DirectDraw's CreatePalette.
struct PaletteEntry {
    unsigned char red;
    unsigned char green;
    unsigned char blue;
    unsigned char flags;
};

// An 8-bit palette read from a resource stream: the colours, a DirectDraw
// palette made from them and the ColorMapper of the same name.
class Palette8 : public BaseObject {
public:
    explicit Palette8(FileStream* stream);
    virtual ~Palette8();

    // The palette loaded from resource `name`, shared through the resource
    // manager (AddRef on reuse); 0 if there is none.
    static Palette8* LoadShared(const char* name);

    unsigned char rgbEntries[256][3];         // RGB entries from the stream
    PaletteEntry paletteEntries[256];  // the DirectDraw palette's entries
    ColorMapper* colorMapper;                 // the mapper named in the stream
    IDirectDrawPalette* ddPalette;            // from DirectDraw CreatePalette
    int firstEntry;                           // first entry; 10 keeps the system colours
    int entryCount;                           // number of entries
};

#endif
