#ifndef VCR_FILE_H
#define VCR_FILE_H

#include <stdio.h>

// Nonpolymorphic recording file object whose code is attributed by the retail
// D:\aardvark\VC\krusty2\VCRfile.cpp literal (0x00575868). bikerace.cpp code
// constructs it with (1, 2) and stores it at the view's +0x1a8 (0x00418fab),
// loads a recording into it (0x00418fda), and destroys and frees it at
// 0x0041d020; EventManager saves it with 0x00524d00. recorder.cpp code opens,
// reads, writes, seeks and closes handles through it. It has no vtable or
// RTTI, so the class name and every member name are provisional.
//
// Each handle is either an in-memory file (a chain of 0x19000-byte blocks)
// or a stdio FILE, chosen by the constructor's first argument.
struct VCRFileBlock {
    char data[0x19000];
    VCRFileBlock* next;
};

struct VCRFileEntry {
    int isOpen;                         // tested and cleared by 0x00525000; nothing sets it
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
    int Open(char* name, char* mode);                      // open
    void Close(int handle);                                 // close
    int Read(void* buffer, int size, int count, int handle);       // read
    int Write(const void* buffer, int size, int count, int handle); // write
    int Seek(int handle, int offset, int origin);          // seek
    int Tell(int handle);                                  // tell
    int IsEndOfFile(int handle);                                  // end of file

    int count;                          // at most 2
    VCRFileEntry entries[2];
    VCRFileBlock* blocks[2];
    int memory;
    FILE* files[2];
};

#endif
