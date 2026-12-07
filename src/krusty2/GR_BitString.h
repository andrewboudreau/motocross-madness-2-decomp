// GR_BitString.h
//
// A string of bits kept big-endian in 32-bit words, over a buffer it may or
// may not own, and the sequential bit reader the LZW decoder uses.
#ifndef GR_BIT_STRING_H
#define GR_BIT_STRING_H

// The base: only its four virtual functions are known.
class GR_PixelString {
public:
    virtual void Reverse();
    virtual void ReverseBytes(int* value);
    virtual void Shift(int value);
    virtual void Invert();
};

class GR_BitString : public GR_PixelString {
public:
    // Wraps `bits` bits at `buffer`; byte-swaps the first word
    // into the reader's globals.
    GR_BitString(const void* buffer, int bits, int flag);
    virtual ~GR_BitString();
    // Reverses the bit order, then drops the padding.
    virtual void Reverse();
    // Reverses the bytes and their bits; *value
    // receives minus the padding bits (0..7) now at the front.
    virtual void ReverseBytes(int* value);
    // Shifts toward the front (value < 0) or the back.
    virtual void Shift(int value);
    // Inverts every 32-bit word.
    virtual void Invert();
    // Shift by `count` bits toward the front / the back: whole words first,
    // then ShiftBitsTowardFront / ShiftBitsTowardBack for the rest.
    void ShiftTowardFront(int count);
    void ShiftTowardBack(int count);
    void ShiftBitsTowardFront(int count);           // count < 32
    void ShiftBitsTowardBack(int count);            // count < 32
    // Reads the next `count` bits, most significant first.
    unsigned int ReadBits(int count);

    int bitCount;                                   // the length in bits
    void* data;                                     // the words
    void* field_0x0c;                               // a read cursor: the buffer (constructor)
    unsigned char field_0x10;                       // a mask byte: 0x80 (constructor)
    int field_0x14;                                 // bits consumed in the current word: 0 (constructor)
    int fillWord;                                   // 0 or -1 (the constructor's flag): shifted in by the shifts
    int borrowedBuffer;                             // 1: the buffer is not ours; the destructor frees data when 0
};

#endif
