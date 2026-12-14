// Terrain.h
//
// The terrain: a height field loaded from a .TRN file and drawn with a base
// texture and a detail texture. QueryGround and CastSegment answer the game's
// ground queries.
#ifndef TERRAIN_H
#define TERRAIN_H

#include "PeakHold.h"

#include "core/GameObject.h"
#include "FastMath.h"
#include "core/MemTag.h"
#include "core/DebugAlloc.h"

#include "GroundFogableObject.h"

// The DirectDraw palette Load creates, through IUnknown's slots.
//! codegen: the terrain's own copy; without it the grid_corner_compare fixture's code moves -> ORIGINAL_UNITS.md#directx-interfaces
class TerrainComObject {
public:
    virtual long __stdcall QueryInterface(void* iid, void** out);
    virtual unsigned long __stdcall AddRef();
    virtual unsigned long __stdcall Release();
};

// The texture and mesh caches.
class AgeManager;

// The terrain file as Load reads it (a FileStream).
class TerrainStream {
public:
    int Seek(int offset, int origin, int flag);
    int Tell();
    int Read(void* buffer, int size, int count);
    char pad_0x00[0x1c];
    TerrainStream* inner;                                       // inner stream (archive entry)
    char pad_0x20[0x130 - 0x20];
    int innerStart;                                             // start offset in the inner stream
};

class TextureMapManager;

// A terrain texture (a PCTextureMap) as the terrain uses it.
//! codegen: kept; TextureMap in its place moves BikeRace::CreateRacers -> NAMING.md#remaining-views-w6-t4
class TerrainSurfaceBase : public BaseObject {
public:
    TerrainSurfaceBase(TextureMapManager* manager, int flags);
    // Creates the texture surface.
    virtual int CreateSurface(int bits, int width, int height, int stride, int minimumSize,
                              int sourceFormat, int format, BaseObject* palette, int flags,
                              TerrainComObject* surfacePalette, int checkMemory, int unused,
                              int srcBlend, int destBlend, void* choice, int alphaThreshold,
                              int key);
    // Loads the texture from a stream.
    virtual int LoadSurface(TerrainStream* stream, int width, int height, int minimumSize,
                            int fileFormat, int dataSize, int format, BaseObject* palette,
                            int flags, TerrainComObject* surfacePalette, int srcBlend,
                            int destBlend, void* choice, int alphaThreshold, unsigned int key);
    virtual TerrainSurfaceBase* Clone();
    virtual int IsResident();
    virtual int CreateTextureSurface(int upload, int asRenderTarget, int localVideo);
    virtual int Upload(void* rect, int mode);
    virtual void ReleaseTextureSurface();                       // releases the texture surface
    virtual int SetAsTexture();                                 // sets it as texture stage 0 (the detail pass)
    char pad_0x08[0x3c - 0x08];
    unsigned int averageColor;  // the texture's average colour; Load derives the unlit colours from it
    char pad_0x40[0x74 - 0x40];
    void* textureSurface;                                       // the surface the device draws with
    char pad_0x78[0x80 - 0x78];
};
class TerrainSurface : public TerrainSurfaceBase {
public:
    explicit TerrainSurface(TextureMapManager* manager);
    char pad_0x80[0xbc - 0x80];
};
// The group the managed textures register with (a ManagedTextureGroup).
class TerrainSurfaceRegistry {
public:
    void Register(TerrainSurface* surface);
};
struct TerrainSurfaceDesc {
    TextureMapManager* manager;                                // passed to PCTextureMap/ManagedTexture constructors
    TerrainSurfaceRegistry* registry;                          // copied to Terrain::surfaceRegistry by Terrain::Load
    char pad_0x08[0x10];
};

struct Vec3;

// The height field's quadtree nodes (Griddraw.h); Load creates the root.
class GridNode;

// The terrain's world matrix. Matrix4 in its place, with ShadowMatrix
// folded, moves BikeRace::CreateRacers through its declaration window.
//! codegen: kept; Matrix4 here moves BikeRace::CreateRacers -> NAMING.md#matrix-folds
struct TerrainMatrix {
    float m[16];
};

// One detail level of the quality table.
struct TerrainQualityEntry {
    int drawDistanceSetting;  // SelectQuality passes it to SetField0xbec (the >=0 clamped value stored in Terrain::drawDistance, ctor 1000)
    int closeUpDetailLimit;  // copied to Terrain::qualityParamA; Griddraw draws close-up (detail texcoords, white) when node detail exceeds it
    int perspectiveLimit;  // copied to qualityParamB; Griddraw enables TEXTUREPERSPECTIVE (software) when node detail exceeds it
    int hasDetailPass;  // copied to g_terrainQualityValue, which turns the detail pass on
};
extern TerrainQualityEntry* g_pTerrainQualityTable;
extern int g_terrainQualityValue;

class PCCamera;

// The render context as Load and OnControlPress use it: its display's
// DirectDraw, which creates the terrain's palette, and its camera.
struct TerrainPaletteEntry {
    unsigned char red, green, blue, flags;                      // PALETTEENTRY layout
};
// DirectDraw (IDirectDraw7 to CreatePalette), as Load calls it.
//! codegen: the terrain's own copy; without it BikeRace::CreateRacers moves -> ORIGINAL_UNITS.md#directx-interfaces
class TerrainDirectDraw {
public:
    virtual long __stdcall QueryInterface(void* iid, void** out);
    virtual unsigned long __stdcall AddRef();
    virtual unsigned long __stdcall Release();
    virtual long __stdcall Compact();
    virtual long __stdcall CreateClipper(unsigned long flags, void** out, void* outer);
    virtual long __stdcall CreatePalette(unsigned long flags, TerrainPaletteEntry* entries,
                                         TerrainComObject** out, void* outer);
};
extern PCCamera g_terrainSharedState;  // the visibility camera while F9 has frozen it
extern int g_terrainToggle314;
extern int g_terrainToggle718;

#include "Vec3.h"

float TerrainDot(const Vec3& a, const Vec3& b);
// The unit normal of the triangle (a, b, c) in *out; planeD, when given,
// receives the plane offset.
void TerrainTriangleNormal(const Vec3* a, const Vec3* b, const Vec3* c,
                           Vec3* out, float* planeD);

// CastSegment's clip helpers (Terrain.cpp).
inline Vec3 TerrainClipRayToPlaneY(Vec3& origin, const Vec3& dir, float y);
inline Vec3 TerrainClipRayToPlaneZ(Vec3& origin, const Vec3& dir, float z);

class Terrain : public GameObject, public GroundFogableObject {
public:
    // Puts pos on the ground: sets pos->y to the terrain height under (pos->x,
    // pos->z) and, when asked, writes the ground normal and the surface kind of the
    // nearest corner. flatShaded gives the triangle's own normal instead of the
    // blend of its corner normals.
    void QueryGround(Vec3* pos, Vec3* normal, int flatShaded, unsigned char* surface);
    // Casts the world segment from -> to against the height field; on a hit
    // returns 1 and the hit point in *out. outNode, outX and outZ, each optional,
    // go to the height field's segment test.
    int CastSegment(const Vec3* from, const Vec3* to, Vec3* out,
                    GridNode** outNode, int* outX, int* outZ);
    // GameObject's per-frame functions: PrepareGeometry readies the height field
    // for the camera, Render3D draws it.
    virtual int PrepareGeometry();
    virtual int Render3D();
    virtual int OnInputEvent(int a);
    void GetHeightRange(float* outMin, float* outMax);
    virtual int OnControlRelease(ControlEvent* a, InputButtonState* b);
    // The debug keys.
    virtual int OnControlPress(ControlEvent* event, InputButtonState* unused);
    // The distance ratios Griddraw scales its detail tests by: appliedDrawDistance
    // over cameraFocalLength, its square and their inverses.
    void ComputeRatios();
    // The surface pool: AcquireOwnedObject takes the next free surface, creating
    // one when there is none; RetireOwnedObject puts one back.
    BaseObject* AcquireOwnedObject();
    void RetireOwnedObject(BaseObject* object);
    void SetField0xbec(int value);
    void SelectQuality(int index);
    explicit Terrain(int flags);
    // Reads a "TRN" version 5 terrain file from stream. Returns this, or releases
    // itself and returns 0 when the header is wrong or the palette cannot be made.
    // loadChildren goes to the height field, which reads the child nodes only when
    // it is set.
    Terrain* Load(RenderTarget* host, TerrainStream* stream, int loadChildren, TerrainSurfaceDesc* desc,
                  int quality, int field0xc40, const char* textureName, int halfFormat);
    virtual ~Terrain();

    BaseObject* colorMapper;  // Load: the ColorMapper (palette source); passed as palette to LoadSurface/CreateSurface
    TerrainComObject* directDrawPalette;  // the palette Load creates; released by the destructor
    TerrainSurfaceRegistry* surfaceRegistry;  // when set, the 256-wide surfaces are managed textures in it
    TerrainStream* stream;                                      // Load's stream argument
    float gridCellSize;                                           // world units per grid unit, from the file
    GridNode* heightField;  // the height field's root
    Vec3 boundsMin;                                      // Load: FLT_MAX, filled by the height field, scaled by gridCellSize
    Vec3 boundsMax;                                      // Load: -FLT_MAX, filled, x/z + 16, scaled
    char viewerPosition[0x6c - 0x60];  // the viewer position in grid units; Griddraw measures distances from it
    int appliedDrawDistance;  // the draw distance PrepareGeometry last applied
    int cameraFocalLength;                    // the visibility camera's focal length, rounded each frame
    float distanceRatio;  // ComputeRatios: appliedDrawDistance / cameraFocalLength; scales Griddraw's detail values
    float distanceRatioSq;  // ComputeRatios: square of distanceRatio; Griddraw's vertex error limit factor
    float invDistanceRatioSq;  // ComputeRatios: 1 / distanceRatioSq
    float invDistanceRatio;  // ComputeRatios: 1 / distanceRatio
    int runMeshChecks;
    int indicesDrawn;  // Griddraw adds each draw's index count; Render3D turns it into triangles
    int verticesDrawn;  // Griddraw adds each draw's vertex count
    int vertexErrorTests;  // vertex error tests this frame (the profile page's Eval line)
    int field_0x94;
    int detailUpdates;  // node detail updates this frame
    int vertexDirectionSets;  // counted by DrawableGridNode::SetVertexDirection
    int vertexChangePropagations;  // counted by DrawableGridNode::PropagateVertexChange
    int bufferRebuilds;  // node buffer rebuilds this frame (the profile page's Mesh line)
    int verticesPinned;  // vertices pinned by RetestChangedVertices
    int verticesReleased;  // vertices released by RetestChangedVertices
    int vertexTests;  // counted by DrawableGridNode::TestVertex
    int frameCount;                           // PrepareGeometry counts the frames; Griddraw stamps nodes with it
    char vertexRetestStamps[0x53c - 0xb8];  // 17x17 ints: the retestStamp of each vertex's last retest
    int retestStamp;  // counts the RetestChangedVertices calls
    int ownedObjectCount;                                            // count of ownedObjects[]
    BaseObject* ownedObjects[(0xbe8 - 0x544) / 4];               // Load: one surface per file record
    int field_0xbe8;                                            // read from the file header; every shipped terrain has 3
    int drawDistance;                                            // ctor 1000
    int qualityIndex;  // SelectQuality arg; indexes g_pTerrainQualityTable
    int drawDistanceDirty;  // set to 1 when SetField0xbec changes the value
    int field_0xbf8;
    int profileEval;  // PrepareGeometry's evaluation time (the profile page's Eval line)
    int profileMesh;  // PrepareGeometry's mesh time (the Mesh line)
    int profileSetup;  // PrepareGeometry's setup time (the Setup line)
    int field_0xc08;
    int field_0xc0c;
    int blockCount;                                            // count of blocks[]
    void** blocks;                                         // the file's grid blocks
    TerrainSurfaceDesc surfaceDesc;  // Load: copy of *desc; its manager/registry create surfaces, its address goes to LoadSurface
    float invGridCellSize;                                          // ctor 1.0f
    int hasLightManager;  // Load: 1 when the lightManager argument is set; Griddraw copies bit 0 to the node flag gating lighting
    int fileStartOffset;  // Load: the stream position before the "TRN" tag; Griddraw seeks to it plus child table offsets
    TerrainSurfaceBase* detailTexture;  // the detail texture (textureName, by default testnoise.tga)
    int lightManager;  // Griddraw lights the vertices through it
    TerrainMatrix transform;                                  // the terrain's world matrix
    AgeManager* textureAgeManager;  // the texture cache; AcquireOwnedObject trims it while more than 60 surfaces are in use
    AgeManager* meshAgeManager;  // Load: AgeManager; Griddraw registers node buffers (EvictNodeBuffers), TerrainShadow marks cell meshes used
    int visibilityCamera;  // the Camera the height field is culled and refined for
    unsigned int detailAverageColor;  // Load: detailTexture->averageColor (Pixtrans AverageColor), or -1 without it; source of unlitColor/unlitSpecular
    int field_0xc94;                                            // Load: 5 (the texture's fifth-argument value)
    int field_0xc98;                                            // Load: 6
    unsigned int unlitColor;  // grey from detailAverageColor's alpha: the colour of far unlit vertices
    unsigned int unlitSpecular;  // detailAverageColor scaled by its alpha: the specular of far unlit vertices
    int qualityParamA;  // SelectQuality: table[index].closeUpDetailLimit (or table[9] when lowestQualityOverride)
    int qualityParamB;  // SelectQuality: table[index].perspectiveLimit
    int canSinglePassDual;  // the device draws both textures in one pass (registry, or a ValidateDevice probe)
    int lowestQualityOverride;  // set by the 1 key: the detail texture goes in stage 1, with the last level's close-up limit
    int closeUpStateSet;  // Griddraw has set the close-up filters of stage 1
    BaseObject** ownedObjectArray;                                   // the surface pool
    int ownedObjectArrayCount;                                            // count of ownedObjectArray[]
    int createdSurfaceCount;  // incremented by AcquireOwnedObject each time it creates a new surface
};

#endif
