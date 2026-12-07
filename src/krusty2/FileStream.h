// FileStream.h
//
// The buffered file stream: a file of its own, or a slice of an archive read
// through an inner stream, either of them possibly "FAOE"-encoded.
#ifndef FILE_STREAM_H
#define FILE_STREAM_H

#include <stdio.h>

class ResourceManager;

// The stream the game reads and writes its files through (textures among
// them). Every method first follows the inner streams to the innermost one.
class FileStream {
public:
    FileStream(ResourceManager* manager);
    ~FileStream();
    int Open(const char* path, const char* mode, int encoded); // opens `path`
    int Seek(int offset, int origin, int flag); // seeks
    int Tell();                  // the read position
    int Read(void* buffer, int size, int count); // reads `count` items of `size` bytes; returns how many it read
    int ReadByte();              // reads a byte
    int ReadLine(char* buffer, int size); // reads a line (CarProcedural.cpp)
    int GetFileTimes(int* time, int* size); // _fstat times (SceneManager.cpp)
    // 1 when `path` opens and starts with the header; the file is closed
    // again (ResourceManager.cpp passes the answer to Open).
    int IsValidFile(const char* path);
    // The archive holding `name` (its offset and length go to sliceOffset and
    // sliceLength), or 0.
    FileStream* FindArchive(const char* name);
    int CheckHeader();              // checks the "FAOE" header
    int SetBufferSize(int unused);    // binary mode
    int Write(const void* buffer, int size, int count); // writes
    int WriteByte(int c);         // writes a byte
    int WriteHeader(const char* path); // writes the header, keyed by the name
    // Restarts the innermost stream's running key from its name key.
    //! codegen: a recursive in-class inline; callers inline its outer steps -> FILESTREAM.md#the-inline-accessors
    void ResetTextMode()
    {
        if (innerStream)
            innerStream->ResetTextMode();
        else
            textMode = nameKey;
    }
    // The text-mode byte.
    char GetTextMode()
    {
        if (innerStream)
            return innerStream->GetTextMode();
        return textMode;
    }
    // Sets the text-mode byte.
    void SetTextMode(char mode)
    {
        if (innerStream)
            innerStream->SetTextMode(mode);
        else
            textMode = mode;
    }
    // The innermost stream's encoded flag.
    int IsEncoded()
    {
        if (innerStream)
            return innerStream->IsEncoded();
        return fileEncoded;
    }
    // Whether the stream is at its end: past its length within the inner
    // stream, else the buffer is drained and the file is at end-of-file.
    int AtEnd()
    {
        if (innerStream) {
            if (sliceLength > 0 && Tell() >= sliceOffset + sliceLength)
                return 1;
            return innerStream->AtEnd();
        }
        if (bufferPos != bufferEnd)
            return 0;
        return feof(fileHandle);
    }

    char headerByte1;                         // 'A', second byte of the "FAOE" header
    char textMode;                            // text mode; the running key of an encoded file
    char headerByte0;                         // 'F', first header byte
    char nameKey;                             // key derived from the file name (Open, WriteHeader)
    int sliceLength;                          // length within the inner stream (0: to its end)
    int fileEncoded;                          // 1: the file is encoded
    int keyStartOffset;                       // offset where Seek last restarted the key
    int headerSize;                           // header size before the data (4 when encoded)
    FILE* fileHandle;                         // the open file
    char headerByte3;                         // 'E', fourth header byte
    unsigned char field_0x019[0x1c - 0x19];
    FileStream* innerStream;        // inner stream
    char headerByte2;                         // 'O', third header byte
    char readBuffer[0x124 - 0x21];            // read buffer
    char* bufferPos;                          // buffer position
    char* bufferEnd;                          // buffer end
    ResourceManager* archives;         // the archives (constructor argument)
    int sliceOffset;                          // start offset in the inner stream
};

#endif
