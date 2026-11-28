// FileStream.cpp -- the buffered file stream (FileStream, declared in
// TextureMap.h), 0x00460d10..0x00461d57, after the FastMath helpers
// (src/reconstructed/FastMath.cpp) and before the shadow fill code 0x00461d60.
// No __FILE__ literal or RTTI: the file name is ours (tier 3), as are the names.
//
// A stream reads a file directly or a slice (+0x130, +0x04) of an inner stream (+0x1c);
// every method first follows +0x1c to the innermost stream (tail recursion, which VC6
// turns into a loop). Files written with 0x00461b90 start with "FAOE" and are encoded
// byte by byte with a running key seeded from the file name.
//
// All sixteen methods, in retail order. Thirteen match retail byte for byte; Seek
// (0x00461340), Read (0x00461640) and WriteHeader (0x00461b90) are near misses,
// marked `Not exact` with their notes; docs/FILESTREAM.md has the table.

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

// 0x0045c6a0 (cdecl): fwrite that encodes the bytes with the running key *key.
int WriteXorEncoded(const unsigned char* buffer, int size, int count, FILE* file, unsigned char* key);

// 0x0045c7b0 (cdecl): fread that decodes the bytes with the running key *key.
int ReadXorDecoded(unsigned char* buffer, int size, int count, FILE* file, unsigned char* key);

// The stream that holds the file: the innermost one.
static inline FileStream* InnermostStream(FileStream* stream)
{
    while (stream->innerStream) {
        stream = stream->innerStream;
    }
    return stream;
}

// 0x00460d10. The buffer pointer is named before the argument store: only then does VC6
// load the argument at entry (edx) and keep the buffer address in ecx for both pointer
// stores, as retail does.
FileStream::FileStream(ResourceManager* manager)
{
    fileEncoded = 0;
    headerSize = 0;
    textMode = 0;
    fileHandle = 0;
    nameKey = 0;
    innerStream = 0;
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

// 0x00460d60
FileStream::~FileStream()
{
    if (fileHandle) {
        fclose(fileHandle);
    }
}

// 0x00460d70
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
    return 0;
}

// Whether the next four bytes are the "FAOE" header. As an inline helper the
// failure path of the four tests falls through, as in retail.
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

// 0x00460db0: 1 when the file starts with the header; the file is closed when a
// seek fails. The header bytes are read undecoded.
// Both fseek calls take the handle from a local, as 0x004618e0 does: a named
// local takes no turn in VC6's eax/ecx/edx rotation for expression temporaries,
// so the first fclose block loads the handle into eax and the second into edx.
// The two blocks then differ, which keeps the first one inline (only its call is
// cross-jumped) and makes the success path a jump target, where VC6 stores
// `fileEncoded = 0` as an immediate. With `fseek(fileHandle, ...)` both blocks
// used one register and merged (27/186).
int FileStream::CheckHeader()
{
    FILE* file = fileHandle;
    if (fseek(file, 0, SEEK_SET)) {
        fclose(fileHandle);
        fileHandle = 0;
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
        fileHandle = 0;
        return 0;
    }
    fileEncoded = encoded;
    bufferPos = bufferEnd;
    return 1;
}

// 0x00460e70. The NULL test guards the rest, so its message comes last.
int FileStream::IsValidFile(const char* path)
{
    char message[0x184];

    if (fileHandle) {
        fclose(fileHandle);
    }
    if (path) {
        if (*path && (fileHandle = fopen(path, "rb")) != 0) {
            if (!CheckHeader()) {
                fclose(fileHandle);
                fileHandle = 0;
                return 0;
            }
            if (fileHandle) {
                fclose(fileHandle);
                fileHandle = 0;
            }
            return 1;
        }
        sprintf(message, "Error opening %s.\n", path);
        return 0;
    }
    sprintf(message, "filename is NULL!\n");
    return 0;
}

// 0x00460f50: opens `path` with fopen `mode` ("r"/"a" read, "w" write) or as a
// slice of an archive (0x00460d70); `encoded` asks for the "FAOE" encoding (a
// write mode gains '+'). The messages go to a local buffer that is never shown;
// _splitpath reuses the read branch's buffer for the name. Three source forms
// matter. Each branch declares its own message buffer: with one buffer for the
// function VC6 cross-jumps the write branch's header-failure block and the two
// "filename is NULL!" blocks into their read-branch twins. The key loop reads
// the byte into a `char` first (as 0x00461b90 does). Retail never stores
// access[0], which strncpy overwrites: only bytes 1..7 are cleared.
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
        fileHandle = 0;
        nameKey = 0;
        innerStream = 0;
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
            if (archives && (innerStream = archives->AddArchive(path, 0)) != 0) {
                return 1;
            }
        }
        if (path) {
            if (*path && (fileHandle = fopen(path, mode)) != 0) {
                if (!encoded && !fileEncoded) {
                    if (fseek(fileHandle, 0, SEEK_SET)) {
                        fclose(fileHandle);
                        fileHandle = 0;
                        sprintf(buffer, "Fseek failed for %s.\n", path);
                        return 0;
                    }
                } else {
                    if (!CheckHeader()) {
                        fclose(fileHandle);
                        fileHandle = 0;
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
            if (*path && (fileHandle = fopen(path, access)) != 0) {
                if (fseek(fileHandle, 0, SEEK_SET)) {
                    fclose(fileHandle);
                    fileHandle = 0;
                    sprintf(buffer, "Fseek failed for %s.\n", path);
                    return 0;
                }
                if (encoded && !WriteHeader(path)) {
                    fclose(fileHandle);
                    fileHandle = 0;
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

// 0x00461310
int FileStream::SetBufferSize(int unused)
{
    FILE* file = InnermostStream(this)->fileHandle;
    return _setmode(file->_file, _O_BINARY);
}

// 0x00461340: seeks to `offset` (origin as fseek). An encoded file cannot
// fseek into the middle of its key stream, so with `flag` it rewinds (or keeps
// the decoded position +0x0c) and decodes forward through a scratch buffer.
// Session 21 (343 of 702, candidate 695 bytes): the plain branch's key
// reset tests only `fileEncoded`, as retail does. That branch is the else
// of `fileEncoded && flag`, so the dropped `&& !flag` was always true there
// (342, 699 bytes with it). The head now matches through the SEEK_CUR test.
// ResetTextMode is now an
// in-class inline (FileStream.h), so calling it on the stream itself gives
// retail's one inlined level and the out-of-line 0x00461d20 call; the old
// RestartKey helper (which called it on the inner stream) now inlined a
// second level (730 bytes, 132). The SEEK_END tail written `if (feof(..))
// return 0; return 1;` (also as if/else-if/else) gives retail's `not al;
// movsx eax, al; and 0x10; shr 4`; `!feof`, `feof == 0`, `?:`, `!=
// _IOEOF`, char casts of the flag or of feof, and a `flags` local do not.
// The three decoded reads take the handle through FileOf (343 -> 644 of 702,
// 702 bytes): the fseek result then lives in edi and the position in the
// register `offset` had, with `offset` reloaded from its home, as in retail.
// A FILE* local at the two skip reads does the same (638); either skip read
// without it falls back to 341/332. Left: `origin` and `offset` are in each
// other's registers (ebx/ebp) and the scratch registers of the fseek, fclose
// and decoded-read arguments are rotated. FileOf at any subset of the two
// fseek, two fclose, ferror and feof calls stays at 644 or drops to 342; a
// FILE* local or a `start` local at either fseek drops to 313-332; the
// declaration order of stream/buffer/result, `offset -= position`, the
// tail/blocks order, `while (blocks--)` and counted loops, a function-scope
// position, swapped `==` operands, `!origin` and a for-loop chain walk keep
// the swap (638 on the local form) or are worse; a key accessor alone is 343.
// Before the accessor: retail gave the fseek result edi and the position ebx
// (offset reloaded from its home), VC6 here the reverse; the declaration order of
// stream/buffer/result, `if ((result = fseek(..)) != 0)`, `offset -=
// position` or `position = offset - position` for the skip, a
// function-scope position, a tail-recursive Seek (not turned into a loop:
// 732 bytes), the split `return 1` tests and four other position forms
// do not move it; nor do those skip forms or two position forms (an
// if/else and a `position = 0` default) once the redundant test is gone.
// Earlier (before the inline change; 300 of 652 masked; same 702 bytes): the
// inner loop match, but retail keeps the next pointer and the zero in other
// registers and swaps the origin/offset registers (ebp/ebx), so most
// instructions differ by register. The 0x418-byte buffer reproduces
// retail's 0x41c-byte frame; `result = 0` inside the loop reproduces
// retail's store (the source was likely tail recursion). Reading the
// decoded position (+0x0c) inside the condition, with SEEK_CUR and a
// position not below `offset` sharing one clear, gives retail's single
// load and its SEEK_CUR branch threaded into the clear (705 -> 702 bytes,
// 41 -> 32 hunks). Retail puts the position in ebx, which held `offset`,
// and reloads `offset`; VC6 here uses edi. The nested-if form (286), the
// ternary (201), an if/else on the position, a `decoded` local (194), a
// `next` pointer for the chain walk (194), if/else-if origin checks (196 to
// 208) and a goto past the decoded read (206) are worse.
// The file handle through an inline accessor: its result is a named value, so
// it takes no turn in VC6's eax/ecx/edx rotation of expression temporaries
// and can reuse the stream's own register when the stream is dead after it
// (`mov ebx, [ebx + 0x14]` in 0x00461640). Provisional name; retail has no
// out-of-line copy.
static inline FILE* FileOf(FileStream* stream) { return stream->fileHandle; }

// Not exact (644 of 702 bytes strict, 702 compiled; origin/offset registers swapped, see above).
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
                stream->fileHandle = 0;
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
            stream->fileHandle = 0;
        }
    }
    stream->bufferPos = stream->bufferEnd;
    return result;
}

// 0x00461600
int FileStream::Tell()
{
    FileStream* stream = InnermostStream(this);
    int position = ftell(stream->fileHandle) + (stream->bufferPos - stream->bufferEnd);
    if (position >= stream->headerSize) {
        return position - stream->headerSize;
    }
    return -1;
}

// The running-key decode used by 0x00461640 (the 0x00461980 shape).
static inline void DecodeBytes(FileStream* stream, char* p, int count)
{
    for (int i = 0; i < count; i++) {
        char c = *p;
        char decoded = stream->textMode ^ c;
        stream->textMode += c;
        *p++ = decoded;
    }
}

// 0x00461640: reads `count` items of `size` bytes, from the buffer first, and
// returns how many it read. Near miss (545 of 663, 663 bytes; every
// instruction is retail's): the four fread calls take the handle through
// FileOf, which gives retail's eax/ebx for it (edx before, 467) and keeps the
// two `(done + read) / size` failure returns apart; the two decoded reads
// read the member. Both decoded reads are `if (!...) return count - 1; return
// count;`, so VC6 cross-jumps them as retail does, but here the buffered read
// jumps forward into the empty-buffer one and retail's empty-buffer read
// jumps back. All 36 pairs of six spellings of the two returns (if/return
// either way round, `?:` either way round, if/else, an `ok` local), an
// inline encoded-read helper, a key accessor, an `items` local, the encoded
// read sharing the final `return count`, an if/else of the two arms and the
// empty-buffer arm first in the source do not turn the jump round; FileOf at
// either decoded read stops the merge. All 127 subsets of FileOf over the
// seven handle reads were compiled.
// Earlier notes: a separate `out` pointer
// for the advanced buffer (202 when `buffer` itself is advanced) gives
// retail's ecx copy homed in the dead `buffer` slot. The empty-buffer
// encoded read returns a `?:` (389 as `if (!...) return count - 1; return
// count;`): the buffered encoded read then keeps its own `return count`
// after its failure return, like retail, instead of jumping to the later
// one. Left: retail loads the file pointer (+0x14) into eax or ebx where
// VC6 here uses edx, cross-jumps the empty-buffer encoded call into the
// buffered one (VC6 here keeps both 45c7b0 calls) and keeps the two
// `(done + read) / size` failure returns apart (VC6 here merges them;
// unsigned `read`, `(read + done)`, `done += read` first and a `goto
// failed` for the block loop do not change that). A key pointer local (24)
// and `left` computed before the encoded test (372) are worse.
// Not exact (545 of 663 bytes strict, 663 compiled; the decoded-read cross-jump runs the other way).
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

// 0x004618e0: writes `count` items of `size` bytes. An encoded file first seeks to
// its own position (the C rule for switching an update stream from reading to
// writing) and writes through the running key.
// The file handle goes through a local for ftell, fseek and fwrite. VC6 hands
// expression temporaries eax, ecx and edx in turn, in source order; a value read
// into a named local does not take a turn. With `stream->fileHandle` written
// straight into those three calls every later scratch register is one step off
// retail's (the fclose argument in edx for eax, and so on to the end).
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
            stream->fileHandle = 0;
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

// 0x00461980: the next byte, decoded with the running key in an encoded file; -1 at
// the end. The decode reads the byte into a temporary and the key straight from the
// field (no key temporary): that is the only spelling under which VC6 loads the key
// first and copies it, as retail does; naming the key makes it copy the byte instead.
// inline_depth(0) keeps the AtEnd call out of line, as retail has it.
#pragma inline_depth(0)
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

// 0x00461a60
int FileStream::WriteByte(int c)
{
    FileStream* stream = InnermostStream(this);
    char byte = (char)c;
    if (!stream->Write(&byte, 1, 1)) {
        return -1;
    }
    return c;
}

// 0x00461aa0: reads a line of at most size - 1 characters; "\r\n" ends it as "\n".
#pragma inline_depth(0)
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

// Writes the "FAOE" header; 0 when a write fails. As an inline helper the failure
// path falls through, as in retail.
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

// 0x00461b90: writes the header and seeds the key from the file name (name plus
// extension). Near miss (90%): the loop body matches with the name byte in a
// temporary. Seeding the key after `p = name` sets up the name pointer right
// after strlen as retail does (seeding before strlen hoists the pointer into
// the strlen); retail still stores the 0xfa seed inside the inlined strcat,
// where VC6 here stores it before the loop. Seeding before strcat or before
// _splitpath moves the store to the start of the strcat or ahead of the call;
// `name[i]`, a count-down loop and `length` in the for-init are no closer.
// Session 24 (255/282 as written; one instruction out of place): the seed
// between strcat and strlen lands before the strlen's `repne scasb` (257, two
// instructions out of place), before strcat it lands before the strcat's first
// scan (248). Also no closer (60 forms): `p` declared before strcat or taken
// from strcat's result, `strlen(strcat(..))`, `strcpy(name + strlen(name),
// ..)`, comma forms joining the seed and the strcat, a `char* key` local, the
// loop indexed, with `p++` in the for-increment, as `while` or `do/while`, the
// xor reading `*p++` directly, and an inline SeedKey(stream, name) helper with
// the seed in three positions (with or without the strcat or the nameKey
// store inside it). A scan over 0..63 leading typedefs is flat at 255.
// Round 5, also no closer: the seed through a `char key` local (257), the
// length taken in the for-init or as the loop bound `i < (int)strlen(name)`
// (257, 217), an unsigned length and counter (208), and loops counting the
// length down (257).
// Not exact (255 of 282 bytes strict, 282 compiled; the 0xfa seed store is out of place).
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

// 0x00461cb0. Writing the _fstat call inline keeps the recursion a call;
// through FileTimes VC6 turns it into the loop retail has.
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

// 0x00461d40: fprintf.
int FilePrintf(FILE* file, const char* format, ...)
{
    va_list arguments;
    va_start(arguments, format);
    return vfprintf(file, format, arguments);
}
