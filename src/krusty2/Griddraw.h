// Griddraw.h
//
// The terrain's height field: a tree of GridNodes, each covering 16 x 16
// cells of its parent, and DrawableGridNode, the node Griddraw.cpp draws.
// The terrain and its renderer appear here as the nodes use them.
#ifndef GRIDDRAW_H
#define GRIDDRAW_H

#include "TrackGameGlobal.h"
#include "Gridbase.h"
#include "GroundFogableObject.h"

class FileStream;
struct GridVertex;
class Camera;
class ManagedTexture;
class LightManager;
class RenderTarget;

// The grid caches share AgeManager's manager and entry records.
// Eviction receives owner and context; callbacks may ignore the second value.
#include "AgeEntry.h"
#include "AgeManager.h"

// The renderer as the nodes call it: RenderTarget's virtual methods, of which
// they use SetTextureStageState, SetRenderState and DrawIndexedPrimitive.
class GridRenderDevice {
public:
    virtual void DeletingDestructor() = 0;  // ~RenderTarget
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
    Camera* camera;                            // the camera the visibility walk tests boxes with
};

#include "VisibilityClipperGlobal.h"

// The terrain (Terrain.h) as the nodes read it: only the members they touch.
struct GridTerrain {
    unsigned char field_0x000[0x18];
    GridRenderDevice* renderer;
    unsigned char field_0x01c[0x2c - 0x1c];
    GroundFogableObject groundFogable;         // Terrain's second base (its FogVertices fogs unlit vertices)
    void* colorMapper;                         // Terrain colorMapper
    void* directDrawPalette;                   // Terrain directDrawPalette
    int updateTextureCoordinates;              // enables texture coordinate updates
    void* stream;                               // Terrain stream (a TerrainStream*)
    float gridCellSize;
    void* heightField;                         // Terrain heightField
    float boundsMin[3];                        // Terrain boundsMin
    float boundsMax[3];                        // Terrain boundsMax
    float viewerX;                             // the viewer's position (CanDropVertex)
    float viewerY;
    float viewerZ;
    int appliedDrawDistance;                  // (Terrain.h name)
    int cameraFocalLength;                    // Terrain cameraFocalLength
    float drawDistanceRatio;  // appliedDrawDistance / cameraFocalLength (Terrain::ComputeRatios); scales the error limits
    float drawDistanceRatioSquared;  // its square; CanDropVertex's limit factor
    float invDistanceRatioSq;                   // Terrain invDistanceRatioSq
    float invDistanceRatio;                     // Terrain invDistanceRatio
    int runMeshChecks;                          // Terrain runMeshChecks
    int indicesDrawn;                          // indices drawn
    int verticesDrawn;                         // vertices drawn
    int vertexErrorTests;                     // incremented per vertex error test
    int field_0x94;
    int detailUpdates;                        // incremented per detail update (ComputeViewerDetail)
    int vertexDirectionSets;  // incremented per SetVertexDirection call
    int vertexChangePropagations;  // incremented per PropagateVertexChange call
    int bufferRebuilds;                       // incremented per buffer rebuild
    int verticesPinned;                        // vertices pinned by RetestChangedVertices
    int verticesReleased;                      // vertices released by RetestChangedVertices
    int vertexTests;                          // incremented per vertex test (TestVertex)
    int frameCount;                           // Terrain frameCount, which PrepareGeometry increments after the visibility walk
    int vertexRetestStamps[17 * 17];  // per vertex: set to retestStamp by RetestChangedVertices, compared by RetestUnpinnedVertex; cleared by the first node
    int retestStamp;  // incremented per RetestChangedVertices; stamps vertexRetestStamps
    int ownedObjectCount;                       // Terrain ownedObjectCount
    void* ownedObjects[(0xbe8 - 0x544) / 4];    // Terrain ownedObjects (BaseObject*)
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
    unsigned char useVertexNormals;  // Terrain::Load sets it with vertexSink; bit 0 becomes each node's b2 (normals written, sink called)
    unsigned char field_0xc35[3];
    int childTableOffset;                     // stream offset of the child tables
    int detailTexture;  // Terrain::Load's TerrainLoadTexture texture (testnoise.tga); when set, SubmitUnlitRange writes detail coordinates
    LightManager* vertexSink;                  // its LightVertices lights a node's vertices
                                               // after the node rebuilds its vertex buffer
    float transform[16];                       // transform
    int textureAgeManager;  // Grid1.h's Grid1Terrain view: the node texture AgeManager
    AgeManager* ageManager;
    Camera* camera;                            // its screenMatrix[0] goes to the box test
    unsigned int detailAverageColor;            // Terrain detailAverageColor
    unsigned char field_0xc94[0xc9c - 0xc94];
    union {
        float field_0xc9c;
        int unlitColor;                        // copied into unlit vertices (SubmitUnlitRange)
    };
    union {
        float field_0xca0;
        int unlitSpecular;
    };
    int qualityParamA;                         // detail limit for the close-up stage state
    int qualityParamB;
    int canSinglePassDual;                    // Terrain::Render3D prints it as "CanSinglePassDual"
    int lowestQualityOverride;
    int closeUpStateSet;                      // close-up stage state set
};

// A node's draw data. ReadNode allocates it, with the block ranges and block
// records after it when the node has them; the destructor frees it.
struct GridNodeDrawData {
    unsigned char vertexFlags[17 * 17];        // per-vertex bytes, row g_gridRow17[z] + x (bit 7 tested)
    unsigned char b0 : 1;
    unsigned char b1 : 1;
    unsigned char b2 : 1;
    unsigned char b3 : 1;
    unsigned short lowerErrorLimit;  // from the nearest distance (ComputeViewerDetail); vertices with curve error below it drop
    unsigned short upperErrorLimit;  // from the farthest distance; vertices with curve error above it stay
    unsigned short previousLowerErrorLimit;  // lowerErrorLimit before the last update (RetestChangedVertices retests the band)
    unsigned short previousUpperErrorLimit;  // upperErrorLimit before the last update
    short triangleCount;                       // triangles in this node's index list
    short childTriangleCount;                  // the children's triangleCount and childTriangleCount, summed
    short pad_0x12e;                          // not used
    int testFrame;                            // GridTerrain::frameCount when PropagateFullMask or RetestChangedVertices last tested the node; RetestUnpinnedVertex then runs the full drop test
    void* vertexBuffer;                        // the node's GridVertices
    void* indexBuffer;                         // 16-bit indices
    short vertexCount;
    short indexCount;                          // three per triangle
    short vertexBufferBytes;                   // size charged to g_gridDrawMemory for vertexBuffer
    short indexBufferBytes;                    // size charged for indexBuffer
    AgeEntry ageEntry;
    float texOriginU;  // vertex cache u = ((x - origin) * texStep + texOriginU) * 0.9375 + 1/32
    float texOriginV;  // vertex cache v origin, as texOriginU
    float texStep;  // texture coordinate step per grid sample; x4 per 4x4 block build
    float gridMinX;  // gridX << shift (ReadNode); box and distance bounds in grid units
    float gridMinZ;  // gridZ << shift
    float gridMaxX;  // gridMinX + (16 << shift)
    float gridMaxZ;  // gridMinZ + (16 << shift)
    float inverseErrorScale;  // |1 / (heightScale * reliefScale)|; scales the error limits
    short visibleBlockMask;  // bit n set when 4x4 block n passes the frustum test (TestBlockFrustum)
    short pad_0x17a;                          // not used
    void* blockRanges;  // sixteen GridBlockRange records right after the draw data, or null
};

#include "Vec3.h"

class GridNode {
public:
    virtual ~GridNode();
    // First crossing of the segment p0..p1 (node-local x, y grid units;
    // z height) with the height field: walks the grid-line crossings cell by
    // cell, recurses into children whose height range the segment reaches and
    // intersects the two cell triangles in a leaf. Writes *out in parent units,
    // the leaf to *outNode and the rounded hit coordinates to *outX/*outZ (each
    // when non-null); returns 1 on a hit (GridNode.cpp).
    virtual int IntersectSegment(Vec3* p0, Vec3* p1, Vec3* out, GridNode** outNode,
                                 int* outX, int* outZ);
    // The leaf whose grid position is (x, z), or 0 (GridNode.cpp).
    GridNode* FindLeaf(int x, int z);
    // Descends to the leaf holding sample (x, z) and writes the four corner
    // heights, normals and sample bytes of that cell (order (x,z), (x+1,z),
    // (x,z+1), (x+1,z+1)); returns 1, or 0 with heights 0, normals (0,1,0) and
    // bytes 0 when no leaf exists (GridNode.cpp).
    int GetCellCorners(int x, int z, float* heights, Vec3* normals, unsigned char* bytes);

    GridNode** children;                       // 256 entries
    GridNode* parent;
    GridBaseBlock* block;
    float reliefScale;  // from the stream; scales height - baseHeight (and flips normals when negative)
    float heightScale;  // from the stream; scales the whole cell height (GetCellCorners, CanDropVertex)
    float minHeight;  // from the stream; widens boundsMin.y, box bottom; segment test skips children below
    float maxHeight;  // from the stream; widens boundsMax.y, box top; segment test skips children above
    unsigned short maxError;  // from the stream; <= lowerErrorLimit makes the node coarse, releasing children (UpdateLevelOfDetail)
    unsigned short blockIndex;                 // index into Terrain::blocks
    unsigned short gridX;                      // position in units of 16 << shift
    unsigned short gridZ;
    unsigned char level;
    unsigned char shift;
    unsigned char childIndex;                  // slot in the parent's children: x low nibble, z high nibble
    unsigned char field_0x2b;
    int childListOffset;  // from the stream; childOffsets read at terrain childTableOffset + it; 0: no children
    int* childOffsets;                        // child stream offsets, 256 entries
};

// Records at GridNodeExtra::blockRecords (one per 4 x 4 block);
// textureReference comes from the node's stream header, texture starts at 0.
struct GridBlockRecord {
    int textureReference;  // stream header word; Grid1BlockTexture packs own bit and table index (0xfffe/0xffff: none)
    int texture;  // Grid1BlockTexture texture (Grid1.h)
    unsigned char ageEntry[0x1c - 0x08]; // Grid1.h AgeEntry ageEntry (bytes kept)
    float mappingScale;  // RemapTexCoordsIfMoved scale; 1.0 after a rebuild (RebuildBlockBuffers)
    float mappingOffsetU;  // RemapTexCoordsIfMoved offsetU; 0 after a rebuild
    float mappingOffsetV;  // RemapTexCoordsIfMoved offsetV; 0 after a rebuild
    float detail;                              // detail of the block
};

// A node's extra data (DrawableGridNode::extra), allocated with its draw
// data: after it, or after the block ranges in nodes that have them.
struct GridNodeExtra {
    int byteCount;                             // byte count read from the stream
    void* data;                                // DebugMalloc'd, byteCount bytes
    ManagedTexture* texture;                   // tested before RequestTextureSize with -1; bit 0 of its mapFlags enables the coordinate remap (RemapTexCoordsIfMoved)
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

// The entries at GridNodeDrawData::blockRanges, one per 4 x 4 block in Z
// order.
struct GridBlockRange {
    short end;                                 // running end of the vertex range
    short indexEnd;                            // running end of the index range
    float centerY;                             // box centre height (TestBlockFrustum)
    float extentY;                             // box half height
};

class DrawableGridNode : public GridNode {
public:
    // Only terrain and parent are used; the rest are DrawableGridNodeSharedTextures' arguments
    // (the stream and bounds passed as ints).
    DrawableGridNode(int stream, int loadChildren, GridNode* parent, GridTerrain* terrain, int level, int shift,
                     int x, int z, int index, int boundsMin, int boundsMax);
    virtual ~DrawableGridNode();
    DrawableGridNode* ReadNode(FileStream* stream, int loadChildren, DrawableGridNode* parent,
                               int level, int shift, int x, int z, int index,
                               float* boundsMin, float* boundsMax);
    virtual GridNode* CreateChildNode(FileStream* stream, int loadChildren, DrawableGridNode* parent,
                                      int level, int shift, int x, int z, int index,
                                      void* boundsMin, void* boundsMax) { return 0; }
    virtual void SelectTexture(float distance) {}
    virtual void RequestTextureSize(int a) {}
    virtual void ReadExtraData(FileStream* stream) {}
    virtual void BindNodeTexture() {}
    virtual void BindBlockTexture(int a) {}
    virtual int GetBlockTextureSize(int a) { return 0; }

    void ReleaseVertexBuffers(int recurse);
    int WalkVisibleFromRoot();
    int WalkVisibleQuadrants(int x, int z, int size, int quad);
    int RebuildBlockBuffers();
    int RebuildWholeNodeBuffers();
    int EmitDiagonalTriangles(int level, int n, int x, int z, int dx, int dz, int* closed);
    void EmitLeafEdgeFan(int x, int z, int dx, int dz, int n);
    int EmitEdgeTriangles(int level, int n, int x, int z, int dx, int dz, int* closed);
    int AppendCornerTriangle(int n, int x, int z, int dx, int dz);
    int DrawVisible(RenderTarget* target);
    int DrawVisibleWithDetail(RenderTarget* target, int detailPass);
    int DrawVisibleQuadrants(RenderTarget* target, int x, int z, int size, int quad, int detailPass);
    int DrawVisibleBlock(RenderTarget* target, int x, int z, int size, int quad, int detailPass);
    void SubmitUnlitRange(int detailPass, GridVertex* vertices, int vertexCount, unsigned short* indices,
                               int indexCount, int block);
    void SubmitLitRange(int detailPass, GridVertex* vertices, int vertexCount, unsigned short* indices,
                               int indexCount, int block);
    int WalkSlot4FromRoot();                                // the quadrant walk below from the whole node
    int WalkSlot4Quadrants(int x, int z, int size, int quad); // the quadrant walk that calls RequestTextureSize
    int WalkSlot4Block(int x, int z, int size, int quad);
    // Counts seams where neighbouring children disagree (the
    // count is never used) and recurses into the children.
    void CountEdgeDifferences();
    void TestDroppableVertices();                               // CanDropVertex over every leaf
    int TestBlockFrustum(int quad);
    float BlockDistance(int block);
    float ComputeViewerDetail(int coarse);                    // from the viewer's distance to the bounds
    int CanDropVertex(int x, int z);
    int TestVisibility(void* stream, void* screenMatrix);
    // Tests the box against the clipper and recurses into the four quadrant
    // boxes (x, z, size; depth and quadrant path) down to the child blocks,
    // updating childMask; returns the visible count.
    int WalkVisibilityQuadrants(void* stream, void* screenMatrix, float* center, float* extent, int x, int z,
                                int size, int depth, int path, int coarse);
    void UpdateLevelOfDetail(FileStream* stream, void* screenMatrix, int recurse,
                               int coarse);
    void PropagateFullMask();
    void RetestChangedVertices();
    void TestVertex(int x, int z);
    void TestNodeVertices();
    void TestRectangleLevel(int x0, int z0, int width, int depth, int half, int start, int step,
                               int rowStep);
    void PropagateVertexChange(int x, int z, int flag);
    void SetVertexDirection(int x, int z, int flag, int dir, GridBaseCell* origin);
    int RetestUnpinnedVertex(int x, int z);
    int ForceBlockCentres();
    int ReleaseBlockCentres();
    void WalkBorderVertex(int x, int z, int flag, int dir, GridBaseCell* origin,
                          int minLevel);
    void PropagateBorderChange(DrawableGridNode* child, int x, int z, int flag, int dir,
                               GridBaseCell* cell);
    void OnMaskCleared();

    GridTerrain* terrain;
    GridNodeDrawData* data;
    GridNodeExtra* extra;                      // points into data
    int childMask;                             // bit 1..4: 8-cell quadrants, 5..: 4-cell
    Vec3 center;                           // bounding box centre (world units)
    Vec3 extent;                           // half extents
};

// AgeManager eviction callback for a node's vertex buffers.
int EvictNodeBuffers(void* owner, int context);

// One link of the 17 x 17 vertex grid: the two vertices a vertex depends on
// at its subdivision level. BuildEdgeTable fills x and z, FindEdgeNeighbours
// the rest.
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

// One cached vertex.
struct GridVertex {
    float x;
    float y;
    float z;
    union {
        float nx;                              // normal x (data b2 set)
        int packed;                            // otherwise 0 or (dx << 16) + dz
    };
    union {
        float ny;  // normal y (data b2 set) or a second coordinate pair
        int color;                             // diffuse colour for unlit draws (SubmitUnlitRange)
    };
    union {
        float nz;  // normal z (data b2 set) or a second coordinate pair
        int specular;                          // specular colour for unlit draws
    };
    float u;
    float v;
};

struct GridVertexSlot {
    unsigned int stamp;
    int index;
};

// The vertex list of the node being built (g_gridVertexCache): GetVertex
// appends each grid vertex on its first use in a frame and returns its index.
class GridVertexCache {
public:
    GridVertexCache() { stamp = -1; Reset(0); }
    ~GridVertexCache() {}
    void Reset(DrawableGridNode* node);
    int GetVertex(int x, int z);

    DrawableGridNode* node;
    unsigned int stamp;
    GridVertexSlot slots[17 * 17];
    GridVertex vertices[17 * 17];
    int count;
    int originX;
    int originZ;
    int shift;
    GridBaseCell* cells;
    float reliefScale;  // the node's reliefScale, latched by the first vertex
    float texOriginV;  // the draw data's texOriginV
    float texOriginU;  // the draw data's texOriginU
    float texStep;  // the draw data's texStep
    int field_0x2d54;
    float scale;
    float minY;
    float maxY;
    int lowestQualityOverride;  // the terrain's lowestQualityOverride; selects the detail coordinate pair
    float unlitColor;  // the terrain's unlitColor bits, copied into unlit vertices
    float unlitSpecular;  // the terrain's unlitSpecular bits, copied into unlit vertices
    float detailTexScale;  // g_gridDrawNormalScale (x16 at level 1): step of the detail coordinate pair
};

#endif
