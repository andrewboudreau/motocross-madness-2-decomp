// D3DIMSoultreeShadow.cpp
//
// A projected shadow falling on a soultree model. While the model is in the
// shadow's light view, its triangles are projected into light space each
// update: the ones nearer the light than every caster clear their area of the
// shadow texture, and the others, when the model is also on screen, become
// shadow-textured triangles that Render3D draws over it.
#include <string.h>

#include "D3DIMSoultreeShadow.h"
#include "Vec3.h"
#include "Matrix4.h"
#include "SoultreeObject.h"
#include "D3DIMSoulTree.h"
#include "PCRenderTarget.h"
#include "Camera.h"
#include "ShadowCamera.h"
#include "PCTextureMap.h"
#include "D3DConstants.h"
#include "ClipRectangle.h"
#include "FloatToIntFistp.h"

// The zero vector and the three unit axes.
struct ShadowConstVec3 {
    float x, y, z;
    ShadowConstVec3(float x_, float y_, float z_) { x = x_; y = y_; z = z_; }
};
//! codegen: these four copy-initialised, for retail's temporary-then-copy -> D3DIMSOULTREESHADOW.md#the-vector-constants
static const ShadowConstVec3 kVec3Zero = ShadowConstVec3(0.0f, 0.0f, 0.0f);
static const ShadowConstVec3 kVec3XAxis = ShadowConstVec3(1.0f, 0.0f, 0.0f);
static const ShadowConstVec3 kVec3YAxis = ShadowConstVec3(0.0f, 1.0f, 0.0f);
static const ShadowConstVec3 kVec3ZAxis = ShadowConstVec3(0.0f, 0.0f, 1.0f);

// The indices 0 to 2999, for drawing the shadow vertices as a triangle list.
short g_d3dimShadowIndexTable[3000];

D3DIMSoultreeShadow::D3DIMSoultreeShadow(int flags)
    : ShadowReceiver(flags)
{
    caster = NULL;
    shadow = NULL;
    inShadowView = 0;
    inCameraView = 0;
    field_0x3c = 0;
    field_0x40 = 0;
    vertexCount = 0;
    for (int i = 0; i < 3000; i++)
        g_d3dimShadowIndexTable[i] = (short)i;
}

// Puts the shadow `s` on model `c`, drawn through the render target `host`.
// Returns this, or 0 without a shadow.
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
    return NULL;
}

// A row-major 4x4 matrix, by D3DMATRIX's element names or by index.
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

#include "VisibilityClipper.h"   // g_visibilityClipper

// out = a * b.
//! codegen: b read through a second name in _24 -> D3DIMSOULTREESHADOW.md#d3dimshadowmatrixproduct
static inline void D3DIMShadowMatrixProduct(D3DIMShadowMatrix4* out, const D3DIMShadowMatrix4& a,
                                            const D3DIMShadowMatrix4& b)
{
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

// Whether the model is in the shadow's light view: sets inShadowView when its
// bounds pass the box test against the light camera, and returns it. Clears
// inCameraView for NeedsShadowRender.
int D3DIMSoultreeShadow::IsShadowVisible()
{
    D3DIMSoultreeObject* model = caster;
    inCameraView = 0;
    inShadowView = 0;
    if (!model->hidden) {
        D3DIMShadowMatrix4 local;
        ShadowVec3 center, extent;
        D3DIMShadowMatrix4 m;
        model->GetMatrixIn(NULL, (Matrix4*)&local);
        caster->GetSubtreeBounds((Vec3*)&center, (Vec3*)&extent);
        const D3DIMShadowMatrix4& view = *(const D3DIMShadowMatrix4*)&shadow->camera->screenMatrix[0];
        D3DIMShadowMatrixProduct(&m, local, view);
        if (g_visibilityClipper->TestBox(shadow->camera, &m._11, &center.x,
                                         &extent.x, NULL, NULL, NULL))
            inShadowView = 1;
    }
    return inShadowView;
}

// The size of a shadow texel in texture coordinates.
float g_d3dimShadowTexel;
// Sets the texel size: 0.5 / size when the shadow texture is downsampled on
// Present, else 1 / size. Returns 0.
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

// out = a * b, for the view camera's test.
//! codegen: _22 and _23 bracketed in retail's sum order -> D3DIMSOULTREESHADOW.md#d3dimcameramatrixproduct
static inline void D3DIMCameraMatrixProduct(D3DIMShadowMatrix4* out, const D3DIMShadowMatrix4& a,
                                            const D3DIMShadowMatrix4& b)
{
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

// Whether the shadowed model is also on screen: with inShadowView set, the
// same test against the view camera sets inCameraView, which Render3D needs.
// Returns it.
//! nonmatching -> D3DIMSOULTREESHADOW.md#needsshadowrender
int D3DIMSoultreeShadow::NeedsShadowRender()
{
    D3DIMSoultreeObject* model = caster;
    inCameraView = 0;
    if (!model->hidden && inShadowView) {
        D3DIMShadowMatrix4 local;
        ShadowVec3 center, extent;
        D3DIMShadowMatrix4 localToView;
        model->GetMatrixIn(NULL, (Matrix4*)&local);
        caster->GetSubtreeBounds((Vec3*)&center, (Vec3*)&extent);
        PCRenderTarget* host = (PCRenderTarget*)renderContext;
        Camera* camera = host->currentCamera;
        const D3DIMShadowMatrix4& view = *(const D3DIMShadowMatrix4*)&camera->screenMatrix[0];
        D3DIMCameraMatrixProduct(&localToView, local, view);
        if (g_visibilityClipper->TestBox(
                host->currentCamera, &localToView._11, &center.x, &extent.x, NULL, NULL, NULL))
            inCameraView = 1;
    }
    return inCameraView;
}

// BuildShadowVertices' scratch: the light-space positions of the current
// mesh, grown as needed, and their clip outcodes.
static int s_shadowPointCapacity;
static ShadowVec3* s_shadowPoints;
int g_d3dimShadowOutcodes[3000];

// While the model is in the light view, projects the triangles of its current
// level of detail into light space and drops those outside the shadow's clip
// rectangle (doubled on frames without an update) or facing away. A triangle
// nearer the light than every caster clears its area of the shadow texture on
// update frames; any other, while the model is on screen, becomes three
// vertices with the shadow colour and shadow texture coordinates, up to 3000.
//! codegen: the outcodes, corners and vertices read in place -> D3DIMSOULTREESHADOW.md#buildshadowvertices
void D3DIMSoultreeShadow::BuildShadowVertices()
{
    if (!inShadowView)
        return;
    ProjectedShadow* projected = shadow;
    g_clipRectangle->Set((float)projected->clipRect.left, (float)projected->clipRect.top,
                         (float)projected->clipRect.right, (float)projected->clipRect.bottom);
    long pitch;
    short* pixels = (short*)shadow->texture->LockSurface(NULL, &pitch, 0);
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
                DebugFree(s_shadowPoints, __FILE__, 170);
                s_shadowPoints = NULL;
            }
            s_shadowPoints = (ShadowVec3*)DebugMalloc(mesh->vertexCount * sizeof(ShadowVec3), __FILE__, 173);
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
    shadow->texture->UnlockSurface(NULL);
}

// The shadow triangles BuildShadowVertices makes, as lit vertices.
D3DIMShadowVertex g_d3dimShadowVertices[3000];

// Draws the shadow triangles with the shadow texture, an identity world
// matrix and modulating texture stages, without writing depth, then restores
// the texture address mode and perspective correction. With the 0x613
// surface format, stippled alpha is on around the draw.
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
