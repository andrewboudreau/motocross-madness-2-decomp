#pragma once

// Nonpolymorphic 0x101c-byte object whose code is attributed by the retail
// D:\aardvark\VC\krusty2\VCR.cpp literal (0x00575848). recorder.cpp code
// allocates it with operator new(0x101c) and constructs it at 0x004e7ad9,
// and destroys and frees it at 0x004e79b0. It has no vtable or RTTI, so the
// class name and every member name are provisional.
//
// The object is a ring of 256 16-byte buffer slots with three cursors, plus
// a chained list of 0x804-byte blocks of (file position, time) pairs. The
// member names describe how recorder.cpp's thread (0x004e6f80, Recorder.cpp)
// uses them: recording fills slots that the thread
// writes to the VCRtape file; playback has the thread read records from the
// file into slots that the game takes. Slot states: 0 free, 1 filled, 2 end
// of the file reached forward, 3 no earlier position (reverse playback).
struct VCRSlot {
    void* data;                 // +0x00, DebugMalloc'd buffer
    unsigned int size;          // +0x04, capacity recorded for data
    int filePosition;           // +0x08: file offset of a record read back (-1: marker)
    char inUse;                 // +0x0c: set to 1 while the slot is handed out
    char state;                 // +0x0d: 0 free, 1 filled, 2/3 end markers
};

struct VCRPositionBlock {
    int pairs[256][2];          // +0x000: (file position, time in ms); -1 positions are markers
    VCRPositionBlock* next;      // +0x800
};

class VCR {
public:
    VCR(unsigned int size);
    ~VCR();
    int ClaimRecordSlot(unsigned int size, int* index, void** data);        // next fill slot, behind a size header
    void CommitRecordSlot(int index);                                        // state 1
    void TakeSlotToWrite(void** data, int* size, int* index);                // advances the write cursor
    int HasSlotToWrite();
    int ClaimReadSlot(unsigned int size, int* index, void** data);          // next fill slot, no header
    void CommitReadSlot(int position, int index);                            // state 1 with the file position
    int TakePlaybackSlot(void** data, unsigned int* size, int* position, int* index); // 0, or 1/2 at an end, 4 when empty
    void ReleaseSlot(int index);                                             // state 0
    int HasRoomToRead();
    void AppendPosition(int position, int timeMs);
    void ClearPositions();
    int StepPositionBack(int* timeMs);
    int PeekPosition(int* timeMs);                                           // skips one -1 marker
    void SeekPosition(int position);
    void SetFirstPosition(int position);                                     // offset after the file header
    int GetFirstPosition();
    void ResetSlots();
    void MarkForwardEnd();                                                   // state 2 on the next fill slot
    void MarkReverseEnd();                                                   // state 3 on the next fill slot
    int AdvanceWriteCursor();
    int AdvancePlayCursor();
    int AdvanceFillCursor();
    int NextSlot(int index);                                                 // ring successor

    VCRSlot slots[256];          // +0x0000
    int writeCursor;                    // +0x1000: last slot handed to the file writer
    int playCursor;                     // +0x1004: last slot handed to playback
    int fillCursor;                     // +0x1008: last slot claimed for filling
    VCRPositionBlock* positionBlocks;    // +0x100c: first pair block
    int positionIndex;                  // +0x1010: pair index in the current block
    int positionBlock;                  // +0x1014: current block number
    int firstPosition;                  // +0x1018
};
