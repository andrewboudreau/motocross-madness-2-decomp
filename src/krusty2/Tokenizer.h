// 0x00515dc0/0x00515df0: a strtok-style splitter, used on the stack (8 bytes,
// no destructor) by gameui.cpp, Parameterblocks.cpp and others. Its bodies
// sit directly before Track.cpp's 0x00515e70 and are reconstructed in
// Track.cpp, by position only. Names are provisional.
#ifndef TOKENIZER_H
#define TOKENIZER_H

class Tokenizer {
public:
    Tokenizer(char* text);
    char* NextToken(const char* delimiters);   // next token

    char* token;        // current token
    char* rest;         // rest of the text, 0 at the end
};

#endif
