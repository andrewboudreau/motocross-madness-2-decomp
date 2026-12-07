// vfwdeco.cpp
//
// The Video for Windows decompressor that PCTextureMap holds. Only its
// destructor is in the game.
#include "VfwDeco.h"

#include <windows.h>
#include <vfw.h>

#include "DebugAlloc.h"

// Closes the compressor and ends its decompression, then frees the three
// buffers.
//! retail-quirk: the decompression is ended on the closed handle -> VFWDECO.md#destructor
VfwDecompressor::~VfwDecompressor()
{
    if (compressor) {
        ICClose(compressor);
        ICDecompressExEnd(compressor);
    }
    if (field_0x00)
        DebugFree(field_0x00, __FILE__, 178);
    if (field_0x10)
        DebugFree(field_0x10, __FILE__, 179);
    if (field_0x14)
        DebugFree(field_0x14, __FILE__, 180);
}
