// Motnctrl.cpp
//
// Motion control: the motion manager, which loads each .VUE or .MOT motion once
// and shares it between characters, and the character's motion playback. A
// character plays its motion frame by frame and blends from one motion into the
// next, or is posed at a phase of one, two or four motions.
#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#include "core/DebugAlloc.h"
#include <math.h>
#include "Math3D.h"
#include "D3DIMSoultreeCharacter.h"
#include "MotionPose.h"
#include "Motnctrl.h"
#include "FloatToIntFistp.h"

extern "C" char* _strupr(char*);

// The one motion manager; every character loads its motions through it.
MotionManager* g_pMotionManager = new(__FILE__, 9) MotionManager();

// Orders pose records by descending node index.
int ComparePoses(const void* a, const void* b)
{
    const CharacterPose* pa = (const CharacterPose*)a;
    const CharacterPose* pb = (const CharacterPose*)b;
    if (pa->nodeIndex > pb->nodeIndex)
        return -1;
    return pa->nodeIndex < pb->nodeIndex;
}

// Advances a looping motion's frame cursor by the whole frames in *time and keeps the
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

// Non-looping variant; also returns the two frames to blend and the blend weight.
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

MotionManager::MotionManager()
{
    count = 0;
    motions = NULL;
    totalBytes = 0;
    field_0x08 = 0;
    field_0x0c = 0;
    keepLoaded = 0;
}

// Drops one reference; the last one frees the motion and removes it from the table.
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
    motions[index] = NULL;
    for (int j = index; j < count - 1; j++)
        motions[j] = motions[j + 1];
    count--;
    motions = (Motion**)DebugRealloc(motions, count * 4, __FILE__, 298);
}

// Returns the motion described by the character's .slt section 'section', loading it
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
    Motion* motion = new(__FILE__, 345) Motion;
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
    motion->frames = NULL;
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
            motions = (Motion**)DebugRealloc(motions, (count + 1) * 4, __FILE__, 396);
        else
            motions = (Motion**)DebugMalloc((count + 1) * 4, __FILE__, 398);
        motions[count] = motion;
        count++;
        return motions[count - 1];
    }
    delete motion;
    return NULL;
}

// Reads a binary .MOT file: the frame count and the poses per frame, then for
// each pose its node index byte, the two axes and the position.
int MotionManager::LoadMot(Character* character, const char* path, Motion* motion)
{
    FileStream* file = new(__FILE__, 414) FileStream(g_ResourceManager);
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
    motion->frames = (MotionPoseList*)DebugMalloc(motion->frameCount * sizeof(MotionPoseList), __FILE__, 434);
    for (int i = 0; i < motion->frameCount; i++) {
        MotionPoseList* frame = &motion->frames[i];
        frame->poses = (CharacterPose*)DebugMalloc(motion->posesPerFrame * sizeof(CharacterPose), __FILE__, 438);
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

// Reads a text .VUE file. A first pass counts the TRANSFORM lines of the first
// frame (and those naming a node of this character); the second pass reads one
// frame per line group, swapping y and z.
//! nonmatching -> MOTNCTRL.md#loadvue
int MotionManager::LoadVue(Character* character, const char* path, Motion* motion)
{
    char line[0x100];
    FileStream* file = new(__FILE__, 457) FileStream(g_ResourceManager);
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
            if (character->FindNode(strtok(NULL, " \"")) != 0xff)
                poses++;
        }
    }
    motion->sorted = 0;
    motion->captured = 0;
    motion->frames = (MotionPoseList*)DebugMalloc(motion->frameCount * sizeof(MotionPoseList), __FILE__, 492);
    motion->posesPerFrame = poses;
    frame = 0;
    file->Seek(file->sliceOffset, 0, 1);
    while (file->ReadLine(line, 0xff) && frame < motion->frameCount) {
        _strupr(line);
        strtok(line, " ");
        MotionPoseList* list = &motion->frames[frame];
        list->poses = (CharacterPose*)DebugMalloc(poses * sizeof(CharacterPose), __FILE__, 505);
        list->frameIndex = frame;
        list->count = poses;
        int kept = 0;
        for (int transform = 0; transform < transforms; transform++) {
            file->ReadLine(line, 0xff);
            strtok(line, " ");
            int node = character->FindNode(strtok(NULL, " \""));
            if (node != 0xff) {
                list->poses[kept].nodeIndex = node;
                list->poses[kept].hasPose = 0;
                strtok(NULL, " ");
                strtok(NULL, " ");
                strtok(NULL, " ");
                list->poses[kept].axisZ.x = atof(strtok(NULL, " "));
                list->poses[kept].axisZ.z = atof(strtok(NULL, " "));
                list->poses[kept].axisZ.y = atof(strtok(NULL, " "));
                list->poses[kept].axisY.x = atof(strtok(NULL, " "));
                list->poses[kept].axisY.z = atof(strtok(NULL, " "));
                list->poses[kept].axisY.y = atof(strtok(NULL, " "));
                list->poses[kept].position.x = atof(strtok(NULL, " "));
                list->poses[kept].position.z = atof(strtok(NULL, " "));
                list->poses[kept].position.y = atof(strtok(NULL, " "));
                kept++;
            }
        }
        frame++;
    }
    delete file;
    if (frame < motion->frameCount) {
        motion->frameCount = frame;
        motion->frames = (MotionPoseList*)DebugRealloc(motion->frames, frame * sizeof(MotionPoseList), __FILE__, 554);
    }
    return 1;
}

// Case-insensitive name lookup; the second argument is unused.
Motion* MotionManager::Find(const char* name, int unused)
{
    for (int i = 0; i < count; i++) {
        if (_stricmp(motions[i]->name, name) == 0)
            return motions[i];
    }
    return NULL;
}

// Reads the .VUT node table once. Each line names a node, the name to give it
// and an optional flag: the motions turn the listed nodes, and move the ones
// flagged 'T' as well.
void Character::LoadVut()
{
    char line[0x100];
    if (vutLoaded)
        return;
    FileStream* file = new(__FILE__, 619) FileStream(g_ResourceManager);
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
            char* name = strtok(NULL, "=, \n");
            int nameLen = strlen(name);
            int count = nameLen > 0x31 ? 0x31 : nameLen;
            strncpy(nodeNames[node].name, name, count);
            nodeNames[node].name[count] = 0;
            nodeNames[node].applyTranslation = 0;
            nodeNames[node].applyRotation = 1;
            char* flag = strtok(NULL, "=, \n");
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

// Reads the .MIR file of node pairs into the mirror map, each pair both ways.
void Character::LoadMir()
{
    char line[0x100];
    FileStream* file = new(__FILE__, 669) FileStream(g_ResourceManager);
    int len = strlen(contentDirectory);
    int copyLength = len > 0xff ? 0xff : len;
    strncpy(line, contentDirectory, copyLength);
    line[copyLength] = 0;
    strcat(line, mirFilename);
    if (!file->Open(line, "r", 0)) {
        delete file;
        return;
    }
    mirrorMap = (int*)operator new(nodeCount << 2, __FILE__, 683);
    while (file->ReadLine(line, 0xff)) {
        _strupr(line);
        int node = FindNode(strtok(line, "=,"));
        int mirror = FindNode(strtok(NULL, "=, \n"));
        mirrorMap[node] = mirror;
        mirrorMap[mirror] = node;
    }
    delete file;
}

// Loads the .slt sections "MOTION 1".."MOTION n" through the manager.
int Character::LoadMotions()
{
    char section[0x50];
    currentMotion = NULL;
    if (motionCount == 0)
        return 0;
    if (keepMotions)
        motions = (Motion**)DebugMalloc(motionCount * 4, __FILE__, 722);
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

Character::Character(int flags)
    : GameObject(flags)
{
    motionStopped = 1;
    motionCount = 0;
    currentMotion = NULL;
    currentFrame = NULL;
    motionTime = 0.0f;
    blendFromMotion = NULL;
    lastFrameTime = 0.0f;
    lastFrame = NULL;
    blendFromTime = 0.0f;
    blendActive = 0;
    strcpy(sltPath, "");
    strcpy(vutFilename, "");
    strcpy(mirFilename, "");
    strcpy(contentDirectory, "");
    poseList.poses = NULL;
    poseList.frameIndex = 0;
    lastFrame = NULL;
    vutLoaded = 0;
    motions = NULL;
    blendDuration = 0.0f;
    chr_field_0x38 = 0;
    mirrorMap = NULL;
    keepMotions = 1;
}

// Passes the render context on to GameObject; the second argument is unused.
void Character::SetCharacterRenderContext(int renderContext, int unused)
{
    GameObject::SetRenderContext((RenderTarget*)renderContext);
}

// Reads the "General info" keys of the .slt file, builds the node tables and
// loads the motions.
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

// Frees the rest pose and gives the motions back to the manager.
Character::~Character()
{
    currentMotion = NULL;
    currentFrame = NULL;
    if (poseList.poses)
        DebugFree(poseList.poses, __FILE__, 823);
    if (motions) {
        for (int i = 0; i < motionCount; i++)
            g_pMotionManager->Release(motions[i]);
        DebugFree(motions, __FILE__, 835);
    }
}

// The model and pose hooks, which do nothing by default;
// D3DIMSoultreeCharacter overrides all five. First the hooks without an
// argument.
//! order: these three are identical-code folds, so their place is unknown -> ORIGINAL_UNITS.md#definition-order
void Character::BuildModel() {}
void Character::CaptureRestPose() {}
void Character::DumpNodeTransforms() {}

// The hooks with one argument, which they ignore.
//! order: these two are identical-code folds, so their place is unknown -> ORIGINAL_UNITS.md#definition-order
void Character::CaptureFramePoses(MotionPoseList*) {}
void Character::CopyModelFrom(int) {}

// Stores the current node pose of every frame of 'motion', one CaptureFramePoses
// call per frame.
void Character::CaptureMotion(Motion* motion)
{
    ApplyRestPose();
    motion->captured = 1;
    for (int i = 0; i < motion->frameCount; i++)
        CaptureFramePoses(&motion->frames[i]);
}

// Sorts the pose records of every frame of 'motion'.
void Character::SortMotion(Motion* motion)
{
    for (int i = 0; i < motion->frameCount; i++)
        SortPoseList(&motion->frames[i]);
    motion->sorted = 1;
}

// Sorts a pose list by descending node index.
void Character::SortPoseList(void* poseList)
{
    MotionPoseList* list = (MotionPoseList*)poseList;
    qsort(list->poses, list->count, sizeof(CharacterPose), ComparePoses);
}

// Looks a motion up by name in the global manager.
Motion* Character::FindMotion(const char* name, int unused)
{
    return g_pMotionManager->Find(name, unused);
}

// Row of the node called 'name' (case-insensitive), 0xff when there is none.
unsigned char Character::FindNode(const char* name)
{
    for (int i = 0; i != nodeCount; i++) {
        if (_stricmp(nodeNames[i].name, name) == 0)
            return (unsigned char)i;
    }
    return 0xff;
}

// Empty in Character: D3DIMSoultreeCharacter applies the poses to its nodes.
void Character::ApplyPose(const CharacterPose* pose, const int* rowMask)
{
}

void Character::ApplyMirroredPose(const CharacterPose* pose, const int* rowMask)
{
}

void Character::ApplyFullPose(const CharacterPose* pose, const int* rowMask)
{
}

// Clamps *value to [low, high].
inline void ClampFloat(float low, float high, float* value)
{
    if (*value < low) {
        *value = low;
        return;
    }
    if (*value > high)
        *value = high;
}

// The cubic ease 3x^2 - 2x^3 of a blend weight.
//! codegen: the float copy through a double expression -> MOTNCTRL.md#smoothstep
inline float SmoothStep(float x)
{
    float t = (float)(x * 1.0);
    return (3.0f - (t + t)) * t * t;
}

// AdvanceMotion's pose blend, the steps of InterpolatePose. The weighted sums at
// the end are never used.
//! retail-quirk: the unused weighted sums -> MOTNCTRL.md#blendpose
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

// Per-frame playback. Advances the current motion by dt (a finished motion that
// does not loop sets motionStopped and returns 0), then applies every pose of the
// current frame through ApplyPose, or ApplyMirroredPose when mirror is set. While
// a blend is active each pose is blended from the frame applied last, with a
// smoothstep weight over blendDuration. Returns the frame number.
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

// The dot product, squared length and unit vector of PoseRotation.
//! codegen: the out-of-line dot product, (y + x) + z -> MOTNCTRL.md#unitvector
inline float PoseDot(const Vec3& a, const Vec3& b)
{
    return Vec3DotCall(&a, &b);
}

//! codegen: one inline level more -> MOTNCTRL.md#unitvector
inline float PoseLengthSquared(const Vec3& v)
{
    return PoseDot(v, v);
}

// A vector of length 1 comes back as it is.
//! codegen: the named inverse length and the else block -> MOTNCTRL.md#unitvector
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

// Rotation of 'angle' radians about (x, y, z), for row vectors, with no
// translation (BoundingBoxTreeBuild.cpp).
void AxisAngleMatrix(Matrix4* m, float x, float y, float z, float angle);


// AdvanceMotionInterpolated's pose blend in the playback loop, the steps of
// InterpolatePose. The weighted sums go into 'linear', which nothing reads, and
// the other poses are never used.
//! retail-quirk: the unused poses and weighted sums -> MOTNCTRL.md#blendpose7
inline void BlendPose7(CharacterPose* a, CharacterPose* b, CharacterPose* out, float t)
{
    ClampFloat(0.0f, 1.0f, &t);
    float s = 1.0f - t;
    out->nodeIndex = a->nodeIndex;
    out->hasPose = a->hasPose;
    CharacterPose linear, unused1, unused2, unused3;
    out->axisZ = Vec3Normalize(a->axisZ + (b->axisZ - a->axisZ) * t);
    out->axisY = Vec3Normalize(a->axisY + (b->axisY - a->axisY) * t);
    out->position = a->position + (b->position - a->position) * t;
    Vec3 axisX = CrossProduct(out->axisZ, out->axisY);
    out->axisY = CrossProduct(axisX, out->axisZ);
    linear.axisZ = a->axisZ * s + b->axisZ * t;
    linear.axisY = a->axisY * s + b->axisY * t;
    linear.position = a->position * s + b->position * t;
}

// The blend loop's copy of BlendPose7, with five poses.
//! retail-quirk: the unused poses and weighted sums -> MOTNCTRL.md#blendpose7b
inline void BlendPose7B(CharacterPose* a, CharacterPose* b, CharacterPose* out, float t)
{
    ClampFloat(0.0f, 1.0f, &t);
    float s = 1.0f - t;
    out->nodeIndex = a->nodeIndex;
    out->hasPose = a->hasPose;
    CharacterPose unused1, linear, unused2, unused3, unused4;
    out->axisZ = Vec3Normalize(a->axisZ + (b->axisZ - a->axisZ) * t);
    out->axisY = Vec3Normalize(a->axisY + (b->axisY - a->axisY) * t);
    out->position = a->position + (b->position - a->position) * t;
    Vec3 axisX = CrossProduct(out->axisZ, out->axisY);
    out->axisY = CrossProduct(axisX, out->axisZ);
    linear.axisZ = a->axisZ * s + b->axisZ * t;
    linear.axisY = a->axisY * s + b->axisY * t;
    linear.position = a->position * s + b->position * t;
}


// Pose helpers, defined after AdvanceMotionInterpolated.
void RotatePose(CharacterPose* src, CharacterPose* dst, Vec3 axis, float angle);
void PoseRotation(CharacterPose* a, CharacterPose* b, Vec3* axis, float* angle);
void InterpolatePose(CharacterPose* a, CharacterPose* b, CharacterPose* out, float t);

// Pose b carried on past the last frame pair (a, b) by t seconds at fps: the
// rotation from a to b scaled to the elapsed frames and, when the node applies
// translation, the frame's movement likewise.
//! codegen: the playback loop's extrapolation as an inline helper -> MOTNCTRL.md#extrapolatepose7
inline void ExtrapolatePose7(CharacterPose* a, CharacterPose* b, CharacterPose* out, int flag, float t, int fps)
{
    Vec3 axis;
    float angle;
    PoseRotation(a, b, &axis, &angle);
    float ffps = (float)fps;
    out->hasPose = a->hasPose;
    // the rotation takes fps at full precision, the translation ffps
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


// Per-frame playback with sub-frame interpolation. AdvanceClamped advances the
// current motion; every pose is interpolated between the two frames around the
// cursor (or, past the last frame, carried on by the rotation and movement of
// the last frame pair) and applied through ApplyPose, or ApplyMirroredPose when
// mirror is set. While a blend is active the blend-from motion is advanced the
// same way and the two poses are blended with a smoothstep weight over
// blendDuration; nodes that apply translation keep the blend-from pose. At the
// end a looping motion starts again through BlendToMotion, and one that does not
// loop sets motionStopped. Returns the frame number, or 0.
//! nonmatching -> MOTNCTRL.md#advancemotioninterpolated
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
                    // each step rounded to float before the next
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


// *dst = *src rotated by 'angle' about 'axis'. The pose's axes and position form
// a matrix (row 0 the cross product of axisY and axisZ), which is multiplied by
// the rotation; the position is copied unchanged.
//! nonmatching -> MOTNCTRL.md#rotatepose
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


// The rotation taking pose a's axes to pose b's, as an axis and an angle. It
// turns a's axisY onto b's when they differ, otherwise a's axisZ onto b's;
// identical axes give the axis (0, 0, 1) and the angle 0.
//! codegen: the named constants and the axisZ references -> MOTNCTRL.md#poserotation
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


// The squared length and unit vector of InterpolatePose.
//! codegen: the out-of-line dot product, (y + x) + z -> MOTNCTRL.md#interpolatepose
inline float InterpolatedLengthSquared(const Vec3& v)
{
    return Vec3DotCall(&v, &v);
}

//! codegen: UnitVector one inline level shallower -> MOTNCTRL.md#interpolatepose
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

// *out = the blend of poses a and b at t, clamped to [0, 1]: the axes and the
// position are interpolated linearly (the axes renormalised), then axisY is made
// orthogonal to axisZ again. The weighted sums at the end are never used.
//! retail-quirk: the unused weighted sums -> MOTNCTRL.md#interpolatepose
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

// Applies every pose of 'list' through ApplyPose.
void Character::ApplyPoseList(MotionPoseList* list, const int* rowMask)
{
    for (int i = 0; i < list->count; i++)
        ApplyPose(&list->poses[i], rowMask);
}

// Applies every pose of 'list' through ApplyFullPose.
void Character::ApplyFullPoseList(MotionPoseList* list, const int* rowMask)
{
    for (int i = 0; i < list->count; i++)
        ApplyFullPose(&list->poses[i], rowMask);
}

// Applies the rest pose list.
void Character::ApplyRestPose()
{
    ApplyFullPoseList(&poseList, NULL);
}

// Switches to the motion called 'name'.
void Character::SetMotionByName(const char* name)
{
    SetMotion(g_pMotionManager->Find(name, 1));
}

// Switches to 'motion' at its first frame without blending.
void Character::SetMotion(Motion* motion)
{
    motionStopped = 0;
    currentMotion = motion;
    currentFrame = motion->frames;
    blendActive = 0;
}

// Blends to 'motion' over its own transition time.
void Character::BlendToMotion(Motion* motion)
{
    BlendToMotion(motion, motion->transitionTime);
}

// Blends from the current motion to 'motion' over 'time' when blending is enabled and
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

// Samples 'handle' (a Motion*) at 'phase' and applies that frame's pose list.
//! codegen: frame only receives the rounded position -> MOTNCTRL.md#applymotionatphase
void Character::ApplyMotionAtPhase(int handle, float phase)
{
    Motion* motion = reinterpret_cast<Motion*>(handle);
    int frame;
    FloatToIntFistp((motion->frameCount - 1) * phase - 0.5f, &frame);
    currentMotion = motion;
    currentFrame = &motion->frames[frame];
    ApplyPoseList(currentFrame, NULL);
}

// ApplyMotionBlendAtPhase's interpolation of the first motion, the steps of
// InterpolatePose through the vector calls. The weighted sums at the end are
// never used.
//! retail-quirk: the unused weighted sums -> MOTNCTRL.md#blendfirst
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

// Blends two motions sampled at 'phase', giving the first one 'weight'. The
// first motion becomes the current one.
//! nonmatching -> MOTNCTRL.md#applymotionblendatphase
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
        ApplyPose(&result, NULL);
    }
}

// BlendFirst for ApplyFourMotionBlendAtPhase, which expands it for its first two
// motions. The poses and the weighted sums are never used.
//! retail-quirk: the unused poses and weighted sums -> MOTNCTRL.md#blendfirst4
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
    // weighted sums that nothing reads, each product and sum in its own temporary
    Vec3 waz, wbz, sumz, way, wby, sumy, wap, wbp, sump;
    linear.axisZ = *Vec3AddCall(&sumz, Vec3ScaleCall(&waz, &a->axisZ, s), Vec3ScaleCall(&wbz, &b->axisZ, t));
    linear.axisY = *Vec3AddCall(&sumy, Vec3ScaleCall(&way, &a->axisY, s), Vec3ScaleCall(&wby, &b->axisY, t));
    linear.position = *Vec3AddCall(&sump, Vec3ScaleCall(&wap, &a->position, s), Vec3ScaleCall(&wbp, &b->position, t));
}

// Blends four motions sampled at one phase, for the rider's and the bike's
// poses: a with b and c with d, giving a and c 'weight', then the two pairs,
// giving the first 'lean'. The first motion becomes the current one.
//! nonmatching -> MOTNCTRL.md#applyfourmotionblendatphase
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
        ApplyPose(&result, NULL);
    }
}

// Copies another character's motion state, file names, node model
// (CopyModelFrom) and rest pose list.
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
    poseList.poses = (CharacterPose*)DebugMalloc(poseList.count * sizeof(CharacterPose), __FILE__, 1413);
    for (int i = 0; i < poseList.count; i++)
        poseList.poses[i] = source->poseList.poses[i];
    vutLoaded = 1;
    ApplyRestPose();
}

// Frees a motion's frames and the motion.
void FreeMotion(Motion* motion)
{
    if (motion->frames) {
        for (int i = 0; i < motion->frameCount; i++)
            DebugFree(motion->frames[i].poses, __FILE__, 1445);
        DebugFree(motion->frames, __FILE__, 1447);
    }
    delete motion;
}
