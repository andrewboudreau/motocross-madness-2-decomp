// TerrainShadow.cpp
//
// A projected shadow falling on the terrain. Each update casts the light's
// view onto the height field to find the shadow's footprint, collects the
// terrain cells under it and projects their triangles into light space; the
// shadowed triangles become shadow-textured triangles that Render3D draws
// over the ground.
#include "TerrainShadow.h"
#include "ShadowCamera.h"
#include "PCTextureMap.h"
#include "AgeManager.h"
#include "Griddraw.h"
#include "ClipRectangle.h"
#include "PCRenderTarget.h"
#include "Camera.h"
#include "D3DIMSoulTree.h"   // TransformPoints, and ProjectPoints through MatrixUtil.h
#include "VisibilityClipper.h"   // g_visibilityClipper
#include "FloatToIntFistp.h"
#include "D3DConstants.h"
#include <math.h>

// Fills the index table and starts with an empty footprint.
TerrainShadow::TerrainShadow(int flags)
    : ShadowReceiver(flags)
{
    caster = NULL;
    vertexCount = 0;
    for (int i = 0; i < 0x300; i++)
        indexTable[i] = (unsigned short)i;
    minX = 0x7fffffff;
    maxX = 0x80000000;
    minZ = 0x7fffffff;
    maxZ = 0x80000000;
    screenMinX = 3.4028235e38f;
    screenMaxX = -3.4028235e38f;
    screenMinY = 3.4028235e38f;
    screenMaxY = -3.4028235e38f;
    cellCount = 0;
    texelSize = 0.0078125f;
}

// Nothing of its own to release.
TerrainShadow::~TerrainShadow() {}

// Puts the shadow `s` on the terrain `c`, drawn through the render target
// `host`. Returns this, or 0 without a shadow.
TerrainShadow* TerrainShadow::Attach(RenderTarget* host, Terrain* c, ProjectedShadow* s)
{
    if (s) {
        GameObject::SetRenderContext(host);
        if (this) {
            caster = c;
            shadow = s;
            s->AddReceiver(this);
            return this;
        }
    }
    return NULL;
}

// A vector with D3DVECTOR's constructors (d3dvec.inl), for the footprint's
// vector arithmetic.
//! codegen: kept; Vec3 in its place reshapes TerrainShadow::IsShadowVisible -> NAMING.md#vector-folds
struct TerrainShadowVec {
    TerrainShadowVec() {}
    TerrainShadowVec(float x_, float y_, float z_) { x = x_; y = y_; z = z_; }
    float x, y, z;
};

// The light camera's eye and its look and up directions.
struct TerrainShadowCamera {
    char pad_0x00[0x170];
    TerrainShadowVec eye;
    TerrainShadowVec look;
    TerrainShadowVec up;
    float pad_0x194;
    float focalLength;             // the look distance in mode 1
};
// The terrain's segment cast: returns whether the segment hits the ground,
// with the hit point and the cell it hits.
//! codegen: kept with TerrainShadowVec -> NAMING.md#remaining-views-w6-t4
class TerrainShadowCaster {
public:
    int CastSegment(const TerrainShadowVec* from, const TerrainShadowVec* to, TerrainShadowVec* hit,
                              DrawableGridNode** cell, int a, int b);
};

// The constructor, sum and difference that mode 2's far corners call.
//! codegen: these three out of line, as retail calls them -> TERRAINSHADOW.md#terrainshadowveccall
struct TerrainShadowVecCall : TerrainShadowVec {
    TerrainShadowVecCall(float x_, float y_, float z_);
};
TerrainShadowVec TerrainShadowSum(const TerrainShadowVec& a, const TerrainShadowVec& b);
TerrainShadowVec TerrainShadowDifference(const TerrainShadowVec& a, const TerrainShadowVec& b);

static inline TerrainShadowVec operator+(const TerrainShadowVec& a, const TerrainShadowVec& b)
{
    return TerrainShadowVec(a.x + b.x, a.y + b.y, a.z + b.z);
}
static inline TerrainShadowVec operator-(const TerrainShadowVec& a, const TerrainShadowVec& b)
{
    return TerrainShadowVec(a.x - b.x, a.y - b.y, a.z - b.z);
}
static inline TerrainShadowVec operator*(const TerrainShadowVec& v, float s)
{
    return TerrainShadowVec(s * v.x, s * v.y, s * v.z);
}
static inline TerrainShadowVec& operator+=(TerrainShadowVec& a, const TerrainShadowVec& b)
{
    a.x += b.x;
    a.y += b.y;
    a.z += b.z;
    return a;
}
// a x b.
//! codegen: the x term's second product and both y products bracketed -> TERRAINSHADOW.md#terrainshadowcross
static inline TerrainShadowVec TerrainShadowCross(const TerrainShadowVec& a, const TerrainShadowVec& b)
{
    return TerrainShadowVec(a.y * b.z - (a.z * b.y), (a.z * b.x) - (a.x * b.z), a.x * b.y - a.y * b.x);
}
// a - b and a + b through the out-of-line constructor.
//! codegen: these two build their results with the call -> TERRAINSHADOW.md#terrainshadowveccall
static inline TerrainShadowVec TerrainShadowSubtractCtorCall(const TerrainShadowVec& a, const TerrainShadowVec& b)
{
    return TerrainShadowVecCall(a.x - b.x, a.y - b.y, a.z - b.z);
}
static inline TerrainShadowVec TerrainShadowAddCtorCall(const TerrainShadowVec& a, const TerrainShadowVec& b)
{
    return TerrainShadowVecCall(a.x + b.x, a.y + b.y, a.z + b.z);
}
// The light camera, read through the shadow at each use.
//! codegen: no camera local; retail reloads it at each use -> TERRAINSHADOW.md#isshadowvisible
#define TERRAIN_SHADOW_CAMERA() ((TerrainShadowCamera*)shadow->camera)
#define TERRAIN_SHADOW_MIN(a, b) ((a) < (b) ? (a) : (b))
#define TERRAIN_SHADOW_MAX(a, b) ((a) > (b) ? (a) : (b))

// Grows the grid and screen rectangles by one terrain hit.
//! codegen: a macro, not an inline function, for the inline budget -> TERRAINSHADOW.md#isshadowvisible
#define TERRAIN_SHADOW_ACCUMULATE(cell, hit)                                                         \
    minX = TERRAIN_SHADOW_MIN(minX, (cell)->gridX);                                                   \
    maxX = TERRAIN_SHADOW_MAX(maxX, (cell)->gridX);                                                   \
    minZ = TERRAIN_SHADOW_MIN(minZ, (cell)->gridZ);                                                   \
    maxZ = TERRAIN_SHADOW_MAX(maxZ, (cell)->gridZ);                                                   \
    g_visibilityClipper->ProjectVertices(TERRAIN_SHADOW_VIEWER()->currentCamera,      \
        &TERRAIN_SHADOW_VIEWER()->currentCamera->screenMatrix[0], 1,                                      \
        (VisibilityVertex*)&(hit), (Vec3*)&screen, &code);                                     \
    screenMinX = TERRAIN_SHADOW_MIN(screenMinX, screen.x);                                           \
    screenMaxX = TERRAIN_SHADOW_MAX(screenMaxX, screen.x);                                           \
    screenMinY = TERRAIN_SHADOW_MIN(screenMinY, screen.y);                                           \
    screenMaxY = TERRAIN_SHADOW_MAX(screenMaxY, screen.y)
#define TERRAIN_SHADOW_VIEWER() ((PCRenderTarget*)renderContext)

// Returns 1 when the footprint is usable: its screen rectangle overlaps the
// viewport and is at least 10 x 5 pixels.
//! codegen: a macro, so that each mode repeats the test -> TERRAINSHADOW.md#isshadowvisible
#define TERRAIN_SHADOW_RETURN_IF_VISIBLE()                                                                      \
    if ((float)TERRAIN_SHADOW_VIEWER()->targetWidth > screenMinX && screenMaxX > 0.0f                       \
        && (float)TERRAIN_SHADOW_VIEWER()->targetHeight > screenMinY && screenMaxY > 0.0f                   \
        && screenMaxX - screenMinX > 10.0f && screenMaxY - screenMinY > 5.0f)                        \
        return 1

// Finds the shadow's footprint on the terrain: casts the corner rays of the
// light's view at the height field and grows the grid rectangle of the cells
// they hit (minX..maxZ) and the screen rectangle of the hits
// (screenMinX..screenMaxY). Mode 1 casts from the light to the corners of its
// image plane; otherwise four parallel rays along the light, lensScale to
// either side, are each cast again from just past their last hit until they
// miss. Returns whether the footprint is usable; when it is not, drops the
// cells and the vertices.
//! nonmatching -> TERRAINSHADOW.md#isshadowvisible
int TerrainShadow::IsShadowVisible()
{
    minX = 0x7fffffff;
    maxX = 0x80000000;
    minZ = 0x7fffffff;
    maxZ = 0x80000000;
    screenMinX = 3.4028235e38f;
    screenMaxX = -3.4028235e38f;
    screenMinY = 3.4028235e38f;
    screenMaxY = -3.4028235e38f;
    TerrainShadowVec eye = TERRAIN_SHADOW_CAMERA()->eye;
    TerrainShadowVec hit;
    TerrainShadowVec screen;
    int code;
    DrawableGridNode* cell;
    TerrainShadowVec right;
    TerrainShadowVec up;
    if (shadow->mode == 1) {
        eye += TERRAIN_SHADOW_CAMERA()->look * TERRAIN_SHADOW_CAMERA()->focalLength;
        float half = (float)shadow->texture->textureWidth * 0.5f;
        right = TerrainShadowCross(TERRAIN_SHADOW_CAMERA()->look, TERRAIN_SHADOW_CAMERA()->up) * half;
        up = TERRAIN_SHADOW_CAMERA()->up * half;
        TerrainShadowVec corners[4];
        corners[0] = (eye - right) - up;
        corners[1] = (right + eye) + up;
        corners[2] = (right + eye) - up;
        corners[3] = (eye - right) + up;
        for (int i = 0; i < 4; i++) {
            if (((TerrainShadowCaster*)caster)->CastSegment(&TERRAIN_SHADOW_CAMERA()->eye, &corners[i], &hit, &cell, 0, 0)) {
                TERRAIN_SHADOW_ACCUMULATE(cell, hit);
            }
        }
        TERRAIN_SHADOW_RETURN_IF_VISIBLE();
    } else {
        eye += TERRAIN_SHADOW_CAMERA()->look * 10000.0f;
        float lens = shadow->lensScale;
        right = TerrainShadowCross(TERRAIN_SHADOW_CAMERA()->look, TERRAIN_SHADOW_CAMERA()->up) * lens;
        up = TERRAIN_SHADOW_CAMERA()->up * lens;
        TerrainShadowVec nearCorners[4];
        nearCorners[0] = (TERRAIN_SHADOW_CAMERA()->eye - right) - up;
        nearCorners[1] = (right + TERRAIN_SHADOW_CAMERA()->eye) + up;
        nearCorners[2] = (right + TERRAIN_SHADOW_CAMERA()->eye) - up;
        nearCorners[3] = TerrainShadowAddCtorCall(TERRAIN_SHADOW_CAMERA()->eye - right, up);
        TerrainShadowVec farCorners[4];
        farCorners[0] = TerrainShadowSubtractCtorCall(TerrainShadowSubtractCtorCall(eye, right), up);
        farCorners[1] = TerrainShadowAddCtorCall(TerrainShadowAddCtorCall(right, eye), up);
        farCorners[2] = TerrainShadowSubtractCtorCall(TerrainShadowAddCtorCall(right, eye), up);
        farCorners[3] = TerrainShadowSum(TerrainShadowDifference(eye, right), up);
        for (int i = 0; i < 4; i++) {
            while (((TerrainShadowCaster*)caster)->CastSegment(&nearCorners[i], &farCorners[i], &hit, &cell, 0, 0)) {
                TERRAIN_SHADOW_ACCUMULATE(cell, hit);
                TerrainShadowVec step = TerrainShadowVecCall(TERRAIN_SHADOW_CAMERA()->look.x * 3.0f, TERRAIN_SHADOW_CAMERA()->look.y * 3.0f, TERRAIN_SHADOW_CAMERA()->look.z * 3.0f);
                nearCorners[i] = TerrainShadowSum(hit, step);
            }
        }
        TERRAIN_SHADOW_RETURN_IF_VISIBLE();
    }
    cellCount = 0;
    vertexCount = 0;
    return 0;
}

// The matrix library's identity and product, which take the destination
// first and return it.
Matrix4* TerrainMatrixIdentityInto(Matrix4* out);
Matrix4* TerrainMatrixMultiplyInto(Matrix4* out, Matrix4 a, Matrix4 b);

// Sets the texel size and fits the shadow's light matrix to the footprint,
// as ProjectedShadow::ComputeBounds does to its casters: in mode 1 the light
// camera's field of view follows the texture area over the larger side of the
// footprint's screen rectangle; otherwise the orthographic scale is that side
// over lensScale. Returns 0, and leaves the matrix, when that side is as wide
// as the texture or wider.
//! codegen: a matrix per branch, and the larger side by if/else -> TERRAINSHADOW.md#updatetexelsize
int TerrainShadow::UpdateTexelSize()
{
    float texelScale;
    if (shadow->downsampleOnPresent)
        texelScale = 0.5f;
    else
        texelScale = 1.0f;
    texelSize = texelScale / shadow->texture->textureWidth;
    float extentX = screenMaxX - screenMinX;
    float extentZ = screenMaxY - screenMinY;
    float extent;
    if (extentX > extentZ)
        extent = extentX;
    else
        extent = extentZ;
    if (shadow->texture->textureWidth > extent) {
        float fov;
        if (shadow->mode == 1) {
            Matrix4 projection;
            fov = (float)atan2((float)(shadow->texture->textureWidth * shadow->texture->textureWidth) / extent * 0.5,
                               shadow->camera->focalLength) * 114.59156f;
            shadow->camera->SetFrame(&shadow->camera->eyePosition, NULL, NULL, NULL, &fov);
            shadow->camera->UpdateMatrices();
            projection = *TerrainMatrixIdentityInto(&projection);
            projection.m[0][0] = projection.m[1][1] = (float)shadow->texture->textureWidth;
            shadow->lightMatrix = *TerrainMatrixMultiplyInto(&projection, projection,
                                                             shadow->camera->screenMatrix[0]);
        } else {
            Matrix4 projection;
            projection = *TerrainMatrixIdentityInto(&projection);
            float half = (float)shadow->texture->textureWidth * 0.5f;
            projection.m[0][0] = 0.5f / shadow->lensScale * extent;
            projection.m[1][1] = -projection.m[0][0];
            projection.m[3][1] = projection.m[3][0] = half;
            shadow->lightMatrix = *TerrainMatrixMultiplyInto(&projection, projection,
                                                             shadow->camera->viewMatrix);
        }
        return 1;
    }
    return 0;
}

// Collects the distinct terrain cells under the footprint's grid rectangle,
// sampled every 16 units; a leaf without vertices counts as its parent.
// Returns whether it found any. At 64 cells it drops them all and returns 0.
int TerrainShadow::NeedsShadowRender()
{
    cellCount = 0;
    for (int z = minZ; z <= maxZ; z += 16) {
        for (int x = minX; x <= maxX; x += 16) {
            DrawableGridNode* cell = (DrawableGridNode*)caster->heightField->FindLeaf(x, z);
            if (cell) {
                if (cell->data->vertexCount == 0)
                    cell = (DrawableGridNode*)cell->parent;
                void* key = cell;
                int i = 0;
                while (i < cellCount && cellKeys[i] != key)
                    i++;
                if (i == cellCount) {
                    cellKeys[cellCount] = key;
                    cellCount++;
                }
                if (cellCount == 0x40) {
                    cellCount = 0;
                    vertexCount = 0;
                    return 0;
                }
            }
        }
    }
    return cellCount > 0;
}

// A terrain mesh's lit vertex; only the position is read here.
struct TerrainLitVertex {
    float x, y, z;
    char pad_0x0c[0x20 - 0x0c];
};

// Projects the triangles of every collected cell into light space and drops
// those outside the shadow's clip rectangle (doubled on frames without an
// update) or facing away. A triangle nearer the light than every caster
// clears its area of the shadow texture on update frames, and its cell's
// mesh is marked used; any other, in a cell with a visible block, becomes
// three vertices with the shadow colour and shadow texture coordinates, up to
// 0x300.
//! nonmatching -> TERRAINSHADOW.md#buildshadowvertices
void TerrainShadow::BuildShadowVertices()
{
    enum { kMaxMeshVertices = 867 };
    ShadowVec3 transformed[kMaxMeshVertices];
    int outcodes[kMaxMeshVertices];
    ClipPoint clipped[8];
    ClipPoint tri[4];  // ClipPolygon stores points[count] = points[0], so a triangle needs a fourth slot
    int points[6];
    short corner[3];
    long pitch;

    if (cellCount > 0) {
        if (shadow->updateThisFrame)
            g_clipRectangle->Set((float)shadow->clipRect.left, (float)shadow->clipRect.top,
                                 (float)shadow->clipRect.right, (float)shadow->clipRect.bottom);
        else
            g_clipRectangle->Set((float)shadow->clipRect.left * 2.0f, (float)shadow->clipRect.top * 2.0f,
                                 (float)shadow->clipRect.right * 2.0f,
                                 (float)shadow->clipRect.bottom * 2.0f);
        short* pixels = (short*)shadow->texture->LockSurface(NULL, &pitch, 0);
        unsigned int color;
        if (shadow->surfaceFormat == 1555)
            color = 0x7fffffff;
        else
            color = ((0xff - (shadow->shadowColor & 0xff)) << 24) | 0xffffff;

        vertexCount = 0;
        for (int i = 0; i < cellCount; i++) {
            int used = 0;
            DrawableGridNode* cell = (DrawableGridNode*)cellKeys[i];
            GridNodeDrawData* data = cell->data;
            if (data->vertexBuffer) {
                if (shadow->mode == 3)
                    TransformPoints(transformed, cell->data->vertexBuffer, &shadow->lightMatrix, data->vertexCount, 0xc, 0x20);
                else
                    ProjectPoints(transformed, cell->data->vertexBuffer, &shadow->lightMatrix, data->vertexCount, 0xc, 0x20);

                for (int n = 0; n < cell->data->vertexCount; n++) {
                    outcodes[n] = 0;
                    if (shadow->updateThisFrame) {
                        if ((float)shadow->clipRect.left > transformed[n].x)
                            outcodes[n] = 1;
                        if ((float)shadow->clipRect.right < transformed[n].x)
                            outcodes[n] |= 2;
                        if ((float)shadow->clipRect.top > transformed[n].y)
                            outcodes[n] |= 4;
                        if ((float)shadow->clipRect.bottom < transformed[n].y)
                            outcodes[n] |= 8;
                    } else {
                        if ((float)(shadow->clipRect.left * 2) > transformed[n].x)
                            outcodes[n] = 1;
                        if ((float)(shadow->clipRect.right * 2) < transformed[n].x)
                            outcodes[n] |= 2;
                        if ((float)(shadow->clipRect.top * 2) > transformed[n].y)
                            outcodes[n] |= 4;
                        if ((float)(shadow->clipRect.bottom * 2) < transformed[n].y)
                            outcodes[n] |= 8;
                    }
                }

                int sectionCount = 1;
                if (cell->data->b3)
                    sectionCount = 0x10;
                for (int sec = 0; sec < sectionCount; sec++) {
                    int indexStart;
                    int indexCount;
                    int vertexBase;
                    if (sectionCount == 1) {
                        indexStart = 0;
                        vertexBase = 0;
                        indexCount = cell->data->indexCount;
                    } else if (sec == 0) {
                        indexStart = 0;
                        vertexBase = 0;
                        indexCount = ((GridBlockRange*)cell->data->blockRanges)[0].indexEnd;
                    } else {
                        indexStart = ((GridBlockRange*)cell->data->blockRanges)[sec - 1].indexEnd;
                        indexCount = ((GridBlockRange*)cell->data->blockRanges)[sec].indexEnd - indexStart;
                        vertexBase = ((GridBlockRange*)cell->data->blockRanges)[sec - 1].end;
                    }
                    for (int triStart = 0; triStart < indexCount; triStart += 3) {
                        corner[0] = ((short*)cell->data->indexBuffer)[indexStart + triStart];
                        corner[1] = ((short*)cell->data->indexBuffer)[indexStart + triStart + 1];
                        corner[2] = ((short*)cell->data->indexBuffer)[indexStart + triStart + 2];
                        if (outcodes[(unsigned short)corner[0] + vertexBase] & outcodes[(unsigned short)corner[1] + vertexBase] &
                            outcodes[(unsigned short)corner[2] + vertexBase])
                            continue;
                        tri[0] = *(ClipPoint*)&transformed[(unsigned short)corner[0] + vertexBase];
                        tri[1] = *(ClipPoint*)&transformed[(unsigned short)corner[1] + vertexBase];
                        tri[2] = *(ClipPoint*)&transformed[(unsigned short)corner[2] + vertexBase];
                        if ((tri[2].y - tri[0].y) * (tri[1].x - tri[0].x) - (tri[2].x - tri[0].x) * (tri[1].y - tri[0].y) <= 0.0f)
                            continue;
                        int count = g_clipRectangle->ClipPolygon(tri, clipped, 3);
                        if (!count)
                            continue;
                        if (tri[0].z < shadow->minDepth && tri[1].z < shadow->minDepth && tri[2].z < shadow->minDepth) {
                            used = 1;
                            if (!shadow->updateThisFrame)
                                continue;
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
                        } else if (cell->childMask) {
                            for (int k = 0; k < 3; k++) {
                                int idx = (unsigned short)corner[k] + vertexBase;
                                vertices[vertexCount].x = ((TerrainLitVertex*)cell->data->vertexBuffer)[idx].x;
                                vertices[vertexCount].y = ((TerrainLitVertex*)cell->data->vertexBuffer)[idx].y;
                                vertices[vertexCount].z = ((TerrainLitVertex*)cell->data->vertexBuffer)[idx].z;
                                vertices[vertexCount].diffuse = color;
                                vertices[vertexCount].reserved = 0;
                                vertices[vertexCount].specular = 0;
                                vertices[vertexCount].tu = transformed[idx].x * texelSize;
                                vertices[vertexCount].tv = transformed[idx].y * texelSize;
                                vertexCount++;
                                if (vertexCount == 0x300)
                                    goto full;
                            }
                        }
                    }
                }
        full:
                if (used)
                    caster->meshAgeManager->MarkUsed(&cell->data->ageEntry);
            }
            if (vertexCount == 0x300)
                break;
        }
        shadow->texture->UnlockSurface(NULL);
    } else {
        vertexCount = 0;
    }
}

// Draws the shadow triangles with the shadow texture and modulating texture
// stages, without writing depth, then restores the texture address mode and
// perspective correction: D3DIMSoultreeShadow's Render3D without the world
// matrix. With the 1555 surface format, stippled alpha is on around the draw.
int TerrainShadow::Render3D()
{
    if (vertexCount) {
        shadow->texture->Bind();
        int address;
        ((PCRenderTarget*)renderContext)->GetTextureStageState(0, D3DTSS_ADDRESS, &address);
        if (address != 3)
            ((PCRenderTarget*)renderContext)->SetTextureStageState(0, D3DTSS_ADDRESS, D3DTADDRESS_CLAMP);
        if (shadow->surfaceFormat == 1555) {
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
        ((PCRenderTarget*)renderContext)->DrawIndexedPrimitive(D3DPT_TRIANGLELIST, D3DFVF_LVERTEX, vertices, vertexCount, indexTable,
                                                           vertexCount, 0);
        ((PCRenderTarget*)renderContext)->SetRenderState(D3DRENDERSTATE_ZWRITEENABLE, 1, 0);
        ((PCRenderTarget*)renderContext)->SetRenderState(D3DRENDERSTATE_ALPHABLENDENABLE, 0, 0);
        if (address != 3)
            ((PCRenderTarget*)renderContext)->SetTextureStageState(0, D3DTSS_ADDRESS, address);
        ((PCRenderTarget*)renderContext)->SetRenderState(D3DRENDERSTATE_TEXTUREPERSPECTIVE, savedTexturePerspective, 0);
        if (shadow->surfaceFormat == 1555)
            ((PCRenderTarget*)renderContext)->SetRenderState(D3DRENDERSTATE_STIPPLEDALPHA, 0, 0);
    }
    return 1;
}
