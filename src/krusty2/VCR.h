// VCR.h
//
// The recorder's ring: 256 buffer slots with three cursors, plus a chained
// list of blocks of (file position, time) pairs. Recording fills slots that
// the recorder's worker thread writes to the VCRtape file; playback has the
// worker read records from the file into slots that the game takes. Slot
// states: 0 free, 1 filled, 2 end of the file reached forward, 3 no earlier
// position (reverse playback).
#ifndef VCR_H
#define VCR_H

struct VCRSlot {
    void* data;                 // DebugMalloc'd buffer
    unsigned int size;          // capacity recorded for data
    int filePosition;           // file offset of a record read back (-1: marker)
    char inUse;                 // set to 1 while the slot is handed out
    char state;                 // 0 free, 1 filled, 2/3 end markers
};

struct VCRPositionBlock {
    int pairs[256][2];          // (file position, time in ms); -1 positions are markers
    VCRPositionBlock* next;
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

    VCRSlot slots[256];
    int writeCursor;                    // last slot handed to the file writer
    int playCursor;                     // last slot handed to playback
    int fillCursor;                     // last slot claimed for filling
    VCRPositionBlock* positionBlocks;    // first pair block
    int positionIndex;                  // pair index in the current block
    int positionBlock;                  // current block number
    int firstPosition;
};

#endif
