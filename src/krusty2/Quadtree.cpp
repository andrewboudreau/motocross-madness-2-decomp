// Quadtree.cpp
//
// The collision quadtree: filing objects under their cells and taking them
// out again, the rectangle queries that return them, and the back-to-front
// walks the scene's tree draws with.
#include "Quadtree.h"

#include <string.h>

extern "C" void qsort(void* base, unsigned int num, unsigned int width,
                      int (*compare)(const void*, const void*));

QuadTree* g_pQuadTree;
float g_quadTreeInvScale;

short QuadTreeObject::ComputeSortKey()
{
    return -1;
}

void QuadTree::Reset()
{
    g_pQuadTree = this;
    liveNodeCount = 0;
    statsId = -1;
    stateFlags &= ~2;
    objectCount = 0;
    field_0x860 = 0;
    resultArray = NULL;
    resultCount = 0;
    field_0x868 = 0;
    resultCapacity = 0;
}

// Sets the tree over the world rectangle (x0, z0)-(x1, z1). Positions are
// quantised to a 15-bit grid over the larger extent; each level halves the
// cell, down to the first cell no larger than minCell (twelve levels at most).
//! codegen: the extents assigned in a chain and kept in locals -> QUADTREE.md#quadtreeinit
void QuadTree::Init(float x0, float z0, float x1, float z1, float minCell)
{
    rootNode = CreateNode();
    worldMinX = x0;
    worldMaxX = x1;
    worldMinZ = z0;
    worldMaxZ = z1;
    float spanX = extentX = x1 - x0;
    float spanZ = extentZ = z1 - z0;

    quantScale = 32768.0f / (spanX > spanZ ? spanX : spanZ);
    g_quadTreeInvScale = 1.0f / quantScale;

    int limit = (int)(minCell * quantScale);
    int cell = 0x8000;
    maxDepth = 0;
    do {
        cell >>= 1;
        cellSizes[maxDepth] = cell;
        maxDepth++;
    } while (maxDepth < 12 && cell > limit);
    maxDepth--;
    leafCellSize = cellSizes[maxDepth];

    stateFlags &= ~1;
    queryStamp = 0;
    queryCursor = NULL;
    queryListHead = NULL;
    itemSlotIndex = 0;
    sortedCount = 0;
    resultPool = new(__FILE__, 115) BlockAllocator(8, 0x1000);
    itemPool = new(__FILE__, 116) BlockAllocator(0x14, 0x1000);
}

QuadTreeNode* QuadTree::CreateNode()
{
    return new(__FILE__, 122) QuadTreeNode;
}

// Widens the node's height interval to take in [y0, y1]; an empty range
// (y0 >= y1) leaves it as it is.
inline void QuadTreeNode::ExtendY(float y0, float y1)
{
    if (y0 < y1) {
        float lo = yCenter - yHalfExtent;
        float hi = yHalfExtent + yCenter;
        if (y0 < lo)
            lo = y0;
        if (y1 > hi)
            hi = y1;
        yCenter = (hi + lo) * 0.5f;
        yHalfExtent = (hi - lo) * 0.5f;
    }
}

// ExtendY on the root node.
//! codegen: the last store goes through rootNode -> QUADTREE.md#quadtreeextendrooty
inline void QuadTree::ExtendRootY(float y0, float y1)
{
    QuadTreeNode* node = rootNode;
    if (y0 < y1) {
        float lo = node->yCenter - node->yHalfExtent;
        float hi = node->yHalfExtent + node->yCenter;
        if (y0 < lo)
            lo = y0;
        if (y1 > hi)
            hi = y1;
        node->yCenter = (hi + lo) * 0.5f;
        rootNode->yHalfExtent = (hi - lo) * 0.5f;
    }
}

QuadTree::~QuadTree()
{
    g_pQuadTree = this;
    stateFlags |= 2;
    if (resultArray)
        DebugFree(resultArray, __FILE__, 133);
    if (rootNode)
        delete rootNode;
    delete itemPool;
    delete resultPool;
}

// Turns the world rectangle (x0, z0)-(x1, z1) into a tree code: 0xf when it
// lies outside the tree, else the level and grid corner of the block of two by
// two cells, each about the rectangle's size, that covers it. Bits 0-3 hold the
// level, bits 4-7 the cells of the block it covers: 0x10 the corner cell, 0x20
// the next in z, 0x40 the next in x, 0x80 the diagonal one.
//! retail-quirk: clamps the origin-relative corners against the world min and max
unsigned int QuadTree::ComputeCode(float x0, float z0, float x1, float z1)
{
    x0 -= worldMinX;
    z0 -= worldMinZ;
    x1 -= worldMinX;
    z1 -= worldMinZ;

    if (x1 < 0.0f || x0 > extentX || z1 < 0.0f || z0 > extentZ)
        return 0xf;

    if (x0 < worldMinX)
        x0 = worldMinX;
    if (x1 > worldMaxX)
        x1 = worldMaxX;
    if (z0 < worldMinZ)
        z0 = worldMinZ;
    if (z1 > worldMaxZ)
        z1 = worldMaxZ;

    int ix0 = (int)(x0 * quantScale);
    int iz0 = (int)(z0 * quantScale);
    int ix1 = (int)(x1 * quantScale) + 1;
    int iz1 = (int)(z1 * quantScale) + 1;
    int spanX = ix1 - ix0;
    int spanZ = iz1 - iz0;

    int depth = 0;
    for (; depth <= maxDepth; depth++) {
        int cell = cellSizes[depth];
        if (spanX >= cell || spanZ >= cell)
            break;
    }
    if (depth > maxDepth)
        depth = maxDepth;

    int size = cellSizes[depth];
    int mask = ~(size - 1);
    ix1 &= mask;
    ix0 &= mask;
    iz0 &= mask;
    iz1 &= mask;
    if ((ix1 - ix0 > size || iz1 - iz0 > size) && depth != 0) {
        mask = ~(size * 2 - 1);
        depth--;
        ix0 &= mask;
        ix1 &= mask;
        iz0 &= mask;
        iz1 &= mask;
    }

    unsigned int flags = 0x10;
    if (iz1 != iz0)
        flags = 0x30;
    if (ix1 != ix0)
        flags |= 0x40;
    if ((flags & 0x60) == 0x60)
        flags |= 0x80;

    if (ix0 >= 0x8000)
        ix0 = 0x7fff;
    if (iz0 >= 0x8000)
        iz0 = 0x7fff;
    return (((ix0 << 12) | iz0) << 5) | flags | depth;
}

// Files obj under each cell the code selects, creating the nodes on the way
// down and widening their height intervals.
//! nonmatching -> QUADTREE.md#quadtreeinsert
void QuadTree::Insert(QuadTreeObject* obj, unsigned int code, float y0, float y1)
{
    if (code == 0xf)
        return;

    objectCount++;
    g_pQuadTree = this;
    obj->queryStamp = 0;

    int depth = code & 0xf;
    int x = (code >> 17) & 0x7ff8;
    int z = (code >> 5) & 0x7ff8;
    int cell = cellSizes[depth];

    unsigned int bit;
    int i;
    for (i = 0, bit = 0x10; i < 4; i++, bit <<= 1) {
        if (!(code & bit))
            continue;

        QuadTreeNode* node = rootNode;
        QuadTreeNode* parent = NULL;
        ExtendRootY(y0, y1);

        int cx = x + ((i & 2) ? cell : 0);
        int cz = z + ((i & 1) ? cell : 0);
        int mask = 0x4000;
        int parentIndex;
        QuadTreeNode* child;
        for (int level = 0; level <= depth; level++, mask >>= 1) {
            int index = ((cx & mask) ? 1 : 0) * 2 + ((cz & mask) ? 1 : 0);
            QuadTreeNode** kids = node->children;
            if (kids) {
                child = kids[index];
            } else {
                if (node == rootNode)
                    rootNode = node = node->Grow();
                else
                    node = node->Grow();
                if (parent)
                    parent->children[parentIndex] = node;
                child = NULL;
            }
            if (!child) {
                QuadTreeNode* fresh = CreateNode();
                node->children[index] = fresh;
                child = fresh;
            }
            child->ExtendY(y0, y1);
            parent = node;
            node = child;
            parentIndex = index;
        }
        child->AddObject(obj);
    }
}

// Widens the height intervals along the existing path to each cell the code
// selects; no node is created. obj is not used.
void QuadTree::UpdateRange(QuadTreeObject* obj, unsigned int code, float y0, float y1)
{
    if (code == 0xf)
        return;
    if (y0 > y1)
        return;

    int depth = code & 0xf;
    int x = (code >> 17) & 0x7ff8;
    int z = (code >> 5) & 0x7ff8;
    int cell = cellSizes[depth];

    unsigned int bit = 0x10;
    for (int i = 0; i < 4; i++, bit <<= 1) {
        if (!(code & bit))
            continue;

        QuadTreeNode* node = rootNode;
        ExtendRootY(y0, y1);

        int cx = x + ((i & 2) ? cell : 0);
        int cz = z + ((i & 1) ? cell : 0);
        int mask = 0x4000;
        for (int level = 0; level <= depth; level++, mask >>= 1) {
            QuadTreeNode** kids = node->children;
            if (!kids)
                break;
            int index = ((cx & mask) ? 1 : 0) * 2 + ((cz & mask) ? 1 : 0);
            node = kids[index];
            node->ExtendY(y0, y1);
        }
    }
}

// Takes obj out of each cell the code selects; a node left with no objects and
// no children is deleted and unlinked from its parent.
//! nonmatching -> QUADTREE.md#quadtreeremove
void QuadTree::Remove(QuadTreeObject* obj, unsigned int code)
{
    if (code == 0xf)
        return;

    objectCount--;
    g_pQuadTree = this;

    int depth = code & 0xf;
    int x = (code >> 17) & 0x7ff8;
    int z = (code >> 5) & 0x7ff8;
    int cell = cellSizes[depth];

    unsigned int bit = 0x10;
    for (int i = 0; i < 4; i++, bit <<= 1) {
        if (!(code & bit))
            continue;

        QuadTreeNode* node;
        QuadTreeNode* parent;
        int cx = x + ((i & 2) ? cell : 0);
        int cz = z + ((i & 1) ? cell : 0);
        node = rootNode;
        int mask = 0x4000;
        int index;
        bool found = true;
        int level;
        for (level = 0, parent = NULL; level <= depth; level++, mask >>= 1) {
            index = ((cx & mask) ? 1 : 0) * 2 + ((cz & mask) ? 1 : 0);
            parent = node;
            QuadTreeNode** kids = node->children;
            if (!kids || !(node = kids[index])) {
                found = false;
                break;
            }
        }
        if (!found)
            continue;

        if (!node->RemoveObject(obj)) {
            if (node)
                delete node;
            if (parent)
                parent->children[index] = NULL;
        }
    }
}

QuadTreeNode::QuadTreeNode()
{
    itemList = NULL;
    children = NULL;
    g_pQuadTree->liveNodeCount++;
    yCenter = 0.0f;
    yHalfExtent = -3.402823466e+38f;
}

QuadTreeNode::~QuadTreeNode()
{
    QuadTreeItemLink* link = itemList;
    if (children) {
        for (int i = 0; i < 4; i++) {
            if (children[i])
                delete children[i];
        }
    }
    if (!(g_pQuadTree->stateFlags & 2)) {
        while (link) {
            QuadTreeItemLink* next = link->next;
            g_pQuadTree->itemPool->Free(link);
            link = next;
        }
    }
    g_pQuadTree->liveNodeCount--;
}

// Puts obj in the first free slot of the node's item blocks, appending a
// cleared block when all are full.
//! retail-quirk: prev is left uninitialised for an empty list -> QUADTREE.md#quadtreenodeaddobject
void QuadTreeNode::AddObject(QuadTreeObject* obj)
{
    QuadTreeItemLink* prev;
    QuadTreeItemLink* link;
    for (link = itemList; link; link = link->next) {
        for (int i = 0; i < 4; i++) {
            if (!link->objects[i]) {
                link->objects[i] = obj;
                return;
            }
        }
        prev = link;
    }

    QuadTreeItemLink* fresh = (QuadTreeItemLink*)g_pQuadTree->itemPool->Alloc();
    memset(fresh, 0, sizeof(QuadTreeItemLink));
    fresh->objects[0] = obj;
    if (!itemList)
        itemList = fresh;
    else
        prev->next = fresh;
}

// Clears obj out of the item blocks, freeing blocks that become empty.
// Returns nonzero while the node still holds objects or has a child.
int QuadTreeNode::RemoveObject(QuadTreeObject* obj)
{
    QuadTreeItemLink* prev;
    QuadTreeItemLink* link = itemList;
    if (link) {
        do {
            int empty = 1;
            int found = 0;
            for (int i = 0; i < 4; i++) {
                QuadTreeObject* object = link->objects[i];
                if (object == obj) {
                    link->objects[i] = NULL;
                    found = 1;
                } else if (object) {
                    empty = 0;
                }
            }
            if (empty) {
                if (link == itemList)
                    itemList = link->next;
                else
                    prev->next = link->next;
                g_pQuadTree->itemPool->Free(link);
            }
            if (found)
                break;
            prev = link;
            link = link->next;
        } while (link);
    }
    if (!itemList) {
        QuadTreeNode** kids = children;
        if (!kids || (!kids[0] && !kids[1] && !kids[2] && !kids[3]))
            return 0;
    }
    return 1;
}

// Starts a query over the world rectangle (x0, z0)-(x1, z1): lists the nodes
// that overlap it in queryListHead and sets up the reading position. Returns 0
// when the rectangle misses the tree or a query is already running.
int QuadTree::BeginQuery(float x0, float z0, float x1, float z1)
{
    x0 -= worldMinX;
    x1 -= worldMinX;
    z0 -= worldMinZ;
    z1 -= worldMinZ;
    if (x1 < x0) {
        float t = x1;
        x1 = x0;
        x0 = t;
    }
    if (z1 < z0) {
        float t = z1;
        z1 = z0;
        z0 = t;
    }
    if (x1 < 0.0f || x0 > extentX || z1 < 0.0f || z0 > extentZ)
        return 0;
    if (stateFlags & 1)
        return 0;

    queryStamp++;
    resultArray = NULL;
    stateFlags |= 1;
    g_pQuadTree = this;

    int ix0 = (int)(x0 * quantScale);
    int iz0 = (int)(z0 * quantScale);
    int ix1 = (int)(x1 * quantScale);
    int iz1 = (int)(z1 * quantScale);
    queryCursor = NULL;
    itemCursor = NULL;
    itemSlotIndex = 0;
    sortedCount = 0;
    if (rootNode)
        queryCursor = rootNode->Gather(NULL, ix0, iz0, ix1, iz1, 0, 0, 0x4000, leafCellSize);
    queryListHead = queryCursor;
    return 1;
}

// Appends to `tail` the cell of every node overlapping the integer
// rectangle (x0, z0)-(x1, z1); a node whose cell (origin nodeX/nodeZ, half size `size`)
// lies completely inside the rectangle contributes its whole subtree via GatherAll.
// Recursion stops (the node itself is appended) once size < minSize.
QuadTreeResultLink* QuadTreeNode::Gather(QuadTreeResultLink* tail, int x0, int z0, int x1, int z1,
                                         int nodeX, int nodeZ, int size, int minSize)
{
    QuadTreeNode* self = this;
    if (size >= minSize) {
        for (int i = 0; i < 4; i++) {
            if (!children)
                continue;
            QuadTreeNode* child = children[i];
            if (!child)
                continue;
            int cx = ((i & 2) ? size : 0) + nodeX;
            int cz = ((i & 1) ? size : 0) + nodeZ;
            if (x0 > cx + size || x1 < cx || z0 > cz + size || z1 < cz)
                continue;
            if (cx >= x0 && cx + size <= x1 && cz >= z0 && cz + size <= z1)
                tail = child->GatherAll(tail);
            else
                tail = child->Gather(tail, x0, z0, x1, z1, cx, cz, size >> 1, minSize);
        }
    }
    QuadTreeResultLink* cell = (QuadTreeResultLink*)g_pQuadTree->resultPool->Alloc();
    cell->item = self;
    cell->next = tail;
    return cell;
}

QuadTreeResultLink* QuadTreeNode::GatherAll(QuadTreeResultLink* tail)
{
    QuadTreeNode* self = this;
    for (int i = 0; i < 4; i++) {
        if (children && children[i])
            tail = children[i]->GatherAll(tail);
    }
    QuadTreeResultLink* cell = (QuadTreeResultLink*)g_pQuadTree->resultPool->Alloc();
    cell->item = self;
    cell->next = tail;
    return cell;
}

// Returns the next object of the nodes BeginQuery found, each object once (the
// objects carry the stamp of the last query that returned them).
QuadTreeObject* QuadTree::NextObject()
{
    if (!(stateFlags & 1))
        return NULL;
    if (resultArray != NULL)
        return NULL;
    g_pQuadTree = this;
    while (queryCursor) {
        if (!itemCursor) {
            itemCursor = queryCursor->item->itemList;
            if (!itemCursor) {
                queryCursor = queryCursor->next;
                continue;
            }
        }
        for (;;) {
            while (itemSlotIndex < 4) {
                QuadTreeObject* obj = itemCursor->objects[itemSlotIndex++];
                if (obj && obj->queryStamp != (short)queryStamp) {
                    obj->queryStamp = queryStamp;
                    return obj;
                }
            }
            itemSlotIndex = 0;
            itemCursor = itemCursor->next;
            if (!itemCursor)
                break;
        }
        queryCursor = queryCursor->next;
    }
    return NULL;
}

// qsort comparator for NextObjectSorted: orders objects by sortKey.
static int CompareObjectKey(const void* a, const void* b)
{
    int order = (unsigned short)(*(QuadTreeObject**)a)->sortKey -
                (unsigned short)(*(QuadTreeObject**)b)->sortKey;
    if (order < 0)
        return -1;
    return order != 0;
}

// Like NextObject, but gathers the objects of one node at a time into
// sortedStack, sorts them by sortKey and pops them from the back.
QuadTreeObject* QuadTree::NextObjectSorted()
{
    if (!(stateFlags & 1))
        return NULL;
    if (sortedCount)
        return sortedStack[--sortedCount];
    g_pQuadTree = this;
    if (sortedCount != 0)
        return NULL;
    while (1) {
        QuadTreeResultLink* cell = queryCursor;
        if (!cell)
            return NULL;
        if (!itemCursor) {
            itemCursor = cell->item->itemList;
            if (itemCursor) {
                do {
                    while (itemSlotIndex < 4) {
                        QuadTreeObject* obj = itemCursor->objects[itemSlotIndex++];
                        if (obj && obj->queryStamp != (short)queryStamp) {
                            obj->queryStamp = queryStamp;
                            if (sortedCount < 500) {
                                sortedStack[sortedCount] = obj;
                                sortedCount++;
                                obj->ComputeSortKey();
                            }
                        }
                    }
                    itemSlotIndex = 0;
                    itemCursor = itemCursor->next;
                } while (itemCursor);
                switch (sortedCount) {
                case 0:
                case 1:
                    break;
                case 2:
                    if ((unsigned short)sortedStack[0]->sortKey >
                        (unsigned short)sortedStack[1]->sortKey) {
                        QuadTreeObject* t = sortedStack[0];
                        sortedStack[0] = sortedStack[1];
                        sortedStack[1] = t;
                    }
                    break;
                default:
                    qsort(sortedStack, sortedCount, 4, CompareObjectKey);
                    break;
                }
            }
        }
        queryCursor = queryCursor->next;
        if (sortedCount)
            return sortedStack[--sortedCount];
        if (!queryCursor)
            return NULL;
    }
}

void QuadTree::RestartQuery()
{
    queryCursor = queryListHead;
    itemSlotIndex = 0;
    queryStamp++;
    sortedCount = 0;
}

void QuadTree::EndQuery()
{
    if (stateFlags & 1) {
        resultPool->Reset();
        queryListHead = NULL;
        queryCursor = NULL;
        itemSlotIndex = 0;
        sortedCount = 0;
        stateFlags &= ~1;
    }
}

// The back-to-front walks: from the point (x0, z0), each visits a node's
// children farthest first, so the child that holds the point comes last. Child
// k's corner is nodeX (+ size when k & 2) and nodeZ (+ size when k & 1), as in
// Insert. This one links every node that holds objects after `tail`.
QuadTreeResultLink* QuadTreeNode::GatherNodesBackToFront(int x0, int z0, QuadTreeResultLink* tail,
                                                         int nodeX, int nodeZ, int size)
{
    int midX = nodeX + size;
    int midZ = nodeZ + size;
    size >>= 1;
    if (children) {
        if (x0 >= midX) {
            if (z0 >= midZ) {
                if (children[0]) tail = children[0]->GatherNodesBackToFront(x0, z0, tail, nodeX, nodeZ, size);
                if (children[1]) tail = children[1]->GatherNodesBackToFront(x0, z0, tail, nodeX, midZ, size);
                if (children[2]) tail = children[2]->GatherNodesBackToFront(x0, z0, tail, midX, nodeZ, size);
                if (children[3]) tail = children[3]->GatherNodesBackToFront(x0, z0, tail, midX, midZ, size);
            } else {
                if (children[1]) tail = children[1]->GatherNodesBackToFront(x0, z0, tail, nodeX, midZ, size);
                if (children[0]) tail = children[0]->GatherNodesBackToFront(x0, z0, tail, nodeX, nodeZ, size);
                if (children[3]) tail = children[3]->GatherNodesBackToFront(x0, z0, tail, midX, midZ, size);
                if (children[2]) tail = children[2]->GatherNodesBackToFront(x0, z0, tail, midX, nodeZ, size);
            }
        } else if (z0 >= midZ) {
            if (children[2]) tail = children[2]->GatherNodesBackToFront(x0, z0, tail, midX, nodeZ, size);
            if (children[3]) tail = children[3]->GatherNodesBackToFront(x0, z0, tail, midX, midZ, size);
            if (children[0]) tail = children[0]->GatherNodesBackToFront(x0, z0, tail, nodeX, nodeZ, size);
            if (children[1]) tail = children[1]->GatherNodesBackToFront(x0, z0, tail, nodeX, midZ, size);
        } else {
            if (children[3]) tail = children[3]->GatherNodesBackToFront(x0, z0, tail, midX, midZ, size);
            if (children[2]) tail = children[2]->GatherNodesBackToFront(x0, z0, tail, midX, nodeZ, size);
            if (children[1]) tail = children[1]->GatherNodesBackToFront(x0, z0, tail, nodeX, midZ, size);
            if (children[0]) tail = children[0]->GatherNodesBackToFront(x0, z0, tail, nodeX, nodeZ, size);
        }
    }
    if (itemList) {
        QuadTreeResultLink* cell = (QuadTreeResultLink*)g_pQuadTree->resultPool->Alloc();
        if (tail)
            tail->next = cell;
        cell->next = NULL;
        cell->item = this;
        return cell;
    }
    return tail;
}

// The same walk, handing each node's objects to the tree's CollectItems.
void QuadTreeNode::AppendItemsBackToFront(int x0, int z0, int nodeX, int nodeZ, int size)
{
    int midX = nodeX + size;
    int midZ = nodeZ + size;
    size >>= 1;
    if (children) {
        if (x0 >= midX) {
            if (z0 >= midZ) {
                if (children[0]) children[0]->AppendItemsBackToFront(x0, z0, nodeX, nodeZ, size);
                if (children[1]) children[1]->AppendItemsBackToFront(x0, z0, nodeX, midZ, size);
                if (children[2]) children[2]->AppendItemsBackToFront(x0, z0, midX, nodeZ, size);
                if (children[3]) children[3]->AppendItemsBackToFront(x0, z0, midX, midZ, size);
            } else {
                if (children[1]) children[1]->AppendItemsBackToFront(x0, z0, nodeX, midZ, size);
                if (children[0]) children[0]->AppendItemsBackToFront(x0, z0, nodeX, nodeZ, size);
                if (children[3]) children[3]->AppendItemsBackToFront(x0, z0, midX, midZ, size);
                if (children[2]) children[2]->AppendItemsBackToFront(x0, z0, midX, nodeZ, size);
            }
        } else if (z0 >= midZ) {
            if (children[2]) children[2]->AppendItemsBackToFront(x0, z0, midX, nodeZ, size);
            if (children[3]) children[3]->AppendItemsBackToFront(x0, z0, midX, midZ, size);
            if (children[0]) children[0]->AppendItemsBackToFront(x0, z0, nodeX, nodeZ, size);
            if (children[1]) children[1]->AppendItemsBackToFront(x0, z0, nodeX, midZ, size);
        } else {
            if (children[3]) children[3]->AppendItemsBackToFront(x0, z0, midX, midZ, size);
            if (children[2]) children[2]->AppendItemsBackToFront(x0, z0, midX, nodeZ, size);
            if (children[1]) children[1]->AppendItemsBackToFront(x0, z0, nodeX, midZ, size);
            if (children[0]) children[0]->AppendItemsBackToFront(x0, z0, nodeX, nodeZ, size);
        }
    }
    g_pQuadTree->CollectItems(itemList);
}

// Reallocates the node with room for its four child pointers right behind it,
// and clears them.
QuadTreeNode* QuadTreeNode::Grow()
{
    QuadTreeNode* node = (QuadTreeNode*)DebugRealloc(this, 0x24, __FILE__, 1680);
    node->children = (QuadTreeNode**)(node + 1);
    node->children[0] = NULL;
    node->children[1] = NULL;
    node->children[2] = NULL;
    node->children[3] = NULL;
    return node;
}

// Appends the not-yet-stamped objects of an item-block chain to the result
// array resultArray (capacity resultCapacity, count resultCount).
void QuadTree::CollectItems(QuadTreeItemLink* link)
{
    for (; link; link = link->next) {
        QuadTreeObject** slot = link->objects;
        for (int i = 0; i < 4; i++) {
            if (resultCount >= resultCapacity)
                return;
            QuadTreeObject* obj = *slot++;
            if (obj && obj->queryStamp != (short)queryStamp) {
                obj->queryStamp = queryStamp;
                resultArray[resultCount] = obj;
                resultCount++;
            }
        }
    }
}

// A code is valid when its level is the deepest one and it selects exactly one
// cell (one of the bits 0x10, 0x20, 0x40 and 0x80).
int QuadTree::IsValidCode(unsigned int code)
{
    int depth = code & 0xf;
    int flags = code & 0xf0;
    if (depth == maxDepth && (flags == 0x10 || flags == 0x20 || flags == 0x40 || flags == 0x80))
        return 1;
    return 0;
}
