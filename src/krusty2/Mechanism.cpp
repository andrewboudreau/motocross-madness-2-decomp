// Mechanism.cpp
//
// The matrix row getter and the moving part's constructor and destructor.

#include "MovingPart.h"
#include "SoultreeObject.h"

// The first three entries of `row` of `m`.
//! codegen: the copy through a local -> MEDIACONTROL.md#getmatrixrow
Vector3 GetMatrixRow(const Matrix4* m, int row)
{
    Vector3 v;
    v.x = m->m[row][0];
    v.y = m->m[row][1];
    v.z = m->m[row][2];
    return v;
}

MovingPart::MovingPart(const char* name, SoultreeObject* root, int ownerRef_)
{
    node = root->FindByName(name);
    node->GetLocalMatrix(&matrix);
    field_0x48 = 0;
    ownerRef = ownerRef_;
}

//! order: an identical-code fold, so its place is unknown -> ORIGINAL_UNITS.md#definition-order
MovingPart::~MovingPart()
{
}
