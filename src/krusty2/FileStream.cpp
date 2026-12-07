// FileStream.cpp
//
// The buffered stream the game reads and writes its files through. A stream
// reads a file of its own, or a slice of an archive through an inner stream;
// every method first follows the inner streams to the innermost one, which
// holds the file. An encoded file starts with the header "FAOE", and its bytes
// are encoded one by one with a running key seeded from the file name.

#include <io.h>
#include <fcntl.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/types.h>
#include <sys/stat.h>

#include "FilePrintf.h"
#include "TextureMap.h"
#include "ResourceManager.h"

// fwrite that encodes the bytes with the running key *key (EcoSystem.cpp).
int WriteXorEncoded(const unsigned char* buffer, int size, int count, FILE* file, unsigned char* key);

// fread that decodes the bytes with the running key *key (EcoSystem.cpp).
int ReadXorDecoded(unsigned char* buffer, int size, int count, FILE* file, unsigned char* key);

// The stream that holds the file: the innermost one.
static inline FileStream* InnermostStream(FileStream* stream)
{
    while (stream->innerStream) {
        stream = stream->innerStream;
    }
    return stream;
}

// A closed stream with an empty buffer; `manager` holds the archives.
//! codegen: the buffer pointer named before the argument store -> FILESTREAM.md#constructor
FileStream::FileStream(ResourceManager* manager)
{
    fileEncoded = 0;
    headerSize = 0;
    textMode = 0;
    fileHandle = NULL;
    nameKey = 0;
    innerStream = NULL;
    keyStartOffset = 0;
    sliceOffset = 0;
    sliceLength = 0;
    headerByte0 = 'F';
    headerByte1 = 'A';
    headerByte2 = 'O';
    headerByte3 = 'E';
    char* buffer = readBuffer;
    archives = manager;
    bufferPos = buffer;
    bufferEnd = buffer;
}

FileStream::~FileStream()
{
    if (fileHandle) {
        fclose(fileHandle);
    }
}

FileStream* FileStream::FindArchive(const char* name)
{
    if (archives) {
        ResourceItem* item = archives->FindItem(name, 0);
        if (item) {
            sliceOffset = item->offset;
            sliceLength = item->size;
            return item->archive;
        }
    }
    return NULL;
}

// Whether the next four bytes are the "FAOE" header.
//! codegen: an inline helper, so the failing test falls through -> FILESTREAM.md#checkheader
static inline int HeaderMatches(FileStream* stream)
{
    if (stream->ReadByte() != stream->headerByte0
        || stream->ReadByte() != stream->headerByte1
        || stream->ReadByte() != stream->headerByte2
        || stream->ReadByte() != stream->headerByte3) {
        return 0;
    }
    return 1;
}

// 1 when the file starts with the header; the file is closed when a
// seek fails. The header bytes are read undecoded.
//! codegen: both fseek calls take the handle from a local -> FILESTREAM.md#checkheader
int FileStream::CheckHeader()
{
    FILE* file = fileHandle;
    if (fseek(file, 0, SEEK_SET)) {
        fclose(fileHandle);
        fileHandle = NULL;
        return 0;
    }
    int encoded = fileEncoded;
    bufferPos = bufferEnd;
    fileEncoded = 0;
    if (!HeaderMatches(this)) {
        fileEncoded = encoded;
        return 0;
    }
    file = fileHandle;
    if (fseek(file, 4, SEEK_SET)) {
        fclose(fileHandle);
        fileHandle = NULL;
        return 0;
    }
    fileEncoded = encoded;
    bufferPos = bufferEnd;
    return 1;
}

// 1 when the file at `path` opens and starts with the header; the file is
// closed again.
//! codegen: the NULL test guards the rest, so its message comes last -> FILESTREAM.md#isvalidfile
int FileStream::IsValidFile(const char* path)
{
    char message[0x184];

    if (fileHandle) {
        fclose(fileHandle);
    }
    if (path) {
        if (*path && (fileHandle = fopen(path, "rb")) != NULL) {
            if (!CheckHeader()) {
                fclose(fileHandle);
                fileHandle = NULL;
                return 0;
            }
            if (fileHandle) {
                fclose(fileHandle);
                fileHandle = NULL;
            }
            return 1;
        }
        sprintf(message, "Error opening %s.\n", path);
        return 0;
    }
    sprintf(message, "filename is NULL!\n");
    return 0;
}

// Opens `path` with fopen `mode` ("r"/"a" read, "w" write) or as a
// slice of an archive (FindArchive); `encoded` asks for the "FAOE" encoding (a
// write mode gains '+'). _splitpath reuses the read branch's message buffer
// for the name.
//! retail-quirk: the error messages go to a local buffer that nothing shows -> FILESTREAM.md#open
int FileStream::Open(const char* path, const char* mode, int encoded)
{
    char drive[4];
    char extension[0x100];
    char directory[0x100];

    if (fileHandle) {
        fclose(fileHandle);
        fileEncoded = 0;
        headerSize = 0;
        textMode = 0;
        fileHandle = NULL;
        nameKey = 0;
        innerStream = NULL;
    }
    innerStream = FindArchive(path);
    if (innerStream) {
        innerStream->textMode = innerStream->nameKey;
        SetBufferSize(0x8000);
        Seek(sliceOffset, SEEK_SET, 0);
        return 1;
    }
    if (*mode == 'r' || *mode == 'a') {
        char buffer[0x184];
        if (!encoded && IsValidFile(path)) {
            fileEncoded = 1;
            if (archives && (innerStream = archives->AddArchive(path, 0)) != NULL) {
                return 1;
            }
        }
        if (path) {
            if (*path && (fileHandle = fopen(path, mode)) != NULL) {
                if (!encoded && !fileEncoded) {
                    if (fseek(fileHandle, 0, SEEK_SET)) {
                        fclose(fileHandle);
                        fileHandle = NULL;
                        sprintf(buffer, "Fseek failed for %s.\n", path);
                        return 0;
                    }
                } else {
                    if (!CheckHeader()) {
                        fclose(fileHandle);
                        fileHandle = NULL;
                        sprintf(buffer, "%s NOT an encrypted file, but expected to be.\n", path);
                        return 0;
                    }
                    fileEncoded = 1;
                    headerSize = 4;
                    _splitpath(path, drive, directory, buffer, extension);
                    strcat(buffer, extension);
                    textMode = (char)0xfa;
                    int length = strlen(buffer);
                    char* cursor = buffer;
                    for (int i = 0; i < length; i++) {
                        char ch = *cursor++;
                        textMode = ((textMode + 3) ^ ch) + textMode;
                    }
                    nameKey = textMode;
                }
            } else {
                sprintf(buffer, "Error opening %s.\n", path);
                return 0;
            }
        } else {
            sprintf(buffer, "filename is NULL!\n");
            return 0;
        }
    } else if (*mode == 'w') {
        char access[8];
        char buffer[0x184];
        memset(access + 1, 0, sizeof(access) - 1);
        strncpy(access, mode, 8);
        if (encoded && mode[1] != '+') {
            for (int i = 7; i > 1; i--) {
                access[i] = access[i - 1];
            }
            access[1] = '+';
        }
        if (path) {
            if (*path && (fileHandle = fopen(path, access)) != NULL) {
                if (fseek(fileHandle, 0, SEEK_SET)) {
                    fclose(fileHandle);
                    fileHandle = NULL;
                    sprintf(buffer, "Fseek failed for %s.\n", path);
                    return 0;
                }
                if (encoded && !WriteHeader(path)) {
                    fclose(fileHandle);
                    fileHandle = NULL;
                    sprintf(buffer, "Write of encrypted file header failed for %s.\n", path);
                    return 0;
                }
            } else {
                sprintf(buffer, "Error opening %s.\n", path);
                return 0;
            }
        } else {
            sprintf(buffer, "filename is NULL!\n");
            return 0;
        }
    }
    SetBufferSize(0x8000);
    Seek(0, SEEK_SET, fileEncoded);
    return 1;
}

int FileStream::SetBufferSize(int unused)
{
    FILE* file = InnermostStream(this)->fileHandle;
    return _setmode(file->_file, _O_BINARY);
}

// The stream's file handle.
//! codegen: an accessor, so the handle takes no turn among the scratch registers -> FILESTREAM.md#fileof
static inline FILE* FileOf(FileStream* stream) { return stream->fileHandle; }

// Seeks to `offset` (origin as fseek). An encoded file cannot fseek into the
// middle of its key stream: with `flag` it decodes forward through a scratch
// buffer instead (from where the key last restarted, or the start, unless the
// origin is SEEK_CUR); without it the key restarts at the new position.
//! nonmatching -> FILESTREAM.md#seek
int FileStream::Seek(int offset, int origin, int flag)
{
    FileStream* stream = this;
    unsigned char buffer[0x418];
    int result = 0;
    while (stream->innerStream) {
        result = 0;
        flag = flag && offset != stream->sliceOffset;
        stream = stream->innerStream;
    }
    if (origin == SEEK_SET && offset == stream->Tell()) {
        if (stream->fileEncoded && !flag) {
            stream->ResetTextMode();
            stream->keyStartOffset = offset;
        }
        stream->bufferPos = stream->bufferEnd;
        return 0;
    }
    if (stream->fileEncoded && flag) {
        if ((origin == SEEK_END && offset != 0) || (origin == SEEK_CUR && offset < 0))
            return 1;
        int position;
        if (origin == SEEK_CUR || (position = stream->keyStartOffset) >= offset)
            position = 0;
        if (origin == SEEK_SET || origin == SEEK_END) {
            result = fseek(stream->fileHandle, stream->headerSize + position, SEEK_SET);
            if (result) {
                fclose(stream->fileHandle);
                stream->fileHandle = NULL;
                return result;
            }
            stream->textMode = stream->nameKey;
        }
        if (origin == SEEK_SET || origin == SEEK_CUR) {
            int skip = offset - position;
            if (skip) {
                int blocks = skip / 0x400;
                int tail = skip % 0x400;
                for (; blocks; blocks--) {
                    if (!ReadXorDecoded(buffer, 0x400, 1, FileOf(stream), (unsigned char*)&stream->textMode))
                        return -1;
                }
                if (tail) {
                    if (!ReadXorDecoded(buffer, tail, 1, FileOf(stream), (unsigned char*)&stream->textMode))
                        return -1;
                }
            }
        } else if (origin == SEEK_END) {
            while (ReadXorDecoded(buffer, 0x400, 1, FileOf(stream), (unsigned char*)&stream->textMode))
                ;
            if (ferror(stream->fileHandle))
                return -1;
            if (feof(stream->fileHandle))
                return 0;
            return 1;
        }
    } else {
        if (stream->fileEncoded) {
            stream->ResetTextMode();
            if (origin == SEEK_SET)
                stream->keyStartOffset = offset;
        }
        result = fseek(stream->fileHandle, stream->headerSize + offset, origin);
        if (result) {
            fclose(stream->fileHandle);
            stream->fileHandle = NULL;
        }
    }
    stream->bufferPos = stream->bufferEnd;
    return result;
}

int FileStream::Tell()
{
    FileStream* stream = InnermostStream(this);
    int position = ftell(stream->fileHandle) + (stream->bufferPos - stream->bufferEnd);
    if (position >= stream->headerSize) {
        return position - stream->headerSize;
    }
    return -1;
}

// Decodes `count` bytes at p in place with the stream's running key.
//! codegen: the decode spelt as ReadByte's -> FILESTREAM.md#read
static inline void DecodeBytes(FileStream* stream, char* p, int count)
{
    for (int i = 0; i < count; i++) {
        char c = *p;
        char decoded = stream->textMode ^ c;
        stream->textMode += c;
        *p++ = decoded;
    }
}

// Reads `count` items of `size` bytes, from the buffer first, and
// returns how many it read.
//! nonmatching -> FILESTREAM.md#read
int FileStream::Read(void* buffer, int size, int count)
{
    FileStream* stream = InnermostStream(this);
    char* p = stream->bufferPos;
    if (p != stream->bufferEnd) {
        int available = stream->bufferEnd - p;
        int total = size * count;
        if (total <= available) {
            if (stream->fileEncoded) {
                DecodeBytes(stream, p, total);
            }
            memcpy(buffer, stream->bufferPos, total);
            stream->bufferPos += total;
            return count;
        }
        if (stream->fileEncoded) {
            DecodeBytes(stream, p, available);
        }
        memcpy(buffer, stream->bufferPos, available);
        stream->bufferPos = stream->bufferEnd;
        char* out = (char*)buffer + available;
        int part = (unsigned)available % (unsigned)size;
        if (part) {
            if (stream->fileEncoded) {
                if (!ReadXorDecoded((unsigned char*)out, part, 1, stream->fileHandle, (unsigned char*)&stream->textMode)) {
                    return 0;
                }
            } else if (!fread(out, part, 1, FileOf(stream))) {
                return (unsigned)available / (unsigned)size;
            }
            if (part == total - available) {
                return count;
            }
            out += part;
        }
        if (stream->fileEncoded) {
            if (!ReadXorDecoded((unsigned char*)out, size, count - (unsigned)(part + available) / (unsigned)size, stream->fileHandle, (unsigned char*)&stream->textMode)) {
                return count - 1;
            }
            return count;
        }
        int left = count - (unsigned)(part + available) / (unsigned)size;
        int read = fread(out, size, left, FileOf(stream));
        if (read == left) {
            return count;
        }
        return count - read;
    }
    if (stream->fileEncoded) {
        if (!ReadXorDecoded((unsigned char*)buffer, size, count, stream->fileHandle, (unsigned char*)&stream->textMode)) {
            return count - 1;
        }
        return count;
    }
    int total = size * count;
    int done = 0;
    int blocks = total / 0x400;
    int tail = total % 0x400;
    char* out = (char*)buffer;
    while (blocks) {
        int read = fread(out, 1, 0x400, FileOf(stream));
        if (read != 0x400) {
            return (unsigned)(done + read) / (unsigned)size;
        }
        blocks--;
        out += read;
        done += read;
    }
    if (tail) {
        int read = fread(out, 1, tail, FileOf(stream));
        if (read != tail) {
            return (unsigned)(done + read) / (unsigned)size;
        }
    }
    return count;
}

// Writes `count` items of `size` bytes. An encoded file first seeks to
// its own position (the C rule for switching an update stream from reading to
// writing) and writes through the running key.
//! codegen: the handle goes through a local for ftell, fseek and fwrite -> FILESTREAM.md#write
int FileStream::Write(const void* buffer, int size, int count)
{
    FileStream* stream = InnermostStream(this);
    FILE* file;
    if (stream->fileEncoded) {
        file = stream->fileHandle;
        long position = ftell(file);
        file = stream->fileHandle;
        if (fseek(file, position, SEEK_SET)) {
            fclose(stream->fileHandle);
            stream->fileHandle = NULL;
        }
        if (!WriteXorEncoded((const unsigned char*)buffer, size, count, stream->fileHandle,
                             (unsigned char*)&stream->textMode)) {
            return count - 1;
        }
        return count;
    }
    file = stream->fileHandle;
    return fwrite(buffer, size, count, file);
}

// The next byte, decoded with the running key in an encoded file; -1 at
// the end.
#pragma inline_depth(0)
//! codegen: the decode's spelling; inline_depth(0) keeps AtEnd out of line -> FILESTREAM.md#readbyte
int FileStream::ReadByte()
{
    if (innerStream) {
        if (sliceLength > 0 && Tell() >= sliceOffset + sliceLength) {
            return -1;
        }
        if (innerStream->AtEnd()) {
            return -1;
        }
        return innerStream->ReadByte();
    }
    if (bufferPos == bufferEnd) {
        int count = fread(readBuffer, 1, 0x100, fileHandle);
        if (count != 0x100 && (count == 0 || (fileHandle->_flag & _IOERR))) {
            return -1;
        }
        bufferPos = readBuffer;
        bufferEnd = bufferPos + count;
    }
    char* cursor = bufferPos;
    if (cursor < bufferEnd) {
        if (fileEncoded) {
            char encoded = *cursor;
            char decoded = textMode ^ encoded;
            textMode += encoded;
            *cursor = decoded;
            return (unsigned char)*bufferPos++;
        }
        return (unsigned char)*bufferPos++;
    }
    return -1;
}
#pragma inline_depth()

int FileStream::WriteByte(int c)
{
    FileStream* stream = InnermostStream(this);
    char byte = (char)c;
    if (!stream->Write(&byte, 1, 1)) {
        return -1;
    }
    return c;
}

// Reads a line of at most size - 1 characters into `buffer`; "\r\n" ends it
// as "\n". Returns `buffer`, or 0 at the end.
#pragma inline_depth(0)
//! codegen: inline_depth(0) keeps AtEnd out of line -> FILESTREAM.md#readline
int FileStream::ReadLine(char* buffer, int size)
{
    if (innerStream) {
        if (sliceLength > 0 && Tell() >= sliceOffset + sliceLength) {
            return 0;
        }
        if (innerStream->AtEnd()) {
            return 0;
        }
        if (sliceLength > 0) {
            int left = sliceOffset - Tell() + sliceLength + 1;
            if (left < size) {
                size = left;
            }
        }
        return innerStream->ReadLine(buffer, size);
    }
    char* out = buffer;
    *out = (char)ReadByte();
    if (*out == (char)-1) {
        return 0;
    }
    int count = 1;
    while (count < size - 1) {
        if (*out == '\n') {
            if (out[-1] == '\n' && count > 1) {
                *out = 0;
                return (int)buffer;
            }
            break;
        }
        if (*out == '\r') {
            *out = '\n';
        }
        out++;
        *out = (char)ReadByte();
        if (*out == (char)-1) {
            *out = 0;
            break;
        }
        count++;
    }
    out[1] = 0;
    return (int)buffer;
}
#pragma inline_depth()

// Writes the "FAOE" header; 0 when a write fails.
//! codegen: an inline helper, so the failing write falls through -> FILESTREAM.md#writeheader
static inline int PutHeader(FileStream* stream)
{
    if (stream->WriteByte(stream->headerByte0) == -1
        || stream->WriteByte(stream->headerByte1) == -1
        || stream->WriteByte(stream->headerByte2) == -1
        || stream->WriteByte(stream->headerByte3) == -1) {
        return 0;
    }
    return 1;
}

// Writes the header and seeds the key from the file name (name plus
// extension).
//! nonmatching -> FILESTREAM.md#writeheader
int FileStream::WriteHeader(const char* path)
{
    char drive[_MAX_DRIVE];
    char directory[_MAX_DIR];
    char name[_MAX_PATH];
    char extension[_MAX_EXT];

    FileStream* stream = InnermostStream(this);
    if (!PutHeader(stream)) {
        return 0;
    }
    stream->fileEncoded = 1;
    stream->headerSize = 4;
    _splitpath(path, drive, directory, name, extension);
    strcat(name, extension);
    int length = strlen(name);
    char* p = name;
    stream->textMode = (char)0xfa;
    for (int i = 0; i < length; i++) {
        char c = *p++;
        stream->textMode = ((stream->textMode + 3) ^ c) + stream->textMode;
    }
    stream->nameKey = stream->textMode;
    return 1;
}

// The modification time and size of the stream's file; _fstat's result.
//! codegen: GetFileTimes's recursion becomes a loop only through this helper -> FILESTREAM.md#getfiletimes
static inline int FileTimes(FileStream* stream, int* time, int* size)
{
    struct _stat status;
    int result = _fstat(stream->fileHandle->_file, &status);
    if (result) {
        *time = 0;
        *size = 0;
    } else {
        *time = status.st_mtime;
        *size = status.st_size;
    }
    return result;
}

// The modification time and size of the innermost stream's file; -1 when
// either pointer is null.
int FileStream::GetFileTimes(int* time, int* size)
{
    if (!time || !size) {
        return -1;
    }
    if (innerStream) {
        return innerStream->GetFileTimes(time, size);
    }
    return FileTimes(this, time, size);
}

// fprintf.
int FilePrintf(FILE* file, const char* format, ...)
{
    va_list arguments;
    va_start(arguments, format);
    return vfprintf(file, format, arguments);
}
