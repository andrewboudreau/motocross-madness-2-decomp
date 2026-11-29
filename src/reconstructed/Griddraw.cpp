// Griddraw.cpp -- reconstruction of part of D:\aardvark\VC\krusty2\Griddraw.cpp.
// See Griddraw.h and docs/GRIDDRAW.md.

#include "TrackGameGlobal.h"
#include "TrackGame.h"
#include "Griddraw.h"
#include "Camera.h"
#include "../krusty2/visibility/VisibilityClipper.h"

#include <float.h>
#include <string.h>

#include "DebugAlloc.h"
#include "TextureMap.h"
#include "ManagedTexture.h"
#include "LightEmitter.h"
#include "D3DConstants.h"

// Per-TU vector constants (tier 2, the shape documented in docs/LZW.md):
// four dynamic initializers (0x004807c0..0x004808fb, listed first in this
// TU's .CRT$XCU entries 0x00566224..0x00566230) build (0,0,0), (1,0,0),
// (0,1,0) and (0,0,1) into 0x006754c0, 0x006754d0, 0x00677900 and
// 0x006754b0. Nothing else in the TU reads them.
struct GridConstVec3 {
    float x, y, z;
    GridConstVec3(float x_, float y_, float z_) { x = x_; y = y_; z = z_; }
};
static const GridConstVec3 kVec3Zero = GridConstVec3(0.0f, 0.0f, 0.0f);
static const GridConstVec3 kVec3XAxis = GridConstVec3(1.0f, 0.0f, 0.0f);
static const GridConstVec3 kVec3YAxis = GridConstVec3(0.0f, 1.0f, 0.0f);
static const GridConstVec3 kVec3ZAxis = GridConstVec3(0.0f, 0.0f, 1.0f);

// Row offsets into 16 x 16 and 17 x 17 grids. Tier 2: the same two tables
// precede each of the Grid*.cpp files' own data (0x0056c0c8, 0x0056c174,
// 0x0056c2ac), so they are per-TU statics from a shared header.
static int g_gridRow16[17] = {
    0x00, 0x10, 0x20, 0x30, 0x40, 0x50, 0x60, 0x70, 0x80,
    0x90, 0xa0, 0xb0, 0xc0, 0xd0, 0xe0, 0xf0, 0x100,
};
static int g_gridRow17[18] = {
    0x00, 0x11, 0x22, 0x33, 0x44, 0x55, 0x66, 0x77, 0x88,
    0x99, 0xaa, 0xbb, 0xcc, 0xdd, 0xee, 0xff, 0x110, 0x121,
};

// Griddraw's own initialised data (0x0056c200..0x0056c287).
int g_gridLevels = 9;                                   // 0x0056c200
float g_gridDrawNormalScale = 1.0f / 12.0f;             // 0x0056c204
// 0x0056c208: offset of the first cell of each 4 x 4 block in a 16 x 16
// grid, in quadrant (Z) order.
int g_gridQuadCell[16] = {
    0x00, 0x04, 0x40, 0x44, 0x08, 0x0c, 0x48, 0x4c,
    0x80, 0x84, 0xc0, 0xc4, 0x88, 0x8c, 0xc8, 0xcc,
};
// 0x0056c248: Z-order index of each 4 x 4 cell.
int g_gridQuadOrder[16] = {
    0, 1, 4, 5, 2, 3, 6, 7, 8, 9, 12, 13, 10, 11, 14, 15,
};

// Defined with Terrain's data (0x0068a300 / 0x0068a304); tier 3 names.
extern int g_gridDrawMemory;      // bytes held by node vertex buffers
extern int g_gridDrawFrameCount;  // top-level node visits
extern int g_gridDrawMemoryPeak;  // 0x0068a2fc, high-water mark of g_gridDrawMemory
int g_gridBoxTests;               // 0x0068a084, box tests this frame
float FastSqrt(float x);         // 0x00460b50

int g_gridSize = 1 << (g_gridLevels - 1);               // 0x0067a684 ($E 0x0047ddb0)
GridVertexCache g_gridVertexCache;                      // 0x00677910 ($E 0x0047dde0)

GridEdge g_gridEdges[17 * 17];                          // 0x006754e0
int g_gridOriginX;                                      // 0x006754dc (texture origin, set by 0x0047f210)
int g_gridOriginZ;                                      // 0x0067a688
// The triangle index list being built (0x0067a68c; 0xd8c bytes up to the
// next known global, so at most 578 triangles).
unsigned short g_gridIndices[0xd8c / 2];
int g_gridEdgesBuilt;                                   // 0x0067b418
int g_gridExtraBytes;                                   // 0x0067b424 bytes of per-node extra data

// 0x0047de20
void GridVertexCache::Reset(DrawableGridNode* newNode)
{
    node = newNode;
    count = 0;
    minY = FLT_MAX;
    maxY = -FLT_MAX;
    if (++stamp == 0) {
        for (int i = 0; i < 17 * 17; i++) {
            slots[i].stamp = 0;
            slots[i].index = 0;
        }
        stamp++;
    }
    if (node == 0)
        memset(vertices, 0, sizeof(vertices));
}

// 0x0047de90. Not exact (1069 of 1194 bytes, 1187 compiled: VC6 keeps x, z and the
// slot index in esi, ebp and edi where retail has ebp, edi and esi;
// docs/GRIDDRAW.md forms tried)
// Index of vertex (x, z) of the current node in the vertex list, appending
// it on first use this frame. The first vertex of a node latches the
// node's parameters.
int GridVertexCache::GetVertex(int x, int z)
{
    int i = g_gridRow17[z] + x;
    if (slots[i].stamp < stamp) {
        if (count == 0) {
            originX = node->gridX;
            originZ = node->gridZ;
            shift = node->shift;
            cells = node->block->cells;
            reliefScale = node->reliefScale;
            texOriginV = node->data->texOriginV;
            texOriginU = node->data->texOriginU;
            texStep = node->data->texStep;
            field_0x2d54 = count;
            scale = node->terrain->gridCellSize;
            minY = FLT_MAX;
            maxY = -FLT_MAX;
            lowestQualityOverride = node->terrain->lowestQualityOverride;
            unlitColor = node->terrain->field_0xc9c;
            unlitSpecular = node->terrain->field_0xca0;
            detailTexScale = g_gridDrawNormalScale;
            if (node->level == 1)
                detailTexScale = g_gridDrawNormalScale * 16.0f;
        }
        vertices[count].x = (float)((originX + x) << shift) * scale;
        vertices[count].z = (float)((originZ + z) << shift) * scale;
        int base = node->block->baseHeight;
        vertices[count].y = ((float)(cells[i].height - base) * node->reliefScale + base) * node->heightScale * scale;
        if (vertices[count].y < minY)
            minY = vertices[count].y;
        if (vertices[count].y > maxY)
            maxY = vertices[count].y;
        if (node->data->b2) {
            if (node->reliefScale < 0.0) {
                vertices[count].nx = -cells[i].normal[0] * (1.0f / 127.0f);
                vertices[count].ny = cells[i].normal[1] * (1.0f / 127.0f);
                vertices[count].nz = -cells[i].normal[2] * (1.0f / 127.0f);
            } else {
                vertices[count].nx = cells[i].normal[0] * (1.0f / 127.0f);
                vertices[count].ny = cells[i].normal[1] * (1.0f / 127.0f);
                vertices[count].nz = cells[i].normal[2] * (1.0f / 127.0f);
            }
        } else if (lowestQualityOverride) {
            vertices[count].packed = 0;
            vertices[count].u = ((x - g_gridOriginX) * texStep + texOriginU) * 0.9375f + 0.03125f;
            vertices[count].v = ((z - g_gridOriginZ) * texStep + texOriginV) * 0.9375f + 0.03125f;
            vertices[count].ny = (x - g_gridOriginX) * detailTexScale;
            vertices[count].nz = (z - g_gridOriginZ) * detailTexScale;
        } else {
            vertices[count].ny = unlitColor;
            vertices[count].nz = unlitSpecular;
            vertices[count].u = ((x - g_gridOriginX) * texStep + texOriginU) * 0.9375f + 0.03125f;
            vertices[count].v = ((z - g_gridOriginZ) * texStep + texOriginV) * 0.9375f + 0.03125f;
            vertices[count].packed = ((x - g_gridOriginX) << 16) + (z - g_gridOriginZ);
        }
        slots[i].index = count;
        slots[i].stamp = stamp;
        count++;
    }
    return slots[i].index;
}

// 0x0047e340: the two neighbours (x0, z0) and (x1, z1) a vertex at (x, z)
// interpolates between at a given subdivision step.
void FindEdgeNeighbours(int x, int z, int h, int v, int maskX, int maskZ, GridEdge* out)
{
    if (!v) {
        if (z & h) {
            out->x0 = x - h;
            out->z0 = z;
            out->x1 = x + h;
            out->dir0 = 4;
            out->z1 = z;
            out->dir1 = 1;
        } else {
            out->x0 = x;
            out->z0 = z - h;
            out->x1 = x;
            out->dir0 = 8;
            out->z1 = z + h;
            out->dir1 = 2;
        }
    } else if (((z - v) & maskZ) == ((x - h) & maskX)) {
        out->x0 = x + h;
        out->z0 = z - v;
        out->x1 = x - h;
        out->dir0 = 4;
        out->z1 = z + v;
        out->dir1 = 2;
    } else {
        out->x0 = x - h;
        out->z0 = z - v;
        out->x1 = x + h;
        out->dir0 = 8;
        out->z1 = z + v;
        out->dir1 = 1;
    }
}

// 0x0047e430: one subdivision level of the edge table. Retail loads the row
// offset before x (`mov edx, [ebp]; add edx, esi`), which only a copy of x as
// the inner loop variable reproduces.
void BuildEdgeLevel(int half, int start, int step, int rowStep)
{
    int z = start;
    int row = 0;
    for (; z <= 16; z += rowStep, row++) {
        int x;
        if (start == 0)
            x = (row & 1) ? 0 : half;
        else
            x = half;
        for (int n = x; n <= 16; n += step)
            FindEdgeNeighbours(n, z, half, start, step, rowStep, &g_gridEdges[g_gridRow17[z] + n]);
    }
}

// 0x0047e4d0: builds every subdivision level of the edge table, then
// stores each entry's own grid x and z (once, from the first constructor).
static void BuildEdgeTable()
{
    int half = 1;
    int step = 2;
    int rowStep = 1;
    while (half < 16) {
        BuildEdgeLevel(half, 0, step, rowStep);
        rowStep <<= 1;
        BuildEdgeLevel(half, half, step, rowStep);
        half <<= 1;
        step <<= 1;
    }
    for (int z = 0; z <= 16; z++) {
        for (int x = 0; x <= 16; x++) {
            g_gridEdges[g_gridRow17[z] + x].x = x;
            g_gridEdges[g_gridRow17[z] + x].z = z;
        }
    }
}

// 0x0047e540
DrawableGridNode::DrawableGridNode(int stream, int loadChildren, GridNode* parent, GridTerrain* terrain, int level,
                                   int shift, int x, int z, int index, int boundsMin, int boundsMax)
{
    this->terrain = terrain;
    if (g_gridEdgesBuilt == 0) {
        BuildCurveTables();
        BuildEdgeTable();
        for (int i = 0; i < 17 * 17; i++)
            this->terrain->vertexRetestStamps[i] = 0;
        g_gridEdgesBuilt = 1;
    }
    children = 0;
    childOffsets = 0;
    block = 0;
    childMask = 0;
    data = 0;
    extra = 0;
    this->parent = parent;
}

// Every component of `v` below `limit`. Read through the reference, the
// components are reloaded after their stores (retail 0x0047e600's `fstp
// extent.y` followed by a reload); a direct test keeps extent.y on the x87
// stack.
static inline int GridExtentBelow(const TerrainVec3& v, float limit)
{
    return v.x < limit && v.y < limit && v.z < limit;
}

// 0x0047e600: reads the node header from the stream, allocates the draw
// data (with per-block records when any of the 16 header words is not an
// 0xfffe/0xffff marker), computes the bounding box and, when asked, creates
// the child nodes through virtual slot 2.
DrawableGridNode* DrawableGridNode::ReadNode(FileStream* stream, int loadChildren,
                                             DrawableGridNode* parent, int level, int shift,
                                             int x, int z, int index, float* boundsMin,
                                             float* boundsMax)
{
    int header;
    int words[16];
    int i;

    stream->Read(&reliefScale, 4, 1);
    stream->Read(&heightScale, 4, 1);
    stream->Read(&minHeight, 4, 1);
    stream->Read(&maxHeight, 4, 1);
    stream->Read(&maxError, 2, 1);
    this->level = level;
    this->shift = shift;
    gridX = x;
    gridZ = z;
    childIndex = index;
    if (boundsMin && boundsMax) {
        float fx = (float)x;
        if (fx < boundsMin[0])
            boundsMin[0] = fx;
        float fz = (float)z;
        if (fz < boundsMin[2])
            boundsMin[2] = fz;
        if (fx > boundsMax[0])
            boundsMax[0] = fx;
        if (fz > boundsMax[2])
            boundsMax[2] = fz;
        if (minHeight < boundsMin[1])
            boundsMin[1] = minHeight;
        if (maxHeight > boundsMax[1])
            boundsMax[1] = maxHeight;
    }
    stream->Read(&blockIndex, 2, 1);
    block = terrain->blocks[blockIndex];
    stream->Read(&header, 4, 1);
    stream->Read(words, 4, 16);
    for (i = 0; i < 16; i++) {
        if ((words[i] & 0xfffe) != 0xfffe) {
            // One block: the draw data, sixteen GridBlockRanges, the
            // GridNodeExtra and its sixteen GridBlockRecords.
            data = (GridNodeDrawData*)DebugCalloc(1, 0x540, __FILE__, 687);
            data->blockRanges = data + 1;
            extra = (GridNodeExtra*)((GridBlockRange*)data->blockRanges + 16);
            extra->blockRecords = (GridBlockRecord*)(extra + 1);
            for (int j = 0; j < 16; j++) {
                extra->blockRecords[j].textureReference = words[j];
                extra->blockRecords[j].texture = 0;
            }
            goto allocated;
        }
    }
    data = (GridNodeDrawData*)DebugCalloc(1, 0x1c0, __FILE__, 698);
    data->blockRanges = 0;
    extra = (GridNodeExtra*)(data + 1);
    extra->blockRecords = 0;
allocated:
    extra->textureReference = header;
    extra->builtTexture = 0;
    data->vertexBuffer = 0;
    data->vertexBufferBytes = 0;
    data->indexBufferBytes = 0;
    data->vertexCount = 0;
    data->indexCount = 0;
    data->indexBuffer = 0;
    data->b1 = 1;
    data->testFrame = 0;
    data->lowerErrorLimit = 0xffff;
    data->previousLowerErrorLimit = 0xffff;
    data->upperErrorLimit = 0;
    data->previousUpperErrorLimit = 0;
    data->b0 = 0;
    data->triangleCount = 0;
    data->childTriangleCount = 0;
    data->inverseErrorScale = 1.0f;
    data->b3 = 0;
    data->b2 = terrain->useVertexNormals & 1;
    stream->Read(extra, 4, 1);
    if (extra->byteCount) {
        extra->data = DebugMalloc(extra->byteCount, __FILE__, 732);
        g_gridExtraBytes += extra->byteCount;
        stream->Read(extra->data, extra->byteCount, 1);
    }
    stream->Read(&field_0x2b, 1, 1);
    stream->Read(&childListOffset, 4, 1);
    data->inverseErrorScale = 1.0f / (heightScale * reliefScale);
    if (data->inverseErrorScale < 0.0f)
        data->inverseErrorScale = -data->inverseErrorScale;
    memset(data, 0, sizeof(data->vertexFlags));
    data->visibleBlockMask = 0;
    data->gridMinX = (float)(gridX << this->shift);
    data->gridMinZ = (float)(gridZ << this->shift);
    data->gridMaxX = (float)(16 << this->shift) + data->gridMinX;
    data->gridMaxZ = (float)(16 << this->shift) + data->gridMinZ;
    center.x = (data->gridMaxX + data->gridMinX) * terrain->gridCellSize * 0.5f;
    center.y = (maxHeight + minHeight) * terrain->gridCellSize * 0.5f;
    center.z = (data->gridMaxZ + data->gridMinZ) * terrain->gridCellSize * 0.5f;
    // The minimums are copied before the products: as the newer leaves they
    // load first (`fld min; fmul cell`), where the members written in place
    // load the cell size first (docs/VC6_OPERAND_ORDER.md section 1.2).
    float minX = data->gridMinX;
    float minY = minHeight;
    extent.x = center.x - terrain->gridCellSize * minX;
    extent.y = center.y - terrain->gridCellSize * minY;
    if (GridExtentBelow(extent, 0.1f))
        extent = TerrainVec3(0.1f, 0.1f, 0.1f);
    extent.z = center.z - data->gridMinZ * terrain->gridCellSize;
    if (parent)
        terrain = parent->terrain;
    ReadExtraData(stream);
    if (loadChildren && childListOffset) {
        childOffsets = new (__FILE__, 776) int[256];
        children = new (__FILE__, 777) GridNode*[256];
        stream->Seek(terrain->childTableOffset + childListOffset, 0, 1);
        stream->Read(childOffsets, 0x400, 1);
        for (i = 0; i < 256; i++) {
            if (childOffsets[i]) {
                stream->Seek(terrain->childTableOffset + childOffsets[i], 0, 1);
                children[i] = CreateChildNode(stream, loadChildren, this, this->level - 1, this->shift - 4,
                                              (gridX + i % 16) * 16, (gridZ + i / 16) * 16, i,
                                              boundsMin, boundsMax);
            } else {
                children[i] = 0;
            }
        }
    }
    return this;
}

// 0x0047ec60
DrawableGridNode::~DrawableGridNode()
{
    if (data)
        delete data;
}

// 0x0047ecc0: AgeManager eviction callback (registered by 0x0047f210 and
// 0x0047f840 with the node as owner): frees both vertex buffers and marks
// the node for a rebuild.
int EvictNodeBuffers(void* owner, int)
{
    GridNodeDrawData* drawData = ((DrawableGridNode*)owner)->data;
    if (drawData->vertexBuffer) {
        g_gridDrawMemory -= drawData->vertexBufferBytes;
        DebugFree(drawData->vertexBuffer, __FILE__, 816);
        drawData->vertexBuffer = 0;
        drawData->vertexCount = 0;
        drawData->vertexBufferBytes = 0;
    }
    if (drawData->indexBuffer) {
        g_gridDrawMemory -= drawData->indexBufferBytes;
        DebugFree(drawData->indexBuffer, __FILE__, 823);
        drawData->indexBuffer = 0;
        drawData->indexCount = 0;
        drawData->indexBufferBytes = 0;
    }
    drawData->ageEntry.size = 0;
    drawData->previousLowerErrorLimit = 0;
    drawData->lowerErrorLimit = 0;
    drawData->triangleCount = 0;
    drawData->previousUpperErrorLimit = 0xffff;
    drawData->upperErrorLimit = 0xffff;
    drawData->b0 = 0;
    drawData->b1 = 1;
    return 1;
}

// 0x0047edb0: releases the vertex buffers of this node (and, when asked, of
// every descendant) and takes its count out of the parent's total.
void DrawableGridNode::ReleaseVertexBuffers(int recurse)
{
    if (parent) {
        ((DrawableGridNode*)parent)->data->childTriangleCount -= data->childTriangleCount + data->triangleCount;
        if (((DrawableGridNode*)parent)->data->childTriangleCount < 0)
            ((DrawableGridNode*)parent)->data->childTriangleCount = 0;
    }
    data->triangleCount = 0;
    data->b1 = 1;
    data->b0 = 0;
    if (recurse && children) {
        for (int i = 0; i < 256; i++) {
            if (children[i])
                ((DrawableGridNode*)children[i])->ReleaseVertexBuffers(recurse);
        }
    }
    if (data->vertexBuffer) {
        g_gridDrawMemory -= data->vertexBufferBytes;
        DebugFree(data->vertexBuffer, __FILE__, 858);
        data->vertexBuffer = 0;
        data->vertexCount = 0;
        data->vertexBufferBytes = 0;
    }
    if (data->indexBuffer) {
        g_gridDrawMemory -= data->indexBufferBytes;
        DebugFree(data->indexBuffer, __FILE__, 865);
        data->indexBuffer = 0;
        data->indexCount = 0;
        data->indexBufferBytes = 0;
    }
    if (data->childTriangleCount != 0)
        data->childTriangleCount = 0;
    data->previousLowerErrorLimit = 0;
    data->lowerErrorLimit = 0;
    data->previousUpperErrorLimit = 0xffff;
    data->upperErrorLimit = 0xffff;
    if (data->ageEntry.size) {
        terrain->ageManager->Unregister(&data->ageEntry);
        data->ageEntry.size = 0;
    }
}

// 0x0047ef70
int DrawableGridNode::WalkVisibleFromRoot()
{
    return WalkVisibleQuadrants(0, 0, 16, 0);
}

// 0x0047ef80: walks the visible quadrants of this node (8-cell, then 4-cell
// blocks) down to the child nodes, rebuilds a dirty node's vertex buffer at
// the top-level call and adds the node's count to its parent's total.
// `size` is halved in place; the 8-cell branch restores 16 so the top-level
// rebuild below still runs (retail jumps straight into it from there).
int DrawableGridNode::WalkVisibleQuadrants(int x, int z, int size, int quad)
{
    if (childMask == 0)
        return 1;
    if (size == 16)
        g_gridDrawFrameCount++;
    if (children != 0 && !data->b0) {
        size >>= 1;
        if (size == 8) {
            data->childTriangleCount = 0;
            if (childMask & 2)
                WalkVisibleQuadrants(x, z, 8, 0);
            if (childMask & 4)
                WalkVisibleQuadrants(x + 8, z, 8, 4);
            if (childMask & 8)
                WalkVisibleQuadrants(x, z + 8, 8, 8);
            if (childMask & 0x10)
                WalkVisibleQuadrants(x + 8, z + 8, 8, 12);
            size = 16;
        } else if (size == 4) {
            if (childMask & (0x20 << quad))
                WalkVisibleQuadrants(x, z, 4, quad);
            if (childMask & (0x40 << quad))
                WalkVisibleQuadrants(x + 4, z, 4, quad + 1);
            if (childMask & (0x80 << quad))
                WalkVisibleQuadrants(x, z + 4, 4, quad + 2);
            if (childMask & (0x100 << quad))
                WalkVisibleQuadrants(x + 4, z + 4, 4, quad + 3);
        } else {
            for (int j = 0; j < 64; j += 16) {
                for (int i = 0; i < 4; i++) {
                    DrawableGridNode* child = (DrawableGridNode*)children[g_gridQuadCell[quad] + i + j];
                    if (child && child->childMask)
                        child->WalkVisibleQuadrants(0, 0, 16, 0);
                }
            }
        }
    }
    if (size == 16 && data->b1) {
        int before = data->childTriangleCount + data->triangleCount;
        if (data->b3)
            RebuildBlockBuffers();
        else
            RebuildWholeNodeBuffers();
        int after = data->childTriangleCount + data->triangleCount;
        if ((before >= 2 && after < 2) || (before < 2 && after >= 2)) {
            if (parent)
                ((DrawableGridNode*)parent)->data->b1 = 1;
        }
        data->b1 = 0;
        if (data->b2)
            terrain->vertexSink->LightVertices(terrain->transform, data->vertexCount,
                &((GridVertex*)data->vertexBuffer)->nx, data->vertexBuffer, sizeof(GridVertex), 0);
    }
    if (parent)
        ((DrawableGridNode*)parent)->data->childTriangleCount += data->childTriangleCount + data->triangleCount;
    return 1;
}

// 0x0047f210. Not exact (426 of 1576 bytes, 1586 compiled: x and the triangle-count
// copy swap edi/esi, two pairs of frame slots swap, minY loads before maxY and
// a dead vertexStart * 32 is stored;
// docs/GRIDDRAW.md forms tried)
// Rebuilds the node's vertex and index buffers block by block, recording
// each 4 x 4 block's vertex and index range, and sets the texture origin.
// Returns 0 when an allocation fails.
int DrawableGridNode::RebuildBlockBuffers()
{
    int x;
    int z = 0;
    int indexTotal = 0;
    int before = data->triangleCount;
    terrain->bufferRebuilds++;
    int block = 0;
    int vertexTotal = 0;
    int bz;
    float saved = data->texStep;
    for (bz = 0; bz < 16; bz += 4) {
        x = 0;
        for (int bx = 0; bx < 16; bx += 4) {
            int closed;
            int triangles;
            int prevTriangles;
            int size = GetBlockTextureSize(block);
            data->texStep = saved;
            if (size == 0x40)
                data->texStep *= 4.0f;
            g_gridVertexCache.Reset(this);
            g_gridOriginX = bx;
            g_gridOriginZ = bz;
            int vertexStart = vertexTotal;
            int indexStart = indexTotal;
            triangles = 0;
            prevTriangles = triangles;
            triangles = EmitDiagonalTriangles(4, triangles, x, z + 4, 2, -2, &closed);
            if (triangles == prevTriangles && (data->b0 ? 0 : data->childTriangleCount) == 0 && parent &&
                ((DrawableGridNode*)parent)->extra->texture == 0)
                triangles = AppendCornerTriangle(triangles, x, z + 4, 4, -4);
            prevTriangles = triangles;
            x += 4;
            triangles = EmitDiagonalTriangles(4, triangles, x, z, -2, 2, &closed);
            if (triangles == prevTriangles && (data->b0 ? 0 : data->childTriangleCount) == 0 && parent &&
                ((DrawableGridNode*)parent)->extra->texture == 0)
                triangles = AppendCornerTriangle(triangles, x, z, -4, 4);
            vertexTotal += g_gridVertexCache.count;
            indexTotal += triangles * 3;
            ((GridBlockRange*)data->blockRanges)[block].centerY =
                (g_gridVertexCache.maxY + g_gridVertexCache.minY) * 0.5f;
            ((GridBlockRange*)data->blockRanges)[block].extentY =
                (g_gridVertexCache.maxY - g_gridVertexCache.minY) * terrain->gridCellSize * 0.5f;
            ((GridBlockRange*)data->blockRanges)[block].end = vertexTotal;
            ((GridBlockRange*)data->blockRanges)[block].indexEnd = indexTotal;
            extra->blockRecords[block].mappingScale = 1.0f;
            extra->blockRecords[block].mappingOffsetU = 0;
            extra->blockRecords[block].mappingOffsetV = 0;
            if (triangles != 0) {
                int vertexBytes = vertexTotal * 32;
                int indexBytes = (indexTotal + vertexTotal) * 2;
                if (data->vertexBuffer == 0 || vertexBytes > data->vertexBufferBytes) {
                    g_gridDrawMemory -= data->vertexBufferBytes;
                    void* old = data->vertexBuffer;
                    int oldSize = data->vertexBufferBytes;
                    data->vertexBufferBytes = vertexBytes + 0x80;
                    data->vertexBuffer = DebugMalloc(data->vertexBufferBytes, __FILE__, 1077);
                    if (data->vertexBuffer == 0) {
                        data->vertexBufferBytes = 0;
                        data->vertexCount = 0;
                        data->indexCount = 0;
                        return 0;
                    }
                    if (old) {
                        memcpy(data->vertexBuffer, old, oldSize);
                        DebugFree(old, __FILE__, 1085);
                    }
                    g_gridDrawMemory += data->vertexBufferBytes;
                    if (g_gridDrawMemory > g_gridDrawMemoryPeak)
                        g_gridDrawMemoryPeak = g_gridDrawMemory;
                }
                if (data->indexBuffer == 0 || indexBytes > data->indexBufferBytes) {
                    g_gridDrawMemory -= data->indexBufferBytes;
                    void* old = data->indexBuffer;
                    int oldSize = data->indexBufferBytes;
                    data->indexBufferBytes = indexBytes + 0x20;
                    data->indexBuffer = DebugMalloc(data->indexBufferBytes, __FILE__, 1098);
                    if (data->indexBuffer == 0) {
                        data->indexBuffer = 0;
                        data->indexBufferBytes = 0;
                        data->vertexCount = 0;
                        data->indexCount = 0;
                        return 0;
                    }
                    if (old) {
                        memcpy(data->indexBuffer, old, oldSize);
                        DebugFree(old, __FILE__, 1107);
                    }
                    g_gridDrawMemory += data->indexBufferBytes;
                    if (g_gridDrawMemory > g_gridDrawMemoryPeak)
                        g_gridDrawMemoryPeak = g_gridDrawMemory;
                }
                memcpy((GridVertex*)data->vertexBuffer + vertexStart, g_gridVertexCache.vertices,
                       (vertexTotal - vertexStart) * 32);
                memcpy((unsigned short*)data->indexBuffer + indexStart, g_gridIndices,
                       (indexTotal - indexStart) * 2);
            }
            block++;
        }
        z += 4;
    }
    if (data->ageEntry.size == 0)
        terrain->ageManager->Register(&data->ageEntry, EvictNodeBuffers, this, 0,
                                                   data->indexBufferBytes + data->vertexBufferBytes);
    else if (data->ageEntry.size != data->indexBufferBytes + data->vertexBufferBytes)
        data->ageEntry.size = data->indexBufferBytes + data->vertexBufferBytes;
    data->vertexCount = vertexTotal;
    data->indexCount = indexTotal;
    data->triangleCount = indexTotal / 3;
    if ((data->triangleCount == 0 || before == 0) && data->triangleCount != before && parent)
        ((DrawableGridNode*)parent)->data->b1 = 1;
    if ((data->triangleCount == 0 || before == 0) && data->triangleCount != before && parent)
        ((DrawableGridNode*)parent)->data->b1 = 1;
    if (data->triangleCount == 0) {
        data->vertexCount = 0;
        data->indexCount = 0;
    }
    data->texStep = saved;
    return 1;
}

// 0x0047f840: rebuilds the vertex and index buffers of a node without
// per-block ranges: two diagonal halves of the 16 x 16 cell (the diagonal
// picked by the node's position in its parent), each falling back to one
// big triangle when nothing finer is drawn. Returns 0 when an allocation
// fails.
int DrawableGridNode::RebuildWholeNodeBuffers()
{
    int closed;
    int before = data->triangleCount;
    int n;
    int halfStart;
    terrain->bufferRebuilds++;
    g_gridOriginX = 0;
    g_gridOriginZ = 0;
    g_gridVertexCache.Reset(this);
    if ((childIndex & 0x11) != 0x11 && (childIndex & 0x11) != 0) {
        n = 0;
        halfStart = n;
        n = EmitDiagonalTriangles(8, n, 0, 0, 8, 8, &closed);
        if (n == halfStart && (data->b0 ? 0 : data->childTriangleCount) == 0 && parent &&
            ((DrawableGridNode*)parent)->extra->texture == 0)
            n = AppendCornerTriangle(n, 0, 0, 16, 16);
        halfStart = n;
        n = EmitDiagonalTriangles(8, n, 16, 16, -8, -8, &closed);
        if (n == halfStart && (data->b0 ? 0 : data->childTriangleCount) == 0 && parent &&
            ((DrawableGridNode*)parent)->extra->texture == 0)
            n = AppendCornerTriangle(n, 16, 16, -16, -16);
    } else {
        n = 0;
        halfStart = n;
        n = EmitDiagonalTriangles(8, n, 0, 16, 8, -8, &closed);
        if (n == halfStart && (data->b0 ? 0 : data->childTriangleCount) == 0 && parent &&
            ((DrawableGridNode*)parent)->extra->texture == 0)
            n = AppendCornerTriangle(n, 0, 16, 16, -16);
        halfStart = n;
        n = EmitDiagonalTriangles(8, n, 16, 0, -8, 8, &closed);
        if (n == halfStart && (data->b0 ? 0 : data->childTriangleCount) == 0 && parent &&
            ((DrawableGridNode*)parent)->extra->texture == 0)
            n = AppendCornerTriangle(n, 16, 0, -16, 16);
    }
    data->triangleCount = n;
    if ((data->triangleCount == 0 || before == 0) && data->triangleCount != before && parent)
        ((DrawableGridNode*)parent)->data->b1 = 1;
    if (data->triangleCount == 0) {
        data->vertexCount = 0;
        data->indexCount = 0;
    } else {
        data->vertexCount = g_gridVertexCache.count;
        data->indexCount = data->triangleCount * 3;
        int vertexBytes = data->vertexCount * 32;
        int indexBytes = (data->indexCount + data->vertexCount) * 2;
        if (data->vertexBuffer == 0 || vertexBytes > data->vertexBufferBytes) {
            g_gridDrawMemory -= data->vertexBufferBytes;
            if (data->vertexBuffer)
                DebugFree(data->vertexBuffer, __FILE__, 1306);
            data->vertexBufferBytes = vertexBytes + 0x80;
            data->vertexBuffer = DebugMalloc(data->vertexBufferBytes, __FILE__, 1309);
            if (data->vertexBuffer == 0) {
                data->vertexBufferBytes = 0;
                data->vertexCount = 0;
                data->indexCount = 0;
                return 0;
            }
            g_gridDrawMemory += data->vertexBufferBytes;
            if (g_gridDrawMemory > g_gridDrawMemoryPeak)
                g_gridDrawMemoryPeak = g_gridDrawMemory;
        }
        if (data->indexBuffer == 0 || indexBytes > data->indexBufferBytes) {
            g_gridDrawMemory -= data->indexBufferBytes;
            if (data->indexBuffer)
                DebugFree(data->indexBuffer, __FILE__, 1324);
            data->indexBufferBytes = indexBytes + 0x20;
            data->indexBuffer = DebugMalloc(data->indexBufferBytes, __FILE__, 1327);
            if (data->indexBuffer == 0) {
                data->indexBuffer = 0;
                data->indexBufferBytes = 0;
                data->vertexCount = 0;
                data->indexCount = 0;
                return 0;
            }
            g_gridDrawMemory += data->indexBufferBytes;
            if (g_gridDrawMemory > g_gridDrawMemoryPeak)
                g_gridDrawMemoryPeak = g_gridDrawMemory;
        }
        memcpy(data->vertexBuffer, g_gridVertexCache.vertices, data->vertexCount * 32);
        memcpy(data->indexBuffer, g_gridIndices, data->indexCount * 2);
        if (data->ageEntry.size == 0)
            terrain->ageManager->Register(&data->ageEntry, EvictNodeBuffers, this, 0,
                                                       data->indexBufferBytes + data->vertexBufferBytes);
        else if (data->ageEntry.size != data->indexBufferBytes + data->vertexBufferBytes)
            data->ageEntry.size = data->indexBufferBytes + data->vertexBufferBytes;
    }
    extra->mappingScale = 1.0f;
    extra->mappingOffsetU = 0.0f;
    extra->mappingOffsetV = 0.0f;
    return 1;
}

// 0x0047fce0: the diagonal counterpart of 0x00480200; *closed reports whether
// vertex (x + dx, z + dz) is in use.
int DrawableGridNode::EmitDiagonalTriangles(int level, int n, int x, int z, int dx, int dz, int* closed)
{
    int firstClosed;
    int secondClosed;
    level--;
    x += dx;
    z += dz;
    if (!(data->vertexFlags[g_gridRow17[z] + x] & 0x80)) {
        *closed = 0;
        return n;
    }
    if (level != 0) {
        n = EmitEdgeTriangles(level, n, x, z, -dx, 0, &firstClosed);
        n = EmitEdgeTriangles(level, n, x, z, 0, -dz, &secondClosed);
    } else {
        if (children) {
            *closed = 1;
            return n;
        }
        firstClosed = secondClosed = 0;
    }
    if (!firstClosed) {
        int firstIndex = n * 3;
        g_gridIndices[firstIndex] = g_gridVertexCache.GetVertex(x, z);
        g_gridIndices[firstIndex + 1] = g_gridVertexCache.GetVertex(x - dx, z - dx);
        g_gridIndices[firstIndex + 2] = g_gridVertexCache.GetVertex(x - dx, z + dx);
        n++;
    }
    if (!secondClosed) {
        int firstIndex = n * 3;
        g_gridIndices[firstIndex] = g_gridVertexCache.GetVertex(x, z);
        g_gridIndices[firstIndex + 1] = g_gridVertexCache.GetVertex(x + dz, z - dz);
        g_gridIndices[firstIndex + 2] = g_gridVertexCache.GetVertex(x - dz, z - dz);
        n++;
    }
    *closed = 1;
    return n;
}

// 0x0047fe70: the four triangles around a leaf edge vertex; bit 0 of a
// cell's +7 byte picks the diagonal (written `1 - bit` as retail computes it).
void DrawableGridNode::EmitLeafEdgeFan(int x, int z, int dx, int dz, int n)
{
    int firstIndex = n * 3;
    int i = g_gridRow17[z] + x;
    int shift;
    if (dx == 0) {
        if (dz == 1) {
            shift = block->cells[i - 18].flipDiagonal && (data->vertexFlags[i - 18] & 0x80);
            g_gridIndices[firstIndex] = g_gridVertexCache.GetVertex(x, z);
            g_gridIndices[firstIndex + 1] = g_gridVertexCache.GetVertex(x, z - 1);
            g_gridIndices[firstIndex + 2] = g_gridVertexCache.GetVertex(x - 1, z - shift);
            shift = (1 - block->cells[i - 17].flipDiagonal) && (data->vertexFlags[i - 16] & 0x80);
            g_gridIndices[firstIndex + 3] = g_gridVertexCache.GetVertex(x, z);
            g_gridIndices[firstIndex + 4] = g_gridVertexCache.GetVertex(x + 1, z - shift);
            g_gridIndices[firstIndex + 5] = g_gridVertexCache.GetVertex(x, z - 1);
        } else {
            shift = block->cells[i].flipDiagonal && (data->vertexFlags[i + 18] & 0x80);
            g_gridIndices[firstIndex] = g_gridVertexCache.GetVertex(x, z);
            g_gridIndices[firstIndex + 1] = g_gridVertexCache.GetVertex(x, z + 1);
            g_gridIndices[firstIndex + 2] = g_gridVertexCache.GetVertex(x + 1, z + shift);
            shift = (1 - block->cells[i - 1].flipDiagonal) && (data->vertexFlags[i + 16] & 0x80);
            g_gridIndices[firstIndex + 3] = g_gridVertexCache.GetVertex(x, z);
            g_gridIndices[firstIndex + 4] = g_gridVertexCache.GetVertex(x - 1, z + shift);
            g_gridIndices[firstIndex + 5] = g_gridVertexCache.GetVertex(x, z + 1);
        }
    } else {
        if (dx == 1) {
            shift = block->cells[i - 18].flipDiagonal && (data->vertexFlags[i - 18] & 0x80);
            g_gridIndices[firstIndex] = g_gridVertexCache.GetVertex(x, z);
            g_gridIndices[firstIndex + 1] = g_gridVertexCache.GetVertex(x, z - 1);
            g_gridIndices[firstIndex + 2] = g_gridVertexCache.GetVertex(x - 1, z - shift);
            shift = (1 - block->cells[i - 1].flipDiagonal) && (data->vertexFlags[i + 16] & 0x80);
            g_gridIndices[firstIndex + 3] = g_gridVertexCache.GetVertex(x, z);
            g_gridIndices[firstIndex + 4] = g_gridVertexCache.GetVertex(x - 1, z + shift);
            g_gridIndices[firstIndex + 5] = g_gridVertexCache.GetVertex(x, z + 1);
        } else {
            shift = block->cells[i].flipDiagonal && (data->vertexFlags[i + 18] & 0x80);
            g_gridIndices[firstIndex] = g_gridVertexCache.GetVertex(x, z);
            g_gridIndices[firstIndex + 1] = g_gridVertexCache.GetVertex(x, z + 1);
            g_gridIndices[firstIndex + 2] = g_gridVertexCache.GetVertex(x + 1, z + shift);
            shift = (1 - block->cells[i - 17].flipDiagonal) && (data->vertexFlags[i - 16] & 0x80);
            g_gridIndices[firstIndex + 3] = g_gridVertexCache.GetVertex(x, z);
            g_gridIndices[firstIndex + 4] = g_gridVertexCache.GetVertex(x + 1, z - shift);
            g_gridIndices[firstIndex + 5] = g_gridVertexCache.GetVertex(x, z - 1);
        }
    }
}

// 0x00480200 helper (inlined): a neighbouring child closes the shared edge
// unless it exists, draws no triangles of its own and is not empty.
static inline int Blocked(DrawableGridNode* child)
{
    return !(child &&
             child->data->triangleCount + (child->data->b0 ? 0 : child->data->childTriangleCount) == 0 &&
             child->childMask);
}

// 0x00480200: the triangles on one edge of a cell, split at the edge midpoint
// while subdivision levels remain (0x0047fce0 handles the diagonal halves).
// Leaf nodes without children emit the full fan through 0x0047fe70.
int DrawableGridNode::EmitEdgeTriangles(int level, int n, int x, int z, int dx, int dz, int* closed)
{
    int firstClosed;
    int secondClosed;
    level--;
    if (dx == 0)
        z += dz;
    else
        x += dx;
    if (!(data->vertexFlags[g_gridRow17[z] + x] & 0x80)) {
        *closed = 0;
        return n;
    }
    if (level != 0) {
        if (dx == 0) {
            int half = dz < 0 ? -dz >> 1 : -(dz >> 1);
            n = EmitDiagonalTriangles(level, n, x, z, half, half, &firstClosed);
            n = EmitDiagonalTriangles(level, n, x, z, -half, half, &secondClosed);
        } else {
            int half = dx < 0 ? -dx >> 1 : -(dx >> 1);
            n = EmitDiagonalTriangles(level, n, x, z, half, half, &firstClosed);
            n = EmitDiagonalTriangles(level, n, x, z, half, -half, &secondClosed);
        }
    } else if (children != 0) {
        if (data->b0) {
            firstClosed = secondClosed = 0;
        } else {
            if (dx == 0) {
                if (dz > 0) {
                    firstClosed = Blocked((DrawableGridNode*)children[g_gridRow16[z - 1] + x - 1]);
                    secondClosed = Blocked((DrawableGridNode*)children[g_gridRow16[z - 1] + x]);
                } else {
                    firstClosed = Blocked((DrawableGridNode*)children[g_gridRow16[z] + x]);
                    secondClosed = Blocked((DrawableGridNode*)children[g_gridRow16[z] + x - 1]);
                }
            } else if (dx > 0) {
                firstClosed = Blocked((DrawableGridNode*)children[g_gridRow16[z - 1] + x - 1]);
                secondClosed = Blocked((DrawableGridNode*)children[g_gridRow16[z] + x - 1]);
            } else {
                firstClosed = Blocked((DrawableGridNode*)children[g_gridRow16[z] + x]);
                secondClosed = Blocked((DrawableGridNode*)children[g_gridRow16[z - 1] + x]);
            }
        }
    } else {
        EmitLeafEdgeFan(x, z, dx, dz, n);
        *closed = 1;
        return n + 2;
    }
    if (!firstClosed) {
        int firstIndex = n * 3;
        if (dx == 0) {
            g_gridIndices[firstIndex] = g_gridVertexCache.GetVertex(x, z);
            g_gridIndices[firstIndex + 1] = g_gridVertexCache.GetVertex(x, z - dz);
            g_gridIndices[firstIndex + 2] = g_gridVertexCache.GetVertex(x - dz, z);
        } else {
            g_gridIndices[firstIndex] = g_gridVertexCache.GetVertex(x, z);
            g_gridIndices[firstIndex + 1] = g_gridVertexCache.GetVertex(x, z - dx);
            g_gridIndices[firstIndex + 2] = g_gridVertexCache.GetVertex(x - dx, z);
        }
        n++;
    }
    if (!secondClosed) {
        int firstIndex = n * 3;
        if (dx == 0) {
            g_gridIndices[firstIndex] = g_gridVertexCache.GetVertex(x, z);
            g_gridIndices[firstIndex + 1] = g_gridVertexCache.GetVertex(x + dz, z);
            g_gridIndices[firstIndex + 2] = g_gridVertexCache.GetVertex(x, z - dz);
        } else {
            g_gridIndices[firstIndex] = g_gridVertexCache.GetVertex(x, z);
            g_gridIndices[firstIndex + 1] = g_gridVertexCache.GetVertex(x - dx, z);
            g_gridIndices[firstIndex + 2] = g_gridVertexCache.GetVertex(x, z + dx);
        }
        n++;
    }
    *closed = 1;
    return n;
}

// 0x00480700: appends triangle n of a cell corner: (x, z), (x + dx, z) and
// (x, z + dz), wound by whether the step signs agree.
int DrawableGridNode::AppendCornerTriangle(int n, int x, int z, int dx, int dz)
{
    int firstIndex = n * 3;
    if (dx == dz) {
        g_gridIndices[firstIndex + 2] = g_gridVertexCache.GetVertex(x, z);
        g_gridIndices[firstIndex] = g_gridVertexCache.GetVertex(x, z + dz);
        g_gridIndices[firstIndex + 1] = g_gridVertexCache.GetVertex(x + dx, z);
    } else {
        g_gridIndices[firstIndex] = g_gridVertexCache.GetVertex(x, z);
        g_gridIndices[firstIndex + 1] = g_gridVertexCache.GetVertex(x + dx, z);
        g_gridIndices[firstIndex + 2] = g_gridVertexCache.GetVertex(x, z + dz);
    }
    return n + 1;
}

// 0x00480900: draws the whole grid, DrawVisibleQuadrants(target, 0, 0, 16, 0, 0)
int DrawableGridNode::DrawVisible(void* target)
{
    return DrawVisibleQuadrants(target, 0, 0, 16, 0, 0);
}

// 0x00480920: the same walk with the detail-pass argument (Terrain slot 14 passes its detail texture)
int DrawableGridNode::DrawVisibleWithDetail(void* target, int detailPass)
{
    return DrawVisibleQuadrants(target, 0, 0, 16, 0, detailPass);
}

// 0x00480940: the same quadrant walk as 0x0047ef80; 4-cell blocks go to
// 0x00480ad0.
int DrawableGridNode::DrawVisibleQuadrants(void* target, int x, int z, int size, int quad, int detailPass)
{
    if (!data->b0 || data->b3) {
        size >>= 1;
        if (size == 8) {
            if (childMask & 2)
                DrawVisibleQuadrants(target, x, z, 8, 0, detailPass);
            if (childMask & 4)
                DrawVisibleQuadrants(target, x + 8, z, 8, 4, detailPass);
            if (childMask & 8)
                DrawVisibleQuadrants(target, x, z + 8, 8, 8, detailPass);
            if (childMask & 0x10)
                DrawVisibleQuadrants(target, x + 8, z + 8, 8, 12, detailPass);
        } else if (size == 4) {
            if (childMask & (0x20 << quad))
                DrawVisibleBlock(target, x, z, 4, quad, detailPass);
            if (childMask & (0x40 << quad))
                DrawVisibleBlock(target, x + 4, z, 4, quad + 1, detailPass);
            if (childMask & (0x80 << quad))
                DrawVisibleBlock(target, x, z + 4, 4, quad + 2, detailPass);
            if (childMask & (0x100 << quad))
                DrawVisibleBlock(target, x + 4, z + 4, 4, quad + 3, detailPass);
        }
    }
    return 1;
}

// 0x00480ad0: draws one 4-cell block from this node's buffers when it has
// geometry and passed the frustum test, then walks the child nodes. Each arm
// sets all four range values, and the counts are differences of the range
// records (`ranges[block].end - ranges[block - 1].end`), as 0x00481300 writes
// its count. Subtracting the start locals instead keeps retail's zero in eax
// but gives VC6 a different register plan (395/438).
int DrawableGridNode::DrawVisibleBlock(void* target, int x, int z, int size, int quad, int detailPass)
{
    int vertexStart;
    int indexStart;
    GridBlockRange* ranges = (GridBlockRange*)data->blockRanges;
    if (ranges) {
        int block = g_gridQuadOrder[quad];
        int vertexCount;
        int indexCount;
        if (block == 0) {
            vertexStart = 0;
            indexStart = 0;
            vertexCount = ranges[0].end;
            indexCount = ranges[0].indexEnd;
        } else {
            vertexStart = ranges[block - 1].end;
            indexStart = ranges[block - 1].indexEnd;
            vertexCount = ranges[block].end - ranges[block - 1].end;
            indexCount = ranges[block].indexEnd - ranges[block - 1].indexEnd;
        }
        if (vertexCount != 0 && (data->visibleBlockMask & (1 << block))) {
            if (terrain->lowestQualityOverride)
                SubmitLitRange(detailPass, (GridVertex*)data->vertexBuffer + vertexStart, vertexCount,
                               (unsigned short*)data->indexBuffer + indexStart, indexCount,
                               g_gridQuadOrder[quad]);
            else
                SubmitUnlitRange(detailPass, (GridVertex*)data->vertexBuffer + vertexStart, vertexCount,
                                 (unsigned short*)data->indexBuffer + indexStart, indexCount,
                                 g_gridQuadOrder[quad]);
        }
    }
    if (children && !data->b0) {
        for (int j = 0; j < 64; j += 16) {
            for (int i = 0; i < 4; i++) {
                DrawableGridNode* child = (DrawableGridNode*)children[g_gridQuadCell[quad] + i + j];
                if (child && child->childMask) {
                    if (child->data->vertexCount != 0 && !child->data->b3) {
                        if (terrain->lowestQualityOverride)
                            child->SubmitLitRange(detailPass, (GridVertex*)child->data->vertexBuffer,
                                                  child->data->vertexCount,
                                                  (unsigned short*)child->data->indexBuffer,
                                                  child->data->indexCount, -1);
                        else
                            child->SubmitUnlitRange(detailPass, (GridVertex*)child->data->vertexBuffer,
                                                    child->data->vertexCount,
                                                    (unsigned short*)child->data->indexBuffer,
                                                    child->data->indexCount, -1);
                    }
                    child->DrawVisibleQuadrants(target, 0, 0, 16, 0, detailPass);
                }
            }
        }
    }
    return 1;
}

// 0x00480c90: submits a node's or one block's vertex range on the unlit
// path. With a detail texture (Terrain+0xc3c detailTexture) and `detailPass` clear the
// base pass gets flat colours (white close up, the terrain's unlit colours
// further away); with `detailPass` set, close-up ranges get detail texture coordinates
// from the packed offsets. Without a detail texture only the base pass runs.
void DrawableGridNode::SubmitUnlitRange(int detailPass, GridVertex* vertices, int vertexCount, unsigned short* indices,
                                            int indexCount, int block)
{
    float detail;
    if (block == -1)
        detail = extra->detail;
    else
        detail = extra->blockRecords[block].detail;
    if (g_TrackGame->bladeRenderer) {
        if (terrain->qualityParamB < detail)
            terrain->renderer->SetRenderState(D3DRENDERSTATE_TEXTUREPERSPECTIVE, 1, 0);
        else
            terrain->renderer->SetRenderState(D3DRENDERSTATE_TEXTUREPERSPECTIVE, 0, 0);
    }
    if (terrain->detailTexture) {
        if (detailPass) {
            if (terrain->qualityParamA < detail) {
                float scale = g_gridDrawNormalScale;
                if (level)
                    scale = g_gridDrawNormalScale * 16.0f;
                for (int i = 0; i < vertexCount; i++) {
                    unsigned int packed = vertices[i].packed;
                    float* uv = &vertices[i].ny;
                    uv[0] = (packed >> 16) * scale;
                    uv[1] = (packed & 0xffff) * scale;
                }
                if (!terrain->renderer->DrawIndexedPrimitive(D3DPT_TRIANGLELIST, D3DFVF_XYZ | D3DFVF_RESERVED1 | D3DFVF_TEX2, vertices, vertexCount, indices, indexCount, 0))
                    return;
            }
        } else {
            terrain->groundFogable.FogVertices((GroundFogVertex*)vertices, vertexCount);
            if (block >= 0)
                BindBlockTexture(block);
            else
                BindNodeTexture();
            if (terrain->updateTextureCoordinates && extra->texture && (extra->texture->mapFlags & 1)) {
                if (block >= 0) {
                    GridBlockRecord* record = &extra->blockRecords[block];
                    extra->texture->RemapTexCoordsIfMoved(&record->mappingScale, &record->mappingOffsetU,
                                                          &record->mappingOffsetV, &vertices->u, &vertices->v,
                                                          vertexCount, 0x20);
                } else {
                    extra->texture->RemapTexCoordsIfMoved(&extra->mappingScale, &extra->mappingOffsetU,
                                                             &extra->mappingOffsetV, &vertices->u, &vertices->v,
                                                             vertexCount, 0x20);
                }
            }
            if (terrain->qualityParamA < detail) {
                for (int i = 0; i < vertexCount; i++) {
                    vertices[i].color = -1;
                    vertices[i].specular = 0;
                }
                if (!terrain->renderer->DrawIndexedPrimitive(D3DPT_TRIANGLELIST, D3DFVF_LVERTEX, vertices, vertexCount, indices, indexCount, 0))
                    return;
            } else {
                int color = terrain->unlitColor;
                int specular = terrain->unlitSpecular;
                for (int i = 0; i < vertexCount; i++) {
                    vertices[i].color = color;
                    vertices[i].specular = specular;
                }
                if (!terrain->renderer->DrawIndexedPrimitive(D3DPT_TRIANGLELIST, D3DFVF_LVERTEX, vertices, vertexCount, indices, indexCount, 0))
                    return;
            }
        }
    } else {
        terrain->groundFogable.FogVertices((GroundFogVertex*)vertices, vertexCount);
        if (block >= 0)
            BindBlockTexture(block);
        else
            BindNodeTexture();
        if (terrain->updateTextureCoordinates && extra->texture && (extra->texture->mapFlags & 1)) {
            if (block >= 0) {
                GridBlockRecord* record = &extra->blockRecords[block];
                extra->texture->RemapTexCoordsIfMoved(&record->mappingScale, &record->mappingOffsetU,
                                                      &record->mappingOffsetV, &vertices->u, &vertices->v,
                                                      vertexCount, 0x20);
            } else {
                extra->texture->RemapTexCoordsIfMoved(&extra->mappingScale, &extra->mappingOffsetU, &extra->mappingOffsetV,
                                                         &vertices->u, &vertices->v, vertexCount, 0x20);
            }
        }
        terrain->ageManager->MarkUsed(&data->ageEntry);
        if (!terrain->renderer->DrawIndexedPrimitive(D3DPT_TRIANGLELIST, D3DFVF_LVERTEX, vertices, vertexCount, indices, indexCount, 0))
            return;
    }
    terrain->indicesDrawn += indexCount;
    terrain->verticesDrawn += vertexCount;
}

// 0x00480fb0: submits a node's (block == -1) or one block's lit vertex range:
// selects the texture through BindNodeTexture or BindBlockTexture, lets the managed texture update
// the texture coordinates, switches the close-up stage states on or off by
// the detail limit, marks the buffers used and draws.
void DrawableGridNode::SubmitLitRange(int detailPass, GridVertex* vertices, int vertexCount, unsigned short* indices,
                                            int indexCount, int block)
{
    if (g_TrackGame->bladeRenderer || !detailPass)
        return;
    float detail;
    if (block == -1)
        detail = extra->detail;
    else
        detail = extra->blockRecords[block].detail;
    if (block >= 0)
        BindBlockTexture(block);
    else
        BindNodeTexture();
    if (terrain->updateTextureCoordinates && extra->texture && (extra->texture->mapFlags & 1)) {
        if (block >= 0) {
            GridBlockRecord* record = &extra->blockRecords[block];
            extra->texture->RemapTexCoordsIfMoved(&record->mappingScale, &record->mappingOffsetU,
                                                  &record->mappingOffsetV, &vertices->u, &vertices->v,
                                                  vertexCount, 0x20);
        } else {
            extra->texture->RemapTexCoordsIfMoved(&extra->mappingScale, &extra->mappingOffsetU, &extra->mappingOffsetV,
                                                     &vertices->u, &vertices->v, vertexCount, 0x20);
        }
    }
    if (terrain->qualityParamA < detail) {
        if (terrain->closeUpStateSet == 0) {
            terrain->renderer->SetTextureStageState(1, D3DTSS_MINFILTER, D3DTFN_LINEAR);
            terrain->renderer->SetTextureStageState(1, D3DTSS_MIPFILTER, D3DTFP_NONE);
            terrain->closeUpStateSet = 1;
        }
    } else if (terrain->closeUpStateSet != 0) {
        terrain->renderer->SetTextureStageState(1, D3DTSS_MINFILTER, g_TrackGame->minFilter);
        terrain->renderer->SetTextureStageState(1, D3DTSS_MIPFILTER, g_TrackGame->mipFilter);
        terrain->closeUpStateSet = 0;
    }
    terrain->ageManager->MarkUsed(&data->ageEntry);
    if (terrain->renderer->DrawIndexedPrimitive(D3DPT_TRIANGLELIST, D3DFVF_XYZ | D3DFVF_RESERVED1 | D3DFVF_TEX2, vertices, vertexCount, indices, indexCount, 0)) {
        terrain->indicesDrawn += indexCount;
        terrain->verticesDrawn += vertexCount;
    }
}

// 0x00481170
int DrawableGridNode::WalkSlot4FromRoot()
{
    return WalkSlot4Quadrants(0, 0, 16, 0);
}

// 0x00481180
int DrawableGridNode::WalkSlot4Quadrants(int x, int z, int size, int quad)
{
    if (data->vertexCount != 0 && childMask != 0 && size == 16 && extra->texture != 0 && !data->b3)
        RequestTextureSize(-1);
    if (!data->b0 || data->b3) {
        size >>= 1;
        if (size == 8) {
            data->visibleBlockMask = 0;
            if (childMask & 2)
                WalkSlot4Quadrants(x, z, 8, 0);
            if (childMask & 4)
                WalkSlot4Quadrants(x + 8, z, 8, 4);
            if (childMask & 8)
                WalkSlot4Quadrants(x, z + 8, 8, 8);
            if (childMask & 0x10)
                WalkSlot4Quadrants(x + 8, z + 8, 8, 12);
        } else if (size == 4) {
            if (childMask & (0x20 << quad))
                WalkSlot4Block(x, z, 4, quad);
            if (childMask & (0x40 << quad))
                WalkSlot4Block(x + 4, z, 4, quad + 1);
            if (childMask & (0x80 << quad))
                WalkSlot4Block(x, z + 4, 4, quad + 2);
            if (childMask & (0x100 << quad))
                WalkSlot4Block(x + 4, z + 4, 4, quad + 3);
        }
    }
    return 1;
}

// 0x00481300: one 4-cell block; draws it when it has geometry and
// 0x00481a20 accepts it, then walks the child nodes unless this node's
// buffers stand in for them. The row counter with a named `j = row * 16`
// keeps (i + j) grouped (`lea ecx, [edi + ebp]`, then the table entry is
// added); the `j += 16` loop of 0x0047ef80/0x00480ad0 makes VC6 load the
// entry first and add i and j to it.
int DrawableGridNode::WalkSlot4Block(int x, int z, int size, int quad)
{
    GridBlockRange* ranges = (GridBlockRange*)data->blockRanges;
    if (ranges) {
        int block = g_gridQuadOrder[quad];
        int count;
        if (block == 0)
            count = ranges[0].end;
        else
            count = ranges[block].end - ranges[block - 1].end;
        if (count != 0 && TestBlockFrustum(block))
            RequestTextureSize(block);
    }
    if (children && !data->b0) {
        for (int row = 0; row < 4; row++) {
            int j = row * 16;
            for (int i = 0; i < 4; i++) {
                DrawableGridNode* child = (DrawableGridNode*)children[i + j + g_gridQuadCell[quad]];
                if (child && child->childMask) {
                    if (child->data->vertexCount != 0 && !child->data->b3)
                        child->RequestTextureSize(-1);
                    child->WalkSlot4Quadrants(0, 0, 16, 0);
                }
            }
        }
    }
    return 1;
}

// 0x004813e0: compares the shared edges of each child with its right and
// lower neighbour (height, curve index and vertex bit 7) and counts the
// differences, which nothing reads. Retail recurses into children[row]
// once per column inside the scan, then into every child.
void DrawableGridNode::CountEdgeDifferences()
{
    int mismatches = 0;
    if (childMask && children && !data->b0) {
        for (int i = 0; i < 15; i++) {
            for (int j = 0; j < 15; j++) {
                DrawableGridNode* node = (DrawableGridNode*)children[g_gridRow16[i] + j];
                DrawableGridNode* right = (DrawableGridNode*)children[g_gridRow16[i] + j + 1];
                DrawableGridNode* below = (DrawableGridNode*)children[g_gridRow16[i + 1] + j];
                if (node) {
                    if (right && node->childMask && right->childMask) {
                        for (int k = 0; k < 16; k++) {
                            int cell = g_gridRow17[k];
                            if (node->block->cells[cell + 16].height != right->block->cells[cell].height ||
                                node->block->cells[cell + 16].errorIndex != right->block->cells[cell].errorIndex ||
                                (node->data->vertexFlags[cell + 16] ^ right->data->vertexFlags[cell]) & 0x80)
                                mismatches++;
                        }
                    }
                    if (below && node->childMask && below->childMask) {
                        for (int k = 0; k < 15; k++) {
                            if (node->block->cells[g_gridRow17[16] + k].height != below->block->cells[k].height ||
                                node->block->cells[g_gridRow17[16] + k].errorIndex != below->block->cells[k].errorIndex ||
                                (node->data->vertexFlags[g_gridRow17[16] + k] ^ below->data->vertexFlags[k]) & 0x80)
                                mismatches++;
                        }
                    }
                }
                if (children[i])
                    ((DrawableGridNode*)children[i])->CountEdgeDifferences();
            }
        }
    }
    if (children) {
        for (int i = 0; i < 256; i++) {
            if (children[i])
                ((DrawableGridNode*)children[i])->CountEdgeDifferences();
        }
    }
}

// 0x00481580
void DrawableGridNode::TestDroppableVertices()
{
    if (childMask && children && !data->b0) {
        for (int i = 0; i < 256; i++) {
            if (children[i])
                ((DrawableGridNode*)children[i])->TestDroppableVertices();
        }
    } else if (childMask) {
        for (int z = 0; z <= 16; z++) {
            for (int x = 0; x <= 16; x++)
                CanDropVertex(x, z);
        }
    }
}

// 0x004815e0. Not exact (64 of 1082 bytes, 1083 compiled: retail keeps the two axis
// deltas on the x87 stack across the three-way branch; VC6 stores and reloads
// them, which shifts the frame;
// docs/GRIDDRAW.md forms tried)
// The squared near and far distances of the viewer to the node's x and z
// range, the y delta and the distance (FastSqrt); the two 16-bit detail
// words are (dy * dy / nearest + nearest) * +0x174 * +0x74, nearest being
// the closest of the three distances, clamped to 65535.
float DrawableGridNode::ComputeViewerDetail(int coarse)
{
    float nearX;
    float farX;
    float nearZ;
    float farZ;
    GridTerrain* grid = terrain;
    GridNodeDrawData* drawData = data;
    float ax = grid->viewerX - drawData->gridMinX;
    float bx = grid->viewerX - drawData->gridMaxX;
    if (ax < 0.0f) {
        nearX = ax * ax;
        farX = bx * bx;
    } else if (bx > 0.0f) {
        nearX = bx * bx;
        farX = ax * ax;
    } else {
        nearX = 0.0f;
        float farOffset =
            ((grid->viewerX + grid->viewerX < drawData->gridMinX + drawData->gridMaxX)
                 ? drawData->gridMaxX : drawData->gridMinX) - grid->viewerX;
        farX = farOffset * farOffset;
    }
    float az = grid->viewerZ - drawData->gridMinZ;
    float bz = grid->viewerZ - drawData->gridMaxZ;
    if (az < 0.0f) {
        nearZ = az * az;
        farZ = bz * bz;
    } else if (bz > 0.0f) {
        nearZ = bz * bz;
        farZ = az * az;
    } else {
        nearZ = 0.0f;
        float farOffset =
            ((grid->viewerZ + grid->viewerZ < drawData->gridMaxZ + drawData->gridMinZ)
                 ? drawData->gridMaxZ : drawData->gridMinZ) - grid->viewerZ;
        farZ = farOffset * farOffset;
    }
    float near2 = nearZ + nearX;
    float far2 = farZ + farX;
    float dyLo = grid->viewerY - minHeight;
    float dyHi = grid->viewerY - maxHeight;
    float dy;
    float dySq;
    if (dyLo < 0.0f) {
        dy = dyLo;
        dySq = dyLo * dyLo;
    } else if (dyHi > 0.0f) {
        dy = dyHi;
        dySq = dyHi * dyHi;
    } else {
        dySq = 0.0f;
        dy = 0.0f;
    }
    float distance = FastSqrt(dySq + near2);
    if (coarse)
        return distance;
    terrain->detailUpdates++;
    data->previousLowerErrorLimit = data->lowerErrorLimit;
    data->previousUpperErrorLimit = data->upperErrorLimit;
    if (terrain->appliedDrawDistance == 0) {
        data->upperErrorLimit = 0;
    } else if (near2 == 0.0f) {
        data->upperErrorLimit = 0xffff;
    } else if (far2 == 0.0f) {
        data->upperErrorLimit = 0xffff;
    } else {
        float nearDist = FastSqrt(near2);
        float farDist = FastSqrt(far2);
        float nearest;
        if (dySq < near2)
            nearest = nearDist;
        else if (dySq > far2)
            nearest = farDist;
        else
            nearest = dy;
        float lowerError = (dySq / nearest + nearest) * data->inverseErrorScale * terrain->drawDistanceRatio;
        data->lowerErrorLimit = (lowerError >= 65535.0f) ? 0xffff : (unsigned short)(int)lowerError;
        if (dyLo < 0.0f)
            dyLo = -dyLo;
        if (dyHi < 0.0f)
            dyHi = -dyHi;
        float maxDy = (dyLo > dyHi) ? dyLo : dyHi;
        maxDy = maxDy * maxDy;
        float ratioNear = (maxDy + near2) / nearDist;
        float ratioFar = (maxDy + far2) / farDist;
        float upperError = ((ratioNear > ratioFar) ? ratioNear : ratioFar)
            * (data->inverseErrorScale * terrain->drawDistanceRatio);
        data->upperErrorLimit = (upperError >= 65535.0f) ? 0xffff : (unsigned short)(int)upperError;
        return distance;
    }
    float nearest;
    if (dySq < near2)
        nearest = FastSqrt(near2);
    else if (dySq > far2)
        nearest = FastSqrt(far2);
    else
        nearest = dy;
    data->lowerErrorLimit =
        (unsigned short)(int)((dySq / nearest + nearest) * data->inverseErrorScale
                              * terrain->drawDistanceRatio);
    if (data->lowerErrorLimit > 0xffff)
        data->lowerErrorLimit = 0xffff;
    return distance;
}

// 0x00481a20: frustum test of 4 x 4 block `block` (Z order); records the
// result in bit `block` of the draw data's +0x178 mask.
int DrawableGridNode::TestBlockFrustum(int block)
{
    float boxExtent[3];
    float boxCenter[3];
    float size = (data->gridMaxX - data->gridMinX) * terrain->gridCellSize * 0.25f;
    float half = size * 0.5f;
    boxExtent[0] = half;
    boxExtent[2] = half;
    boxExtent[1] = ((GridBlockRange*)data->blockRanges)[block].extentY;
    boxCenter[0] = (block % 4) * size + data->gridMinX * terrain->gridCellSize + half;
    boxCenter[2] = (block / 4) * size + data->gridMinZ * terrain->gridCellSize + half;
    boxCenter[1] = ((GridBlockRange*)data->blockRanges)[block].centerY;
    int visible = g_visibilityClipper->TestBox(terrain->camera, terrain->camera->screenMatrix[0].m[0],
                                               boxCenter, boxExtent, 0, 0, 0);
    if (visible)
        data->visibleBlockMask |= 1 << block;
    else
        data->visibleBlockMask &= ~(1 << block);
    return visible;
}

// 0x00481b30: distance from the viewer to a 4 x 4 block's box.
float DrawableGridNode::BlockDistance(int block)
{
    float ex = terrain->viewerX;
    float ey = terrain->viewerY;
    float ez = terrain->viewerZ;
    float size = (data->gridMaxX - data->gridMinX) * 0.25f;
    float minX = (block % 4) * size + data->gridMinX;
    float maxX = minX + size;
    float minZ = (block / 4) * size + data->gridMinZ;
    float maxZ = minZ + size;
    // Squared distances from the viewer to the block's x and z ranges; each
    // bound is replaced by the viewer's offset from it. (With separate delta
    // locals VC6 folds the single-use maxX into minX + size; retail stores it.)
    float distX;
    if ((minX = ex - minX) < 0.0f)
        distX = minX * minX;
    else if ((maxX = ex - maxX) > 0.0f)
        distX = maxX * maxX;
    else
        distX = 0.0f;
    float distZ;
    if ((minZ = ez - minZ) < 0.0f)
        distZ = minZ * minZ;
    else if ((maxZ = ez - maxZ) > 0.0f)
        distZ = maxZ * maxZ;
    else
        distZ = 0.0f;
    float dist = distX + distZ;
    float distY;
    float below = ey - minHeight;
    float above = ey - maxHeight;
    if (below < 0.0f)
        distY = below * below;
    else if (above > 0.0f)
        distY = above * above;
    else
        distY = 0.0f;
    return FastSqrt(distY + dist);
}

// 0x00481cc0: screen-space error test of vertex (x, z): returns 1 when the
// vertex's curve error, seen from the viewer, is small enough to drop it.
int DrawableGridNode::CanDropVertex(int x, int z)
{
    GridBaseCell* cell = &block->cells[g_gridRow17[z] + x];
    float error = (float)g_gridBaseCurve[cell->errorIndex] * heightScale * reliefScale;
    float dx = terrain->viewerX - (float)((gridX + x) << shift);
    float dz = terrain->viewerZ - (float)((gridZ + z) << shift);
    float dy = terrain->viewerY -
               ((float)(cell->height - block->baseHeight) * reliefScale + block->baseHeight) * heightScale;
    float horizontal = dx * dx + dz * dz;
    float distance = dy * dy + horizontal;
    float limit = distance * terrain->drawDistanceRatioSquared * distance;
    terrain->vertexErrorTests++;
    if (horizontal * error * error <= limit)
        return 1;
    return 0;
}

// 0x00481db0: the root call of the visibility walk 0x00481de0 with the
// node's bounding box (+0x44 centre, +0x50 half extents).
int DrawableGridNode::TestVisibility(void* stream, void* screenMatrix)
{
    return WalkVisibilityQuadrants(stream, screenMatrix, &center.x, &extent.x, 0, 0, 16, 0, 0, 0);
}

// Called when the visibility walk clears a block's mask; it does nothing. The
// linker folded it (/OPT:ICF) into the shared empty body 0x00464e90, so its
// place in this unit is not known; it precedes its first caller.
void DrawableGridNode::OnMaskCleared()
{
}

// 0x00481de0. Not exact (73 of 1750 bytes, 1712 compiled: VC6 keeps extent in
// ebp and screenMatrix in ebx where retail keeps size in ebx and screenMatrix in
// ebp, and places the subdivision block after the general tests;
// docs/GRIDDRAW.md forms tried)
// Tests the node's box (or the four quadrant boxes, recursively, down to
// the child blocks) against the clipper and updates the child mask. `depth`
// is the recursion level and `path` the quadrant path; the child blocks'
// masks are set to 0x3fffff (all visible), 0x1fffff (leaf) or cleared with
// 0x00464e90. On the size 16 path with data->b0 set retail carries
// coarse = 1 (ebx, 0x00481e8a) into every later call.
int DrawableGridNode::WalkVisibilityQuadrants(void* stream, void* screenMatrix, float* center, float* extent, int x, int z,
                                            int size, int depth, int path, int coarse)
{
    int count = 0;
    int changed = 0;
    int oldMask = childMask;
    int visible;
    int corners;
    int i;
    int j;
    if (size > 1) {
        g_gridBoxTests++;
        visible = g_visibilityClipper->TestBox(terrain->renderer->camera, (float*)screenMatrix, center, extent, 0, &corners, 0);
        if (corners != 8)
            corners = 0;
        if (size == 16) {
            if (visible) {
                UpdateLevelOfDetail((FileStream*)stream, screenMatrix, 0, coarse);
                if (data->b0) {
                    coarse = 1;
                    count = 1;
                    if (childMask == 0) {
                        childMask = 1;
                        changed = 1;
                    }
                } else {
                    childMask = 0;
                }
            } else {
                childMask = 0;
            }
        }
    } else {
        visible = 1;
        corners = 0;
    }
    if (visible) {
        if (corners != 0) {
            for (j = 0; j < size; j++) {
                for (i = 0; i < size; i++) {
                    DrawableGridNode* child = (DrawableGridNode*)children[g_gridRow16[z + j] + i + x];
                    if (child) {
                        if (child->childMask != 0x3fffff) {
                            child->childMask = 0x3fffff;
                            changed = 1;
                            if (child->children)
                                child->data->b1 = 1;
                        }
                        child->UpdateLevelOfDetail((FileStream*)stream, screenMatrix, 1, coarse);
                        count++;
                    }
                }
            }
            switch (depth) {
            case 0:
                childMask = 0x1fffff;
                break;
            case 1:
                childMask |= 0x1e0 << (path * 4);
                break;
            }
        } else {
            size >>= 1;
            if (size) {
                TerrainVec3 childExtent = TerrainVec3(extent[0] * 0.5f, extent[1], extent[2] * 0.5f);
                TerrainVec3 c1 = TerrainVec3(center[0] - childExtent.x, center[1], center[2] - childExtent.z);
                TerrainVec3 c2 = TerrainVec3(childExtent.x + center[0], center[1], center[2] - childExtent.z);
                TerrainVec3 c3 = TerrainVec3(center[0] - childExtent.x, center[1], childExtent.z + center[2]);
                TerrainVec3 c4 = TerrainVec3(childExtent.x + center[0], center[1], childExtent.z + center[2]);
                count += WalkVisibilityQuadrants(stream, screenMatrix, &c1.x, &childExtent.x, x, z, size, depth + 1, path * 4, coarse);
                count += WalkVisibilityQuadrants(stream, screenMatrix, &c2.x, &childExtent.x, x + size, z, size, depth + 1, path * 4 + 1, coarse);
                count += WalkVisibilityQuadrants(stream, screenMatrix, &c3.x, &childExtent.x, x, z + size, size, depth + 1, path * 4 + 2, coarse);
                count += WalkVisibilityQuadrants(stream, screenMatrix, &c4.x, &childExtent.x, x + size, z + size, size, depth + 1, path * 4 + 3, coarse);
            } else {
                DrawableGridNode* child = (DrawableGridNode*)children[g_gridRow16[z] + x];
                if (child) {
                    if (child->children) {
                        count += child->WalkVisibilityQuadrants(stream, screenMatrix, &child->center.x, &child->extent.x, 0, 0, 16, 0, 0, coarse);
                        child->data->b1 = 1;
                    } else {
                        int dummy;
                        g_gridBoxTests++;
                        if (g_visibilityClipper->TestBox(terrain->renderer->camera, (float*)screenMatrix, &child->center.x,
                                                         &child->extent.x, 0, 0, &dummy)) {
                            if (child->childMask != 0x1fffff) {
                                child->childMask = 0x1fffff;
                                changed = 1;
                            }
                            child->UpdateLevelOfDetail((FileStream*)stream, screenMatrix, 0, coarse);
                            count++;
                        } else if (child->childMask) {
                            child->childMask = 0;
                            changed = 1;
                            child->OnMaskCleared();
                        }
                    }
                }
            }
        }
        if ((corners == 0 && size == 8) || size == 16) {
            if (count == 0)
                childMask = 0;
            else if (childMask == 0)
                changed = 1;
        }
    } else {
        for (j = 0; j < size; j++) {
            for (i = 0; i < size; i++) {
                DrawableGridNode* child = (DrawableGridNode*)children[g_gridRow16[z + j] + i + x];
                if (child && child->childMask) {
                    child->childMask = 0;
                    changed = 1;
                    child->OnMaskCleared();
                }
            }
        }
    }
    if (visible) {
        switch (depth) {
        case 0:
            childMask |= 1;
            break;
        case 1:
            childMask |= 2 << path;
            return count;
        case 2:
            childMask |= 0x20 << path;
            return count;
        }
    }
    if (depth != 0)
        return count;
    if (count == 0x100)
        childMask |= 0x200000;
    if (changed || oldMask != childMask) {
        DrawableGridNode* node = this;
        do {
            node->data->b1 = 1;
            node = (DrawableGridNode*)node->parent;
        } while (node);
    }
    if (oldMask != 0 && childMask == 0)
        OnMaskCleared();
    return count;
}

// 0x004824c0: updates the node's level of detail; nodes that stay coarse
// release their children's buffers, finer ones load their child nodes from
// the stream on first use (the same layout 0x0047e600 reads).
void DrawableGridNode::UpdateLevelOfDetail(FileStream* stream, void* screenMatrix, int recurse, int coarse)
{
    float detail = ComputeViewerDetail(coarse);
    SelectTexture(detail);
    if (maxError <= data->lowerErrorLimit && extra->texture) {
        if (data->b0)
            return;
        data->b0 = 1;
        data->b1 = 1;
        if (children && recurse) {
            for (int i = 0; i < 256; i++) {
                if (children[i])
                    ((DrawableGridNode*)children[i])->ReleaseVertexBuffers(1);
            }
        }
        return;
    }
    if (data->b0) {
        data->b0 = 0;
        data->b1 = 1;
    }
    if (childListOffset == 0)
        return;
    if (children == 0) {
        children = new (__FILE__, 3383) GridNode*[256];
        childOffsets = new (__FILE__, 3384) int[256];
        stream->Seek(terrain->childTableOffset + childListOffset, 0, 1);
        stream->Read(childOffsets, 0x400, 1);
        for (int i = 0; i < 256; i++) {
            if (childOffsets[i]) {
                stream->Seek(terrain->childTableOffset + childOffsets[i], 0, 1);
                children[i] = CreateChildNode(stream, 0, this, level - 1, shift - 4,
                                              (gridX + i % 16) * 16, (gridZ + i / 16) * 16, i, 0, 0);
            } else {
                children[i] = 0;
            }
        }
    }
    if (recurse) {
        for (int i = 0; i < 256; i++) {
            if (children[i])
                ((DrawableGridNode*)children[i])->UpdateLevelOfDetail(stream, screenMatrix, 1, data->b0 | coarse);
        }
    }
}

// 0x004826d0: propagates bit 21 of the mask (all 22 bits set) to the child
// nodes, rebuilds the edge links and resets the index ranges.
void DrawableGridNode::PropagateFullMask()
{
    if (children) {
        for (int i = 0; i < 256; i++) {
            if (children[i]) {
                if (childMask & 0x200000)
                    ((DrawableGridNode*)children[i])->childMask = 0x3fffff;
                ((DrawableGridNode*)children[i])->PropagateFullMask();
            }
        }
    }
    TestNodeVertices();
    data->testFrame = terrain->frameCount;
    data->previousLowerErrorLimit = 0;
    data->lowerErrorLimit = 0;
    data->previousUpperErrorLimit = 0xffff;
    data->upperErrorLimit = 0xffff;
}

// 0x00482760: re-tests the vertices whose curve error lies between the
// node's old and new detail limits (GridBaseBlock keeps the vertices sorted by
// curve value, +0x908 indexes the sorted list): newly coarse ones are
// released, newly fine ones pinned, the rest of the band re-tested.
void DrawableGridNode::RetestChangedVertices()
{
    if (childMask == 0)
        return;
    if (children && !data->b0) {
        for (int i = 0; i < 256; i++) {
            if (children[i]) {
                if (childMask == 0x200000)
                    ((DrawableGridNode*)children[i])->childMask = 0x3fffff;
                ((DrawableGridNode*)children[i])->RetestChangedVertices();
            }
        }
    }
    terrain->retestStamp++;
    int lo = g_gridBaseCurveInverse[data->lowerErrorLimit];
    int cur = g_gridBaseCurveInverse[data->previousLowerErrorLimit];
    int hi = g_gridBaseCurveInverse[data->upperErrorLimit];
    if (hi != 0xff)
        hi++;
    int hiOld = g_gridBaseCurveInverse[data->previousUpperErrorLimit];
    if (hiOld != 0xff)
        hiOld++;
    int k;
    for (k = block->firstVertexByError[cur]; k < 17 * 17 && k < block->firstVertexByError[lo]; k++) {
        int i = block->verticesByError[k];
        data->vertexFlags[i] &= ~0x40;
        if (!(data->vertexFlags[i] & 0xf)) {
            terrain->verticesReleased++;
            if (!(data->vertexFlags[i] & 0x10) && (data->vertexFlags[i] & 0x80)) {
                data->vertexFlags[i] &= ~0x80;
                data->b1 = 1;
                PropagateVertexChange(g_gridEdges[i].x, g_gridEdges[i].z, 0);
            }
        }
    }
    if (hiOld > hi) {
        for (k = block->firstVertexByError[hi]; k < 17 * 17 && k <= block->firstVertexByError[hiOld]; k++) {
            int i = block->verticesByError[k];
            data->vertexFlags[i] |= 0x40;
            if (!(data->vertexFlags[i] & 0xf)) {
                terrain->verticesPinned++;
                if (!(data->vertexFlags[i] & 0x80)) {
                    data->vertexFlags[i] |= 0x80;
                    data->b1 = 1;
                    PropagateVertexChange(g_gridEdges[i].x, g_gridEdges[i].z, 0x80);
                }
            }
        }
    }
    for (k = block->firstVertexByError[lo]; k < 17 * 17 && k < block->firstVertexByError[hi]; k++) {
        int i = block->verticesByError[k];
        if (data->vertexFlags[i] & 0xf)
            terrain->vertexRetestStamps[i] = terrain->retestStamp;
        else
            TestVertex(g_gridEdges[i].x, g_gridEdges[i].z);
    }
    data->testFrame = terrain->frameCount;
}

// 0x00482a40: re-tests one vertex and flags it (bit 6: failed the test,
// bit 7: in use) and its neighbours when its state changes.
void DrawableGridNode::TestVertex(int x, int z)
{
    terrain->vertexTests++;
    int i = g_gridRow17[z] + x;
    if (!CanDropVertex(x, z)) {
        data->vertexFlags[i] |= 0x40;
        if (data->vertexFlags[i] & 0x80)
            return;
        data->vertexFlags[i] |= 0x80;
    } else {
        data->vertexFlags[i] &= ~0x40;
        if (data->vertexFlags[i] & 0x10)
            return;
        if (!(data->vertexFlags[i] & 0x80))
            return;
        data->vertexFlags[i] &= ~0x80;
    }
    data->b1 = 1;
    PropagateVertexChange(x, z, data->vertexFlags[i] & 0x80);
}

// 0x00482ae0: the same subdivision sequence as 0x0047e4d0 over the whole
// node, then one pass with step 16.
void DrawableGridNode::TestNodeVertices()
{
    int half = 1;
    int step = 2;
    int rowStep = 1;
    while (half < 16) {
        TestRectangleLevel(0, 0, 16, 16, half, 0, step, rowStep);
        rowStep <<= 1;
        TestRectangleLevel(0, 0, 16, 16, half, half, step, rowStep);
        half <<= 1;
        step <<= 1;
    }
    TestRectangleLevel(0, 0, 16, 16, 0, 0, 16, 16);
}

// 0x00482b40: 0x00482a40's test over one subdivision level of a
// rectangle, skipping vertices pinned by a direction bit. Retail loads the
// row offset before x, which the row pointer and the inner loop's own copy
// of x reproduce.
void DrawableGridNode::TestRectangleLevel(int x0, int z0, int width, int depth, int half, int start,
                                             int step, int rowStep)
{
    int row = 0;
    int z = z0 + start;
    int zEnd = z0 + depth;
    for (; z <= zEnd; z += rowStep, row++) {
        int x;
        if (start == 0)
            x = (row & 1) ? 0 : half;
        else
            x = half;
        int* rowBase = &g_gridRow17[z];
        for (int n = x0 + x; n <= x0 + width; n += step) {
            int i = *rowBase + n;
            if (data->vertexFlags[i] & 0xf)
                continue;
            if (!CanDropVertex(n, z)) {
                data->vertexFlags[i] |= 0x40;
                if (data->vertexFlags[i] & 0x80)
                    continue;
                data->vertexFlags[i] |= 0x80;
            } else {
                data->vertexFlags[i] &= ~0x40;
                if (!(data->vertexFlags[i] & 0x80))
                    continue;
                if (data->vertexFlags[i] & 0x10)
                    continue;
                data->vertexFlags[i] &= ~0x80;
            }
            data->b1 = 1;
            PropagateVertexChange(n, z, data->vertexFlags[i] & 0x80);
        }
    }
}

// 0x00482c90: passes a vertex change on to the two vertices it depends on;
// the centre vertex depends on two corners of the parent node, picked by
// the node's position in the parent (+0x2a: x in the low nibble, z in the
// high nibble).
void DrawableGridNode::PropagateVertexChange(int x, int z, int flag)
{
    terrain->vertexChangePropagations++;
    int i = g_gridRow17[z] + x;
    if (x == 8 && z == x) {
        if (parent) {
            if ((childIndex & 0x11) != 0x11 && (childIndex & 0x11) != 0) {
                ((DrawableGridNode*)parent)->SetVertexDirection(childIndex & 0xf, childIndex >> 4, flag, 8, 0);
                ((DrawableGridNode*)parent)->SetVertexDirection((childIndex & 0xf) + 1, (childIndex >> 4) + 1, flag, 1, 0);
            } else {
                ((DrawableGridNode*)parent)->SetVertexDirection(childIndex & 0xf, (childIndex >> 4) + 1, flag, 2, 0);
                ((DrawableGridNode*)parent)->SetVertexDirection((childIndex & 0xf) + 1, childIndex >> 4, flag, 4, 0);
            }
        }
    } else {
        if (g_gridEdges[i].x0 != g_gridEdges[i].x1 || g_gridEdges[i].z0 != g_gridEdges[i].z1) {
            SetVertexDirection(g_gridEdges[i].x0, g_gridEdges[i].z0, flag, g_gridEdges[i].dir0, 0);
            SetVertexDirection(g_gridEdges[i].x1, g_gridEdges[i].z1, flag, g_gridEdges[i].dir1, 0);
        }
    }
}

// 0x00482dd0: sets or clears direction bit `dir` of a vertex, re-tests it
// and forwards border vertices to the parent node. Both paths set one
// `notify` flag; VC6 then threads it into a single notify block and places
// the `!changed` return after it, as retail does (gotos or two notify blocks
// place the return check inline).
void DrawableGridNode::SetVertexDirection(int x, int z, int flag, int dir, GridBaseCell* origin)
{
    if (x < 0 || z < 0 || x > 16 || z > 16)
        return;
    terrain->vertexDirectionSets++;
    int changed = 0;
    int i = g_gridRow17[z] + x;
    GridBaseCell* cell = &block->cells[i];
    int notify = 0;
    if (flag) {
        if (!(data->vertexFlags[i] & (unsigned char)dir)) {
            data->vertexFlags[i] |= (unsigned char)dir;
            changed = 1;
        }
        if (!(data->vertexFlags[i] & 0x80)) {
            data->vertexFlags[i] |= 0x80;
            notify = 1;
        }
    } else {
        data->vertexFlags[i] &= ~(unsigned char)dir;
        if (!(data->vertexFlags[i] & 0xf) && RetestUnpinnedVertex(x, z))
            notify = 1;
    }
    if (notify) {
        data->b1 = 1;
        PropagateVertexChange(x, z, data->vertexFlags[i] & 0x80);
    } else if (flag && !changed)
        return;
    if (parent && !origin && (x == 0 || x == 16 || z == 0 || z == 16))
        ((DrawableGridNode*)parent)->PropagateBorderChange(this, x, z, flag, dir, cell);
}

// 0x00482f00: re-tests a vertex that lost its pins; returns 1 when the
// vertex was dropped.
int DrawableGridNode::RetestUnpinnedVertex(int x, int z)
{
    int i = g_gridRow17[z] + x;
    GridBaseCell* cell = &block->cells[i];
    int result = 0;
    if (childMask && (data->testFrame == terrain->frameCount ||
                      terrain->vertexRetestStamps[i] == terrain->retestStamp)) {
        if (CanDropVertex(x, z)) {
            data->vertexFlags[i] &= ~0x40;
            if ((data->vertexFlags[i] & 0x80) && !(data->vertexFlags[i] & 0x10)) {
                data->vertexFlags[i] &= ~0x80;
                result = 1;
            }
        } else {
            data->vertexFlags[i] |= 0xc0;
        }
    } else if (!(data->vertexFlags[i] & 0x40)) {
        if (cell->errorIndex > g_gridBaseCurveInverse[data->upperErrorLimit]) {
            data->vertexFlags[i] |= 0xc0;
            result = 1;
        } else if (!(data->vertexFlags[i] & 0x10)) {
            data->vertexFlags[i] &= ~0x80;
            result = 1;
        }
    } else if (cell->errorIndex < g_gridBaseCurveInverse[data->lowerErrorLimit]) {
        data->vertexFlags[i] &= ~0x40;
        if (!(data->vertexFlags[i] & 0x10)) {
            data->vertexFlags[i] &= ~0x80;
            result = 1;
        }
    }
    return result;
}

// 0x00483040: forces the sixteen block centres (2 + 4i, 2 + 4j) in (bit 4
// and bit 7) and marks the node.
int DrawableGridNode::ForceBlockCentres()
{
    if (data->b3)
        return 1;
    int i = 2 * 17 + 2;
    for (int bz = 0; bz < 4; bz++, i += 4 * 17 - 16) {
        for (int bx = 0; bx < 4; bx++, i += 4) {
            data->vertexFlags[i] |= 0x10;
            if (!(data->vertexFlags[i] & 0x80)) {
                data->vertexFlags[i] |= 0x80;
                PropagateVertexChange(g_gridEdges[i].x, g_gridEdges[i].z, 0x80);
            }
        }
    }
    data->b3 = 1;
    data->b1 = 1;
    data->visibleBlockMask = 0;
    return 1;
}

// 0x00483100: undoes 0x00483040 for the centres nothing else needs.
int DrawableGridNode::ReleaseBlockCentres()
{
    if (data->b3) {
        int i = 2 * 17 + 2;
        for (int bz = 0; bz < 4; bz++, i += 4 * 17 - 16) {
            for (int bx = 0; bx < 4; bx++, i += 4) {
                if (data->vertexFlags[i] & 0x10) {
                    data->vertexFlags[i] &= ~0x10;
                    if (!(data->vertexFlags[i] & 0x4f)) {
                        int x = g_gridEdges[i].x;
                        int z = g_gridEdges[i].z;
                        if (RetestUnpinnedVertex(x, z))
                            PropagateVertexChange(x, z, 0);
                    }
                }
            }
        }
        data->b3 = 0;
        data->b1 = 1;
        for (int k = 0; k < 16; k++) {
            ((GridBlockRange*)data->blockRanges)[k].end = 0;
            ((GridBlockRange*)data->blockRanges)[k].indexEnd = 0;
        }
    }
    return 1;
}

// 0x00483200: walks a border vertex down the node tree (VC6 turns the final
// child call into a loop, as retail does).
// Each block that looks up a child declares its own `child` (one function-scope
// pointer gave x and z the other two callee-saved registers and reloaded `level`).
void DrawableGridNode::WalkBorderVertex(int x, int z, int flag, int dir, GridBaseCell* origin, int minLevel)
{
    if (level != 0) {
        int shift = 0;
        for (int i = 0; i < level; i++)
            shift += 4;
        int unit = 1 << shift;
        int mask = unit - 1;
        int rx = x & mask;
        if (rx == 0 && (z & mask) == 0) {
            GridBaseCell* cell = &block->cells[g_gridRow17[z >> shift] + (x >> shift)];
            if (cell != origin)
                SetVertexDirection(x >> shift, z >> shift, flag, dir, origin);
        }
        if (children == 0 || level <= minLevel)
            return;
        int cx = x;
        int cz = z;
        int px = x - 1;
        int pz = z - 1;
        int j = level;
        while (j--) {
            cx /= 16;
            cz /= 16;
            px /= 16;
            pz /= 16;
        }
        if (px == cx) {
            if (cx >= 16)
                return;
            if (pz == cz) {
                if (cz >= 16)
                    return;
                DrawableGridNode* child;
                child = (DrawableGridNode*)children[g_gridRow16[cz] + cx];
                if (child == 0)
                    return;
                child->WalkBorderVertex(rx, z & mask, flag, dir, origin, minLevel);
            } else {
                if (cz < 16) {
                    DrawableGridNode* child;
                    child = (DrawableGridNode*)children[g_gridRow16[cz] + cx];
                    if (child)
                        child->WalkBorderVertex(rx, z & mask, flag, dir, origin, minLevel);
                }
                if (pz >= 16)
                    return;
                DrawableGridNode* child;
                child = (DrawableGridNode*)children[g_gridRow16[pz] + cx];
                if (child == 0)
                    return;
                child->WalkBorderVertex(rx, (z & mask) + unit, flag, dir, origin, minLevel);
            }
        } else if (pz == cz) {
            if (cx < 16 && cz < 16) {
                DrawableGridNode* child;
                child = (DrawableGridNode*)children[g_gridRow16[cz] + cx];
                if (child)
                    child->WalkBorderVertex(rx, z & mask, flag, dir, origin, minLevel);
            }
            if (px >= 16 || cz >= 16)
                return;
            DrawableGridNode* child;
            child = (DrawableGridNode*)children[g_gridRow16[cz] + px];
            if (child == 0)
                return;
            child->WalkBorderVertex(rx + unit, z & mask, flag, dir, origin, minLevel);
        } else {
            if (cx < 16) {
                if (cz < 16) {
                    DrawableGridNode* child;
                    child = (DrawableGridNode*)children[g_gridRow16[cz] + cx];
                    if (child)
                        child->WalkBorderVertex(rx, z & mask, flag, dir, origin, minLevel);
                }
                if (pz < 16) {
                    DrawableGridNode* child;
                    child = (DrawableGridNode*)children[g_gridRow16[pz] + cx];
                    if (child)
                        child->WalkBorderVertex(rx, z & mask + unit, flag, dir, origin, minLevel);
                }
            }
            if (px >= 16)
                return;
            if (cz < 16) {
                DrawableGridNode* child;
                child = (DrawableGridNode*)children[g_gridRow16[cz] + px];
                if (child)
                    child->WalkBorderVertex(rx + unit, z & mask, flag, dir, origin, minLevel);
            }
            if (pz >= 16)
                return;
            DrawableGridNode* child;
            child = (DrawableGridNode*)children[g_gridRow16[pz] + px];
            if (child == 0)
                return;
            child->WalkBorderVertex(rx + unit, (z & mask) + unit, flag, dir, origin, minLevel);
        }
        return;
    }
    GridBaseCell* cell = &block->cells[g_gridRow17[z] + x];
    if (cell != origin)
        SetVertexDirection(x, z, flag, dir, origin);
}

// 0x004835c0: a vertex on the border of `child` changed; passes the change to
// the neighbouring children of this node, or for children on this node's own
// border, down from the root node through 0x00483200.
void DrawableGridNode::PropagateBorderChange(DrawableGridNode* child, int x, int z, int flag, int dir,
                                            GridBaseCell* cell)
{
    DrawableGridNode* neighbor;
    if ((child->childIndex & 0xf) != 0 && (child->childIndex & 0xf) != 0xf &&
        (child->childIndex & 0xf0) != 0 && (child->childIndex & 0xf0) != 0xf0) {
        if (x == 0) {
            neighbor = (DrawableGridNode*)children[child->childIndex - 1];
            if (neighbor)
                neighbor->SetVertexDirection(16, z, flag, dir, cell);
            if (z == 0) {
                neighbor = (DrawableGridNode*)children[child->childIndex - 17];
                if (neighbor)
                    neighbor->SetVertexDirection(16, 16, flag, dir, cell);
                neighbor = (DrawableGridNode*)children[child->childIndex - 16];
                if (neighbor)
                    neighbor->SetVertexDirection(0, 16, flag, dir, cell);
            } else if (z == 16) {
                neighbor = (DrawableGridNode*)children[child->childIndex + 15];
                if (neighbor)
                    neighbor->SetVertexDirection(16, 0, flag, dir, cell);
                neighbor = (DrawableGridNode*)children[child->childIndex + 16];
                if (neighbor)
                    neighbor->SetVertexDirection(0, 0, flag, dir, cell);
            }
        } else if (x == 16) {
            neighbor = (DrawableGridNode*)children[child->childIndex + 1];
            if (neighbor)
                neighbor->SetVertexDirection(0, z, flag, dir, cell);
            if (z == 0) {
                neighbor = (DrawableGridNode*)children[child->childIndex - 15];
                if (neighbor)
                    neighbor->SetVertexDirection(0, 16, flag, dir, cell);
                neighbor = (DrawableGridNode*)children[child->childIndex - 16];
                if (neighbor)
                    neighbor->SetVertexDirection(16, 16, flag, dir, cell);
            } else if (z == 16) {
                neighbor = (DrawableGridNode*)children[child->childIndex + 17];
                if (neighbor)
                    neighbor->SetVertexDirection(0, 0, flag, dir, cell);
                neighbor = (DrawableGridNode*)children[child->childIndex + 16];
                if (neighbor)
                    neighbor->SetVertexDirection(16, 0, flag, dir, cell);
            }
        } else if (z == 0) {
            neighbor = (DrawableGridNode*)children[child->childIndex - 16];
            if (neighbor)
                neighbor->SetVertexDirection(x, 16, flag, dir, cell);
        } else if (z == 16) {
            neighbor = (DrawableGridNode*)children[child->childIndex + 16];
            if (neighbor)
                neighbor->SetVertexDirection(x, 0, flag, dir, cell);
        }
    } else {
        GridNode* root = this;
        if (root) {
            while (root->parent)
                root = root->parent;
            int shift = 0;
            for (int i = 0; i < level - 1; i++)
                shift += 4;
            ((DrawableGridNode*)root)->WalkBorderVertex((child->gridX + x) << shift,
                                                        (child->gridZ + z) << shift, flag, dir, cell,
                                                        child->level);
        }
    }
}
