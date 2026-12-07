#ifndef QUAD_TREE_DECLARATIONS_H
#define QUAD_TREE_DECLARATIONS_H
class QuadTreeObject;
class BlockAllocator;
class QuadTreeNode;

// One block of a node's object list: next link + 4 object slots (pool element 0x14).
struct QuadTreeItemLink {
    QuadTreeItemLink* next;
    QuadTreeObject* objects[4];
};


// Query result cell (pool element 8).
struct QuadTreeResultLink {
    QuadTreeResultLink* next;
    QuadTreeNode* item;
};

class QuadTreeNode {
public:
    virtual ~QuadTreeNode();                                     // 0x004dd0a0 -> core 0x004dd0c0
    // Slots 1/2 (VisibilityQuadTreeNode's vtable 0x00558e08 keeps both entries) walk the
    // node's four children back to front relative to the point (x0, z0); the child order is
    // decoded in the .cpp (tier 2).  Arguments: query point, node origin, node half size.
    // Provisional names: slot 1 hands each node's item list to QuadTree::CollectItems,
    // slot 2 links every node that holds items into the result list (VisibilityQuadTreeNode's
    // Traverse calls it for fully visible children).
    virtual void AppendItemsBackToFront(int x0, int z0, int nodeX, int nodeZ, int size);   // 0x004ddab0 (ret 0x14)
    virtual QuadTreeResultLink* GatherNodesBackToFront(int x0, int z0, QuadTreeResultLink* tail,
                                                       int nodeX, int nodeZ, int size);    // 0x004dd7a0 (ret 0x18)

    QuadTreeNode();
    void AddObject(QuadTreeObject* obj);                         // 0x004dd130 (ret 4)
    int RemoveObject(QuadTreeObject* obj);                       // 0x004dd1b0 (ret 4)
    QuadTreeResultLink* Gather(QuadTreeResultLink* tail, int x0, int z0, int x1, int z1,
                               int nodeX, int nodeZ, int size, int minSize);   // 0x004dd3e0 (ret 0x24)
    QuadTreeResultLink* GatherAll(QuadTreeResultLink* tail);     // 0x004dd4f0 (ret 4)
    QuadTreeNode* Grow();
    void ExtendY(float y0, float y1);                            // inlined at 0x4dcb58 / 0x4dcc3f

    QuadTreeNode** children;       // child array [4]
    QuadTreeItemLink* itemList;    // object list head
    float yCenter;                // ctor 0
    float yHalfExtent;                // ctor -FLT_MAX (0xff7fffff)
};

class QuadTree {
public:
    virtual ~QuadTree();                                         // 0x004dda90 -> core 0x004dc840
    virtual QuadTreeNode* CreateNode();                 // 0x004dc7e0 node factory

    void Reset();
    unsigned int ComputeCode(float x0, float z0, float x1, float z1); // 0x004dc8c0 (ret 0x10)
    void Insert(QuadTreeObject* obj, unsigned int code, float y0, float y1); // 0x004dcac0 (ret 0x10)
    void UpdateRange(QuadTreeObject* obj, unsigned int code, float y0, float y1); // 0x004dcd40 (ret 0x10)
    void Remove(QuadTreeObject* obj, unsigned int code);         // 0x004dcf20 (ret 8)
    void ExtendRootY(float y0, float y1);                        // inlined at 0x4dcb58 / 0x4dcdca
    int BeginQuery(float x0, float z0, float x1, float z1);      // 0x004dd270 (ret 0x10)
    QuadTreeObject* NextObject();
    QuadTreeObject* NextObjectSorted();
    void RestartQuery();
    void EndQuery();
    void CollectItems(QuadTreeItemLink* link);                   // 0x004ddd20 (ret 4)
    int IsValidCode(unsigned int code);                          // 0x004ddd90 (ret 4)
    void Init(float x0, float z0, float x1, float z1, float minCell); // 0x004dc670 (ret 0x14)

    // Layout (tier 2: offsets seen in the bodies; names tier 3 where commented).
    int maxDepth;  // Init loop count-1 of the cell table; ComputeCode clamps depth to it; IsValidCode compares depth with it
    int leafCellSize;  // Init: = cellSizes[maxDepth]; passed as minSize to root Gather in BeginQuery
    float quantScale;  // Init: 32768 / max(extentX, extentZ); multiplies world coords into the 15-bit grid
    int cellSizes[12];  // Init: cellSizes[d] = 0x4000 >> d; indexed by depth in Insert/Remove/ComputeCode
    float worldMinX;                // world rectangle min x (Init arg 1)
    float worldMaxX;                // max x (Init arg 3)
    float worldMinZ;                // min z (Init arg 2)
    float worldMaxZ;                // max z (Init arg 4)
    float extentX;                // x extent
    float extentZ;                // z extent
    int field_0x58;
    QuadTreeNode* rootNode;        // root node (dtor calls its deleting dtor)
    BlockAllocator* itemPool;        // pool of QuadTreeItemLink (0x14 elements)
    BlockAllocator* resultPool;        // pool of QuadTreeResultLink (8 byte elements)
    unsigned int stateFlags;         // bit 1 (2) = tree is being torn down
    unsigned short queryStamp;  // ++ in BeginQuery/RestartQuery; compared with QuadTreeObject stamp (maxDepth) to return each object once
    unsigned short pad_0x6e;      // no retail access: only word accesses to +0x6c (queryStamp)
    QuadTreeResultLink* queryListHead;  // BeginQuery stores the Gather result; RestartQuery copies it to the cursor
    QuadTreeResultLink* queryCursor;  // current result cell iterated by NextObject/NextObjectSorted
    int itemSlotIndex;  // 0..3 index into the current item block, reset to 0 per block
    QuadTreeItemLink* itemCursor;  // current QuadTreeItemLink block of the cell being iterated
    int sortedCount;  // number of entries in the sorted stack sortedStack; popped with --
    QuadTreeObject* sortedStack[500]; // sorted-query object stack (0x1f4 entries max)
    int liveNodeCount;                 // live node count (QuadTreeNode ctor++/dtor--)
    int statsId;                     // -1 from Reset; VisibilityQuadTree::PrepareGeometry takes a
                                     // profiler log line into it for its "QuadTree" Memory/PrepareGeometry lines
    int objectCount;  // Insert ++ / Remove -- (once per call, not per cell)
    int field_0x860;
    QuadTreeObject** resultArray;    // result array, freed with debug delete (line 0x85) by the dtor
    int field_0x868;
    int resultCount;                 // result count
    int resultCapacity;                 // result capacity
};

extern float g_quadTreeInvScale;     // 1 / quantScale set by Init
// The persistent collision tree and the current traversal can differ.
extern QuadTree* g_collisionQuadTree; // VisibilityQuadTree lifetime
extern QuadTree* g_pQuadTree;        // the "current" tree

#endif
