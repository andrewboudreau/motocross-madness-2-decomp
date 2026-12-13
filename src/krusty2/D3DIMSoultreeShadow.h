// D3DIMSoultreeShadow.h
//
// The shadow receiver for a soultree model: it takes a projected shadow
// from a caster and, while both the caster and the model are in view, builds
// and draws the model's lit shadow vertices.
#ifndef D3DIM_SOULTREE_SHADOW_H
#define D3DIM_SOULTREE_SHADOW_H

#include "ProjectedShadow.h"

// One lit receiver vertex (FVF 0x1e2, the D3DLVERTEX layout: position, reserved, diffuse,
// specular, texture coordinates). BuildShadowVertices writes them and Render3D draws them.
struct D3DIMShadowVertex {
    float x, y, z;
    int reserved;
    unsigned int diffuse;
    unsigned int specular;
    float tu, tv;
    D3DIMShadowVertex() {}
};
extern D3DIMShadowVertex g_d3dimShadowVertices[3000];   // D3DIMSoultreeShadow.cpp defines them

class D3DIMSoultreeShadow : public ShadowReceiver {
public:
    explicit D3DIMSoultreeShadow(int flags);
    virtual ~D3DIMSoultreeShadow();
    D3DIMSoultreeShadow* Attach(RenderTarget* host, D3DIMSoultreeObject* caster, ProjectedShadow* shadow);
    virtual int Render3D();                         // draws the shadow vertices
    virtual int IsShadowVisible();
    virtual int UpdateTexelSize();
    virtual int NeedsShadowRender();
    virtual void BuildShadowVertices();

    // The constructor zeroes the members.
    D3DIMSoultreeObject* caster;   // Attach stores its second argument; IsShadowVisible tests its bounds
    ProjectedShadow* shadow;       // Attach stores its third argument and registers this with it
    int inShadowView;              // IsShadowVisible: the caster's bounds pass the shadow camera's box test (its return value); BuildShadowVertices does nothing without it
    int inCameraView;              // NeedsShadowRender: the same test against the render target's camera; BuildShadowVertices emits and Render3D draws only with it
    int field_0x3c;
    int field_0x40;
    int vertexCount;               // vertices BuildShadowVertices writes to g_d3dimShadowVertices (at most 3000); Render3D's draw count
};

#endif
