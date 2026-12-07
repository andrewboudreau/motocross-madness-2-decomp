// Cube.h
//
// A cube of textures: six faces of up to sixteen textures each, read from a
// stream. The sky draws one around the camera (CubeDraw.h).
#ifndef CUBE_H
#define CUBE_H

#include "BaseObject.h"
#include "MatrixUtil.h"

class TextureMap;
class TextureMapManager;
class ManagedTextureGroup;
class FileStream;
class ColorMapper;
struct TextureContext;  // TextureLoader.h

// Maps the 2-bit field `index` of byte `byteIndex` of `bits` to 512, 64, 128
// or 256 (ControlInterface.h declares it too). Cube uses it as a face
// texture's size.
int DecodeTextureSize(int bits, int index, int byteIndex);

// One face of the cube: its textures, one per cell of a 4 x 4 grid.
struct CubeFace {
    int sizeCodes;                      // 2-bit size codes (DecodeTextureSize)
    unsigned short presentTextures;     // bit j: texture j is present
    unsigned short field_0x06;
    TextureMap* textures[16];           // textures (released by the destructor)
    int field_0x48[16];                 // read when the flags have bit 0
    unsigned short field_0x88[16];      // all ones after Reset; read when the flags have bit 2
    int field_0xa8[16];                 // -1 after Reset
    unsigned short visibleCells;        // bit j: cell j is on screen (MarkVisibleCells)
    unsigned short field_0xea;          // Reset leaves this and visibleCells alone
    int field_0xec;
    int field_0xf0;
    int field_0xf4;
};

class Cube : public BaseObject {
public:
    Cube();
    virtual ~Cube();

    void Reset();                               // resets the header, the vectors and the faces
    // Reads the header from `stream`; releases itself and
    // returns 0 on a short read (or when `a` is nonzero).
    Cube* Load(FileStream* stream, int a, ManagedTextureGroup* group,
                                int baseOffset);
    // Copies whichever of the three vectors are given.
    int SetVectors(const Vector3* newCenter, const Vector3* b, const Vector3* c);
    // Creates texture `index` of face `face` and reads it.
    int LoadTexture(int face, int index, ColorMapper* palette,
                              TextureContext* context);
    // Seeks to the texture data and reads every missing texture.
    int LoadMissingTextures(ColorMapper* palette, TextureContext* context);

    FileStream* textureStream;        // the stream Load read the header from
    int fileFormat;                             // file format (Tgafile.h)
    short headerFlags;                           // bit 1: textures are 0x800-aligned; Load keeps the flags in a local, so this stays 0
    unsigned short field_0x12;
    Vector3 center;                             // world translation (cubedraw.cpp; SkyCube sets it)
    Vector3 field_0x20;
    Vector3 field_0x2c;
    CubeFace faces[6];
    int textureDataOffset;                      // texture data offset in the stream
    int alignmentBase;                          // alignment base
    ManagedTextureGroup* textureGroup;          // Load's group; textures are not managed without one
};

#endif
