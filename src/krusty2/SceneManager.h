// SceneManager.h
//
// The track scene and the records its scene file fills: the animations and
// random sets, the static models, textures, lights, environment and fog.
#ifndef SCENE_MANAGER_H
#define SCENE_MANAGER_H

#include <stdio.h>

#include "ContainerList.h"
#include "GameObject.h"
#include "MatrixUtil.h"
#include "Parameterblocks.h"
#include "SoultreeLodSettings.h"
#include "TrackGame.h"

class LightEmitter;
class LightManager;
struct TextureContext;
class ParticleManager;
class TextureMapManager;
class Sound;
class SoundGroup;
struct DS3DBuffer;

// The model of a scene character or car. SetDetailLevel applies the level
// of detail to it, and the loaders set its position and axes.
class D3DIMSoultreeObject;

// What a scene entry holds: a key-framed entry a CollisionCharacter, any
// other entry a CarProcedural.
class CollisionCharacter;
class CarProcedural;

// Element of SceneAnimationTable::entries (an "Animation<n>"
// section). The flags are read and written one bit at a time.
struct SceneAnimation {
    unsigned char inRandomSet : 1;            // cleared for every entry, set for each entry a RandomSet lists
    unsigned char useBlendedKeys : 1;         // the "UseBlendedKeys" parameter
    unsigned char automaticSequence : 1;      // the "AutomaticSequence" parameter; EnableAutomaticSequence sets it
    unsigned char keyFramed : 1;              // key-framed character (else a procedural car)
    unsigned char excludeFromCameraIteration : 1; // the "ExcludeFromCameraIteration" parameter; the race camera's NextCameraTarget skips the entry
    unsigned char animatesWhileHeld : 1;      // Tick still advances the entry while holdAnimations is set; ReadAnimations clears it, BikeRace sets it for the 30SecMan
    unsigned char field_0x01[3];
    CollisionCharacter* character;            // key-framed
    CarProcedural* proceduralObject;          // procedural
    Vector3 position;                     // "Position" (or "Offset")
    int motionFrame;                          // the frame number AdvanceMotion returned (RestartEntry, Tick)
    int motionCount;                      // "NumberOfMotions" (1 for procedural entries)
    void** motions;
    char currentMotion;                   // index into motions
    signed char sequenceLength;           // motionSequence count ("NumberInSequence")
    signed char sequenceIndex;            // index into motionSequence
    unsigned char pad_0x27;               // unused
    char* motionSequence;                 // motion numbers (1-based, "MotionSequence")
    char fileName[0x18];                      // the MCF or SLT file name, at most 20 characters
};

// Element of SceneAnimationTable::randomSets (a "RandomSet<n>"
// section).
struct SceneRandomSet {
    signed char count;                    // "NumberInSequence"
    unsigned char field_0x01[3];
    SceneAnimation* entry;             // SetDetailLevel reads it as an entry
    signed char* animationIndices;        // the a of each "a.m" pair
    signed char* motionIndices;           // the m of each pair
};

// Owned by the scene (animationTable); the destructor frees it with its
// arrays.
struct SceneAnimationTable {
    int entryCount;                           // entry count ("NumberOfAnimations")
    SceneAnimation* entries;
    int randomSetCount;
    SceneRandomSet* randomSets;
};

class ProjectedShadow;

// A "PhysicsObject" model's physics part (ReadStaticModels).
class SoultreePhysicsObject;
class CollisionObject;

// Element of SceneStaticModels::casters: a static model
// ("Model<n>"), also a shadow caster (AttachCasterShadows attaches a
// D3DIMSoultreeShadow to each).
struct SceneStaticModel {
    unsigned char physics : 1;            // has a physics object
    unsigned char useLighting : 1;        // "UseLighting"
    unsigned char field_0x01[3];
    D3DIMSoultreeObject* model;               // the model
    SoultreePhysicsObject* physicsObject;
    CollisionObject* collisionObject;
    char fileName[0x18];                      // the model's file name, at most 20 characters
};

// Owned by the scene (staticModels): the shadow casters.
struct SceneStaticModels {
    int casterCount;                          // caster count
    SceneStaticModel* casters;
};

// The shadow receivers AttachCasterShadows puts on the casters.
#include "D3DIMSoultreeShadow.h"

// What CountTexture counts: a texture record its callers build on the
// stack. Only the name is known.
struct SceneTextureRecord {
    unsigned char field_0x00[0x2c];
    char textureName[0x40];
};

// Element of Scene::sceneLights, filled by ReadLight from the
// "Light<n>" sections. Names follow the section keys.
struct SceneLight {
    LightEmitter* emitter;                    // the emitter Load creates
    int type;                             // "Type" keyword (s_lightTypes: Undefined..AmbientNoise)
    unsigned long color;                  // "ColorRGB"
    Vector3 position;                     // "Position"
    Vector3* effectivePosition;  // ReadLight points it at position, at direction (PlaceLightAtInfinity) or 0
    Vector3 direction;                    // position scaled to 80000 units (at infinity)
    Vector3 look;                         // "LookVector" or towards "TargetPosition"
    Vector3* emitterDirection;  // &look or 0; Load passes it as LightEmitter::Create's direction
    float range;                          // "Range"
    unsigned char showDebugSphere : 1;
    unsigned char atInfinity : 1;         // "PlaceLightAtInfinity"
    unsigned char emitsLight : 1;
    unsigned char castsShadows : 1;
    unsigned char hasLensFlare : 1;
    char layersVisible[5];                // "LensFlareLayersVisible"
    unsigned char field_0x42[2];
    unsigned long lensFlareColor;
    float lensFlareBrightness;
    char lensFlareTexture[0x40];
};

// The scene's environment, filled by ReadEnvironment from the
// "Environment", "TerrainZone<n>" and "ReverbZone<n>" sections. Names
// follow the keys.
struct SceneEnvironment {
    char ecosystemFile[0x104];
    char terrainFile[0x104];
    char cubeFile[0x104];
    char particleTexture[0x40];
    char detailTexture[0x40];
    float terrainWidthScale;
    float terrainBreadthScale;
    float terrainWidth;
    float terrainBreadth;
    float startGateScale;
    float surfaceFriction[8];             // per terrain zone
    float surfaceDrag[8];
    float surfaceTraction[8];
    unsigned char generateDust[8];
    unsigned char generateDirt[8];
    int enviroID[4];                      // per reverb zone
};

// The scene's fog, allocated by ReadFog from the "Fog" section.
struct SceneFog {
    unsigned long color;                  // "ColorRGB", default 0x8080c0
    float visibility;                     // "Visibility", default 1.0
    float haziness;                       // "Haziness", default 0.5
};

// Name/value pair scanned by FindKeyword.
struct SceneKeyword {
    const char* name;
    int value;
};

// The track scene: the models, animations, lights, sounds and environment
// its scene file describes.
class Scene : public GameObject {
public:
    explicit Scene(int flags);
    virtual ~Scene();

    virtual void Enable();
    virtual void OnEnable();
    virtual int Tick(float frameTime);
    virtual int Render3D();
    virtual int OnControlRelease(ControlEvent* event, InputButtonState* entry);
    virtual int OnControlPress(ControlEvent* event, InputButtonState* entry);

    // Stores the owner and settings, adds the sound group child.
    Scene* AttachSceneManager(SceneArchiveFinder* manager, int value, int unused,
                                 char probeMask);
    // The entry object named like `path`'s file name.
    CollisionCharacter* FindEntryByFileName(const char* path, int* index);
    void EnableAutomaticSequence(int index);  // sets entry `index`'s automaticSequence
    void SetDetailLevel(int level);           // applies a level of detail to every model
    void RestartAllEntries(float time);       // restarts every entry at `time`, stopped or not, from its sequence's first motion
    int RestartEntry(int index, float time, int force, int motion);
    // These three read "x,y,z", "r,g,b" and a Y/T/1 flag list from `block`
    // (by default the scene file, parameters).
    int ReadVector(Vector3* out, const char* section, const char* key,
                              const char* def, int useDefault, ParameterBlock* block);
    int ReadColor(unsigned long* out, const char* section, const char* key,
                              const char* def, int unused, ParameterBlock* block);
    int ReadFlags(char* out, int count, const char* section, const char* key,
                              const char* def, int unused, ParameterBlock* block);
    int ReadFog();                        // the "Fog" section
    int OpenResourceFiles();              // opens the "ResourceFiles" archives
    void AttachCasterShadows(ProjectedShadow* shadow, int flags); // shadows for the casters
    void ReadStadium();                   // the "Stadium" section
    // One sound emitter's settings from `section`.
    void ReadSoundSettings(const char* section, char* file, int is3D,
                               DS3DBuffer* params, unsigned long* flags,
                               float* oneShotDistance, float* randomTriggerPercent,
                               int* oneShot, int* force2D);
    // Logging hooks, empty in this build: the readers call them with each
    // value they read.
    void LogParameter(const char* section, const char* key, const char* value);
    void LogParameter(const char* section, const char* key, float value);
    void LogParameter(const char* section, const char* key, int value);
    void LogParameter(const char* section, const char* key, const Vector3* value);
    // Logs a default the reader fell back on. A function of its own, so its
    // calls stay apart from LogParameter's.
    void LogDefaultParameter(const char* section, const char* key, const char* value);
    // Loads the scene: its file, the start and podium positions,
    // the environment, lights, fog, resources, stadium and the rest.
    int Load(RenderTarget* owner, LightManager* lights, ParticleManager* particleManager, TextureMapManager* textureManager, const TextureContext* modelTextures,
                              const char* cubeDirectory, void (*progress)(int), int interval);
    // Reads "StaticModels": a model per "Model<n>", with its
    // physics object, collision points and particle emitters or its
    // collision object, and its sound emitter. `progress` is called every
    // `interval` models.
    int ReadStaticModels(LightManager* lights, ParticleManager* particleManager, TextureMapManager* textureManager, const TextureContext* modelTextures, void (*progress)(int),
                              int interval);
    // Reads "Animations": a key-framed character or a procedural
    // car per "Animation<n>", with its motions and sound emitter, then the
    // "RandomSet<n>" sections.
    int ReadAnimations(LightManager* lights, TextureMapManager* textureManager, const TextureContext* modelTextures, void (*progress)(int),
                              int interval);
    int ReadSounds();                                // reads the "Sounds" section
    int ReadEnvironment(const char* directory, const char* cubeDirectory); // "Environment"
    int ReadLight(int index);             // reads "Light<index + 1>"
    // Logs a reader's error or notice text, or ""; empty in this build too.
    void LogMessage(const char* message);
    int CountObjects(int* count);         // loads the scene file, counts its objects
    int ResolveSltPath(char* path);           // model path -> its SLT file
    // Counts the textures of the scene's models and animations by width
    // (CountModelTextures) and reads the terrain width, whether a cube file
    // is set and the ecosystem file path, without building anything.
    int CountTextures(unsigned long* counts, float* width, int* hasCube, char* ecosystem);

    SceneArchiveFinder* sceneManager; // the owner AttachSceneManager stores
    char sceneName[0x40];                 // "SceneInfo" "SceneName"
    Vector3 defaultStartPosition;             // "SceneInfo" "DefaultStartPosition"
    Vector3 defaultStartDirection;            // "SceneInfo" "DefaultStartDirection"
    unsigned char groundProbeMask;            // AttachSceneManager's probe mask; Vehicle::LoadVehicle zero-extends it into LoadPhysicsModel
    unsigned char field_0x89[3];
    Vector3 podiumPosition;                          // "PodiumPosition"
    Vector3 podiumDirection;                         // "PodiumDirection"
    SceneEnvironment* environment;     // "Environment" section
    int lightCount;                           // light count ("Lights" "NumberOfLights")
    SceneLight* sceneLights;           // "Light<n>" sections
    SceneFog* fog;                     // "Fog" section
    SceneAnimationTable* animationTable;        // "Animations" section
    SceneStaticModels* staticModels;         // "StaticModels" section
    int crowdPresent;                         // "Sounds" "CrowdPresent"
    int auralScape;                       // the AuralScape the sound emitters use
    SoundGroup* soundGroup;
    ContainerList<Sound*> sounds;
    ParameterBlock parameters;     // the scene file
    unsigned char hasStadium : 1;                    // "Stadium" section present
    unsigned char field_0x6a1[3];
    float stadiumTop;                                // Stadium "Top"
    float stadiumBottom;                             // Stadium "Bottom"
    float stadiumScale;                              // Stadium "Scale"
    Vector3 stadiumPosition;                         // Stadium "Position"
    char stadiumFile[0x100];              // Stadium "FileName"
    int visible;                          // Render3D draws only while set; control 5 toggles it
    int holdAnimations;                       // while set, Tick advances only key-framed entries with animatesWhileHeld and skips the random sets; BikeRace sets it on restart and clears it when the race starts
    FILE* logFile;                        // "scnmgr.log"
    char scenePath[0x104];
};


// Registers texture `name` with `manager` (see the definition).
int AddResource(ResourceManager* manager, const char* name, const char* path);
// Counts the textures of the model file `path` into counts[0..3]
// (CountTexture), loading them through `resources`.
int CountModelTextures(const char* path, ResourceManager* resources, unsigned long* counts);
int FindKeyword(int* out, const char* name, const SceneKeyword* table);
// Counts the texture by width (256, 128, 64 or 32) in counts[0..3];
// "PROCEDURAL" textures count as 64.
int CountTexture(SceneTextureRecord* texture, int* counts);

#endif
