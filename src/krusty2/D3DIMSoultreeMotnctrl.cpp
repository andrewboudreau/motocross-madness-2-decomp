// D3DIMSoultreeMotnctrl.cpp
//
// The character as a D3DIM scene model: loading it from its .slt resource,
// building its model and node table, and setting the nodes from the poses.
#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#include "core/DebugAlloc.h"
#include "TextureLoader.h"
#include "CollisionObject.h"
#include "Math3D.h"
#include "D3DIMSoultreeCharacter.h"
#include "SoultreeObject.h"
#include "MotionPose.h"
#include "SoultreePhysicsObject.h"

extern "C" char* _strupr(char*);

// Writes a row for 'node', then one for each following sibling, then recurses
// into the first child of 'node' and of each sibling; returns the next free row.
//! codegen: the first row clears its flags first, the others last -> D3DIMSOULTREEMOTNCTRL.md#fillnodenames
int FillNodeNames(int index, NodeNameEntry* table, SoultreeObject* node)
{
    table[index].node = node;
    table[index].applyTranslation = 0;
    table[index].applyRotation = 0;
    _strupr(node->name);
    int len = strlen(node->name);
    int count = len > 0x31 ? 0x31 : len;
    strncpy(table[index].name, node->name, count);
    table[index].name[count] = 0;
    index++;
    for (SoultreeObject* n = node->nextSibling; n; n = n->nextSibling) {
        table[index].node = n;
        _strupr(n->name);
        len = strlen(n->name);
        count = len > 0x31 ? 0x31 : len;
        strncpy(table[index].name, n->name, count);
        table[index].name[count] = 0;
        table[index].applyTranslation = 0;
        table[index].applyRotation = 0;
        index++;
    }
    if (node->firstChild)
        index = FillNodeNames(index, table, node->firstChild);
    for (SoultreeObject* m = node->nextSibling; m; m = m->nextSibling) {
        if (m->firstChild)
            index = FillNodeNames(index, table, m->firstChild);
    }
    return index;
}

#include "ResourceManager.h"

#include "SoultreeMaterial.h"

D3DIMSoultreeCharacter::D3DIMSoultreeCharacter(int flags) : GameObject(1), Character(flags)
{
    modelNode = NULL;
    sltFileName[0] = 0;
    d3d_field_0x1f4[0] = 0;
    d3d_field_0x1f4[1] = 0;
    d3d_field_0x1f4[2] = 0;
    d3d_field_0x1f4[3] = 0;
    loadTextures = NULL;
    nodeNames = NULL;
}

// LoadCharacter reads the clock before and after the load; the times are not used.
unsigned int ReadClock();                                // timeGetTime at a 1 ms timer period

#include "FileStream.h"
#include "Parameterblocks.h"

// Loads a character from the resource 'path'. The file name is looked up in the
// resource manager: a character loaded from it before is copied through
// CopyStateFrom, otherwise the .slt file is read and this character becomes the
// item's object. Returns the GameObject, or 0 when the lookup fails (the
// character has then released itself).
GameObject* D3DIMSoultreeCharacter::LoadCharacter(RenderTarget* context, const char* path, const LightManager* lights,
                                                       const TextureContext* textures, int useOptions, int unused)
{
    char drive[4];
    char fname[0x100];
    char ext[0x100];
    char dir[0x100];
    ReadClock();
    SetCharacterRenderContext(context, unused);
    loadLights = lights;
    loadUseOptions = useOptions;
    if (textures) {
        TextureContext* copy = (TextureContext*)DebugMalloc(sizeof(TextureContext), __FILE__, 100);
        loadTextures = copy;
        *copy = *textures;
    }
    FileStream* file = new(__FILE__, 104) FileStream(g_ResourceManager);
    _splitpath(path, drive, dir, fname, ext);
    strcat(fname, ext);
    ResourceItem* entry = g_ResourceManager->FindItem(fname, 0);
    if (!entry) {
        g_ResourceManager->AddLooseFile(fname, path);
        entry = g_ResourceManager->FindItem(fname, 0);
        if (!entry) {
            Release();
            delete file;
            return NULL;
        }
    }
    if (entry->object) {
        entry->AddRef();
        CopyStateFrom((int)entry->object);
        ReadClock();
        delete file;
        return this;
    }
    file->Open(fname, "rb", 0);
    file->SetBufferSize(0x4000);
    int len = strlen(path);
    int copyLength = len > 0x4f ? 0x4f : len;
    strncpy(sltPath, path, copyLength);
    sltPath[copyLength] = 0;
    sltFile = new(__FILE__, 165) ParameterBlock();
    sltFile->Attach(file, 0, 1);
    sltFile->SelectSection("General info");
    sltFile->ReadString("SLTFile", sltFileName, -1);
    LoadFromSlt();
    delete sltFile;
    g_ResourceManager->SetItemObject(entry, this);
    delete file;
    ReadClock();
    return this;
}

// Frees the copied texture context and the node table and clears this character
// from its resource item.
D3DIMSoultreeCharacter::~D3DIMSoultreeCharacter()
{
    if (loadTextures)
        DebugFree(loadTextures, __FILE__, 196);
    if (nodeNames)
        operator delete(nodeNames);
    void* entry = g_ResourceManager->FindItemByObject(this);
    if (entry)
        g_ResourceManager->SetItemObject(entry, NULL);
}

// The scene model (a D3DIMSoultreeObject) as this file uses it, and its materials.
class ModelObject : public QuadTreeObject, public GameObject {
public:
    virtual void ModelSlot2();
    virtual void ModelSlot3();
    virtual void ModelSlot4();
    virtual void ModelSlot5();
    virtual void ModelSlot6();
    virtual void CopyFrom(ModelObject* source);  // copies the node tree of 'source'
    virtual void ModelSlot8();
    // Loads the model 'name'.
    virtual void Load(RenderTarget* owner, const char* name, const LightManager* lights, const TextureContext* textures, int useOptions);
    char pad_0x38[0x240 - 0x38];
    int textureManager;                          // these three go to each material
    int textureFormat;
    TextureContext textureOptions;
    char pad_0x260[0x274 - 0x260];               // the modifier lists
    int lodCount;
    char pad_0x278[0x280 - 0x278];
    int autoLodDistances;
    int pad_0x284;
    int useAutoLod;
    int lodTable;
    SoultreeMaterial** items;                           // itemCount materials
    int itemCount;
    char pad_0x298[0x2d8 - 0x298];
};

// Builds the model: a frame named "Base Character Frame", then the
// character model (contentDirectory plus sltFileName), whose materials are
// copied onto the frame and whose node tree goes below it. Then builds the node
// table and reads the .MIR and .VUT files.
void D3DIMSoultreeCharacter::BuildModel()
{
    char name[0x104];
    int len = strlen(contentDirectory);
    int copyLength = len > 0x103 ? 0x103 : len;
    strncpy(name, contentDirectory, copyLength);
    name[copyLength] = 0;
    strcat(name, sltFileName);

    ModelObject* frame = reinterpret_cast<ModelObject*>(new(__FILE__, 214) D3DIMSoultreeObject(isEnabled));
    modelNode = (SoultreeObject*)frame;
    frame->Load(renderContext, "", loadLights, loadTextures, 1);
    GameObject* frameChild = (ModelObject*)modelNode;
    AppendChild(frameChild, -1);
    modelNode->RegisterNode();
    len = strlen("Base Character Frame");
    copyLength = len > 0x7f ? 0x7f : len;
    strncpy(modelNode->name, "Base Character Frame", copyLength);
    modelNode->name[copyLength] = 0;

    ModelObject* loaded = reinterpret_cast<ModelObject*>(new(__FILE__, 223) D3DIMSoultreeObject(isEnabled));
    loaded->Load(renderContext, name, loadLights, loadTextures, loadUseOptions);
    ((SoultreeObject*)loaded)->UnregisterNode();
    void* owner = g_ResourceManager->FindItemByObject(loaded);
    if (owner)
        g_ResourceManager->SetItemObject(owner, NULL);
    ((ModelObject*)modelNode)->itemCount = loaded->itemCount;
    ((ModelObject*)modelNode)->items =
        (SoultreeMaterial**)DebugMalloc(((ModelObject*)modelNode)->itemCount << 2, __FILE__, 235);
    for (int i = 0; i < ((ModelObject*)modelNode)->itemCount; i++) {
        ((ModelObject*)modelNode)->items[i] = new(__FILE__, 237) SoultreeMaterial(1);
        ((ModelObject*)modelNode)->items[i]->Attach(static_cast<RenderTarget*>(renderContext),
                &((ModelObject*)modelNode)->textureOptions,
                reinterpret_cast<TextureMapManager*>(((ModelObject*)modelNode)->textureManager),
                                                  ((ModelObject*)modelNode)->textureFormat);
        AppendChild(((ModelObject*)modelNode)->items[i], -1);
        ((ModelObject*)modelNode)->items[i]->CopyFrom(loaded->items[i]);
        loaded->items[i]->Release();
    }
    ((ModelObject*)modelNode)->lodTable = loaded->lodTable;
    loaded->lodTable = 0;
    modelNode->AddChild((SoultreeObject*)loaded);
    ((ModelObject*)modelNode)->lodCount = loaded->lodCount;
    ((ModelObject*)modelNode)->autoLodDistances = loaded->autoLodDistances;
    ((ModelObject*)modelNode)->useAutoLod = loaded->useAutoLod;
    loaded->autoLodDistances = 0;
    nodeCount = modelNode->CountNodes();
    nodeNames = (NodeNameEntry*)operator new(nodeCount << 6, __FILE__, 256);
    FillNodeNames(0, nodeNames, modelNode);
    LoadMir();
    LoadVut();
}

// Copies the other character's model file name, then Character's state. 'other'
// is another D3DIMSoultreeCharacter.
void D3DIMSoultreeCharacter::CopyStateFrom(int other)
{
    D3DIMSoultreeCharacter* src = (D3DIMSoultreeCharacter*)other;
    int len = strlen(src->sltFileName);
    int copyLength = len > 0x4f ? 0x4f : len;
    strncpy(sltFileName, src->sltFileName, copyLength);
    sltFileName[copyLength] = 0;
    Character::CopyStateFrom(other);
}

// Clones the other character's node model and makes it a child of this object,
// then builds the node table, reads the .MIR and .VUT files and registers the
// model's nodes again.
void D3DIMSoultreeCharacter::CopyModelFrom(int other)
{
    SoultreeObject* source = ((D3DIMSoultreeCharacter*)other)->modelNode;
    ModelObject* model = reinterpret_cast<ModelObject*>(new(__FILE__, 278) D3DIMSoultreeObject(1));
    modelNode = (SoultreeObject*)model;
    ((ModelObject*)modelNode)->CopyFrom((ModelObject*)source);
    GameObject* child = (ModelObject*)modelNode;
    AppendChild(child, -1);
    nodeCount = modelNode->CountNodes();
    nodeNames = (NodeNameEntry*)operator new(nodeCount << 6, __FILE__, 283);
    FillNodeNames(0, nodeNames, modelNode);
    LoadMir();
    LoadVut();
    modelNode->RegisterNode();
}

// Captures the current pose of every node but the root into poseList, in each
// node's parent space.
//! codegen: the node table through a named reference -> D3DIMSOULTREEMOTNCTRL.md#capturerestpose
void D3DIMSoultreeCharacter::CaptureRestPose()
{
    NodeNameEntry*& names = nodeNames;
    int count = nodeCount;
    poseList.count = count - 1;
    if (poseList.poses == NULL)
        poseList.poses = (CharacterPose*)DebugMalloc(count * 0x2c - 1, __FILE__, 301);
    for (int i = 0; i < nodeCount - 1; i++) {
        poseList.poses[i].nodeIndex = i + 1;
        poseList.poses[i].hasPose = 1;
        SoultreeObject* node = names[i + 1].node;
        SoultreeObject* parent = node->parent;
        Vec3 position;
        Vec3 axisZ;
        Vec3 axisY;
        node->GetPositionIn(parent, &position);
        node->GetAxesIn(parent, &axisZ, &axisY);
        poseList.poses[i].position = position;
        poseList.poses[i].axisZ = axisZ;
        poseList.poses[i].axisY = axisY;
    }
    SortPoseList(&poseList);
}

// Refreshes every record of the list from the live nodes. The records are first
// applied through ApplyPose, last to first, then each is overwritten with its
// node's current pose.
void D3DIMSoultreeCharacter::CaptureFramePoses(MotionPoseList* list)
{
    for (int i = list->count - 1; i >= 0; i--)
        ApplyPose(&list->poses[i], NULL);
    for (int j = 0; j < list->count; j++) {
        SoultreeObject* node = nodeNames[list->poses[j].nodeIndex].node;
        Vec3 position;
        Vec3 axisZ;
        Vec3 axisY;
        node->GetPosition(&position);
        node->GetAxes(&axisZ, &axisY);
        list->poses[j].hasPose = 1;
        list->poses[j].axisZ = axisZ;
        list->poses[j].axisY = axisY;
        list->poses[j].position = position;
    }
}

// Like ApplyFullPose, but turns and moves the node only as its row's
// applyRotation and applyTranslation allow.
void D3DIMSoultreeCharacter::ApplyPose(const CharacterPose* pose, const int* rowMask)
{
    if (rowMask && rowMask[pose->nodeIndex] == 0)
        return;
    SoultreeObject* node = nodeNames[pose->nodeIndex].node;
    if (pose->hasPose) {
        if (nodeNames[pose->nodeIndex].applyRotation)
            node->SetAxesPtr(&pose->axisZ, &pose->axisY, 0, 1);
        if (nodeNames[pose->nodeIndex].applyTranslation)
            node->SetPositionVec3(pose->position);
    } else {
        if (nodeNames[pose->nodeIndex].applyRotation)
            node->SetAxesIn(modelNode, &pose->axisZ, &pose->axisY, 0, 1);
        if (nodeNames[pose->nodeIndex].applyTranslation)
            node->TranslateIn(modelNode, pose->position);
    }
}

// The mirrored ApplyPose: the node comes from the mirror map, and the x
// components of both axes and of the position are negated. The row's
// applyRotation and applyTranslation are still read from the unmapped row.
void D3DIMSoultreeCharacter::ApplyMirroredPose(const CharacterPose* pose, const int* rowMask)
{
    if (rowMask && rowMask[pose->nodeIndex] == 0)
        return;
    NodeNameEntry* table = nodeNames;
    int mirrored = mirrorMap[pose->nodeIndex];
    SoultreeObject* node = table[mirrored].node;
    Vec3 axisZ;
    Vec3 axisY;
    axisZ.x = -pose->axisZ.x;
    axisZ.y = pose->axisZ.y;
    axisZ.z = pose->axisZ.z;
    axisY.x = -pose->axisY.x;
    axisY.y = pose->axisY.y;
    axisY.z = pose->axisY.z;
    if (pose->hasPose) {
        if (table[pose->nodeIndex].applyRotation)
            node->SetAxesPtr(&axisZ, &axisY, 0, 1);
        if (nodeNames[pose->nodeIndex].applyTranslation) {
            Vec3 position;
            position.x = -pose->position.x;
            position.y = pose->position.y;
            position.z = pose->position.z;
            node->TranslateIn(modelNode, position);
        }
    } else {
        if (table[pose->nodeIndex].applyRotation)
            node->SetAxesIn(modelNode, &axisZ, &axisY, 0, 1);
        if (nodeNames[pose->nodeIndex].applyTranslation) {
            Vec3 position;
            position.x = -pose->position.x;
            position.y = pose->position.y;
            position.z = pose->position.z;
            node->TranslateIn(modelNode, position);
        }
    }
}

// Applies a pose record to its node. 'rowMask' is an optional per-row enable
// mask indexed by the record's node index.
void D3DIMSoultreeCharacter::ApplyFullPose(const CharacterPose* pose, const int* rowMask)
{
    if (rowMask && rowMask[pose->nodeIndex] == 0)
        return;
    SoultreeObject* node = nodeNames[pose->nodeIndex].node;
    if (pose->hasPose) {
        node->SetAxesPtr(&pose->axisZ, &pose->axisY, 0, 1);
        node->SetPosition(pose->position);
    } else {
        node->SetAxesIn(modelNode, &pose->axisZ, &pose->axisY, 0, 1);
        node->TranslateIn(modelNode, pose->position);
    }
}

// Formats a "Position/Orientation Data" line per node into a local buffer.
//! retail-quirk: the text is never output -> D3DIMSOULTREEMOTNCTRL.md#dumpnodetransforms
void D3DIMSoultreeCharacter::DumpNodeTransforms()
{
    for (int i = 0; i < nodeCount; i++) {
        char text[0x100];
        Vec3 position;
        Vec3 look;
        Vec3 up;
        nodeNames[i].node->UpdateWorldMatrix();
        nodeNames[i].node->GetPositionIn(NULL, &position);
        nodeNames[i].node->GetAxesIn(NULL, &look, &up);
        sprintf(text, "Position/Orientation Data %s XPos:%f YPos:%f ZPos:%f UpX:%f UpY:%f UpZ:%f LookX:%f LookY:%f LookZ:%f\n",
                nodeNames[i].node->name, position.x, position.y, position.z, up.x, up.y, up.z,
                look.x, look.y, look.z);
    }
}

//! retail-quirk: an override that only passes on to GameObject -> D3DIMSOULTREEMOTNCTRL.md#enable
void D3DIMSoultreeCharacter::Enable()
{
    GameObject::Enable();
}

// Runs GameObject's Disable, then clears the four words the constructor also
// clears.
void D3DIMSoultreeCharacter::Disable()
{
    GameObject::Disable();
    d3d_field_0x1f4[0] = 0;
    d3d_field_0x1f4[1] = 0;
    d3d_field_0x1f4[2] = 0;
    d3d_field_0x1f4[3] = 0;
}
