// MorphBastardModifierCore.h
//
// The morph modifier's class, for the units that only create and load one;
// MorphBastardModifier.h adds its morph objects, channels and targets.
#ifndef MORPH_BASTARD_MODIFIER_CORE_H
#define MORPH_BASTARD_MODIFIER_CORE_H

#include "D3DIMSoultreeModifierCore.h"
struct MorphBastardChannel;
struct MorphBastardObject;
struct Matrix4;
struct Vector3;
class SoultreeObject;
typedef SoultreeObject MorphBastardNode;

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
    MorphBastardModifier* LoadParameterFile(void* renderContext, const char* path, MorphBastardNode* model);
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

#endif
