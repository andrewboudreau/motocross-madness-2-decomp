// Parser.h
//
// Reads `<Tag>value</Tag>` pairs from a text buffer into a linked list and
// looks them up by tag; the lobby code queries keys such as "EventTypeIndex".
#ifndef PARSER_H
#define PARSER_H

#include <windows.h>

// One tag/value pair.
class ParserNode {
public:
    ParserNode(const char* key, const char* value);
    ~ParserNode();
    BOOL MatchesKey(const char* key);                      // case-insensitive tag match
    void Clear();                                          // clears the node

    char tagText[0x200];
    char valueText[0x200];
    ParserNode* next;
};

// The list of pairs, by its head.
class ParserList {
public:
    ParserList();
    ~ParserList();
    HRESULT Append(const char* key, const char* value);                   // appends a pair
    ParserNode* Find(const char* key);                             // finds a tag
    HRESULT GetNumber(const char* key, unsigned long* out);               // decimal value
    HRESULT GetText(const char* key, char* out, unsigned int size);       // text value

    ParserNode* head;          // first node
};

class Parser {
public:
    char* SkipBlanks(char* text, char* end);                  // skips blanks and ';' comment lines
    char* FindChar(char* text, char c, char* end);            // finds `c`
    HRESULT Parse(char* text, int length);                    // parses the buffer
    HRESULT GetText(const char* key, char* out, unsigned int size);
    HRESULT GetNumber(const char* key, unsigned long* out);

    int pairCount;                    // pairs parsed
    ParserList pairs;
};

#endif
