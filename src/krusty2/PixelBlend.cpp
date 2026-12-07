// PixelBlend.cpp
//
// The pixel helpers of TextService.cpp's font drawing, which TextService.h
// declares: blends of a font texel over a destination texel in 4444, 1555
// and 32 bits, and the packing of a colour for a texture format. A blend
// computes dest = texel*t + dest*(1-t) per channel, in place over the
// destination's channels, where t is the texel's alpha; a nonzero `color`
// replaces the texel's colour channels (keeping its alpha).
#include "TextService.h"

static const float kInv15  = 1.0f / 15.0f;
static const float kInv255 = 1.0f / 255.0f;

// ARGB4444 blend.
unsigned short BlendFontTexel4444(unsigned short texel, unsigned short dest, unsigned short color)
{
    unsigned char A[4], B[4];
    A[0] = (unsigned char)((texel >> 12) & 0xf); A[1] = (unsigned char)((texel >> 8) & 0xf);
    A[2] = (unsigned char)((texel >> 4) & 0xf);  A[3] = (unsigned char)(texel & 0xf);
    B[0] = (unsigned char)((dest >> 12) & 0xf);  B[1] = (unsigned char)((dest >> 8) & 0xf);
    B[2] = (unsigned char)((dest >> 4) & 0xf);   B[3] = (unsigned char)(dest & 0xf);
    float t = A[0] * kInv15;
    if (color) {
        A[1] = (unsigned char)((color >> 8) & 0xf);
        A[2] = (unsigned char)((color >> 4) & 0xf);
        A[3] = (unsigned char)(color & 0xf);
    }
    for (unsigned int i = 0; i < 4; i++)
        B[i] = (unsigned char)(A[i] * t + B[i] * (1.0f - t));
    return (unsigned short)((((((B[0] << 4) | B[1]) << 4) | B[2]) << 4) | B[3]);
}

// ARGB1555 blend (1-bit alpha, used unscaled; 5-bit colour channels).
unsigned short BlendFontTexel1555(unsigned short texel, unsigned short dest, unsigned short color)
{
    unsigned char A[4], B[4];
    A[0] = (unsigned char)((texel >> 15) & 1);    A[1] = (unsigned char)((texel >> 10) & 0x1f);
    A[2] = (unsigned char)((texel >> 5) & 0x1f);  A[3] = (unsigned char)(texel & 0x1f);
    B[0] = (unsigned char)((dest >> 15) & 1);     B[1] = (unsigned char)((dest >> 10) & 0x1f);
    B[2] = (unsigned char)((dest >> 5) & 0x1f);   B[3] = (unsigned char)(dest & 0x1f);
    float t = (float)A[0];
    if (color) {
        A[1] = (unsigned char)((color >> 10) & 0x1f);
        A[2] = (unsigned char)((color >> 5) & 0x1f);
        A[3] = (unsigned char)(color & 0x1f);
    }
    for (unsigned int i = 0; i < 4; i++)
        B[i] = (unsigned char)(A[i] * t + B[i] * (1.0f - t));
    return (unsigned short)((((((B[0] << 5) | B[1]) << 5) | B[2]) << 5) | B[3]);
}

// ARGB8888 blend.
unsigned int BlendFontTexel32(unsigned int texel, unsigned int dest, unsigned int color)
{
    unsigned char A[4], B[4];
    A[0] = (unsigned char)(texel >> 24); A[1] = (unsigned char)(texel >> 16);
    A[2] = (unsigned char)(texel >> 8);  A[3] = (unsigned char)texel;
    B[0] = (unsigned char)(dest >> 24);  B[1] = (unsigned char)(dest >> 16);
    B[2] = (unsigned char)(dest >> 8);   B[3] = (unsigned char)dest;
    float t = A[0] * kInv255;
    if (color) {
        A[1] = (unsigned char)(color >> 16);
        A[2] = (unsigned char)(color >> 8);
        A[3] = (unsigned char)color;
    }
    for (unsigned int i = 0; i < 4; i++)
        B[i] = (unsigned char)(A[i] * t + B[i] * (1.0f - t));
    return (((((unsigned int)B[0] << 8) | B[1]) << 8) | B[2]) << 8 | B[3];
}

// Pack an ARGB8888 colour for a surface format (0x115c = 4444, 0x613 = 1555);
// any other format gives 0.
//! codegen: a 16-bit result, and alpha, red and green in one array -> PIXELBLEND.md#convertcolortoformat
unsigned short ConvertColorToFormat(unsigned int color, int format)
{
    unsigned char c[3];
    c[0] = (unsigned char)(color >> 24);
    c[1] = (unsigned char)(color >> 16);
    c[2] = (unsigned char)(color >> 8);
    unsigned char b = (unsigned char)color;
    if (format == 0x115c) {
        unsigned int A = (unsigned char)(c[0] * kInv255 * 15.0f);
        unsigned int R = (unsigned char)(c[1] * kInv255 * 15.0f);
        unsigned int G = (unsigned char)(c[2] * kInv255 * 15.0f);
        unsigned int B = (unsigned char)(b * kInv255 * 15.0f);
        return (unsigned short)((((((A << 4) | R) << 4) | G) << 4) | B);
    }
    if (format == 0x613) {
        unsigned int R = (unsigned char)(c[1] * kInv255 * 31.0f);
        unsigned char A = c[0] > 0x7f;
        unsigned int G = (unsigned char)(c[2] * kInv255 * 31.0f);
        unsigned int B = (unsigned char)(b * kInv255 * 31.0f);
        return (unsigned short)((((((A << 5) | R) << 5) | G) << 5) | B);
    }
    return 0;
}
