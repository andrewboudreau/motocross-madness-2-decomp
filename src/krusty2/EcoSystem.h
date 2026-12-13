// EcoSystem.h
//
// The ecosystem: a track's vegetation. A VegetationDefinition is one kind of
// tree or bush from the .est file (its model, billboard, size range and
// collision shapes) and a Vegetation one placed object. The EcoSystem places
// the objects, sorts them each frame into models and billboards by the
// detail level, and draws them.
#ifndef ECO_SYSTEM_H
#define ECO_SYSTEM_H

#include <stdio.h>
#include <float.h>

#include "GameObject.h"
#include "MatrixUtil.h"
#include "AgeEntry.h"
#include "AgeManager.h"
#include "DebugAlloc.h"

class EcoSystem;
class TextureMapManager;
#include "FileStream.h"

struct BitmapFile;
struct TgaFile;

#include "GroundFogableObject.h"

#include "QuadTreeObject.h"

#include "QuadTreeDeclarations.h"

class Terrain;

// A collision object's shape, as GetCollisionObject places it: the hull's
// transform, and the capsule's and sphere's scales and transform.
struct EcoHullShape {                // type 0
    unsigned char field_0x00[0xc8];
    Matrix4 transform;                        // the shape's own transform
};
struct EcoCapsuleShape {             // type 3
    unsigned char field_0x00[0x20];
    float radiusScale;                        // radius scale
    float endpointScale;                      // endpoint scale
    Matrix4 transform;
};
struct EcoSphereShape {              // type 4
    unsigned char field_0x00[0x14];
    float radiusScale;                        // radius scale
    float centreScale;                        // centre scale
    Matrix4 transform;
};
#include "CollisionObject.h"

#include "LightEmitter.h"

#include "Camera.h"

#include "TextureMap.h"

// The fast square roots (FastMath.h).
float FastSqrt(float x);
float FastInvSqrt(float x);
float FastInvSqrtEstimate(float x);        // table estimate of 1 / sqrt(x), no Newton step

// A definition's model vertex as the .slt loader stores it (8 floats).
struct EcoModelVertex {
    Vector3 position;
    Vector3 normal;
    float tu;
    float tv;
};

// D3DLVERTEX (FVF 0x1e2) as the geometry blocks and the billboard buffer
// hold it.
struct EcoLitVertex {
    Vector3 position;
    int reserved;
    unsigned int diffuse;
    unsigned int specular;
    float tu;
    float tv;
};

// A placed object's quantised position (the .esb stores the six bytes as
// they are).
#include "EcoCoordinates.h"

// One "CollisionObject%i" entry of a definition.
struct VegetationCollisionDefinition {
    int type;                                 // 0 GEOMETRY, 1 CYLINDER, 2 SPHERE, 3 RADIUSEDLINE
    Vector3 start;                            // centre / start
    Vector3 end;                              // end
    float radius;                             // radius
    float height;                             // height
};

// One vegetation kind (a "Vegetation_%d" section of the .est file).
class VegetationDefinition {
public:
    enum { kMaxLods = 1 };

    VegetationDefinition();
    ~VegetationDefinition();
    int RandomParameter();                    // a random parameter byte
    int ParameterForHeight(float height);     // a random parameter for `height`
    float HeightForParameter(unsigned char parameter);    // height for a parameter
    float RadiusForParameter(unsigned char parameter);    // radius for a parameter
    // Loads the billboard texture and the .slt model.
    int LoadModel(TextureMapManager* textures, int modelFlags);

    char name[0x80];                          // name
    char billboardName[0x80];                 // BillboardName
    char probabilityTga[0x80];                // ProbabilityTga
    float meanHeight;                         // MeanHeight
    float minHeight;                          // MinHeight
    float maxHeight;                          // MaxHeight
    float meanRadius;                         // MeanRadius
    float minRadius;                          // MinRadius
    float maxRadius;                          // MaxRadius
    float meanSlope;                          // MeanSlope
    float standardDeviationSlope;             // StandardDeviationSlope
    float meanAspect;                         // MeanAspect
    float standardDeviationAspect;            // StandardDeviationAspect
    float meanDrainage;                       // MeanDrainage
    float standardDeviationDrainage;          // StandardDeviationDrainage
    float meanAltitude;                       // MeanAltitude
    float standardDeviationAltitude;          // StandardDeviationAltitude
    float uLeft;                              // ULeft
    float uRight;                             // URight
    float uCenter;                            // UCenter
    float vBottom;                            // VBottom
    float vTop;                               // VTop
    float modelHeightScale;                   // model height scale
    float modelRadiusScale;                   // model radius scale
    float normalizedMinY;                     // the model's lowest y over its height (modelHeightScale * minY); the billboards start that far below the object
    int lodCount;                             // NumberOfLOD (at most kMaxLods)
    unsigned int keyColor;                    // key colour
    TextureMap* billboardTexture;             // billboard texture
    TextureMap* modelTexture;                 // model texture
    unsigned short* modelIndices[kMaxLods];   // model indices (inside the vertex block)
    EcoModelVertex* modelVertices[kMaxLods]; // model vertices
    int modelVertexCount[kMaxLods];           // vertex count
    int modelIndexCount[kMaxLods];            // index count
    int usePlanarLighting;                    // UsePlanarLighting
    int blendLods;                            // BlendLODs
    float percentBias;                        // PercentBias
    int collisionCount;                       // NumCollisionObjects
    VegetationCollisionDefinition* collisionDefinitions;
    CollisionObject** collisionObjects;
};

#include "Vegetation.h"

// The AgeManager's eviction callback for a geometry block: frees it and
// turns the object back into a billboard.
int EvictGeometry(void* object, int context);

// fwrite and fread through a running one-byte xor key (the .esb).
int WriteXorEncoded(const unsigned char* data, int size, int count, FILE* file, unsigned char* key);
int ReadXorDecoded(unsigned char* data, int size, int count, FILE* file, unsigned char* key);

#include "VisibilityClipperGlobal.h"

#include "DebugOverlay.h"
unsigned int ReadClock();
int TestInputEvent(int control, int kind, const ControlEvent* event, int modifier);

// One detail level's settings, from the software or the hardware table.
struct EcoDetailLevel {
    int geometryDistance;                     // 3D distance
    int fadeStartDistance;                    // fade start distance
    int modelFlags;                           // model flags
    int billboardRange;                       // billboard range
    int billboardLimit;                       // billboard limit
    int stageLighting;                        // texture-stage lighting
    int gouraudShading;                       // SetRenderStates: D3DSHADE_GOURAUD if set, else FLAT
    int texturePerspective;                   // Render3D: the D3DRENDERSTATE_TEXTUREPERSPECTIVE value on the blade renderer
};

// The ecosystem of the track being raced: the definitions, the placed
// objects and the per-frame draw lists.
class EcoSystem : public GameObject, public GroundFogableObject {
public:
    friend class Vegetation;
    explicit EcoSystem(int flags);
    virtual ~EcoSystem();
    virtual int PrepareGeometry();            // classifies the visible objects
    // Draws the geometry list, then the billboards 120 at a time.
    virtual int Render3D();
    virtual int OnControlPress(ControlEvent* event, InputButtonState* entry);

    // Reads the .est file (or the .esb, through ReadEsb);
    // `path` is rewritten to the .esb name when one exists.
    int ReadEst(char* path, FileStream* stream);
    // Builds the collision objects of a definition.
    void BuildCollisionObjects(VegetationDefinition* definition);
    // Reads a definition's "CollisionObject%i" entries.
    void ReadCollisionObjects(const char* path, int index, VegetationDefinition* definition);
    int WriteEsb(const char* path);              // writes the .esb
    void WriteListing(const char* path);          // writes the .txt listing
    int ReadEsb(const char* path, FileStream* stream);               // reads the .esb
    void SetDetailLevel(int level);    // detail level
    // Creates the ecosystem.
    EcoSystem* Create(RenderTarget* view, TextureMapManager* textures, Terrain* terrain,
                                     LightManager* lights, char* path, FileStream* stream,
                                     int textureFormat, int collisions, int level);
    int PlaceStoredObjects();                 // places the objects read from the .esb
    int PlaceAuthoredObjects();               // places the authored objects
    int GenerateObjects(int seed);            // generates the objects
    void LightingChanged();             // lighting changed
    void SetRenderStates(int format);         // render states for a texture format

    int method;                               // Method: 1 Authored, 2 Auto
    int totalObjects;                         // TotalObjects
    Vegetation* vegetation;                   // the objects
    Vegetation** billboardList;               // objects drawn as billboards
    Vegetation** geometryList;                // objects drawn as geometry
    Terrain* groundTerrain;
    TextureMapManager* textureManager;
    LightManager* lightManager;
    EcoLitVertex* billboardVertices;      // billboard vertices (120 * 6)
    unsigned short* billboardIndices;         // billboard indices (120 * 12)
    VegetationDefinition* definitionTable[256];
    float northAngle;                         // NorthAngle
    char placementBmp[0x80];                  // PlacementBmp
    char probabilityTga[0x80];                // ProbabilityTga
    int placedCount;                          // placed object count
    int billboardFormat;                      // texture format
    Vector3 lightColor;                       // directional light colour
    Vector3 ambientLight;                     // ambient colour
    Vector3 lightDirection;                   // light direction
    unsigned char field_0x588[8];
    FileStream* esbStream;          // the .esb stream
    int esbStreamInArchive;                   // nonzero: esbStream belongs to the archive
    unsigned char field_0x598;
    char vegetationTypeId;                    // the Vegetation type id (TypeRegistry)
    AgeManager* ageManager;
    int billboardCount;                       // billboard count
    int geometryCount;                        // geometry count
    float unitsPerCoordinate;                 // world units per coordinate unit
    float coordinatesPerUnit;                 // coordinate units per world unit
    int billboardCapacity;                    // billboard list capacity
    int geometryCapacity;                     // geometry list capacity
    float depthScale;                         // 65535 / far distance
    float depthUnit;                          // far distance / 65536
    int detailLevel;                          // detail level
};

// The EcoSystem instance: the constructor stores `this` and the destructor
// clears it.
#include "EcoSystemGlobal.h"

// The tabulated bell curve the generator weighs the slope and altitude
// with.
#include "NormalDistribution.h"

// Loads every texture a .esb names ahead of the ecosystem itself.
int PreloadEcosystem(TextureMapManager* textures, char* path, FileStream* stream, int modelFlags);

// Helpers defined in other files.
// A float profile value, `defaultValue` when the key is "NONE" (gameui.cpp).
float ReadIniFloat(const char* section, const char* key, double defaultValue, const char* path);
#include "FilePrintf.h"
BitmapFile* ReadBitmap(const char* path, BitmapFile* into);
void FreeBitmap(BitmapFile* bitmap);
TgaFile* LoadFile(const char* path, TgaFile* into, int resources);
void FreeFile(TgaFile* tga);
int IsFormat4444Or8888(int format);

#endif
