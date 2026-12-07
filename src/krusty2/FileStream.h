#ifndef FILE_STREAM_H
#define FILE_STREAM_H

#include <stdio.h>

// The stream textures load from: 0x00461600 returns the read position,
// 0x00461640 reads `count` items of `size` bytes and returns how many it
// read. Both follow +0x1c to the innermost stream first.
class ResourceManager;

class FileStream {
public:
    FileStream(ResourceManager* manager);
    ~FileStream();
    int Open(const char* path, const char* mode, int encoded); // opens `path`
    int Seek(int offset, int origin, int flag); // seeks
    int Tell();
    int Read(void* buffer, int size, int count);
    int ReadByte();              // reads a byte
    int ReadLine(char* buffer, int size); // reads a line (CarProcedural.cpp)
    int GetFileTimes(int* time, int* size); // _fstat times (SceneManager 0x004ea0fd)
    // 1 when `path` opens and passes 0x00460db0's check; the
    // file is closed again (ResourceManager.cpp passes it to 0x00460f50).
    int IsValidFile(const char* path);
    // The archive holding `name` (its offset and length go to
    // +0x130 and +0x04), or 0 (FileStream.cpp).
    FileStream* FindArchive(const char* name);
    int CheckHeader();              // checks the "FAOE" header
    int SetBufferSize(int unused);    // binary mode
    int Write(const void* buffer, int size, int count); // writes
    int WriteByte(int c);         // writes a byte
    int WriteHeader(const char* path); // writes the header, keyed by the name
    // Recursive accessor; SelectSection inlines its outer steps.
    void ResetTextMode()
    {
        if (innerStream)
            innerStream->ResetTextMode();
        else
            textMode = nameKey;
    }
    // 0x0043e9e0 (out-of-line copy): the text-mode byte.
    char GetTextMode()
    {
        if (innerStream)
            return innerStream->GetTextMode();
        return textMode;
    }
    // 0x0043e9b0 (out-of-line copy): sets the text-mode byte.
    void SetTextMode(char mode)
    {
        if (innerStream)
            innerStream->SetTextMode(mode);
        else
            textMode = mode;
    }
    // 0x004e9960 (out-of-line copy after ResourceManager.cpp's code):
    // the innermost stream's encoded flag (+0x08).
    int IsEncoded()
    {
        if (innerStream)
            return innerStream->IsEncoded();
        return fileEncoded;
    }
    // 0x00430ff0 (out-of-line copy): whether the stream is at its end: past
    // its length within the inner stream, else the buffer is drained and the
    // file is at end-of-file.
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
    char nameKey;                             // key derived from the file name (0x00461b90)
    int sliceLength;                          // length within the inner stream (0: to its end)
    int fileEncoded;                          // 1: the file is encoded
    int keyStartOffset;                       // offset where Seek last restarted the key (0x00461340)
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
