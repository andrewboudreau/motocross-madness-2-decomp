// TransparencyMod.cpp
//
// TransparencyMod, which makes a model transparent or opaque through its
// vertex colours and its materials' alpha flag.

#include "TransparencyMod.h"

#include "DebugAlloc.h"
#include "SoultreeMaterial.h"

TransparencyMod::TransparencyMod(int flags)
    : D3DIMSoultreeModifier(flags)
{
    appliedState = 0;
    surfacesDrawn = 0;
    isTransparent = 1;
    alpha = 0x80;
}

void TransparencyMod::ModifyMesh(D3DIMSoultreeObject* object, SoultreeSurface* mesh,
                                 SoultreeSurface** out)
{
    *out = mesh;
    if (isTransparent == appliedState) {
        return;
    }
    surfacesDrawn++;
    if (surfacesDrawn == object->lodTable[object->currentLod].surfaceCount) {
        appliedState = isTransparent;
        surfacesDrawn = 0;
    }

    SoultreeVertex* vertices;
    unsigned int alphaBits = alpha << 24;
    int i;
    if (isTransparent) {
        for (i = 0; i < object->materialCount; i++) {
            object->materialTable[i]->hasAlpha = 1;
        }
        for (i = 0; i < mesh->vertexCount; i++) {
            mesh->vertices[i].diffuse &= 0xffffff;
            mesh->vertices[i].diffuse |= alphaBits;
        }
    } else {
        for (i = 0; i < object->materialCount; i++) {
            object->materialTable[i]->hasAlpha = 0;
        }
        for (i = 0; i < mesh->vertexCount; i++) {
            mesh->vertices[i].diffuse |= 0xff000000;
        }
    }
}

TransparencyMod::~TransparencyMod()
{
}
