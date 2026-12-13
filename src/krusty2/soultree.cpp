// soultree.cpp
//
// SoultreeObject, the scene-graph node: its place in the hierarchy, its local
// and world matrices, its bounds and its quadtree cell.
#include <math.h>
#include <string.h>
#include "Math3D.h"
#include "core/DebugAlloc.h"
#include "Quadtree.h"
#include "FileStream.h"
#include "Parameterblocks.h"

#include "TypeRegistry.h"

extern QuadTree* g_collisionQuadTree;

// *out = b * a in the row-vector convention (CollisionObject.cpp).
void CollisionMatrixMultiply(Matrix4* out, const Matrix4* a, const Matrix4* b);

// The identity matrix.
Matrix4 IdentityMatrix();

// Identity in place.
static inline void SetIdentity(Matrix4* m)
{
    memset(m, 0, sizeof(Matrix4));
    m->_44 = 1.0f;
    m->_33 = 1.0f;
    m->_22 = 1.0f;
    m->_11 = 1.0f;
}

// Rotation by 'angle' radians about the axis (x, y, z), normalized first (row-vector
// convention).
static inline void AxisAngleMatrix(Matrix4* m, float x, float y, float z, float angle)
{
    float len = (float)sqrt(x * x + y * y + z * z);
    x /= len;
    y /= len;
    z /= len;
    float c = (float)cos(angle);
    float s = (float)sin(angle);
    float t = 1.0f - c;
    m->_11 = t * x * x + c;
    m->_12 = t * x * y + s * z;
    m->_13 = t * x * z - s * y;
    m->_14 = 0.0f;
    m->_21 = t * x * y - s * z;
    m->_22 = t * y * y + c;
    m->_23 = t * y * z + s * x;
    m->_24 = 0.0f;
    m->_31 = t * x * z + s * y;
    m->_32 = t * y * z - s * x;
    m->_33 = t * z * z + c;
    m->_34 = 0.0f;
    m->_41 = 0.0f;
    m->_42 = 0.0f;
    m->_43 = 0.0f;
    m->_44 = 1.0f;
}

// *out = b * a in the row-vector convention.
//! codegen: MatrixMultiply's body, inline -> SOULTREE.md#matrixproduct
static inline void MatrixProduct(Matrix4* out, const Matrix4& a, const Matrix4& b)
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

// The registered model nodes. Each tick the quadtree renderer puts the ones that
// moved into their new cells; it reads the array from SoultreeQuadTreeRenderer.cpp,
// so it is not static.
SoultreeObject** g_soultreeNodes;
int g_soultreeNodeCount;
int g_soultreeNodeCapacity;

// Swap across the diagonal of the upper 3x3, in place.
static inline void TransposeRotation(Matrix4& m)
{
    float t;
    t = m._12; m._12 = m._21; m._21 = t;
    t = m._13; m._13 = m._31; m._31 = t;
    t = m._23; m._23 = m._32; m._32 = t;
}

// v rotated by the transpose of m's upper 3x3 (dot with the rows of m) into *r.
//! codegen: v by value -> SOULTREE.md#rotatebyrowsto
static inline void RotateByRowsTo(Vec3* r, Vec3 v, const Matrix4& m)
{
    r->x = v.x * m._11 + v.y * m._12 + v.z * m._13;
    r->y = v.x * m._21 + v.y * m._22 + v.z * m._23;
    r->z = v.x * m._31 + v.y * m._32 + v.z * m._33;
}

// QuadTreeObject's inline constructor, then GameObject's with the flags;
// identity local matrix, zero world matrix, empty links and bounds; both type-id
// bytes get the "SoultreeObject" id.
SoultreeObject::SoultreeObject(int flags)
    : GameObject(flags)
{
    parent = NULL;
    firstChild = NULL;
    prevSibling = NULL;
    nextSibling = NULL;
    SetIdentity(&localMatrix);
    memset(&worldMatrix, 0, sizeof(worldMatrix));
    worldValid = 0;
    drawsItself = 1;
    quadtreeCell = 15;
    inQuadtree = 0;
    hidden = 0;
    boundsFound = 0;
    localBoundsValid = 0;
    localBoundsCenter.x = 0;
    localBoundsCenter.y = 0;
    localBoundsCenter.z = 0;
    localBoundsHalfExtent.x = 0;
    localBoundsHalfExtent.y = 0;
    localBoundsHalfExtent.z = 0;
    subtreeBoundsValid = 0;
    subtreeBoundsCenter.x = 0;
    subtreeBoundsCenter.y = 0;
    subtreeBoundsCenter.z = 0;
    subtreeBoundsHalfExtent.x = 0;
    subtreeBoundsHalfExtent.y = 0;
    subtreeBoundsHalfExtent.z = 0;
    name[0] = 0;
    loadedNodeCount = 0;
    field_0x24 = objectTypeId = g_TypeRegistry->FindTypeId("SoultreeObject");
}

// Detaches from the parent, releases the children, leaves the quadtree and the
// node array.
SoultreeObject::~SoultreeObject()
{
    if (parent)
        parent->RemoveChild(this);
    if (firstChild) {
        while (firstChild->nextSibling)
            firstChild->nextSibling->Release();
        firstChild->Release();
    }
    RemoveFromQuadtree();
    UnregisterNode();
}

// worldMatrix = localMatrix * parent->worldMatrix, refreshing the parent chain
// first; a root copies its local matrix.
void SoultreeObject::UpdateWorldMatrix()
{
    if (worldValid)
        return;
    if (parent) {
        parent->UpdateWorldMatrix();
        MatrixProduct(&worldMatrix, parent->worldMatrix, localMatrix);
    } else {
        worldMatrix = localMatrix;
    }
    worldValid = 1;
}

// Marks the ancestors' subtree flag, then invalidates this node and its
// descendants if the world matrix was valid. (The siblings of THIS node are not touched.)
void SoultreeObject::InvalidateWorldMatrix()
{
    MarkSubtreeDirty();
    if (worldValid) {
        worldValid = 0;
        if (firstChild)
            firstChild->InvalidateSiblingChain();
    }
}

void SoultreeObject::InvalidateSiblingChain()
{
    SoultreeObject* node = this;
    for (;;) {
        if (node->nextSibling)
            node->nextSibling->InvalidateSiblingChain();
        if (!node->worldValid)
            break;
        node->worldValid = 0;
        node = node->firstChild;
        if (!node)
            break;
    }
}

// Transposes the upper 3x3 of *m in place.
inline void TransposeRotation3x3(Matrix4* m)
{
    float t;
    t = m->_12; m->_12 = m->_21; m->_21 = t;
    t = m->_13; m->_13 = m->_31; m->_31 = t;
    t = m->_23; m->_23 = m->_32; m->_32 = t;
}

// *out = v * transpose(R(*m)) (BoundingBoxTree.cpp).
void Vec3TransformNormalTranspose(Vec3* out, Vec3 v, const Matrix4* m);


// The inverse of GetMatrixIn: makes this node's matrix *m, given in frame's
// space. frame == this stores *m as the local matrix; otherwise *m is first
// carried into world space in place (*m = *m * frame->worldMatrix) and then
// expressed relative to the parent.
//! nonmatching -> SOULTREE.md#setmatrixin
void SoultreeObject::SetMatrixIn(SoultreeObject* frame, Matrix4* m)
{
    if (frame == this) {
        SetLocalMatrix(m);
        return;
    }
    if (frame) {
        frame->UpdateWorldMatrix();
        Matrix4 copy = *m;
        Matrix4 world = frame->worldMatrix;
        MatrixProduct(m, world, copy);
    }
    Matrix4* local = &localMatrix;
    if (parent) {
        parent->UpdateWorldMatrix();
        Matrix4 parentWorld = parent->worldMatrix;
        Matrix4 transposed = *m;
        Vec3 delta(transposed._41 - parentWorld._41, transposed._42 - parentWorld._42,
                   transposed._43 - parentWorld._43);
        TransposeRotation3x3(&transposed);
        CollisionMatrixMultiply(local, &transposed, &parentWorld);
        TransposeRotation3x3(local);
        Vec3TransformNormalTranspose(&delta, delta, &parentWorld);
        local->_41 = delta.x;
        local->_42 = delta.y;
        local->_43 = delta.z;
    } else {
        *local = *m;
    }
    InvalidateWorldMatrix();
}

void SoultreeObject::SetAxes(float zx, float zy, float zz, float yx, float yy, float yz,
                                 int orthogonalize, int keepZ)
{
    Vec3 z(zx, zy, zz);
    Vec3 y(yx, yy, yz);
    SetAxesPtr(&z, &y, orthogonalize, keepZ);
}

// v / |v| through the out-of-line Vec3 helpers; v itself when |v|^2 is exactly 1.
static inline Vec3 Normalized(const Vec3& v)
{
    float lenSq = Vec3DotCall(&v, &v);
    if (lenSq == 1.0f)
        return v;
    float inv = FastInvSqrt(lenSq);
    Vec3 r;
    return *Vec3ScaleCall(&r, &v, inv);
}

// Builds the local rotation from row 2 = *axisZ and row 1 = *axisY (row 0 =
// y x z), keeping the local translation. With 'orthogonalize', r = y x z first
// replaces y by z x r (keepZ) or z by r x y. Both axes are normalized.
void SoultreeObject::SetAxesPtr(const Vec3* axisZ, const Vec3* axisY, int orthogonalize, int keepZ)
{
    Vec3 pos;
    pos.x = localMatrix._41;
    pos.y = localMatrix._42;
    pos.z = localMatrix._43;
    Vec3 z = *axisZ;
    Vec3 y = *axisY;
    if (orthogonalize) {
        Vec3 r = CrossProduct(y, z);
        if (keepZ)
            y = CrossProduct(z, r);
        else
            z = CrossProduct(r, y);
    }
    y = Normalized(y);
    z = Normalized(z);
    Vec3 x = CrossProductCall(y, z);
    localMatrix._11 = x.x;
    localMatrix._12 = x.y;
    localMatrix._13 = x.z;
    localMatrix._14 = 0.0f;
    localMatrix._21 = y.x;
    localMatrix._22 = y.y;
    localMatrix._23 = y.z;
    localMatrix._24 = 0.0f;
    localMatrix._31 = z.x;
    localMatrix._32 = z.y;
    localMatrix._33 = z.z;
    localMatrix._34 = 0.0f;
    localMatrix._41 = pos.x;
    localMatrix._42 = pos.y;
    localMatrix._43 = pos.z;
    localMatrix._44 = 1.0f;
    InvalidateWorldMatrix();
}

// The cross product y x z.
//! codegen: z's components on the left, every product bracketed -> SOULTREE.md#crossofyandz
static inline Vec3 CrossOfYAndZ(const Vec3& z, const Vec3& y)
{
    Vec3 r;
    r.x = (z.z * y.y) - (z.y * y.z);
    r.y = (z.x * y.z) - (z.z * y.x);
    r.z = (z.y * y.x) - (z.x * y.y);
    return r;
}

// The inverse of GetAxesIn: builds a rotation whose row 2 is *axisZ and row 1
// is *axisY, both given in frame's space, with row 0 their cross product, and
// stores it as the local matrix, keeping the local translation.
//! codegen: one x for both cross products -> SOULTREE.md#setaxesin
void SoultreeObject::SetAxesIn(SoultreeObject* frame, const Vec3* axisZ, const Vec3* axisY,
                               int orthogonalize, int keepZ)
{
    Vec3 pos;
    pos.x = localMatrix._41;
    pos.y = localMatrix._42;
    pos.z = localMatrix._43;
    Matrix4 axes;
    {
        Vec3 z = *axisZ;
        Vec3 y = *axisY;
        Vec3 x;
        if (orthogonalize) {
            x = CrossOfYAndZ(z, y);
            if (keepZ)
                y = CrossProductCall(z, x);
            else
                z = CrossProductCall(x, y);
        }
        y = Vec3Normalize(y);
        z = Vec3Normalize(z);
        x = CrossProductCall(y, z);
        axes._11 = x.x; axes._12 = x.y; axes._13 = x.z; axes._14 = 0.0f;
        axes._21 = y.x; axes._22 = y.y; axes._23 = y.z; axes._24 = 0.0f;
        axes._31 = z.x; axes._32 = z.y; axes._33 = z.z; axes._34 = 0.0f;
    }
    axes._41 = pos.x; axes._42 = pos.y; axes._43 = pos.z; axes._44 = 1.0f;

    if (frame == this) {
        MatrixMultiply(&localMatrix, localMatrix, axes);
        InvalidateWorldMatrix();
        return;
    }
    if (frame) {
        frame->UpdateWorldMatrix();
        MatrixMultiply(&axes, frame->worldMatrix, axes);
    }
    Matrix4* local = &localMatrix;
    if (parent) {
        parent->UpdateWorldMatrix();
        Matrix4 parentWorld = parent->worldMatrix;
        Matrix4 transposed = axes;
        Vec3 delta;
        delta.x = transposed._41 - parentWorld._41;
        delta.y = transposed._42 - parentWorld._42;
        delta.z = transposed._43 - parentWorld._43;
        TransposeRotation(transposed);
        CollisionMatrixMultiply(local, &transposed, &parentWorld);
        TransposeRotation(*local);
        RotateByRowsTo(&delta, delta, parentWorld);
        local->_41 = delta.x;
        local->_42 = delta.y;
        local->_43 = delta.z;
    } else {
        *local = axes;
    }
    localMatrix._41 = pos.x;
    localMatrix._42 = pos.y;
    localMatrix._43 = pos.z;
    InvalidateWorldMatrix();
}

// Local rotation rows 2 and 1; either output may be null.
void SoultreeObject::GetAxes(Vec3* axisZ, Vec3* axisY)
{
    if (axisZ) {
        axisZ->x = localMatrix._31;
        axisZ->y = localMatrix._32;
        axisZ->z = localMatrix._33;
    }
    if (axisY) {
        axisY->x = localMatrix._21;
        axisY->y = localMatrix._22;
        axisY->z = localMatrix._23;
    }
}

// World axes (rows 2 and 1 of the world matrix) in 'frame' space; (0,0,1) and
// (0,1,0) when frame == this. Either output may be null.
void SoultreeObject::GetAxesIn(SoultreeObject* frame, Vec3* axisZ, Vec3* axisY)
{
    if (frame == this) {
        if (axisZ) {
            axisZ->x = 0.0f;
            axisZ->y = 0.0f;
            axisZ->z = 1.0f;
        }
        if (axisY) {
            axisY->x = 0.0f;
            axisY->y = 1.0f;
            axisY->z = 0.0f;
        }
        return;
    }
    UpdateWorldMatrix();
    if (axisZ) {
        axisZ->x = worldMatrix._31;
        axisZ->y = worldMatrix._32;
        axisZ->z = worldMatrix._33;
    }
    if (axisY) {
        axisY->x = worldMatrix._21;
        axisY->y = worldMatrix._22;
        axisY->z = worldMatrix._23;
    }
    if (frame) {
        if (axisZ)
            *axisZ = frame->WorldToLocalDirection(*axisZ);
        if (axisY)
            *axisY = frame->WorldToLocalDirection(*axisY);
    }
}

// Sets the local translation (localMatrix row 3) and invalidates the world
// matrix.
void SoultreeObject::SetPosition(float x, float y, float z)
{
    localMatrix._41 = x;
    localMatrix._42 = y;
    localMatrix._43 = z;
    InvalidateWorldMatrix();
}

// The same with the position passed by value, as the character pose does:
// copies the position into the local matrix, then marks the node's world
// matrix and the hierarchy's caches out of date.
//! order: an identical-code fold with SetPosition, so its place is unknown -> ORIGINAL_UNITS.md#definition-order
void SoultreeObject::SetPositionVec3(Vec3 position)
{
    localMatrix._41 = position.x;
    localMatrix._42 = position.y;
    localMatrix._43 = position.z;
    InvalidateWorldMatrix();
}

// Same, from a vector.
void SoultreeObject::SetPosition(const Vec3& p)
{
    localMatrix._41 = p.x;
    localMatrix._42 = p.y;
    localMatrix._43 = p.z;
    InvalidateWorldMatrix();
}

void SoultreeObject::TranslateIn(SoultreeObject* frame, Vec3 delta)
{
    if (frame == this) {
        localMatrix._41 = delta.x + localMatrix._41;
        localMatrix._42 = delta.y + localMatrix._42;
        localMatrix._43 = delta.z + localMatrix._43;
        InvalidateWorldMatrix();
        return;
    }
    if (frame) {
        delta = frame->LocalToWorldPoint(delta);
        delta = parent->WorldToLocalPoint(delta);
    }
    SetPosition(delta);
}

void SoultreeObject::SetPositionInFrame(SoultreeObject* frame, const Vec3* p)
{
    Vec3 localPos;
    if (frame == this) {
        localMatrix._41 += p->x;
        localMatrix._42 += p->y;
        localMatrix._43 += p->z;
        InvalidateWorldMatrix();
        return;
    }
    if (frame) {
        localPos = frame->LocalToWorldPoint(*p);
        localPos = parent->WorldToLocalPoint(localPos);
        SetPosition(localPos);
        return;
    }
    if (parent)
        localPos = parent->WorldToLocalPoint(*p);
    else
        localPos = *p;
    SetPosition(localPos);
}

void SoultreeObject::Translate(const Vec3* delta)
{
    localMatrix._41 = delta->x + localMatrix._41;
    localMatrix._42 = delta->y + localMatrix._42;
    localMatrix._43 = delta->z + localMatrix._43;
    InvalidateWorldMatrix();
}

void SoultreeObject::SetPositionIn(SoultreeObject* frame, const Vec3* p)
{
    Vec3 localDelta;
    if (frame == this) {
        Translate(p);
        return;
    }
    if (frame) {
        localDelta = frame->LocalToWorldDirection(*p);
        localDelta = parent->WorldToLocalDirection(localDelta);
        Translate(&localDelta);
        return;
    }
    if (parent)
        localDelta = parent->WorldToLocalPoint(*p);
    else
        localDelta = *p;
    Translate(&localDelta);
}

// Writes the local translation to *out and returns out.
Vec3* SoultreeObject::GetPosition(Vec3* out)
{
    out->x = localMatrix._41;
    out->y = localMatrix._42;
    out->z = localMatrix._43;
    return out;
}

// Position expressed in 'frame' space: the local translation when frame == this,
// otherwise the world translation, converted through frame->WorldToLocalPoint when frame is
// non-null.
void SoultreeObject::GetPositionIn(SoultreeObject* frame, Vec3* out)
{
    if (frame == this) {
        out->x = localMatrix._41;
        out->y = localMatrix._42;
        out->z = localMatrix._43;
        return;
    }
    UpdateWorldMatrix();
    out->x = worldMatrix._41;
    out->y = worldMatrix._42;
    out->z = worldMatrix._43;
    if (frame)
        *out = frame->WorldToLocalPoint(*out);
}

void SoultreeObject::SetLocalMatrix(const Matrix4* m)
{
    localMatrix = *m;
    InvalidateWorldMatrix();
}

void SoultreeObject::GetLocalMatrix(Matrix4* out)
{
    *out = localMatrix;
}

// Frame == this: identity. Otherwise *out = world matrix; when 'frame' has a
// parent the result is re-expressed relative to that parent's world matrix: the rotation is
// (parentWorld * transpose(R(world)))^T and the translation is (t - t_parent) rotated by the
// parent's rows.
void SoultreeObject::GetMatrixIn(SoultreeObject* frame, Matrix4* out)
{
    if (frame == this) {
        SetIdentity(out);
        return;
    }
    UpdateWorldMatrix();
    *out = worldMatrix;
    if (frame) {
      if (frame->parent) {
        frame->parent->UpdateWorldMatrix();
        Matrix4 parentWorld = frame->parent->worldMatrix;
        Matrix4 m = *out;
        Vec3 offset;
        offset.x = m._41 - parentWorld._41;
        offset.y = m._42 - parentWorld._42;
        offset.z = m._43 - parentWorld._43;
        TransposeRotation(m);
        CollisionMatrixMultiply(out, &m, &parentWorld);
        TransposeRotation(*out);
        RotateByRowsTo(&offset, offset, parentWorld);
        out->_41 = offset.x;
        out->_42 = offset.y;
        out->_43 = offset.z;
        return;
      }
      *out = worldMatrix;
    }
}

void SoultreeObject::ResetMatrices()
{
    worldValid = 0;
    localMatrix = IdentityMatrix();
    worldMatrix = IdentityMatrix();
    if (nextSibling)
        nextSibling->ResetMatrices();
    if (firstChild)
        firstChild->ResetMatrices();
}

// Rotates the local matrix about the axis (x, y, z) (normalized here) by 'angle'
// radians: localMatrix = localMatrix * R(axis, angle), keeping the local translation.
void SoultreeObject::RotateAbout(float x, float y, float z, float angle)
{
    Matrix4* local = &localMatrix;
    Vec3 pos;
    pos.x = local->_41;
    pos.y = local->_42;
    pos.z = local->_43;
    Matrix4 r;
    AxisAngleMatrix(&r, x, y, z, angle);
    MatrixMultiply(local, *local, r);
    local->_41 = pos.x;
    local->_42 = pos.y;
    local->_43 = pos.z;
    InvalidateWorldMatrix();
}

// RotateAbout with the axis as a vector.
void SoultreeObject::Rotate(Vec3 axis, float angle)
{
    Matrix4* local = &localMatrix;
    Vec3 pos;
    pos.x = local->_41;
    pos.y = local->_42;
    pos.z = local->_43;
    Matrix4 r;
    AxisAngleMatrix(&r, axis.x, axis.y, axis.z, angle);
    MatrixMultiply(local, *local, r);
    local->_41 = pos.x;
    local->_42 = pos.y;
    local->_43 = pos.z;
    InvalidateWorldMatrix();
}

// Replaces the local rotation by the rotation about (x, y, z) by 'angle', keeping
// the local translation.
void SoultreeObject::SetRotation(float x, float y, float z, float angle)
{
    Vec3 pos;
    GetPosition(&pos);
    AxisAngleMatrix(&localMatrix, x, y, z, angle);
    SetPosition(pos);
}

// The local point 'pivot' is converted to the parent's space (p = pivot * local,
// translation included) and stored as the position; the node is then rotated by (axis, angle)
// via Rotate; finally the position is set to p - pivot * R(new local), i.e. translation +
// (-pivot) * rotation, so that the pivot keeps its place after the rotation.
//! codegen: one expression per row, z and y grouped -> SOULTREE.md#rotateaboutpoint
void SoultreeObject::RotateAboutPoint(Vec3 pivot, Vec3 axis, float angle)
{
    Vec3 p;
    p.x = pivot.x * localMatrix._11 + (pivot.z * localMatrix._31 + pivot.y * localMatrix._21) + localMatrix._41;
    p.y = pivot.x * localMatrix._12 + (pivot.z * localMatrix._32 + pivot.y * localMatrix._22) + localMatrix._42;
    p.z = pivot.x * localMatrix._13 + (pivot.z * localMatrix._33 + pivot.y * localMatrix._23) + localMatrix._43;
    SetPosition(p);
    Rotate(axis, angle);
    float nx = -pivot.x, ny = -pivot.y, nz = -pivot.z;
    p.x = nx * localMatrix._11 + (nz * localMatrix._31 + ny * localMatrix._21) + localMatrix._41;
    p.y = nz * localMatrix._32 + ny * localMatrix._22 + nx * localMatrix._12 + localMatrix._42;
    p.z = nz * localMatrix._33 + ny * localMatrix._23 + nx * localMatrix._13 + localMatrix._43;
    SetPosition(p);
}

// Diagonal scale product for Scale: the thirteen stores of diag(s) * m that change, written
// in place from by-value copies (the local translation stays).
//! codegen: by-value copies and the term orders -> SOULTREE.md#scale
static inline void ScaleProduct(Matrix4* out, Matrix4 m, Matrix4 s)
{
    out->_11 = s._11 * m._11 + s._13 * m._31 + s._12 * m._21 + s._14 * m._41;
    out->_12 = s._11 * m._12 + s._13 * m._32 + s._12 * m._22 + s._14 * m._42;
    out->_13 = s._11 * m._13 + s._13 * m._33 + s._12 * m._23 + s._14 * m._43;
    out->_14 = s._13 * m._34 + s._11 * m._14 + s._12 * m._24 + s._14 * m._44;
    out->_21 = s._21 * m._11 + s._22 * m._21 + s._23 * m._31 + s._24 * m._41;
    out->_22 = s._21 * m._12 + s._22 * m._22 + s._23 * m._32 + s._24 * m._42;
    out->_23 = s._21 * m._13 + s._22 * m._23 + s._23 * m._33 + s._24 * m._43;
    out->_24 = s._21 * m._14 + s._22 * m._24 + s._23 * m._34 + s._24 * m._44;
    out->_31 = s._31 * m._11 + s._32 * m._21 + s._33 * m._31 + s._34 * m._41;
    out->_32 = s._31 * m._12 + s._32 * m._22 + s._33 * m._32 + s._34 * m._42;
    out->_33 = s._31 * m._13 + s._32 * m._23 + s._33 * m._33 + s._34 * m._43;
    out->_34 = s._31 * m._14 + s._32 * m._24 + s._33 * m._34 + s._34 * m._44;
    out->_44 = s._41 * m._14 + s._42 * m._24 + s._43 * m._34 + s._44 * m._44;
}

// Scales the node along its local axes: localMatrix = diag(x, y, z, 1) *
// localMatrix, the local translation untouched.
//! nonmatching -> SOULTREE.md#scale
void SoultreeObject::Scale(float x, float y, float z)
{
    Matrix4* local = &localMatrix;
    Matrix4 s;
    memset(&s, 0, sizeof(Matrix4));
    s._11 = x;
    s._22 = y;
    s._33 = z;
    s._44 = 1.0f;
    ScaleProduct(local, *local, s);
    InvalidateWorldMatrix();
}

// v * R(world): the upper 3x3 of the world matrix, no translation.
Vec3 SoultreeObject::LocalToWorldDirection(const Vec3& v)
{
    UpdateWorldMatrix();
    Vec3 r;
    r.x = v.y * worldMatrix._21;
    r.x += v.z * worldMatrix._31;
    r.x += v.x * worldMatrix._11;
    r.y = v.y * worldMatrix._22;
    r.y += v.x * worldMatrix._12;
    r.y += v.z * worldMatrix._32;
    r.z = v.y * worldMatrix._23;
    r.z += v.x * worldMatrix._13;
    r.z += v.z * worldMatrix._33;
    return r;
}

// p * worldMatrix with the translation row added.
//! codegen: x and y by statements, z one bracketed expression -> SOULTREE.md#localtoworldpoint
Vec3 SoultreeObject::LocalToWorldPoint(const Vec3& p)
{
    UpdateWorldMatrix();
    Vec3 r;
    r.x = p.y * worldMatrix._21;
    r.x += p.z * worldMatrix._31;
    r.x += p.x * worldMatrix._11;
    r.x += worldMatrix._41;
    r.y = p.y * worldMatrix._22;
    r.y += p.x * worldMatrix._12;
    r.y += p.z * worldMatrix._32;
    r.y += worldMatrix._42;
    r.z = (p.y * worldMatrix._23) + (p.x * worldMatrix._13) + p.z * worldMatrix._33 + worldMatrix._43;
    return r;
}

// In-place inverse of a rigid transform: transpose the rotation, then the translation
// becomes -(t * R^T), stored through a Vec3 temporary into the translation row.
//! codegen: the translation read into z, y, x first -> SOULTREE.md#invertrigid
static inline void InvertRigid(Matrix4& m)
{
    TransposeRotation(m);
    float z = m._43, y = m._42, x = m._41;
    Vec3 t;
    t.x = -(x * m._11 + y * m._21 + z * m._31);
    t.y = -(x * m._12 + y * m._22 + z * m._32);
    t.z = -(x * m._13 + y * m._23 + z * m._33);
    m._41 = t.x;
    m._42 = t.y;
    m._43 = t.z;
}

// v * (upper 3x3 of m), no translation.
//! codegen: v by value, the y row grouped -> SOULTREE.md#worldtolocaldirection
static inline Vec3 RotateDirection(Vec3 v, const Matrix4& m)
{
    Vec3 r;
    r.x = v.x * m._11 + v.y * m._21 + v.z * m._31;
    r.y = v.z * m._32 + (v.x * m._12 + v.y * m._22);
    r.z = v.x * m._13 + v.y * m._23 + v.z * m._33;
    return r;
}

// v * inverse(worldMatrix) for a rigid transform, without the translation:
// the copy is inverted as in WorldToLocalPoint, and the translation row is not
// read.
//! codegen: the whole inverse, not a transpose -> SOULTREE.md#worldtolocaldirection
Vec3 SoultreeObject::WorldToLocalDirection(const Vec3& v)
{
    UpdateWorldMatrix();
    Matrix4 inverse = worldMatrix;
    InvertRigid(inverse);
    return RotateDirection(v, inverse);
}

// p * m with the translation row added.
static inline Vec3 TransformPoint(const Vec3& p, const Matrix4& m)
{
    Vec3 r;
    r.x = p.x * m._11 + p.y * m._21 + p.z * m._31 + m._41;
    r.y = p.x * m._12 + p.y * m._22 + p.z * m._32 + m._42;
    r.z = p.x * m._13 + p.y * m._23 + p.z * m._33 + m._43;
    return r;
}

// p * inverse(worldMatrix) for a rigid transform: copy worldMatrix, invert the
// copy in place, transform the point.
Vec3 SoultreeObject::WorldToLocalPoint(const Vec3& p)
{
    UpdateWorldMatrix();
    Matrix4 inverse = worldMatrix;
    InvertRigid(inverse);
    return TransformPoint(p, inverse);
}

void SoultreeObject::AddChild(SoultreeObject* child)
{
    if (child->parent)
        parent->RemoveChild(child);
    child->parent = this;
    if (!firstChild)
        firstChild = child;
    else
        firstChild->AppendSibling(child);
}

// Appends 'node' after the last sibling of this node.
void SoultreeObject::AppendSibling(SoultreeObject* node)
{
    if (nextSibling) {
        nextSibling->AppendSibling(node);
    } else {
        nextSibling = node;
        node->prevSibling = this;
    }
}

// Unlinks 'child' from this node's child list. The list search has no null
// check (the child is assumed to be present). Each link is cleared only if it is set.
void SoultreeObject::RemoveChild(SoultreeObject* child)
{
    child->InvalidateWorldMatrix();
    SoultreeObject* node = firstChild;
    while (node != child)
        node = node->nextSibling;
    if (node == firstChild)
        firstChild = node->nextSibling;
    if (node->nextSibling)
        node->nextSibling->prevSibling = node->prevSibling;
    if (node->prevSibling)
        node->prevSibling->nextSibling = node->nextSibling;
    if (node->parent)
        node->parent = NULL;
    if (node->nextSibling)
        node->nextSibling = NULL;
    if (node->prevSibling)
        node->prevSibling = NULL;
}

// Nodes in this node's sibling chain and below it, this node included.
int SoultreeObject::CountNodes()
{
    int total = 0;
    if (nextSibling)
        total = nextSibling->CountNodes();
    if (firstChild)
        total += firstChild->CountNodes();
    return total + 1;
}

void SoultreeObject::CollectDescendants(int* count, SoultreeObject** out)
{
    SoultreeObject* child = firstChild;
    while (child) {
        out[*count] = child;
        child = child->nextSibling;
        (*count)++;
    }
    for (child = firstChild; child; child = child->nextSibling)
        child->CollectDescendants(count, out);
}

void SoultreeObject::MarkSubtreeDirty()
{
    subtreeDirty = 1;
    for (SoultreeObject* ancestor = parent; ancestor; ancestor = ancestor->parent)
        ancestor->subtreeDirty = 1;
}

// Depth-first, case-insensitive: siblings before children.
SoultreeObject* SoultreeObject::FindByName(const char* n)
{
    SoultreeObject* found = NULL;
    if (!_stricmp(name, n))
        return this;
    if (nextSibling) {
        found = nextSibling->FindByName(n);
        if (found)
            return found;
    }
    if (firstChild)
        found = firstChild->FindByName(n);
    return found;
}

void SoultreeObject::SetFlag14c()
{
    hidden = 1;
}

void SoultreeObject::ClearFlag14c()
{
    hidden = 0;
}

void SoultreeObject::LoadFromParameters(FileStream* stream, int offset)
{
    parameterBlock = new(__FILE__, 838) ParameterBlock;
    parameterBlock->Attach(stream, offset, 1);
    LoadHierarchyFromParameters();
    if (parameterBlock)
        delete parameterBlock;
}

// Reads a whole hierarchy from a binary stream: the node count, then per
// node its name, local matrix and bounds fields (new nodes come from CreateNode; node 0 is
// this one), then one parent index per node (-1 = none).
void SoultreeObject::LoadHierarchy(FileStream* stream)
{
    SoultreeObject* nodes[256];
    int i;
    stream->Read(&loadedNodeCount, 4, 1);
    nodes[0] = this;
    for (i = 0; i < loadedNodeCount; i++) {
        if (i != 0)
            CreateNode(&nodes[i]);
        stream->Read(nodes[i]->name, 0x80, 1);
        stream->Read(&nodes[i]->localMatrix, 0x40, 1);
        stream->Read(&nodes[i]->hidden, 4, 1);
        stream->Read(&nodes[i]->localBoundsValid, 4, 1);
        stream->Read(&nodes[i]->localBoundsCenter, 0xc, 1);
        stream->Read(&nodes[i]->localBoundsHalfExtent, 0xc, 1);
        stream->Read(&nodes[i]->subtreeBoundsValid, 4, 1);
        stream->Read(&nodes[i]->subtreeBoundsCenter, 0xc, 1);
        stream->Read(&nodes[i]->subtreeBoundsHalfExtent, 0xc, 1);
        nodes[i]->parent = NULL;
        nodes[i]->firstChild = NULL;
        nodes[i]->nextSibling = NULL;
        nodes[i]->prevSibling = NULL;
        nodes[i]->worldValid = 0;
        nodes[i]->parameterBlock = NULL;
    }
    int* parents = new(__FILE__, 880) int[loadedNodeCount];
    stream->Read(parents, 4, loadedNodeCount);
    for (i = 0; i < loadedNodeCount; i++) {
        if (parents[i] != -1)
            nodes[parents[i]]->AddChild(nodes[i]);
    }
}

// Reads the "Object Hierarchy" section of the parameter block
// parameterBlock: one row per node with its name, its parent's name and the 3x4 local matrix.
// Rows whose parent is not "NONE" are attached to the node of that name.
void SoultreeObject::LoadHierarchyFromParameters()
{
    SoultreeObject* nodes[256];
    char parentNames[256][256];
    SoultreeObject* savedParent = parent;
    int count;
    int i, j;
    parent = NULL;
    count = parameterBlock->BeginRows("Object Hierarchy");
    loadedNodeCount = count;
    nodes[0] = this;
    for (i = 1; i < count; i++)
        CreateNode(&nodes[i]);
    for (i = 0; i < count; i++) {
        parameterBlock->ReadRow(NULL);
        parameterBlock->GetRowString(0, nodes[i]->name);
        parameterBlock->GetRowString(1, parentNames[i]);
        parameterBlock->GetRowFloat(2, &nodes[i]->localMatrix._11);
        parameterBlock->GetRowFloat(3, &nodes[i]->localMatrix._12);
        parameterBlock->GetRowFloat(4, &nodes[i]->localMatrix._13);
        parameterBlock->GetRowFloat(5, &nodes[i]->localMatrix._21);
        parameterBlock->GetRowFloat(6, &nodes[i]->localMatrix._22);
        parameterBlock->GetRowFloat(7, &nodes[i]->localMatrix._23);
        parameterBlock->GetRowFloat(8, &nodes[i]->localMatrix._31);
        parameterBlock->GetRowFloat(9, &nodes[i]->localMatrix._32);
        parameterBlock->GetRowFloat(10, &nodes[i]->localMatrix._33);
        parameterBlock->GetRowFloat(11, &nodes[i]->localMatrix._41);
        parameterBlock->GetRowFloat(12, &nodes[i]->localMatrix._42);
        parameterBlock->GetRowFloat(13, &nodes[i]->localMatrix._43);
    }
    for (i = 0; i < count; i++) {
        if (_stricmp(parentNames[i], "NONE")) {
            for (j = 0; j < count; j++) {
                if (!_stricmp(parentNames[i], nodes[j]->name))
                    nodes[j]->AddChild(nodes[i]);
            }
        }
    }
    parent = savedParent;
}

// The node factory used by the clone.
void SoultreeObject::CreateNode(SoultreeObject** out)
{
    *out = new(__FILE__, 938) SoultreeObject(1);
}

// The base node has no geometry of its own to bound, so this does nothing
// (D3DIMSoultreeObject overrides it).
//! order: an identical-code fold, so its place is unknown -> ORIGINAL_UNITS.md#definition-order
void SoultreeObject::UpdateLocalBounds()
{
}

void SoultreeObject::GetLocalBounds(Vec3* center, Vec3* halfExtent)
{
    if (!localBoundsValid)
        UpdateLocalBounds();
    *center = localBoundsCenter;
    *halfExtent = localBoundsHalfExtent;
}

// Bounding box of this node (local bounds as center +- half size, when
// boundsFound is set) grown by every child's subtree, stored as center and half extents.
void SoultreeObject::UpdateSubtreeBounds()
{
    UpdateWorldMatrix();
    Vec3 lo, hi;
    int have;
    lo.z = 0.0f;
    lo.y = 0.0f;
    lo.x = 0.0f;
    hi.z = 0.0f;
    hi.y = 0.0f;
    hi.x = 0.0f;
    have = 0;
    if (boundsFound) {
        have = 1;
        lo = localBoundsCenter - localBoundsHalfExtent;
        hi = localBoundsCenter + localBoundsHalfExtent;
    }
    for (SoultreeObject* c = firstChild; c; c = c->nextSibling)
        c->AccumulateBounds(&have, &lo, &hi, &worldMatrix);
    subtreeBoundsCenter = (hi + lo) * 0.5f;
    subtreeBoundsHalfExtent = (hi - lo) * 0.5f;
}

// A Vec3 whose constructor is called, not expanded: AccumulateBounds builds its
// upper corner through it.
//! codegen: the out-of-line constructor -> SOULTREE.md#accumulatebounds
struct SoultreeOolVec3 : public Vec3 {
    SoultreeOolVec3(float x_, float y_, float z_);
};

// As Vec3's (x, y, z) constructor.
SoultreeOolVec3::SoultreeOolVec3(float x_, float y_, float z_)
{
    x = x_;
    y = y_;
    z = z_;
}

static inline float AbsValue(float v)
{
    return v < 0.0f ? -v : v;
}
// The smaller and the larger of two values.
//! codegen: these two -> SOULTREE.md#accumulatebounds
static inline float MinValue(float a, float b)
{
    return a < b ? a : b;
}
static inline float MaxValue(float a, float b)
{
    return a > b ? a : b;
}

// p in m's space into *r: (p - translation) rotated by the transpose of m's upper 3x3.
//! codegen: p by value -> SOULTREE.md#accumulatebounds
static inline void FramePointTo(Vec3* r, Vec3 p, const Matrix4& m)
{
    p.x -= m._41;
    p.y -= m._42;
    p.z -= m._43;
    r->x = p.x * m._11 + p.y * m._12 + p.z * m._13;
    r->y = p.x * m._21 + p.y * m._22 + p.z * m._23;
    r->z = p.x * m._31 + p.y * m._32 + p.z * m._33;
}

// Grows (*lo, *hi) by this node's local box expressed in frame's space (the box's
// world centre and half-axes moved into frame, the half extents as the sum of |axis|), then
// recurses into the children. *have says whether the box already holds a point.
//! codegen: in-place transforms, the called constructor, min and max -> SOULTREE.md#accumulatebounds
void SoultreeObject::AccumulateBounds(int* have, Vec3* lo, Vec3* hi, const Matrix4* frame)
{
    if (boundsFound) {
        Vec3 ax = Vec3(localBoundsHalfExtent.x, 0.0f, 0.0f);
        Vec3 ay = Vec3(0.0f, localBoundsHalfExtent.y, 0.0f);
        Vec3 az = Vec3(0.0f, 0.0f, localBoundsHalfExtent.z);
        Vec3 center = LocalToWorldPoint(localBoundsCenter);
        ax = LocalToWorldDirection(ax);
        ay = LocalToWorldDirection(ay);
        az = LocalToWorldDirection(az);
        FramePointTo(&center, center, *frame);
        RotateByRowsTo(&ax, ax, *frame);
        RotateByRowsTo(&ay, ay, *frame);
        RotateByRowsTo(&az, az, *frame);
        Vec3 extent;
        extent.x = AbsValue(ax.x) + AbsValue(ay.x) + AbsValue(az.x);
        extent.y = AbsValue(ax.y) + AbsValue(ay.y) + AbsValue(az.y);
        extent.z = AbsValue(ax.z) + AbsValue(ay.z) + AbsValue(az.z);
        if (*have) {
            Vec3 boxLo = center - extent;
            Vec3 boxHi = SoultreeOolVec3(center.x + extent.x, center.y + extent.y, center.z + extent.z);
            lo->x = MinValue(lo->x, boxLo.x);
            lo->y = MinValue(lo->y, boxLo.y);
            lo->z = MinValue(lo->z, boxLo.z);
            hi->x = MaxValue(hi->x, boxHi.x);
            hi->y = MaxValue(hi->y, boxHi.y);
            hi->z = MaxValue(hi->z, boxHi.z);
        } else {
            *lo = center - extent;
            *hi = center + extent;
            *have = 1;
        }
    }
    for (SoultreeObject* child = firstChild; child; child = child->nextSibling)
        child->AccumulateBounds(have, lo, hi, frame);
}

void SoultreeObject::GetSubtreeBounds(Vec3* center, Vec3* extents)
{
    if (subtreeDirty)
        UpdateSubtreeBounds();
    *center = subtreeBoundsCenter;
    *extents = subtreeBoundsHalfExtent;
}

// World-space box of the subtree: the centre through the world matrix, the half
// extents as the sum of |axis| for the diagonal half-extent axes times its 3x3.
//! codegen: the locals and the row groupings -> SOULTREE.md#getworldbounds
void SoultreeObject::GetWorldBounds(Vec3* lo, Vec3* hi)
{
    if (subtreeDirty)
        UpdateSubtreeBounds();
    Vec3 axisX(subtreeBoundsHalfExtent.x, 0.0f, 0.0f);
    Vec3 axisY(0.0f, subtreeBoundsHalfExtent.y, 0.0f);
    Vec3 axisZ(0.0f, 0.0f, subtreeBoundsHalfExtent.z);
    UpdateWorldMatrix();
    Vec3 c = subtreeBoundsCenter;
    Vec3 w(c.x * worldMatrix._11 + c.y * worldMatrix._21 + c.z * worldMatrix._31 + worldMatrix._41,
           c.x * worldMatrix._12 + (c.y * worldMatrix._22 + c.z * worldMatrix._32) + worldMatrix._42,
           c.x * worldMatrix._13 + (c.y * worldMatrix._23 + c.z * worldMatrix._33) + worldMatrix._43);
    float a[3][3];
    a[0][0] = axisX.x * worldMatrix._11;
    a[0][1] = axisX.x * worldMatrix._12;
    a[0][2] = axisX.x * worldMatrix._13;
    a[1][0] = axisY.y * worldMatrix._21;
    a[1][1] = axisY.y * worldMatrix._22;
    a[1][2] = axisY.y * worldMatrix._23;
    a[2][0] = axisZ.z * worldMatrix._31;
    a[2][1] = axisZ.z * worldMatrix._32;
    a[2][2] = axisZ.z * worldMatrix._33;
    Vec3 ext;
    float x0 = AbsValue(a[0][0]);
    float x1 = AbsValue(a[1][0]);
    float x2 = AbsValue(a[2][0]);
    ext.x = x0 + x1 + x2;
    float y0 = AbsValue(a[0][1]);
    float y1 = AbsValue(a[1][1]);
    float y2 = AbsValue(a[2][1]);
    ext.y = y0 + y1 + y2;
    float z0 = AbsValue(a[0][2]);
    float z1 = AbsValue(a[1][2]);
    float z2 = AbsValue(a[2][2]);
    ext.z = z0 + z1 + z2;
    lo->x = w.x - ext.x;
    lo->y = w.y - ext.y;
    lo->z = w.z - ext.z;
    hi->x = ext.x + w.x;
    hi->y = ext.y + w.y;
    hi->z = ext.z + w.z;
}

// Makes this node a parentless copy of src's subtree.
void SoultreeObject::CloneFrom(SoultreeObject* src)
{
    parent = NULL;
    CopySubtree(src, this);
}

// Copies src into dst, then clones src's later siblings and children
// through CreateNode.
void SoultreeObject::CopySubtree(SoultreeObject* src, SoultreeObject* dst)
{
    strcpy(dst->name, src->name);
    dst->localMatrix = src->localMatrix;
    dst->worldValid = 0;
    dst->hidden = src->hidden;
    dst->localBoundsValid = 0;
    if (src->nextSibling) {
        CreateNode(&dst->nextSibling);
        dst->nextSibling->parent = dst->parent;
        dst->nextSibling->prevSibling = dst;
        CopySubtree(src->nextSibling, dst->nextSibling);
    } else {
        dst->nextSibling = NULL;
    }
    if (src->firstChild) {
        CreateNode(&dst->firstChild);
        dst->firstChild->parent = dst;
        CopySubtree(src->firstChild, dst->firstChild);
    } else {
        dst->firstChild = NULL;
    }
}

// Forwards to the children first.
int SoultreeObject::AttachRenderContext(RenderTarget* context)
{
    for (SoultreeObject* c = firstChild; c; c = c->nextSibling)
        c->AttachRenderContext(context);
    return GameObject::AttachRenderContext(context);
}

// Identity local matrices for this node, its later siblings and its
// descendants.
void SoultreeObject::ResetLocalMatrices()
{
    worldValid = 0;
    localMatrix = IdentityMatrix();
    if (nextSibling)
        nextSibling->ResetLocalMatrices();
    if (firstChild)
        firstChild->ResetLocalMatrices();
}

void SoultreeObject::UpdateQuadtreeCell()
{
    Vec3 lo, hi;
    GetWorldBounds(&lo, &hi);
    unsigned int code = g_collisionQuadTree->ComputeCode(lo.x, lo.z, hi.x, hi.z);
    if (code != (unsigned int)quadtreeCell) {
        if (quadtreeCell != 15)
            g_collisionQuadTree->Remove(this, quadtreeCell);
        quadtreeCell = code;
        if (code != 15)
            g_collisionQuadTree->Insert(this, code, lo.y, hi.y);
    } else {
        g_collisionQuadTree->UpdateRange(this, quadtreeCell, lo.y, hi.y);
    }
}

void SoultreeObject::RemoveFromQuadtree()
{
    if (inQuadtree && g_collisionQuadTree && quadtreeCell != 15)
        g_collisionQuadTree->Remove(this, quadtreeCell);
    inQuadtree = 0;
    quadtreeCell = 15;
}

// Appends this node to the node array unless it is listed already; the array
// grows by 20 entries.
void SoultreeObject::RegisterNode()
{
    int i;
    for (i = 0; i < g_soultreeNodeCount; i++)
        if (g_soultreeNodes[i] == this)
            return;
    if (g_soultreeNodeCount + 1 > g_soultreeNodeCapacity) {
        g_soultreeNodes = (SoultreeObject**)DebugRealloc(g_soultreeNodes,
            (g_soultreeNodeCapacity + 20) * sizeof(SoultreeObject*), __FILE__, 1179);
        g_soultreeNodeCapacity += 20;
    }
    g_soultreeNodes[g_soultreeNodeCount] = this;
    g_soultreeNodeCount++;
}

// Removes this node from the node array (the last entry takes its place).
void SoultreeObject::UnregisterNode()
{
    int i;
    for (i = 0; i < g_soultreeNodeCount; i++) {
        if (g_soultreeNodes[i] == this) {
            if (i < g_soultreeNodeCount)
                g_soultreeNodes[i] = g_soultreeNodes[g_soultreeNodeCount - 1];
            g_soultreeNodeCount--;
            return;
        }
    }
}
