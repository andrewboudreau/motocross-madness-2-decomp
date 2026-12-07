// VCR.cpp
//
// The recorder's ring of record slots and its list of recorded file
// positions.

#include "VCR.h"

#include "DebugAlloc.h"

// recorder.cpp passes the slot payload size; each slot gets four extra bytes
// for the size header ClaimRecordSlot writes.
VCR::VCR(unsigned int size)
{
    for (int i = 0; i < 256; i++) {
        void* data = DebugMalloc(size + 4, __FILE__, 29);
        if (data) {
            slots[i].size = size;
            slots[i].data = data;
            slots[i].filePosition = 0;
            slots[i].inUse = 0;
            slots[i].state = 0;
        }
    }
    writeCursor = -1;
    playCursor = -1;
    fillCursor = -1;
    positionBlocks = (VCRPositionBlock*)DebugMalloc(sizeof(VCRPositionBlock), __FILE__, 44);
    positionBlocks->next = 0;
    positionIndex = 0;
    positionBlock = 0;
}

// Frees positionBlock blocks of the chain, as ClearPositions does.
VCR::~VCR()
{
    for (int i = 0; i < 256; i++) {
        if (slots[i].data) DebugFree(slots[i].data, __FILE__, 54);
    }
    if (positionBlocks) {
        VCRPositionBlock* block = positionBlocks;
        int count = positionBlock;
        while (count--) {
            VCRPositionBlock* old = block;
            block = block->next;
            DebugFree(old, __FILE__, 62);
        }
    }
}

// Claims the slot after the write cursor for a `size`-byte payload behind a
// size header, unless that slot is still in state 1.
int VCR::ClaimRecordSlot(unsigned int size, int* index, void** data)
{
    if (slots[NextSlot(fillCursor)].state == 1) return 0;
    AdvanceFillCursor();
    unsigned int needed = size + 4;
    void* buffer = slots[fillCursor].data;
    if (needed > slots[fillCursor].size || !slots[fillCursor].size) {
        if (buffer) DebugFree(buffer, __FILE__, 82);
        buffer = DebugMalloc(needed, __FILE__, 83);
        if (!buffer) return 0;
        slots[fillCursor].size = size;
        slots[fillCursor].data = buffer;
    }
    *(unsigned int*)buffer = size;
    *data = (char*)buffer + 4;
    *index = fillCursor;
    slots[fillCursor].inUse = 1;
    return 1;
}

void VCR::CommitRecordSlot(int index)
{
    slots[index].inUse = 0;
    slots[index].state = 1;
}

// The size written back includes the four-byte header.
void VCR::TakeSlotToWrite(void** data, int* size, int* index)
{
    AdvanceWriteCursor();
    slots[writeCursor].inUse = 1;
    *data = slots[writeCursor].data;
    *size = *(int*)slots[writeCursor].data + 4;
    *index = writeCursor;
}

int VCR::HasSlotToWrite()
{
    if (writeCursor != fillCursor) return slots[NextSlot(writeCursor)].state == 1;
    return 0;
}

int VCR::ClaimReadSlot(unsigned int size, int* index, void** data)
{
    AdvanceFillCursor();
    if (size > slots[fillCursor].size || !slots[fillCursor].size) {
        if (slots[fillCursor].data) DebugFree(slots[fillCursor].data, __FILE__, 149);
        slots[fillCursor].data = DebugMalloc(size, __FILE__, 150);
        if (!slots[fillCursor].data) return 0;
        slots[fillCursor].size = size;
    }
    *data = slots[fillCursor].data;
    *index = fillCursor;
    slots[fillCursor].inUse = 1;
    return 1;
}

void VCR::CommitReadSlot(int position, int index)
{
    slots[index].inUse = 0;
    slots[index].filePosition = position;
    slots[index].state = 1;
}

int VCR::TakePlaybackSlot(void** data, unsigned int* size, int* position, int* index)
{
    if (playCursor >= 0) {
        if (slots[playCursor].state == 2) return 1;
        if (slots[playCursor].state == 3) return 2;
    }
    char state = slots[NextSlot(playCursor)].state;
    if (state != 1 && state != 2 && state != 3) return 4;
    AdvancePlayCursor();
    if (slots[playCursor].state == 2) return 1;
    if (slots[playCursor].state == 3) return 2;
    slots[playCursor].inUse = 1;
    *data = slots[playCursor].data;
    *size = slots[playCursor].size;
    *position = slots[playCursor].filePosition;
    *index = playCursor;
    return 0;
}

void VCR::ReleaseSlot(int index)
{
    slots[index].state = slots[index].inUse = 0;
}

int VCR::HasRoomToRead()
{
    return slots[NextSlot(NextSlot(fillCursor))].state != 1;
}

void VCR::AppendPosition(int position, int timeMs)
{
    VCRPositionBlock* block = positionBlocks;
    int count = positionBlock;
    if (!block) return;
    while (count--) {
        block = block->next;
        if (!block) return;
    }
    if (positionIndex > 255) {
        block->next = (VCRPositionBlock*)DebugMalloc(sizeof(VCRPositionBlock), __FILE__, 237);
        if (!block->next) return;
        block = block->next;
        block->next = 0;
        positionIndex = 0;
        positionBlock++;
    }
    block->pairs[positionIndex][0] = position;
    block->pairs[positionIndex][1] = timeMs;
    positionIndex++;
}

void VCR::ClearPositions()
{
    VCRPositionBlock* block = positionBlocks;
    if (block) {
        int count = positionBlock;
        while (count--) {
            VCRPositionBlock* old = block;
            block = block->next;
            DebugFree(old, __FILE__, 258);
        }
    }
    positionBlocks = (VCRPositionBlock*)DebugMalloc(sizeof(VCRPositionBlock), __FILE__, 261);
    positionBlocks->next = 0;
    positionIndex = 0;
    positionBlock = 0;
}

// Steps the pair cursor back one pair and returns its position (the time
// through `timeMs`).
//! codegen: the null-chain case in the else branch, sharing the final return -> VCR.md#vcrsteppositionback
int VCR::StepPositionBack(int* timeMs)
{
    VCRPositionBlock* block = positionBlocks;
    VCRPositionBlock* previous;
    int count = positionBlock;
    if (block) {
        if (count || positionIndex) {
            while (count--) {
                previous = block;
                block = block->next;
                if (!block) {
                    *timeMs = 0;
                    return 0;
                }
            }
            if (positionIndex > 0) {
                *timeMs = block->pairs[positionIndex - 1][1];
                positionIndex--;
                return block->pairs[positionIndex][0];
            }
            if (positionBlock) {
                positionIndex = 256;
                positionBlock--;
                *timeMs = previous->pairs[255][1];
                positionIndex--;
                return previous->pairs[positionIndex][0];
            }
            *timeMs = positionBlocks->pairs[positionIndex][1];
            return positionBlocks->pairs[positionIndex][0];
        }
    } else {
        *timeMs = 0;
    }
    return 0;
}

// Returns the pair at the cursor, skipping one -1 marker.
//! codegen: the read-out tail written in each branch -> VCR.md#vcrpeekposition
int VCR::PeekPosition(int* timeMs)
{
    VCRPositionBlock* block = positionBlocks;
    int count = positionBlock;
    if (block) {
        while (count--) {
            block = block->next;
            if (!block) {
                *timeMs = 0;
                return 0;
            }
        }
        if (block->pairs[positionIndex][0] == -1) {
            positionIndex++;
            if (positionIndex > 255) {
                block = block->next;
                positionIndex = 0;
                if (!block) return 0;
                *timeMs = block->pairs[positionIndex][1];
                return block->pairs[positionIndex][0];
            }
            *timeMs = block->pairs[positionIndex][1];
            return block->pairs[positionIndex][0];
        }
        *timeMs = block->pairs[positionIndex][1];
        return block->pairs[positionIndex][0];
    } else {
        *timeMs = 0;
    }
    return 0;
}

// Advances the pair cursor until a pair's position equals `position`.
void VCR::SeekPosition(int position)
{
    VCRPositionBlock* block = positionBlocks;
    int count = positionBlock;
    if (!block) return;
    while (count--) {
        block = block->next;
        if (!block) return;
    }
    do {
        positionIndex++;
        if (positionIndex > 255) {
            block = block->next;
            positionIndex = 0;
            positionBlock++;
            if (!block) return;
        }
    } while (block->pairs[positionIndex][0] != position);
}

void VCR::SetFirstPosition(int position)
{
    firstPosition = position;
}

int VCR::GetFirstPosition()
{
    return firstPosition;
}

void VCR::ResetSlots()
{
    for (int i = 0; i < 256; i++) {
        slots[i].inUse = 0;
        slots[i].state = 0;
    }
    writeCursor = -1;
    playCursor = -1;
    fillCursor = -1;
}

void VCR::MarkForwardEnd()
{
    AdvanceFillCursor();
    if (slots[fillCursor].state != 2) slots[fillCursor].state = 2;
}

void VCR::MarkReverseEnd()
{
    AdvanceFillCursor();
    if (slots[fillCursor].state != 3) slots[fillCursor].state = 3;
}

int VCR::AdvanceWriteCursor()
{
    writeCursor++;
    if (writeCursor == 256) writeCursor = 0;
    return 1;
}

int VCR::AdvancePlayCursor()
{
    playCursor++;
    if (playCursor == 256) playCursor = 0;
    return 1;
}

int VCR::AdvanceFillCursor()
{
    fillCursor++;
    if (fillCursor == 256) fillCursor = 0;
    return 1;
}

// The ring successor of `index`.
int VCR::NextSlot(int index)
{
    index++;
    if (index == 256) index = 0;
    return index;
}
