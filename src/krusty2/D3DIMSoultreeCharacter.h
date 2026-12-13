// D3DIMSoultreeCharacter.h
//
// Character, which plays motions on the nodes of a model, and
// D3DIMSoultreeCharacter, whose model is a D3DIM scene model loaded from a .slt
// resource.
#ifndef D3DIM_SOULTREE_CHARACTER_H
#define D3DIM_SOULTREE_CHARACTER_H

#include "core/GameObject.h"

class SoultreeObject;
class ParameterBlock; // reads the sections and keys of a .slt file
struct Motion;          // a motion of the motion manager
struct CharacterPose;   // one node's pose (MotionPose.h)

// A list of pose records: the rest pose, or one frame of a motion.
struct MotionPoseList {
    int frameIndex;                           // the frame's number in its motion
    CharacterPose* poses;
    int count;
};

// One row of the character's node table.
struct NodeNameEntry {
    char name[0x34];          // the node name, upper case
    SoultreeObject* node;     // the scene node this row describes
    int applyTranslation;                     // the motions move the node ('T' in the .VUT file)
    int applyRotation;                        // the motions turn the node (listed in the .VUT file)
};

// A character's motion playback and node tables. The functions that touch the
// model are empty here; D3DIMSoultreeCharacter defines them.
class Character : public virtual GameObject {
public:
    explicit Character(int flags);
    virtual ~Character();

    // Builds the model and its node table.
    virtual void BuildModel();
    // Reads the .slt "General info" keys, builds the model, captures the rest pose,
    // loads the motions and applies the rest pose.
    virtual void LoadFromSlt();
    // Stores every node's current pose in poseList (the rest pose)
    virtual void CaptureRestPose();
    // CaptureMotion's per-frame call: fills the frame's records from the nodes.
    virtual void CaptureFramePoses(MotionPoseList* frame);
    // Apply one pose record to its node: ApplyMirroredPose to the mirror image
    // node, ApplyFullPose whatever the node's applyRotation and applyTranslation
    // (the rest pose). A rowMask skips the records whose mask[nodeIndex] is 0;
    // every caller passes none.
    virtual void ApplyPose(const CharacterPose* pose, const int* rowMask);
    virtual void ApplyMirroredPose(const CharacterPose* pose, const int* rowMask);
    virtual void ApplyFullPose(const CharacterPose* pose, const int* rowMask);
    // Per-frame playback with sub-frame interpolation; time is added to motionTime.
    virtual int AdvanceMotionInterpolated(float time, int mirror, const int* rowMask);
    // Copies another character's motion state, file names, model and rest pose.
    virtual void CopyStateFrom(int other);
    // Clones another character's node model.
    virtual void CopyModelFrom(int other);
    // Formats a "Position/Orientation Data" line per node; the text is not output.
    virtual void DumpNodeTransforms();

    // Sorts a pose list by descending node index.
    void SortPoseList(void* poseList);
    // Sets the render context; the second argument is unused.
    void SetCharacterRenderContext(RenderTarget* renderContext, int unused);
    // Read the .VUT node table and the .MIR mirror pairs.
    void LoadVut();
    void LoadMir();
    void ApplyRestPose();
    // Motion control.
    int LoadMotions();
    void CaptureMotion(Motion* motion);
    void SortMotion(Motion* motion);
    Motion* FindMotion(const char* name, int unused);
    unsigned char FindNode(const char* name);
    void ApplyPoseList(MotionPoseList* list, const int* rowMask);
    void ApplyFullPoseList(MotionPoseList* list, const int* rowMask);
    void SetMotionByName(const char* name);
    void SetMotion(Motion* motion);
    void BlendToMotion(Motion* motion);
    void BlendToMotion(Motion* motion, float time);
    int AdvanceMotion(float dt, int mirror, const int* rowMask);      // per-frame playback; returns the frame number
    void ApplyMotionAtPhase(int motion, float phase);       // poses the character at a phase of one motion
    void ApplyMotionBlendAtPhase(int firstHandle, int secondHandle, float phase, float weight);
    void ApplyFourMotionBlendAtPhase(int aHandle, int bHandle, int cHandle, int dHandle, float phase, float weight, float lean);

    ParameterBlock* sltFile;               // the .slt file while LoadCharacter reads it
    int motionStopped;              // set when a motion that does not loop has ended
    float motionTime;           // the motion clock
    int motionCount;                // "NumberOfMotions"
    Motion* currentMotion;          // the motion playing
    MotionPoseList* currentFrame;   // its current frame
    Motion* blendFromMotion;        // the motion a blend comes from
    MotionPoseList* lastFrame;      // the frame applied last; a blend starts from it
    float lastFrameTime;            // motionTime when lastFrame was applied
    float blendFromTime;            // motionTime when the blend started
    float blendDuration;            // how long the blend takes
    int blendActive;                // a blend is running
    int chr_field_0x38;             // cleared, and copied with the motion state
    char sltPath[0x50];             // the resource name LoadCharacter was given
    char vutFilename[0x50];         // "VUTFilename"
    char mirFilename[0x50];         // "MIRFilename"
    char contentDirectory[0x50];    // "ContentDirectory": the folder of the motion, .VUT and .MIR files
    int keepMotions;                // LoadMotions fills motions only when set
    Motion** motions;               // the motionCount motions, released by the destructor
    int nodeCount;                  // rows in nodeNames
    NodeNameEntry* nodeNames;       // one row per node, indexed by a pose's nodeIndex
    int* mirrorMap;                 // each node's mirror image (ApplyMirroredPose)
    MotionPoseList poseList;        // the rest pose
    int vutLoaded;                  // the .VUT table has been read
};

// The scene's lights and texture context, which the model loaders take.
class LightManager;
struct TextureContext;

// A character whose model is a D3DIM scene model, loaded from a .slt resource.
class D3DIMSoultreeCharacter : public Character {
public:
    D3DIMSoultreeCharacter(int flags);
    virtual ~D3DIMSoultreeCharacter();
    virtual void Disable();
    virtual void Enable();
    // Character's model functions.
    virtual void BuildModel();
    virtual void CaptureRestPose();
    virtual void CaptureFramePoses(MotionPoseList* frame);
    virtual void ApplyPose(const CharacterPose* pose, const int* rowMask);
    virtual void ApplyMirroredPose(const CharacterPose* pose, const int* rowMask);
    virtual void ApplyFullPose(const CharacterPose* pose, const int* rowMask);
    virtual void CopyStateFrom(int other);
    virtual void CopyModelFrom(int other);
    virtual void DumpNodeTransforms();
    // Loads the character from the resource 'path' and returns it as a GameObject,
    // or releases itself and returns 0 when the resource is missing. context and
    // unused go to SetCharacterRenderContext; lights, a copy of textures and
    // useOptions are kept for BuildModel.
    virtual GameObject* LoadCharacter(RenderTarget* context, const char* path, const LightManager* lights,
                                           const TextureContext* textures, int useOptions, int unused);

    // The scene model that BuildModel builds.
    SoultreeObject* modelNode;
    char sltFileName[0x50];          // "SLTFile": the model's file name, in contentDirectory
    // Cleared by the constructor and Disable; nothing reads them.
    //! codegen: one array, not four ints -> D3DIMSOULTREEMOTNCTRL.md#header-shapes
    int d3d_field_0x1f4[4];
    const LightManager* loadLights;     // LoadCharacter's lights, for both of BuildModel's model loads
    TextureContext* loadTextures;       // LoadCharacter's copy of its textures; freed by the destructor
    int loadUseOptions;              // LoadCharacter's useOptions, for the character model
};

#endif
