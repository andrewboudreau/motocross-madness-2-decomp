// Motnctrl.cpp -- reconstruction of D:\aardvark\VC\krusty2\Motnctrl.cpp (motion control: the global
// motion manager, the .VUE/.MOT motion loaders and Character's motion playback).
//
// The retail __FILE__ string 'D:\aardvark\VC\krusty2\Motnctrl.cpp' is at 0x0056e034; its xrefs run
// from 0x004a5659 (the manager initialiser, line 9) to 0x004a9a87 (FreeMotion, line 0x5a7) with the
// line numbers rising with the address.  Character's shape comes from
// src/krusty2/motion/D3DIMSoultreeCharacter.h, which is included, not redeclared.  See
// src/krusty2/motion/README.md for the evidence summary.
//
// The unit is 0x004a5630..0x004a9a9f: the manager initialiser (.CRT$XCU 192, line 9) first, the
// Math3D.h vector set (.CRT$XCU 188-191, 0x004a8940..0x004a8a7b, globals 0x00685120..0x00685158)
// mid-file and FreeMotion (line 0x5a7) last.  Functions are in retail order and strict exact
// with all relocations resolved (Motnctrl.bindings.json) unless marked `Not exact`: the text
// .VUE loader 0x004a5e40, slot 7 0x004a70c0 and its helper RotatePose 0x004a7dc0 (moved in from
// their sample).  Slot 7's other helper PoseRotation 0x004a7fd0, the out-of-line ClampFloat
// 0x004a8440 and the CharacterPose constructor 0x004a8930 (the implicit inline constructor, which
// VC6 emits out of line where pose temporaries lose the inline budget; 15 retail calls, all in
// this unit) are exact.
// The three phase samplers 0x004a8bf0 (exact), 0x004a8c50 and 0x004a9050 (not exact) moved in
// from samples/physics/motion in retail order; they round with the inline-asm fistp helper.
#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#include "core/DebugAlloc.h"
#include <math.h>
#include "math/Math3D.h"
#include "motion/D3DIMSoultreeCharacter.h"
#include "motion/MotionPose.h"   // Math3D.h: the four per-TU Vec3 initialisers (.CRT$XCU 188-191)
#include "motion/Motnctrl.h"
#include "math/FloatToIntFistp.h"

extern "C" char* _strupr(char*);   // 0x00535d3d

// owner: Motnctrl.cpp (__FILE__ 0x56e034)
// $E initialiser at 0x004a5640 (jmp thunk 0x004a5630): line 9, result stored at 0x0068512c.
MotionManager* g_pMotionManager = new(__FILE__, 9) MotionManager();

// owner: bracket only (qsort callback of 0x004a6b10)
// 0x004a56b0: orders pose records by descending node index.
int ComparePoses(const void* a, const void* b)
{
    const CharacterPose* pa = (const CharacterPose*)a;
    const CharacterPose* pb = (const CharacterPose*)b;
    if (pa->nodeIndex > pb->nodeIndex)
        return -1;
    return pa->nodeIndex < pb->nodeIndex;
}

// owner: bracket only (between the manager initialiser and the manager methods)
// 0x004a56d0: advances a looping motion's frame cursor by the whole frames in *time and keeps the
// remainder in *time.  Returns 0 when the cursor wrapped past the last frame.
int AdvanceLooping(Motion* motion, MotionPoseList** cursor, float* time)
{
    int frame = (*cursor)->frameIndex;
    int next = frame + (int)(motion->fps * *time);
    *time -= (next - frame) * motion->frameTime;
    if (next >= motion->frameCount) {
        do
            next -= motion->frameCount;
        while (next >= motion->frameCount);
        *cursor = &motion->frames[next];
        return 0;
    }
    *cursor = &motion->frames[next];
    return 1;
}

// owner: bracket only
// 0x004a5750: non-looping variant; also returns the two frames to blend and the blend weight.
// At the end of the motion it stops on the last frame (weight 1) and returns 0.
int AdvanceClamped(Motion* motion, MotionPoseList** cursor, MotionPoseList** from, MotionPoseList** to,
                   float* time, float* weight)
{
    int frame = (*cursor)->frameIndex;
    int next = frame + (int)(motion->fps * *time);
    if (next >= motion->frameCount - 1) {
        *time -= (motion->frameCount - frame - 1) * motion->frameTime;
        *from = &motion->frames[motion->frameCount - 2];
        *cursor = *to = &motion->frames[motion->frameCount - 1];
        *weight = 1.0f;
        return 0;
    }
    *time -= (next - frame) * motion->frameTime;
    *from = &motion->frames[next];
    *to = &motion->frames[next + 1];
    *weight = *time / motion->frameTime;
    *cursor = *from;
    return 1;
}

// owner: Motnctrl.cpp (__FILE__ 0x56e034): the class's Release/Load reference it
// 0x004a5840
MotionManager::MotionManager()
{
    count = 0;
    motions = 0;
    totalBytes = 0;
    field_0x08 = 0;
    field_0x0c = 0;
    keepLoaded = 0;
}

// owner: Motnctrl.cpp (__FILE__ 0x56e034, line 0x12a)
// 0x004a5860: drops one reference; the last one frees the motion and removes it from the table.
void MotionManager::Release(Motion* motion)
{
    int index = 0;
    for (int i = 0; i < count; i++) {
        if (motions[i] == motion)
            index = i;
    }
    if (--motion->refCount > 0)
        return;
    if (keepLoaded)
        return;
    FreeMotion(motion);
    motions[index] = 0;
    for (int j = index; j < count - 1; j++)
        motions[j] = motions[j + 1];
    count--;
    motions = (Motion**)DebugRealloc(motions, count * 4, __FILE__, 0x12a);
}

// owner: Motnctrl.cpp (__FILE__ 0x56e034, lines 0x159, 0x18c, 0x18e)
// 0x004a5900: returns the motion described by the character's .slt section 'section', loading it
// (.VUE or .MOT) when no motion of that name is cached.
Motion* MotionManager::Load(Character* character, const char* section)
{
    char drive[4];
    char path[0x104];
    char name[0x104];
    char ext[0x100];
    char fileName[0x104];
    char fname[0x100];
    char dir[0x100];
    character->sltFile->SelectSection(section);
    character->sltFile->GetString("Name", "NONE", name, -1);
    Motion* found = Find(name, 0);
    if (found)
        return found;
    Motion* motion = new(__FILE__, 0x159) Motion;
    motion->captured = 0;
    motion->sorted = 0;
    motion->refCount = 0;
    totalBytes += sizeof(Motion);
    int len = strlen(name);
    int copyLength = len > 0x50 ? 0x50 : len;
    strncpy(motion->name, name, copyLength);
    motion->name[copyLength] = 0;
    character->sltFile->GetString("VUE", "NONE", fileName, -1);
    len = strlen(fileName);
    copyLength = len > 0x50 ? 0x50 : len;
    strncpy(motion->fileName, fileName, copyLength);
    motion->fileName[copyLength] = 0;
    strcpy(path, "");
    strcat(path, character->contentDirectory);
    strcat(path, motion->fileName);
    character->sltFile->GetInt("FrameCount", 0, &motion->frameCount);
    character->sltFile->GetInt("Looping", 0, &motion->looping);
    character->sltFile->GetInt("FPS", 15, &motion->fps);
    motion->frameTime = 1.0f / motion->fps;
    if (!character->sltFile->GetFloat("TransitionTime", 0.0f, &motion->transitionTime)) {
        motion->transitionTime = (float)motion->frameCount / motion->fps * 0.25f;
        if (motion->transitionTime > 0.5f)
            motion->transitionTime = 0.5f;
    }
    motion->frames = 0;
    _splitpath(path, drive, dir, fname, ext);
    int ok;
    if (_stricmp(ext, ".VUE") == 0)
        ok = LoadVue(character, path, motion);
    else if (_stricmp(ext, ".MOT") == 0)
        ok = LoadMot(character, path, motion);
    else
        ok = 0;
    if (ok) {
        if (motions)
            motions = (Motion**)DebugRealloc(motions, (count + 1) * 4, __FILE__, 0x18c);
        else
            motions = (Motion**)DebugMalloc((count + 1) * 4, __FILE__, 0x18e);
        motions[count] = motion;
        count++;
        return motions[count - 1];
    }
    delete motion;
    return 0;
}

// owner: Motnctrl.cpp (__FILE__ 0x56e034, lines 0x19e, 0x1b2, 0x1b6)
// 0x004a5c30: binary .MOT file: frame count, poses per frame, then per pose a node index byte and
// the two axes and the position (0x24 bytes).
int MotionManager::LoadMot(Character* character, const char* path, Motion* motion)
{
    FileStream* file = new(__FILE__, 0x19e) FileStream(g_ResourceManager);
    if (!file->Open(path, "rb", 0)) {
        char message[0x80];
        sprintf(message, "Unable to open %s\n", path);
        return 0;
    }
    int frameCount;
    motion->sorted = 1;
    motion->captured = 1;
    file->Read(&frameCount, 4, 1);
    file->Read(&motion->posesPerFrame, 4, 1);
    if (frameCount < motion->frameCount)
        motion->frameCount = frameCount;
    motion->frames = (MotionPoseList*)DebugMalloc(motion->frameCount * sizeof(MotionPoseList), __FILE__, 0x1b2);
    for (int i = 0; i < motion->frameCount; i++) {
        MotionPoseList* frame = &motion->frames[i];
        frame->poses = (CharacterPose*)DebugMalloc(motion->posesPerFrame * sizeof(CharacterPose), __FILE__, 0x1b6);
        frame->frameIndex = i;
        frame->count = motion->posesPerFrame;
        for (int j = 0; j < motion->posesPerFrame; j++) {
            CharacterPose* pose = &frame->poses[j];
            file->Read(pose, 1, 1);
            file->Read(&pose->axisZ, 0x24, 1);
            pose->hasPose = 1;
        }
    }
    delete file;
    return 1;
}
// owner: Motnctrl.cpp (__FILE__ 0x56e034, lines 0x1c9, 0x1ec, 0x1f9, 0x22a)
// 0x004a5e40: text .VUE file.  A first pass counts the TRANSFORM lines of the first frame (and those
// naming a node of this character); the second pass reads one frame per line group, swapping y and z.
// Not exact (505/1090): retail keeps the file in ebx and poses (sharing the zero constant) in ebp, the
// candidate swaps ebx/ebp and esi/edi.  poses initialised first and the frame index stored before the
// count move it from 498; declaration/assignment orders do not change the permutation (targets.json).
int MotionManager::LoadVue(Character* character, const char* path, Motion* motion)
{
    char line[0x100];
    FileStream* file = new(__FILE__, 0x1c9) FileStream(g_ResourceManager);
    if (!file->Open(path, "r", 0)) {
        char message[0x80];
        sprintf(message, "Unable to open %s\n", path);
        return 0;
    }
    int poses = 0;
    int transforms = 0;
    int frame = 0;
    while (file->ReadLine(line, 0xff)) {
        if (frame > 1)
            break;
        _strupr(line);
        char* token = strtok(line, " ");
        if (_stricmp(token, "FRAME") == 0) {
            frame++;
        } else if (_stricmp(token, "TRANSFORM") == 0) {
            transforms++;
            if (character->FindNode(strtok(0, " \"")) != 0xff)
                poses++;
        }
    }
    motion->sorted = 0;
    motion->captured = 0;
    motion->frames = (MotionPoseList*)DebugMalloc(motion->frameCount * sizeof(MotionPoseList), __FILE__, 0x1ec);
    motion->posesPerFrame = poses;
    frame = 0;
    file->Seek(file->sliceOffset, 0, 1);
    while (file->ReadLine(line, 0xff) && frame < motion->frameCount) {
        _strupr(line);
        strtok(line, " ");
        MotionPoseList* list = &motion->frames[frame];
        list->poses = (CharacterPose*)DebugMalloc(poses * sizeof(CharacterPose), __FILE__, 0x1f9);
        list->frameIndex = frame;
        list->count = poses;
        int kept = 0;
        for (int transform = 0; transform < transforms; transform++) {
            file->ReadLine(line, 0xff);
            strtok(line, " ");
            int node = character->FindNode(strtok(0, " \""));
            if (node != 0xff) {
                list->poses[kept].nodeIndex = node;
                list->poses[kept].hasPose = 0;
                strtok(0, " ");
                strtok(0, " ");
                strtok(0, " ");
                list->poses[kept].axisZ.x = atof(strtok(0, " "));
                list->poses[kept].axisZ.z = atof(strtok(0, " "));
                list->poses[kept].axisZ.y = atof(strtok(0, " "));
                list->poses[kept].axisY.x = atof(strtok(0, " "));
                list->poses[kept].axisY.z = atof(strtok(0, " "));
                list->poses[kept].axisY.y = atof(strtok(0, " "));
                list->poses[kept].position.x = atof(strtok(0, " "));
                list->poses[kept].position.z = atof(strtok(0, " "));
                list->poses[kept].position.y = atof(strtok(0, " "));
                kept++;
            }
        }
        frame++;
    }
    delete file;
    if (frame < motion->frameCount) {
        motion->frameCount = frame;
        motion->frames = (MotionPoseList*)DebugRealloc(motion->frames, frame * sizeof(MotionPoseList), __FILE__, 0x22a);
    }
    return 1;
}

// owner: bracket only (MotionManager method between Motnctrl.cpp xrefs)
// 0x004a6290: case-insensitive name lookup; the second argument is unused.
Motion* MotionManager::Find(const char* name, int unused)
{
    for (int i = 0; i < count; i++) {
        if (_stricmp(motions[i]->name, name) == 0)
            return motions[i];
    }
    return 0;
}

// owner: Motnctrl.cpp (__FILE__ 0x56e034, line 0x26b)
// 0x004a62d0 (LoadVUT, tier 3): reads the .VUT node table once: per line a node name, its display
// name and an optional flag ('T' enables the position).
void Character::LoadVut()
{
    char line[0x100];
    if (vutLoaded)
        return;
    FileStream* file = new(__FILE__, 0x26b) FileStream(g_ResourceManager);
    int len = strlen(contentDirectory);
    int copyLength = len > 0xff ? 0xff : len;
    strncpy(line, contentDirectory, copyLength);
    line[copyLength] = 0;
    strcat(line, vutFilename);
    if (!file->Open(line, "r", 0))
        return;
    while (file->ReadLine(line, 0xff)) {
        _strupr(line);
        int node = FindNode(strtok(line, "=,"));
        if (node != 0xff) {
            char* name = strtok(0, "=, \n");
            int nameLen = strlen(name);
            int count = nameLen > 0x31 ? 0x31 : nameLen;
            strncpy(nodeNames[node].name, name, count);
            nodeNames[node].name[count] = 0;
            nodeNames[node].applyTranslation = 0;
            nodeNames[node].applyRotation = 1;
            char* flag = strtok(0, "=, \n");
            if (flag) {
                _strupr(flag);
                if (*flag == 'T')
                    nodeNames[node].applyTranslation = 1;
            }
        }
    }
    delete file;
    vutLoaded = 1;
}

// owner: Motnctrl.cpp (__FILE__ 0x56e034, lines 0x29d, 0x2ab)
// 0x004a6500 (LoadMIR, tier 3): reads the .MIR file of node pairs into the symmetric mirror map.
void Character::LoadMir()
{
    char line[0x100];
    FileStream* file = new(__FILE__, 0x29d) FileStream(g_ResourceManager);
    int len = strlen(contentDirectory);
    int copyLength = len > 0xff ? 0xff : len;
    strncpy(line, contentDirectory, copyLength);
    line[copyLength] = 0;
    strcat(line, mirFilename);
    if (!file->Open(line, "r", 0)) {
        delete file;
        return;
    }
    mirrorMap = (int*)operator new(nodeCount << 2, __FILE__, 0x2ab);
    while (file->ReadLine(line, 0xff)) {
        _strupr(line);
        int node = FindNode(strtok(line, "=,"));
        int mirror = FindNode(strtok(0, "=, \n"));
        mirrorMap[node] = mirror;
        mirrorMap[mirror] = node;
    }
    delete file;
}

// owner: Motnctrl.cpp (__FILE__ 0x56e034, line 0x2d2)
// 0x004a66c0: loads the .slt sections "MOTION 1".."MOTION n" through the manager.
int Character::LoadMotions()
{
    char section[0x50];
    currentMotion = 0;
    if (motionCount == 0)
        return 0;
    if (keepMotions)
        motions = (Motion**)DebugMalloc(motionCount * 4, __FILE__, 0x2d2);
    for (int i = 0; i < motionCount; i++) {
        sprintf(section, "MOTION %i", i + 1);
        Motion* motion = g_pMotionManager->Load(this, section);
        if (motion) {
            motion->refCount++;
            if (keepMotions)
                motions[i] = motion;
            SortMotion(motion);
            CaptureMotion(motion);
        }
    }
    return 1;
}

// owner: bracket only (Character method contiguous with its Motnctrl.cpp methods)
// 0x004a6780 (ret 8: the argument plus the hidden most-derived flag).
Character::Character(int flags)
    : GameObject(flags)
{
    motionStopped = 1;
    motionCount = 0;
    currentMotion = 0;
    currentFrame = 0;
    motionTime = 0.0f;
    blendFromMotion = 0;
    lastFrameTime = 0.0f;
    lastFrame = 0;
    blendFromTime = 0.0f;
    blendActive = 0;
    strcpy(sltPath, "");
    strcpy(vutFilename, "");
    strcpy(mirFilename, "");
    strcpy(contentDirectory, "");
    poseList.poses = 0;
    poseList.frameIndex = 0;
    lastFrame = 0;
    vutLoaded = 0;
    motions = 0;
    blendDuration = 0.0f;
    chr_field_0x38 = 0;
    mirrorMap = 0;
    keepMotions = 1;
}

// owner: bracket only
// 0x004a6910: GameObject slot 8's body on the virtual base; the second argument is unused.
void Character::SetCharacterRenderContext(int renderContext, int unused)
{
    GameObject::SetRenderContext((void*)renderContext);
}

// owner: bracket only (Character slot 1, contiguous with the Motnctrl.cpp methods)
// slot 1 (0x004a6930): reads the "General info" keys, builds the node tables and loads the motions.
void Character::LoadFromSlt()
{
    sltFile->SelectSection("General info");
    sltFile->GetString("ContentDirectory", "", contentDirectory, -1);
    sltFile->GetString("VUTFilename", "\\", vutFilename, -1);
    sltFile->GetString("MIRFilename", "\\", mirFilename, -1);
    sltFile->GetInt("NumberOfMotions", 0, &motionCount);
    BuildModel();
    CaptureRestPose();
    LoadMotions();
    ApplyRestPose();
}

// owner: Motnctrl.cpp (__FILE__ 0x56e034, lines 0x337, 0x343)
// Destructor core 0x004a69d0 (retail passes the GameObject virtual base as 'this').
Character::~Character()
{
    currentMotion = 0;
    currentFrame = 0;
    if (poseList.poses)
        DebugFree(poseList.poses, __FILE__, 0x337);
    if (motions) {
        for (int i = 0; i < motionCount; i++)
            g_pMotionManager->Release(motions[i]);
        DebugFree(motions, __FILE__, 0x343);
    }
}

// owner: bracket only
// 0x004a6a60: stores the current node pose of every frame of 'motion' (slot 3 per frame).
void Character::CaptureMotion(Motion* motion)
{
    ApplyRestPose();
    motion->captured = 1;
    for (int i = 0; i < motion->frameCount; i++)
        CaptureFramePoses(&motion->frames[i]);
}

// owner: bracket only
// 0x004a6ab0: sorts the pose records of every frame of 'motion'.
void Character::SortMotion(Motion* motion)
{
    for (int i = 0; i < motion->frameCount; i++)
        SortPoseList(&motion->frames[i]);
    motion->sorted = 1;
}

// owner: bracket only
// 0x004a6b10: sorts a pose list by descending node index.
void Character::SortPoseList(void* poseList)
{
    MotionPoseList* list = (MotionPoseList*)poseList;
    qsort(list->poses, list->count, sizeof(CharacterPose), ComparePoses);
}

// owner: bracket only
// 0x004a6b30: looks a motion up by name in the global manager.
Motion* Character::FindMotion(const char* name, int unused)
{
    return g_pMotionManager->Find(name, unused);
}

// owner: bracket only
// 0x004a6b50: row of the node called 'name' (case-insensitive), 0xff when there is none.
unsigned char Character::FindNode(const char* name)
{
    for (int i = 0; i != nodeCount; i++) {
        if (_stricmp(nodeNames[i].name, name) == 0)
            return (unsigned char)i;
    }
    return 0xff;
}

// owner: bracket only
// slots 4, 5 and 6 (0x004a6ba0, one body after identical-COMDAT folding): empty in Character.
void Character::ApplyPose(const CharacterPose* pose, const int* rowMask)
{
}

void Character::ApplyMirroredPose(const CharacterPose* pose, const int* rowMask)
{
}

void Character::ApplyFullPose(const CharacterPose* pose, const int* rowMask)
{
}

// Inline helper of the playback methods: clamps *value to [low, high].  The out-of-line copy VC6
// emits for it is 0x004a8440 (exact; PoseRotation calls it once).
inline void ClampFloat(float low, float high, float* value)
{
    if (*value < low) {
        *value = low;
        return;
    }
    if (*value > high)
        *value = high;
}

// The cubic ease 3x^2 - 2x^3 of the blend weight.  Retail (0x004a6cd3, and slot 7 at 0x004a7711)
// loads the memory-homed weight once and keeps a copy on the FPU stack (fld st0; fadd st0,st0;
// fsubr 3.0f; fmul st1; fmul st1; fstp w; fstp st0).  A float spelling of the ease reloads the
// weight for every use, and any double-typed use of the weight makes VC6 keep it on the stack
// through the preceding clamp as well (retail reloads it there).  The float copy made through a
// double expression that folds away gives both: VC6 drops the `* 1.0` but keeps the conversion
// nodes, so the copy is a register temporary distinct from the weight in memory.
inline float SmoothStep(float x)
{
    float t = (float)(x * 1.0);
    return (3.0f - (t + t)) * t * t;
}

// The inlined form of InterpolatePose (0x004a8470) as AdvanceMotion expands it: VC6 inlines the
// operators of the first term (calling Vec3::Vec3 0x404e60 for their results) and calls the
// out-of-line copies (0x421d00, 0x5015b0, 0x421cb0, 0x515600) for the rest, which the call views
// of Math3D.h reproduce.  The three weighted sums at the end are never used.
inline void BlendPose(CharacterPose* a, CharacterPose* b, CharacterPose* out, float t)
{
    ClampFloat(0.0f, 1.0f, &t);
    float s = 1.0f - t;
    out->nodeIndex = a->nodeIndex;
    out->hasPose = a->hasPose;
    out->axisZ = Vec3Normalize(a->axisZ + (b->axisZ - a->axisZ) * t);
    Vec3 deltaY, scaledY, sumY;
    out->axisY = Vec3Normalize(*Vec3AddCall(&sumY, &a->axisY,
                                            Vec3ScaleCall(&scaledY, Vec3SubtractCall(&deltaY, &b->axisY, &a->axisY), t)));
    Vec3 deltaP, scaledP, sumP;
    out->position = *Vec3AddCall(&sumP, &a->position,
                                 Vec3ScaleCall(&scaledP, Vec3SubtractCall(&deltaP, &b->position, &a->position), t));
    Vec3 axisX = CrossProductCall(out->axisZ, out->axisY);
    out->axisY = CrossProductCall(axisX, out->axisZ);
    Vec3 weightedZA, weightedZB, blendedZ;
    Vec3AddCall(&blendedZ, Vec3ScaleCall(&weightedZA, &a->axisZ, s), Vec3ScaleCall(&weightedZB, &b->axisZ, t));
    Vec3 weightedYA, weightedYB, blendedY;
    Vec3AddCall(&blendedY, Vec3ScaleCall(&weightedYA, &a->axisY, s), Vec3ScaleCall(&weightedYB, &b->axisY, t));
    Vec3 weightedPA, weightedPB, blendedPosition;
    Vec3AddCall(&blendedPosition, Vec3ScaleCall(&weightedPA, &a->position, s), Vec3ScaleCall(&weightedPB, &b->position, t));
}

// owner: bracket only (Character method contiguous with its Motnctrl.cpp methods)
// 0x004a6bb0 (ret 0xc; callers 0x49945f, 0x499627, 0x4997b1, 0x4ead18, 0x4eae78, 0x4eb108):
// per-frame playback.  Advances the current motion by dt (a finished non-looping motion sets
// motionStopped and returns 0), then applies every pose of the current frame through slot 4
// (mirror == 0) or slot 5.  While a blend is active each pose is interpolated from the frame
// applied last with a smoothstep weight over blendDuration.  Returns the frame number.
int Character::AdvanceMotion(float dt, int mirror, const int* rowMask)
{
    if (motionStopped)
        return 0;
    motionTime += dt;
    if (!AdvanceLooping(currentMotion, &currentFrame, &motionTime) && currentMotion->looping == 0) {
        motionTime = 0.0f;
        motionStopped = 1;
        return 0;
    }
    if (blendActive == 0) {
        lastFrame = currentFrame;
        lastFrameTime = motionTime;
        for (int i = 0; i < currentFrame->count; i++) {
            if (mirror == 0)
                ApplyPose(&currentFrame->poses[i], rowMask);
            else
                ApplyMirroredPose(&currentFrame->poses[i], rowMask);
        }
    } else {
        blendFromTime += dt;
        float blendWeight = blendFromTime / blendDuration;
        if (blendWeight < 0.0f)
            blendWeight = 0.0f;
        else if (blendWeight >= 1.0f)
            blendWeight = 1.0f;
        else
            blendWeight = SmoothStep(blendWeight);
        for (int j = 0; j < currentFrame->count; j++) {
            CharacterPose pose;
            BlendPose(&lastFrame->poses[j], &currentFrame->poses[j], &pose, blendWeight);
            if (mirror == 0)
                ApplyPose(&pose, rowMask);
            else
                ApplyMirroredPose(&pose, rowMask);
        }
        if (blendFromTime >= blendDuration)
            blendActive = 0;
    }
    return currentFrame->frameIndex;
}

// Unit vector through the inline Vec3 helpers (DotProduct, operator*).  0x004a7fd0 expands it six
// times; VC6 calls the out-of-line copies of DotProduct (0x0040ae30), operator* (0x005015b0) and
// Vec3::Vec3 (0x00404e60) at some of the sites.
// Retail stores the inverse length to a stack temp before scaling; the named local reproduces it.
// The squared length through its own inline (DotProduct nested one level deeper) and the scaling in
// an else block set VC6's inline budget like retail in 0x004a7fd0: in the axisY path DotProduct is
// called and operator* expanded (calling the constructor) for the first two unit vectors, the outer
// DotProduct and ClampFloat are expanded; in the axisZ path all of them are called.
// The called dots go to retail's 0x0040ae30 ((y + x) + z) through Vec3DotCall: DotProduct's own
// out-of-line COMDAT copy sums (z + y) + x, which rounds differently at 24-bit precision.
inline float PoseDot(const Vec3& a, const Vec3& b)
{
    return Vec3DotCall(&a, &b);
}

inline float PoseLengthSquared(const Vec3& v)
{
    return PoseDot(v, v);
}

inline Vec3 UnitVector(const Vec3& v)
{
    float lengthSquared = PoseLengthSquared(v);
    if (lengthSquared == 1.0f)
        return v;
    else {
        float inverseLength = FastInvSqrt(lengthSquared);
        return v * inverseLength;
    }
}

// 0x0042de90 (BoundingBoxTreeBuild.cpp): rotation of 'angle' radians about (x, y, z), row-vector
// convention, no translation.
void AxisAngleMatrix(Matrix4* m, float x, float y, float z, float angle);


// Slot 7's expansions of the pose blend (the same inline that AdvanceMotion, strict exact in
// src/krusty2/motion/Motnctrl.cpp, expands with the first term's operators inlined).  In slot 7
// retail calls the out-of-line copies of every operator (0x421d00, 0x5015b0, 0x421cb0, 0x515600),
// which the plain operators reproduce once the inline budget runs out, and also calls
// CharacterPose's generated default constructor (0x004a8930, `mov eax,ecx`) for pose temporaries
// that are never used otherwise: twice in the first expansion and four times in the second.  One
// inline expanded in both loops always gives counts n and n - 1, so the playback loop and the
// blend loop use two inlines with the same body and different numbers of unused poses (strong
// inference from the constructor calls; the local counts themselves are not observable).  Three and
// five give retail's 2/4 split and the best alignment (aligned instructions 342 -> 675 together with
// the extrapolation helper below); the earlier single inline with four gave 3/2.
inline void BlendPose7(CharacterPose* a, CharacterPose* b, CharacterPose* out, float t)
{
    ClampFloat(0.0f, 1.0f, &t);
    float s = 1.0f - t;
    out->nodeIndex = a->nodeIndex;
    out->hasPose = a->hasPose;
    CharacterPose unused1, unused2, unused3;
    out->axisZ = Vec3Normalize(a->axisZ + (b->axisZ - a->axisZ) * t);
    out->axisY = Vec3Normalize(a->axisY + (b->axisY - a->axisY) * t);
    out->position = a->position + (b->position - a->position) * t;
    Vec3 axisX = CrossProduct(out->axisZ, out->axisY);
    out->axisY = CrossProduct(axisX, out->axisZ);
    Vec3 unused;
    unused = a->axisZ * s + b->axisZ * t;
    unused = a->axisY * s + b->axisY * t;
    unused = a->position * s + b->position * t;
}

// The blend loop's copy of BlendPose7 (see above).
inline void BlendPose7B(CharacterPose* a, CharacterPose* b, CharacterPose* out, float t)
{
    ClampFloat(0.0f, 1.0f, &t);
    float s = 1.0f - t;
    out->nodeIndex = a->nodeIndex;
    out->hasPose = a->hasPose;
    CharacterPose unused1, unused2, unused3, unused4, unused5;
    out->axisZ = Vec3Normalize(a->axisZ + (b->axisZ - a->axisZ) * t);
    out->axisY = Vec3Normalize(a->axisY + (b->axisY - a->axisY) * t);
    out->position = a->position + (b->position - a->position) * t;
    Vec3 axisX = CrossProduct(out->axisZ, out->axisY);
    out->axisY = CrossProduct(axisX, out->axisZ);
    Vec3 unused;
    unused = a->axisZ * s + b->axisZ * t;
    unused = a->axisY * s + b->axisY * t;
    unused = a->position * s + b->position * t;
}


// 0x004a7dc0, 0x004a7fd0 and 0x004a8470 follow slot 7 in retail order; slot 7 calls them.
void RotatePose(CharacterPose* src, CharacterPose* dst, Vec3 axis, float angle);
void PoseRotation(CharacterPose* a, CharacterPose* b, Vec3* axis, float* angle);
void InterpolatePose(CharacterPose* a, CharacterPose* b, CharacterPose* out, float t);

// Pose b extrapolated past the last frame pair (a, b) by t seconds at fps: the rotation from a to b
// scaled to the elapsed frames, and (when the node applies translation) the frame delta likewise.
// As an inline helper of the playback loop VC6 calls PoseRotation, RotatePose, Vec3::Vec3 for the
// delta and the operator*/operator+ COMDATs in retail's order (one more unused pose here also
// matches their placement, aligned 705, but that local would be padding).  The blend loop writes
// the same steps out: retail expands them there with operator- called too, and the helper would be
// called out of line once the budget is spent.
inline void ExtrapolatePose7(CharacterPose* a, CharacterPose* b, CharacterPose* out, int flag, float t, int fps)
{
    Vec3 axis;
    float angle;
    PoseRotation(a, b, &axis, &angle);
    float ffps = (float)fps;
    out->hasPose = a->hasPose;
    // Retail keeps FILD's integer value in x87 for rotation, while the
    // translation operators below receive the separately rounded float fps.
    angle = (double)fps * angle * t;
    out->nodeIndex = a->nodeIndex;
    if (angle != 0.0f) {
        RotatePose(b, out, axis, angle);
    } else {
        out->axisZ = b->axisZ;
        out->axisY = b->axisY;
    }
    if (flag) {
        Vec3 delta = b->position - a->position;
        Vec3 step = delta * ffps * t;
        out->position = b->position + step;
    } else {
        out->position = b->position;
    }
}


// owner: bracket only (Character method contiguous with its Motnctrl.cpp methods)
// 0x004a70c0 (ret 0xc; Character slot 7, inherited by D3DIMSoultreeCharacter): per-frame playback of
// a non-looping motion with sub-frame interpolation.  The current motion is advanced by AdvanceClamped;
// every pose is interpolated between the two frames around the cursor (or, past the last frame,
// extrapolated by the rotation and translation of the last frame pair) and applied through slot 4
// (mirror == 0) or slot 5.  While a blend is active the blend-from motion is advanced the same way and
// the two poses are interpolated with a smoothstep weight over blendDuration; nodes flagged in the
// name table keep the blend-from pose.  Past the last frame a looping motion is restarted through
// BlendToMotion, a non-looping one sets motionStopped.  Returns the frame number, or 0.
// Not exact (307/3333 strict; 3333 emitted bytes versus retail's 3327).
// See docs/MOTION_PLAYBACK.md for native differential coverage and dependency boundaries.
// With the two blend inlines
// (BlendPose7/BlendPose7B) the constructor calls split 2/4 as in retail, and the playback loop's
// extrapolation through ExtrapolatePose7 calls Vec3::Vec3 and the operator COMDATs in retail's
// order.  Left: this pointer in edi (retail esi) in the prologue, with &currentFrame in esi
// (retail edi) and motionStopped compared in memory (retail loads it into eax first; `!= 0`,
// `== 1`, a named copy and the time-add spellings do not change either), and the blend loop's
// unused sums and cross/normalise calls. Its extrapolation uses the explicit vector-call
// declarations to retain retail's rounding between subtraction, two scales and addition.
int Character::AdvanceMotionInterpolated(float time, int mirror, const int* rowMask)
{
    MotionPoseList* from;
    MotionPoseList* to;
    float weight;
    int finished;
    int ok;

    if (motionStopped)
        return 0;
    finished = 0;
    motionTime += time;
    if (AdvanceClamped(currentMotion, &currentFrame, &from, &to, &motionTime, &weight)) {
        ok = 1;
    } else {
        ok = 0;
        finished = 1;
    }
    if (blendActive == 0) {
        lastFrame = currentFrame;
        lastFrameTime = motionTime;
        if (ok) {
            for (int i = 0; i < from->count; i++) {
                CharacterPose pose;
                BlendPose7(&from->poses[i], &to->poses[i], &pose, weight);
                if (mirror == 0)
                    ApplyPose(&pose, rowMask);
                else
                    ApplyMirroredPose(&pose, rowMask);
            }
        } else {
            for (int i = 0; i < from->count; i++) {
                CharacterPose* fromPose = &from->poses[i];
                int flag = nodeNames[fromPose->nodeIndex].applyTranslation;
                float frameTime = motionTime;
                int fps = currentMotion->fps;
                CharacterPose* toPose = &to->poses[i];
                CharacterPose out;
                ExtrapolatePose7(fromPose, toPose, &out, flag, frameTime, fps);
                if (mirror == 0)
                    ApplyPose(&out, rowMask);
                else
                    ApplyMirroredPose(&out, rowMask);
            }
        }
    } else {
        MotionPoseList* from2;
        MotionPoseList* to2;
        float weight2;

        blendFromTime += time;
        lastFrameTime += time;
        float blendProgress = blendFromTime / blendDuration;
        float blendWeight;
        if (blendProgress < 0.0f)
            blendWeight = 0.0f;
        else if (blendProgress >= 1.0f)
            blendWeight = 1.0f;
        else
            blendWeight = SmoothStep(blendProgress);
        int ok2 = AdvanceClamped(blendFromMotion, &lastFrame, &from2, &to2, &lastFrameTime, &weight2) != 0;
        for (int j = 0; j < from->count; j++) {
            CharacterPose pose2;
            CharacterPose out;
            CharacterPose result;
            BlendPose7B(&from->poses[j], &to->poses[j], &out, weight);
            if (ok2) {
                InterpolatePose(&from2->poses[j], &to2->poses[j], &pose2, weight2);
            } else {
                CharacterPose* fromPose = &from2->poses[j];
                int flag = nodeNames[fromPose->nodeIndex].applyTranslation;
                float frameTime = lastFrameTime;
                int fps = blendFromMotion->fps;
                CharacterPose* toPose = &to2->poses[j];
                Vec3 axis;
                float angle;
                PoseRotation(fromPose, toPose, &axis, &angle);
                float ffps = (float)fps;
                pose2.hasPose = fromPose->hasPose;
                angle = (angle * frameTime) * ffps;
                pose2.nodeIndex = fromPose->nodeIndex;
                if (angle != 0.0f) {
                    RotatePose(toPose, &pose2, axis, angle);
                } else {
                    pose2.axisZ = toPose->axisZ;
                    pose2.axisY = toPose->axisY;
                }
                if (flag) {
                    // Retail calls each vector operator separately. Preserve the float
                    // result of each call before the next operation: an inlined chain
                    // retains x87 precision and changes the applied translation.
                    Vec3 delta, velocity, step;
                    Vec3SubtractCall(&delta, &toPose->position, &fromPose->position);
                    Vec3ScaleCall(&velocity, &delta, ffps);
                    Vec3ScaleCall(&step, &velocity, frameTime);
                    Vec3AddCall(&pose2.position, &toPose->position, &step);
                } else {
                    pose2.position = toPose->position;
                }
            }
            InterpolatePose(&pose2, &out, &result, blendWeight);
            if (nodeNames[pose2.nodeIndex].applyTranslation)
                result = pose2;
            else
                InterpolatePose(&pose2, &out, &result, blendWeight);
            if (mirror == 0)
                ApplyPose(&result, rowMask);
            else
                ApplyMirroredPose(&result, rowMask);
        }
        if (blendFromTime >= blendDuration) {
            blendActive = 0;
            lastFrameTime = 0.0f;
        }
    }
    if (finished) {
        if (currentMotion->looping) {
            BlendToMotion(currentMotion);
            return 0;
        }
        motionStopped = 1;
        motionTime = 0.0f;
        lastFrameTime = 0.0f;
        return 0;
    }
    return currentFrame->frameIndex;
}


// owner: bracket only
// 0x004a7dc0 (cdecl, called twice by slot 7 when the angle is nonzero): *dst = *src rotated by
// 'angle' about 'axis'.  The pose's axes and position form a matrix (row 0 the cross of axisY and
// axisZ), which is multiplied by the rotation; the position is copied unchanged.
// Not exact (476/523 strict); 0..15 dead initialised int locals at the top of the function change nothing.
// Swept (tools/sweep_variants.py): every declaration order of pose/rotation/position/axisX/axisZ
// (hoisted or not) leaves 456 masked; normalising axisZ first gives 448; initialising from
// Vec3Normalize(src->...), via copies, named or scoped temporaries, and `Vec3 position =
// src->position` are all worse (55..193). The position block written as chained
// assignments or interleaved per component gives 205; storing pose._44 before the position copies leaves 476, as do
// an assigned or direct-initialised axisX, a const Vec3& of src->position and a float copy of its x
// (the fld of position.x still schedules above the axisX copies).  Frame diagnosis (session 14):
// the two Vec3Normalize return temporaries share axisX's slot at +0 here where retail gives
// them a dedicated slot at +0x64; hoisting the pose locals does not separate them.  The one
// remaining code difference is the fld of src->position.x scheduled right after the cross
// product call (retail: four moves later); every order of the three axis rows and the position
// block, and the position copied first or as chained assignments, keep it (452..476).
// Session 20 (476 unless noted): block scopes around the normalisations, around
// normalisation plus cross, around all three axes or around each normalisation alone;
// rotation declared first in an axes block; position or axisX at function top or in a
// block (position in a block 378); one local reused for axisX and position (457); and
// every move of one to three lines among the body statements (179 variants, 468..476).
void RotatePose(CharacterPose* src, CharacterPose* dst, Vec3 axis, float angle)
{
    Matrix4 pose;
    Matrix4 rotation;

    dst->nodeIndex = src->nodeIndex;
    dst->hasPose = src->hasPose;
    Vec3 axisZ = src->axisZ;
    Vec3 axisY = src->axisY;
    axisY = Vec3Normalize(axisY);
    axisZ = Vec3Normalize(axisZ);
    Vec3 axisX = CrossProductCall(axisY, axisZ);
    pose._11 = axisX.x;
    pose._12 = axisX.y;
    pose._13 = axisX.z;
    pose._14 = 0.0f;
    pose._21 = axisY.x;
    pose._22 = axisY.y;
    pose._23 = axisY.z;
    pose._24 = 0.0f;
    pose._31 = axisZ.x;
    pose._32 = axisZ.y;
    pose._33 = axisZ.z;
    pose._34 = 0.0f;
    Vec3 position;
    pose._41 = src->position.x;
    pose._42 = src->position.y;
    pose._43 = src->position.z;
    position.x = pose._41;
    position.y = pose._42;
    position.z = pose._43;
    pose._44 = 1.0f;
    AxisAngleMatrix(&rotation, axis.x, axis.y, axis.z, angle);
    MatrixMultiply(&pose, pose, rotation);
    dst->axisZ.x = pose._31;
    dst->axisZ.y = pose._32;
    dst->axisZ.z = pose._33;
    dst->axisY.x = pose._21;
    dst->axisY.y = pose._22;
    dst->axisY.z = pose._23;
    dst->position.x = position.x;
    dst->position.y = position.y;
    dst->position.z = position.z;
}


// owner: bracket only
// 0x004a7fd0 (cdecl, called twice by slot 7): the rotation taking pose a's axes to pose b's, as
// an axis and an angle.  It rotates axisY onto axisY when they differ, otherwise axisZ onto axisZ;
// identical axes give the axis (0, 0, 1) and the angle 0.
// Strict exact (1121/1121).  Two things decide the axisZ cross product, whose operand loads were
// the only difference (b's component first in each product, retail a's):
//  - `from`/`to` references to the two axisZ vectors, declared in the axisZ block and used by the
//    cross and both unit vectors, fix the y and z rows;
//  - the number of initialised locals defined at function level before those references fixes
//    the x row: VC6 needs five (mod 8).  They count whether used or dead and whether int, float,
//    pointer or const; uninitialised, static and typedef declarations, empty blocks, locals of
//    the helpers or of other functions and file-scope declarations do not (file-scope typedef
//    scan k = 0..17 is flat).  Five locals inside the axisY block, between the two tests or at
//    the head of the axisZ block count the same; after the references they do not (1105).
//    The count runs 1089, 1089, 1087, 1097, 1113, 1121, 1113, 1097 for 0..7 extra locals.
// Confirmed: the count.  Provisional: which locals retail had.  The named clamp bounds and
// identity-axis components below are every literal of the function and all are used; the two
// bounds with a named zero and one (Vec3(zero, zero, high)) plus any other two locals, or pose
// pointer copies with the bounds and one more, match equally.  The axisY path must keep the
// member spellings: references there cost 1095 at best for any count.
// Ruled out before the count was found: a local cross helper with or without parentheses or
// with swapped operands, a named cross local, swapped comparison operands, swapped DotProduct
// arguments (1099, esi/edi exchanged), a Vec3 copy (188..198), an inline PoseAxisDiffers test
// (23..130), reordered or swapped axisZ comparisons (1004..1006), a PoseAxisRotation inline
// (326..334 differing lines), a cross wrapper (173), `else if` chaining and `*&` operands
// (inert), top-declared references or pointers for both axes (108..139, size 1128), a bool
// for the axisY test (61) and `-one` as the lower bound (1113 at best).
void PoseRotation(CharacterPose* a, CharacterPose* b, Vec3* axis, float* angle)
{
    const float minCosine = -1.0f;
    const float maxCosine = 1.0f;
    const float identityX = 0.0f;
    const float identityY = 0.0f;
    const float identityZ = 1.0f;
    if (a->axisY.x != b->axisY.x || a->axisY.y != b->axisY.y || a->axisY.z != b->axisY.z) {
        *axis = UnitVector(CrossProduct(a->axisY, b->axisY));
        *angle = DotProduct(UnitVector(a->axisY), UnitVector(b->axisY));
        ClampFloat(minCosine, maxCosine, angle);
        *angle = (float)acos(*angle);
        return;
    }
    if (a->axisZ.x != b->axisZ.x || a->axisZ.y != b->axisZ.y || a->axisZ.z != b->axisZ.z) {
        const Vec3& from = a->axisZ;
        const Vec3& to = b->axisZ;
        *axis = UnitVector(CrossProduct(from, to));
        *angle = PoseDot(UnitVector(from), UnitVector(to));
        ClampFloat(minCosine, maxCosine, angle);
        *angle = (float)acos(*angle);
        return;
    }
    *axis = Vec3(identityX, identityY, identityZ);
    *angle = 0.0f;
}


// owner: bracket only
// 0x004a8470 (cdecl, called by slot 7 and 0x004a9050): *out = the blend of poses a and b at t,
// clamped to [0, 1]: the axes and the position are interpolated linearly (the axes renormalised),
// then axisY is made orthogonal to axisZ again.  The three weighted sums at the end are
// computed into a temporary and never used (retail calls operator* and operator+ for them).
// This is the out-of-line copy of the blend that AdvanceMotion expands as BlendPose above; the
// two spellings are separate reconstructions of one retail operation (tier 3), not yet one
// inline.  The two unused pose locals reproduce the inline budget of this body (retail emits no
// CharacterPose constructor calls here); their original declaration is unproven.
inline float InterpolatedLengthSquared(const Vec3& v)
{
    return Vec3DotCall(&v, &v);
}

inline Vec3 InterpolatedUnitVector(const Vec3& v)
{
    float lengthSquared = InterpolatedLengthSquared(v);
    if (lengthSquared == 1.0f)
        return v;
    else {
        float inverseLength = FastInvSqrt(lengthSquared);
        return v * inverseLength;
    }
}

void InterpolatePose(CharacterPose* a, CharacterPose* b, CharacterPose* out, float t)
{
    ClampFloat(0.0f, 1.0f, &t);
    float s = 1.0f - t;
    out->nodeIndex = a->nodeIndex;
    out->hasPose = a->hasPose;
    CharacterPose unused1, unused2;
    out->axisZ = InterpolatedUnitVector(a->axisZ + (b->axisZ - a->axisZ) * t);
    out->axisY = InterpolatedUnitVector(a->axisY + (b->axisY - a->axisY) * t);
    out->position = a->position + (b->position - a->position) * t;
    Vec3 axisX = CrossProduct(out->axisZ, out->axisY);
    out->axisY = CrossProduct(axisX, out->axisZ);
    Vec3 unused;
    unused = a->axisZ * s + b->axisZ * t;
    unused = a->axisY * s + b->axisY * t;
    unused = a->position * s + b->position * t;
}

// owner: bracket only
// 0x004a8a80: passes every record of 'list' to slot 4.
void Character::ApplyPoseList(MotionPoseList* list, const int* rowMask)
{
    for (int i = 0; i < list->count; i++)
        ApplyPose(&list->poses[i], rowMask);
}

// owner: bracket only
// 0x004a8ac0: passes every record of 'list' to slot 6.
void Character::ApplyFullPoseList(MotionPoseList* list, const int* rowMask)
{
    for (int i = 0; i < list->count; i++)
        ApplyFullPose(&list->poses[i], rowMask);
}

// owner: bracket only
// 0x004a8b00: applies the rest pose list.
void Character::ApplyRestPose()
{
    ApplyFullPoseList(&poseList, 0);
}

// owner: bracket only
// 0x004a8b10: switches to the motion called 'name'.
void Character::SetMotionByName(const char* name)
{
    SetMotion(g_pMotionManager->Find(name, 1));
}

// owner: bracket only
// 0x004a8b40: switches to 'motion' at its first frame without blending.
void Character::SetMotion(Motion* motion)
{
    motionStopped = 0;
    currentMotion = motion;
    currentFrame = motion->frames;
    blendActive = 0;
}

// owner: bracket only
// 0x004a8b60: blends to 'motion' over its own transition time.
void Character::BlendToMotion(Motion* motion)
{
    BlendToMotion(motion, motion->transitionTime);
}

// owner: bracket only
// 0x004a8b80: blends from the current motion to 'motion' over 'time' when blending is enabled and
// both motions have the same number of poses per frame; otherwise switches directly.
void Character::BlendToMotion(Motion* motion, float time)
{
    if (time != 0.0f && lastFrame &&
        motion->frames->count == currentMotion->frames->count) {
        Motion* from = currentMotion;
        blendFromTime = motionTime;
        blendDuration = time;
        blendFromMotion = from;
        SetMotion(motion);
        blendActive = 1;
    } else {
        SetMotion(motion);
    }
}

// owner: bracket only
// 0x004a8bf0: samples 'handle' (a Motion*) at 'phase' and applies that frame's pose list.
// The frame is rounded with retail's inline-asm fistp helper (math/FloatToIntFistp.h;
// docs/INLINE_ASM_FLOATTOINT.md), which also gives the function its ebp frame.  Strict exact
// (81/81): the position is the helper's argument expression and `frame` is only its
// destination, so VC6 takes `&frame` first (retail's `lea eax, [ebp + 8]` ahead of the count
// load).  A named `frame = count - 1` rounded in place (the sibling 0x004a8c50's form, which
// reads it again) and a `phase = ...` assignment both give 65/81.  The count-minus-one
// conversion temporary shares frame's slot, so an unmasked invalid conversion still leaves
// that value in place, as retail.
void Character::ApplyMotionAtPhase(int handle, float phase)
{
    Motion* motion = reinterpret_cast<Motion*>(handle);
    int frame;
    FloatToIntFistp((motion->frameCount - 1) * phase - 0.5f, &frame);
    currentMotion = motion;
    currentFrame = &motion->frames[frame];
    ApplyPoseList(currentFrame, 0);
}

// 0x004a8c50's first interpolation (a clamped normalised lerp of the axes, re-orthogonalised,
// lerped position) expands through these out-of-line value operations, inline in the method
// body (retail has no out-of-line copy; `inline` gives the same 22 calls in place).  0x004a9050
// expands the same retail inline twice; its copy BlendFirst4 below differs only in the pose
// locals and kept sums that reproduce retail's constructor calls there, so the two cannot be
// one definition without changing one caller's bytes. Audited 2026-11-11: no behavioural difference.
// Each unused weighted sum has its own three temporaries, as retail gives every operator result
// of the sums its own slot (0x004a8f31..0x004a8fc2: nine distinct addresses).
// Left: retail's two CharacterPose constructor calls (0x004a8930).  They are budget evidence,
// not an out-of-line constructor: retail's first interpolation here is the inline expansion of
// InterpolatePose itself (the first of its three call sites expands, the other two call
// 0x004a8470; 0x004a9050 likewise expands two of seven and slot 7 two of five), and the
// expansion's own pose locals lose the inline budget.  See docs/CHARACTER_MOTION_BLEND.md.
static inline void BlendFirst(CharacterPose* a, CharacterPose* b, CharacterPose* out, float t)
{
    if (t < 0.0f) t = 0.0f;
    else if (t > 1.0f) t = 1.0f;
    float s = 1.0f - t;
    out->nodeIndex = a->nodeIndex;
    out->hasPose = a->hasPose;
    Vec3 dz, sz, az, dy, sy, ay, dp, sp, ap;
    out->axisZ = Vec3Normalize(*Vec3AddCall(&az, &a->axisZ,
        Vec3ScaleCall(&sz, Vec3SubtractCall(&dz, &b->axisZ, &a->axisZ), t)));
    out->axisY = Vec3Normalize(*Vec3AddCall(&ay, &a->axisY,
        Vec3ScaleCall(&sy, Vec3SubtractCall(&dy, &b->axisY, &a->axisY), t)));
    out->position = *Vec3AddCall(&ap, &a->position,
        Vec3ScaleCall(&sp, Vec3SubtractCall(&dp, &b->position, &a->position), t));
    Vec3 axisX = CrossProductCall(out->axisZ, out->axisY);
    out->axisY = CrossProductCall(axisX, out->axisZ);
    Vec3 waz, wbz, sumz, way, wby, sumy, wap, wbp, sump;
    Vec3AddCall(&sumz, Vec3ScaleCall(&waz, &a->axisZ, s), Vec3ScaleCall(&wbz, &b->axisZ, t));
    Vec3AddCall(&sumy, Vec3ScaleCall(&way, &a->axisY, s), Vec3ScaleCall(&wby, &b->axisY, t));
    Vec3AddCall(&sump, Vec3ScaleCall(&wap, &a->position, s), Vec3ScaleCall(&wbp, &b->position, t));
}

// owner: bracket only
// Not exact (strict 112/1011, 988 compiled; docs/CHARACTER_MOTION_BLEND.md): 0x004a8c50 blends
// two motions sampled at 'phase'.  Both frame indices are rounded with retail's inline-asm fistp
// helper (math/FloatToIntFistp.h; docs/INLINE_ASM_FLOATTOINT.md), which also gives the method
// its ebp frame.
void Character::ApplyMotionBlendAtPhase(int firstHandle, int secondHandle, float phase, float weight)
{
    Motion* first = reinterpret_cast<Motion*>(firstHandle);
    Motion* second = reinterpret_cast<Motion*>(secondHandle);
    int frameIndex = first->frameCount - 1;
    float position = frameIndex * phase;
    FloatToIntFistp(position - 0.5f, &frameIndex);
    currentMotion = first;
    currentFrame = &first->frames[frameIndex];
    float firstWeight = position - frameIndex;
    MotionPoseList* firstFrame = &first->frames[frameIndex];
    MotionPoseList* firstNext = frameIndex + 1 == first->frameCount
        ? firstFrame : &first->frames[frameIndex + 1];

    position = (second->frameCount - 1) * phase;
    // The second retail conversion reuses the first conversion's destination.
    FloatToIntFistp(position - 0.5f, &frameIndex);
    float secondWeight = position - frameIndex;
    MotionPoseList* secondFrame = &second->frames[frameIndex];
    MotionPoseList* secondNext = frameIndex + 1 == second->frameCount
        ? secondFrame : &second->frames[frameIndex + 1];

    float finalWeight = 1.0f - weight;
    for (int i = 0; i < currentFrame->count; ++i) {
        CharacterPose firstPose, secondPose, result;
        BlendFirst(&firstFrame->poses[i], &firstNext->poses[i], &firstPose, firstWeight);
        InterpolatePose(&secondFrame->poses[i], &secondNext->poses[i], &secondPose, secondWeight);
        InterpolatePose(&firstPose, &secondPose, &result, finalWeight);
        ApplyPose(&result, 0);
    }
}

// The clamped first-motion interpolation that 0x004a8c50 also expands (BlendFirst above),
// written with the explicit out-of-line vector views retail calls (0x00421d00, 0x005015b0,
// 0x00421cb0, 0x005087b0, 0x00515600).
static __forceinline void BlendFirst4(CharacterPose* a, CharacterPose* b, CharacterPose* out, float t)
{
    if (t < 0.0f) t = 0.0f;
    else if (t > 1.0f) t = 1.0f;
    float s = 1.0f - t;
    out->nodeIndex = a->nodeIndex;
    out->hasPose = a->hasPose;
    CharacterPose linear, unused1, unused2, unused3;
    Vec3 dz, sz, az, dy, sy, ay, dp, sp, ap;
    out->axisZ = Vec3Normalize(*Vec3AddCall(&az, &a->axisZ,
        Vec3ScaleCall(&sz, Vec3SubtractCall(&dz, &b->axisZ, &a->axisZ), t)));
    out->axisY = Vec3Normalize(*Vec3AddCall(&ay, &a->axisY,
        Vec3ScaleCall(&sy, Vec3SubtractCall(&dy, &b->axisY, &a->axisY), t)));
    out->position = *Vec3AddCall(&ap, &a->position,
        Vec3ScaleCall(&sp, Vec3SubtractCall(&dp, &b->position, &a->position), t));
    Vec3 axisX = CrossProductCall(out->axisZ, out->axisY);
    out->axisY = CrossProductCall(axisX, out->axisZ);
    // Unused weighted sums (retail computes them; nothing reads linear afterwards).  Retail's two
    // expansions give each operator result its own slot (0x004a9437..0x004a94ce and
    // 0x004a96d8..0x004a97a3, nine distinct addresses each), but nine temporaries here measured
    // strict 109 (aligned 504/677) against 146 (aligned 472/677) for these three, so they stay.
    Vec3 wa, wb, sum;
    linear.axisZ = *Vec3AddCall(&sum, Vec3ScaleCall(&wa, &a->axisZ, s), Vec3ScaleCall(&wb, &b->axisZ, t));
    linear.axisY = *Vec3AddCall(&sum, Vec3ScaleCall(&wa, &a->axisY, s), Vec3ScaleCall(&wb, &b->axisY, t));
    linear.position = *Vec3AddCall(&sum, Vec3ScaleCall(&wa, &a->position, s), Vec3ScaleCall(&wb, &b->position, t));
}

// owner: bracket only
// Not exact (strict 146/2138, 1980 compiled; docs/GAME_BUILD.md#four-pose-motion-blend):
// 0x004a9050 blends four motions sampled at one phase (KrustyBike::UpdateRiderPose 0x0048eea0
// calls it on the rider and the bike).  Each frame index rounds with the inline-asm fistp
// helper, which also gives the method its ebp frame.  Retail expands BlendFirst4 at both call
// sites; plain `inline` gets only the first expansion within VC6's inline budget, so it is
// __forceinline.  Retail calls CharacterPose's constructor (0x004a8930) for the inline's pose
// locals three times in the first expansion and four in the second (strong inference: four
// declared poses; retail's second expansion stores the sums into the one at ebp-0x13c, +8/+0x14/
// +0x20); here every constructor inlines.  Retail's two expansions are of InterpolatePose
// itself, whose last five sites call 0x004a8470 (docs/CHARACTER_MOTION_BLEND.md).
void Character::ApplyFourMotionBlendAtPhase(int aHandle, int bHandle, int cHandle, int dHandle,
                                  float phase, float weight, float lean)
{
    Motion* a = reinterpret_cast<Motion*>(aHandle);
    Motion* b = reinterpret_cast<Motion*>(bHandle);
    Motion* c = reinterpret_cast<Motion*>(cHandle);
    Motion* d = reinterpret_cast<Motion*>(dHandle);

    int frameIndex = a->frameCount - 1;
    float position = frameIndex * phase;
    FloatToIntFistp(position - 0.5f, &frameIndex);
    currentMotion = a;
    currentFrame = &a->frames[frameIndex];
    float aWeight = position - frameIndex;
    MotionPoseList* aFrame = &a->frames[frameIndex];
    MotionPoseList* aNext = frameIndex + 1 == a->frameCount
        ? aFrame : &a->frames[frameIndex + 1];

    position = (b->frameCount - 1) * phase;
    FloatToIntFistp(position - 0.5f, &frameIndex);
    float bWeight = position - frameIndex;
    MotionPoseList* bFrame = &b->frames[frameIndex];
    MotionPoseList* bNext = frameIndex + 1 == b->frameCount
        ? bFrame : &b->frames[frameIndex + 1];

    position = (c->frameCount - 1) * phase;
    FloatToIntFistp(position - 0.5f, &frameIndex);
    float cWeight = position - frameIndex;
    MotionPoseList* cFrame = &c->frames[frameIndex];
    MotionPoseList* cNext = frameIndex + 1 == c->frameCount
        ? cFrame : &c->frames[frameIndex + 1];

    position = (d->frameCount - 1) * phase;
    FloatToIntFistp(position - 0.5f, &frameIndex);
    float dWeight = position - frameIndex;
    MotionPoseList* dFrame = &d->frames[frameIndex];
    MotionPoseList* dNext = frameIndex + 1 == d->frameCount
        ? dFrame : &d->frames[frameIndex + 1];

    float pairWeight = 1.0f - weight;
    float leanWeight = 1.0f - lean;
    for (int i = 0; i < currentMotion->posesPerFrame; ++i) {
        CharacterPose aPose, bPose, cPose, dPose, abPose, cdPose, result;
        BlendFirst4(&aFrame->poses[i], &aNext->poses[i], &aPose, aWeight);
        BlendFirst4(&bFrame->poses[i], &bNext->poses[i], &bPose, bWeight);
        InterpolatePose(&cFrame->poses[i], &cNext->poses[i], &cPose, cWeight);
        InterpolatePose(&dFrame->poses[i], &dNext->poses[i], &dPose, dWeight);
        InterpolatePose(&aPose, &bPose, &abPose, pairWeight);
        InterpolatePose(&cPose, &dPose, &cdPose, pairWeight);
        InterpolatePose(&abPose, &cdPose, &result, leanWeight);
        ApplyPose(&result, 0);
    }
}

// owner: Motnctrl.cpp (__FILE__ 0x56e034, line 0x585)
// slot 8 (0x004a98b0): copies the motion state, the file names, the node model (slot 9) and the rest
// pose list of another character.
void Character::CopyStateFrom(int other)
{
    Character* source = (Character*)other;
    motionStopped = source->motionStopped;
    motionTime = source->motionTime;
    motionCount = source->motionCount;
    currentMotion = source->currentMotion;
    currentFrame = source->currentFrame;
    lastFrame = source->lastFrame;
    blendFromTime = source->blendFromTime;
    blendDuration = source->blendDuration;
    blendActive = source->blendActive;
    chr_field_0x38 = source->chr_field_0x38;
    strcpy(sltPath, source->sltPath);
    strcpy(vutFilename, source->vutFilename);
    strcpy(mirFilename, source->mirFilename);
    strcpy(contentDirectory, source->contentDirectory);
    CopyModelFrom(other);
    poseList = source->poseList;
    poseList.poses = (CharacterPose*)DebugMalloc(poseList.count * sizeof(CharacterPose), __FILE__, 0x585);
    for (int i = 0; i < poseList.count; i++)
        poseList.poses[i] = source->poseList.poses[i];
    vutLoaded = 1;
    ApplyRestPose();
}

// owner: Motnctrl.cpp (__FILE__ 0x56e034, lines 0x5a5, 0x5a7)
// 0x004a9a30: frees a motion's frames and the motion.
void FreeMotion(Motion* motion)
{
    if (motion->frames) {
        for (int i = 0; i < motion->frameCount; i++)
            DebugFree(motion->frames[i].poses, __FILE__, 0x5a5);
        DebugFree(motion->frames, __FILE__, 0x5a7);
    }
    delete motion;
}
