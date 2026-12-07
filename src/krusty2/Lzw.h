// Lzw.h
//
// The variable-width LZW decoder of Lzw.cpp. It follows the LZW15V scheme:
// 15-bit codes, a 35023-entry table in 256-entry banks, codes 256, 257 and
// 258 for end of stream, wider codes and a dictionary flush, and new strings
// from 259.
#ifndef LZW_H
#define LZW_H

// Decodes the LZW stream at `input` into `output`. `size` sets
// the bit reader's limit (size * 8 bits); callers pass the decoded size.
// The stream starts with a 32-bit word the decoder skips.
void ExpandLzw(unsigned char* output, const void* input, int size);

#endif
