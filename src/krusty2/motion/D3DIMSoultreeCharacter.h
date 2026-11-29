// Character and D3DIMSoultreeCharacter -- canonical class shapes for the Soultree
// physics hierarchy (secondary base of SoultreePhysicsCharacter at object offset 540).
//
// Evidence (tier 1 unless noted):
//  * RTTI: Character : virtual GameObject; D3DIMSoultreeCharacter : Character.
//    COL/vtable records (analysis/vtables.json):
//      Character              0x00555318 @0 (11 slots), 0x005552a8 @416 (27, GameObject vbase)
//      D3DIMSoultreeCharacter 0x00551530 @0 (12 slots), 0x005514c0 @532 (27, GameObject vbase)
//  * Character vbase deleting dtor 0x004a68d0 uses the static `lea esi,[ecx-0x1a0]` and
//    is referenced directly from vbase slot 0 (no vtordisp thunk): Character has NO
//    vtordisp, its non-virtual size is 0x1a0 and GameObject sits at 0x1a0 (416).
//    Character overrides only the GameObject destructor.
//  * D3DIMSoultreeCharacter vbase slot 0 is the vtordisp thunk 0x00446670
//    (`sub ecx,[ecx-4]`) -> 0x00446680 (`lea esi,[ecx-0x214]`), and slots 4/5 are vtordisp
//    thunks 0x004466c0 -> 0x00446640 and 0x004466d0 -> 0x00446620 (both plain `ret`).
//    So D3DIM overrides GameObject slots 0, 4 and 5, carries a vtordisp at 0x210 and
//    its non-virtual size is 0x210 (528); GameObject sits at 0x214 (532).
//  * Primary-vtable diff (Character -> D3DIM): D3DIM overrides slots 0, 2..6, 8, 9, 10
//    and introduces slot 11; slots 1 (0x004a6930) and 7 (0x004a70c0) are inherited.
//  * Argument byte counts below come from each implementation's `ret N` (tier 2);
//    types are provisional (int placeholders).  The slot names (docs/NAMING.md wave 17,
//    tier 2 unless noted) are unique in the tree: SoultreePhysicsCharacter inherits from
//    SoultreePhysicsBaseObject and this class, where a shared name with an equal parameter
//    list would silently override both bases and any unqualified call would be ambiguous.
//
// Field naming: offsets are relative to the start of each class, but the member
// names carry a chr_/d3d_ prefix because SoultreePhysicsCharacter inherits from both
// SoultreePhysicsBaseObject and this class, and identical field_0xNN names (e.g.
// for the +0x1a0 fields both classes have) would make unqualified lookups ambiguous.
#ifndef SOULTREE_D3DIM_SOULTREE_CHARACTER_H
#define SOULTREE_D3DIM_SOULTREE_CHARACTER_H

#include "../core/GameObject.h"

class SoultreeObject;
class ParameterBlock; // shared 0x5c4-byte section/key reader
struct Motion;          // 0xcc-byte motion record of the MotionManager (src/krusty2/motion/Motnctrl.cpp)
struct CharacterPose;   // 0x2c-byte pose record; defined by users that need the layout (src/krusty2/motion/MotionPose.h)

// {int, records, count} list of pose records: Character's rest pose list (+0x190) and each frame of a
// Motion (0xc-byte elements of Motion::frames).  frameIndex is the frame number in motion frames
// (the advance helpers 0x004a56d0/0x004a5750 read it).  Names tier 3.
struct MotionPoseList {
    int frameIndex;                           // +0x0  the frame's index in Motion::frames (LoadMot 0x004a5c30 stores i); AdvanceLooping/AdvanceClamped step from it and AdvanceMotion 0x004a6bb0 returns it
    CharacterPose* poses;        // +0x04 array of 0x2c-byte records
    int count;                   // +0x08 element count
};

// One 0x40-byte row of Character's per-node name table (written by FillNodeNames 0x00445460; names tier 3).
struct NodeNameEntry {
    char name[0x34];          // +0x00 upper-cased copy of the node name, at most 0x31 chars
    SoultreeObject* node;     // +0x34 the scene node this row describes
    int applyTranslation;                     // +0x38  LoadVut clears it, then sets it for a 'T' flag after the node name; D3DIM slots 4/5 write the node position only when it is set
    int applyRotation;                        // +0x3C  FillNodeNames clears it and LoadVut sets it for each listed node; D3DIM slots 4/5 write the node axes only when it is set
};

class Character : public virtual GameObject {
public:
    // ctor 0x004455b0's callee 0x004a6780 takes (a, most-derived flag): one source argument plus
    // the hidden flag (tier 2, from the D3DIM ctor's pushes). The argument's role is tier 3.
    explicit Character(int flags);
    virtual ~Character();                       // core 0x004a69d0, deleting 0x004a68d0
    // --- vtable 0x00555318 (offset 0), slots 0..10, all introduced here ---
    // slot 0: builds the node model (D3DIM loads "Base Character Frame" and the character model)
    virtual void BuildModel();         // 0x00464e90 (ret; shared empty stub)
    // slot 1: reads the .slt "General info" keys, then slot 0, slot 2, LoadMotions, ApplyRestPose
    virtual void LoadFromSlt();         // 0x004a6930
    // slot 2: stores every node's current pose in poseList (the rest pose)
    virtual void CaptureRestPose();         // 0x00464e90 (ret)
    // slot 3: CaptureMotion's per-frame call; D3DIM overwrites the frame's records with the live node poses
    virtual void CaptureFramePoses(MotionPoseList* frame); // 0x00464e80 (ret 4; shared empty stub)
    // slots 4/5/6: apply one pose record to its node (5 mirrored through mirrorMap; 6 ignores the
    // per-row applyRotation/applyTranslation enables and is the rest-pose path).  A nonzero
    // rowMask skips the records whose mask[nodeIndex] is 0; every retail caller passes 0.
    virtual void ApplyPose(const CharacterPose* pose, const int* rowMask);   // 0x004a6ba0 (ret 8; shared by 4..6)
    virtual void ApplyMirroredPose(const CharacterPose* pose, const int* rowMask);   // 0x004a6ba0
    virtual void ApplyFullPose(const CharacterPose* pose, const int* rowMask);   // 0x004a6ba0
    // slot 7: per-frame playback with sub-frame interpolation (time added to motionTime, +0x10)
    virtual int AdvanceMotionInterpolated(float time, int mirror, const int* rowMask);  // 0x004a70c0 (ret 0xc): fld of the first argument, added to +0x10
    // slot 8: copies another character's motion state, names and rest pose (calls slot 9)
    virtual void CopyStateFrom(int other); // 0x004a98b0 (ret 4)
    // slot 9: D3DIM clones the other character's node model
    virtual void CopyModelFrom(int other); // 0x00464e80 (ret 4)
    // slot 10: D3DIM formats a "Position/Orientation Data" line per node (output stripped)
    virtual void DumpNodeTransforms();        // 0x00464e90 (ret)

    // Non-virtual helpers.  Owner class is tier 3 (address proximity to Character's
    // code at 0x004a6930..0x004a98b0; the callers pass the 0x21c subobject pointer,
    // which is both the Character and the D3DIMSoultreeCharacter start).
    // 0x004a6b10, thiscall, ret 4: takes a pointer to {int, elements, count} and qsorts (0x534426)
    // the 0x2c-byte records (tier 1 decode); D3DIM slot 2 passes the address of its pose list.
    void SortPoseList(void* poseList);
    // 0x004a6910, thiscall, ret 8: calls GameObject slot 8's body (0x004692f0, stores its argument in
    // renderContext) with the first argument; the second argument is unused (tier 1 decode).
    void SetCharacterRenderContext(int renderContext, int unused);  // name tier 2 (decoded body)
    // 0x004a62d0 and 0x004a6500, thiscall, no arguments (plain ret). Both reference Motnctrl.cpp's
    // __FILE__ (0x0056e034) with debug new (lines 0x26b, 0x29d) and use the name strings at +0x8c / +0xdc /
    // +0x12c, so they belong to a different TU than D3DIMSoultreeMotnctrl.cpp (tier 1 decode).
    void LoadVut();
    void LoadMir();
    void ApplyRestPose();                               // ret
    // Motion control (src/krusty2/motion/Motnctrl.cpp; names tier 3, ABI from each body's ret N).
    int LoadMotions();                                      // 0x004a66c0
    void CaptureMotion(Motion* motion);                     // 0x004a6a60, ret 4
    void SortMotion(Motion* motion);                        // 0x004a6ab0, ret 4
    Motion* FindMotion(const char* name, int unused);            // 0x004a6b30, ret 8
    unsigned char FindNode(const char* name);               // 0x004a6b50, ret 4
    void ApplyPoseList(MotionPoseList* list, const int* rowMask);  // 0x004a8a80, ret 8
    void ApplyFullPoseList(MotionPoseList* list, const int* rowMask);  // 0x004a8ac0, ret 8
    void SetMotionByName(const char* name);                 // 0x004a8b10, ret 4
    void SetMotion(Motion* motion);                         // 0x004a8b40, ret 4
    void BlendToMotion(Motion* motion);                     // 0x004a8b60, ret 4
    void BlendToMotion(Motion* motion, float time);         // 0x004a8b80, ret 8
    int AdvanceMotion(float dt, int mirror, const int* rowMask);      // 0x004a6bb0, ret 0xc: per-frame playback, returns the frame number
    void ApplyMotionAtPhase(int motion, float phase);       // 0x004a8bf0, ret 8: current motion and frame at phase (docs/NAMING.md)
    void ApplyMotionBlendAtPhase(int firstHandle, int secondHandle, float phase, float weight); // 0x004a8c50, ret 0x10
    void ApplyFourMotionBlendAtPhase(int aHandle, int bHandle, int cHandle, int dHandle, float phase, float weight, float lean); // 0x004a9050, ret 0x1c (KrustyBike slot 102)

    // vfptr +0, vbptr +4 (compiler generated); Character's own data up to 0x1a0.
    // Offsets are tier 1 (ctor 0x004a6780 stores, slot 8 0x004a98b0 copies, Motnctrl.cpp users);
    // names are tier 3.  See src/krusty2/motion/Motnctrl.cpp.
    ParameterBlock* sltFile;               // +0x008 set by D3DIM slot 11 around the slot 1 call; slot 1 reads the "General info" keys through it
    int motionStopped;              // +0x00c ctor 1; AdvanceMotion sets it when a non-looping motion ends (and then returns 0); SetMotion (0x004a8b40) clears it
    float motionTime;           // +0x010 the motion clock (src/krusty2/vehicle reads it under this name): AdvanceMotion adds dt and steps the frames by it; slot 7 adds its time argument; copied to blendFromTime by BlendToMotion (0x004a8b80)
    int motionCount;                // +0x014 "NumberOfMotions" (slot 1); loop bound of LoadMotions and the dtor
    Motion* currentMotion;          // +0x018 SetMotion stores the motion; cleared by LoadMotions and the dtor
    MotionPoseList* currentFrame;   // +0x01c SetMotion stores the motion's first frame; cleared by the dtor
    Motion* blendFromMotion;        // +0x020 BlendToMotion saves currentMotion here before switching
    MotionPoseList* lastFrame;      // +0x024 AdvanceMotion (0x004a6bb0): the frame applied last; a blend interpolates from it
    float lastFrameTime;            // +0x028 AdvanceMotion: motionTime when lastFrame was applied; not copied by slot 8
    float blendFromTime;            // +0x02c BlendToMotion: motionTime at the switch
    float blendDuration;            // +0x030 BlendToMotion: the transition time argument
    int blendActive;                // +0x034 BlendToMotion sets 1; SetMotion clears it
    int chr_field_0x38;             // +0x038 ctor 0; copied by slot 8
    char sltPath[0x50];             // +0x03c D3DIM slot 11 copies the resource name (at most 0x4f chars)
    char vutFilename[0x50];         // +0x08c "VUTFilename" (slot 1); read by LoadVUT (0x004a62d0)
    char mirFilename[0x50];         // +0x0dc "MIRFilename" (slot 1); read by LoadMIR (0x004a6500)
    char contentDirectory[0x50];    // +0x12c "ContentDirectory" (slot 1); path prefix of the motion and VUT/MIR files
    int keepMotions;                // +0x17c ctor 1; LoadMotions allocates and fills motions only when set
    Motion** motions;               // +0x180 motionCount entries (LoadMotions line 0x2d2); released by the dtor
    int nodeCount;                  // +0x184 rows in nodeNames; slot 10 loops to it, slot 2 sizes the pose array from it
    NodeNameEntry* nodeNames;       // +0x188 FillNodeNames table; index = pose nodeIndex (slots 2..6, 10)
    int* mirrorMap;                 // +0x18c slot 5 maps a pose's node index through it
    MotionPoseList poseList;        // +0x190 rest pose list: slot 2 allocates poses (line 0x12d) and sorts it via 0x004a6b10;
                                    // slot 8 copies it by value; 0x004a8b00 applies it through slot 6
    int vutLoaded;                  // +0x19c tested by LoadVUT; slot 8 sets 1
};

// The loaders take the scene's LightManager (D3DIMSoultreeCharacter slot 11, D3DIMSoultreeObject
// slot 9); both slot 40 loaders and Bike::LoadBike turn lighting on for the model
// (SetUseLighting(1)) when it is enabled (`test byte [p+0x25],1`, GameObject::isEnabled), and
// their texture context (TextureLoader.h).
class LightManager;
struct TextureContext;

class D3DIMSoultreeCharacter : public Character {
public:
    // ctor 0x004455b0 takes one argument plus the hidden most-derived flag (callers push
    // `a, 1` or `a, 0` before the call, e.g. 0x00418b52, 0x00503cec).  Type is tier 3.
    D3DIMSoultreeCharacter(int flags);
    virtual ~D3DIMSoultreeCharacter();          // core 0x004459a0, deleting 0x00446680
    virtual void Disable();                     // 0x00446640 via vtordisp thunk 0x004466c0
    virtual void Enable();                      // 0x00446620 via vtordisp thunk 0x004466d0
    // --- vtable 0x00551530 (offset 0): overrides of Character slots ---
    virtual void BuildModel();         // 0x00445a70
    virtual void CaptureRestPose();         // 0x00445fc0
    virtual void CaptureFramePoses(MotionPoseList* frame); // 0x00446110
    virtual void ApplyPose(const CharacterPose* pose, const int* rowMask);   // 0x00446210
    virtual void ApplyMirroredPose(const CharacterPose* pose, const int* rowMask);   // 0x00446300
    virtual void ApplyFullPose(const CharacterPose* pose, const int* rowMask);   // 0x00446480
    virtual void CopyStateFrom(int other); // 0x00445e70
    virtual void CopyModelFrom(int other); // 0x00445ec0
    virtual void DumpNodeTransforms();        // 0x00446520
    // --- slot 11, introduced here ---
    // path/lights types follow SoultreePhysicsCharacter slot 40, which passes its name string and
    // light manager here (tier 2).  context and unused go to SetCharacterRenderContext; lights is
    // kept in loadLights (+0x204), a copy of the textures (when given) in
    // loadTextures (+0x208) and useOptions in loadUseOptions (+0x20c) (tier 1 decode).
    // Returns the GameObject subobject (this converted to GameObject*) on success, 0 when the
    // resource could not be found and the object released itself (tier 1 decode of 0x00445680).
    virtual GameObject* LoadCharacter(int context, const char* path, const LightManager* lights,
                                           const TextureContext* textures, int useOptions, int unused); // 0x00445680 (ret 0x18)

    // D3DIM's own data 0x1a0..0x210 (then vtordisp at 0x210, GameObject at 0x214).
    // modelNode is the pointer that SoultreePhysicsCharacter code reads at the
    // absolute offset 0x3bc (0x21c + 0x1a0); its type is shared with
    // SoultreePhysicsBaseObject::sceneNode in the collision area (tier 3).
    SoultreeObject* modelNode;
    char sltFileName[0x50];          // +0x1a4 slot 11 reads "SLTFile" (General info) into it; BuildModel appends it to contentDirectory; Scene 0x004eaec0 compares it up to its '.'
    // +0x1f4: four dwords the constructor and Disable (slot 4) zero in order; no
    // reader found. One array rather than four ints: both spellings fit the
    // code, and only this one keeps SceneManager.cpp's ReadLight (0x004eb570)
    // exact (VC6's declaration-count tie-break).
    int d3d_field_0x1f4[4];
    const LightManager* loadLights;     // +0x204 slot 11's lights; BuildModel passes them to both model loads
    TextureContext* loadTextures;       // +0x208 slot 11's copy of its textures (DebugMalloc line 0x64); freed by the destructor
    int loadUseOptions;              // +0x20c slot 11's useOptions; BuildModel's second model load gets it
};

#endif
