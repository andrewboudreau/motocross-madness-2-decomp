// QuadTreeDeclarations.h
//
// The quadtree's classes and the records they link, declared apart from
// Quadtree.h so that EcoSystem can use the tree without CollisionObject.h.
#ifndef QUAD_TREE_DECLARATIONS_H
#define QUAD_TREE_DECLARATIONS_H
class QuadTreeObject;
class BlockAllocator;
class QuadTreeNode;

// One block of a node's object list: a link and four object slots.
struct QuadTreeItemLink {
    QuadTreeItemLink* next;
    QuadTreeObject* objects[4];
};


// A cell of a query's result list: a node whose objects the query returns.
struct QuadTreeResultLink {
    QuadTreeResultLink* next;
    QuadTreeNode* item;
};

class QuadTreeNode {
public:
    virtual ~QuadTreeNode();
    // The walks for drawing: they visit the node's children back to front from
    // the point (x0, z0). nodeX, nodeZ: the node's corner; size: half its size.
    // The first hands each node's objects to the tree's CollectItems, the second
    // links every node that holds objects into a result list (VisibilityQuadTreeNode's
    // Traverse calls it for a child that is wholly visible).
    virtual void AppendItemsBackToFront(int x0, int z0, int nodeX, int nodeZ, int size);
    virtual QuadTreeResultLink* GatherNodesBackToFront(int x0, int z0, QuadTreeResultLink* tail,
                                                       int nodeX, int nodeZ, int size);

    QuadTreeNode();
    void AddObject(QuadTreeObject* obj);
    int RemoveObject(QuadTreeObject* obj);                       // 0: the node is empty
    QuadTreeResultLink* Gather(QuadTreeResultLink* tail, int x0, int z0, int x1, int z1,
                               int nodeX, int nodeZ, int size, int minSize);
    QuadTreeResultLink* GatherAll(QuadTreeResultLink* tail);
    QuadTreeNode* Grow();
    void ExtendY(float y0, float y1);                            // takes [y0, y1] into the height interval

    QuadTreeNode** children;       // child array [4]
    QuadTreeItemLink* itemList;    // object list head
    float yCenter;                // centre of the height interval of the objects below
    float yHalfExtent;                // half its height; -FLT_MAX while empty
};

class QuadTree {
public:
    virtual ~QuadTree();
    virtual QuadTreeNode* CreateNode();                 // makes a node of the tree's kind

    void Reset();
    unsigned int ComputeCode(float x0, float z0, float x1, float z1);
    void Insert(QuadTreeObject* obj, unsigned int code, float y0, float y1);
    void UpdateRange(QuadTreeObject* obj, unsigned int code, float y0, float y1);
    void Remove(QuadTreeObject* obj, unsigned int code);
    void ExtendRootY(float y0, float y1);                        // the same on the root node
    int BeginQuery(float x0, float z0, float x1, float z1);
    QuadTreeObject* NextObject();
    QuadTreeObject* NextObjectSorted();
    void RestartQuery();
    void EndQuery();
    void CollectItems(QuadTreeItemLink* link);
    int IsValidCode(unsigned int code);
    void Init(float x0, float z0, float x1, float z1, float minCell);

    int maxDepth;  // the deepest level
    int leafCellSize;  // the cell size at the deepest level
    float quantScale;  // world units to the 15-bit grid
    int cellSizes[12];  // the cell size of each level, in grid units
    float worldMinX;                // the world rectangle
    float worldMaxX;
    float worldMinZ;
    float worldMaxZ;
    float extentX;                // x extent
    float extentZ;                // z extent
    int field_0x58;
    QuadTreeNode* rootNode;
    BlockAllocator* itemPool;        // the nodes' item blocks
    BlockAllocator* resultPool;        // the cells of query results
    unsigned int stateFlags;         // 1: a query is running; 2: the tree is being torn down
    unsigned short queryStamp;  // marks the objects the current query has returned
    unsigned short pad_0x6e;      // not used
    QuadTreeResultLink* queryListHead;  // the nodes the query found
    QuadTreeResultLink* queryCursor;  // the node being read
    int itemSlotIndex;  // the next slot of the item block being read
    QuadTreeItemLink* itemCursor;  // the item block being read
    int sortedCount;  // objects left in sortedStack
    QuadTreeObject* sortedStack[500]; // one node's objects, sorted, for NextObjectSorted
    int liveNodeCount;                 // nodes alive
    int statsId;                     // the debug overlay's "QuadTree" lines; -1: none yet
    int objectCount;  // objects in the tree, each counted once
    int field_0x860;
    QuadTreeObject** resultArray;    // where CollectItems puts the objects
    int field_0x868;
    int resultCount;
    int resultCapacity;
};

extern float g_quadTreeInvScale;     // 1 / quantScale set by Init
// The persistent collision tree and the current traversal can differ.
extern QuadTree* g_collisionQuadTree; // VisibilityQuadTree lifetime
extern QuadTree* g_pQuadTree;        // the "current" tree

#endif
