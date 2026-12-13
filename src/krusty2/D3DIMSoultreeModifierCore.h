// D3DIMSoultreeModifierCore.h
//
// The mesh modifier base class, for the units that only need the class.
#ifndef D3DIM_SOULTREE_MODIFIER_CORE_H
#define D3DIM_SOULTREE_MODIFIER_CORE_H

#include "Wrecker.h"
class D3DIMSoultreeObject;
struct SoultreeSurface;

class D3DIMSoultreeModifier : public GraphicsTest {
public:
    explicit D3DIMSoultreeModifier(int flags);
    virtual ~D3DIMSoultreeModifier();
    virtual GameObject* SetRenderContext(RenderTarget* context);
    // Each object the modifier is on calls it with itself, its mesh and where to
    // put the mesh to draw.
    virtual void ModifyMesh(D3DIMSoultreeObject* object, SoultreeSurface* mesh,
                            SoultreeSurface** out) = 0;

    // Adds `object` to the objects the modifier is on.
    void AddObject(D3DIMSoultreeObject* object);
    // Removes `object`.
    void RemoveObject(D3DIMSoultreeObject* object);
    // Takes the modifier off every object, from the list onFirstModifierList
    // names.
    void DetachFromAll();

    D3DIMSoultreeObject** modifiedObjects;            // objects
    int objectCount;                                  // object count
    int onFirstModifierList;                          // 1 (the default): the modifier is on its objects' first modifier list; 0 (MorphBastardModifier): the second
};

#endif
