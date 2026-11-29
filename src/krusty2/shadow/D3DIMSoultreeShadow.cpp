// D3DIMSoultreeShadow.cpp -- reconstruction of D:\aardvark\VC\krusty2\D3DIMSoultreeShadow.cpp.
// owner: D3DIMSoultreeShadow.cpp. Slot 30 (0x446f40) pushes this file's __FILE__ 0x568cac, and the
// other methods are contiguous members of the same class (bracket 0x445feb..0x447a67).
#include <string.h>

#include "D3DIMSoultreeShadow.h"
#include "math/Vec3.h"
#include "../../reconstructed/Matrix4.h"
#include "core/SoultreeObject.h"
#include "../../reconstructed/D3DIMSoulTree.h"
#include "../../reconstructed/PCRenderTarget.h"
#include "../../reconstructed/Camera.h"
#include "../../reconstructed/ShadowCamera.h"
#include "../../reconstructed/PCTextureMap.h"
#include "../../reconstructed/D3DConstants.h"
#include "../../reconstructed/ClipRectangle.h"
#include "math/FloatToIntFistp.h"

// Per-TU vector constants (tier 2): 0x004477d0..0x004478d0 are the four VC6 dynamic initializers
// that many retail TUs have, as in ProjectedShadow.cpp: jmp thunks $E2/$E5/$E8/$E11 into bodies
// $E1/$E4/$E7/$E10 that build (0,0,0), (1,0,0), (0,1,0), (0,0,1) in a temporary and copy it into
// private globals (0x0057efa8, 0x0057efb8, 0x0057efc8, 0x0057ef98).  Copy-initialisation gives
// the temporary-then-copy shape.
struct ShadowConstVec3 {
    float x, y, z;
    ShadowConstVec3(float x_, float y_, float z_) { x = x_; y = y_; z = z_; }
};
static const ShadowConstVec3 kVec3Zero = ShadowConstVec3(0.0f, 0.0f, 0.0f);
static const ShadowConstVec3 kVec3XAxis = ShadowConstVec3(1.0f, 0.0f, 0.0f);
static const ShadowConstVec3 kVec3YAxis = ShadowConstVec3(0.0f, 1.0f, 0.0f);
static const ShadowConstVec3 kVec3ZAxis = ShadowConstVec3(0.0f, 0.0f, 1.0f);

// 0x005995b8..0x0059ad28: 3000 shorts filled with their index by the ctor (tier 2: the loop
// `mov [eax],cx; add eax,2; inc ecx; cmp eax,0x59ad28`).  PROVISIONAL name.
short g_d3dimShadowIndexTable[3000];

D3DIMSoultreeShadow::D3DIMSoultreeShadow(int flags)
    : ShadowReceiver(flags)
{
    caster = 0;
    shadow = 0;
    inShadowView = 0;
    inCameraView = 0;
    field_0x3c = 0;
    field_0x40 = 0;
    vertexCount = 0;
    for (int i = 0; i < 3000; i++)
        g_d3dimShadowIndexTable[i] = (short)i;
}

// 0x004468b0 (ret 0xc).
D3DIMSoultreeShadow* D3DIMSoultreeShadow::Attach(int host, D3DIMSoultreeObject* c, ProjectedShadow* s)
{
    if (s) {
        GameObject::SetRenderContext((void*)host);
        if (this) {
            shadow = s;
            s->AddReceiver(this);
            caster = c;
            return this;
        }
    }
    return 0;
}

// Row-major 4x4 matrix with the D3DMATRIX member names and the index view (Math3D.h's
// Matrix4 shape; this TU's ShadowMatrix only has m[4][4]).  Local view, tier 3.
struct D3DIMShadowMatrix4 {
    D3DIMShadowMatrix4() {}
    union {
        struct {
            float _11, _12, _13, _14;
            float _21, _22, _23, _24;
            float _31, _32, _33, _34;
            float _41, _42, _43, _44;
        };
        float m[4][4];
    };
};

#include "../visibility/VisibilityClipper.h"   // g_visibilityClipper 0x00575a98

static inline void D3DIMShadowMatrixProduct(D3DIMShadowMatrix4* out, const D3DIMShadowMatrix4& a,
                                            const D3DIMShadowMatrix4& b)
{
    // Reading b through a second name in _24 only makes VC6 order the row-2 sums as retail
    // does in slot 27 (docs/VC6_OPERAND_ORDER.md section 1.2: the alias gives b's row-2
    // column leaves a different age).
    const D3DIMShadowMatrix4& right = b;
    out->_11 = a._11 * b._11 + a._12 * b._21 + a._13 * b._31 + a._14 * b._41;
    out->_12 = a._11 * b._12 + a._12 * b._22 + a._13 * b._32 + a._14 * b._42;
    out->_13 = a._11 * b._13 + a._12 * b._23 + a._13 * b._33 + a._14 * b._43;
    out->_14 = a._11 * b._14 + a._12 * b._24 + a._13 * b._34 + a._14 * b._44;
    out->_21 = a._21 * b._11 + a._22 * b._21 + a._23 * b._31 + a._24 * b._41;
    out->_22 = a._21 * b._12 + a._22 * b._22 + a._23 * b._32 + a._24 * b._42;
    out->_23 = a._21 * b._13 + a._22 * b._23 + a._23 * b._33 + a._24 * b._43;
    out->_24 = a._21 * right._14 + a._22 * right._24 + a._23 * right._34 + a._24 * right._44;
    out->_31 = a._31 * b._11 + a._32 * b._21 + a._33 * b._31 + a._34 * b._41;
    out->_32 = a._31 * b._12 + a._32 * b._22 + a._33 * b._32 + a._34 * b._42;
    out->_33 = a._31 * b._13 + a._32 * b._23 + a._33 * b._33 + a._34 * b._43;
    out->_34 = a._31 * b._14 + a._32 * b._24 + a._33 * b._34 + a._34 * b._44;
    out->_41 = a._41 * b._11 + a._42 * b._21 + a._43 * b._31 + a._44 * b._41;
    out->_42 = a._41 * b._12 + a._42 * b._22 + a._43 * b._32 + a._44 * b._42;
    out->_43 = a._41 * b._13 + a._42 * b._23 + a._43 * b._33 + a._44 * b._43;
    out->_44 = a._41 * b._14 + a._42 * b._24 + a._43 * b._34 + a._44 * b._44;
}

// 0x004468f0 (slot 27): clears inCameraView and inShadowView, then sets inShadowView when the caster's
// bounds pass the shadow camera's box test; returns inShadowView.  Slot 29
// (0x00446c30, the same test with the render target's camera) follows below.
int D3DIMSoultreeShadow::IsShadowVisible()
{
    D3DIMSoultreeObject* model = caster;
    inCameraView = 0;
    inShadowView = 0;
    if (!model->hidden) {
        D3DIMShadowMatrix4 local;
        ShadowVec3 center, extent;
        D3DIMShadowMatrix4 m;
        model->GetMatrixIn(0, (Matrix4*)&local);
        caster->GetSubtreeBounds((Vec3*)&center, (Vec3*)&extent);
        const D3DIMShadowMatrix4& view = *(const D3DIMShadowMatrix4*)&shadow->camera->screenMatrix[0];
        D3DIMShadowMatrixProduct(&m, local, view);
        if (g_visibilityClipper->TestBox(shadow->camera, &m._11, &center.x,
                                         &extent.x, 0, 0, 0))
            inShadowView = 1;
    }
    return inShadowView;
}

// 0x00446bf0: texel size of the shadow texture (0.5 / size when the +0x98 flag is set, else
// 1.0 / size), kept in a file-scope float; returns 0.
float g_d3dimShadowTexel;  // 0x0057efa4
int D3DIMSoultreeShadow::UpdateTexelSize()
{
    ProjectedShadow* projected = shadow;
    float numerator;
    if (projected->downsampleOnPresent)
        numerator = 0.5f;
    else
        numerator = 1.0f;
    g_d3dimShadowTexel = numerator / projected->texture->textureWidth;
    return 0;
}

// Slot 29's expansion of the matrix product (caster matrix times the render target's camera
// matrix): the same sums as D3DIMShadowMatrixProduct above, except _22 and _23, whose
// bracketing follows slot 29's retail sum order.  Slot 27 is exact only with the flat form,
// so the two expansions keep separate inlines (neither has an out-of-line copy in retail).
static inline void D3DIMCameraMatrixProduct(D3DIMShadowMatrix4* out, const D3DIMShadowMatrix4& a,
                                            const D3DIMShadowMatrix4& b)
{
    // Reading b through a second name in _24 only makes VC6 order the row-2 sums as retail
    // does in slot 27 (docs/VC6_OPERAND_ORDER.md section 1.2: the alias gives b's row-2
    // column leaves a different age).
    // _22 and _23 are bracketed in retail's sum order (0x00446d43..0x00446d8f in slot 29); the
    // flat sums gave VC6's own order, which rounds differently at 24-bit precision
    // (tools/emu_cases/d3dim_shadow_slot29.py). Bracketing the other elements costs more code
    // shape than it fixes: their flat orders differ from retail only by commuting one addition.
    const D3DIMShadowMatrix4& right = b;
    out->_11 = a._11 * b._11 + a._12 * b._21 + a._13 * b._31 + a._14 * b._41;
    out->_12 = a._11 * b._12 + a._12 * b._22 + a._13 * b._32 + a._14 * b._42;
    out->_13 = a._11 * b._13 + a._12 * b._23 + a._13 * b._33 + a._14 * b._43;
    out->_14 = a._11 * b._14 + a._12 * b._24 + a._13 * b._34 + a._14 * b._44;
    out->_21 = a._21 * b._11 + a._22 * b._21 + a._23 * b._31 + a._24 * b._41;
    out->_22 = ((a._24 * b._42 + a._23 * b._32) + a._22 * b._22) + a._21 * b._12;
    out->_23 = ((a._22 * b._23 + a._21 * b._13) + a._24 * b._43) + a._23 * b._33;
    out->_24 = a._21 * right._14 + a._22 * right._24 + a._23 * right._34 + a._24 * right._44;
    out->_31 = a._31 * b._11 + a._32 * b._21 + a._33 * b._31 + a._34 * b._41;
    out->_32 = a._31 * b._12 + a._32 * b._22 + a._33 * b._32 + a._34 * b._42;
    out->_33 = a._31 * b._13 + a._32 * b._23 + a._33 * b._33 + a._34 * b._43;
    out->_34 = a._31 * b._14 + a._32 * b._24 + a._33 * b._34 + a._34 * b._44;
    out->_41 = a._41 * b._11 + a._42 * b._21 + a._43 * b._31 + a._44 * b._41;
    out->_42 = a._41 * b._12 + a._42 * b._22 + a._43 * b._32 + a._44 * b._42;
    out->_43 = a._41 * b._13 + a._42 * b._23 + a._43 * b._33 + a._44 * b._43;
    out->_44 = a._41 * b._14 + a._42 * b._24 + a._43 * b._34 + a._44 * b._44;
}

// 0x00446c30 (slot 29): with inShadowView set, the same test against the render target's camera
// decides inCameraView (the flag slot 14 draws with); returns inCameraView.
// Not exact (strict 739/771).
// Slot 29 (0x00446c30, 771 B, 739/771) is slot 27's visibility test (slot 27 0x004468f0 is exact
// in src/krusty2/shadow/D3DIMSoultreeShadow.cpp) with the render target's camera: the caster's
// matrix (0x004fca80 with a null frame) times the camera matrix at camera+0xec, written out as 16
// four-term sums into a local, then the visibility clipper's box test (0x0052f570) with the
// caster's bounds (0x004fe850).  Everything but the x87 operand order of the product matches
// retail; VC6 reassociates each four-term sum by leaf age, and retail's term orders differ
// between the two slots (for _11 slot 27 sums 12,14,13,11 and slot 29 11,12,14,13).  The shared
// helper below is slot 27's exact form (b read through `right` in _24 only: 712 -> 724 here);
// the camera local gave 730 (721 since _22/_23 sum as retail), and the `host` local 739: it is
// one more initialised local before the product, and one or two more of any kind (dead ones
// included, scanned 0..31 on 2026-11-13: 739 at 1, 2, 9, 10) give the same bytes, so the count
// and not the host pointer is what the bytes show.  Left: one term pair in each of _11, _21, _31, _41 and the a._2k
// placement in _22.._24.  No single per-element or per-term alias of a or b (128 toggles from
// slot 27's form) improves slot 29 without breaking slot 27; aliases of the view (pointer,
// host local, inline argument) stay at 724..730.  Earlier forms, for slot 27 (elements whose
// term order matched retail, of 16): float m[4][4] everywhere 8; named _11.._44 destination
// 11; union (_11.. and m[4][4], as Math3D.h's Matrix4) destination and camera 12; this helper
// without the alias 13; local declaration order, b*a operand order, the soultree.cpp
// MatrixProduct argument convention and dummy declarations before the types change nothing.
// A by-value helper copies `view` (84/938); only `local` by value reads it in place.
// Declaration counts (2026-10-11): each initialised local declared before the product, in
// the slot or in the helper, is one unit and the term orders depend on the count mod 32
// (`right` counts by its declaration only: none of 72 placements of its use changes slot 27).
// Slot 29 reaches 748/771 at 1, 2, 9, 10, 18, 25, 26 extra top-of-slot locals; what is left is
// row 2 (a._21/a._22 order). It is exact with 25 top locals plus 6 locals in the helper
// before `out->_21` (or 26 + 5), but the shared helper keeps slot 27 exact only with
// (top, helper) = (0, 0), (24, 8), (25, 7), (26, 6), (27, 5), so a joint form needs 5 or 6
// units inside the helper and 26..27 / 25..26 at the tops: no named local or alias found.
// Tried with 0..31 top counts each, none exact: `right` declared before row 2, a `left` alias
// for row 2, no alias, the camera folded into the view reference (best 748/751), and a
// per-row inline helper (much worse).
int D3DIMSoultreeShadow::NeedsShadowRender()
{
    D3DIMSoultreeObject* model = caster;
    inCameraView = 0;
    if (!model->hidden && inShadowView) {
        D3DIMShadowMatrix4 local;
        ShadowVec3 center, extent;
        D3DIMShadowMatrix4 localToView;
        model->GetMatrixIn(0, (Matrix4*)&local);
        caster->GetSubtreeBounds((Vec3*)&center, (Vec3*)&extent);
        PCRenderTarget* host = (PCRenderTarget*)renderContext;
        Camera* camera = host->currentCamera;
        const D3DIMShadowMatrix4& view = *(const D3DIMShadowMatrix4*)&camera->screenMatrix[0];
        D3DIMCameraMatrixProduct(&localToView, local, view);
        if (g_visibilityClipper->TestBox(
                host->currentCamera, &localToView._11, &center.x, &extent.x, 0, 0, 0))
            inCameraView = 1;
    }
    return inCameraView;
}

// Slot 30 scratch (tier 2 from the code): the light-space positions of the current mesh, grown
// on demand (DebugMalloc line 0xad, DebugFree line 0xaa; capacity 0x0059ad28, buffer 0x0059ad2c),
// and the per-vertex outcodes (0x0057efd4).  The outcode array's size is inferred: no retail
// instruction or data word refers to 0x0057efd8..0x00581eb4, so it runs up to the receiver
// vertex array at 0x00581eb8 (0x2ee4 bytes); 3000 entries (the vertex limit) plus 4 bytes of
// alignment is the best guess.  Retail does not bound the per-vertex loop either.  (It was a
// one-entry placeholder that any mesh overran.)  PROVISIONAL names.
static int s_shadowPointCapacity;
static ShadowVec3* s_shadowPoints;
int g_d3dimShadowOutcodes[3000];

// 0x00446f40 (slot 30): when the shadow is visible (inShadowView), rasterises the caster's
// triangles that lie in front of the shadow's depth into the shadow texture (update frames
// only) and turns the others, when inCameraView is set, into textured vertices of the receiver
// (vertexCount of at most 3000).
// Exact (1524/1524, 2026-11-29).  The shape follows retail's loads: the outcode loop indexes
// g_d3dimShadowOutcodes[n] and s_shadowPoints[n] (VC6 strength-reduces both after the loop
// guard, as retail; walking pointers set them up before it), the corners are read as
// mesh->indices[t * 3 + c] and used in place as (unsigned short)corner[c] (named i0..i2 locals
// reverse the index registers), each vertex component re-reads mesh->vertices[idx] (retail
// reloads +0x10 three times; a `src` pointer spilled the mesh), and the fill loop runs
// `k <= count - 3` (retail's `lea eax, [edx - 3]; jl` and trip count + 1).
// Slot 30 (0x00446f40, 1524 B) builds the receiver's shadow vertices from the caster's current
// LOD meshes (TerrainShadow slot 30 0x00509aa0 is its terrain twin).  Retail rounds the
// clipped points with the inline-asm helper of math/FloatToIntFistp.h (float temp at ebp-8 /
// ebp-0x14, pointer at ebp-0x10, `fld; mov eax,[ptr]; fistp [eax]`), which also gives it its ebp
// frame (docs/INLINE_ASM_FLOATTOINT.md; this file needs neither /QIfist nor a frame pragma with
// it).  The same frame explains the two s_shadowPoints loads: with ebp taken retail
// reloads the pointer per triangle copy, and so does VC6 here.
void D3DIMSoultreeShadow::BuildShadowVertices()
{
    if (!inShadowView)
        return;
    ProjectedShadow* projected = shadow;
    g_clipRectangle->Set((float)projected->clipRect.left, (float)projected->clipRect.top,
                         (float)projected->clipRect.right, (float)projected->clipRect.bottom);
    long pitch;
    short* pixels = (short*)shadow->texture->LockSurface(0, &pitch, 0);
    unsigned int color;
    if (shadow->surfaceFormat == 0x613)
        color = 0x7fffffff;
    else
        color = ((0xff - (shadow->shadowColor & 0xff)) << 24) | 0xffffff;
    vertexCount = 0;
    D3DIMSoultreeObject* model = caster;
    if (model->subtreeDirty)
        model->TransformVertexGroups(-1);
    for (int i = 0; i < caster->lodTable[caster->currentLod].surfaceCount; i++) {
        SoultreeSurface* mesh = &caster->lodTable[caster->currentLod].surfaces[i];
        if (mesh->vertexCount > s_shadowPointCapacity) {
            if (s_shadowPoints) {
                DebugFree(s_shadowPoints, __FILE__, 0xaa);
                s_shadowPoints = 0;
            }
            s_shadowPoints = (ShadowVec3*)DebugMalloc(mesh->vertexCount * sizeof(ShadowVec3), __FILE__, 0xad);
            s_shadowPointCapacity = mesh->vertexCount;
        }
        if (shadow->mode == 3)
            TransformPoints(s_shadowPoints, mesh->vertices, reinterpret_cast<const Matrix4*>(&shadow->lightMatrix), mesh->vertexCount, 0xc, 0x20);
        else
            ProjectPoints(s_shadowPoints, mesh->vertices, reinterpret_cast<const Matrix4*>(&shadow->lightMatrix), mesh->vertexCount, 0xc, 0x20);

        for (int n = 0; n < mesh->vertexCount; n++) {
            g_d3dimShadowOutcodes[n] = 0;
            if (shadow->updateThisFrame) {
                if ((float)shadow->clipRect.left > s_shadowPoints[n].x)
                    g_d3dimShadowOutcodes[n] = 1;
                if ((float)shadow->clipRect.right < s_shadowPoints[n].x)
                    g_d3dimShadowOutcodes[n] |= 2;
                if ((float)shadow->clipRect.top > s_shadowPoints[n].y)
                    g_d3dimShadowOutcodes[n] |= 4;
                if ((float)shadow->clipRect.bottom < s_shadowPoints[n].y)
                    g_d3dimShadowOutcodes[n] |= 8;
            } else {
                if ((float)(shadow->clipRect.left * 2) > s_shadowPoints[n].x)
                    g_d3dimShadowOutcodes[n] = 1;
                if ((float)(shadow->clipRect.right * 2) < s_shadowPoints[n].x)
                    g_d3dimShadowOutcodes[n] |= 2;
                if ((float)(shadow->clipRect.top * 2) > s_shadowPoints[n].y)
                    g_d3dimShadowOutcodes[n] |= 4;
                if ((float)(shadow->clipRect.bottom * 2) < s_shadowPoints[n].y)
                    g_d3dimShadowOutcodes[n] |= 8;
            }
        }

        for (int t = 0; t < mesh->faceCount; t++) {
            short corner[3];
            corner[0] = mesh->indices[t * 3];
            corner[1] = mesh->indices[t * 3 + 1];
            corner[2] = mesh->indices[t * 3 + 2];
            if (g_d3dimShadowOutcodes[(unsigned short)corner[0]] & g_d3dimShadowOutcodes[(unsigned short)corner[1]] &
                g_d3dimShadowOutcodes[(unsigned short)corner[2]])
                continue;
            ClipPoint tri[4];  // ClipPolygon stores points[count] = points[0], so a triangle needs a fourth slot
            tri[0] = *(ClipPoint*)&s_shadowPoints[(unsigned short)corner[0]];
            tri[1] = *(ClipPoint*)&s_shadowPoints[(unsigned short)corner[1]];
            tri[2] = *(ClipPoint*)&s_shadowPoints[(unsigned short)corner[2]];
            if ((tri[1].x - tri[0].x) * (tri[2].y - tri[0].y) - (tri[2].x - tri[0].x) * (tri[1].y - tri[0].y) <= 0.0f)
                continue;
            ClipPoint clipped[8];
            int count = g_clipRectangle->ClipPolygon(tri, clipped, 3);
            if (!count)
                continue;
            if (tri[0].z < shadow->minDepth && tri[1].z < shadow->minDepth && tri[2].z < shadow->minDepth) {
                if (!shadow->updateThisFrame)
                    continue;
                int points[6];
                // ClipPolygon output lies in the clip rectangle, so every value is in int range.
                FloatToIntFistp(clipped[0].x - 0.5f, &points[0]);
                FloatToIntFistp(clipped[0].y - 0.5f, &points[1]);
                for (int k = 0; k <= count - 3; k++) {
                    FloatToIntFistp(clipped[k + 1].x - 0.5f, &points[2]);
                    FloatToIntFistp(clipped[k + 1].y - 0.5f, &points[3]);
                    FloatToIntFistp(clipped[k + 2].x - 0.5f, &points[4]);
                    FloatToIntFistp(clipped[k + 2].y - 0.5f, &points[5]);
                    ShadowFillTriangle(shadow->sizeShift, pixels, shadow->colorKeyLow, points, 0);
                }
            } else if (inCameraView) {
                for (int k = 0; k < 3; k++) {
                    int idx = (unsigned short)corner[k];
                    g_d3dimShadowVertices[vertexCount].x = mesh->vertices[idx].position.x;
                    g_d3dimShadowVertices[vertexCount].y = mesh->vertices[idx].position.y;
                    g_d3dimShadowVertices[vertexCount].z = mesh->vertices[idx].position.z;
                    g_d3dimShadowVertices[vertexCount].diffuse = color;
                    g_d3dimShadowVertices[vertexCount].reserved = 0;
                    g_d3dimShadowVertices[vertexCount].specular = 0;
                    g_d3dimShadowVertices[vertexCount].tu = s_shadowPoints[idx].x * g_d3dimShadowTexel;
                    g_d3dimShadowVertices[vertexCount].tv = s_shadowPoints[idx].y * g_d3dimShadowTexel;
                    if (++vertexCount == 3000)
                        goto done;
                }
            }
        }
    }
done:
    shadow->texture->UnlockSurface(0);
}

// 0x00581eb8..0x005995b8: 3000 32-byte lit vertices (FVF 0x1e2, the D3DLVERTEX layout) that
// slot 14 draws with g_d3dimShadowIndexTable (tier 2: the slot 14 draw call and the extent up
// to the index table).  PROVISIONAL name.  D3DIMShadowVertex's empty constructor (D3DIMSoultreeShadow.h; d3dtypes.h gives
// D3DLVERTEX one under D3D_OVERLOADS) makes the array dynamically initialized: .CRT$XCU
// entry 94, after this file's vector set, is the thunk 0x00446820 to the bare `ret` body
// 0x00446830 (strong inference: the entry follows the set with no gap and the array is the
// only class-typed static left in the file).
D3DIMShadowVertex g_d3dimShadowVertices[3000];

// Slot 14 (0x00447540): draws the receiver's shadow triangles (vertexCount vertices and indices)
// with the shadow texture, an identity world matrix and modulating texture stages; the address
// mode and render state 4 are restored afterwards.  Format 0x613 textures also switch render
// state 0x21 on around the draw.
int D3DIMSoultreeShadow::Render3D()
{
    if (inCameraView && inShadowView && vertexCount) {
        ShadowMatrix world;
        memset(&world, 0, sizeof(world));
        world.m[3][3] = 1.0f;
        world.m[2][2] = 1.0f;
        world.m[1][1] = 1.0f;
        world.m[0][0] = 1.0f;
        ((PCRenderTarget*)renderContext)->currentCamera->SetWorldMatrix((const Matrix4*)&world);
        shadow->texture->Bind();
        int address;
        ((PCRenderTarget*)renderContext)->GetTextureStageState(0, D3DTSS_ADDRESS, &address);
        if (address != 3)
            ((PCRenderTarget*)renderContext)->SetTextureStageState(0, D3DTSS_ADDRESS, D3DTADDRESS_CLAMP);
        if (shadow->surfaceFormat == 0x613) {
            ((PCRenderTarget*)renderContext)->SetRenderState(D3DRENDERSTATE_STIPPLEDALPHA, 1, 0);
            ((PCRenderTarget*)renderContext)->SetRenderState(D3DRENDERSTATE_ALPHABLENDENABLE, 1, 0);
            if (((PCRenderTarget*)renderContext)->triTextureBlendCaps & 4) {
                ((PCRenderTarget*)renderContext)->SetTextureStageState(0, D3DTSS_COLOROP, D3DTOP_MODULATE);
                ((PCRenderTarget*)renderContext)->SetTextureStageState(0, D3DTSS_COLORARG1, D3DTA_TEXTURE);
                ((PCRenderTarget*)renderContext)->SetTextureStageState(0, D3DTSS_COLORARG2, D3DTA_DIFFUSE);
                ((PCRenderTarget*)renderContext)->SetTextureStageState(0, D3DTSS_ALPHAOP, D3DTOP_MODULATE);
                ((PCRenderTarget*)renderContext)->SetTextureStageState(0, D3DTSS_ALPHAARG1, D3DTA_TEXTURE);
                ((PCRenderTarget*)renderContext)->SetTextureStageState(0, D3DTSS_ALPHAARG2, D3DTA_DIFFUSE);
            }
        } else {
            ((PCRenderTarget*)renderContext)->SetRenderState(D3DRENDERSTATE_ALPHABLENDENABLE, 1, 0);
            ((PCRenderTarget*)renderContext)->SetTextureStageState(0, D3DTSS_COLOROP, D3DTOP_MODULATE);
            ((PCRenderTarget*)renderContext)->SetTextureStageState(0, D3DTSS_COLORARG1, D3DTA_TEXTURE);
            ((PCRenderTarget*)renderContext)->SetTextureStageState(0, D3DTSS_COLORARG2, D3DTA_DIFFUSE);
            ((PCRenderTarget*)renderContext)->SetTextureStageState(0, D3DTSS_ALPHAOP, D3DTOP_MODULATE);
            ((PCRenderTarget*)renderContext)->SetTextureStageState(0, D3DTSS_ALPHAARG1, D3DTA_TEXTURE);
            ((PCRenderTarget*)renderContext)->SetTextureStageState(0, D3DTSS_ALPHAARG2, D3DTA_DIFFUSE);
        }
        int savedTexturePerspective;
        ((PCRenderTarget*)renderContext)->GetRenderState(D3DRENDERSTATE_TEXTUREPERSPECTIVE, &savedTexturePerspective);
        ((PCRenderTarget*)renderContext)->SetRenderState(D3DRENDERSTATE_TEXTUREPERSPECTIVE, 1, 0);
        ((PCRenderTarget*)renderContext)->SetRenderState(D3DRENDERSTATE_ZWRITEENABLE, 0, 0);
        ((PCRenderTarget*)renderContext)->SetAlphaTest(0);
        ((PCRenderTarget*)renderContext)->DrawIndexedPrimitive(D3DPT_TRIANGLELIST, D3DFVF_LVERTEX, (int)g_d3dimShadowVertices, vertexCount,
                                                              (int)g_d3dimShadowIndexTable, vertexCount, 0);
        ((PCRenderTarget*)renderContext)->SetRenderState(D3DRENDERSTATE_ZWRITEENABLE, 1, 0);
        ((PCRenderTarget*)renderContext)->SetRenderState(D3DRENDERSTATE_ALPHABLENDENABLE, 0, 0);
        if (address != 3)
            ((PCRenderTarget*)renderContext)->SetTextureStageState(0, D3DTSS_ADDRESS, address);
        ((PCRenderTarget*)renderContext)->SetRenderState(D3DRENDERSTATE_TEXTUREPERSPECTIVE, savedTexturePerspective, 0);
        if (shadow->surfaceFormat == 0x613)
            ((PCRenderTarget*)renderContext)->SetRenderState(D3DRENDERSTATE_STIPPLEDALPHA, 0, 0);
    }
    return 1;
}
