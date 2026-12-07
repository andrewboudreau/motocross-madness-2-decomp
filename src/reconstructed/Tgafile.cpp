// Tgafile.cpp: the format helpers before its literals (0x00511b54) and the
// TGA readers and writers after them (0x00511d00-0x00512dd0). Names are
// provisional; see Tgafile.h for the format codes.

#include "Tgafile.h"

#include <stdio.h>
#include <string.h>

#include "DebugAlloc.h"
#include "RenderInterfaces.h"
#include "TextureMap.h"

// Bytes per stored pixel of a file format.
int BytesPerPixel(int fileFormat) {
    switch (fileFormat) {
    case 12:
    case 15:
    case 27:
    case 30:
    case 32:
    case 34:
        return 4;
    case 1:
    case 9:
    case 16:
    case 24:
        return 3;
    case 2:
    case 3:
    case 5:
    case 7:
    case 8:
    case 10:
    case 11:
    case 13:
    case 14:
    case 17:
    case 18:
    case 20:
    case 22:
    case 23:
    case 25:
    case 26:
    case 28:
    case 29:
    case 31:
    case 33:
        return 2;
    case 4:
    case 6:
    case 19:
    case 21:
        return 1;
    }
    return 0;
}

// Whether a file format is compressed. Formats 0..34 are all
// listed: retail's table starts at 0 and merges the 0 cases with the
// default.
int IsCompressedFormat(int fileFormat) {
    switch (fileFormat) {
    case 0:
    case 1:
    case 2:
    case 3:
    case 4:
    case 13:
    case 14:
    case 15:
    case 16:
    case 17:
    case 18:
    case 19:
    case 28:
    case 29:
    case 30:
        return 0;
    case 5:
    case 6:
    case 7:
    case 8:
    case 9:
    case 10:
    case 11:
    case 12:
    case 20:
    case 21:
    case 22:
    case 23:
    case 24:
    case 25:
    case 26:
    case 27:
    case 31:
    case 32:
    case 33:
    case 34:
        return 1;
    }
    return 0;
}

// Whether a file format stores mip levels.
int HasMipLevels(int fileFormat) {
    switch (fileFormat) {
    case 0:
    case 1:
    case 2:
    case 3:
    case 4:
    case 5:
    case 6:
    case 7:
    case 8:
    case 9:
    case 10:
    case 11:
    case 12:
    case 13:
    case 14:
    case 15:
    case 31:
    case 32:
        return 0;
    case 16:
    case 17:
    case 18:
    case 19:
    case 20:
    case 21:
    case 22:
    case 23:
    case 24:
    case 25:
    case 26:
    case 27:
    case 28:
    case 29:
    case 30:
    case 33:
    case 34:
        return 1;
    }
    return 0;
}

// The pixel format a file format decodes to.
int DecodedFormat(int fileFormat) {
    switch (fileFormat) {
    case 12:
    case 15:
    case 27:
    case 30:
    case 32:
    case 34:
        return 8888;
    case 1:
    case 9:
    case 16:
    case 24:
        return 888;
    case 2:
    case 5:
    case 7:
    case 17:
    case 20:
    case 22:
        return 555;
    case 3:
    case 8:
    case 18:
    case 23:
        return 565;
    case 10:
    case 13:
    case 25:
    case 28:
    case 31:
    case 33:
        return 1555;
    case 11:
    case 14:
    case 26:
    case 29:
        return 4444;
    case 4:
    case 6:
    case 19:
    case 21:
        return 8;
    }
    return 0;
}

// Bytes per pixel of a pixel format. The 16-bit formats return
// separately; VC6 merges them into the block retail places first.
int PixelFormatBytesPerPixel(int format) {
    switch (format) {
    case 8:
        return 1;
    case 555:
        return 2;
    case 565:
        return 2;
    case 888:
        return 3;
    case 1555:
        return 2;
    case 4444:
        return 2;
    case 8888:
        return 4;
    }
    return 0;
}

// Fills a DirectDraw pixel format (flags 0x40 RGB, 0x41 with
// alpha, 0x60 palettised). 8888 falls into the 24-bit case, so it reports
// 24 bits, and 1555 into 555, as in retail.
void FillPixelFormat(int format, void* pixelFormat) {
    DDPixelFormat* description = (DDPixelFormat*)pixelFormat;
    memset(description, 0, sizeof(*description));
    description->size = sizeof(*description);
    description->flags = 0x40;
    switch (format) {
    case 565:
        description->bitCount = 16;
        description->masks[0] = 0xf800;
        description->masks[1] = 0x7e0;
        description->masks[2] = 0x1f;
        break;
    case 8:
        description->flags = 0x60;
        description->bitCount = 8;
        break;
    case 8888:
        description->flags = 0x41;
        description->masks[3] = 0xff000000;
    case 888:
        description->bitCount = 24;
        description->masks[0] = 0xff0000;
        description->masks[1] = 0xff00;
        description->masks[2] = 0xff;
        break;
    case 4444:
        description->flags = 0x41;
        description->masks[3] = 0xf000;
        description->bitCount = 16;
        description->masks[0] = 0xf00;
        description->masks[1] = 0xf0;
        description->masks[2] = 0xf;
        break;
    case 1555:
        description->flags = 0x41;
        description->masks[3] = 0x8000;
    case 555:
        description->bitCount = 16;
        description->masks[0] = 0x7c00;
        description->masks[1] = 0x3e0;
        description->masks[2] = 0x1f;
        break;
    }
}

// Whether a pixel format is 4444 or 8888.
int IsFormat4444Or8888(int format) {
    if (format != 4444)
        return format == 8888;
    return 1;
}

// The pixel format a DirectDraw pixel format describes: 555 or
// 565 by green mask, 24-bit, 8888 for 32 bits, palettised otherwise. Other
// 16-bit masks leave `format` unset (retail returns the argument's slot).
int FormatFromPixelFormat(DDPixelFormat* pixelFormat) {
    int format;
    if (pixelFormat->bitCount == 16) {
        if (pixelFormat->masks[1] == 0x3e0)
            format = 555;
        else if (pixelFormat->masks[1] == 0x7e0)
            format = 565;
    } else if (pixelFormat->bitCount == 24) {
        format = 888;
    } else {
        format = pixelFormat->bitCount == 32 ? 8888 : 8;
    }
    return format;
}

// Reads the header field by field. Only 16, 24 and 32-bit
// files of image type 2 (raw) or 10 (run-length) are accepted.
TgaFile* ReadTgaHeader(FileStream* stream, TgaFile* file, int offset) {
    if (!file) {
        file = (TgaFile*)DebugMalloc(sizeof(TgaFile), __FILE__, 354);
        if (!file)
            return 0;
        file->bits = 0;
        file->bitsSize = 0;
        file->flipRow = 0;
        file->flipRowSize = 0;
    }
    file->name[0] = 0;
    if (offset == 0) {
        if (stream->innerStream)
            stream->Seek(stream->sliceOffset, 0, 0);
    } else if (offset > 0) {
        stream->Seek(offset, 0, 1);
    }
    if (stream->Read(&file->idLength, 1, 1) != 1 ||
        stream->Read(&file->colorMapType, 1, 1) != 1 ||
        stream->Read(&file->imageType, 1, 1) != 1 ||
        stream->Read(&file->colorMapStart, 2, 1) != 1 ||
        stream->Read(&file->colorMapLength, 2, 1) != 1 ||
        stream->Read(&file->colorMapDepth, 1, 1) != 1 ||
        stream->Read(&file->x, 2, 1) != 1 || stream->Read(&file->y, 2, 1) != 1 ||
        stream->Read(&file->width, 2, 1) != 1 ||
        stream->Read(&file->height, 2, 1) != 1 ||
        stream->Read(&file->bitsPerPixel, 1, 1) != 1 ||
        stream->Read(&file->descriptor, 1, 1) != 1)
        goto failed;
    if ((file->bitsPerPixel == 16 || file->bitsPerPixel == 24 || file->bitsPerPixel == 32) &&
        (file->imageType == 2 || file->imageType == 10))
        return file;
failed:
    if (file) {
        if (file->bits)
            DebugFree(file->bits, __FILE__, 421);
        DebugFree(file, __FILE__, 422);
    }
    return 0;
}

// Opens `path` "rb" in a new stream (Tgafile.cpp line 494) and
// reads its header; 0 when it cannot be opened.
TgaFile* OpenAndReadHeader(const char* path, TgaFile* file, int resources) {
    FileStream* stream =
        new(__FILE__, 494) FileStream((ResourceManager*)resources);
    if (!stream->Open(path, "rb", 0)) {
        delete stream;
        return 0;
    }
    file = ReadTgaHeader(stream, file, 0);
    delete stream;
    return file;
}

// Reads the header and then the pixels for its depth; frees
// the file when the pixels cannot be read.
TgaFile* ReadWholeFile(FileStream* stream, TgaFile* file, int offset) {
    file = ReadTgaHeader(stream, file, offset);
    if (!file)
        return 0;
    if (file->bitsPerPixel == 24) {
        if (!ReadTgaPixels24(file, stream))
            goto failed;
    } else if (file->bitsPerPixel == 32) {
        if (!ReadTgaPixels32(file, stream))
            goto failed;
    } else if (!ReadTgaPixels16(file, stream)) {
        goto failed;
    }
    strcpy(file->name, "");
    return file;
failed:
    if (file->bits)
        DebugFree(file->bits, __FILE__, 553);
    DebugFree(file, __FILE__, 554);
    return 0;
}

// Swaps two bytes (red and blue). Retail's load order needs the reference
// form.
static inline void SwapBytes(unsigned char& a, unsigned char& b) {
    unsigned char swap = a;
    a = b;
    b = swap;
}

// Reads 24-bit pixels, raw (image type 2) or run-length coded,
// swapping red and blue, then flips bottom-up images through the scratch
// row and marks them top-down.
int ReadTgaPixels24(TgaFile* file, FileStream* stream) {
    int count = file->height * file->width;
    unsigned int size = count * 3;
    if (size > file->bitsSize) {
        if (file->bits)
            DebugFree(file->bits, __FILE__, 40);
        file->bits = 0;
        file->bitsSize = 0;
    }
    if (!file->bits) {
        file->bits = DebugMalloc(size, __FILE__, 49);
        if (!file->bits)
            return 0;
        file->bitsSize = size;
    }
    RgbPixel* pixel = (RgbPixel*)file->bits;
    RgbPixel* end = (RgbPixel*)((unsigned char*)pixel + size);
    if (file->imageType == 2) {
        if (stream->Read(pixel, 3, count) != count)
            return 0;
        for (int i = 0; i < count; i++, pixel++)
            SwapBytes(pixel->red, pixel->blue);
    } else {
        RgbPixel color;
        while (pixel < end) {
            int packet = stream->ReadByte();
            if (packet & 0x80) {
                packet &= 0x7f;
                if (stream->Read(&color, 3, 1) != 1)
                    return 0;
                SwapBytes(color.red, color.blue);
                do
                    *pixel++ = color;
                while (packet--);
            } else {
                packet++;
                if (stream->Read(pixel, 3, packet) != packet)
                    return 0;
                for (int i = 0; i < packet; i++)
                    SwapBytes(pixel[i].red, pixel[i].blue);
                pixel += packet;
            }
        }
    }
    if (!(file->descriptor & 0x20)) {
        unsigned char* top = (unsigned char*)file->bits;
        unsigned char* bottom = top + (file->height - 1) * file->width * 3;
        if (file->flipRow && file->flipRowSize < (unsigned int)(file->width * 3)) {
            DebugFree(file->flipRow, __FILE__, 101);
            file->flipRowSize = 0;
            file->flipRow = 0;
        }
        if (!file->flipRow) {
            file->flipRow = DebugMalloc(file->width * 3, __FILE__, 106);
            if (!file->flipRow)
                return 0;
            file->flipRowSize = file->width * 3;
        }
        void* row = file->flipRow;
        for (int i = 0; i < file->height / 2; i++) {
            memcpy(row, top, file->width * 3);
            memcpy(top, bottom, file->width * 3);
            memcpy(bottom, row, file->width * 3);
            bottom -= file->width * 3;
            top += file->width * 3;
        }
        file->descriptor |= 0x20;
    }
    return 1;
}

// Reads 32-bit pixels like 0x00511e80; literal run-length
// pixels are read one at a time.
int ReadTgaPixels32(TgaFile* file, FileStream* stream) {
    int count = file->height * file->width;
    unsigned int size = count * 4;
    if (size > file->bitsSize) {
        if (file->bits)
            DebugFree(file->bits, __FILE__, 142);
        file->bits = 0;
        file->bitsSize = 0;
    }
    if (!file->bits) {
        file->bits = DebugMalloc(size, __FILE__, 151);
        if (!file->bits)
            return 0;
        file->bitsSize = size;
    }
    RgbaPixel* pixel = (RgbaPixel*)file->bits;
    RgbaPixel* end = (RgbaPixel*)((unsigned char*)pixel + size);
    if (file->imageType == 2) {
        if (stream->Read(pixel, 4, count) != count)
            return 0;
        for (int i = 0; i < count; i++, pixel++)
            SwapBytes(pixel->red, pixel->blue);
    } else {
        RgbaPixel color;
        while (pixel < end) {
            int packet = stream->ReadByte();
            if (packet & 0x80) {
                packet &= 0x7f;
                if (stream->Read(&color, 4, 1) != 1)
                    return 0;
                SwapBytes(color.red, color.blue);
                do
                    *pixel++ = color;
                while (packet--);
            } else {
                packet++;
                do {
                    if (stream->Read(pixel, 4, 1) != 1)
                        return 0;
                    unsigned char red = pixel->red;
                    pixel->red = pixel->blue;
                    pixel->blue = red;
                    pixel++;
                } while (--packet);
            }
        }
    }
    if (!(file->descriptor & 0x20)) {
        unsigned char* top = (unsigned char*)file->bits;
        unsigned char* bottom = top + (file->height - 1) * file->width * 4;
        if (file->flipRow && file->flipRowSize < (unsigned int)(file->width * 4)) {
            DebugFree(file->flipRow, __FILE__, 203);
            file->flipRowSize = 0;
            file->flipRow = 0;
        }
        if (!file->flipRow) {
            file->flipRow = DebugMalloc(file->width * 4, __FILE__, 208);
            if (!file->flipRow)
                return 0;
            file->flipRowSize = file->width * 4;
        }
        void* row = file->flipRow;
        for (int i = 0; i < file->height / 2; i++) {
            memcpy(row, top, file->width * 4);
            memcpy(top, bottom, file->width * 4);
            memcpy(bottom, row, file->width * 4);
            bottom -= file->width * 4;
            top += file->width * 4;
        }
        file->descriptor |= 0x20;
    }
    return 1;
}

// Reads 16-bit pixels like 0x00511e80, without the colour
// swap; raw images are read row by row.
int ReadTgaPixels16(TgaFile* file, FileStream* stream) {
    int count = file->height * file->width;
    unsigned int size = count * 2;
    if (size > file->bitsSize) {
        if (file->bits)
            DebugFree(file->bits, __FILE__, 252);
        file->bits = 0;
        file->bitsSize = 0;
    }
    if (!file->bits) {
        file->bits = DebugMalloc(size, __FILE__, 261);
        if (!file->bits)
            return 0;
        file->bitsSize = size;
    }
    unsigned short* pixel = (unsigned short*)file->bits;
    unsigned short* end = pixel + count;
    if (file->imageType == 2) {
        for (int row = 0; row < file->height; row++) {
            if (stream->Read(pixel, 2, file->width) != file->width)
                return 0;
            pixel += file->width;
        }
    } else {
        unsigned short color;
        while (pixel < end) {
            int packet = stream->ReadByte();
            if (packet & 0x80) {
                packet &= 0x7f;
                if (stream->Read(&color, 2, 1) != 1)
                    return 0;
                do
                    *pixel++ = color;
                while (packet--);
            } else {
                packet++;
                if (stream->Read(pixel, 2, packet) != packet)
                    return 0;
                pixel += packet;
            }
        }
    }
    if (!(file->descriptor & 0x20)) {
        unsigned char* top = (unsigned char*)file->bits;
        unsigned char* bottom = top + (file->height - 1) * file->width * 2;
        if (file->flipRow && file->flipRowSize < (unsigned int)(file->width * 2)) {
            DebugFree(file->flipRow, __FILE__, 311);
            file->flipRowSize = 0;
            file->flipRow = 0;
        }
        if (!file->flipRow) {
            file->flipRow = DebugMalloc(file->width * 2, __FILE__, 316);
            if (!file->flipRow)
                return 0;
            file->flipRowSize = file->width * 2;
        }
        void* row = file->flipRow;
        for (int i = 0; i < file->height / 2; i++) {
            memcpy(row, top, file->width * 2);
            memcpy(top, bottom, file->width * 2);
            memcpy(bottom, row, file->width * 2);
            bottom -= file->width * 2;
            top += file->width * 2;
        }
        file->descriptor |= 0x20;
    }
    return 1;
}

// Opens `path` "rb" in a new stream (line 567), reads the header
// and the pixels for its depth and names the file after the path; frees the
// file when the pixels cannot be read. Each failure deletes the stream on
// its own path.
TgaFile* LoadFile(const char* path, TgaFile* file, int resources) {
    FileStream* stream =
        new(__FILE__, 567) FileStream((ResourceManager*)resources);
    if (!stream->Open(path, "rb", 0)) {
        delete stream;
        return 0;
    }
    file = ReadTgaHeader(stream, file, 0);
    if (!file) {
        delete stream;
        return 0;
    }
    if (file->bitsPerPixel == 24) {
        if (!ReadTgaPixels24(file, stream))
            goto failed;
    } else if (file->bitsPerPixel == 32) {
        if (!ReadTgaPixels32(file, stream))
            goto failed;
    } else if (!ReadTgaPixels16(file, stream)) {
        goto failed;
    }
    strcpy(file->name, path);
    delete stream;
    return file;
failed:
    if (file->bits)
        DebugFree(file->bits, __FILE__, 608);
    DebugFree(file, __FILE__, 609);
    delete stream;
    return 0;
}

// Writes 24-bit `bits` to the TGA file `path`.
int WriteTga24(void* bits, int width, int height, unsigned int stride, const char* path, int descriptor) {
    TgaFile file;
    FillTgaHeader24(&file, bits, width, height);
    strcpy(file.name, path);
    return WriteTga(&file, stride, 0, descriptor);
}

// Fills a 24-bit uncompressed true-colour header for `bits`.
void FillTgaHeader24(TgaFile* file, void* bits, int width, int height) {
    file->idLength = 0;
    file->colorMapType = 0;
    file->imageType = 2;
    file->colorMapStart = 0;
    file->colorMapLength = 0;
    file->colorMapDepth = 0;
    file->x = 0;
    file->y = 0;
    file->width = width;
    file->height = height;
    file->bitsPerPixel = 24;
    file->descriptor = 0;
    file->bits = bits;
}

// Writes 32-bit `bits` to the TGA file `path`.
int WriteTga32(void* bits, int width, int height, unsigned int stride, const char* path, int descriptor) {
    TgaFile file;
    FillTgaHeader32(&file, bits, width, height);
    strcpy(file.name, path);
    return WriteTga(&file, stride, 0, descriptor);
}

// Fills a 32-bit uncompressed true-colour header for `bits`.
void FillTgaHeader32(TgaFile* file, void* bits, int width, int height) {
    file->idLength = 0;
    file->colorMapType = 0;
    file->imageType = 2;
    file->colorMapStart = 0;
    file->colorMapLength = 0;
    file->colorMapDepth = 0;
    file->x = 0;
    file->y = 0;
    file->width = width;
    file->height = height;
    file->bitsPerPixel = 32;
    file->descriptor = 0;
    file->bits = bits;
}

// Writes 16-bit `bits` to the TGA file `path`.
int WriteTga16(void* bits, int width, int height, unsigned int stride, int greenMask, const char* path,
                          int descriptor) {
    TgaFile file;
    FillTgaHeader16(&file, bits, width, height);
    strcpy(file.name, path);
    return WriteTga(&file, stride, greenMask, descriptor);
}

// Fills a 16-bit uncompressed true-colour header for `bits`.
void FillTgaHeader16(TgaFile* file, void* bits, int width, int height) {
    file->idLength = 0;
    file->colorMapType = 0;
    file->imageType = 2;
    file->colorMapStart = 0;
    file->colorMapLength = 0;
    file->colorMapDepth = 0;
    file->x = 0;
    file->y = 0;
    file->width = width;
    file->height = height;
    file->bitsPerPixel = 16;
    file->descriptor = 0;
    file->bits = bits;
}

// Writes `file` to file->name: the header field by field, then
// the rows. 24-bit pixels go one by one with red and blue swapped; 32-bit
// pixels are swapped in place and written in blocks; 16-bit rows go as
// they are for 555 and pixel by pixel as 555 for 565. The 16-bit failures
// return without closing the file, as in retail.
// The depths are one if / else if / else sharing the final close and
// `return 1`: retail's empty-image guards all jump to that block
// (0x00512d9d), which VC6 copies after the other loops. The stride
// argument becomes the row pitch in pixels (retail keeps the 32-bit pitch
// in the stride slot).
// Not exact (570 of 1074 bytes in place, 1073 compiled: VC6 gives the 24-bit
// and 565 column counters ebx and reloads `file` from its slot, where retail
// keeps `file` in ebx and the counters in memory, so the dead argument
// slots differ; docs/TGAFILE.md).
int WriteTga(TgaFile* file, unsigned int stride, int greenMask, int descriptor) {
    int row;
    int column;
    FILE* stream = fopen(file->name, "wb");
    if (!stream)
        return 0;
    file->descriptor = descriptor;
    file->imageType = 2;
    if (fwrite(&file->idLength, 1, 1, stream) != 1 || fwrite(&file->colorMapType, 1, 1, stream) != 1 ||
        fwrite(&file->imageType, 1, 1, stream) != 1 || fwrite(&file->colorMapStart, 2, 1, stream) != 1 ||
        fwrite(&file->colorMapLength, 2, 1, stream) != 1 || fwrite(&file->colorMapDepth, 1, 1, stream) != 1 ||
        fwrite(&file->x, 2, 1, stream) != 1 || fwrite(&file->y, 2, 1, stream) != 1 ||
        fwrite(&file->width, 2, 1, stream) != 1 || fwrite(&file->height, 2, 1, stream) != 1 ||
        fwrite(&file->bitsPerPixel, 1, 1, stream) != 1 || fwrite(&file->descriptor, 1, 1, stream) != 1)
        goto failed;
    if (file->bitsPerPixel == 24) {
        stride = (stride ? stride : file->width * 3) / 3;
        for (row = 0; row < file->height; row++) {
            RgbPixel* source = (RgbPixel*)file->bits + row * stride;
            for (column = 0; column < file->width; column++, source++) {
                RgbPixel pixel = *source;
                unsigned char red = pixel.red;
                pixel.red = pixel.blue;
                pixel.blue = red;
                if (fwrite(&pixel, 3, 1, stream) != 1)
                    goto failed;
            }
        }
    } else if (file->bitsPerPixel == 32) {
        stride = (stride ? stride : file->width * 4) / 4;
        for (row = 0; row < file->height; row++) {
            RgbaPixel* pixel = (RgbaPixel*)file->bits + row * stride;
            for (column = 0; column < file->width; column++, pixel++) {
                RgbaPixel swapped = *pixel;
                unsigned char red = swapped.red;
                swapped.red = swapped.blue;
                swapped.blue = red;
                *pixel = swapped;
            }
        }
        int count = file->height * file->width;
        int block = file->width * stride;
        RgbaPixel* pixels = (RgbaPixel*)file->bits;
        for (int written = 0; written < count; written += block) {
            if ((int)fwrite(pixels, 4, block, stream) != block)
                goto failed;
            pixels += block;
        }
    } else {
        stride = (stride ? stride : file->width * 2) / 2;
        if (greenMask == 0x3e0) {
            for (row = 0; row < file->height; row++) {
                if ((int)fwrite((unsigned short*)file->bits + row * stride, 2, file->width, stream) != file->width)
                    return 0;
            }
        } else {
            for (row = 0; row < file->height; row++) {
                unsigned short* source = (unsigned short*)file->bits + row * stride;
                for (column = 0; column < file->width; column++, source++) {
                    int pixel = (*source >> 1) & 0x7fe0 | *source & 0x1f;
                    if (fwrite(&pixel, 2, 1, stream) != 1)
                        return 0;
                }
            }
        }
    }
    fclose(stream);
    return 1;
failed:
    fclose(stream);
    return 0;
}

// Frees a loaded file, its pixels and +0x120.
void FreeFile(TgaFile* file) {
    if (file) {
        if (file->bits)
            DebugFree(file->bits, __FILE__, 865);
        if (file->flipRow)
            DebugFree(file->flipRow, __FILE__, 866);
        DebugFree(file, __FILE__, 867);
    }
}
