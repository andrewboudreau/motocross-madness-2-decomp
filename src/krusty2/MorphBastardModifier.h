// MorphBastardModifier.h
//
// The morph modifier bends a model's mesh with the rotation of its joints; the
// bike gives its rider one, loaded from "RiderMorph.mbf". Each morph object is a
// node of the model whose vertices follow controller nodes: for each controller
// and axis the parameter file lists target angles, each with a set of vertex
// deltas, and the modifier blends the deltas of the two targets around the
// current angle into a copy of the mesh.
#ifndef MORPH_BASTARD_MODIFIER_H
#define MORPH_BASTARD_MODIFIER_H

#include "D3DIMSoultreeModifier.h"
#include "MatrixUtil.h"

// Transposes the rotation part of `m`.
inline void MorphBastardTransposeRotation(Matrix4& m)
{
    float t;
    t = m.m[0][1];
    m.m[0][1] = m.m[1][0];
    m.m[1][0] = t;
    t = m.m[0][2];
    m.m[0][2] = m.m[2][0];
    m.m[2][0] = t;
    t = m.m[1][2];
    m.m[1][2] = m.m[2][1];
    m.m[2][1] = t;
}

// Inverts a rotation + translation matrix in place.
inline void MorphBastardInvertRigid(Matrix4& m)
{
    MorphBastardTransposeRotation(m);
    Vector3 t(-(m.m[3][0] * m.m[0][0] + m.m[3][1] * m.m[1][0] + m.m[3][2] * m.m[2][0]),
              -(m.m[3][0] * m.m[0][1] + m.m[3][1] * m.m[1][1] + m.m[3][2] * m.m[2][1]),
              -(m.m[3][0] * m.m[0][2] + m.m[3][1] * m.m[1][2] + m.m[3][2] * m.m[2][2]));
    m.m[3][0] = t.x;
    m.m[3][1] = t.y;
    m.m[3][2] = t.z;
}

// One target: the controller angle it belongs to and its vertex deltas. A
// channel keeps its targets sorted by angle.
struct MorphBastardTarget {
    float value;                      // controller angle of the target
    int deltaCount;                   // delta count
    int* vertexIndices;               // the vertex each delta moves
    Vector3* deltas;                  // deltas
    float* lastWeights;               // last weight per delta
};

// One channel: a controller node turning about one axis, and the targets it
// drives on its morph object.
struct MorphBastardChannel {
    int axis;                         // axis 0..2
    Matrix4 inverseRestMatrix;        // inverse rest matrix of the controller
    SoultreeObject* controller;     // controller
    int* targetNumbers;               // target numbers; [0] is -1, the rest pose
    int targetCount;                  // their count
    MorphBastardTarget* targets;      // one per target number
    float minimumValue;               // smallest target value
    float maximumValue;               // largest target value
    int field_0x5c;                   // -1
    float currentValue;               // current angle for axes 0, 1 and 2: the negated x, z and y angles
    float currentValue1;
    float currentValue2;
};

// One morph object: a node of the model and the channels that move its vertices.
struct MorphBastardObject {
    //! codegen: the empty constructor leaves new[] only its count-down loop -> MORPHBASTARDMODIFIER.md#loadparameterfile
    MorphBastardObject() {}
    int channelCount;                 // channel count
    MorphBastardChannel* channels;    // channels
    SoultreeObject* node;           // the morphed node
    Matrix4 inverseRestMatrix;        // its inverse rest matrix
};

class MorphBastardModifier : public D3DIMSoultreeModifier {
public:
    explicit MorphBastardModifier(int flags);
    virtual ~MorphBastardModifier();
    virtual int Render3D();
    // Blends the morph targets into a copy of the mesh, which is drawn instead.
    virtual void ModifyMesh(D3DIMSoultreeObject* object, SoultreeSurface* mesh,
                            SoultreeSurface** out);

    // Sets the render context, then loads the parameter file at `path` with the
    // nodes of `model`.
    MorphBastardModifier* LoadParameterFile(RenderTarget* renderContext, const char* path, SoultreeObject* model);
    // The controller's angles from its rest pose, in degrees.
    void ControllerAngles(MorphBastardChannel* channel, Matrix4 inverse);
    // Updates every channel of `object`.
    void UpdateChannels(MorphBastardObject* object);
    // An empty hook, called with the object's index after its channels update.
    void OnChannelsUpdated(int index);
    // Makes meshCopy a copy of `mesh`.
    void CopyMesh(SoultreeSurface* mesh);

    SoultreeSurface* meshCopy;  // the copy ModifyMesh blends into and hands back to be drawn
    int objectCount;                  // morph object count
    MorphBastardObject* morphObjects;
    Vector3* deltaSums;               // summed deltas per vertex
    Vector3* deltaMinimums;           // smallest delta per vertex
    Vector3* deltaMaximums;           // largest delta per vertex
};

// qsort order of MorphBastardTarget by value.
int CompareTargets(const void* a, const void* b);
// The angle between two unit vectors (0 at 1, pi/2 at 0, else acos).
float AngleBetween(Vector3 a, Vector3 b);

#endif
