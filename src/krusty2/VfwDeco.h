// VfwDeco.h
//
// The Video for Windows decompressor of vfwdeco.cpp, which PCTextureMap
// holds.
#ifndef VFW_DECO_H
#define VFW_DECO_H

struct HIC__;                                 // vfw.h's HIC handle type

class VfwDecompressor {
public:
    ~VfwDecompressor();

    void* field_0x00;                         // debug-allocated buffer
    unsigned char field_0x04[0x10 - 0x04];
    void* field_0x10;                         // debug-allocated buffer
    void* field_0x14;                         // debug-allocated buffer
    HIC__* compressor;                        // HIC (MSVFW32 compressor handle)
};

#endif
