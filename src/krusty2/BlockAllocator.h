// BlockAllocator.h
//
// A pool of fixed-size elements carved out of blocks it allocates as needed.
// Freed elements and the blocks Reset keeps are used again.
#ifndef BLOCK_ALLOCATOR_H
#define BLOCK_ALLOCATOR_H

class BlockAllocator {
public:
    BlockAllocator(unsigned int elementSize, unsigned int blockSize);
    ~BlockAllocator();
    void* Alloc();
    void Free(void* p);
    void Reset();
private:
    struct Block {
        Block* next;
    };

    struct FreeElement {
        FreeElement* next;
    };

    int AllocateBlock();
    void Clear();
    int elementsPerBlock;
    Block* firstBlock;                // active block-chain head
    Block* lastBlock;                 // active block-chain tail
    Block* spareBlocks;               // blocks retained by Reset
    int nextElementIndex;             // sequential index in lastBlock
    unsigned int elementSize;
    unsigned int blockSize;           // including the next-block link
    FreeElement* freeElements;        // intrusive free-list head
    unsigned int reservedBytes;       // blockSize charged per new block
    unsigned int allocatedBytes;      // elementSize charged per Alloc
};

#endif
