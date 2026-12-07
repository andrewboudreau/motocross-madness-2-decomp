#pragma once

#include <windows.h>

// Parser.cpp (D:\aardvark\VC\krusty2\Parser.cpp): reads `<Tag>value</Tag>`
// pairs from a text buffer into a linked list and looks them up by tag.
// Callers (0x0049c35d..0x0049c72f) parse a buffer and query keys such as
// "EventTypeIndex". No vtables; the class names follow the unit (tier 2), member names are provisional.

// One tag/value pair (0x404 bytes: operator new(0x404) at 0x004b8537).
class ParserNode {
public:
    ParserNode(const char* key, const char* value);
    ~ParserNode();
    BOOL MatchesKey(const char* key);                      // case-insensitive tag match
    void Clear();                                          // clears the node

    char tagText[0x200];              // +0x000
    char valueText[0x200];            // +0x200
    ParserNode* next;          // +0x400
};

// The list head; a parser holds it at +4.
class ParserList {
public:
    ParserList();                                                  // 0x004aae20 (a shared body that stores one zero dword)
    ~ParserList();
    HRESULT Append(const char* key, const char* value);                   // appends a pair
    ParserNode* Find(const char* key);                             // finds a tag
    HRESULT GetNumber(const char* key, unsigned long* out);               // decimal value
    HRESULT GetText(const char* key, char* out, unsigned int size);       // text value

    ParserNode* head;          // +0x00: first node
};

class Parser {
public:
    char* SkipBlanks(char* text, char* end);                  // skips blanks and ';' comment lines
    char* FindChar(char* text, char c, char* end);            // finds `c`
    HRESULT Parse(char* text, int length);                    // parses the buffer
    HRESULT GetText(const char* key, char* out, unsigned int size);
    HRESULT GetNumber(const char* key, unsigned long* out);

    int pairCount;                    // +0x00: pairs parsed
    ParserList pairs;          // +0x04
};
