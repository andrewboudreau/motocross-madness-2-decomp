// ProjectedShadow.cpp
//
// The projected shadow: its caster and receiver lists, the shadow texture and
// the camera at the light, and the update that renders the casters into the
// texture from the light, lets the receivers build their shadow geometry and
// uploads the texels that changed.
#include "TrackGameGlobal.h"
#include "ProjectedShadow.h"
#include "ShadowCamera.h"
#include "PCTextureMap.h"
#include "D3DIMSoulTree.h"   // TransformPoints, and ProjectPoints through MatrixUtil.h
#include "PCRenderTarget.h"
#include "PCVideoCard.h"
#include "FloatToIntFistp.h"

#include <stdio.h>
#include <string.h>
#include <math.h>

// The render target Init attaches, read in place at each use.
#define TARGET() ((PCRenderTarget*)renderContext)

// ShadowVec3 with a constructor, for the constants and the value helpers.
//! codegen: kept with ShadowVec3, which has no constructor -> NAMING.md#vector-folds
struct ShadowConstVec3 : ShadowVec3 {
    ShadowConstVec3(float x_, float y_, float z_) { x = x_; y = y_; z = z_; }
};
//! codegen: these four copy-initialised, for retail's temporary-then-copy -> PROJECTEDSHADOW.md#the-vector-constants
static const ShadowConstVec3 kVec3Zero = ShadowConstVec3(0.0f, 0.0f, 0.0f);
static const ShadowConstVec3 kVec3XAxis = ShadowConstVec3(1.0f, 0.0f, 0.0f);
static const ShadowConstVec3 kVec3YAxis = ShadowConstVec3(0.0f, 1.0f, 0.0f);
static const ShadowConstVec3 kVec3ZAxis = ShadowConstVec3(0.0f, 0.0f, 1.0f);

ProjectedShadow::ProjectedShadow(int flags)
    : GameObject(flags)
{
    casters = NULL;
    casterCount = 0;
    casterCapacity = 0;
    heightMap = NULL;
    lightDir = kVec3Zero;
    lightVec2 = kVec3Zero;
    field_0x50 = 0;
    texture = NULL;
    camera = NULL;
    renderTarget = NULL;
    memset(&clipRect, 0, sizeof(clipRect));
    mode = 1;
    downsampleOnPresent = 1;
    updateThisFrame = 1;
    updatePeriod = 1;
    sizeShift = 0;
    shadowPixel = 0;
    vertexCapacity = 0;
    vertexBuffer = NULL;
    shadowColor = 0xff000000;
    frameCounter = 0;
    receiverCount = 0;
    receivers = NULL;
    receiverCapacity = 0;
    prevMinX = 0x7fffffff;
    prevMaxX = 0x80000000;
    prevMinY = 0x7fffffff;
    prevMaxY = 0x80000000;
    center = kVec3Zero;
    halfExtents = kVec3Zero;
    dirtyFlags = 0;
    lensScale = 1.0f;
}

ProjectedShadow::~ProjectedShadow()
{
    if (camera)
        camera->Release();
    if (texture) {
        if (texture->systemSurface)
            texture->systemSurface->PageUnlock(0);
        texture->Release();
    }
    if (vertexBuffer)
        DebugFree(vertexBuffer, __FILE__, 94);
    if (casters)
        DebugFree(casters, __FILE__, 95);
    if (receivers)
        DebugFree(receivers, __FILE__, 96);
}

// Binds the shadow to its render target, picks the blend and the surface
// format from the device capabilities (and the driver's DestColorShadow
// setting), and creates the shadow texture and the camera at the light, with
// the render target pointed at the texture while the camera is built.
// Returns this, or 0 after releasing the object when no usable format or
// allocation exists.
//! codegen: the render target cast in place, one fail tail -> PROJECTEDSHADOW.md#init
ProjectedShadow* ProjectedShadow::Init(PCRenderTarget* target, TextureMapManager* textures)
{
    GameObject::SetRenderContext(target);
    renderTarget = target;

    char name[0x100];
    sprintf(name, "DriverInfo\\%s\\DestColorShadow", TARGET()->targetDisplay->driverGuidText);
    if (LpGame->GetRegistryFlag(name, 0) && (TARGET()->triSrcBlendCaps & 0x100) && (TARGET()->triDestBlendCaps & 1)) {
        formatA = 9;
        formatB = 1;
    } else {
        unsigned int caps = TARGET()->triSrcBlendCaps;
        if ((caps & 0x10) && (TARGET()->triDestBlendCaps & 0x20)) {
            formatA = 5;
            formatB = 6;
        } else if ((caps & 1) && (TARGET()->triDestBlendCaps & 0x10)) {
            formatA = 1;
            formatB = 5;
        } else if (caps & 0x800) {
            formatA = 0xc;
            formatB = 2;
        } else {
            goto fail;
        }
    }

    if (TARGET()->SupportsTextureFormat(4444)) {
        surfaceFormat = 4444;
    } else if (TARGET()->SupportsTextureFormat(1555) && (TARGET()->triShadeCaps & 0x2000)) {
        surfaceFormat = 1555;
        downsampleOnPresent = 0;
    } else {
        Release();
        return NULL;
    }

    texture = new(__FILE__, 170) PCTextureMap(textures, 1);
    if (texture
        && texture->CreateSurface(NULL, 0x80, 0x80, 0x80, 0x80, surfaceFormat, surfaceFormat, NULL, 8, NULL, 0, 0,
                           formatA, formatB, NULL, 0x80, 0xff00ff)) {
        texture->CreateTextureSurface(1, 0, 1);
        textureSurface = texture->textureSurface;
        if (textureSurface) {
            texture->systemSurface->PageLock(0);

            IDirectDrawSurface7* savedSurface = TARGET()->renderSurface;
            int savedWidth = TARGET()->targetWidth;
            int savedHeight = TARGET()->targetHeight;
            TARGET()->targetWidth = texture->textureWidth;
            TARGET()->targetHeight = texture->textureHeight;
            TARGET()->renderSurface = texture->textureSurface;
            Camera* owner = TARGET()->currentCamera;

            camera = new(__FILE__, 205) ShadowCamera(1);
            if (camera && camera->SetRenderContext(TARGET())) {
                TARGET()->renderSurface = savedSurface;
                TARGET()->targetWidth = savedWidth;
                TARGET()->targetHeight = savedHeight;
                TARGET()->SetCamera(owner);
                TARGET()->device->SetViewport(owner->viewport);
                camera->SetFieldOfView(0.3f);
                for (int bits = 0x40; bits; bits >>= 1)
                    sizeShift++;
                clipRect.left = 0;
                clipRect.right = texture->textureWidth - 1;
                clipRect.top = 0;
                clipRect.bottom = texture->textureWidth - 1;
                return this;
            }
        }
    }
fail:
    Release();
    return NULL;
}

// Appends a caster, growing the array one entry at a time, then resizes the
// vertex buffer.
void ProjectedShadow::AddCaster(D3DIMSoultreeObject* caster)
{
    if (!casters) {
        casters = (D3DIMSoultreeObject**)DebugMalloc(casterCount * 4 + 4, __FILE__, 254);
        casterCapacity = casterCount + 1;
    } else if (casterCapacity < casterCount + 1) {
        casters = (D3DIMSoultreeObject**)DebugRealloc(casters, (casterCount + 1) * 4, __FILE__, 258);
        casterCapacity = casterCount + 1;
    }
    casters[casterCount] = caster;
    casterCount++;
    ResizeVertexBuffer();
}

void ProjectedShadow::ClearCasters()
{
    casterCount = 0;
}

// Appends a receiver, growing the array one entry at a time.
void ProjectedShadow::AddReceiver(ShadowReceiver* receiver)
{
    if (!receivers) {
        receivers = (ShadowReceiver**)DebugMalloc(receiverCount * 4 + 4, __FILE__, 277);
        receiverCapacity = receiverCount + 1;
    } else if (receiverCapacity < receiverCount + 1) {
        receivers = (ShadowReceiver**)DebugRealloc(receivers, (receiverCount + 1) * 4, __FILE__, 281);
        receiverCapacity = receiverCount + 1;
    }
    receivers[receiverCount] = receiver;
    receiverCount++;
}

// Makes room in the vertex buffer for every caster's vertices; it only grows.
void ProjectedShadow::ResizeVertexBuffer()
{
    int total = 0;
    for (int i = 0; i < casterCount; i++)
        total += casters[i]->GetVertexCount();
    if (!vertexBuffer) {
        vertexCapacity = total;
        vertexBuffer = (ShadowVec3*)DebugMalloc(total * 12, __FILE__, 305);
    } else if (total > vertexCapacity) {
        vertexBuffer = (ShadowVec3*)DebugRealloc(vertexBuffer, total * 12, __FILE__, 308);
        vertexCapacity = total;
    }
}

// Counts frames and flags every updatePeriod-th one for an update, then ticks
// the camera.
int ProjectedShadow::Tick(float dt)
{
    frameCounter++;
    updateThisFrame = 0;
    if (frameCounter % updatePeriod == 0)
        updateThisFrame = 1;
    return camera->Tick(dt);
}

// Converts an 8 bit shadow strength into the 4 bit alpha of the surface format
// (rounded, 16 clamped to 15) and fills the matching colour key and tint.  Only the 4444
// (4444) surface formats use the quantised value; every other format keeps the full 0x8000.
void ProjectedShadow::SetShadowStrength(int strength)
{
    if (surfaceFormat == 4444) {
        if (formatA == 9) {
            shadowPixel = ((strength & 0xff) + 8) / 16;
            if (shadowPixel == 16)
                shadowPixel = 15;
            colorKeyLow = 0xfff;
            colorKeyPair = 0xfff0fff;
            shadowColor = 0xff404040;
            shadowPixel = (((shadowPixel << 4) | shadowPixel) << 4) | shadowPixel;
        } else if (formatB == 5) {
            shadowPixel = ((strength & 0xff) + 8) / 16;
            if (shadowPixel == 16)
                shadowPixel = 15;
            shadowPixel <<= 12;
            colorKeyLow = (short)0xffff;
            colorKeyPair = 0xffffffff;
            shadowColor = 0xff404040;
        } else {
            shadowPixel = ((strength & 0xff) + 8) / 16;
            if (shadowPixel == 16)
                shadowPixel = 15;
            shadowPixel <<= 12;
            shadowColor = 0xff404040;
            colorKeyLow = 0;
            colorKeyPair = 0;
        }
    } else {
        shadowPixel = (short)0x8000;
        colorKeyLow = 0x7fff;
        colorKeyPair = 0x7fff7fff;
        shadowColor = 0xff404040;
    }
}

// Makes the shadow an opaque grey of `level`.
void ProjectedShadow::SetShadowGrey(int level)
{
    shadowColor = (((0xffffff00 | level) << 8 | level) << 8) | level;
}

// v / |v|; a unit vector comes back unchanged.
//! codegen: Vec3Normalize written inline -> PROJECTEDSHADOW.md#shadownormalize
static inline ShadowVec3 ShadowNormalize(const ShadowVec3& v)
{
    float y = v.y, x = v.x, z = v.z;
    float sq = z * z + (x * x + y * y);
    if (sq == 1.0f)
        return v;
    float inv = FastInvSqrt(sq);
    return ShadowConstVec3(v.x * inv, v.y * inv, v.z * inv);
}

// Mode 1 sets the light's direction and position and moves the camera there;
// mode 3 sets only the direction. Both record the mode and return 1; other
// modes return 0.
//! codegen: one mode store after the if/else chain -> PROJECTEDSHADOW.md#setlight
int ProjectedShadow::SetLight(const ShadowVec3* pos, const ShadowVec3* dir, int newMode)
{
    if (newMode == 1) {
        lightDir = ShadowNormalize(*dir);
        lightVec2 = *pos;
        camera->SetFrame((const Vector3*)pos, NULL, NULL, NULL, NULL);
    } else if (newMode == 3) {
        lightDir = ShadowNormalize(*dir);
    } else {
        return 0;
    }
    mode = newMode;
    return 1;
}

// The per-frame update. Fits the light to the casters; on update frames asks
// each receiver in the light's view whether it needs the shadow, and when one
// does, renders the casters, has every receiver build its shadow geometry,
// tints the casters (only when the shadow updates every frame) and
// downsamples the texture.
int ProjectedShadow::PrepareGeometry()
{
    ComputeBounds();
    dirtyFlags = 0;
    if (updateThisFrame) {
        for (int i = 0; i < receiverCount; i++) {
            if (receivers[i]->IsShadowVisible()) {
                receivers[i]->UpdateTexelSize();
                dirtyFlags |= receivers[i]->NeedsShadowRender();
            }
        }
        if (dirtyFlags) {
            RenderShadow();
            for (int i = 0; i < receiverCount; i++)
                receivers[i]->BuildShadowVertices();
            if (updatePeriod == 1)
                TintCasterVertices();
            Present();
        }
    }
    return 1;
}

static inline float ShadowMagnitude(const ShadowVec3& v)
{
    float y = v.y, x = v.x, z = v.z;
    float sq = z * z + (x * x + y * y);
    if (sq == 0.0f)
        return 0.0f;
    if (sq == 1.0f)
        return 1.0f;
    return 1.0f / FastInvSqrt(sq);
}
static inline void ShadowTransformCoord(ShadowVec3* r, ShadowVec3 v, const Matrix4& m)
{
    r->x = v.x * m.m[0][0] + v.y * m.m[1][0] + v.z * m.m[2][0] + m.m[3][0];
    r->y = v.x * m.m[0][1] + v.y * m.m[1][1] + v.z * m.m[2][1] + m.m[3][1];
    r->z = v.x * m.m[0][2] + v.y * m.m[1][2] + v.z * m.m[2][2] + m.m[3][2];
}
static inline ShadowVec3 ShadowDifference(const ShadowVec3& a, const ShadowVec3& b) { return ShadowConstVec3(a.x - b.x, a.y - b.y, a.z - b.z); }
static inline ShadowVec3 ShadowSum(const ShadowVec3& a, const ShadowVec3& b) { return ShadowConstVec3(a.x + b.x, a.y + b.y, a.z + b.z); }
static inline ShadowVec3 ShadowScale(const ShadowVec3& a, float s) { return ShadowConstVec3(a.x * s, a.y * s, a.z * s); }
// The matrix product with its result pointer spelt out, and the vector
// constructor ComputeBounds calls instead of expanding.
//! codegen: these two declared out of line, as retail calls them -> PROJECTEDSHADOW.md#computebounds
Matrix4* ShadowMatrixMultiplyInto(Matrix4* out, Matrix4 a, Matrix4 b);
struct ShadowVec3Call : ShadowVec3 {
    ShadowVec3Call(float x_, float y_, float z_);
};
// *out = a * b, through a temporary.
//! codegen: the product's buffer local to the helper -> PROJECTEDSHADOW.md#computebounds
static inline void ShadowMatrixProduct(Matrix4* out, const Matrix4& a, const Matrix4& b)
{
    Matrix4 product;
    *out = *ShadowMatrixMultiplyInto(&product, a, b);
}
static inline float AbsF(float v) { return v < 0.0f ? -v : v; }

// The world-axis half extents of a box with half extents h in k's frame: each
// is the sum of the absolute contributions of k's rows.
//! codegen: the nine products in a float[3][3] -> PROJECTEDSHADOW.md#computebounds
static inline void ShadowTransformExtents(ShadowVec3* out, ShadowVec3 h, const D3DIMSoultreeObject* k)
{
    float a[3][3];
    a[0][0] = h.x * k->worldMatrix.m[0][0];
    a[0][1] = h.x * k->worldMatrix.m[0][1];
    a[0][2] = h.x * k->worldMatrix.m[0][2];
    a[1][0] = h.y * k->worldMatrix.m[1][0];
    a[1][1] = h.y * k->worldMatrix.m[1][1];
    a[1][2] = h.y * k->worldMatrix.m[1][2];
    a[2][0] = h.z * k->worldMatrix.m[2][0];
    a[2][1] = h.z * k->worldMatrix.m[2][1];
    a[2][2] = h.z * k->worldMatrix.m[2][2];
    out->x = AbsF(a[0][0]) + AbsF(a[1][0]) + AbsF(a[2][0]);
    out->y = AbsF(a[0][1]) + AbsF(a[1][1]) + AbsF(a[2][1]);
    out->z = AbsF(a[0][2]) + AbsF(a[1][2]) + AbsF(a[2][2]);
}

// Fits the light to the casters. Each caster's box is carried through its
// world matrix, and the box around them all gives center, halfExtents and
// lensScale, the radius of the sphere around it. A directional light (mode 3)
// then looks at the centre from 1000 units back along lightDir through an
// orthographic projection that fits the sphere to the texture; a point light
// (mode 1) looks at it from its position with a field of view just wide
// enough for the sphere. lightMatrix takes world points to texels. Returns 1.
//! nonmatching -> PROJECTEDSHADOW.md#computebounds
int ProjectedShadow::ComputeBounds()
{
    if (!casters)
        return 1;
    ShadowVec3 boundsMin, boundsMax;
    boundsMin.x = boundsMin.y = boundsMin.z = 3.4028235e38f;
    boundsMax.x = boundsMax.y = boundsMax.z = -3.4028235e38f;
    for (int i = 0; i < casterCount; i++) {
        ShadowVec3 casterCenter, ext;
        casters[i]->GetSubtreeBounds((Vec3*)&casterCenter, (Vec3*)&ext);
        ShadowTransformExtents(&ext, ShadowConstVec3(ext.x, ext.y, ext.z), casters[i]);
        ShadowTransformCoord(&casterCenter, casterCenter, casters[i]->worldMatrix);
        ShadowVec3 lo = ShadowDifference(casterCenter, ext);
        ShadowVec3 hi = ShadowSum(casterCenter, ext);
        if (lo.x < boundsMin.x) boundsMin.x = lo.x;
        if (lo.y < boundsMin.y) boundsMin.y = lo.y;
        if (lo.z < boundsMin.z) boundsMin.z = lo.z;
        if (hi.x > boundsMax.x) boundsMax.x = hi.x;
        if (hi.y > boundsMax.y) boundsMax.y = hi.y;
        if (hi.z > boundsMax.z) boundsMax.z = hi.z;
    }
    center = ShadowScale(ShadowSum(boundsMax, boundsMin), 0.5f);
    halfExtents = ShadowScale(ShadowDifference(boundsMax, boundsMin), 0.5f);
    lensScale = ShadowMagnitude(halfExtents);

    if (mode == 3) {
        Matrix4 projection = IdentityMatrix();
        float half = (float)texture->textureWidth * 0.5f;
        projection.m[0][0] = half / lensScale;
        projection.m[1][1] = -(half / lensScale);
        projection.m[3][0] = half;
        projection.m[3][1] = half;
        ShadowVec3 eye = ShadowDifference(center, ShadowScale(lightDir, 1000.0f));
        camera->SetFrame((const Vector3*)&eye, NULL, NULL, NULL, NULL);
        camera->LookAt(*(Vector3*)&center);
        camera->UpdateMatrices();
        ShadowMatrixProduct(&lightMatrix, projection, camera->viewMatrix);
        return 1;
    } else if (mode == 1) {
        lightDir = ShadowDifference(center, lightVec2);
        float dist = ShadowMagnitude(lightDir);
        float fov = (float)atan2(lensScale, dist) * 114.59156f;
        camera->SetFrame((const Vector3*)&lightVec2, NULL, NULL, NULL, &fov);
        ShadowVec3& dir = lightDir;
        float y = dir.y, x = dir.x, z = dir.z;
        float sq = z * z + (x * x + y * y);
        ShadowVec3 unitDir;
        if (sq == 1.0f) {
            unitDir = dir;
        } else {
            float inv = FastInvSqrt(sq);
            unitDir = ShadowVec3Call(dir.x * inv, dir.y * inv, dir.z * inv);
        }
        dir = unitDir;
        camera->LookAt(*(Vector3*)&center);
        camera->UpdateMatrices();
        Matrix4 projection = IdentityMatrix();
        projection.m[0][0] = projection.m[1][1] = (float)texture->textureWidth;
        ShadowMatrixProduct(&lightMatrix, projection, camera->screenMatrix[0]);
    }
    return 1;
}

// Fills count shorts at p with value: one short to reach dword alignment, then dword pairs
// (pair = value in both halves) unrolled 16 per pass with a Duff's device, then the last
// odd short.
static inline void FillShortsUnrolled(short* p, int count, short value, unsigned int pair)
{
    if (count > 0) {
        short* aligned = p;
        if ((int)p & 2) {
            *p = value;
            aligned = p + 1;
            count--;
        }
        int pairs = count >> 1;
        if (pairs > 0) {
            unsigned int* words = (unsigned int*)aligned;
            int k = pairs - 1;
            unsigned int passes = (unsigned int)(pairs + 15) >> 4;
            do {
                switch (k) {
                default: words[15] = pair;
                case 14: words[14] = pair;
                case 13: words[13] = pair;
                case 12: words[12] = pair;
                case 11: words[11] = pair;
                case 10: words[10] = pair;
                case 9: words[9] = pair;
                case 8: words[8] = pair;
                case 7: words[7] = pair;
                case 6: words[6] = pair;
                case 5: words[5] = pair;
                case 4: words[4] = pair;
                case 3: words[3] = pair;
                case 2: words[2] = pair;
                case 1: words[1] = pair;
                case 0: words[0] = pair;
                }
                k -= 16;
                words += 16;
            } while (--passes);
        }
        if (count & 1)
            aligned[count - 1] = value;
    }
}

// Draws the casters into the shadow texture as the light sees them. Clears
// the area the last update drew to colorKeyLow, then projects every part of
// every caster into vertexBuffer and fills each triangle that faces the light
// and lies inside the texture's border with shadowPixel, growing clipRect
// around it and keeping the nearest depth in minDepth.
//! nonmatching -> PROJECTEDSHADOW.md#rendershadow
void ProjectedShadow::RenderShadow()
{
    int vertexBase = 0;
    heightMap = (short*)texture->LockSurface(NULL, NULL, 0);
    if (!heightMap)
        return;

    if (clipRect.right >= clipRect.left) {
        short* row = heightMap + clipRect.top * texture->textureWidth + clipRect.left;
        for (int y = clipRect.top; y <= clipRect.bottom; y++) {
            FillShortsUnrolled(row, clipRect.right - clipRect.left + 1, colorKeyLow, colorKeyPair);
            row += texture->textureWidth;
        }
    }

    clipRect.right = 0;
    clipRect.left = texture->textureWidth - 1;
    clipRect.top = texture->textureWidth - 1;
    clipRect.bottom = 0;
    minDepth = 3.4028235e38f;

    for (int c = 0; c < casterCount; c++) {
        int partCount = casters[c]->GetSurfaceCount(-1);
        for (int part = 0; part < partCount; part++) {
            char* vertices;
            int count;
            unsigned short* indices;
            int indexCount;
            casters[c]->GetPart(part, (SoultreeVertex**)&vertices, &count, &indices, &indexCount, 0, -1);
            if (mode == 3)
                TransformPoints(vertexBuffer + vertexBase, vertices, &lightMatrix, count, 0xc, 0x20);
            else
                ProjectPoints(vertexBuffer + vertexBase, vertices, &lightMatrix, count, 0xc, 0x20);

            for (int i = 0; i < indexCount; i += 3) {
                ShadowVec3* v0 = &vertexBuffer[indices[i + 2] + vertexBase];
                ShadowVec3* v1 = &vertexBuffer[indices[i + 1] + vertexBase];
                ShadowVec3* v2 = &vertexBuffer[indices[i] + vertexBase];
                float area = (v0->y - v2->y) * (v1->x - v2->x) - (v1->y - v2->y) * (v0->x - v2->x);
                if (area <= 0.0f)
                    continue;

                int points[6];
                bool inside = true;
                for (int k = 0; k < 3; k++) {
                    ShadowVec3* vertex = &vertexBuffer[*(indices + i + k) + vertexBase];
                    FloatToIntFistp(vertex->x - 0.5f, &points[k * 2]);
                    FloatToIntFistp(vertex->y - 0.5f, &points[k * 2 + 1]);
                    if (points[k * 2] <= 1 || points[k * 2] >= texture->textureWidth - 1
                        || points[k * 2 + 1] <= 1 || points[k * 2 + 1] >= texture->textureWidth - 1) {
                        inside = false;
                        break;
                    }
                }
                if (!inside)
                    continue;

                for (int j = 0; j < 3; j++) {
                    ShadowVec3* vertex = &vertexBuffer[indices[i + j] + vertexBase];
                    int x = points[j * 2];
                    int y = points[j * 2 + 1];
                    clipRect.left = clipRect.left < x ? clipRect.left : x;
                    clipRect.top = clipRect.top < y ? clipRect.top : y;
                    clipRect.right = clipRect.right > x ? clipRect.right : x;
                    clipRect.bottom = clipRect.bottom > y ? clipRect.bottom : y;
                    minDepth = vertex->z > minDepth ? minDepth : vertex->z;
                }
                ShadowFillTriangle(sizeShift, heightMap, shadowPixel, points, 1);
            }
            vertexBase += count;
        }
        if (casters[c]->currentLod != -1)
            casters[c]->MarkSubtreeDirty();
    }
    texture->UnlockSurface(NULL);
}

// Halves the shadow texture: box-filters each 2x2 block of the area the
// casters cover to one texel at half its coordinates, and clears the rest of
// the old area to colorKeyLow. When the shadow multiplies the screen
// (formatA 9), the number of shadowed texels in a block picks one of five
// grey levels; otherwise the block's texels are averaged.
//! nonmatching -> PROJECTEDSHADOW.md#present
void ProjectedShadow::Present()
{
    if (surfaceFormat == 1555)
        return;
    if (!downsampleOnPresent)
        return;

    heightMap = (short*)texture->LockSurface(NULL, NULL, 0);
    int oldBottom = clipRect.bottom;
    int oldLeft = clipRect.left;
    int oldRight = clipRect.right;
    int oldTop = clipRect.top;
    int newBottom = oldBottom >> 1;
    clipRect.bottom = newBottom;
    clipRect.left = oldLeft >> 1;
    clipRect.top = oldTop >> 1;
    clipRect.right = oldRight >> 1;

    int index = clipRect.left + texture->textureWidth * clipRect.top;
    short* dstRow = heightMap + index;
    unsigned short* srcRow = (unsigned short*)heightMap + index * 2;
    int rowTail = oldRight - clipRect.right;
    int y;
    if (formatA == 9) {
        unsigned int key = colorKeyLow;
        unsigned int alpha = (unsigned short)shadowPixel;
        unsigned int keyLevel = key & 0xf;
        unsigned int sumMixA = (alpha + key) * 2;
        unsigned int sumMixB = key + alpha * 2 + alpha;
        unsigned int sumAlpha = alpha * 4;
        unsigned int halfShade = (unsigned char)((unsigned char)alpha >> 1) & 7;
        unsigned int quarterShade = (unsigned char)((unsigned char)alpha >> 2) & 3;
        unsigned short outMixA = (unsigned short)(keyLevel * 0x111 - halfShade * 0x111);
        unsigned short outMixB = (unsigned short)(keyLevel * 0x111 - (quarterShade + halfShade) * 0x111);
        unsigned short outMixC = (unsigned short)(keyLevel * 0x111 - quarterShade * 0x111);
        for (y = clipRect.top; y <= clipRect.bottom; y++) {
            unsigned short* srcTop = srcRow;
            unsigned short* srcBottom = srcRow + texture->textureWidth;
            short* dst = dstRow;
            int span = clipRect.right - clipRect.left;
            for (int x = 0; x <= span; x++) {
                unsigned int sum = srcTop[0] + srcTop[1] + srcBottom[0] + srcBottom[1];
                short out;
                if (sum == key * 4)
                    out = colorKeyLow;
                else if (sum == sumAlpha)
                    out = shadowPixel;
                else if (sum == sumMixA)
                    out = outMixA;
                else
                    out = sum == sumMixB ? outMixB : outMixC;
                *dst++ = out;
                srcTop += 2;
                srcBottom += 2;
            }
            FillShortsUnrolled(dst, rowTail, colorKeyLow, colorKeyPair);
            dstRow += texture->textureWidth;
            srcRow += texture->textureWidth * 2;
        }
    } else {
        for (y = clipRect.top; y <= clipRect.bottom; y++) {
            unsigned short* srcTop = srcRow;
            unsigned short* srcBottom = srcRow + texture->textureWidth;
            short* dst = dstRow;
            int span = clipRect.right - clipRect.left;
            for (int x = 0; x <= span; x++) {
                *dst++ = (short)((int)(srcTop[0] + srcTop[1] + srcBottom[0] + srcBottom[1]) >> 2);
                srcTop += 2;
                srcBottom += 2;
            }
            FillShortsUnrolled(dst, rowTail, colorKeyLow, colorKeyPair);
            dstRow += texture->textureWidth;
            srcRow += texture->textureWidth * 2;
        }
    }

    short* clearRow = dstRow + (oldLeft - clipRect.left);
    int clearCount = oldRight - oldLeft + 1;
    for (; y <= oldBottom; y++) {
        FillShortsUnrolled(clearRow, clearCount, colorKeyLow, colorKeyPair);
        clearRow += texture->textureWidth;
    }
    texture->UnlockSurface(NULL);
}

// Shades the casters themselves: every vertex of a lit caster that lands on a
// texel the casters left clear, which puts it on their side away from the
// light, takes the shadow colour.
//! nonmatching -> PROJECTEDSHADOW.md#tintcastervertices
void ProjectedShadow::TintCasterVertices()
{
    int totalVertices = 0;
    for (int c = 0; c < casterCount; c++) {
        if (!casters[c]->useLighting)
            continue;
        for (int part = 0; part < casters[c]->GetSurfaceCount(-1); part++) {
            char* vertices;
            int count;
            unsigned short* indices;
            int indexCount;
            casters[c]->GetPart(part, (SoultreeVertex**)&vertices, &count, &indices, &indexCount, 0, -1);
            for (int i = 0; i < count; i++) {
                int x, y;
                FloatToIntFistp(vertexBuffer[totalVertices + i].x - 0.5f, &x);
                FloatToIntFistp(vertexBuffer[totalVertices + i].y - 0.5f, &y);
                if (x >= 0 && y >= 0 && x <= texture->textureWidth && y <= texture->textureWidth
                    && heightMap[(y << sizeShift) + x] == colorKeyLow)
                    *(unsigned int*)(vertices + i * 0x20 + 0x10) = shadowColor;
            }
            totalVertices += count;
        }
    }
}

// The shadow takes no key presses.
int ProjectedShadow::OnControlPress(ControlEvent*, InputButtonState*)
{
    return 0;
}

// After an update that rendered the shadow, uploads to the texture the area
// drawn last time together with the area drawn this time, then remembers this
// time's area.
int ProjectedShadow::RenderPre3D()
{
    if (updateThisFrame && dirtyFlags) {
        int rect[4];
        rect[0] = prevMinX < clipRect.left ? prevMinX : clipRect.left;
        rect[2] = prevMaxX + 1 > clipRect.right ? prevMaxX + 1 : clipRect.right;
        rect[1] = prevMinY < clipRect.top ? prevMinY : clipRect.top;
        rect[3] = prevMaxY + 1 > clipRect.bottom ? prevMaxY + 1 : clipRect.bottom;
        texture->Upload((Win32Rect*)rect, -1);
        prevMinX = clipRect.left;
        prevMaxX = clipRect.right;
        prevMinY = clipRect.top;
        prevMaxY = clipRect.bottom;
    }
    return 1;
}

//! retail-quirk: an override that only calls GameObject's -> PROJECTEDSHADOW.md#render3d
int ProjectedShadow::Render3D()
{
    return GameObject::Render3D();
}
