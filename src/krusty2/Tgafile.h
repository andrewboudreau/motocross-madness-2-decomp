// Tgafile.h
//
// The texture file and pixel format helpers, and the TGA file reader and
// writers of Tgafile.cpp.
#ifndef TGAFILE_H
#define TGAFILE_H

struct DDPixelFormat;

// File formats are the texture loader's codes 1..34; pixel formats are
// the engine's 8 (palettised), 555, 565, 888 (24-bit), 1555, 4444 and
// 8888.

// Bytes per stored pixel of a file format (0 when unknown).
int BytesPerPixel(int fileFormat);

// Whether a file format is compressed.
int IsCompressedFormat(int fileFormat);

// Whether a file format stores mip levels.
int HasMipLevels(int fileFormat);

// The pixel format a file format decodes to.
int DecodedFormat(int fileFormat);

// Bytes per pixel of a pixel format.
int PixelFormatBytesPerPixel(int format);

// Fills a DirectDraw pixel format for a pixel format.
void FillPixelFormat(int format, void* pixelFormat);

// Whether a pixel format is 4444 or 8888.
int IsFormat4444Or8888(int format);

// The pixel format a DirectDraw pixel format describes.
int FormatFromPixelFormat(DDPixelFormat* pixelFormat);

// A TGA file being read or written: the header fields (unpacked; WriteTga
// writes them one by one), the pixels and the file name.
struct TgaFile {
    unsigned char idLength;
    unsigned char colorMapType;
    unsigned char imageType;                  // 2: uncompressed true colour
    unsigned char pad_0x03;
    unsigned short colorMapStart;
    unsigned short colorMapLength;
    unsigned char colorMapDepth;
    unsigned char pad_0x09;
    unsigned short x;
    unsigned short y;
    short width;
    short height;
    unsigned char bitsPerPixel;
    unsigned char descriptor;                 // 32: top-left origin
    void* bits;
    unsigned int bitsSize;                    // size of `bits`
    char name[0x104];
    void* flipRow;                            // scratch row for flipping
    unsigned int flipRowSize;                 // its size
};

// Writes `file` with descriptor byte `descriptor`; rows lie
// `stride` bytes apart (0: packed). 16-bit pixels are 555 when `greenMask`
// is 0x3e0, else 565.
int WriteTga(TgaFile* file, unsigned int stride, int greenMask, unsigned char descriptor);

class FileStream;

// Reads a header from `stream` (after seeking by `offset`) into
// `file`, or a new TgaFile when it is 0; frees the file on failure.
TgaFile* ReadTgaHeader(FileStream* stream, TgaFile* file, int offset);

// Pixel readers for a loaded header (24-bit, 32-bit, 16-bit); 0 on failure.
int ReadTgaPixels24(TgaFile* file, FileStream* stream);
int ReadTgaPixels32(TgaFile* file, FileStream* stream);
int ReadTgaPixels16(TgaFile* file, FileStream* stream);

// Opens `path` and reads its header with ReadTgaHeader.
TgaFile* OpenAndReadHeader(const char* path, TgaFile* file, int resources);

// Reads a whole file from `stream`; 0 on failure.
TgaFile* ReadWholeFile(FileStream* stream, TgaFile* file, int offset);

// Loads the whole file at `path`, named after it; 0 on failure.
TgaFile* LoadFile(const char* path, TgaFile* file, int resources);

// Frees a loaded file.
void FreeFile(TgaFile* file);

// Writers: fill a 24-bit, 32-bit or 16-bit header for `bits`, name it
// `path` and write it.
int WriteTga24(void* bits, int width, int height, unsigned int stride, const char* path, int descriptor);
void FillTgaHeader24(TgaFile* file, void* bits, int width, int height);
int WriteTga32(void* bits, int width, int height, unsigned int stride, const char* path, int descriptor);
void FillTgaHeader32(TgaFile* file, void* bits, int width, int height);
int WriteTga16(void* bits, int width, int height, unsigned int stride, int greenMask, const char* path,
                          int descriptor);
void FillTgaHeader16(TgaFile* file, void* bits, int width, int height);

#endif
