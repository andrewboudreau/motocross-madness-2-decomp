#pragma once

// Griddraw.h -- the reconstructed part of D:\aardvark\VC\krusty2\Griddraw.cpp
// (code 0x0047dda0..0x0048389f). See docs/GRIDDRAW.md for the evidence.
//
// Confirmed (tier 1): RTTI .?AVGridNode@@ (COL 0x0055cb08, vtable 0x00553ec0,
// 2 slots) and .?AVDrawableGridNode@@ (COL 0x0055cad8, vtable 0x00553e98,
// 9 slots, single base GridNode at mdisp 0). The DrawableGridNode constructor
// 0x0047e540 writes its vptr at 0x0047e562; the destructor 0x0047ec60 writes
// it again and calls the GridNode destructor 0x004838a0.
// Member, method and type names are provisional (tier 3) unless noted.

#include "TrackGameGlobal.h"
#include "Gridbase.h"
#include "GroundFogableObject.h"

class FileStream;
struct GridVertex;
class Camera;
class ManagedTexture;
class LightManager;

// The grid caches share AgeManager's 0x14-byte manager and entry records.
// Eviction receives owner and context; callbacks may ignore the second value.
#include "AgeEntry.h"
#include "AgeManager.h"

// Boundary view of the renderer at Terrain+0x18 (thiscall virtuals). Slot 7
// takes (stage, state, value) like a texture-stage state, slot 8 a render
// state (D3DRENDERSTATE_TEXTUREPERSPECTIVE, 1/0, 0), slot 15 draws an indexed
// list (primitive 4, vertex format, vertices, count, indices, count, flags):
// RenderTarget's SetTextureStageState, SetRenderState and DrawIndexedPrimitive
// slots (RenderTarget.h). Names tier 3.
class GridRenderDevice {
public:
    virtual void DeletingDestructor() = 0;  // ~RenderTarget (deleting wrapper 0x004e8c80)
    virtual void BeginScene() = 0;
    virtual void EndScene() = 0;
    virtual void Blit() = 0;
    virtual void LockSurface() = 0;
    virtual void UnlockSurface() = 0;
    virtual void GetTextureStageState() = 0;
    virtual void SetTextureStageState(int stage, int state, int value) = 0;
    virtual void SetRenderState(int state, int value, int force) = 0;
    virtual void GetRenderState() = 0;
    virtual void SetTextureBlend() = 0;
    virtual void ClearTexture() = 0;
    virtual void Clear() = 0;
    virtual void SupportsTextureFormat() = 0;
    virtual void SetViewport() = 0;
    virtual int DrawIndexedPrimitive(int primitive, int format, void* vertices, int vertexCount,
                                     unsigned short* indices, int indexCount, int flags) = 0;

    void* targetDisplay;
    Camera* camera;                            // the camera the box test takes (0x00481de0)
};

#include "../krusty2/visibility/VisibilityClipperGlobal.h"   // 0x00575a98

// Boundary view of Terrain (RTTI .?AVTerrain@@; reconstructed in
// src/krusty2/broadphase/Terrain.h). Only the members this file touches.
struct GridTerrain {
    unsigned char field_0x000[0x18];
    GridRenderDevice* renderer;
    unsigned char field_0x01c[0x2c - 0x1c];
    GroundFogableObject groundFogable;         // Terrain's second base (0x00484f10 fogs unlit vertices)
    void* colorMapper;                         // Terrain colorMapper
    void* directDrawPalette;                   // Terrain directDrawPalette
    int updateTextureCoordinates;              // enables texture coordinate updates
    void* stream;                               // Terrain stream (a TerrainStream*)
    float gridCellSize;
    void* heightField;                         // Terrain heightField
    float boundsMin[3];                        // Terrain boundsMin
    float boundsMax[3];                        // Terrain boundsMax
    float viewerX;                             // +0x60..+0x68 viewer position (0x00481cc0)
    float viewerY;
    float viewerZ;
    int appliedDrawDistance;                  // (Terrain.h name)
    int cameraFocalLength;                    // Terrain cameraFocalLength (0x00507836)
    float drawDistanceRatio;  // Terrain 0x00507bb0: appliedDrawDistance / cameraFocalLength; scales the error limits (0x004815e0)
    float drawDistanceRatioSquared;  // Terrain 0x00507bb0: square of +0x74; CanDropVertex's limit factor (0x00481cc0)
    float invDistanceRatioSq;                   // Terrain invDistanceRatioSq
    float invDistanceRatio;                     // Terrain invDistanceRatio
    int runMeshChecks;                          // Terrain runMeshChecks
    int indicesDrawn;                          // indices drawn
    int verticesDrawn;                         // vertices drawn
    int vertexErrorTests;                     // incremented per vertex error test
    int field_0x94;
    int detailUpdates;                        // incremented per detail update (0x004815e0)
    int vertexDirectionSets;  // incremented per SetVertexDirection call (0x00482dd0)
    int vertexChangePropagations;  // incremented per PropagateVertexChange call (0x00482c90)
    int bufferRebuilds;                       // incremented per buffer rebuild (0x0047f840)
    int verticesPinned;                        // vertices pinned by 0x00482760
    int verticesReleased;                      // vertices released by 0x00482760
    int vertexTests;                          // incremented per vertex test (0x00482a40)
    int frameCount;                           // Terrain +0xb4, incremented by PrepareGeometry 0x00507610 (0x00507861) after the visibility walk
    int vertexRetestStamps[17 * 17];  // per vertex: set to retestStamp by 0x00482760, compared by 0x00482f00; cleared by the first node
    int retestStamp;  // incremented per RetestChangedVertices (0x00482760); stamps vertexRetestStamps
    int ownedObjectCount;                       // Terrain ownedObjectCount
    void* ownedObjects[(0xbe8 - 0x544) / 4];    // +0x544 Terrain ownedObjects (BaseObject*)
    unsigned char field_0xbe8[0xbec - 0xbe8];
    int drawDistance;                           // Terrain drawDistance
    int qualityIndex;                           // Terrain qualityIndex
    int drawDistanceDirty;                      // Terrain drawDistanceDirty
    unsigned char field_0xbf8[0xbfc - 0xbf8];
    int profileEval;                            // Terrain profileEval
    int profileMesh;                            // Terrain profileMesh
    int profileSetup;                           // Terrain profileSetup
    unsigned char field_0xc08[0xc10 - 0xc08];
    int blockCount;                             // Terrain blockCount
    GridBaseBlock** blocks;
    unsigned char surfaceDesc[0xc30 - 0xc18];   // Terrain surfaceDesc (a TerrainSurfaceDesc; bytes kept)
    float invGridCellSize;                      // Terrain invGridCellSize
    unsigned char useVertexNormals;  // Terrain::Load sets it with the +0xc40 sink; bit 0 -> node b2 (normals written, sink called)
    unsigned char field_0xc35[3];
    int childTableOffset;                     // stream offset of the child tables
    int detailTexture;  // Terrain::Load's 0x0050a590 texture (testnoise.tga); set -> 0x00480c90 writes detail coordinates
    LightManager* vertexSink;                  // LightVertices 0x0049e4a0 gets (&transform, count, buffer + 0xc, buffer, 0x20, 0)
                                               // after a node rebuilds its vertex buffer
    float transform[16];                       // transform
    int textureAgeManager;  // Grid1.h's Grid1Terrain view: the node texture AgeManager
    AgeManager* ageManager;
    Camera* camera;                            // its screenMatrix[0] (+0xec) goes to the box test
    unsigned int detailAverageColor;            // Terrain detailAverageColor
    unsigned char field_0xc94[0xc9c - 0xc94];
    union {
        float field_0xc9c;
        int unlitColor;                        // copied into unlit vertices (0x00480c90)
    };
    union {
        float field_0xca0;
        int unlitSpecular;
    };
    int qualityParamA;                         // detail limit for the close-up stage state
    int qualityParamB;
    int canSinglePassDual;                    // Terrain slot 14 prints it as "CanSinglePassDual"
    int lowestQualityOverride;
    int closeUpStateSet;                      // close-up stage state set
};

// Per-node draw data (DebugCalloc'd 0x1c0 or 0x540 bytes by 0x0047e600;
// freed with plain delete by the destructor). Offsets tier 2.
struct GridNodeDrawData {
    unsigned char vertexFlags[17 * 17];        // per-vertex bytes, row g_gridRow17[z] + x (bit 7 tested)
    unsigned char b0 : 1;                      // bit 0
    unsigned char b1 : 1;                      // bit 1
    unsigned char b2 : 1;                      // bit 2
    unsigned char b3 : 1;                      // bit 3
    unsigned short lowerErrorLimit;  // 0x004815e0 from the nearest distance; vertices with curve error below it drop (0x00482f00)
    unsigned short upperErrorLimit;  // 0x004815e0 from the farthest distance; vertices with curve error above it stay (0x00482f00)
    unsigned short previousLowerErrorLimit;  // copy of +0x122 before 0x004815e0 recomputes it (0x00482760 retests the band)
    unsigned short previousUpperErrorLimit;  // copy of +0x124 before 0x004815e0 recomputes it (0x00482760 retests the band)
    short triangleCount;                       // triangles in this node's index list
    short childTriangleCount;                  // children's +0x12a/+0x12c summed into the parent
    short pad_0x12e;                          // no retail access
    int testFrame;                            // GridTerrain::frameCount when 0x004826d0/0x00482760 last tested the node; 0x00482f00 then runs the full drop test
    void* vertexBuffer;                        // 32-byte vertices (DebugFree'd, line 0x330/0x35a)
    void* indexBuffer;                         // 16-bit indices (line 0x337/0x361)
    short vertexCount;
    short indexCount;                          // three per triangle
    short vertexBufferBytes;                   // size charged to g_gridDrawMemory for +0x134
    short indexBufferBytes;                    // size charged for +0x138
    AgeEntry ageEntry;
    float texOriginU;  // vertex cache u = ((x - origin) * texStep + texOriginU) * 0.9375 + 1/32 (0x0047de90)
    float texOriginV;  // vertex cache v origin (0x0047de90), as texOriginU
    float texStep;  // texture coordinate step per grid sample (0x0047de90); x4 per 4x4 block build
    float gridMinX;  // gridX << shift (0x0047e600); box and distance bounds in grid units
    float gridMinZ;  // gridZ << shift (0x0047e600)
    float gridMaxX;  // gridMinX + (16 << shift) (0x0047e600)
    float gridMaxZ;  // gridMinZ + (16 << shift) (0x0047e600)
    float inverseErrorScale;  // abs(1 / (heightScale * reliefScale)) (0x0047e600); scales the error limits
    short visibleBlockMask;  // bit n set when 4x4 block n passes the frustum test (0x00481a20)
    short pad_0x17a;                          // no retail access
    void* blockRanges;  // sixteen GridBlockRange records (data + 0x180) or null (0x0047e600)
};

// Three floats (math/Vec3.h); the constructor builds a temporary that is
// then copied (0x0047e600 sets the extent to (0.1, 0.1, 0.1) through a
// stack copy).
#include "../krusty2/math/Vec3.h"

class GridNode {
public:
    virtual ~GridNode();                                        // 0x004838a0 (slot 0 0x004838f0)
    // 0x00483d40 (ret 0x18, GridNode.cpp): first crossing of the segment p0..p1
    // (node-local x, y grid units; z height) with the height field: walks the
    // grid-line crossings cell by cell, recurses into children whose height
    // range the segment reaches and intersects the two cell triangles in a leaf.
    // Writes *out in parent units, the leaf to *outNode and the rounded hit
    // coordinates to *outX/*outZ (each when non-null); returns 1 on a hit.
    virtual int IntersectSegment(Vec3* p0, Vec3* p1, Vec3* out, GridNode** outNode,
                                 int* outX, int* outZ);
    // The leaf whose grid position is (x, z), or 0 (GridNode.cpp).
    GridNode* FindLeaf(int x, int z);
    // 0x00483910 (ret 0x14, GridNode.cpp): descends to the leaf holding sample
    // (x, z) and writes the four corner heights, normals and sample bytes of
    // that cell (order (x,z), (x+1,z), (x,z+1), (x+1,z+1)); returns 1, or 0
    // with heights 0, normals (0,1,0) and bytes 0 when no leaf exists.
    int GetCellCorners(int x, int z, float* heights, Vec3* normals, unsigned char* bytes);

    GridNode** children;                       // 256 entries (0x400 bytes)
    GridNode* parent;
    GridBaseBlock* block;
    float reliefScale;  // from the stream; scales height - baseHeight (and flips normals when negative)
    float heightScale;  // from the stream; scales the whole cell height (0x00483910, 0x00481cc0)
    float minHeight;  // from the stream; widens boundsMin.y, box bottom; segment test skips children below
    float maxHeight;  // from the stream; widens boundsMax.y, box top; segment test skips children above
    unsigned short maxError;  // from the stream; <= lowerErrorLimit makes the node coarse, releasing children (0x004824c0)
    unsigned short blockIndex;                 // index into Terrain::blocks
    unsigned short gridX;                      // position in units of 16 << shift
    unsigned short gridZ;
    unsigned char level;
    unsigned char shift;
    unsigned char childIndex;                  // slot in the parent's children: x low nibble, z high nibble
    unsigned char field_0x2b;
    int childListOffset;  // from the stream; childOffsets read at terrain childTableOffset + it; 0: no children
    int* childOffsets;                        // child stream offsets (0x400 bytes)
};

// Records at GridNodeExtra::blockRecords (one per 4 x 4 block);
// +0 comes from the node's stream header, +4 starts at 0.
struct GridBlockRecord {
    int textureReference;  // stream header word; Grid1BlockTexture packs own bit and table index (0xfffe/0xffff: none)
    int texture;  // Grid1BlockTexture texture (Grid1.h)
    unsigned char ageEntry[0x1c - 0x08]; // Grid1.h AgeEntry ageEntry (bytes kept)
    float mappingScale;  // RemapTexCoordsIfMoved scale; 1.0 after a rebuild (0x0047f210)
    float mappingOffsetU;  // RemapTexCoordsIfMoved offsetU; 0 after a rebuild
    float mappingOffsetV;  // RemapTexCoordsIfMoved offsetV; 0 after a rebuild
    float detail;                              // detail of the block
};

// Block at DrawableGridNode+0x3c (inside the draw data at +0x180, or +0x240
// for nodes with per-block ranges). Offsets tier 2.
struct GridNodeExtra {
    int byteCount;                             // byte count read from the stream
    void* data;                                // DebugMalloc'd, byteCount bytes
    ManagedTexture* texture;                   // tested before slot 4(-1); TextureMap+0x68 bit 0 enables the coordinate remap (0x00510910)
    int textureReference;  // stream header; Grid1NodeExtra packs own bit and texture table index
    int builtTexture;                          // Grid1.h's builtTexture: the node texture BuildNodeTexture takes from Terrain's pool
    unsigned char ageEntry[0x28 - 0x14]; // Grid1.h AgeEntry ageEntry (bytes kept)
    float mappingScale;  // RemapTexCoordsIfMoved scale; 1.0 after a rebuild
    float mappingOffsetU;  // RemapTexCoordsIfMoved offsetU; 0 after a rebuild
    float mappingOffsetV;  // RemapTexCoordsIfMoved offsetV; 0 after a rebuild
    float detail;                              // detail of the whole node
    GridBlockRecord* blockRecords;             // sixteen records or null
    unsigned char textureFlags[4]; // Grid1.h textureFlags (bytes kept)
};

// Twelve-byte entries at GridNodeDrawData::blockRanges, one per 4 x 4 block
// in Z order; +0 is the running end of the block's index range.
struct GridBlockRange {
    short end;                                 // running end of the vertex range
    short indexEnd;                            // running end of the index range
    float centerY;                             // box centre height (0x00481a20)
    float extentY;                             // box half height
};

class DrawableGridNode : public GridNode {
public:
    // Only terrain and parent are used; the rest are DrawableGridNodeSharedTextures' arguments
    // (the stream and bounds passed as ints).
    DrawableGridNode(int stream, int loadChildren, GridNode* parent, GridTerrain* terrain, int level, int shift,
                     int x, int z, int index, int boundsMin, int boundsMax);  // 0x0047e540 (ret 0x2c)
    virtual ~DrawableGridNode();                                // 0x0047ec60 (slot 0 0x0047e5e0)
    DrawableGridNode* ReadNode(FileStream* stream, int loadChildren, DrawableGridNode* parent,
                               int level, int shift, int x, int z, int index,
                               float* boundsMin, float* boundsMax); // 0x0047e600 (ret 0x28)
    virtual GridNode* CreateChildNode(FileStream* stream, int loadChildren, DrawableGridNode* parent,
                                      int level, int shift, int x, int z, int index,
                                      void* boundsMin, void* boundsMax) { return 0; }
    virtual void SelectTexture(float distance) {}                // 0x004806f0 (shared)
    virtual void RequestTextureSize(int a) {}                  // 0x004806f0 (shared)
    virtual void ReadExtraData(FileStream* stream) {} // 0x004806f0 (shared)
    virtual void BindNodeTexture() {}                       // 0x0044d710 (shared)
    virtual void BindBlockTexture(int a) {}                  // 0x004806f0 (shared)
    virtual int GetBlockTextureSize(int a) { return 0; }        // 0x004da550 (shared)

    void ReleaseVertexBuffers(int recurse);                    // 0x0047edb0 (ret 4)
    int WalkVisibleFromRoot();
    int WalkVisibleQuadrants(int x, int z, int size, int quad); // 0x0047ef80 (ret 0x10)
    int RebuildBlockBuffers();
    int RebuildWholeNodeBuffers();
    int EmitDiagonalTriangles(int level, int n, int x, int z, int dx, int dz, int* closed); // 0x0047fce0 (ret 0x1c)
    void EmitLeafEdgeFan(int x, int z, int dx, int dz, int n); // 0x0047fe70 (ret 0x14)
    int EmitEdgeTriangles(int level, int n, int x, int z, int dx, int dz, int* closed); // 0x00480200 (ret 0x1c)
    int AppendCornerTriangle(int n, int x, int z, int dx, int dz); // 0x00480700 (ret 0x14)
    int DrawVisible(void* target);                    // 0x00480900 (ret 4)
    int DrawVisibleWithDetail(void* target, int detailPass);            // 0x00480920 (ret 8)
    int DrawVisibleQuadrants(void* target, int x, int z, int size, int quad, int detailPass); // 0x00480940 (ret 0x18)
    int DrawVisibleBlock(void* target, int x, int z, int size, int quad, int detailPass); // 0x00480ad0 (ret 0x18)
    void SubmitUnlitRange(int detailPass, GridVertex* vertices, int vertexCount, unsigned short* indices,
                               int indexCount, int block);      // 0x00480c90 (ret 0x18)
    void SubmitLitRange(int detailPass, GridVertex* vertices, int vertexCount, unsigned short* indices,
                               int indexCount, int block);      // 0x00480fb0 (ret 0x18)
    int WalkSlot4FromRoot();                                // WalkSlot4Quadrants(0, 0, 16, 0)
    int WalkSlot4Quadrants(int x, int z, int size, int quad); // 0x00481180 (ret 0x10): quadrant walk calling slot 4
    int WalkSlot4Block(int x, int z, int size, int quad); // 0x00481300 (ret 0x10)
    // Counts seams where neighbouring children disagree (the
    // count is never used) and recurses into the children.
    void CountEdgeDifferences();
    void TestDroppableVertices();                               // CanDropVertex over every leaf
    int TestBlockFrustum(int quad);                        // 0x00481a20 (ret 4)
    float BlockDistance(int block);                     // 0x00481b30 (ret 4)
    float ComputeViewerDetail(int coarse);                    // 0x004815e0 (ret 4): from the viewer's distance to the bounds
    int CanDropVertex(int x, int z);                    // 0x00481cc0 (ret 8)
    int TestVisibility(void* stream, void* screenMatrix);              // 0x00481db0 (ret 8)
    // 0x00481de0 (ret 0x28): tests the box against the clipper and recurses
    // into the four quadrant boxes (x, z, size; depth and quadrant path)
    // down to the child blocks, updating childMask; returns the visible count.
    int WalkVisibilityQuadrants(void* stream, void* screenMatrix, float* center, float* extent, int x, int z,
                                int size, int depth, int path, int coarse);
    void UpdateLevelOfDetail(FileStream* stream, void* screenMatrix, int recurse,
                               int coarse);                     // 0x004824c0 (ret 0x10)
    void PropagateFullMask();
    void RetestChangedVertices();
    void TestVertex(int x, int z);                   // 0x00482a40 (ret 8)
    void TestNodeVertices();
    void TestRectangleLevel(int x0, int z0, int width, int depth, int half, int start, int step,
                               int rowStep);                    // 0x00482b40 (ret 0x20)
    void PropagateVertexChange(int x, int z, int flag);         // 0x00482c90 (ret 0xc)
    void SetVertexDirection(int x, int z, int flag, int dir, GridBaseCell* origin); // 0x00482dd0 (ret 0x14)
    int RetestUnpinnedVertex(int x, int z);                    // 0x00482f00 (ret 8)
    int ForceBlockCentres();
    int ReleaseBlockCentres();
    void WalkBorderVertex(int x, int z, int flag, int dir, GridBaseCell* origin,
                          int minLevel);                   // 0x00483200 (ret 0x18)
    void PropagateBorderChange(DrawableGridNode* child, int x, int z, int flag, int dir,
                               GridBaseCell* cell);             // 0x004835c0 (ret 0x18)
    void OnMaskCleared();                               // 0x00464e90 (shared empty body)

    GridTerrain* terrain;
    GridNodeDrawData* data;
    GridNodeExtra* extra;                      // points into data
    int childMask;                             // bit 1..4: 8-cell quadrants, 5..: 4-cell
    Vec3 center;                           // bounding box centre (world units)
    Vec3 extent;                           // half extents
};

// AgeManager eviction callback for a node's vertex buffers.
int EvictNodeBuffers(void* owner, int context);

// One link of the 17 x 17 vertex grid (0x006754e0, 32 bytes each). The
// first two words are filled by 0x0047e4d0, the rest by 0x0047e340.
struct GridEdge {
    int x;
    int z;
    int x0;
    int z0;
    int x1;
    int z1;
    int dir0;                                   // direction bit passed with (x0, z0)
    int dir1;                                   // direction bit passed with (x1, z1)
};
extern GridEdge g_gridEdges[17 * 17];

// Fills the neighbours of (x, z) for one subdivision step.
void FindEdgeNeighbours(int x, int z, int h, int v, int maskX, int maskZ, GridEdge* out);
// One subdivision level of the edge table.
void BuildEdgeLevel(int half, int start, int step, int rowStep);

// One cached vertex (32 bytes; tier 2 from 0x0047de90's stores).
struct GridVertex {
    float x;
    float y;
    float z;
    union {
        float nx;                              // normal x (data b2 set)
        int packed;                            // otherwise 0 or (dx << 16) + dz
    };
    union {
        float ny;  // normal y (data b2 set) or a second coordinate pair (0x0047de90)
        int color;                             // diffuse colour for unlit draws (0x00480c90)
    };
    union {
        float nz;  // normal z (data b2 set) or a second coordinate pair (0x0047de90)
        int specular;                          // specular colour for unlit draws
    };
    float u;
    float v;
};

struct GridVertexSlot {
    unsigned int stamp;
    int index;
};

// The vertex cache global at 0x00677910 (size 0x2d74). Its constructor is
// inlined in the dynamic initializer 0x0047dde0 (stamp = -1, then Reset(0));
// the destructor 0x0047de10 is empty.
class GridVertexCache {
public:
    GridVertexCache() { stamp = -1; Reset(0); }
    ~GridVertexCache() {}
    void Reset(DrawableGridNode* node);        // 0x0047de20 (ret 4)
    int GetVertex(int x, int z);               // 0x0047de90 (ret 8)

    DrawableGridNode* node;
    unsigned int stamp;
    GridVertexSlot slots[17 * 17];
    GridVertex vertices[17 * 17];
    int count;
    int originX;
    int originZ;
    int shift;
    GridBaseCell* cells;
    float reliefScale;  // the node's reliefScale, latched by the first vertex (0x0047de90)
    float texOriginV;  // the draw data's texOriginV (0x0047de90)
    float texOriginU;  // the draw data's texOriginU (0x0047de90)
    float texStep;  // the draw data's texStep (0x0047de90)
    int field_0x2d54;
    float scale;
    float minY;
    float maxY;
    int lowestQualityOverride;  // the terrain's lowestQualityOverride; selects the detail coordinate pair (0x0047de90)
    float unlitColor;  // the terrain's unlitColor bits, copied into unlit vertices (0x0047de90)
    float unlitSpecular;  // the terrain's unlitSpecular bits, copied into unlit vertices (0x0047de90)
    float detailTexScale;  // g_gridDrawNormalScale (x16 at level 1): step of the detail coordinate pair
};
