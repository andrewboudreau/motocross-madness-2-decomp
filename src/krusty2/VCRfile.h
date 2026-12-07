// VCRfile.h
//
// The recording file. Each handle is either an in-memory file (a chain of
// blocks) or a stdio FILE, chosen by the constructor's first argument.
// bikerace.cpp keeps one (vcrFile), loads a recording into it and
// EventManager saves it; the recorder's worker thread opens, reads, writes,
// seeks and closes handles through it.
#ifndef VCR_FILE_H
#define VCR_FILE_H

#include <stdio.h>

struct VCRFileBlock {
    char data[0x19000];
    VCRFileBlock* next;
};

struct VCRFileEntry {
    //! retail-quirk: nothing sets it, so Close never closes an in-memory handle
    int isOpen;                         // tested and cleared by Close
    char name[0x104];
    char mode[8];                       // fopen-style mode string
    int position;
    int size;
};

class VCRFile {
public:
    VCRFile(int memory, int count);
    ~VCRFile();
    void Load(char* path, char* name);                     // loads `path`
    void Save(char* path);                                 // saves to `path`
    int Open(char* name, char* mode);
    void Close(int handle);
    int Read(void* buffer, int size, int count, int handle);
    int Write(const void* buffer, int size, int count, int handle);
    int Seek(int handle, int offset, int origin);
    int Tell(int handle);
    int IsEndOfFile(int handle);

    int count;                          // at most 2
    VCRFileEntry entries[2];
    VCRFileBlock* blocks[2];
    int memory;
    FILE* files[2];
};

#endif
