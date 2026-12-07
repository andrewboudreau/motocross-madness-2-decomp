// Nonpolymorphic 40-byte fixed-size pool attributed by the retail
// BlockAllocator.cpp literal. The descriptive member names are inferred from
// repeated accesses; they are not recovered original identifiers.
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
