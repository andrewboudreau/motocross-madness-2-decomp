// Tokenizer.h
//
// A strtok-style splitter that callers keep on the stack: each NextToken
// returns the text up to the next delimiter.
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
