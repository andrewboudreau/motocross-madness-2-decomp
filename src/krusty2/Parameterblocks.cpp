// Parameterblocks.cpp
//
// The parameter-file reader: indexing and loading `[section]`s, looking up
// `key=value` settings with defaults, and reading comma-separated rows of
// ints, floats and strings.

#include "Parameterblocks.h"
#include "ResourceManager.h"

#include <ctype.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "DebugAlloc.h"

#define PB_LINE_SIZE 0x400
#define PB_MIN(a, b) (((a) < (b)) ? (a) : (b))

//! codegen: the scan ends by setting i to the length, not with break -> PARAMETERBLOCKS.md#classifyparametervalue
int ClassifyParameterValue(const char* text)
{
    int length = strlen(text);
    int hasLetter = 0;
    int hasDot = 0;

    for (int i = 0; i < length; i++) {
        if (isalpha(text[i])) {
            hasLetter = 1;
            i = length;
        } else if (text[i] == '.') {
            hasDot = 1;
        }
    }
    if (hasLetter)
        return 2;
    if (hasDot)
        return 1;
    return 0;
}

//! codegen: the string's size goes in a local before the call -> PARAMETERBLOCKS.md#parseparametervalue
void ParseParameterValue(const char* text, ParameterValue* value)
{
    switch (value->type = ClassifyParameterValue(text)) {
    case 2: {
        int size = strlen(text) + 1;
        value->s = (char*)DebugMalloc(size, __FILE__, 44);
        strcpy(value->s, text);
        break;
    }
    case 1:
        value->f = (float)atof(text);
        break;
    case 0:
        value->i = atoi(text);
        break;
    }
}

// Converts a value to an int; a string is parsed.
//! retail-quirk: a float value's raw bits come back, not the number -> PARAMETERBLOCKS.md#the-value-converters
void ParameterValueToInt(ParameterValue value, int* out)
{
    char* end;

    switch (value.type) {
    case 2:
        *out = strtol(value.s, &end, 0);
        break;
    case 1:
        *out = value.i;
        break;
    case 0:
        *out = value.i;
        break;
    }
}

// Converts a value to a float; a string is parsed.
//! retail-quirk: an int value's raw bits come back, not the number -> PARAMETERBLOCKS.md#the-value-converters
void ParameterValueToFloat(ParameterValue value, float* out)
{
    switch (value.type) {
    case 2:
        *out = (float)atof(value.s);
        break;
    case 1:
        *out = value.f;
        break;
    case 0:
        *out = value.f;
        break;
    }
}

void ParameterValueToString(ParameterValue value, char* out)
{
    switch (value.type) {
    case 2:
        strcpy(out, value.s);
        break;
    case 1:
        sprintf(out, "%f", value.f);
        break;
    case 0:
        sprintf(out, "%i", value.i);
        break;
    }
}

ParameterBlock::ParameterBlock()
{
    blockStream = NULL;
    field_0x004 = 0;
    isOpen = 0;
    field_0x00c = 0;
    sectionCount = 0;
    sectionCapacity = 0;
    sectionTable = NULL;
    fileOffset = 0;
    loadedLineCount = 0;
    loadedLines = NULL;
    readingRows = 0;
    field_0x534 = 0;
    rowCount = 0;
    rowIndex = 0;
    valueCount = 0;
    field_0x114 = 0;
    field_0x010[0] = 0;
}

ParameterBlock::~ParameterBlock()
{
    FreeLines();
    if (sectionTable) {
        DebugFree(sectionTable, __FILE__, 141);
        sectionTable = NULL;
        sectionCount = 0;
    }
    for (int i = 0; i < valueCount; i++) {
        if (rowValues[i].type == 2)
            DebugFree(rowValues[i].s, __FILE__, 147);
        rowValues[i].s = NULL;
    }
    valueCount = 0;
}

// Opens `name` through the stream's archives: find it, else add the archive
// at `path` (loading `name` from it when that fails) and find it again;
// without an entry or archives it opens the stream itself at offset 0.
//! codegen: the found call is written out in both branches -> PARAMETERBLOCKS.md#openfromarchives
void ParameterBlock::OpenFromArchives(FileStream* stream,
                                                  const char* name, const char* path,
                                                  int index)
{
    if (stream->archives) {
        ResourceItem* entry =
            stream->archives->FindItem(name, 0);
        if (!entry) {
            if (!stream->archives->AddArchive(path, 0))
                stream->archives->AddLooseFile(name, path);
            entry = stream->archives->FindItem(name, 0);
            if (!entry) {
                Attach(stream, 0, index);
                return;
            }
            Attach(entry->archive, entry->offset, index);
            return;
        }
        Attach(entry->archive, entry->offset, index);
        return;
    }
    Attach(stream, 0, index);
}

// Scans forward for `[name]` and loads the section's non-empty,
// non-comment lines.
//! codegen: `lines` is cleared before the line count and capacity -> PARAMETERBLOCKS.md#scansection
int ParameterBlock::ScanSection(const char* name)
{
    char stripped[PB_LINE_SIZE];
    char line[PB_LINE_SIZE];
    char header[PB_LINE_SIZE];
    char** lines;
    int capacity;

    if (!isOpen)
        return 0;
    for (;;) {
        if (!blockStream->ReadLine(line, PB_LINE_SIZE))
            return 0;
        StripBlanks(line, stripped);
        if (stripped[0] == '[') {
            int length = strcspn(stripped + 1, "]\n\r");
            strncpy(header, stripped + 1, length);
            header[length] = 0;
            if (_stricmp(name, header) == 0)
                break;
        }
    }

    if (loadedLines)
        FreeLines();
    lines = NULL;
    loadedLineCount = 0;
    capacity = 0;
    int nameLength = strlen(name);
    int length = PB_MIN(PB_LINE_SIZE - 1, nameLength);
    strncpy(loadedSectionName, name, length);
    loadedSectionName[length] = 0;
    while (blockStream->ReadLine(line, PB_LINE_SIZE)) {
        StripBlanks(line, stripped);
        if (stripped[0] == '[')
            break;
        if (stripped[0] != 0 && stripped[0] != ';') {
            if (loadedLineCount >= capacity) {
                capacity += 20;
                lines = (char**)DebugRealloc(lines, capacity * sizeof(char*), __FILE__, 273);
            }
            lines[loadedLineCount] = new (__FILE__, 275) char[PB_LINE_SIZE];
            strcpy(lines[loadedLineCount], stripped);
            loadedLineCount++;
        }
    }
    if (loadedLineCount == 0)
        return 0;
    loadedLines = new (__FILE__, 285) char*[loadedLineCount];
    for (int i = 0; i < loadedLineCount; i++)
        loadedLines[i] = lines[i];
    DebugFree(lines, __FILE__, 290);
    readingRows = 0;
    return 1;
}

// Records every new `[header]`: its stream position, mode byte and, once the
// next header (or the end) is seen, its line count.
void ParameterBlock::IndexSections(FileStream* stream)
{
    char header[PB_LINE_SIZE];
    char stripped[PB_LINE_SIZE];
    char line[PB_LINE_SIZE];
    int lineIndex = 0;

    while (stream->ReadLine(line, PB_LINE_SIZE)) {
        StripBlanks(line, stripped);
        if (stripped[0] == '[') {
            int length = strcspn(stripped + 1, "]\n\r");
            strncpy(header, stripped + 1, length);
            header[length] = 0;
            if (FindSection(header) == -1) {
                if (sectionTable) {
                    if (sectionCount >= sectionCapacity) {
                        sectionCapacity += 10;
                        sectionTable = (ParameterSection*)DebugRealloc(
                            sectionTable, sectionCapacity * sizeof(ParameterSection),
                            __FILE__, 318);
                    }
                } else {
                    sectionTable = (ParameterSection*)DebugMalloc(
                        10 * sizeof(ParameterSection), __FILE__, 321);
                    sectionCapacity = 10;
                }
                strcpy(sectionTable[sectionCount].name, header);
                sectionTable[sectionCount].offset = stream->Tell();
                sectionTable[sectionCount].lineCount = lineIndex;
                sectionTable[sectionCount].mode = stream->GetTextMode();
                if (sectionCount > 0)
                    sectionTable[sectionCount - 1].lineCount =
                        lineIndex - sectionTable[sectionCount - 1].lineCount - 1;
                sectionCount++;
            }
        }
        lineIndex++;
    }
    if (sectionCount > 0)
        sectionTable[sectionCount - 1].lineCount =
            lineIndex - sectionTable[sectionCount - 1].lineCount - 1;
}

void ParameterBlock::Attach(FileStream* stream, int offset,
                                                  int index)
{
    fileOffset = offset;
    isOpen = 1;
    field_0x534 = 0;
    field_0x00c = 0;
    blockStream = stream;
    if (sectionTable) {
        DebugFree(sectionTable, __FILE__, 362);
        sectionTable = NULL;
        sectionCount = 0;
    }
    stream->Seek(stream->sliceOffset + fileOffset, 0, 0);
    if (index)
        IndexSections(stream);
    readingRows = 0;
}

int ParameterBlock::FindSection(const char* name)
{
    for (int i = 0; i < sectionCount; i++) {
        if (_stricmp(name, sectionTable[i].name) == 0)
            return i;
    }
    return -1;
}

void ParameterBlock::FreeLines()
{
    for (int i = 0; i < loadedLineCount; i++)
        delete loadedLines[i];
    delete loadedLines;
    loadedLineCount = 0;
    loadedLines = NULL;
}

// Without an index it rewinds and scans; with one it seeks to the section
// and reads its recorded line count.
int ParameterBlock::SelectSection(const char* name)
{
    char stripped[PB_LINE_SIZE];
    char line[PB_LINE_SIZE];

    if (!isOpen)
        return 0;
    if (!sectionTable) {
        blockStream->Seek(blockStream->sliceOffset + fileOffset, 0, 0);
        blockStream->ResetTextMode();
        return ScanSection(name);
    }
    int index = FindSection(name);
    if (index == -1)
        return 0;
    blockStream->Seek(sectionTable[index].offset, 0, 0);
    blockStream->SetTextMode(sectionTable[index].mode);
    if (loadedLines)
        FreeLines();
    int count = sectionTable[index].lineCount;
    loadedLines = new (__FILE__, 459) char*[count];
    loadedLineCount = 0;
    int nameLength = strlen(name);
    int length = PB_MIN(PB_LINE_SIZE - 1, nameLength);
    strncpy(loadedSectionName, name, length);
    loadedSectionName[length] = 0;
    for (int i = 0; i < count; i++) {
        blockStream->ReadLine(line, PB_LINE_SIZE);
        StripBlanks(line, stripped);
        if (stripped[0] != 0 && stripped[0] != ';') {
            loadedLines[loadedLineCount] = new (__FILE__, 471) char[PB_LINE_SIZE];
            strcpy(loadedLines[loadedLineCount], stripped);
            loadedLineCount++;
        }
    }
    readingRows = 0;
    return 1;
}

// Looks `key` up among the loaded `key=value` lines, strips one pair of
// quotes and copies at most `size` characters (-1: unbounded).
//! codegen: each clamp takes a length local, the limit first -> PARAMETERBLOCKS.md#readstring
int ParameterBlock::ReadString(const char* key, char* out, int size)
{
    char text[PB_LINE_SIZE];
    char name[PB_LINE_SIZE];

    for (int i = 0; i < loadedLineCount; i++) {
        int lineLength = strlen(loadedLines[i]);
        int length = PB_MIN(PB_LINE_SIZE - 1, lineLength);
        strncpy(text, loadedLines[i], length);
        text[length] = 0;
        Tokenizer tokens(text);
        char* token = tokens.NextToken("=\n");
        int tokenLength = strlen(token);
        length = PB_MIN(PB_LINE_SIZE - 1, tokenLength);
        strncpy(name, token, length);
        name[length] = 0;
        char* value = tokens.NextToken("\n");
        if (value && _stricmp(name, key) == 0) {
            if (*value == '"')
                value++;
            int last = strlen(value) - 1;
            if (last >= 0 && value[last] == '"')
                value[last] = 0;
            if (size != -1) {
                strncpy(out, value, size);
                int copied = strlen(value);
                out[PB_MIN(size, copied)] = 0;
            } else {
                strcpy(out, value);
            }
            return 1;
        }
    }
    strcpy(out, "");
    return 0;
}

int ParameterBlock::ReadInt(const char* key, int* out)
{
    char* end;
    char text[PB_LINE_SIZE];

    if (ReadString(key, text, -1)) {
        if (_strnicmp(text, "T", 1) == 0) {
            *out = 1;
            return 1;
        }
        if (_strnicmp(text, "F", 1) == 0) {
            *out = 0;
            return 1;
        }
        if (_stricmp(text, "ON") == 0) {
            *out = 1;
            return 1;
        }
        if (_stricmp(text, "OFF") == 0) {
            *out = 0;
            return 1;
        }
        if (_strnicmp(text, "Y", 1) == 0) {
            *out = 1;
            return 1;
        }
        if (_strnicmp(text, "N", 1) == 0) {
            *out = 0;
            return 1;
        }
        *out = strtol(text, &end, 0);
        return 1;
    }
    return 0;
}

int ParameterBlock::ReadFloat(const char* key, float* out)
{
    char text[PB_LINE_SIZE];

    if (ReadString(key, text, -1)) {
        *out = (float)atof(text);
        return 1;
    }
    return 0;
}

int ParameterBlock::GetString(const char* key, const char* def, char* out,
                                                 int size)
{
    if (ReadString(key, out, size))
        return 1;
    strcpy(out, def);
    return 0;
}

int ParameterBlock::GetInt(const char* key, int def, int* out)
{
    if (ReadInt(key, out))
        return 1;
    *out = def;
    return 0;
}

int ParameterBlock::GetFloat(const char* key, float def, float* out)
{
    if (ReadFloat(key, out))
        return 1;
    *out = def;
    return 0;
}

// Starts reading the rows of section `name`.
//! retail-quirk: looks the section up twice and uses the first result -> PARAMETERBLOCKS.md#beginrows
int ParameterBlock::BeginRows(const char* name)
{
    int index = FindSection(name);
    if (FindSection(name) != -1) {
        blockStream->Seek(sectionTable[index].offset, 0, 0);
        blockStream->SetTextMode(sectionTable[index].mode);
        readingRows = 1;
        rowIndex = 0;
        return rowCount = sectionTable[index].lineCount;
    }
    return 0;
}

int ParameterBlock::ReadRow(char* raw)
{
    char line[PB_LINE_SIZE];
    char stripped[PB_LINE_SIZE];

    if (!isOpen)
        return 0;
    if (!readingRows)
        return 0;
    if (rowIndex > rowCount - 1)
        return 0;
    for (int i = 0; i < valueCount; i++) {
        if (rowValues[i].type == 2)
            DebugFree(rowValues[i].s, __FILE__, 802);
        rowValues[i].s = NULL;
    }
    blockStream->ReadLine(line, PB_LINE_SIZE);
    if (raw)
        strcpy(raw, line);
    StripBlanks(line, stripped);
    Tokenizer tokens(stripped);
    char* token = tokens.NextToken(",\n");
    valueCount = 0;
    while (token) {
        ParseParameterValue(token, &rowValues[valueCount]);
        token = tokens.NextToken(",\n");
        valueCount++;
    }
    rowIndex++;
    return valueCount;
}

// The int and float getters accept index == count; the string getter does
// not.
//! retail-quirk: accepts index == count -> PARAMETERBLOCKS.md#the-row-getters
int ParameterBlock::GetRowInt(int index, int* out)
{
    if (index > valueCount)
        return 0;
    ParameterValueToInt(rowValues[index], out);
    return 1;
}

//! retail-quirk: accepts index == count -> PARAMETERBLOCKS.md#the-row-getters
int ParameterBlock::GetRowFloat(int index, float* out)
{
    if (index > valueCount)
        return 0;
    ParameterValueToFloat(rowValues[index], out);
    return 1;
}

int ParameterBlock::GetRowString(int index, char* out)
{
    if (index >= valueCount)
        return 0;
    ParameterValueToString(rowValues[index], out);
    return 1;
}

int ParameterBlock::GetSectionNames(char* out, int size)
{
    int total = 0;
    char* cursor = out;

    for (int i = 0; i < sectionCount; i++) {
        int length = strlen(sectionTable[i].name) + 1;
        if (total + length + 1 >= size)
            break;
        total += length;
        strcpy(cursor, sectionTable[i].name);
        strcat(cursor, "?");
        cursor += length;
    }
    out[total] = 0;
    return total;
}

// Drops blanks outside brackets and quotes.
//! codegen: the declaration order puts `length` in the dead `in` slot -> PARAMETERBLOCKS.md#stripblanks
void ParameterBlock::StripBlanks(const char* in, char* out)
{
    int count = 0;
    int quoted = 0;
    int depth = 0;
    int length = strlen(in);

    *out = 0;
    if (length) {
        for (int i = 0; i < length; i++) {
            char c = in[i];
            switch (c) {
            case '[':
                depth++;
                break;
            case '"':
                quoted = 1 - quoted;
                break;
            case ']':
                depth--;
                break;
            case '\t':
            case '\n':
            case '\r':
            case ' ':
                if (depth <= 0 && !quoted)
                    continue;
                break;
            }
            out[count++] = c;
        }
    }
    out[count] = 0;
}
