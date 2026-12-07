// Quantize.h
//
// The colour mapper of Quantize.cpp: a palette with lookup tables from 555
// and 565 colours.
#ifndef QUANTIZE_H
#define QUANTIZE_H

#include "BaseObject.h"

class FileStream;

// A 256-colour palette loaded from a resource stream, with lookup tables
// from 555 and 565 colours to its entries; a texture's colorMapper holds
// one and the Pixtrans converters take it.
class ColorMapper : public BaseObject {
public:
    explicit ColorMapper(FileStream* stream);
    virtual ~ColorMapper();

    // The mapper loaded from resource `name`, shared through the resource
    // manager (AddRef on reuse); 0 if there is none.
    static ColorMapper* LoadShared(const char* name);

    void Build16BitTables();                             // builds the 16-bit tables
    unsigned char* GetColors();              // &entries
    unsigned char* GetIndexFrom555();              // &indexFrom555
    unsigned char* GetIndexFrom565();              // &indexFrom565

    int firstIndex;                     // first palette index used
    int entryCount;                     // number of palette entries
    unsigned char entries[256][3];      // RGB entries
    unsigned short entries555[256];     // entries as 555
    unsigned short entries565[256];     // entries as 565
    unsigned char indexFrom555[0x8000]; // 555 colour -> palette index
    unsigned char indexFrom565[0x10000]; // 565 colour -> palette index
    unsigned char field_0x18710[0x400];  // part of the allocation; not touched here
};

#endif
