// Terrain.cpp -- reconstruction of D:\aardvark\VC\krusty2\Terrain.cpp.
#include "../../reconstructed/TrackGameGlobal.h"
#include "../../reconstructed/TrackGame.h"
#include "../../reconstructed/ControlInterface.h"
#include "Terrain.h"
#include "../math/Vec3Ops.h"
#include "../../reconstructed/AgeManager.h"
#include "../../reconstructed/ManagedTexture.h"
#include "../../reconstructed/TextureMapManager.h"
#include "../../reconstructed/FileStream.h"
#include "../../reconstructed/DebugOverlay.h"
#include "../../reconstructed/PCVideoCard.h"
#include "../../reconstructed/Griddraw.h"
#include "../../reconstructed/MatrixUtil.h"
#include "../../reconstructed/Quantize.h"
#include "../../reconstructed/Gridbase.h"
#include "../../reconstructed/Grid1.h"
#include "../../reconstructed/Camera.h"
#include "../../reconstructed/PCCamera.h"

struct Vec3;
float Vec3DotCall(const Vec3* a, const Vec3* b);

#include <float.h>
#include <stdio.h>
#include <string.h>

// d3dtypes.h colour macros (Terrain::Load builds two D3DCOLORs).
#define RGBA_MAKE(r, g, b, a) ((unsigned int)(((a) << 24) | ((r) << 16) | ((g) << 8) | (b)))
#define RGBA_GETRED(rgb) (((rgb) >> 16) & 0xff)
#define RGBA_GETGREEN(rgb) (((rgb) >> 8) & 0xff)
#define RGBA_GETBLUE(rgb) ((rgb) & 0xff)

// 0x005057d0.  Moves `object` out of the live prefix of ownedObjectArray[] (swap with the last live
// element, shrink the live count), keeping the pointer just behind the new end.
void Terrain::RetireOwnedObject(BaseObject* object)
{
    if (ownedObjectArrayCount) {
        for (int i = 0; i < ownedObjectArrayCount; i++) {
            if (ownedObjectArray[i] == object) {
                ownedObjectArrayCount--;
                ownedObjectArray[i] = ownedObjectArray[ownedObjectArrayCount];
                ownedObjectArray[ownedObjectArrayCount] = object;
                return;
            }
        }
    }
}

Terrain::Terrain(int flags)
    : GameObject(flags)
{
    gridCellSize = 1.0f;
    stream = 0;
    runMeshChecks = 0;
    indicesDrawn = 0;
    vertexErrorTests = 0;
    field_0x94 = 0;
    detailUpdates = 0;
    vertexDirectionSets = 0;
    vertexChangePropagations = 0;
    bufferRebuilds = 0;
    verticesPinned = 0;
    verticesReleased = 0;
    vertexTests = 0;
    directDrawPalette = 0;
    frameCount = 0;
    ownedObjectCount = 0;
    retestStamp = 0;
    heightField = 0;
    drawDistance = 1000;
    drawDistanceDirty = 0;
    colorMapper = 0;
    field_0xbf8 = 0;
    verticesDrawn = 0;
    profileEval = 0;
    profileMesh = 0;
    profileSetup = 0;
    field_0xc08 = 0;
    field_0xc0c = 0;
    appliedDrawDistance = 0;
    cameraFocalLength = 0;
    distanceRatioSq = 0;
    distanceRatio = 0;
    invDistanceRatioSq = 0;
    invDistanceRatio = 0;
    blockCount = 0;
    blocks = 0;
    invGridCellSize = 1.0f;
    hasLightManager = 0;
    fileStartOffset = 0;
    detailTexture = 0;
    *reinterpret_cast<Matrix4*>(&transform) = IdentityMatrix();
    ownedObjectArray = 0;
    ownedObjectArrayCount = 0;
    createdSurfaceCount = 0;
    canSinglePassDual = 0;
    lowestQualityOverride = 0;
    closeUpStateSet = 0;
}

// Boundary declarations for Terrain::Load (tier 1 addresses, tier 3 names).
extern TerrainQualityEntry g_terrainQualityHardware[10];        // 0x00574920 (Terrain.cpp .data)
extern TerrainQualityEntry g_terrainQualitySoftware[10];        // 0x005749c0
extern int g_gridSize;                                // 0x0067a684 width of the last surface record
extern int g_gridLevels;                               // 0x0056c200 bit length of that width
// 0x004a2fc0: calloc(count, size, __FILE__, __LINE__) (BikeRace.h's DebugCalloc).
void* DebugCalloc(unsigned int count, unsigned int size, const char* file, int line);
// 0x0050a590 (TextureMap.h): shared texture `name` through the manager.
#include "../../reconstructed/TextureLoader.h"
#include "../../reconstructed/DIKeyCodes.h"
// In-place scale (an inlined Vec3 operator*=: the factor stays on the x87 stack).
static inline void ScaleTerrainVec3(Vec3& v, float s)
{
    v.x *= s;
    v.y *= s;
    v.z *= s;
}

// File data in retail .data order: 0x00574718 is defined before 0x0057471c.
int g_terrainToggle314;
// 0x00574718 lives in retail .data and starts at 1 (the executable image holds a 1 there);
// a zero start makes Terrain slot 14 return before drawing anything.
int g_terrainToggle718 = 1;

TerrainQualityEntry* g_pTerrainQualityTable;
// Retail keeps this in initialised .data (0x0057471c) holding 1: the detail
// pass starts enabled until SelectQuality copies hasDetailPass
// (tools/linked_data_accuracy.py, bytes 01 00 00 00).
int g_terrainQualityValue = 1;

// 0x005059d0.
Terrain* Terrain::Load(int host, TerrainStream* stream, int loadChildren, TerrainSurfaceDesc* desc,
                       int quality, int field0xc40, const char* textureName, int halfFormat)
{
    GameObject::SetRenderContext((void*)host);
    int surfaceFlags = halfFormat ? 8 : 0;
    surfaceDesc = *desc;
    g_pTerrainQualityTable = g_TrackGame->bladeRenderer ? g_terrainQualityHardware : g_terrainQualitySoftware;
    SelectQuality(quality);
    if (field0xc40)
        hasLightManager = 1;
    if (!stream) {
        Release();
        return 0;
    }
    this->stream = stream;
    if (stream->inner)
        reinterpret_cast<FileStream*>(stream)->Seek(stream->innerStart, 0, 0);
    fileStartOffset = reinterpret_cast<FileStream*>(this->stream)->Tell();
    surfaceRegistry = surfaceDesc.registry;
    lightManager = field0xc40;
    textureAgeManager = new(__FILE__, 0x11c) AgeManager;
    meshAgeManager = new(__FILE__, 0x122) AgeManager;
    ownedObjectArray = (BaseObject**)DebugCalloc(200, 4, __FILE__, 0x127);

    char tag[4];
    int version;
    reinterpret_cast<FileStream*>(this->stream)->Read(tag, 4, 1);
    reinterpret_cast<FileStream*>(this->stream)->Read(&version, 4, 1);
    if (strcmp(tag, "TRN") != 0 || version != 5)
        goto fail;
    field_0xc94 = 5;
    field_0xc98 = 6;
    if (!textureName)
        textureName = "testnoise.tga";
    detailTexture = reinterpret_cast<TerrainSurfaceBase*>(TerrainLoadTexture(surfaceDesc.manager, textureName, 0x115c, 0, 2, 5, 6, 0,
                                     0x80, 0xff00ff, 1, 1));
    if (detailTexture) {
        detailTexture->CreateTextureSurface(1, 0, 1);
        detailAverageColor = detailTexture->averageColor;
    } else {
        detailAverageColor = 0xffffffff;
    }

    {
        unsigned int key = detailAverageColor;
        unsigned int alpha = 0xff - (key >> 24);
        unlitColor = RGBA_MAKE(alpha, alpha, alpha, 0xff);
        unsigned int keep = 0xff - alpha;
        unsigned int red = RGBA_GETRED(key) * keep / 0xff;
        unsigned int green = RGBA_GETGREEN(key) * keep / 0xff;
        unsigned int blue = RGBA_GETBLUE(key) * keep / 0xff;
        unlitSpecular = RGBA_MAKE(red, green, blue, 0xff);
    }
    qualityParamA = 0x100;

    int hasPalette;
    reinterpret_cast<FileStream*>(this->stream)->Read(&hasPalette, 4, 1);
    if (hasPalette) {
        ColorMapper* mapper = new(__FILE__, 0x167) ColorMapper(reinterpret_cast<FileStream*>(this->stream));
        colorMapper = mapper;
        unsigned char* colors = mapper->GetColors();
        TerrainPaletteEntry entries[256];
        for (int i = 0; i < 256; i++) {
            entries[i].red = colors[i * 3];
            entries[i].green = colors[i * 3 + 1];
            entries[i].blue = colors[i * 3 + 2];
            entries[i].flags = 0;
        }
        TerrainDirectDraw* directDraw = ((TerrainHost*)renderContext)->display->directDraw;
        if (directDraw->CreatePalette(0x44, entries, &directDrawPalette, 0) != 0)
            goto fail;
    } else {
        directDrawPalette = 0;
    }

    int gridSize;
    int unusedHeader;
    int blockRecords;
    int surfaceRecords;
    reinterpret_cast<FileStream*>(this->stream)->Read(&field_0xbe8, 4, 1);
    reinterpret_cast<FileStream*>(this->stream)->Read(&gridCellSize, 4, 1);
    reinterpret_cast<FileStream*>(this->stream)->Read(&gridSize, 4, 1);
    reinterpret_cast<FileStream*>(this->stream)->Read(&unusedHeader, 4, 1);
    reinterpret_cast<FileStream*>(this->stream)->Read(&blockCount, 4, 1);
    reinterpret_cast<FileStream*>(this->stream)->Read(&blockRecords, 4, 1);
    blocks = (void**)DebugMalloc(blockCount * 4, __FILE__, 0x197);
    reinterpret_cast<FileStream*>(this->stream)->Seek(blockCount * 4, 1, 1);
    reinterpret_cast<FileStream*>(this->stream)->Read(&ownedObjectCount, 4, 1);
    reinterpret_cast<FileStream*>(this->stream)->Read(&surfaceRecords, 4, 1);
    reinterpret_cast<FileStream*>(this->stream)->Seek(ownedObjectCount * 4, 1, 1);
    int blockIndex;
    for (blockIndex = 0; blockIndex < blockRecords; blockIndex++)
        blocks[blockIndex] = new(__FILE__, 0x1ab)
            GridBaseBlock(reinterpret_cast<FileStream*>(this->stream));

    if (surfaceRecords) {
        int width;
        BaseObject** slot = ownedObjects;
        for (int i = 0; i < surfaceRecords; i++) {
            int height;
            int format;
            reinterpret_cast<FileStream*>(this->stream)->Read(&width, 4, 1);
            reinterpret_cast<FileStream*>(this->stream)->Read(&height, 4, 1);
            reinterpret_cast<FileStream*>(this->stream)->Read(&format, 4, 1);
            TerrainSurfaceBase* surface;
            if (surfaceRegistry && width == 0x100) {
                ManagedTexture* managed = new(__FILE__, 0x1bb) ManagedTexture(surfaceDesc.manager);
                surface = reinterpret_cast<TerrainSurfaceBase*>(managed);
                surface->LoadSurface(this->stream, width, height, 1, format, 0, 0, colorMapper,
                                     surfaceFlags | 2, directDrawPalette, 2, 1, &surfaceDesc, 0x80, 0xff00ff);
                reinterpret_cast<ManagedTextureGroup*>(surfaceRegistry)->AddTexture(managed);
            } else {
                surface = reinterpret_cast<TerrainSurfaceBase*>(new(__FILE__, 0x1c8) PCTextureMap(surfaceDesc.manager, 1));
                surface->LoadSurface(this->stream, width, height, 1, format, 0, 0, colorMapper,
                                     surfaceFlags | 2, directDrawPalette, 2, 1, &surfaceDesc, 0x80, 0xff00ff);
                if (isEnabled)
                    surface->CreateTextureSurface(1, 0, 0);
            }
            *slot++ = surface;
        }
        g_gridSize = width;
        g_gridLevels = 0;
        for (int w = width; w > 0; w >>= 1)
            g_gridLevels++;
    }

    boundsMin = Vec3(FLT_MAX, FLT_MAX, FLT_MAX);
    boundsMax = Vec3(-FLT_MAX, -FLT_MAX, -FLT_MAX);
    heightField = new(__FILE__, 0x1e6)
        DrawableGridNodeSharedTextures(reinterpret_cast<FileStream*>(this->stream), loadChildren,
                                      0, reinterpret_cast<GridTerrain*>(this), gridSize,
                                      gridSize * 4, 0, 0, 0, &boundsMin.x, &boundsMax.x);
    boundsMax.x += 16.0f;
    boundsMax.z += 16.0f;
    ScaleTerrainVec3(boundsMax, gridCellSize);
    ScaleTerrainVec3(boundsMin, gridCellSize);
    if (heightField) {
        int shift = heightField->shift;
        int levels = heightField->level;
        if (levels > 0)
            shift -= levels * 4;
        invGridCellSize = 1.0f / ((float)(1 << shift) * gridCellSize);
    }
    return this;

fail:
    heightField = 0;
    Release();
    return 0;
}

// Boundary declarations for slot 14 (tier 1 addresses and offsets, tier 3 names).
// The IDirect3DDevice7-shaped device at the render target's +0x50 (slot 35 SetTexture,
// slot 38 ValidateDevice).
class TerrainDevice {
public:
    virtual long __stdcall Slot0(); virtual long __stdcall Slot1(); virtual long __stdcall Slot2();
    virtual long __stdcall Slot3(); virtual long __stdcall Slot4(); virtual long __stdcall Slot5();
    virtual long __stdcall Slot6(); virtual long __stdcall Slot7(); virtual long __stdcall Slot8();
    virtual long __stdcall Slot9(); virtual long __stdcall Slot10(); virtual long __stdcall Slot11();
    virtual long __stdcall Slot12(); virtual long __stdcall Slot13(); virtual long __stdcall Slot14();
    virtual long __stdcall Slot15(); virtual long __stdcall Slot16(); virtual long __stdcall Slot17();
    virtual long __stdcall Slot18(); virtual long __stdcall Slot19(); virtual long __stdcall Slot20();
    virtual long __stdcall Slot21(); virtual long __stdcall Slot22(); virtual long __stdcall Slot23();
    virtual long __stdcall Slot24(); virtual long __stdcall Slot25(); virtual long __stdcall Slot26();
    virtual long __stdcall Slot27(); virtual long __stdcall Slot28(); virtual long __stdcall Slot29();
    virtual long __stdcall Slot30(); virtual long __stdcall Slot31(); virtual long __stdcall Slot32();
    virtual long __stdcall Slot33(); virtual long __stdcall Slot34();
    virtual long __stdcall SetTexture(unsigned long stage, void* surface);           // slot 35 (+0x8c)
    virtual long __stdcall Slot36(); virtual long __stdcall Slot37();
    virtual long __stdcall ValidateDevice(unsigned long* passes);                    // slot 38 (+0x98)
};
// The render target at GameObject::renderContext (PCRenderTarget; slot names as in
// D3DIMSoultreeShadow.cpp).
class TerrainRenderTarget {
public:
    virtual void Slot0(); virtual void Slot1(); virtual void Slot2(); virtual void Slot3();
    virtual void Slot4(); virtual void Slot5();
    virtual long GetTextureStageState(int stage, int type, int* value);  // slot 6
    virtual long SetTextureStageState(int stage, int type, int value);   // slot 7
    virtual void SetRenderState(int state, int value, int force);        // slot 8
    virtual long GetRenderState(int state, int* value);                  // slot 9
    void* display;                                             // +0x04
    Camera* camera;                                            // +0x08 (slot 30 SetWorldMatrix)
    char pad_0x0c[0x38 - 0x0c];
    int transformCount;                                        // +0x38 printed as "Total Transforms" (difference over the call)
    char pad_0x3c[0x44 - 0x3c];
    int triangleCount;                                         // +0x44 printed as "Total Triangles"
    char pad_0x48[0x50 - 0x48];
    TerrainDevice* device;                                     // +0x50
};
// Terrain timing / memory counters (tier 3 names, tier 1 addresses; defined outside this file).
extern int g_terrainAgeTime0;     // 0x0068a308 "AgeTime" first value
extern int g_terrainAgeTime1;     // 0x0068a30c "AgeTime" second value
extern int g_terrainCacheCount;     // 0x0068a310 "Cache" count
extern int g_terrainCacheBytes;     // 0x00689ff4 "Cache" bytes
extern int g_terrainPrepareGeometryTicks;     // 0x0068a318 "PrepareGeometry" time
extern int g_terrainRender3DTicks;     // 0x0068a31c "Render3D" time (written here)
extern int g_terrainTotalTicks;     // 0x0068a320 "Total" time (written here)
extern int g_terrainDualTextureProbed;     // 0x0068a328 set once slot 14 has decided single-pass dual texturing (its only reader and writer)
extern int g_gridDrawMemory;          // 0x0068a300 (Griddraw.cpp)
extern int g_gridDrawMemoryPeak;      // 0x0068a2fc (Griddraw.cpp)
extern int g_terrainDebugPage;     // 0x00574714 profile page row, -1 until allocated
extern TerrainPeakHold g_terrainAgeTime0Peak;   // 0x0068a008 (TerrainSupport.cpp)
extern TerrainPeakHold g_terrainAgeTime1Peak;   // 0x0068a038
extern TerrainPeakHold g_terrainSetupPeak;   // 0x0068a2e0
extern TerrainPeakHold g_terrainEvalPeak;   // 0x0068a2c0
extern TerrainPeakHold g_terrainMeshPeak;   // 0x0068a048
extern TerrainPeakHold g_terrainCacheCountPeak;   // 0x0068a2b0
extern TerrainPeakHold g_terrainCacheBytesPeak;   // 0x0068a018
extern TerrainPeakHold g_terrainPrepareGeometryPeak;   // 0x0068a2d0
extern TerrainPeakHold g_terrainRender3DPeak;   // 0x0068a068
extern TerrainPeakHold g_terrainTotalPeak;   // 0x0068a078
unsigned int ReadClock();                // 0x004bfa80

// 0x00506220 (slot 14; tier 3 names).  Once per run, unless software rendering, decides
// whether the detail texture can be drawn in the same pass as the base texture (registry
// DriverInfo\<driver>\CanRenderDualTextureInSinglePass and TerrainDetailTextureMethod, or a
// ValidateDevice probe with both textures bound when the first is unknown).  Then draws the
// height field with the base texture and, depending on that choice, the detail texture in a
// second stage or a second blended pass, restores the render states and prints the profile
// page when the game's debug flag 4 is set.  Retail re-reads renderContext for every call
// (tier 1); with a cached local, or an inline accessor, VC6 does not share the tail of the
// single-pass branch with the detail pass.
// Its two tick loads before the "Total" sum are a scheduling tie-break that depends on the
// declarations before it (docs/VC6_OPERAND_ORDER.md section 2): it is exact with the
// destructor defined at its retail position after SelectQuality, not before this function.
int Terrain::Render3D()
{
    if (!g_terrainToggle718)
        return 1;
    int transforms = ((TerrainRenderTarget*)renderContext)->transformCount;
    int triangles = ((TerrainRenderTarget*)renderContext)->triangleCount;
    int previousTag = g_MemTagStack->Push("Terrain");
    unsigned int start = ReadClock();

    if (!g_terrainDualTextureProbed) {
        if (g_TrackGame->bladeRenderer) {
            canSinglePassDual = 0;
            lowestQualityOverride = 0;
        } else {
            char key[256];
            sprintf(key, "DriverInfo\\%s\\CanRenderDualTextureInSinglePass",
                    g_TrackGame->display->driverGuidText);
            int canDual = g_TrackGame->GetRegistryInt(key, -1);
            if (canDual == 0 || canDual == 1) {
                canSinglePassDual = canDual;
                sprintf(key, "DriverInfo\\%s\\TerrainDetailTextureMethod",
                        g_TrackGame->display->driverGuidText);
                int method = g_TrackGame->GetRegistryInt(key, 1);
                if (method < 0 || method > 2)
                    method = 1;
                if (method == 2) {
                    lowestQualityOverride = 1;
                    g_terrainQualityValue = 1;
                } else {
                    lowestQualityOverride = 0;
                }
                if (g_pTerrainQualityTable[qualityIndex].hasDetailPass && method >= 1)
                    g_terrainQualityValue = 1;
                else
                    g_terrainQualityValue = 0;
            } else {
                canSinglePassDual = 0;
                lowestQualityOverride = 0;
                if (detailTexture) {
                    ((TerrainRenderTarget*)renderContext)->SetTextureStageState(0, 0xb, 1);
                    ((TerrainRenderTarget*)renderContext)->SetTextureStageState(1, 0xb, 0);
                    ((TerrainRenderTarget*)renderContext)->SetTextureStageState(0, 2, 2);
                    ((TerrainRenderTarget*)renderContext)->SetTextureStageState(0, 1, 2);
                    ((TerrainRenderTarget*)renderContext)->SetTextureStageState(0, 4, 1);
                    ((TerrainRenderTarget*)renderContext)->SetTextureStageState(1, 2, 2);
                    ((TerrainRenderTarget*)renderContext)->SetTextureStageState(1, 3, 1);
                    ((TerrainRenderTarget*)renderContext)->SetTextureStageState(1, 5, 2);
                    ((TerrainRenderTarget*)renderContext)->SetTextureStageState(1, 4, 2);
                    ((TerrainRenderTarget*)renderContext)->SetTextureStageState(1, 1, 0xd);
                    ((TerrainRenderTarget*)renderContext)->device->SetTexture(0, ((TerrainSurfaceBase*)ownedObjects[0])->textureSurface);
                    ((TerrainRenderTarget*)renderContext)->device->SetTexture(1, detailTexture->textureSurface);
                    unsigned long passes = 0;
                    ((TerrainRenderTarget*)renderContext)->device->ValidateDevice(&passes);
                    ((TerrainRenderTarget*)renderContext)->SetTextureStageState(0, 0xb, 0);
                    ((TerrainRenderTarget*)renderContext)->SetTextureStageState(1, 0xb, 1);
                    ((TerrainRenderTarget*)renderContext)->SetTextureStageState(1, 1, 1);
                    ((TerrainRenderTarget*)renderContext)->SetTextureStageState(1, 4, 1);
                    ((TerrainRenderTarget*)renderContext)->device->SetTexture(1, 0);
                    g_TrackGame->SetRegistryInt(key, passes == 1);
                    if (passes == 1) {
                        canSinglePassDual = 1;
                        lowestQualityOverride = 0;
                        sprintf(key, "DriverInfo\\%s\\TerrainDetailTextureMethod",
                                g_TrackGame->display->driverGuidText);
                        g_TrackGame->SetRegistryInt(key, 1);
                    }
                    g_terrainQualityValue = g_pTerrainQualityTable[qualityIndex].hasDetailPass;
                }
            }
            g_terrainDualTextureProbed = 1;
        }
    }

    int savedPerspective;
    ((TerrainRenderTarget*)renderContext)->GetRenderState(4, &savedPerspective);
    int savedShade;
    ((TerrainRenderTarget*)renderContext)->GetRenderState(9, &savedShade);
    ((TerrainRenderTarget*)renderContext)->camera->SetWorldMatrix((const Matrix4*)&transform);
    indicesDrawn = 0;
    verticesDrawn = 0;
    {
        unsigned int key = detailAverageColor;
        unsigned int alpha = 0x109 - (key >> 24);
        unsigned int keep = 0xff - alpha;
        unsigned int red = RGBA_GETRED(key) * keep / 0xff;
        unlitColor = RGBA_MAKE(alpha, alpha, alpha, 0xff);
        unlitSpecular = RGBA_MAKE(red, RGBA_GETGREEN(key) * keep / 0xff, RGBA_GETBLUE(key) * keep / 0xff, 0xff);
    }

    if (!hasLightManager && !g_terrainQualityValue) {
        ((TerrainRenderTarget*)renderContext)->SetTextureStageState(0, 1, 2);
        ((TerrainRenderTarget*)renderContext)->SetTextureStageState(0, 2, 2);
    } else {
        ((TerrainRenderTarget*)renderContext)->SetTextureStageState(0, 1, 4);
        ((TerrainRenderTarget*)renderContext)->SetTextureStageState(0, 2, 2);
        ((TerrainRenderTarget*)renderContext)->SetTextureStageState(0, 3, 0);
        if (g_TrackGame->bladeRenderer)
            ((TerrainRenderTarget*)renderContext)->SetRenderState(9, 1, 0);
        else
            ((TerrainRenderTarget*)renderContext)->SetRenderState(9, 2, 0);
    }
    ((TerrainRenderTarget*)renderContext)->SetTextureStageState(0, 4, 1);

    if (lowestQualityOverride && detailTexture) {
        ((TerrainRenderTarget*)renderContext)->SetTextureStageState(0, 0x10, g_TrackGame->magFilter);
        ((TerrainRenderTarget*)renderContext)->SetTextureStageState(0, 0x11, g_TrackGame->minFilter);
        ((TerrainRenderTarget*)renderContext)->SetTextureStageState(0, 0x12, g_TrackGame->mipFilter);
        ((TerrainRenderTarget*)renderContext)->SetTextureStageState(1, 0x10, g_TrackGame->magFilter);
        ((TerrainRenderTarget*)renderContext)->SetTextureStageState(1, 0x11, g_TrackGame->minFilter);
        ((TerrainRenderTarget*)renderContext)->SetTextureStageState(1, 0x12, g_TrackGame->mipFilter);
        closeUpStateSet = 0;
        ((TerrainRenderTarget*)renderContext)->SetTextureStageState(0, 0xb, 1);
        ((TerrainRenderTarget*)renderContext)->SetTextureStageState(1, 0xb, 0);
        ((TerrainRenderTarget*)renderContext)->SetTextureStageState(0, 2, 2);
        ((TerrainRenderTarget*)renderContext)->SetTextureStageState(0, 1, 2);
        ((TerrainRenderTarget*)renderContext)->SetTextureStageState(0, 4, 1);
        ((TerrainRenderTarget*)renderContext)->SetTextureStageState(1, 2, 2);
        ((TerrainRenderTarget*)renderContext)->SetTextureStageState(1, 3, 1);
        ((TerrainRenderTarget*)renderContext)->SetTextureStageState(1, 5, 2);
        ((TerrainRenderTarget*)renderContext)->SetTextureStageState(1, 4, 2);
        ((TerrainRenderTarget*)renderContext)->SetTextureStageState(1, 1, 0xd);
        ((TerrainRenderTarget*)renderContext)->SetRenderState(0x1d, 0, 0);
        ((TerrainRenderTarget*)renderContext)->device->SetTexture(1, detailTexture->textureSurface);
        if (!((DrawableGridNode*)heightField)->DrawVisibleWithDetail(renderContext, reinterpret_cast<int>(detailTexture)))
            return 0;
        ((TerrainRenderTarget*)renderContext)->SetTextureStageState(0, 0xb, 0);
    } else {
        if (!g_TrackGame->bladeRenderer && detailTexture && g_terrainQualityValue) {
            ((TerrainRenderTarget*)renderContext)->SetTextureStageState(0, 1, 4);
            ((TerrainRenderTarget*)renderContext)->SetTextureStageState(0, 2, 2);
            ((TerrainRenderTarget*)renderContext)->SetTextureStageState(0, 3, 0);
            ((TerrainRenderTarget*)renderContext)->SetTextureStageState(0, 4, 1);
            ((TerrainRenderTarget*)renderContext)->SetRenderState(0x1d, 1, 0);
            ((DrawableGridNode*)heightField)->DrawVisible(renderContext);
            ((TerrainRenderTarget*)renderContext)->SetRenderState(0x1d, 0, 0);
        } else {
            ((TerrainRenderTarget*)renderContext)->SetTextureStageState(0, 1, 2);
            ((TerrainRenderTarget*)renderContext)->SetTextureStageState(0, 2, 2);
            ((TerrainRenderTarget*)renderContext)->SetTextureStageState(0, 4, 1);
            ((TerrainRenderTarget*)renderContext)->SetRenderState(0x1d, 0, 0);
            ((DrawableGridNode*)heightField)->DrawVisible(renderContext);
        }
        if (!g_TrackGame->bladeRenderer && detailTexture && g_terrainQualityValue) {
            detailTexture->SetAsTexture();
            ((TerrainRenderTarget*)renderContext)->SetRenderState(0x1b, 1, 0);
            ((TerrainRenderTarget*)renderContext)->SetTextureStageState(0, 1, 4);
            ((TerrainRenderTarget*)renderContext)->SetTextureStageState(0, 2, 2);
            ((TerrainRenderTarget*)renderContext)->SetTextureStageState(0, 3, 0);
            ((TerrainRenderTarget*)renderContext)->SetTextureStageState(0, 4, 2);
            ((TerrainRenderTarget*)renderContext)->SetTextureStageState(0, 5, 2);
            ((TerrainRenderTarget*)renderContext)->SetTextureStageState(0, 0x10, g_TrackGame->magFilter);
            ((TerrainRenderTarget*)renderContext)->SetTextureStageState(0, 0x11, 2);
            ((TerrainRenderTarget*)renderContext)->SetTextureStageState(0, 0x12, 1);
            if (!((DrawableGridNode*)heightField)->DrawVisibleWithDetail(renderContext, reinterpret_cast<int>(detailTexture)))
                return 0;
            ((TerrainRenderTarget*)renderContext)->SetTextureStageState(0, 0x10, g_TrackGame->magFilter);
            ((TerrainRenderTarget*)renderContext)->SetTextureStageState(0, 0x11, g_TrackGame->minFilter);
            ((TerrainRenderTarget*)renderContext)->SetTextureStageState(0, 0x12, g_TrackGame->mipFilter);
        }
    }
    ((TerrainRenderTarget*)renderContext)->SetRenderState(4, savedPerspective, 0);
    ((TerrainRenderTarget*)renderContext)->SetRenderState(9, savedShade, 0);
    indicesDrawn /= 3;
    GameObject::Render3D();
    g_terrainRender3DTicks = ReadClock() - start;

    if (g_TrackGame->testKey && g_TrackGame->debugOverlay) {
        if (g_terrainDebugPage < 0) {
            int page = g_TrackGame->debugOverlay->nextPage++;
            g_terrainDebugPage = page;
        }
        g_terrainAgeTime0Peak.Record(g_terrainAgeTime0);
        g_terrainAgeTime1Peak.Record(g_terrainAgeTime1);
        g_terrainSetupPeak.Record(profileSetup);
        g_terrainEvalPeak.Record(profileEval);
        g_terrainMeshPeak.Record(profileMesh);
        g_terrainCacheCountPeak.Record(g_terrainCacheCount);
        g_terrainPrepareGeometryPeak.Record(g_terrainPrepareGeometryTicks);
        g_terrainRender3DPeak.Record(g_terrainRender3DTicks);
        g_terrainTotalTicks = g_terrainPrepareGeometryTicks + g_terrainRender3DTicks;
        g_terrainTotalPeak.Record(g_terrainTotalTicks);
        g_TrackGame->debugOverlay->Title(g_terrainDebugPage, "Terrain Tolerance:%d",
                                                      drawDistance);
        g_TrackGame->debugOverlay->Print(g_terrainDebugPage, "Memory %d",
                                                      g_MemTagStack->GetBytes("Terrain"));
        g_TrackGame->debugOverlay->Print(g_terrainDebugPage, "AgeTime %d(%d) %d(%d)",
                                                      g_terrainAgeTime0, g_terrainAgeTime1,
                                                      g_terrainAgeTime0Peak.Peak(),
                                                      g_terrainAgeTime1Peak.Peak());
        g_TrackGame->debugOverlay->Print(g_terrainDebugPage, "Setup   %d %d",
                                                      profileSetup, g_terrainSetupPeak.Peak());
        g_TrackGame->debugOverlay->Print(g_terrainDebugPage, "Eval    %d[%d] %d",
                                                      profileEval, vertexErrorTests,
                                                      g_terrainEvalPeak.Peak());
        g_TrackGame->debugOverlay->Print(g_terrainDebugPage, "Mesh    %d[%d] %d",
                                                      profileMesh, bufferRebuilds,
                                                      g_terrainMeshPeak.Peak());
        g_TrackGame->debugOverlay->Print(g_terrainDebugPage, "Cache   %d[%f] %d[%f]",
                                                      g_terrainCacheCount,
                                                      g_terrainCacheBytes * (1.0f / 1048576.0f),
                                                      g_terrainCacheCountPeak.Peak(),
                                                      g_terrainCacheBytesPeak.Peak() * (1.0f / 1048576.0f));
        g_TrackGame->debugOverlay->Print(g_terrainDebugPage, "  [%f]",
                                                      (ownedObjectArrayCount << 17) * (1.0f / 786432.0f));
        g_TrackGame->debugOverlay->Print(g_terrainDebugPage, "Total   %d %d",
                                                      g_terrainTotalTicks, g_terrainTotalPeak.Peak());
        g_TrackGame->debugOverlay->Print(g_terrainDebugPage, "Vertex Buffers %d (%d)",
                                                      g_gridDrawMemory, g_gridDrawMemoryPeak);
        g_TrackGame->debugOverlay->Print(g_terrainDebugPage, "PrepareGeometry% 3d (%d)",
                                                      g_terrainPrepareGeometryTicks, g_terrainPrepareGeometryPeak.Peak());
        g_TrackGame->debugOverlay->Print(g_terrainDebugPage, "Render3D%        3d (%d)",
                                                      g_terrainRender3DTicks, g_terrainRender3DPeak.Peak());
        g_TrackGame->debugOverlay->Print(g_terrainDebugPage, "Total%           3d (%d)",
                                                      g_terrainTotalTicks, g_terrainTotalPeak.Peak());
        g_TrackGame->debugOverlay->Print(g_terrainDebugPage, "Total Transforms %d",
                                                      ((TerrainRenderTarget*)renderContext)->transformCount - transforms);
        g_TrackGame->debugOverlay->Print(g_terrainDebugPage, "Total Triangles  %d",
                                                      ((TerrainRenderTarget*)renderContext)->triangleCount - triangles);
        g_TrackGame->debugOverlay->Print(g_terrainDebugPage, "CanSinglePassDual %s",
                                                      canSinglePassDual ? "TRUE" : "FALSE");
        g_TrackGame->debugOverlay->Print(g_terrainDebugPage, "SinglePassDual    %s",
                                                      lowestQualityOverride ? "TRUE" : "FALSE");
    }
    g_MemTagStack->Pop(previousTag);
    if (lowestQualityOverride) {
        ((TerrainRenderTarget*)renderContext)->device->SetTexture(1, 0);
        ((TerrainRenderTarget*)renderContext)->SetTextureStageState(1, 1, 1);
        ((TerrainRenderTarget*)renderContext)->SetTextureStageState(1, 4, 1);
    }
    return 1;
}

// 0x00507510 (Y) and 0x00507590 (Z): advance `origin` along `dir` to the plane coordinate
// `limit` when the ray is heading toward it from the outside, then return the result by value
// (tier 3 names: t = (limit - origin.c) / dir.c and the other two components step by t*dir).
// Both are `inline`: retail emits these copies right after CastSegment because some of its call
// sites were not inlined.  The early `return origin` matters: with a single return after the if, VC6 sinks the
// `push esi` used by the struct copy into the tail block; with two return statements it
// stays in the prologue as in retail.
inline Vec3 TerrainClipRayToPlaneY(Vec3& origin, const Vec3& dir, float limit)
{
    if (!((dir.y > 0.0f && origin.y < limit) || (dir.y < 0.0f && origin.y > limit)))
        return origin;
    float t = (limit - origin.y) / dir.y;
    origin.x += t * dir.x;
    origin.y = limit;
    origin.z += t * dir.z;
    return origin;
}

inline Vec3 TerrainClipRayToPlaneZ(Vec3& origin, const Vec3& dir, float limit)
{
    if (!((dir.z > 0.0f && origin.z < limit) || (dir.z < 0.0f && origin.z > limit)))
        return origin;
    float d = limit - origin.z;
    float t = d / dir.z;
    origin.x += t * dir.x;
    origin.y += t * dir.y;
    origin.z = limit;
    return origin;
}

// X-axis sibling of TerrainClipRayToPlaneY/Z (0x00507510 / 0x00507590): retail has no
// out-of-line copy, every call site in CastSegment is inlined (tier 2: the same disjunction is
// visible inline at 0x00506f6d..0x00506ffb).  Same shape as Y/Z (tier 3).
inline Vec3 TerrainClipRayToPlaneX(Vec3& origin, const Vec3& dir, float limit)
{
    if (!((dir.x > 0.0f && origin.x < limit) || (dir.x < 0.0f && origin.x > limit)))
        return origin;
    float d = limit - origin.x;
    float t = d / dir.x;
    origin.x = limit;
    origin.y += t * dir.y;
    origin.z += t * dir.z;
    return origin;
}

// 0x00506e90 (tier 3 names).  Callers: SoultreePhysicsBaseObject slot 21 (0x00502632) and
// the TerrainShadow / projected-shadow code.  The world segment is divided by gridCellSize into
// grid space, each axis is clipped so both ends lie inside the box [0, W] x [yLo, yHi] x [0, W]
// (W = 16 << shift; the start point is advanced along the direction, the end point along the
// reversed direction), trivially rejected if both ends are on the outside of a face, then y and
// z are swapped (the grid stores (x, z, height)) and the grid's slot 1 does the actual cast.
//
// Inline budget (VC6 SP3 /O2, measured with probes): VC6 expands inline calls breadth-first --
// every direct call site in source order first (greedy: a callee that does not fit the remaining
// budget is skipped, later smaller ones may still fit), then the calls inside the inlined bodies
// (here the Vec3 constructors), and the budget grows with the caller's own code size.
// Retail inlines ClipX x4, ClipZ for the start point, and every `-dir` but the last; the
// constructor is inlined only in the two scalings, `end - start` and the first `-dir`.
// Exact.  The ClipX/ClipZ numerators are named locals (`d = limit - origin.c`).  That makes
// each expanded clip cost a little more, so the end-point ClipZ no longer fits while the
// following `-dir` sites still do.  The successful grid cast is the guarded block, which
// leaves one `return 0` at the end that the reject test also jumps to.
int Terrain::CastSegment(const Vec3* from, const Vec3* to, Vec3* out,
                         GridNode** outNode, int* outX, int* outZ)
{
    Vec3 start = *from / gridCellSize;
    Vec3 end = *to / gridCellSize;
    Vec3 dir = end - start;

    float size = (float)(16 << heightField->shift);
    float yLo = heightField->minHeight;
    float yHi = heightField->maxHeight;

    // x slab
    if (dir.x > 0.0f) {
        TerrainClipRayToPlaneX(start, dir, 0.0f);
    } else if (dir.x < 0.0f) {
        TerrainClipRayToPlaneX(start, dir, size);
    }
    if (dir.x < 0.0f) {
        TerrainClipRayToPlaneX(end, -dir, 0.0f);
    } else if (dir.x > 0.0f) {
        TerrainClipRayToPlaneX(end, -dir, size);
    }

    // z slab
    if (dir.z > 0.0f) {
        TerrainClipRayToPlaneZ(start, dir, 0.0f);
    } else if (dir.z < 0.0f) {
        TerrainClipRayToPlaneZ(start, dir, size);
    }
    if (dir.z < 0.0f) {
        TerrainClipRayToPlaneZ(end, -dir, 0.0f);
    } else if (dir.z > 0.0f) {
        TerrainClipRayToPlaneZ(end, -dir, size);
    }

    // y slab
    if (dir.y > 0.0f) {
        TerrainClipRayToPlaneY(start, dir, yLo);
    } else if (dir.y < 0.0f) {
        TerrainClipRayToPlaneY(start, dir, yHi);
    }
    if (dir.y < 0.0f) {
        TerrainClipRayToPlaneY(end, -dir, yLo);
    } else if (dir.y > 0.0f) {
        TerrainClipRayToPlaneY(end, -dir, yHi);
    }

    if ((start.x <= 0.0f && end.x <= 0.0f) || (start.x >= size && end.x >= size) ||
        (start.z <= 0.0f && end.z <= 0.0f) || (start.z >= size && end.z >= size) ||
        (start.y <= yLo && end.y <= yLo) || (start.y >= yHi && end.y >= yHi))
        return 0;

    float t = start.y;
    start.y = start.z;
    start.z = t;
    t = end.y;
    end.y = end.z;
    end.z = t;
    if (heightField->IntersectSegment(&start, &end, out, outNode, outX, outZ)) {
        t = out->y;
        out->y = out->z;
        out->z = t;
        *out *= gridCellSize;
        return 1;
    }
    return 0;
}

// 0x00507610 (GameObject slot 12): Terrain::PrepareGeometry, after the out-of-line ClipRayToPlane
// copies.  Not exact (strict 586/783).
// Flow (tier 1, decoded direct behaviour): skip while the 0x00574718 toggle is 0; push
// the "Terrain" memory tag; trim the texture and mesh AgeManagers (1 MiB / 0.5 MiB
// stale limits); select the visibility camera; clear the per-frame counters; publish the
// viewer position (camera +0x170, divided by gridCellSize) and the focal length (camera
// +0x198, converted with FISTP under the current rounding mode); ComputeRatios; run the
// height field's visibility, evaluate, mesh walk passes with ReadClock timings; pop the
// tag.  Tier 3: 0x00481170 is WalkSlot4FromRoot (Griddraw.h) and runs last.
//
// Rounding: retail converts the focal length with its inline-asm fistp helper
// (`lea eax,[esi+0x70]; mov [ebp-8],eax; fld; fstp [ebp-0x10]; fld [ebp-0x10];
// mov eax,[ebp-8]; fistp dword ptr [eax]`), which the source calls
// (math/FloatToIntFistp.h, docs/INLINE_ASM_FLOATTOINT.md).  It rounds under the current
// rounding mode, and the asm block gives the body its `push ebp; mov ebp,esp` frame (every
// other Terrain.cpp body matches without one), so neither /QIfist nor a frame pragma is
// needed.  A focal length in pixels stays far inside int.
// Matching status (VC6 SP3, vc6_o2_mt, bindings for every call and global): strict 586 of
// 783 bytes, 193 of retail's 219 instructions align.  The difference is the helper's
// argument: retail copies the member through the FPU into the frame slot (fld; fstp), VC6
// homes the inlined parameter with an integer move.  A helper that copies its argument into
// a local (`float t = value; __asm fld t`) makes this body masked-exact, but costs more in
// other users (docs/INLINE_ASM_FLOATTOINT.md), so the shared helper keeps the plain form.
// The rest of the body is exact: start/last clock locals (`last` first), block-scoped
// stale/t locals, dirty flag before the texture peak-hold, member re-reads of
// visibilityCamera and heightField at each use, the 12-byte viewer copy as a struct
// assignment, and y/z divided through the member address rather than a pointer local.
#include "../../reconstructed/RenderTarget.h"
#include "../math/FloatToIntFistp.h"

extern int g_gridDrawFrameCount;        // 0x0068a304
extern int g_gridBoxTests;              // 0x0068a084

// Grid1.cpp counts the textures a grid node creates for itself; the count is per frame.
extern int g_grid1OwnTextureCount;     // 0x0066529c
// 0x0068a088 (cleared per frame) and 0x0068a2f0 / 0x0068a2f4 (peak texture count / peak
// texture byte estimate) are read only here.
static int s_gridCounter68a088;
static int s_gridTextureCountPeak;
static int s_gridTextureEstimatePeak;

// visibilityCamera is the Camera (Camera.h) whose eyePosition (+0x170), focalLength
// (+0x198) and screenMatrix (+0xec) this body reads; Terrain.h keeps the member as an
// int, so it is cast at each use.  The eye position is copied as the Vec3 the
// viewer position is.

// The height field's root is a DrawableGridNode (Griddraw.h); retail re-reads the member
// at every call, so this is a macro rather than a cached local.
#define GridRoot() (reinterpret_cast<DrawableGridNode*>(heightField))

int Terrain::PrepareGeometry()
{
    if (!g_terrainToggle718)
        return 1;

    int previousTag = g_MemTagStack->Push("Terrain");
    g_terrainAgeTime1 = 0;
    unsigned int last = ReadClock();
    unsigned int start = last;

    if (textureAgeManager) {
        int stale;
        int total = textureAgeManager->TotalSize(&stale);
        g_terrainCacheBytes = total;
        g_terrainCacheBytesPeak.Record(total);
        if (stale > 0x100000) {
            unsigned int t = ReadClock();
            textureAgeManager->EvictStale(total - stale + 0x100000);
            g_terrainAgeTime1 = ReadClock() - t;
        }
        textureAgeManager->AdvanceAge();
    }
    if (meshAgeManager) {
        int stale;
        int total = meshAgeManager->TotalSize(&stale);
        if (stale > 0x100000)
            meshAgeManager->EvictStale(total - stale + 0x80000);
        meshAgeManager->AdvanceAge();
    }
    unsigned int now = ReadClock();
    g_terrainAgeTime0 = now - last;
    last = now;

    visibilityCamera = g_terrainToggle314 ? (int)&g_terrainSharedState
                                          : (int)((RenderTarget*)renderContext)->currentCamera;

    g_grid1OwnTextureCount = 0;
    g_gridBoxTests = 0;
    s_gridCounter68a088 = 0;
    vertexErrorTests = 0;
    field_0x94 = 0;
    detailUpdates = 0;
    vertexDirectionSets = 0;
    vertexChangePropagations = 0;
    bufferRebuilds = 0;
    verticesPinned = 0;
    verticesReleased = 0;
    vertexTests = 0;

    // Peak-hold the grid texture usage, then reset the use table.
    int dirty = 0;
    if (g_gridTextureCount > s_gridTextureCountPeak)
        s_gridTextureCountPeak = g_gridTextureCount;
    int estimate = 0;
    for (int i = 0; i < g_gridTextureCount; i++)
        estimate += g_gridTextureSizes[i] * g_gridTextureSizes[i] * 4 / 3;
    if (estimate > s_gridTextureEstimatePeak)
        s_gridTextureEstimatePeak = estimate;
    g_gridTextureCount = 0;

    if (drawDistance != appliedDrawDistance)
        dirty = 1;

    Camera* camera = (Camera*)visibilityCamera;
    *(Vec3*)viewerPosition = *(const Vec3*)&camera->eyePosition;
    ((Vec3*)viewerPosition)->x /= gridCellSize;
    ((Vec3*)viewerPosition)->y /= gridCellSize;
    ((Vec3*)viewerPosition)->z /= gridCellSize;
    FloatToIntFistp(camera->focalLength, &cameraFocalLength);
    appliedDrawDistance = drawDistance;
    ComputeRatios();

    GridRoot()->TestVisibility(stream, ((Camera*)visibilityCamera)->screenMatrix);
    frameCount++;
    now = ReadClock();
    profileSetup = now - last;
    last = now;

    if (dirty)
        GridRoot()->PropagateFullMask();
    else
        GridRoot()->RetestChangedVertices();
    now = ReadClock();
    profileEval = now - last;
    last = now;

    if (runMeshChecks) {
        GridRoot()->TestDroppableVertices();      // 0x00481580
        GridRoot()->CountEdgeDifferences();       // 0x004813e0
    }
    g_gridDrawFrameCount = 0;
    GridRoot()->WalkVisibleFromRoot();
    now = ReadClock();
    profileMesh = now - last;
    last = now;

    GridRoot()->WalkSlot4FromRoot();
    now = ReadClock();
    g_terrainCacheCount = now - last;
    g_terrainPrepareGeometryTicks = now - start;
    drawDistanceDirty = 0;

    g_MemTagStack->Pop(previousTag);
    return 1;
}

// Slot 19 (0x00507920) and slot 22 (0x004dc4c0) are the shared "return 0" stubs.
int Terrain::OnInputEvent(int)
{
    return 0;
}

int Terrain::OnControlRelease(ControlEvent*, InputButtonState*)
{
    return 0;
}

// 0x00507930: clamps at zero, marks drawDistanceDirty (a dirty flag, tier 3) when the value changes.
void Terrain::SetField0xbec(int value)
{
    if (value < 0)
        value = 0;
    if (drawDistance != value) {
        drawDistance = value;
        drawDistanceDirty = 1;
    }
}

void Terrain::SelectQuality(int index)
{
    qualityIndex = index;
    g_terrainQualityValue = g_pTerrainQualityTable[index].hasDetailPass;
    SetField0xbec(g_pTerrainQualityTable[qualityIndex].drawDistanceSetting);
    // if/else, not a ?: expression: VC6 merges the two stores but allocates the joined value
    // to edx only in this form (retail 0x5079a3).
    if (lowestQualityOverride)
        qualityParamA = g_pTerrainQualityTable[9].closeUpDetailLimit;
    else
        qualityParamA = g_pTerrainQualityTable[qualityIndex].closeUpDetailLimit;
    qualityParamB = g_pTerrainQualityTable[qualityIndex].perspectiveLimit;
}

// 0x005079f0.
Terrain::~Terrain()
{
    int scope = g_MemTagStack->Push("Terrain");
    if (ownedObjectArray) {
        for (int i = 0; i < ownedObjectArrayCount; i++)
            ownedObjectArray[i]->Release();
        DebugFree(ownedObjectArray, __FILE__, 0x4b3);
    }
    if (detailTexture)
        detailTexture->Release();
    if (colorMapper)
        colorMapper->Release();
    if (ownedObjectCount) {
        for (int i = 0; i < ownedObjectCount; i++) {
            if (ownedObjects[i])
                ownedObjects[i]->Release();
        }
    }
    if (heightField) {
        ((DrawableGridNode*)heightField)->ReleaseVertexBuffers(1);
        if (heightField)
            delete heightField;
    }
    if (directDrawPalette) {
        directDrawPalette->Release();
        directDrawPalette = 0;
    }
    if (blocks) {
        for (int i = 0; i < blockCount; i++) {
            if (blocks[i])
                delete blocks[i];
        }
        DebugFree(blocks, __FILE__, 0x4d0);
    }
    if (textureAgeManager)
        delete textureAgeManager;
    if (meshAgeManager)
        delete meshAgeManager;
    g_MemTagStack->Pop(scope);
}

// 0x00507bb0.
void Terrain::ComputeRatios()
{
    int drawDistance = appliedDrawDistance;
    int focalLength = cameraFocalLength;
    distanceRatioSq = (float)(drawDistance * drawDistance) / (focalLength * focalLength);
    distanceRatio = (float)drawDistance / focalLength;
    invDistanceRatioSq = 1.0f / distanceRatioSq;
    invDistanceRatio = 1.0f / distanceRatio;
}

// The four per-file vector constants (0x00689ff8, 0x0068a028, 0x0068a058,
// 0x00689fe8). Their initializers 0x005089a0..0x00508adc follow this file's
// GetHeightRange (0x00508970). .CRT$XCU lists them just before this file's
// camera and timer initializers (0x00505480..0x005055e0), their .bss is
// interleaved with those timers, and this file's code reads the y axis
// (0x00507f15 onwards: dotted with a face normal to orient it). See
// docs/INITIALIZERS.md. The original header type is unknown; Vec3 stands in.
static const Vec3 kVec3Zero = Vec3(0.0f, 0.0f, 0.0f);
static const Vec3 kVec3XAxis = Vec3(1.0f, 0.0f, 0.0f);
static const Vec3 kVec3YAxis = Vec3(0.0f, 1.0f, 0.0f);
static const Vec3 kVec3ZAxis = Vec3(0.0f, 0.0f, 1.0f);

// The grouping is 0x0040ae30's: this body compiled out of line is that function's 29 bytes.
// Retail expands it for the face normal's y-axis test (fmul [0x0068a05c], [0x0068a058],
// [0x0068a060]) and calls its out-of-line copy 0x0040ae30 inside every QueryGround
// expansion of TerrainNormalize, one inline level deeper (budget, docs/VC6_INLINE_BUDGET.md).
static inline float TerrainDotInline(const Vec3& a, const Vec3& b)
{
    return (a.x * b.x + a.y * b.y) + a.z * b.z;
}

// |v|^2 through the dot.  The extra inline level is what the bytes single out: with the dot
// written directly in TerrainNormalize, QueryGround expands it in the first two smooth
// blends where retail calls 0x0040ae30 in all four inline expansions (strict 1054/2963
// against 2934).
static inline float TerrainLengthSq(const Vec3& v)
{
    return TerrainDotInline(v, v);
}

// Out of line this is 0x005087b0 byte for byte (150/150: dot and operator* expanded).
// Named inv: where QueryGround calls operator* out of line, retail spills the
// FastInvSqrt result to lenSq's slot first (fstp [ebp+0x10]; mov ecx; push ecx).  The named
// result r costs a little more inline budget than `return v * inv;`, which is what makes
// QueryGround's last smooth blend call all three operator/ as retail does (1641 without it).
static inline Vec3 TerrainNormalize(const Vec3& v)
{
    float lenSq = TerrainLengthSq(v);
    if (lenSq == 1.0f)
        return v;
    float inv = FastInvSqrt(lenSq);
    Vec3 r = v * inv;
    return r;
}

// QueryGround is the helper's only user in this file.  With the other includes at the top,
// the header's declaration shifts the declaration-count tie-break of Terrain::Render3D
// (0x00506220 drops to strict 3171/3173; docs/VC6_OPERAND_ORDER.md), so it is included here.
#include "../math/FloatToIntFistp.h"

// 0x00507c10 (tier 3 names throughout).  x/z are scaled by invGridCellSize (grid units per world
// unit), rounded after subtracting 0.5 to a cell (ix, iz), and the four corners
// are fetched with retail's inline-asm fistp helper (math/FloatToIntFistp.h), which also gives
// the method its ebp frame. The result follows the active rounding mode, including tie-to-even.  The point's offsets
// (u, v) inside the cell give a squared distance to each corner (w[0..3]); the smallest picks
// the surface byte.  The cell is split into two triangles along a diagonal that alternates in a
// checkerboard ((ix ^ iz) & 1), the nearer-corner test picks the triangle, and the height is
// linear over it.  The normal is either the triangle's face normal (flatShaded) or the
// inverse-squared-distance weighted blend of the three corner normals.
// Retail quirk (tier 1, decoded at 0x0050848c..0x00508512): the smooth normal of triangle
// (0, 1, 3) blends corners 0, 1 and 2 -- not 3 -- while the dead flat-shaded blend of the same
// triangle uses 0, 1, 3.  The height is (base + slope_x) + slope_z in that order (retail adds
// the base right after the first product); VC6 reassociates a single `a + b + c` expression to
// (b + c) + a, which changes the rounding, so each branch names the partial sum `h`.  Both
// were found by differential emulation against retail (unicorn, retail helpers, 6000 cases
// over all x87 rounding and precision modes, bit-identical afterwards).
// Status: near miss, strict 2934/2963 (candidate 2963 B, every instruction aligned).  Settled
// from the bytes: one GetCellCorners call per arm (retail's in-place `je; lea; push; jmp;
// push 0`), each height scaled as its vertex is built, one face vector for all four flat
// branches (every TriangleNormal output is ebp-0x18), and in each branch the same
// `if (flatShaded) { ...; if (dot < 0) face = -face; *normal = face; } else *normal = ...;`
// shape (retail's dead face.x/face.y stores at 0x005086e3, its x/y/z copy registers, and its
// cross-jumps: the op* tails into the (0, 1, 2) copy-out at 0x0050808c, the (0, 1, 3) flip into
// the (0, 3, 2) constructor call at 0x005086db; a `return` after the flat copy or a
// `*normal = face = -face;` flip moves all three).  Left: v and heights trade frame slots
// (retail heights ebp-0xf0, v ebp-0xe0).  Two more address uses of v (a diagnostic only)
// give retail's order; no source form tried (one call with a selected normals argument,
// member stores, separate vertices, v[k].y reads, `v + k` arguments) moves it without
// changing the code.
void Terrain::QueryGround(Vec3* pos, Vec3* normal, int flatShaded,
                          unsigned char* surface)
{
    if (!heightField)
        return;

    float fx = pos->x * invGridCellSize;
    float fz = pos->z * invGridCellSize;
    if (fx < 0.0f)
        fx = 0.0f;
    if (fz < 0.0f)
        fz = 0.0f;

    int ix;
    int iz;
    FloatToIntFistp(fx - 0.5f, &ix);
    FloatToIntFistp(fz - 0.5f, &iz);
    if (ix < 0 || iz < 0)
        return;

    float x0 = (float)ix;
    float x1 = x0 + 1.0f;
    float z0 = (float)iz;
    float z1 = z0 + 1.0f;

    float heights[4];
    Vec3 n[4];
    unsigned char kinds[4];
    Vec3 face;
    if (normal)
        heightField->GetCellCorners(ix, iz, heights, n, kinds);
    else
        heightField->GetCellCorners(ix, iz, heights, 0, kinds);

    Vec3 v[4];
    float y0 = heights[0] * gridCellSize;
    v[0] = Vec3(x0, y0, z0);
    float y1 = heights[1] * gridCellSize;
    v[1] = Vec3(x1, y1, z0);
    float y2 = heights[2] * gridCellSize;
    v[2] = Vec3(x0, y2, z1);
    float y3 = heights[3] * gridCellSize;
    v[3] = Vec3(x1, y3, z1);

    float u = fx - x0;
    float t = fz - z0;
    float w[4];
    w[0] = u * u + t * t;
    w[1] = (1.0f - u) * (1.0f - u) + t * t;
    w[2] = u * u + (1.0f - t) * (1.0f - t);
    w[3] = (1.0f - u) * (1.0f - u) + (1.0f - t) * (1.0f - t);
    if (0.001f > w[0])
        w[0] = 0.001f;
    if (0.001f > w[1])
        w[1] = 0.001f;
    if (0.001f > w[2])
        w[2] = 0.001f;
    if (0.001f > w[3])
        w[3] = 0.001f;

    if (surface) {
        int nearest;
        float best = 3.4028235e+38f;
        for (int k = 0; k < 4; k++) {
            if (best > w[k]) {
                best = w[k];
                nearest = k;
            }
        }
        *surface = kinds[nearest];
    }

    if ((iz ^ ix) & 1) {
        if (w[0] < w[3]) {
            // triangle (0, 1, 2)
            float h = y0 + (y1 - y0) * (fx - ix);
            pos->y = h + (y2 - y0) * (fz - iz);
            if (!normal)
                return;
            if (flatShaded) {
                TriangleNormal(reinterpret_cast<const Vector3*>(&v[0]), reinterpret_cast<const Vector3*>(&v[1]),
                               reinterpret_cast<const Vector3*>(&v[2]), reinterpret_cast<Vector3*>(&face), 0);
                if (TerrainDotInline(face, kVec3YAxis) < 0.0f)
                    face = -face;
                *normal = face;
            } else {
                *normal = TerrainNormalize(n[0] / w[0] + n[1] / w[1] + n[2] / w[2]);
            }
        } else {
            // triangle (1, 3, 2)
            float h = y2 + (y3 - y2) * (fx - ix);
            pos->y = h + (y1 - y3) * (1.0f - (fz - iz));
            if (!normal)
                return;
            if (flatShaded) {
                TriangleNormal(reinterpret_cast<const Vector3*>(&v[1]), reinterpret_cast<const Vector3*>(&v[3]),
                               reinterpret_cast<const Vector3*>(&v[2]), reinterpret_cast<Vector3*>(&face), 0);
                if (TerrainDotInline(face, kVec3YAxis) < 0.0f)
                    face = -face;
                *normal = face;
            } else {
                *normal = TerrainNormalize(n[1] / w[1] + n[3] / w[3] + n[2] / w[2]);
            }
        }
    } else {
        if (w[1] < w[2]) {
            // triangle (0, 1, 3)
            float h = y0 + (y1 - y0) * (fx - ix);
            pos->y = h + (y3 - y1) * (fz - iz);
            if (!normal)
                return;
            if (flatShaded) {
                TriangleNormal(reinterpret_cast<const Vector3*>(&v[0]), reinterpret_cast<const Vector3*>(&v[1]),
                               reinterpret_cast<const Vector3*>(&v[3]), reinterpret_cast<Vector3*>(&face), 0);
                // Retail (0x005082f6..0x0050843a) also blends and stores the smooth normal
                // here, then overwrites it with the face normal below: a dead store in the
                // original, kept because it is retail's code (no other side effects).
                *normal = TerrainNormalize(n[0] / w[0] + n[1] / w[1] + n[3] / w[3]);
                if (TerrainDotInline(face, kVec3YAxis) < 0.0f)
                    face = -face;
                *normal = face;
            } else {
                // Corner 2, not 3: retail 0x0050848c reads n[2] (ebp-0x98) with w[2] (ebp-0x50).
                *normal = TerrainNormalize(n[0] / w[0] + n[1] / w[1] + n[2] / w[2]);
            }
        } else {
            // triangle (0, 3, 2)
            float h = y2 + (y3 - y2) * (fx - ix);
            pos->y = h + (y0 - y2) * (1.0f - (fz - iz));
            if (!normal)
                return;
            if (flatShaded) {
                TriangleNormal(reinterpret_cast<const Vector3*>(&v[0]), reinterpret_cast<const Vector3*>(&v[3]),
                               reinterpret_cast<const Vector3*>(&v[2]), reinterpret_cast<Vector3*>(&face), 0);
                if (TerrainDotInline(face, kVec3YAxis) < 0.0f)
                    face = -face;
                *normal = face;
            } else {
                *normal = TerrainNormalize(n[0] / w[0] + n[3] / w[3] + n[2] / w[2]);
            }
        }
    }
}

// Slot 23 (0x00508850): debug key handler.  The three TestInputEvent kinds 0x43, 2 and 3
// each flip one toggle and return 1 (tier 3 semantics).
int Terrain::OnControlPress(ControlEvent* event, InputButtonState*)
{
    if (TestInputEvent(DIK_F9, 0, event, 0x80)) {
        g_terrainToggle314 = 1 - g_terrainToggle314;
        if (g_terrainToggle314)
            // rep movsd of 0x88 dwords, vptr included: a byte copy of the camera.
            memcpy(&g_terrainSharedState, ((TerrainHost*)renderContext)->sharedState, sizeof(PCCamera));
        return 1;
    }
    if (TestInputEvent(DIK_1, 0, event, 0x80)) {
        if (g_terrainQualityValue && canSinglePassDual) {
            lowestQualityOverride = 1 - lowestQualityOverride;
            if (lowestQualityOverride) {
                qualityParamA = g_pTerrainQualityTable[9].closeUpDetailLimit;
                return 1;
            }
            qualityParamA = g_pTerrainQualityTable[qualityIndex].closeUpDetailLimit;
        }
        g_terrainQualityValue = 1 - g_terrainQualityValue;
        return 1;
    }
    if (TestInputEvent(DIK_2, 0, event, 0x80)) {
        g_terrainToggle718 = 1 - g_terrainToggle718;
        return 1;
    }
    return 0;
}
