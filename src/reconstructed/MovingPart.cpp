#include "MovingPart.h"
#include "../krusty2/core/SoultreeObject.h"

// The component-wise copy into a local gives retail's stack
// temporary; returning the row through a Vector3 cast copies it directly.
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
