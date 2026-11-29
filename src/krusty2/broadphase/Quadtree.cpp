// Quadtree.cpp -- reconstruction of D:\aardvark\VC\krusty2\Quadtree.cpp (broad phase).
#include "Quadtree.h"

#include <string.h>

extern "C" void qsort(void* base, unsigned int num, unsigned int width,
                      int (*compare)(const void*, const void*));   // 0x00534426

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
    resultArray = 0;
    resultCount = 0;
    field_0x868 = 0;
    resultCapacity = 0;
}

// Tier 3 semantics: field_0x40..0x4c = world rectangle (x0, x1, z0, z1), field_0x50/0x54
// its extents, quantScale = 32768 / max extent (quantization scale), cellSizes[] = cell
// size per depth (0x4000 >> depth) until the cell is no larger than minCell in grid units.
void QuadTree::Init(float x0, float z0, float x1, float z1, float minCell)
{
    rootNode = CreateNode();
    worldMinX = x0;
    worldMaxX = x1;
    worldMinZ = z0;
    worldMaxZ = z1;
    // The extents are kept in locals as well (chained assignment): retail stores z1 - z0 with
    // fst into extentZ and spills the same value for the compare (0x4dc6c0).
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
    queryCursor = 0;
    queryListHead = 0;
    itemSlotIndex = 0;
    sortedCount = 0;
    resultPool = new(__FILE__, 0x73) BlockAllocator(8, 0x1000);
    itemPool = new(__FILE__, 0x74) BlockAllocator(0x14, 0x1000);
}

QuadTreeNode* QuadTree::CreateNode()
{
    return new(__FILE__, 0x7a) QuadTreeNode;
}

// Tier 3: widens this node's Y interval (yCenter = centre, yHalfExtent = half extent)
// to include [y0, y1]; skipped when y0 >= y1.  Arithmetic: c = (hi + lo) * 0.5,
// h = (hi - lo) * 0.5 (0x4dcb92..0x4dcbae).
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

// Same as QuadTreeNode::ExtendY on the root node; retail reloads the root pointer for the
// last store (0x4dce17), which is reproduced by writing the store through rootNode.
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
        DebugFree(resultArray, __FILE__, 0x85);
    if (rootNode)
        delete rootNode;
    delete itemPool;
    delete resultPool;
}

// Tier 3 name: turns a world rectangle (x0, z0)-(x1, z1) into a "locational code" (0xf =
// outside the tree).  Decoded behavior: coordinates are made relative to the tree origin
// (field_0x40/0x48), rejected if outside [0, extent], clamped, quantized with
// quantScale (32768 / extent), and the depth d is the deepest level whose cell size still
// contains the rectangle.  Bits 0..3 = depth, 4..7 = flags (0x10 always, 0x20 if z range
// is not a single cell, 0x40 if x range is not, 0x80 if both).  NOTE the retail clamps
// compare against field_0x40/0x44/0x48/0x4c (the world min/max) even though the values are
// already origin-relative; reproduced as decoded.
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

// Tier 3 name.  Inserts obj into every leaf cell selected by the code's flag bits
// (0x10/0x20/0x40/0x80 = the (x,z), (x,z+cell), (x+cell,z), (x+cell,z+cell) cells at the
// code's depth), creating nodes on the way down and widening their Y interval.
// 620/627: only the x/z spill slots differ (retail homes z at frame 0x2c and x at 0x30,
// VC6 here the reverse; definition, declaration, use, type and name orders do not move
// them).  The children-present branch first, `child = 0` after Grow with one shared
// factory block, cell after x/z, `node = child` before `parentIndex = index`, i before
// bit in the for-init and a `kids` local each move it closer.
// Round 5, flat at 620 (same two slots): unsigned x/z, one declaration for both,
// `cell` first, the ternary as the left addend, `child`/`parentIndex`, `i`/`bit` and
// `node`/`parent` declarations swapped, `level` declared outside the for, the index
// sum reversed.  Worse: cz before cx (607) or z before x (609; both together 614:
// they swap the shifts or the flag tests, never the homes), `fresh` folded into
// `child` (619), `?: 2 : 0` in the index (461), `if (i & 2) cx += cell` forms (43),
// `(i & 2) ? x + cell : x` (23), mask before cx/cz (304).
// 2026-11-29: a folded known-value test (`int ok = 1; if (!ok) return;`) at the top, before
// the loop, at the loop top or before the descent leaves it at 620.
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
        QuadTreeNode* parent = 0;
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
                child = 0;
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

// Tier 3 name.  Re-walks the existing path of every cell selected by `code` and widens
// the Y interval of each node it passes (no nodes are created).  obj (argument 1) is not
// used by the decoded body.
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

// Tier 3 name.  Removes obj from every cell selected by `code`; a leaf whose object
// list becomes empty (RemoveObject returns 0) is deleted and unlinked from its parent.
// 182/331: `node = rootNode` after cx/cz and `level = 0, parent = 0` in the inner
// for-init give retail's `this` in ebp, code in ecx and its rotated outer loop (with
// `parent = 0` as a statement or first in the for-init: 36-46).  Left: VC6 here keeps i
// in edi and cell in edx where retail reads both from their slots, z lands in esi, and
// the slot order differs.
// 2026-11-29 sweep (48 forms), none moves i or cell to their slots: i/bit declared
// together, apart or at function scope, `bit <<= 1, i++` (177), node/parent/index/level
// at function scope, `parent = 0` placements, a found flag against
// `node = kids ? kids[index] : 0; if (!node) break;` (163) or `goto next` (64), and a
// folded known-value test at four places.  Retail homes i at 0x10, level 0x14, bit 0x18,
// cell 0x1c, this 0x20, x 0x24, z 0x28 and index 0x2c and zeroes parent in edi early;
// the difference is VC6's register-allocation weighting of the outer region.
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
        for (level = 0, parent = 0; level <= depth; level++, mask >>= 1) {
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
                parent->children[index] = 0;
        }
    }
}

QuadTreeNode::QuadTreeNode()
{
    itemList = 0;
    children = 0;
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

// Tier 3 semantics.  Adds obj to the first free slot of this node's item-block list,
// appending a new zeroed block (pool element 0x14) when every block is full.
// The block is cleared with memset (VC6 inlines it as xor ecx,ecx + five stores through
// a copy of the pointer).  `prev` is uninitialised when the list is empty; retail loads
// an unrelated stack slot into it on that path (0x4dd165), which VC6 reproduces as is.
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

// Tier 3 semantics.  Clears obj out of the item blocks, freeing blocks that become empty.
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
                    link->objects[i] = 0;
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

// Tier 3 name.  Starts an AABB query over the world rectangle (x0, z0)-(x1, z1): builds the
// list of overlapping nodes in queryListHead and arms the iteration state.  Returns 0 when the
// rectangle misses the tree or a query is already active (flag bit 0).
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
    resultArray = 0;
    stateFlags |= 1;
    g_pQuadTree = this;

    int ix0 = (int)(x0 * quantScale);
    int iz0 = (int)(z0 * quantScale);
    int ix1 = (int)(x1 * quantScale);
    int iz1 = (int)(z1 * quantScale);
    queryCursor = 0;
    itemCursor = 0;
    itemSlotIndex = 0;
    sortedCount = 0;
    if (rootNode)
        queryCursor = rootNode->Gather(0, ix0, iz0, ix1, iz1, 0, 0, 0x4000, leafCellSize);
    queryListHead = queryCursor;
    return 1;
}

// Tier 3 semantics.  Appends to `tail` the cell of every node overlapping the integer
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

// Tier 3 name.  Iterates the objects of the nodes found by BeginQuery, returning each object
// once (the per-query stamp in QuadTreeObject::queryStamp is compared with queryStamp).
QuadTreeObject* QuadTree::NextObject()
{
    if (!(stateFlags & 1))
        return 0;
    if (resultArray != 0)
        return 0;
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
    return 0;
}

// qsort comparator for NextObjectSorted: orders objects by QuadTreeObject::sortKey (+0x06).
static int CompareObjectKey(const void* a, const void* b)
{
    int order = (unsigned short)(*(QuadTreeObject**)a)->sortKey -
                (unsigned short)(*(QuadTreeObject**)b)->sortKey;
    if (order < 0)
        return -1;
    return order != 0;
}

// Tier 3 name.  Like NextObject, but gathers the objects of one node at a time into the
// sorted stack sortedStack (sorted by sortKey) and pops them from the back.
QuadTreeObject* QuadTree::NextObjectSorted()
{
    if (!(stateFlags & 1))
        return 0;
    if (sortedCount)
        return sortedStack[--sortedCount];
    g_pQuadTree = this;
    if (sortedCount != 0)
        return 0;
    while (1) {
        QuadTreeResultLink* cell = queryCursor;
        if (!cell)
            return 0;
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
            return 0;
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
        queryListHead = 0;
        queryCursor = 0;
        itemSlotIndex = 0;
        sortedCount = 0;
        stateFlags &= ~1;
    }
}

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
        cell->next = 0;
        cell->item = this;
        return cell;
    }
    return tail;
}

// Slots 1/2: back-to-front walk relative to the point (x0, z0).  Child k sits at
// (nodeX or nodeX+size, nodeZ or nodeZ+size): index = 2 * xBit + zBit (same as Insert).
// The child that contains the point is visited last (tier 2, decoded from the four
// unrolled orders 0-1-2-3 / 1-0-3-2 / 2-3-0-1 / 3-2-1-0).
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

// 0x004ddce0: debug-realloc the node to 0x24 bytes so the four child pointers live inline
// right behind it (tier 2), and clear them.
QuadTreeNode* QuadTreeNode::Grow()
{
    QuadTreeNode* node = (QuadTreeNode*)DebugRealloc(this, 0x24, __FILE__, 0x690);
    node->children = (QuadTreeNode**)(node + 1);
    node->children[0] = 0;
    node->children[1] = 0;
    node->children[2] = 0;
    node->children[3] = 0;
    return node;
}

// Tier 3 name.  Appends the not-yet-stamped objects of an item-block chain to the result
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

// Tier 3 name: a code is valid when its depth is the deepest level and exactly one flag bit
// (0x10, 0x20, 0x40 or 0x80) is set.
int QuadTree::IsValidCode(unsigned int code)
{
    int depth = code & 0xf;
    int flags = code & 0xf0;
    if (depth == maxDepth && (flags == 0x10 || flags == 0x20 || flags == 0x40 || flags == 0x80))
        return 1;
    return 0;
}
