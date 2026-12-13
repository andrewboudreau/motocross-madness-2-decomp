// MorphBastardModifier.cpp
//
// The morph modifier: reads the morph parameter file, measures the controller
// joints' angles each frame and blends the matching vertex deltas into a copy of
// the mesh.

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "MorphBastardModifier.h"
#include "D3DIMSoulTree.h"

#include "DebugAlloc.h"
#include "Parameterblocks.h"
#include "TextureMap.h"
#include "ResourceEntry.h"

// The zero vector and the three unit axes; this file uses the zero vector.
static const Vector3 kVec3Zero = Vector3(0.0f, 0.0f, 0.0f);
static const Vector3 kVec3XAxis = Vector3(1.0f, 0.0f, 0.0f);
static const Vector3 kVec3YAxis = Vector3(0.0f, 1.0f, 0.0f);
static const Vector3 kVec3ZAxis = Vector3(0.0f, 0.0f, 1.0f);

// The vector and matrix helpers that the y and z blocks of ControllerAngles call;
// its x block writes them out with the inline copies below.
float FastInvSqrt(float x);                                          // 1 / sqrt(x) (FastMath.cpp)
float Vec3Dot(const Vector3* a, const Vector3* b);                   // a.b
Vector3 CrossProduct(const Vector3* a, const Vector3* b);            // a x b
Vector3 GetMatrixRow(const Matrix4* m, int row);                     // row of m
void AxisAngleMatrix(Matrix4* out, float x, float y, float z, float angle);
void CollisionMatrixMultiply(Matrix4* out, const Matrix4* a, const Matrix4* b);

// Vector3's constructor, out of line.
//! codegen: the constructor called, not expanded -> MORPHBASTARDMODIFIER.md#controllerangles
struct MbVector3Call : Vector3 {
    MbVector3Call(float x, float y, float z);
};

// *out = b * a: MatrixMultiply written out inline, both operands by value.
//! codegen: by value, so only the operand that is also the output gets copied -> MORPHBASTARDMODIFIER.md#controllerangles
static inline void MbMultiply(Matrix4* out, Matrix4 a, Matrix4 b)
{
    out->_11 = a._11 * b._11 + a._21 * b._12 + a._31 * b._13 + a._41 * b._14;
    out->_12 = a._12 * b._11 + a._22 * b._12 + a._32 * b._13 + a._42 * b._14;
    out->_13 = a._13 * b._11 + a._23 * b._12 + a._33 * b._13 + a._43 * b._14;
    out->_14 = a._14 * b._11 + a._24 * b._12 + a._34 * b._13 + a._44 * b._14;
    out->_21 = a._11 * b._21 + a._21 * b._22 + a._31 * b._23 + a._41 * b._24;
    out->_22 = a._12 * b._21 + a._22 * b._22 + a._32 * b._23 + a._42 * b._24;
    out->_23 = a._13 * b._21 + a._23 * b._22 + a._33 * b._23 + a._43 * b._24;
    out->_24 = a._14 * b._21 + a._24 * b._22 + a._34 * b._23 + a._44 * b._24;
    out->_31 = a._11 * b._31 + a._21 * b._32 + a._31 * b._33 + a._41 * b._34;
    out->_32 = a._12 * b._31 + a._22 * b._32 + a._32 * b._33 + a._42 * b._34;
    out->_33 = a._13 * b._31 + a._23 * b._32 + a._33 * b._33 + a._43 * b._34;
    out->_34 = a._14 * b._31 + a._24 * b._32 + a._34 * b._33 + a._44 * b._34;
    out->_41 = a._11 * b._41 + a._21 * b._42 + a._31 * b._43 + a._41 * b._44;
    out->_42 = a._12 * b._41 + a._22 * b._42 + a._32 * b._43 + a._42 * b._44;
    out->_43 = a._13 * b._41 + a._23 * b._42 + a._33 * b._43 + a._43 * b._44;
    out->_44 = a._14 * b._41 + a._24 * b._42 + a._34 * b._43 + a._44 * b._44;
}

// Row `row` of m: GetMatrixRow written out inline.
//! codegen: these two: the x block's copies of helpers the y and z blocks call -> MORPHBASTARDMODIFIER.md#controllerangles
static inline Vector3 MbRow(const Matrix4* m, int row)
{
    Vector3 v;
    v.x = m->m[row][0];
    v.y = m->m[row][1];
    v.z = m->m[row][2];
    return v;
}

// a x b: CrossProduct written out inline.
static inline Vector3 MbCross(const Vector3& a, const Vector3& b)
{
    Vector3 r;
    r.x = a.y * b.z; r.x -= a.z * b.y;
    r.y = a.z * b.x; r.y -= a.x * b.z;
    r.z = a.x * b.y; r.z -= a.y * b.x;
    return r;
}

// Normalises v, or zeroes it when its length is zero.
static inline void MbNormalizeOrZero(Vector3& v)
{
    float squared = Vec3Dot(&v, &v);
    if (squared == 0.0f) {
        v = kVec3Zero;
    } else {
        float scale = FastInvSqrt(squared);
        v.x *= scale;
        v.y *= scale;
        v.z *= scale;
    }
}

MorphBastardModifier::MorphBastardModifier(int flags)
    : D3DIMSoultreeModifier(flags)
{
    meshCopy = NULL;
    objectCount = 0;
    morphObjects = NULL;
    deltaSums = NULL;
    deltaMinimums = NULL;
    deltaMaximums = NULL;
    onFirstModifierList = 0;
}

MorphBastardModifier::~MorphBastardModifier()
{
    if (morphObjects) {
        for (int i = 0; i < objectCount; i++) {
            for (int j = 0; j < morphObjects[i].channelCount; j++) {
                for (int k = 0; k < morphObjects[i].channels[j].targetCount; k++) {
                    DebugFree(morphObjects[i].channels[j].targets[k].vertexIndices, __FILE__, 28);
                    DebugFree(morphObjects[i].channels[j].targets[k].deltas, __FILE__, 29);
                    DebugFree(morphObjects[i].channels[j].targets[k].lastWeights, __FILE__, 30);
                }
                DebugFree(morphObjects[i].channels[j].targets, __FILE__, 32);
                DebugFree(morphObjects[i].channels[j].targetNumbers, __FILE__, 33);
            }
            DebugFree(morphObjects[i].channels, __FILE__, 35);
        }
        DebugFree(morphObjects, __FILE__, 37);
    }
    DebugFree(deltaSums, __FILE__, 40);
    DebugFree(deltaMinimums, __FILE__, 41);
    DebugFree(deltaMaximums, __FILE__, 42);
    if (meshCopy) {
        delete meshCopy->vertices;
        delete meshCopy->localVertices;
        delete meshCopy->normals;
        delete meshCopy->indices;
        delete meshCopy->uvs;
    }
}

//! retail-quirk: an override that only calls GameObject's -> MORPHBASTARDMODIFIER.md#render3d
int MorphBastardModifier::Render3D()
{
    return GameObject::Render3D();
}

// The channel's rigid inverse: MorphBastardInvertRigid's transpose and negated
// translation, through a pointer, with the x term summed last in x and y.
//! codegen: a second copy, for the channel's term order and rounding -> MORPHBASTARDMODIFIER.md#loadparameterfile
inline void MorphBastardInvertRigidInPlace(Matrix4* m)
{
    float t;
    t = m->m[0][1]; m->m[0][1] = m->m[1][0]; m->m[1][0] = t;
    t = m->m[0][2]; m->m[0][2] = m->m[2][0]; m->m[2][0] = t;
    t = m->m[1][2]; m->m[1][2] = m->m[2][1]; m->m[2][1] = t;
    Vector3 p(-((m->m[3][2] * m->m[2][0] + m->m[3][1] * m->m[1][0]) + m->m[3][0] * m->m[0][0]),
              -((m->m[3][1] * m->m[1][1] + m->m[3][2] * m->m[2][1]) + m->m[3][0] * m->m[0][1]),
              -(m->m[3][0] * m->m[0][2] + m->m[3][1] * m->m[1][2] + m->m[3][2] * m->m[2][2]));
    m->m[3][0] = p.x;
    m->m[3][1] = p.y;
    m->m[3][2] = p.z;
}

// Sets the render context, then reads the morph objects, their channels and their
// targets from the .mbf parameter file at `path` (the bike loads "RiderMorph.mbf"),
// finding the nodes by name in `model`.
//! nonmatching -> MORPHBASTARDMODIFIER.md#loadparameterfile
MorphBastardModifier* MorphBastardModifier::LoadParameterFile(RenderTarget* renderContext, const char* path,
                                                                 SoultreeObject* model)
{
    float targetValue;
    char section[0x100];
    char objectName[0x100];
    char controllerName[0x100];
    int targetCount;

    D3DIMSoultreeModifier::SetRenderContext(renderContext);
    FileStream* stream =
        new (__FILE__, 73) FileStream(g_ResourceManager);
    stream->Open(path, "r", 0);
    ParameterBlock* block = new (__FILE__, 77) ParameterBlock;
    block->Attach(stream, 0, 1);
    sprintf(section, "MorphBastard Information");
    block->SelectSection(section);
    block->GetInt("NumberOfMorphBastards", 0, &objectCount);
    morphObjects = new (__FILE__, 87) MorphBastardObject[objectCount];

    for (int i = 0; i < objectCount; i++) {
        sprintf(section, "MorphBastard %i", i);
        block->SelectSection(section);
        block->ReadString("ObjectName", objectName, -1);
        SoultreeObject* node = model->FindByName(objectName);
        morphObjects[i].node = node;
        node->GetMatrixIn(NULL, &morphObjects[i].inverseRestMatrix);
        MorphBastardInvertRigid(morphObjects[i].inverseRestMatrix);
        block->GetInt("NumberOfTargets", 0, &targetCount);
        morphObjects[i].channelCount = 0;
        morphObjects[i].channels = NULL;

        for (int j = 0; j < targetCount; j++) {
            sprintf(section, "MorphBastard %i Target %i", i, j);
            block->SelectSection(section);
            block->ReadString("ControllerName", controllerName, -1);
            SoultreeObject* controller = model->FindByName(controllerName);
            int isNew = 1;
            for (int axis = 0; axis < 3; axis++) {
                int found;
                float probe;
                int channelAxis;
                if (axis == 0) {
                    channelAxis = axis;
                    found = block->ReadFloat("XAxis", &probe);
                } else if (axis == 1) {
                    channelAxis = axis;
                    found = block->ReadFloat("YAxis", &probe);
                } else if (axis == 2) {
                    channelAxis = axis;
                    found = block->ReadFloat("ZAxis", &probe);
                }
                if (!found)
                    continue;
                for (int k = 0; k < morphObjects[i].channelCount; k++) {
                    MorphBastardChannel* channel = &morphObjects[i].channels[k];
                    if (channel->controller == controller && channelAxis == channel->axis) {
                        channel->targetNumbers = (int*)DebugRealloc(
                            channel->targetNumbers, channel->targetCount * 4 + 4, __FILE__, 143);
                        channel->targetNumbers[channel->targetCount] = j;
                        channel->targetCount++;
                        isNew = 0;
                    }
                }
                if (isNew && controller) {
                    morphObjects[i].channels = (MorphBastardChannel*)DebugRealloc(
                        morphObjects[i].channels,
                        (morphObjects[i].channelCount + 1) * sizeof(MorphBastardChannel), __FILE__, 152);
                    MorphBastardChannel* channel = &morphObjects[i].channels[morphObjects[i].channelCount];
                    channel->controller = controller;
                    channel->axis = channelAxis;
                    channel->minimumValue = 0;
                    channel->maximumValue = 0;
                    channel->targetCount = 2;
                    channel->targets = NULL;
                    channel->targetNumbers = (int*)DebugMalloc(12, __FILE__, 161);
                    channel->targetNumbers[0] = -1;
                    channel->targetNumbers[1] = j;
                    channel->field_0x5c = -1;
                    controller->GetMatrixIn(NULL, &channel->inverseRestMatrix);
                    MorphBastardInvertRigidInPlace(&channel->inverseRestMatrix);
                    morphObjects[i].channelCount++;
                }
            }
        }

        for (int k = 0; k < morphObjects[i].channelCount; k++) {
            MorphBastardChannel* channel = &morphObjects[i].channels[k];
            channel->targets = (MorphBastardTarget*)DebugMalloc(
                channel->targetCount * sizeof(MorphBastardTarget), __FILE__, 178);
            channel->targets[0].value = 0;
            channel->targets[0].deltaCount = 0;
            channel->targets[0].deltas = NULL;
            channel->targets[0].vertexIndices = NULL;
            channel->targets[0].lastWeights = NULL;
            targetValue = 0;
            for (int t = 1; t < channel->targetCount; t++) {
                sprintf(section, "MorphBastard %i Target %i", i, channel->targetNumbers[t]);
                block->SelectSection(section);
                if (channel->axis == 0)
                    block->ReadFloat("XAxis", &targetValue);
                else if (channel->axis == 1)
                    block->ReadFloat("YAxis", &targetValue);
                else if (channel->axis == 2)
                    block->ReadFloat("ZAxis", &targetValue);
                channel->targets[t].value = targetValue;
                if (targetValue < channel->minimumValue)
                    channel->minimumValue = targetValue;
                if (targetValue > channel->maximumValue)
                    channel->maximumValue = targetValue;
                MorphBastardTarget* target = &channel->targets[t];
                sprintf(section, "MorphBastard %i Target %i Deltas", i, channel->targetNumbers[t]);
                target->deltaCount = block->BeginRows(section);
                target->vertexIndices = (int*)DebugMalloc(target->deltaCount * 4, __FILE__, 217);
                target->deltas = (Vector3*)DebugMalloc(target->deltaCount * 12, __FILE__, 218);
                target->lastWeights = (float*)DebugMalloc(target->deltaCount * 4, __FILE__, 219);
                for (int r = 0; r < target->deltaCount; r++) {
                    block->ReadRow(NULL);
                    block->GetRowInt(1, &target->vertexIndices[r]);
                    block->GetRowFloat(2, &target->deltas[r].x);
                    block->GetRowFloat(3, &target->deltas[r].y);
                    block->GetRowFloat(4, &target->deltas[r].z);
                }
            }
            qsort(channel->targets, channel->targetCount, sizeof(MorphBastardTarget),
                  CompareTargets);
        }
    }

    if (block)
        delete block;
    if (stream)
        delete stream;
    return this;
}

int CompareTargets(const void* a, const void* b)
{
    if (((const MorphBastardTarget*)a)->value > ((const MorphBastardTarget*)b)->value)
        return 1;
    if (((const MorphBastardTarget*)a)->value < ((const MorphBastardTarget*)b)->value)
        return -1;
    return 0;
}

float AngleBetween(Vector3 a, Vector3 b)
{
    float dot = a.z * b.z + a.x * b.x + a.y * b.y;
    if (dot + 0.001f > 1.0f)
        dot = 1.0f;
    if (dot - 0.001f < -1.0f)
        dot = -1.0f;
    if (dot == 1.0)
        return 0.0f;
    if (dot == 0.0)
        return 1.5707964f;
    return (float)acos(dot);
}

// The rotation of the channel's controller from its rest pose (`inverse`), as three
// angles in degrees. For each axis, the identity's axis is turned onto the
// controller's (about their cross product, by the angle between them); the angle
// left between the next rows is the rotation about that axis, signed by the cross
// product. Stores the negated x, z and y angles. The x block writes the helpers out
// inline, with its own axis-angle matrix; the y and z blocks call them.
//! nonmatching -> MORPHBASTARDMODIFIER.md#controllerangles
void MorphBastardModifier::ControllerAngles(MorphBastardChannel* channel, Matrix4 inverse)
{
    Matrix4 identity;
    memset(&identity, 0, sizeof(identity));
    identity.m[3][3] = 1.0f;
    identity.m[2][2] = 1.0f;
    identity.m[1][1] = 1.0f;
    identity.m[0][0] = 1.0f;
    Matrix4 controller;
    channel->controller->GetMatrixIn(NULL, &controller);
    MbMultiply(&controller, inverse, controller);

    // The x axes.
    Vector3 from = MbRow(&identity, 0);
    Vector3 to = MbRow(&controller, 0);
    Vector3 axis = MbCross(from, to);
    float angle = AngleBetween(from, to);
    if (axis.x == 0.0f && axis.y == 0.0f && axis.z == 0.0f)
        axis = Vector3(1.0f, 0.0f, 0.0f);
    else
        MbNormalizeOrZero(axis);
    Matrix4 rotation;
    rotation._14 = 0.0f;
    rotation._24 = 0.0f;
    rotation._34 = 0.0f;
    rotation._41 = 0.0f;
    rotation._42 = 0.0f;
    rotation._43 = 0.0f;
    float length = (float)sqrt(axis.x * axis.x + axis.y * axis.y + axis.z * axis.z);
    float x = axis.x / length;
    float y = axis.y / length;
    float z = axis.z / length;
    float c = (float)cos(angle);
    float s = (float)sin(angle);
    float t = 1.0f - c;
    rotation._11 = x * (t * x) + c;
    rotation._12 = x * (t * y) + s * z;
    rotation._13 = x * (t * z) - s * y;
    rotation._21 = x * (t * y) - s * z;
    rotation._22 = y * (t * y) + c;
    rotation._23 = z * (t * y) + s * x;
    rotation._31 = x * (t * z) + s * y;
    rotation._32 = z * (t * y) - s * x;
    rotation._33 = z * (t * z) + c;
    rotation._44 = 1.0f;
    Matrix4 aligned;
    CollisionMatrixMultiply(&aligned, &identity, &rotation);
    Vector3 cross = MbCross(MbRow(&aligned, 1), MbRow(&controller, 1));
    float angleX = AngleBetween(MbRow(&aligned, 1), MbRow(&controller, 1)) * 57.2957764f;
    // y + x first, then z: another order rounds differently and can flip the sign.
    float crossDotXY = cross.y * to.y + cross.x * to.x;
    if (crossDotXY + cross.z * to.z < 0.0f)
        angleX = -angleX;

    // The y axes.
    Vector3 fromY = MbRow(&identity, 1);
    Vector3 toY = MbRow(&controller, 1);
    Vector3 axisY = CrossProduct(&fromY, &toY);
    float angleOfY = AngleBetween(fromY, toY);
    if (axisY.x == 0.0f && axisY.y == 0.0f && axisY.z == 0.0f)
        axisY = Vector3(0.0f, 1.0f, 0.0f);
    else
        MbNormalizeOrZero(axisY);
    AxisAngleMatrix(&rotation, axisY.x, axisY.y, axisY.z, angleOfY);
    CollisionMatrixMultiply(&aligned, &identity, &rotation);
    Vector3 crossY = CrossProduct(&GetMatrixRow(&aligned, 2), &GetMatrixRow(&controller, 2));
    float angleY = AngleBetween(GetMatrixRow(&aligned, 2), GetMatrixRow(&controller, 2)) *
                   57.2957764f;
    if (Vec3Dot(&toY, &crossY) < 0.0f)
        angleY = -angleY;

    // The z axes.
    Vector3 fromZ = GetMatrixRow(&identity, 2);
    Vector3 toZ = GetMatrixRow(&controller, 2);
    Vector3 axisZ = CrossProduct(&fromZ, &toZ);
    float angleOfZ = AngleBetween(fromZ, toZ);
    if (axisZ.x == 0.0f && axisZ.y == 0.0f && axisZ.z == 0.0f)
        axisZ = MbVector3Call(0.0f, 0.0f, 1.0f);
    else
        MbNormalizeOrZero(axisZ);
    AxisAngleMatrix(&rotation, axisZ.x, axisZ.y, axisZ.z, angleOfZ);
    CollisionMatrixMultiply(&aligned, &identity, &rotation);
    Vector3 crossZ = CrossProduct(&GetMatrixRow(&aligned, 0), &GetMatrixRow(&controller, 0));
    // Unused.
    Vec3Dot(&GetMatrixRow(&aligned, 0), &GetMatrixRow(&controller, 0));
    float angleZ = AngleBetween(GetMatrixRow(&aligned, 0), GetMatrixRow(&controller, 0)) *
                   57.2957764f;
    if (Vec3Dot(&toZ, &crossZ) < 0.0f)
        angleZ = -angleZ;

    channel->currentValue = -angleX;
    channel->currentValue1 = -angleZ;
    channel->currentValue2 = -angleY;
}

void MorphBastardModifier::UpdateChannels(MorphBastardObject* object)
{
    Matrix4 m;
    object->node->GetLocalMatrix(&m);
    object->node->GetMatrixIn(NULL, &m);
    MorphBastardTransposeRotation(m);
    for (int i = 0; i < object->channelCount; i++)
        ControllerAngles(&object->channels[i], m);
}

// Blends the target deltas of every channel into the copy of the mesh and hands
// the copy back to be drawn; at any level of detail but the first the mesh is
// drawn unchanged.
//! retail-quirk: group stays unset when the mesh has no group for the object's node -> MORPHBASTARDMODIFIER.md#modifymesh
void MorphBastardModifier::ModifyMesh(D3DIMSoultreeObject* object, SoultreeSurface* mesh,
                                      SoultreeSurface** out)
{
    if (object->currentLod) {
        *out = mesh;
        return;
    }
    if (!meshCopy)
        CopyMesh(mesh);
    memcpy(meshCopy->localVertices, mesh->localVertices, meshCopy->vertexCount * sizeof(SoultreeVertex));

    float value;
    int j;
    for (int i = 0; i < objectCount; i++) {
        UpdateChannels(&morphObjects[i]);
        // An empty hook, given the object's index.
        OnChannelsUpdated(i);
        // Left unset when the mesh has no group for this object's node.
        SoultreeVertexGroup* group;
        for (int g = 0; g < mesh->groupCount; g++) {
            if (mesh->groups[g].node == morphObjects[i].node)
                group = &mesh->groups[g];
        }
        if (!deltaSums) {
            deltaSums = new (__FILE__, 541) Vector3[mesh->vertexCount];
            deltaMinimums = new (__FILE__, 542) Vector3[mesh->vertexCount];
            deltaMaximums = new (__FILE__, 543) Vector3[mesh->vertexCount];
        }
        int base = ((int)group->vertices - (int)mesh->vertices) / 32;
        memset(deltaSums, 0, group->vertexCount * sizeof(Vector3));
        memset(deltaMinimums, 0, group->vertexCount * sizeof(Vector3));
        memset(deltaMaximums, 0, group->vertexCount * sizeof(Vector3));

        for (j = 0; j < morphObjects[i].channelCount; j++) {
            MorphBastardChannel* channel = &morphObjects[i].channels[j];
            if (channel->axis == 0)
                value = channel->currentValue;
            else if (channel->axis == 1)
                value = channel->currentValue1;
            else if (channel->axis == 2)
                value = channel->currentValue2;

            float weight = 0.0f;
            float upper = 0.0f;
            int lo = -1;
            int hi = -1;
            if (value <= channel->minimumValue) {
                weight = 1.0f;
                lo = 0;
            } else if (value >= channel->maximumValue) {
                weight = 1.0f;
                lo = channel->targetCount - 1;
            } else {
                for (int k = 0; k < channel->targetCount - 1; k++) {
                    if (value > channel->targets[k].value &&
                        value <= channel->targets[k + 1].value) {
                        upper = (value - channel->targets[k].value) /
                                (channel->targets[k + 1].value - channel->targets[k].value);
                        weight = 1.0f - upper;
                        lo = k;
                        hi = k + 1;
                    }
                }
            }
            if (lo != -1) {
                if (hi == -1)
                    upper = 0.0f;

                if (weight != 0.0f) {
                    for (int d = 0; d < channel->targets[lo].deltaCount; d++) {
                        int index = channel->targets[lo].vertexIndices[d] - base;
                        channel->targets[lo].lastWeights[d] = weight;
                        Vector3 delta = weight * channel->targets[lo].deltas[d];
                        deltaSums[index] += delta;
                        if (delta.x < deltaMinimums[index].x)
                            deltaMinimums[index].x = delta.x;
                        else if (delta.x > deltaMaximums[index].x)
                            deltaMaximums[index].x = delta.x;
                        if (delta.y < deltaMinimums[index].y)
                            deltaMinimums[index].y = delta.y;
                        else if (delta.y > deltaMaximums[index].y)
                            deltaMaximums[index].y = delta.y;
                        if (delta.z < deltaMinimums[index].z)
                            deltaMinimums[index].z = delta.z;
                        else if (delta.z > deltaMaximums[index].z)
                            deltaMaximums[index].z = delta.z;
                    }
                }
            }
            if (upper != 0.0f) {
                for (int d = 0; d < channel->targets[hi].deltaCount; d++) {
                    int index = channel->targets[hi].vertexIndices[d] - base;
                    Vector3 delta = upper * channel->targets[hi].deltas[d];
                    channel->targets[hi].lastWeights[d] = upper;
                    deltaSums[index] += delta;
                    if (delta.x < deltaMinimums[index].x)
                        deltaMinimums[index].x = delta.x;
                    else if (delta.x > deltaMaximums[index].x)
                        deltaMaximums[index].x = delta.x;
                    if (delta.y < deltaMinimums[index].y)
                        deltaMinimums[index].y = delta.y;
                    else if (delta.y > deltaMaximums[index].y)
                        deltaMaximums[index].y = delta.y;
                    if (delta.z < deltaMinimums[index].z)
                        deltaMinimums[index].z = delta.z;
                    else if (delta.z > deltaMaximums[index].z)
                        deltaMaximums[index].z = delta.z;
                }
            }
        }

        for (j = 0; j < group->vertexCount; j++) {
            Vector3 offset = deltaSums[j];
            meshCopy->localVertices[base + j].position.x = offset.x + mesh->localVertices[base + j].position.x;
            meshCopy->localVertices[base + j].position.y = offset.y + mesh->localVertices[base + j].position.y;
            meshCopy->localVertices[base + j].position.z = offset.z + mesh->localVertices[base + j].position.z;
        }
    }
    *out = meshCopy;
}

// Makes meshCopy a copy of the mesh, sharing its materials.
//! retail-quirk: only the first half of the texture coordinates is copied -> MORPHBASTARDMODIFIER.md#copymesh
void MorphBastardModifier::CopyMesh(SoultreeSurface* mesh)
{
    meshCopy = new (__FILE__, 854) SoultreeSurface;
    meshCopy->groupCount = mesh->groupCount;
    meshCopy->vertexCount = mesh->vertexCount;
    meshCopy->faceCount = mesh->faceCount;
    meshCopy->vertices = new (__FILE__, 858) SoultreeVertex[meshCopy->vertexCount];
    meshCopy->localVertices = new (__FILE__, 859) SoultreeVertex[meshCopy->vertexCount];
    meshCopy->normals = new (__FILE__, 860) Vector3[meshCopy->vertexCount];
    meshCopy->indices = new (__FILE__, 861) unsigned short[meshCopy->faceCount * 3];
    meshCopy->materials = mesh->materials;
    meshCopy->uvs = new (__FILE__, 863) SoultreeUV[meshCopy->vertexCount];
    memcpy(meshCopy->vertices, mesh->vertices, meshCopy->vertexCount * sizeof(SoultreeVertex));
    memcpy(meshCopy->localVertices, mesh->localVertices, meshCopy->vertexCount * sizeof(SoultreeVertex));
    memcpy(meshCopy->normals, mesh->normals, meshCopy->vertexCount * sizeof(Vector3));
    memcpy(meshCopy->indices, mesh->indices, meshCopy->faceCount * 3 * sizeof(unsigned short));
    // Only vertexCount floats: the first half of the texture coordinates.
    memcpy(meshCopy->uvs, mesh->uvs, meshCopy->vertexCount * sizeof(float));
    meshCopy->groups = new (__FILE__, 871) SoultreeVertexGroup[meshCopy->groupCount];
    int offset = 0;
    for (int i = 0; i < meshCopy->groupCount; i++) {
        meshCopy->groups[i].node = mesh->groups[i].node;
        meshCopy->groups[i].vertexCount = mesh->groups[i].vertexCount;
        meshCopy->groups[i].vertices = meshCopy->vertices + offset;
        meshCopy->groups[i].localVertices = meshCopy->localVertices + offset;
        meshCopy->groups[i].normals = meshCopy->normals + offset;
        offset += meshCopy->groups[i].vertexCount;
    }
}
