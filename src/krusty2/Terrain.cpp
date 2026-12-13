// Terrain.cpp
//
// The terrain: loading the .TRN file, preparing and drawing the height field,
// and the ground queries.
#include "TrackGameGlobal.h"
#include "TrackGame.h"
#include "ControlInterface.h"
#include "Terrain.h"
#include "Vec3Ops.h"
#include "AgeManager.h"
#include "ManagedTexture.h"
#include "TextureMapManager.h"
#include "FileStream.h"
#include "DebugOverlay.h"
#include "PCVideoCard.h"
#include "Griddraw.h"
#include "MatrixUtil.h"
#include "Quantize.h"
#include "Gridbase.h"
#include "Grid1.h"
#include "Camera.h"
#include "PCCamera.h"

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

// Moves `object` out of the live prefix of ownedObjectArray[] (swap with the last live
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
    stream = NULL;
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
    directDrawPalette = NULL;
    frameCount = 0;
    ownedObjectCount = 0;
    retestStamp = 0;
    heightField = NULL;
    drawDistance = 1000;
    drawDistanceDirty = 0;
    colorMapper = NULL;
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
    blocks = NULL;
    invGridCellSize = 1.0f;
    hasLightManager = 0;
    fileStartOffset = 0;
    detailTexture = NULL;
    *reinterpret_cast<Matrix4*>(&transform) = IdentityMatrix();
    ownedObjectArray = NULL;
    ownedObjectArrayCount = 0;
    createdSurfaceCount = 0;
    canSinglePassDual = 0;
    lowestQualityOverride = 0;
    closeUpStateSet = 0;
}

// The quality tables and the grid size Load publishes.
extern TerrainQualityEntry g_terrainQualityHardware[10];
extern TerrainQualityEntry g_terrainQualitySoftware[10];
extern int g_gridSize;                                // the width of the last surface record
extern int g_gridLevels;                               // the bit length of that width
// The debug allocator's calloc.
void* DebugCalloc(unsigned int count, unsigned int size, const char* file, int line);
#include "TextureLoader.h"
#include "DIKeyCodes.h"
// Scales v in place.
//! codegen: the scale expanded in place -> TERRAIN.md#scaleterrainvec3
static inline void ScaleTerrainVec3(Vec3& v, float s)
{
    v.x *= s;
    v.y *= s;
    v.z *= s;
}

// The profile page; Render3D allocates it on first use.
int g_terrainDebugPage = -1;

int g_terrainToggle314;
// The terrain is updated and drawn while this is set (the 2 key flips it).
int g_terrainToggle718 = 1;

TerrainQualityEntry* g_pTerrainQualityTable;
// The detail pass is on until SelectQuality sets it from the quality table.
int g_terrainQualityValue = 1;

//! nonmatching -> TERRAIN.md#load
Terrain* Terrain::Load(RenderTarget* host, TerrainStream* stream, int loadChildren, TerrainSurfaceDesc* desc,
                       int quality, int field0xc40, const char* textureName, int halfFormat)
{
    GameObject::SetRenderContext(host);
    int surfaceFlags = halfFormat ? 8 : 0;
    surfaceDesc = *desc;
    g_pTerrainQualityTable = LpGame->bladeRenderer ? g_terrainQualityHardware : g_terrainQualitySoftware;
    SelectQuality(quality);
    if (field0xc40)
        hasLightManager = 1;
    if (!stream) {
        Release();
        return NULL;
    }
    this->stream = stream;
    if (stream->inner)
        reinterpret_cast<FileStream*>(stream)->Seek(stream->innerStart, 0, 0);
    fileStartOffset = reinterpret_cast<FileStream*>(this->stream)->Tell();
    surfaceRegistry = surfaceDesc.registry;
    lightManager = field0xc40;
    textureAgeManager = new(__FILE__, 284) AgeManager;
    meshAgeManager = new(__FILE__, 290) AgeManager;
    ownedObjectArray = (BaseObject**)DebugCalloc(200, 4, __FILE__, 295);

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
    detailTexture = reinterpret_cast<TerrainSurfaceBase*>(TerrainLoadTexture(surfaceDesc.manager, textureName, 0x115c, NULL, 2, 5, 6, NULL,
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
        ColorMapper* mapper = new(__FILE__, 359) ColorMapper(reinterpret_cast<FileStream*>(this->stream));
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
        if (directDraw->CreatePalette(0x44, entries, &directDrawPalette, NULL) != 0)
            goto fail;
    } else {
        directDrawPalette = NULL;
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
    blocks = (void**)DebugMalloc(blockCount * 4, __FILE__, 407);
    reinterpret_cast<FileStream*>(this->stream)->Seek(blockCount * 4, 1, 1);
    reinterpret_cast<FileStream*>(this->stream)->Read(&ownedObjectCount, 4, 1);
    reinterpret_cast<FileStream*>(this->stream)->Read(&surfaceRecords, 4, 1);
    reinterpret_cast<FileStream*>(this->stream)->Seek(ownedObjectCount * 4, 1, 1);
    int blockIndex;
    for (blockIndex = 0; blockIndex < blockRecords; blockIndex++)
        blocks[blockIndex] = new(__FILE__, 427)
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
                ManagedTexture* managed = new(__FILE__, 443) ManagedTexture(surfaceDesc.manager);
                surface = reinterpret_cast<TerrainSurfaceBase*>(managed);
                surface->LoadSurface(this->stream, width, height, 1, format, 0, 0, colorMapper,
                                     surfaceFlags | 2, directDrawPalette, 2, 1, &surfaceDesc, 0x80, 0xff00ff);
                reinterpret_cast<ManagedTextureGroup*>(surfaceRegistry)->AddTexture(managed);
            } else {
                surface = reinterpret_cast<TerrainSurfaceBase*>(new(__FILE__, 456) PCTextureMap(surfaceDesc.manager, 1));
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
    heightField = new(__FILE__, 486)
        DrawableGridNodeSharedTextures(reinterpret_cast<FileStream*>(this->stream), loadChildren,
                                      NULL, reinterpret_cast<GridTerrain*>(this), gridSize,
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
    heightField = NULL;
    Release();
    return NULL;
}

// The Direct3D device as Render3D uses it: IDirect3DDevice7 to ValidateDevice.
//! codegen: Terrain.cpp's own copy, for ValidateDevice's parameter -> ORIGINAL_UNITS.md#directx-interfaces
class TerrainDevice {
public:
    virtual long __stdcall QueryInterface();
    virtual long __stdcall AddRef();
    virtual long __stdcall Release();
    virtual long __stdcall GetCaps();
    virtual long __stdcall EnumTextureFormats();
    virtual long __stdcall BeginScene();
    virtual long __stdcall EndScene();
    virtual long __stdcall GetDirect3D();
    virtual long __stdcall SetRenderTarget();
    virtual long __stdcall GetRenderTarget();
    virtual long __stdcall Clear();
    virtual long __stdcall SetTransform();
    virtual long __stdcall GetTransform();
    virtual long __stdcall SetViewport();
    virtual long __stdcall MultiplyTransform();
    virtual long __stdcall GetViewport();
    virtual long __stdcall SetMaterial();
    virtual long __stdcall GetMaterial();
    virtual long __stdcall SetLight();
    virtual long __stdcall GetLight();
    virtual long __stdcall SetRenderState();
    virtual long __stdcall GetRenderState();
    virtual long __stdcall BeginStateBlock();
    virtual long __stdcall EndStateBlock();
    virtual long __stdcall PreLoad();
    virtual long __stdcall DrawPrimitive();
    virtual long __stdcall DrawIndexedPrimitive();
    virtual long __stdcall SetClipStatus();
    virtual long __stdcall GetClipStatus();
    virtual long __stdcall DrawPrimitiveStrided();
    virtual long __stdcall DrawIndexedPrimitiveStrided();
    virtual long __stdcall DrawPrimitiveVB();
    virtual long __stdcall DrawIndexedPrimitiveVB();
    virtual long __stdcall ComputeSphereVisibility();
    virtual long __stdcall GetTexture();
    virtual long __stdcall SetTexture(unsigned long stage, void* surface);
    virtual long __stdcall GetTextureStageState();
    virtual long __stdcall SetTextureStageState();
    virtual long __stdcall ValidateDevice(unsigned long* passes);
};
// The render target (a PCRenderTarget) as Render3D uses it.
class TerrainRenderTarget {
public:
    virtual void Slot0(); virtual void Slot1(); virtual void Slot2(); virtual void Slot3();
    virtual void Slot4(); virtual void Slot5();
    virtual long GetTextureStageState(int stage, int type, int* value);
    virtual long SetTextureStageState(int stage, int type, int value);
    virtual void SetRenderState(int state, int value, int force);
    virtual long GetRenderState(int state, int* value);
    void* display;
    Camera* camera;
    char pad_0x0c[0x38 - 0x0c];
    int transformCount;                                        // the profile page's Total Transforms
    char pad_0x3c[0x44 - 0x3c];
    int triangleCount;                                         // the profile page's Total Triangles
    char pad_0x48[0x50 - 0x48];
    TerrainDevice* device;
};
// The profile page's timings and counters.
int g_terrainAgeTime0;     // "AgeTime", first value
int g_terrainAgeTime1;     // "AgeTime", second value
int g_terrainCacheCount;     // "Cache" count
int g_terrainCacheBytes;     // "Cache" bytes
int g_terrainPrepareGeometryTicks;     // "PrepareGeometry" time
int g_terrainRender3DTicks;     // "Render3D" time
int g_terrainTotalTicks;     // "Total" time
int g_terrainDualTextureProbed;     // set once Render3D has decided on single-pass dual texturing
int g_gridDrawMemory;          // the grid's buffer bytes, which Griddraw.cpp counts
int g_gridDrawMemoryPeak;      // and their peak
extern PeakHold g_terrainAgeTime0Peak;          // (TerrainSupport.cpp)
extern PeakHold g_terrainAgeTime1Peak;
extern PeakHold g_terrainSetupPeak;
extern PeakHold g_terrainEvalPeak;
extern PeakHold g_terrainMeshPeak;
extern PeakHold g_terrainCacheCountPeak;
extern PeakHold g_terrainCacheBytesPeak;
extern PeakHold g_terrainPrepareGeometryPeak;
extern PeakHold g_terrainRender3DPeak;
extern PeakHold g_terrainTotalPeak;
unsigned int ReadClock();

// Draws the height field. Once per run, unless the software renderer is in use,
// decides whether the detail texture can be drawn in the same pass as the base
// texture: the registry's DriverInfo entries CanRenderDualTextureInSinglePass and
// TerrainDetailTextureMethod say so, or a ValidateDevice probe with both textures
// bound decides when the first is unknown. Then draws the height field with the
// base texture and the detail texture in a second stage or a second blended
// pass, restores the render states and, in test mode with the debug overlay,
// fills the profile page.
//! codegen: renderContext read at every use; render states as numbers -> TERRAIN.md#render3d
int Terrain::Render3D()
{
    if (!g_terrainToggle718)
        return 1;
    int transforms = ((TerrainRenderTarget*)renderContext)->transformCount;
    int triangles = ((TerrainRenderTarget*)renderContext)->triangleCount;
    int previousTag = g_MemTagStack->Push("Terrain");
    unsigned int start = ReadClock();

    if (!g_terrainDualTextureProbed) {
        if (LpGame->bladeRenderer) {
            canSinglePassDual = 0;
            lowestQualityOverride = 0;
        } else {
            char key[256];
            sprintf(key, "DriverInfo\\%s\\CanRenderDualTextureInSinglePass",
                    LpGame->display->driverGuidText);
            int canDual = LpGame->GetRegistryInt(key, -1);
            if (canDual == 0 || canDual == 1) {
                canSinglePassDual = canDual;
                sprintf(key, "DriverInfo\\%s\\TerrainDetailTextureMethod",
                        LpGame->display->driverGuidText);
                int method = LpGame->GetRegistryInt(key, 1);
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
                    ((TerrainRenderTarget*)renderContext)->device->SetTexture(1, NULL);
                    LpGame->SetRegistryInt(key, passes == 1);
                    if (passes == 1) {
                        canSinglePassDual = 1;
                        lowestQualityOverride = 0;
                        sprintf(key, "DriverInfo\\%s\\TerrainDetailTextureMethod",
                                LpGame->display->driverGuidText);
                        LpGame->SetRegistryInt(key, 1);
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
        if (LpGame->bladeRenderer)
            ((TerrainRenderTarget*)renderContext)->SetRenderState(9, 1, 0);
        else
            ((TerrainRenderTarget*)renderContext)->SetRenderState(9, 2, 0);
    }
    ((TerrainRenderTarget*)renderContext)->SetTextureStageState(0, 4, 1);

    if (lowestQualityOverride && detailTexture) {
        ((TerrainRenderTarget*)renderContext)->SetTextureStageState(0, 0x10, LpGame->magFilter);
        ((TerrainRenderTarget*)renderContext)->SetTextureStageState(0, 0x11, LpGame->minFilter);
        ((TerrainRenderTarget*)renderContext)->SetTextureStageState(0, 0x12, LpGame->mipFilter);
        ((TerrainRenderTarget*)renderContext)->SetTextureStageState(1, 0x10, LpGame->magFilter);
        ((TerrainRenderTarget*)renderContext)->SetTextureStageState(1, 0x11, LpGame->minFilter);
        ((TerrainRenderTarget*)renderContext)->SetTextureStageState(1, 0x12, LpGame->mipFilter);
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
        if (!LpGame->bladeRenderer && detailTexture && g_terrainQualityValue) {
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
        if (!LpGame->bladeRenderer && detailTexture && g_terrainQualityValue) {
            detailTexture->SetAsTexture();
            ((TerrainRenderTarget*)renderContext)->SetRenderState(0x1b, 1, 0);
            ((TerrainRenderTarget*)renderContext)->SetTextureStageState(0, 1, 4);
            ((TerrainRenderTarget*)renderContext)->SetTextureStageState(0, 2, 2);
            ((TerrainRenderTarget*)renderContext)->SetTextureStageState(0, 3, 0);
            ((TerrainRenderTarget*)renderContext)->SetTextureStageState(0, 4, 2);
            ((TerrainRenderTarget*)renderContext)->SetTextureStageState(0, 5, 2);
            ((TerrainRenderTarget*)renderContext)->SetTextureStageState(0, 0x10, LpGame->magFilter);
            ((TerrainRenderTarget*)renderContext)->SetTextureStageState(0, 0x11, 2);
            ((TerrainRenderTarget*)renderContext)->SetTextureStageState(0, 0x12, 1);
            if (!((DrawableGridNode*)heightField)->DrawVisibleWithDetail(renderContext, reinterpret_cast<int>(detailTexture)))
                return 0;
            ((TerrainRenderTarget*)renderContext)->SetTextureStageState(0, 0x10, LpGame->magFilter);
            ((TerrainRenderTarget*)renderContext)->SetTextureStageState(0, 0x11, LpGame->minFilter);
            ((TerrainRenderTarget*)renderContext)->SetTextureStageState(0, 0x12, LpGame->mipFilter);
        }
    }
    ((TerrainRenderTarget*)renderContext)->SetRenderState(4, savedPerspective, 0);
    ((TerrainRenderTarget*)renderContext)->SetRenderState(9, savedShade, 0);
    indicesDrawn /= 3;
    GameObject::Render3D();
    g_terrainRender3DTicks = ReadClock() - start;

    if (LpGame->testKey && LpGame->debugOverlay) {
        if (g_terrainDebugPage < 0) {
            int page = LpGame->debugOverlay->nextPage++;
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
        LpGame->debugOverlay->Title(g_terrainDebugPage, "Terrain Tolerance:%d",
                                                      drawDistance);
        LpGame->debugOverlay->Print(g_terrainDebugPage, "Memory %d",
                                                      g_MemTagStack->GetBytes("Terrain"));
        LpGame->debugOverlay->Print(g_terrainDebugPage, "AgeTime %d(%d) %d(%d)",
                                                      g_terrainAgeTime0, g_terrainAgeTime1,
                                                      g_terrainAgeTime0Peak.Peak(),
                                                      g_terrainAgeTime1Peak.Peak());
        LpGame->debugOverlay->Print(g_terrainDebugPage, "Setup   %d %d",
                                                      profileSetup, g_terrainSetupPeak.Peak());
        LpGame->debugOverlay->Print(g_terrainDebugPage, "Eval    %d[%d] %d",
                                                      profileEval, vertexErrorTests,
                                                      g_terrainEvalPeak.Peak());
        LpGame->debugOverlay->Print(g_terrainDebugPage, "Mesh    %d[%d] %d",
                                                      profileMesh, bufferRebuilds,
                                                      g_terrainMeshPeak.Peak());
        LpGame->debugOverlay->Print(g_terrainDebugPage, "Cache   %d[%f] %d[%f]",
                                                      g_terrainCacheCount,
                                                      g_terrainCacheBytes * (1.0f / 1048576.0f),
                                                      g_terrainCacheCountPeak.Peak(),
                                                      g_terrainCacheBytesPeak.Peak() * (1.0f / 1048576.0f));
        LpGame->debugOverlay->Print(g_terrainDebugPage, "  [%f]",
                                                      (ownedObjectArrayCount << 17) * (1.0f / 786432.0f));
        LpGame->debugOverlay->Print(g_terrainDebugPage, "Total   %d %d",
                                                      g_terrainTotalTicks, g_terrainTotalPeak.Peak());
        LpGame->debugOverlay->Print(g_terrainDebugPage, "Vertex Buffers %d (%d)",
                                                      g_gridDrawMemory, g_gridDrawMemoryPeak);
        LpGame->debugOverlay->Print(g_terrainDebugPage, "PrepareGeometry% 3d (%d)",
                                                      g_terrainPrepareGeometryTicks, g_terrainPrepareGeometryPeak.Peak());
        LpGame->debugOverlay->Print(g_terrainDebugPage, "Render3D%        3d (%d)",
                                                      g_terrainRender3DTicks, g_terrainRender3DPeak.Peak());
        LpGame->debugOverlay->Print(g_terrainDebugPage, "Total%           3d (%d)",
                                                      g_terrainTotalTicks, g_terrainTotalPeak.Peak());
        LpGame->debugOverlay->Print(g_terrainDebugPage, "Total Transforms %d",
                                                      ((TerrainRenderTarget*)renderContext)->transformCount - transforms);
        LpGame->debugOverlay->Print(g_terrainDebugPage, "Total Triangles  %d",
                                                      ((TerrainRenderTarget*)renderContext)->triangleCount - triangles);
        LpGame->debugOverlay->Print(g_terrainDebugPage, "CanSinglePassDual %s",
                                                      canSinglePassDual ? "TRUE" : "FALSE");
        LpGame->debugOverlay->Print(g_terrainDebugPage, "SinglePassDual    %s",
                                                      lowestQualityOverride ? "TRUE" : "FALSE");
    }
    g_MemTagStack->Pop(previousTag);
    if (lowestQualityOverride) {
        ((TerrainRenderTarget*)renderContext)->device->SetTexture(1, NULL);
        ((TerrainRenderTarget*)renderContext)->SetTextureStageState(1, 1, 1);
        ((TerrainRenderTarget*)renderContext)->SetTextureStageState(1, 4, 1);
    }
    return 1;
}

// Moves origin along dir onto the plane y = limit when the ray heads toward it
// from outside, and returns it.
//! codegen: the early return -> TERRAIN.md#terrainclipraytoplaney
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

// The same on z.
//! codegen: the named numerator and the early return -> TERRAIN.md#terrainclipraytoplaney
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

// The same on x. CastSegment expands every call of it.
//! codegen: the named numerator -> TERRAIN.md#terrainclipraytoplaney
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

// Casts the world segment from -> to against the height field. The segment is
// scaled into grid space, then each end is clipped into the grid's box
// [0, W] x [yLo, yHi] x [0, W] (W = 16 << shift): the start moves along the
// direction, the end along the reversed direction. A segment wholly outside one
// face misses; otherwise y and z are swapped (the grid stores x, z, height) and
// the height field casts it.
//! codegen: the hit as the guarded block -> TERRAIN.md#castsegment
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

#include "RenderTarget.h"
#include "FloatToIntFistp.h"

int g_gridDrawFrameCount;      // the grid nodes Griddraw.cpp visits in a frame
extern int g_gridBoxTests;

// Grid1.cpp counts the textures a grid node creates for itself; the count is per frame.
extern int g_grid1OwnTextureCount;
// A grid counter cleared every frame, and the peaks of the grid texture count and
// of its byte estimate.
static int s_gridCounter68a088;
static int s_gridTextureCountPeak;
static int s_gridTextureEstimatePeak;

// visibilityCamera is a Camera; the member is an int, so each use casts it.

// The height field's root, a DrawableGridNode (Griddraw.h).
//! codegen: a macro, so every use reads the member -> TERRAIN.md#preparegeometry
#define GridRoot() (reinterpret_cast<DrawableGridNode*>(heightField))

// Readies the height field for the frame: trims the texture and mesh caches,
// picks the visibility camera, clears the frame's counters, publishes the viewer
// position in grid units and the camera's focal length, then runs the height
// field's visibility, evaluation and mesh passes, timing each for the profile
// page.
//! nonmatching -> TERRAIN.md#preparegeometry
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
                                          : (int)renderContext->currentCamera;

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
        GridRoot()->TestDroppableVertices();
        GridRoot()->CountEdgeDifferences();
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

// The terrain ignores these inputs.
int Terrain::OnInputEvent(int)
{
    return 0;
}

int Terrain::OnControlRelease(ControlEvent*, InputButtonState*)
{
    return 0;
}

// Sets drawDistance, at least 0, and marks it dirty when it changes.
void Terrain::SetField0xbec(int value)
{
    if (value < 0)
        value = 0;
    if (drawDistance != value) {
        drawDistance = value;
        drawDistanceDirty = 1;
    }
}

// Applies detail level 'index' of the quality table.
//! codegen: an if/else, not a ?: -> TERRAIN.md#selectquality
void Terrain::SelectQuality(int index)
{
    qualityIndex = index;
    g_terrainQualityValue = g_pTerrainQualityTable[index].hasDetailPass;
    SetField0xbec(g_pTerrainQualityTable[qualityIndex].drawDistanceSetting);
    if (lowestQualityOverride)
        qualityParamA = g_pTerrainQualityTable[9].closeUpDetailLimit;
    else
        qualityParamA = g_pTerrainQualityTable[qualityIndex].closeUpDetailLimit;
    qualityParamB = g_pTerrainQualityTable[qualityIndex].perspectiveLimit;
}

Terrain::~Terrain()
{
    int scope = g_MemTagStack->Push("Terrain");
    if (ownedObjectArray) {
        for (int i = 0; i < ownedObjectArrayCount; i++)
            ownedObjectArray[i]->Release();
        DebugFree(ownedObjectArray, __FILE__, 1203);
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
        directDrawPalette = NULL;
    }
    if (blocks) {
        for (int i = 0; i < blockCount; i++) {
            if (blocks[i])
                delete blocks[i];
        }
        DebugFree(blocks, __FILE__, 1232);
    }
    if (textureAgeManager)
        delete textureAgeManager;
    if (meshAgeManager)
        delete meshAgeManager;
    g_MemTagStack->Pop(scope);
}

void Terrain::ComputeRatios()
{
    int drawDistance = appliedDrawDistance;
    int focalLength = cameraFocalLength;
    distanceRatioSq = (float)(drawDistance * drawDistance) / (focalLength * focalLength);
    distanceRatio = (float)drawDistance / focalLength;
    invDistanceRatioSq = 1.0f / distanceRatioSq;
    invDistanceRatio = 1.0f / distanceRatio;
}

// The zero vector and the unit axes.
static const Vec3 kVec3Zero = Vec3(0.0f, 0.0f, 0.0f);
static const Vec3 kVec3XAxis = Vec3(1.0f, 0.0f, 0.0f);
static const Vec3 kVec3YAxis = Vec3(0.0f, 1.0f, 0.0f);
static const Vec3 kVec3ZAxis = Vec3(0.0f, 0.0f, 1.0f);

// The dot product, the squared length and the unit vector of QueryGround.
//! codegen: an inline copy of the out-of-line dot -> TERRAIN.md#terrainnormalize
static inline float TerrainDotInline(const Vec3& a, const Vec3& b)
{
    return (a.x * b.x + a.y * b.y) + a.z * b.z;
}

//! codegen: one inline level more -> TERRAIN.md#terrainnormalize
static inline float TerrainLengthSq(const Vec3& v)
{
    return TerrainDotInline(v, v);
}

// A vector of length 1 comes back as it is.
//! codegen: the named inverse and result -> TERRAIN.md#terrainnormalize
static inline Vec3 TerrainNormalize(const Vec3& v)
{
    float lenSq = TerrainLengthSq(v);
    if (lenSq == 1.0f)
        return v;
    float inv = FastInvSqrt(lenSq);
    Vec3 r = v * inv;
    return r;
}

#include "FloatToIntFistp.h"

// x and z are converted to cells, less a half, and rounded to a cell (ix, iz)
// under the current rounding mode. The point's offsets inside the cell give its
// squared distance to each corner, and the nearest corner gives the surface kind.
// The cell is split into two triangles along a diagonal that alternates like a
// checkerboard, the nearer corners pick the triangle, and the height is linear
// over it. The normal is the triangle's own (flatShaded) or the blend of its
// corner normals, each weighted by its inverse squared distance.
//! nonmatching -> TERRAIN.md#queryground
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
        heightField->GetCellCorners(ix, iz, heights, NULL, kinds);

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
                               reinterpret_cast<const Vector3*>(&v[2]), reinterpret_cast<Vector3*>(&face), NULL);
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
                               reinterpret_cast<const Vector3*>(&v[2]), reinterpret_cast<Vector3*>(&face), NULL);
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
                               reinterpret_cast<const Vector3*>(&v[3]), reinterpret_cast<Vector3*>(&face), NULL);
                // a dead store: the face normal replaces it below
                *normal = TerrainNormalize(n[0] / w[0] + n[1] / w[1] + n[3] / w[3]);
                if (TerrainDotInline(face, kVec3YAxis) < 0.0f)
                    face = -face;
                *normal = face;
            } else {
                // corners 0, 1 and 2: not 3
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
                               reinterpret_cast<const Vector3*>(&v[2]), reinterpret_cast<Vector3*>(&face), NULL);
                if (TerrainDotInline(face, kVec3YAxis) < 0.0f)
                    face = -face;
                *normal = face;
            } else {
                *normal = TerrainNormalize(n[0] / w[0] + n[3] / w[3] + n[2] / w[2]);
            }
        }
    }
}

// The debug keys: F9 freezes the visibility camera, 1 steps through the detail
// texture modes and 2 turns the terrain off and on.
int Terrain::OnControlPress(ControlEvent* event, InputButtonState*)
{
    if (TestInputEvent(DIK_F9, 0, event, 0x80)) {
        g_terrainToggle314 = 1 - g_terrainToggle314;
        if (g_terrainToggle314)
            // a byte copy, vtable pointer included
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
