// soultree.cpp -- SoultreeObject, the scene-graph node (retail D:\aardvark\VC\krusty2\soultree.cpp).
//
// Unit evidence:
//  * __FILE__ literal 0x00574028, referenced (operand addresses) at 0x004fdb7d (line 0x346),
//    0x004fdd56 (0x370), 0x004fe03c (0x3aa) and 0x004feded (0x49b), all inside SoultreeObject
//    methods.
//  * Extent 0x004fb2b0..0x004fefd8: from the constructor (first SoultreeObject vptr write)
//    through the unit's Math3D.h vector initializers (0x004fee70..0x004fefab, vectors
//    0x00689e88..0x00689ec0) to the out-of-line COMDAT transpose 0x004fefb0. It lies between
//    SkyCube (vtable 0x00557ba8, 0x004fb1e0..0x004fb2ac, no __FILE__; alphabetically
//    SelectiveGravityModel < Shock < SkyCube < soultree) and SoultreeMaterial.cpp (0x004fefe0).
//  * The node array 0x00689ec4/0x00689ec8/0x00689ecc directly follows this unit's vectors in
//    .bss and only RegisterNode/UnregisterNode write it.
// Class identity and offsets: core/SoultreeObject.h. Method names are tier 3.
//
// Every function below is strict exact except the two near misses, which carry a
// "Not exact" line: SetMatrixIn 0x004fb8c0 (with the transpose COMDAT 0x004fefb0) and Scale
// 0x004fd340.  They and SetAxesIn 0x004fc050 (exact) moved in from samples/physics/helpers.
#include <math.h>
#include <string.h>
#include "math/Math3D.h"
#include "core/DebugAlloc.h"
#include "broadphase/Quadtree.h"
#include "../../reconstructed/FileStream.h"
#include "../../reconstructed/Parameterblocks.h"   // ParameterBlock (0x5c4 bytes, operator new at 0x004fdb83)

#include "../../reconstructed/TypeRegistry.h"   // g_TypeRegistry 0x00575744

extern QuadTree* g_collisionQuadTree;                     // 0x0068aba4

// 0x00436500 (cdecl): out = b * a in the row-vector convention (collision area,
// collision/CollisionObject.cpp).
void CollisionMatrixMultiply(Matrix4* out, const Matrix4* a, const Matrix4* b);

// 0x004a1410 (cdecl, hidden result pointer): the identity matrix.
Matrix4 IdentityMatrix();

// Identity in place (expanded inline by the constructor).
static inline void SetIdentity(Matrix4* m)
{
    memset(m, 0, sizeof(Matrix4));
    m->_44 = 1.0f;
    m->_33 = 1.0f;
    m->_22 = 1.0f;
    m->_11 = 1.0f;
}

// Rotation by 'angle' radians about the axis (x, y, z), normalized first (row-vector
// convention). Expanded inline by RotateAbout and SetRotation.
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

// The 4x4 product of MatrixMultiply (0x0042a1a0, math/Math3D.h) expanded inline: in the
// row-vector convention *out = b * a. Same text as the out-of-line body.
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

// Node array (0x00689ec4 pointer, 0x00689ec8 count, 0x00689ecc capacity). Read by
// SoultreeQuadTreeRenderer.cpp, so external.
SoultreeObject** g_soultreeNodes;
int g_soultreeNodeCount;
int g_soultreeNodeCapacity;

// Swap across the diagonal of the upper 3x3 (retail does this in place on a stack copy).
static inline void TransposeRotation(Matrix4& m)
{
    float t;
    t = m._12; m._12 = m._21; m._21 = t;
    t = m._13; m._13 = m._31; m._31 = t;
    t = m._23; m._23 = m._32; m._32 = t;
}

// v rotated by the transpose of m's upper 3x3 (dot with the ROWS of m) into *r. v is taken by
// value: GetMatrixIn passes its own delta as both, so VC6 copies v first (retail's copy of
// the delta, its x row reading the original and the y and z rows the copy). Returning a Vec3
// (named result, Vec3(...) or a by-value result assigned back) leaves the copy out (308/494).
static inline void RotateByRowsTo(Vec3* r, Vec3 v, const Matrix4& m)
{
    r->x = v.x * m._11 + v.y * m._12 + v.z * m._13;
    r->y = v.x * m._21 + v.y * m._22 + v.z * m._23;
    r->z = v.x * m._31 + v.y * m._32 + v.z * m._33;
}

// 0x004fb2b0. QuadTreeObject's inline constructor, then GameObject(a); identity local
// matrix, zero world matrix, empty links and bounds; both type-id bytes get the
// "SoultreeObject" id.
SoultreeObject::SoultreeObject(int flags)
    : GameObject(flags)
{
    parent = 0;
    firstChild = 0;
    prevSibling = 0;
    nextSibling = 0;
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

// 0x004fb430 (scalar deleting wrapper 0x004fb400). Detaches from the parent, releases the
// children (GameObject slot 2), leaves the quadtree and the node array.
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

// 0x004fb4f0. worldMatrix = localMatrix * parent->worldMatrix, refreshing the parent chain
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

// 0x004fb850. Marks the ancestors' subtree flag, then invalidates this node and its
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

// 0x004fb880.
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

// Transposes the upper 3x3 of *m in place. GetMatrixIn and SetAxesIn expand it inline;
// SetMatrixIn calls the out-of-line COMDAT copy 0x004fefb0 (emitted at the end of the unit,
// after the vector initializers). This body matches 0x004fefb0 exactly.
inline void TransposeRotation3x3(Matrix4* m)
{
    float t;
    t = m->_12; m->_12 = m->_21; m->_21 = t;
    t = m->_13; m->_13 = m->_31; m->_31 = t;
    t = m->_23; m->_23 = m->_32; m->_32 = t;
}

// 0x0042a4b0 (src/krusty2/bvh/BoundingBoxTreeQuery.cpp, cdecl): *out = v * transpose(R(*m)).
void Vec3TransformNormalTranspose(Vec3* out, Vec3 v, const Matrix4* m);


// 0x004fb8c0. Inverse direction of GetMatrixIn: makes this node's matrix equal *m given in
// 'frame' space. frame == this stores *m as the local matrix (0x004fca30); otherwise *m is
// first carried into world space in place (*m = *m * frame->worldMatrix) and then
// re-expressed relative to this node's parent. Tier 2 data flow, tier 3 names.
// Not exact (strict 1075/1096): same size, frame (0x90), calls and slot order as retail. Only
// the lea/push of the first transpose's argument is scheduled two x87 instructions earlier
// than in retail (before the delta.y store instead of before the delta.z store). Building
// delta with the Vec3 constructor is what makes VC6 call 0x004fefb0 for both transposes and
// swap the two matrix slots to retail's order; with three component stores it expands the
// first transpose (262/1096). Failed forms: Vec3(...) assigned (255, frame 0x9c),
// TranslationOf(transposed) - TranslationOf(parentWorld) (870, 11 calls), delta from *m
// before the copy (224), parentWorld declared after transposed (107), passing &localMatrix
// without the local pointer (122: the tail is duplicated and this stays in ebp).
// Also 262 with three component stores: operator- on `*(Vec3*)&transposed._41`,
// `else if (frame)`, const& casts on the MatrixProduct arguments, one to eight empty
// blocks before the transpose.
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

// 0x004fbd10.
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

// 0x004fbd70, ret 0x10. Builds the local rotation from row 2 = *axisZ and row 1 = *axisY
// (row 0 = y x z), keeping the local translation. With 'orthogonalize', r = y x z first
// replaces y by z x r (keepZ) or z by r x y. Both axes are normalized through the out-of-line
// helpers (0x0040ae30, 0x00460c00, 0x005015b0); row 0 comes from 0x00515600.
// The inline cross products need Math3D.h's parenthesised first products (fsubp between the
// load and the store of the copied component, docs/VC6_OPERAND_ORDER.md section 3).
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

// (y x z) written as retail orders it: the first vector's components are the left factors.
// Bracketed products: unbracketed, VC6 stores the y/z copies before the r.y and r.z fsubp
// where retail stores them after (Session 14).
static inline Vec3 CrossOfYAndZ(const Vec3& z, const Vec3& y)
{
    Vec3 r;
    r.x = (z.z * y.y) - (z.y * y.z);
    r.y = (z.x * y.z) - (z.z * y.x);
    r.z = (z.y * y.x) - (z.x * y.y);
    return r;
}

// 0x004fc050. Inverse of GetAxesIn: builds a rotation whose row 2 is *axisZ and row 1 is
// *axisY (both given in 'frame' space), row 0 = cross(row1, row2), and stores it into
// localMatrix, keeping the old local translation. See SoultreeObject.h for the data flow.
// EXACT 1171/1171. One Vec3 `x` at the block's scope holds the orthogonalising cross product and
// then row 0: retail keeps both in one 12-byte slot (nearest esp after z and y), all five call
// results and the inline cross's result in the next, then pos. With a separate `normal` in the
// orthogonalize block VC6 colours it with the later call results instead and the three slots come
// out as temporaries, pos, normal (1137, same instructions). Also needed: the row-0 cross product
// through a named Vec3, the frame == this product passing localMatrix as a and axes as b (retail
// copies axes into the last argument first), localMatrix reached through a pointer held across
// the parent branch, the delta rotated into itself (GetMatrixIn's form) and bracketed products
// in CrossOfYAndZ. Forms that did not regroup the slots while `normal` was a second local:
// dropping the z/y block, bracing x, normal at block scope or no named normal, constructor-form
// CrossOfYAndZ, inline helpers for the orthogonalise step and the row stores (1129), pos/axes/end
// stores as Vec3 copies. `x` initialised from the cross ahead of the orthogonalize test (177) and
// z/y/x at function scope (475) are worse.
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

// 0x004fc4f0. Local rotation rows 2 and 1; either output may be null.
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

// 0x004fc540. World axes (rows 2 and 1 of the world matrix) in 'frame' space; (0,0,1) and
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

// 0x004fc630. Sets the local translation (localMatrix row 3) and invalidates the world
// matrix. __thiscall, ret 0xc.
void SoultreeObject::SetPosition(float x, float y, float z)
{
    localMatrix._41 = x;
    localMatrix._42 = y;
    localMatrix._43 = z;
    InvalidateWorldMatrix();
}

// 0x004fc660. Same, from a vector.
void SoultreeObject::SetPosition(const Vec3& p)
{
    localMatrix._41 = p.x;
    localMatrix._42 = p.y;
    localMatrix._43 = p.z;
    InvalidateWorldMatrix();
}

// 0x004fc690.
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

// 0x004fc740.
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

// 0x004fc850.
void SoultreeObject::Translate(const Vec3* delta)
{
    localMatrix._41 = delta->x + localMatrix._41;
    localMatrix._42 = delta->y + localMatrix._42;
    localMatrix._43 = delta->z + localMatrix._43;
    InvalidateWorldMatrix();
}

// 0x004fc890.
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

// 0x004fc970. Writes the local translation to *out and returns out.
Vec3* SoultreeObject::GetPosition(Vec3* out)
{
    out->x = localMatrix._41;
    out->y = localMatrix._42;
    out->z = localMatrix._43;
    return out;
}

// 0x004fc9a0. Position expressed in 'frame' space: the local translation when frame == this,
// otherwise the world translation, converted through frame->WorldToLocalPoint when frame is
// non-null. __thiscall, ret 8.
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

// 0x004fca30.
void SoultreeObject::SetLocalMatrix(const Matrix4* m)
{
    localMatrix = *m;
    InvalidateWorldMatrix();
}

// 0x004fca60.
void SoultreeObject::GetLocalMatrix(Matrix4* out)
{
    *out = localMatrix;
}

// 0x004fca80. Frame == this: identity. Otherwise *out = world matrix; when 'frame' has a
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

// 0x004fcc70.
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

// 0x004fcce0. Rotates the local matrix about the axis (x, y, z) (normalized here) by 'angle'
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

// 0x004fceb0. RotateAbout with the axis as a vector.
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

// 0x004fd090. Replaces the local rotation by the rotation about (x, y, z) by 'angle', keeping
// the local translation.
void SoultreeObject::SetRotation(float x, float y, float z, float angle)
{
    Vec3 pos;
    GetPosition(&pos);
    AxisAngleMatrix(&localMatrix, x, y, z, angle);
    SetPosition(pos);
}

// 0x004fd1f0. The local point 'pivot' is converted to the parent's space (p = pivot * local,
// translation included) and stored as the position; the node is then rotated by (axis, angle)
// via Rotate; finally the position is set to p - pivot * R(new local), i.e. translation +
// (-pivot) * rotation, so that the pivot keeps its place after the rotation.  Each row is one
// expression; the first block's rows and the second block's x row group the z and y products,
// which VC6 emits before the x product.  Accumulating the first block one term per statement
// puts the second SetPosition's &p push before the y row's store instead of after the z row's
// products.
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

// Not exact (strict 618/630; docs/SOULTREE_SCALE.md)
// 0x004fd340 Scale (630 bytes): localMatrix = diag(x, y, z, 1) * localMatrix, written
//   in place from a copy, leaving the local translation (+0xe8..+0xf0) untouched (retail stores
//   13 of the 16 elements), then InvalidateWorldMatrix. Prologue, frame, the copy through an
//   inline helper's by-value parameter and rows 2-3 match. Writing _11.._13 as k = 1,3,2,4 and
//   _14 as k = 3,1,2,4 (found by a greedy per-row search of all 24 term orders) lifts it from
//   596 to 618; what remains is operand order inside the s13 product of _11.._14 (retail loads
//   m3j first, then fmul s13) and two _44 products. Factor order, parameter order, `const&`
//   for either operand, dropping the `local` pointer and regrouping (four groupings) do not
//   move the s13 operands. Dead-local counts change the term order mod 8 (the count in Scale
//   and in ScaleProduct add up): seven extra locals reach 620/630 with _14 back in written
//   order, still with the s13 operand order. Earlier forms: a full 16-element product with
//   the translation restored, a temporary result, SetIdentity or reversed diagonal stores and
//   accumulation (`t += ...`); with both operands by value (as MatrixMultiply 0x0042a1a0 takes
//   them; VC6 reads the unmodified `s` in place).
//   Rechecked 2026-10-11: the count windows repeat every 32 locals, not 8 (n and n + 32
//   give the same code; windows at 6-7 (_44), 9-10 (row 3), 12-13 (row 2), 15 (row 1));
//   with this form every count 0..31 stays at 618, and the written k order with 0..31
//   locals is no better. Locals of any type count one each; uninitialised unused ones
//   and extra statements count nothing.
//   Session 15: the 13 products written out in Scale itself on a `Matrix4 m = localMatrix`
//   copy (no helper parameters), in written or the k = 1,3,2,4 order: 45-52 (661 bytes)
//   stored to the member, 580-586 through the `local` pointer; s13 stays s-first.
//   Round 9 (2026-11-14): retail's emitted order per row is k = 2, 3, 4, 1 for row 1 (m
//   first in the k = 3 and 4 products, s._12 loaded before the copy), 4, 3, 1, 2 for row
//   2, 4, 2, 1, 3 for row 3 and 2, 1, 3, 4 for _44, the diagonal term last each time
//   (folded to the parameter or to m._44). Writing row 1 literally that way is 550, with
//   the three off-diagonal terms parenthesised 591 or 547, m._3J first in the present
//   order 606; the diagonal stores in reverse order 618; no `local` pointer 38.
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

// 0x004fd5c0. v * R(world): the upper 3x3 of the world matrix, no translation.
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

// 0x004fd660. p * worldMatrix with the translation row added. x and y are accumulated
// statement by statement like 0x004fd5c0; z is one expression whose first two products
// are parenthesised (docs/VC6_OPERAND_ORDER.md section 3), which issues retail's
// 'mov ecx,eax' (the result pointer) before the last faddp of z; z written as statements
// keeps the faddp first (164/168).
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
// becomes -(t * R^T). Stored through a Vec3 temporary into the translation row. Reading
// the translation into scalars z, y, x first gives retail's y-row term order and the
// second swap's integer move schedule (with m._41.. read in place: 273/285).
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

// v * (upper 3x3 of m), no translation. v is taken by value (retail copies it to the
// stack). The y row groups its x and y products: the flat sum loads them in the other
// order.
static inline Vec3 RotateDirection(Vec3 v, const Matrix4& m)
{
    Vec3 r;
    r.x = v.x * m._11 + v.y * m._21 + v.z * m._31;
    r.y = v.z * m._32 + (v.x * m._12 + v.y * m._22);
    r.z = v.x * m._13 + v.y * m._23 + v.z * m._33;
    return r;
}

// 0x004fd710. v * inverse(worldMatrix) for a rigid transform, without the translation:
// the copy is inverted with the same InvertRigid as WorldToLocalPoint, and VC6 drops the
// translation row that nothing reads. Retail loads v.x before m._11 in the x row; a bare
// transpose loads m._11 first. Strong inference: the removed translation products read
// m._11 before v is copied, so m._11's leaf is the older one.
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

// 0x004fd7f0. p * inverse(worldMatrix) for a rigid transform: copy worldMatrix, invert the
// copy in place, transform the point.
Vec3 SoultreeObject::WorldToLocalPoint(const Vec3& p)
{
    UpdateWorldMatrix();
    Matrix4 inverse = worldMatrix;
    InvertRigid(inverse);
    return TransformPoint(p, inverse);
}

// 0x004fd910.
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

// 0x004fd960. Appends 'node' after the last sibling of this node.
void SoultreeObject::AppendSibling(SoultreeObject* node)
{
    if (nextSibling) {
        nextSibling->AppendSibling(node);
    } else {
        nextSibling = node;
        node->prevSibling = this;
    }
}

// 0x004fd990. Unlinks 'child' from this node's child list. The list search has no null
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
        node->parent = 0;
    if (node->nextSibling)
        node->nextSibling = 0;
    if (node->prevSibling)
        node->prevSibling = 0;
}

// 0x004fda30. Nodes in this node's sibling chain and below it, this node included.
int SoultreeObject::CountNodes()
{
    int total = 0;
    if (nextSibling)
        total = nextSibling->CountNodes();
    if (firstChild)
        total += firstChild->CountNodes();
    return total + 1;
}

// 0x004fda60.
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

// 0x004fdab0.
void SoultreeObject::MarkSubtreeDirty()
{
    subtreeDirty = 1;
    for (SoultreeObject* ancestor = parent; ancestor; ancestor = ancestor->parent)
        ancestor->subtreeDirty = 1;
}

// 0x004fdae0. Depth-first, case-insensitive: siblings before children.
SoultreeObject* SoultreeObject::FindByName(const char* n)
{
    SoultreeObject* found = 0;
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

// 0x004fdb40.
void SoultreeObject::SetFlag14c()
{
    hidden = 1;
}

// 0x004fdb50.
void SoultreeObject::ClearFlag14c()
{
    hidden = 0;
}

// 0x004fdb60.
void SoultreeObject::LoadFromParameters(FileStream* stream, int offset)
{
    parameterBlock = new(__FILE__, 0x346) ParameterBlock;
    parameterBlock->Attach(stream, offset, 1);
    LoadHierarchyFromParameters();
    if (parameterBlock)
        delete parameterBlock;
}

// 0x004fdc00. Slot 2: reads a whole hierarchy from a binary stream: the node count, then per
// node its name, local matrix and bounds fields (new nodes come from slot 4; node 0 is this
// one), then one parent index per node (-1 = none, __FILE__ line 0x370).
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
        nodes[i]->parent = 0;
        nodes[i]->firstChild = 0;
        nodes[i]->nextSibling = 0;
        nodes[i]->prevSibling = 0;
        nodes[i]->worldValid = 0;
        nodes[i]->parameterBlock = 0;
    }
    int* parents = new(__FILE__, 0x370) int[loadedNodeCount];
    stream->Read(parents, 4, loadedNodeCount);
    for (i = 0; i < loadedNodeCount; i++) {
        if (parents[i] != -1)
            nodes[parents[i]]->AddChild(nodes[i]);
    }
}

// 0x004fddc0. Slot 3: reads the "Object Hierarchy" section of the parameter block
// parameterBlock: one row per node with its name, its parent's name and the 3x4 local matrix.
// Rows whose parent is not "NONE" are attached to the node of that name.
void SoultreeObject::LoadHierarchyFromParameters()
{
    SoultreeObject* nodes[256];
    char parentNames[256][256];
    SoultreeObject* savedParent = parent;
    int count;
    int i, j;
    parent = 0;
    count = parameterBlock->BeginRows("Object Hierarchy");
    loadedNodeCount = count;
    nodes[0] = this;
    for (i = 1; i < count; i++)
        CreateNode(&nodes[i]);
    for (i = 0; i < count; i++) {
        parameterBlock->ReadRow(0);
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

// 0x004fe020. Slot 4: the node factory used by the clone.
void SoultreeObject::CreateNode(SoultreeObject** out)
{
    *out = new(__FILE__, 0x3aa) SoultreeObject(1);
}

// Slot 5 (vtable 0x00557c18): the base node has no geometry of its own to bound,
// so this does nothing (D3DIMSoultreeObject overrides it). The linker folded it
// (/OPT:ICF) into the shared empty body 0x00464e90, so its place in this unit is
// not known; it follows slot 4.
void SoultreeObject::UpdateLocalBounds()
{
}

// 0x004fe0a0.
void SoultreeObject::GetLocalBounds(Vec3* center, Vec3* halfExtent)
{
    if (!localBoundsValid)
        UpdateLocalBounds();
    *center = localBoundsCenter;
    *halfExtent = localBoundsHalfExtent;
}

// 0x004fe0f0. Bounding box of this node (local bounds as center +- half size, when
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

// Vec3 whose (x, y, z) constructor is out of line in retail (0x00404e60, thiscall, ret 0xc);
// AccumulateBounds builds its upper corner through this call view.
struct SoultreeOolVec3 : public Vec3 {
    SoultreeOolVec3(float x_, float y_, float z_);
};

// Complete 0x00404e60 constructor behavior for this provisional call view.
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
static inline float MinValue(float a, float b)
{
    return a < b ? a : b;
}
static inline float MaxValue(float a, float b)
{
    return a > b ? a : b;
}

// p in m's space into *r: (p - translation) rotated by the transpose of m's upper 3x3. p is
// taken by value (AccumulateBounds passes its own centre as both).
static inline void FramePointTo(Vec3* r, Vec3 p, const Matrix4& m)
{
    p.x -= m._41;
    p.y -= m._42;
    p.z -= m._43;
    r->x = p.x * m._11 + p.y * m._12 + p.z * m._13;
    r->y = p.x * m._21 + p.y * m._22 + p.z * m._23;
    r->z = p.x * m._31 + p.y * m._32 + p.z * m._33;
}

// 0x004fe2e0. Grows (*lo, *hi) by this node's local box expressed in frame's space (the box's
// world centre and half-axes moved into frame, the half extents as the sum of |axis|), then
// recurses into the children. *have says whether the box already holds a point. The in-place
// transforms (x row from the original, y and z rows from the by-value copy), the out-of-line
// constructor for hi and the Min/Max helpers (the loaded corner stays on the x87 stack and is
// stored unconditionally) are all needed for the exact bytes.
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

// 0x004fe850.
void SoultreeObject::GetSubtreeBounds(Vec3* center, Vec3* extents)
{
    if (subtreeDirty)
        UpdateSubtreeBounds();
    *center = subtreeBoundsCenter;
    *extents = subtreeBoundsHalfExtent;
}

// 0x004fe8a0. World-space box of the subtree: the centre through the world matrix, the half
// extents as the sum of |axis| for the diagonal half-extent axes times its 3x3. The Math3D Vec3
// axis locals (zero stores dead) give retail's frame (c, axes, w, a); w through the Vec3
// constructor makes VC6 consume w in the hi adds and pop ext at the end; the nine |a| terms as
// float locals avoid the fxch pairs of plain sums; the x row of w written flat and the y and z
// rows with their last two products grouped place retail's pop esi.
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

// 0x004feb10. Slot 7: makes this node a parentless copy of src's subtree.
void SoultreeObject::CloneFrom(SoultreeObject* src)
{
    parent = 0;
    CopySubtree(src, this);
}

// 0x004feb30. Slot 8: copies src into dst, then clones src's later siblings and children
// through the factory (slot 4).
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
        dst->nextSibling = 0;
    }
    if (src->firstChild) {
        CreateNode(&dst->firstChild);
        dst->firstChild->parent = dst;
        CopySubtree(src->firstChild, dst->firstChild);
    } else {
        dst->firstChild = 0;
    }
}

// 0x004fec30. GameObject slot 25: forwards to the children first.
int SoultreeObject::AttachRenderContext(void* context)
{
    for (SoultreeObject* c = firstChild; c; c = c->nextSibling)
        c->AttachRenderContext(context);
    return GameObject::AttachRenderContext(context);
}

// 0x004fec70. Slot 6: identity local matrices for this node, its later siblings and its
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

// 0x004fecd0.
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

// 0x004fed70.
void SoultreeObject::RemoveFromQuadtree()
{
    if (inQuadtree && g_collisionQuadTree && quadtreeCell != 15)
        g_collisionQuadTree->Remove(this, quadtreeCell);
    inQuadtree = 0;
    quadtreeCell = 15;
}

// 0x004fedb0. Appends this node to the node array unless it is listed already; the array
// grows by 20 entries (__FILE__ line 0x49b).
void SoultreeObject::RegisterNode()
{
    int i;
    for (i = 0; i < g_soultreeNodeCount; i++)
        if (g_soultreeNodes[i] == this)
            return;
    if (g_soultreeNodeCount + 1 > g_soultreeNodeCapacity) {
        g_soultreeNodes = (SoultreeObject**)DebugRealloc(g_soultreeNodes,
            (g_soultreeNodeCapacity + 20) * sizeof(SoultreeObject*), __FILE__, 0x49b);
        g_soultreeNodeCapacity += 20;
    }
    g_soultreeNodes[g_soultreeNodeCount] = this;
    g_soultreeNodeCount++;
}

// 0x004fee30. Removes this node from the node array (the last entry takes its place).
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
