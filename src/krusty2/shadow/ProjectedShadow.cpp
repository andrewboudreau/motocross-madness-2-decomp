// ProjectedShadow.cpp -- reconstruction of D:\aardvark\VC\krusty2\ProjectedShadow.cpp
// (__FILE__ string 0x00571fd8; xrefs 0x004da745..0x004dacbc in Init, AddCaster, AddReceiver
// and ResizeVertexBuffer; tier 1).
//
// Extent (strong inference): 0x004da570..0x004dc610.  ShadowCamera's methods
// (0x004da520..0x004da560) precede it; RTTI ProjectedShadow : GameObject (vtable 0x005575c8,
// slots 10, 12, 13 and 23); slot 23 is the `xor eax, eax; ret 8` stub 0x004dc4c0 that
// identical-code folding shares with Terrain and StatsOverlay (registered with
// src/krusty2/broadphase/Terrain.cpp); the .CRT$XCU 244-247 vector set 0x004dc4d0..0x004dc60b
// closes the file.  Every function is strict exact (src/krusty2/shadow/targets.json) except
// Init, ComputeBounds, RenderShadow, Present and TintCasterVertices, which carry a "Not exact"
// line (RenderShadow and TintCasterVertices round with the inline-asm fistp helper).
#include "../../reconstructed/TrackGameGlobal.h"
#include "shadow/ProjectedShadow.h"
#include "../../reconstructed/ShadowCamera.h"
#include "../../reconstructed/PCTextureMap.h"
#include "../../reconstructed/D3DIMSoulTree.h"   // TransformPoints 0x004a1b00; MatrixUtil.h ProjectPoints
#include "../../reconstructed/PCRenderTarget.h"
#include "../../reconstructed/PCVideoCard.h"
#include "math/FloatToIntFistp.h"

#include <stdio.h>
#include <string.h>
#include <math.h>

// The four per-file vector constants (0x00689b48, 0x00689b58, 0x00689b68,
// 0x00689b38). Their initializers 0x004dc4d0..0x004dc60b follow this file's
// last function (slot 13, 0x004dc410) and the shared Terrain stub 0x004dc4c0;
// only this file's code reads them (the constructor at 0x004da591 and
// 0x004da65f reads the zero vector), and .CRT$XCU lists them right after
// ProCircuitProcs.cpp's set (see docs/INITIALIZERS.md). In the original source
// they come from a widely included header; the stand-in type is ours.
struct ShadowConstVec3 : ShadowVec3 {
    ShadowConstVec3(float x_, float y_, float z_) { x = x_; y = y_; z = z_; }
};
static const ShadowConstVec3 kVec3Zero = ShadowConstVec3(0.0f, 0.0f, 0.0f);
static const ShadowConstVec3 kVec3XAxis = ShadowConstVec3(1.0f, 0.0f, 0.0f);
static const ShadowConstVec3 kVec3YAxis = ShadowConstVec3(0.0f, 1.0f, 0.0f);
static const ShadowConstVec3 kVec3ZAxis = ShadowConstVec3(0.0f, 0.0f, 1.0f);

ProjectedShadow::ProjectedShadow(int flags)
    : GameObject(flags)
{
    casters = 0;
    casterCount = 0;
    casterCapacity = 0;
    heightMap = 0;
    lightDir = kVec3Zero;
    lightVec2 = kVec3Zero;
    field_0x50 = 0;
    texture = 0;
    camera = 0;
    renderTarget = 0;
    memset(&clipRect, 0, sizeof(clipRect));
    mode = 1;
    downsampleOnPresent = 1;
    updateThisFrame = 1;
    updatePeriod = 1;
    sizeShift = 0;
    shadowPixel = 0;
    vertexCapacity = 0;
    vertexBuffer = 0;
    shadowColor = 0xff000000;
    frameCounter = 0;
    receiverCount = 0;
    receivers = 0;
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
        DebugFree(vertexBuffer, __FILE__, 0x5e);
    if (casters)
        DebugFree(casters, __FILE__, 0x5f);
    if (receivers)
        DebugFree(receivers, __FILE__, 0x60);
}

// 0x004da7b0: binds the shadow to its render target, picks a surface format from the device
// capabilities (and the DriverInfo\<driver>\DestColorShadow setting), creates the shadow
// texture and camera and retargets the render target at the texture while the camera is built.
// Returns this, or 0 after releasing the object when no usable format or allocation exists.
// Near miss: block layout, frame and the tail match (the clip rectangle stored left, right,
// top, bottom reproduces retail's reload of the texture size).  Nesting the texture and camera
// success path under one shared release-and-return-0 gives retail's two failure blocks (the
// surface-format failure keeps its own copy).  Left: register choice in the sprintf/QueryFlag
// argument set-up and the saved render-target fields (retail keeps width in ebx, surface in
// ebp and spills height; VC6 here spills width), 841 bytes against 842.
// Not exact (strict 174/842).
ProjectedShadow* ProjectedShadow::Init(PCRenderTarget* target, TextureMapManager* textures)
{
    GameObject::SetRenderContext(target);
    renderTarget = target;

    char name[0x100];
    sprintf(name, "DriverInfo\\%s\\DestColorShadow", Host()->targetDisplay->driverGuidText);
    if (reinterpret_cast<ShadowSettings*>(g_TrackGame)->QueryFlag(name, 0) && (Host()->triSrcBlendCaps & 0x100) && (Host()->triDestBlendCaps & 1)) {
        formatA = 9;
        formatB = 1;
    } else {
        unsigned int caps = Host()->triSrcBlendCaps;
        if ((caps & 0x10) && (Host()->triDestBlendCaps & 0x20)) {
            formatA = 5;
            formatB = 6;
        } else if ((caps & 1) && (Host()->triDestBlendCaps & 0x10)) {
            formatA = 1;
            formatB = 5;
        } else if (caps & 0x800) {
            formatA = 0xc;
            formatB = 2;
        } else {
            Release();
            return 0;
        }
    }

    if (Host()->SupportsTextureFormat(0x115c)) {
        surfaceFormat = 0x115c;
    } else if (Host()->SupportsTextureFormat(0x613) && (Host()->triShadeCaps & 0x2000)) {
        surfaceFormat = 0x613;
        downsampleOnPresent = 0;
    } else {
        Release();
        return 0;
    }

    texture = new(__FILE__, 0xaa) PCTextureMap(textures, 1);
    if (texture
        && texture->CreateSurface(0, 0x80, 0x80, 0x80, 0x80, surfaceFormat, surfaceFormat, 0, 8, 0, 0, 0,
                           formatA, formatB, 0, 0x80, 0xff00ff)) {
        texture->CreateTextureSurface(1, 0, 1);
        textureSurface = texture->textureSurface;
        if (textureSurface) {
            texture->systemSurface->PageLock(0);

            int savedHeight = Host()->targetHeight;
            DirectDrawSurface* savedSurface = Host()->renderSurface;
            int savedWidth = Host()->targetWidth;
            Host()->targetWidth = texture->textureWidth;
            Host()->targetHeight = texture->textureHeight;
            Host()->renderSurface = texture->textureSurface;
            Camera* owner = Host()->currentCamera;

            camera = new(__FILE__, 0xcd) ShadowCamera(1);
            if (camera && camera->SetRenderContext(Host())) {
                Host()->renderSurface = savedSurface;
                Host()->targetWidth = savedWidth;
                Host()->targetHeight = savedHeight;
                Host()->SetCamera(owner);
                Host()->device->SetViewport(owner->viewport);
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
    Release();
    return 0;
}

// 0x004dab00: appends a caster, growing the pointer array by one entry at a time (debug
// alloc at line 0xfe, realloc at 0x102), then resizes the vertex buffer.
void ProjectedShadow::AddCaster(D3DIMSoultreeObject* caster)
{
    if (!casters) {
        casters = (D3DIMSoultreeObject**)DebugMalloc(casterCount * 4 + 4, __FILE__, 0xfe);
        casterCapacity = casterCount + 1;
    } else if (casterCapacity < casterCount + 1) {
        casters = (D3DIMSoultreeObject**)DebugRealloc(casters, (casterCount + 1) * 4, __FILE__, 0x102);
        casterCapacity = casterCount + 1;
    }
    casters[casterCount] = caster;
    casterCount++;
    ResizeVertexBuffer();
}

// 0x004dab90.
void ProjectedShadow::ClearCasters()
{
    casterCount = 0;
}

// 0x004daba0: same growth pattern for the receiver list (lines 0x115 / 0x119).
void ProjectedShadow::AddReceiver(ShadowReceiver* receiver)
{
    if (!receivers) {
        receivers = (ShadowReceiver**)DebugMalloc(receiverCount * 4 + 4, __FILE__, 0x115);
        receiverCapacity = receiverCount + 1;
    } else if (receiverCapacity < receiverCount + 1) {
        receivers = (ShadowReceiver**)DebugRealloc(receivers, (receiverCount + 1) * 4, __FILE__, 0x119);
        receiverCapacity = receiverCount + 1;
    }
    receivers[receiverCount] = receiver;
    receiverCount++;
}

// 0x004dac50: sums the casters' vertex counts and (re)allocates the 12-byte-per-vertex buffer
// (lines 0x131 / 0x134), growing only.
void ProjectedShadow::ResizeVertexBuffer()
{
    int total = 0;
    for (int i = 0; i < casterCount; i++)
        total += casters[i]->GetVertexCount();
    if (!vertexBuffer) {
        vertexCapacity = total;
        vertexBuffer = (ShadowVec3*)DebugMalloc(total * 12, __FILE__, 0x131);
    } else if (total > vertexCapacity) {
        vertexBuffer = (ShadowVec3*)DebugRealloc(vertexBuffer, total * 12, __FILE__, 0x134);
        vertexCapacity = total;
    }
}

// 0x004dafc0 (slot 10): counts frames and flags every updatePeriod-th one, then forwards the
// time step to the camera.
int ProjectedShadow::Tick(float dt)
{
    frameCounter++;
    updateThisFrame = 0;
    if (frameCounter % updatePeriod == 0)
        updateThisFrame = 1;
    return camera->Tick(dt);
}

// 0x004dace0: converts an 8 bit shadow strength into the 4 bit alpha of the surface format
// (rounded, 16 clamped to 15) and fills the matching colour key and tint.  Only the 0x115c
// (4444) surface formats use the quantised value; every other format keeps the full 0x8000.
void ProjectedShadow::SetShadowStrength(int strength)
{
    if (surfaceFormat == 0x115c) {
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

// 0x004dae30: grey level -> opaque 0xffvvvvvv colour.
void ProjectedShadow::SetShadowGrey(int level)
{
    shadowColor = (((0xffffff00 | level) << 8 | level) << 8) | level;
}

// Inline normalisation with the shape of Math3D's Vec3Normalize (0x005087b0): the
// components are loaded y, x, z, the squared length is z*z + (x*x + y*y), and a unit vector
// is returned unchanged.  The constructor-built result goes through a stack temporary.
static inline ShadowVec3 ShadowNormalize(const ShadowVec3& v)
{
    float y = v.y, x = v.x, z = v.z;
    float sq = z * z + (x * x + y * y);
    if (sq == 1.0f)
        return v;
    float inv = FastInvSqrt(sq);
    return ShadowConstVec3(v.x * inv, v.y * inv, v.z * inv);
}

// 0x004dae50: mode 1 sets the normalised light direction and the position the camera looks
// at, mode 3 only the direction; both record the mode and return 1.  Other modes return 0.
// Retail keeps newMode in ebx for both `mode` stores, which comes from the single store
// after the if/else chain (with a store per branch VC6 stores the constants 1 and 3).
int ProjectedShadow::SetLight(const ShadowVec3* pos, const ShadowVec3* dir, int newMode)
{
    if (newMode == 1) {
        lightDir = ShadowNormalize(*dir);
        lightVec2 = *pos;
        camera->SetFrame((const Vector3*)pos, 0, 0, 0, 0);
    } else if (newMode == 3) {
        lightDir = ShadowNormalize(*dir);
    } else {
        return 0;
    }
    mode = newMode;
    return 1;
}

// 0x004db000 (slot 12): per-frame update.  Recomputes the caster bounds, then on update frames
// asks every receiver to prepare and report dirtiness; when any is dirty it renders the
// shadow, finishes the receivers and presents.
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
static inline void ShadowTransformCoord(ShadowVec3* r, ShadowVec3 v, const ShadowMatrix& m)
{
    r->x = v.x * m.m[0][0] + v.y * m.m[1][0] + v.z * m.m[2][0] + m.m[3][0];
    r->y = v.x * m.m[0][1] + v.y * m.m[1][1] + v.z * m.m[2][1] + m.m[3][1];
    r->z = v.x * m.m[0][2] + v.y * m.m[1][2] + v.z * m.m[2][2] + m.m[3][2];
}
static inline ShadowVec3 ShadowDifference(const ShadowVec3& a, const ShadowVec3& b) { return ShadowConstVec3(a.x - b.x, a.y - b.y, a.z - b.z); }
static inline ShadowVec3 ShadowSum(const ShadowVec3& a, const ShadowVec3& b) { return ShadowConstVec3(a.x + b.x, a.y + b.y, a.z + b.z); }
static inline ShadowVec3 ShadowScale(const ShadowVec3& a, float s) { return ShadowConstVec3(a.x * s, a.y * s, a.z * s); }
// Out-of-line call views, declared only and bound to the retail copies: ShadowMatrixMultiply
// 0x004a1860 with its hidden result pointer spelt out (ComputeBounds copies straight from the
// returned pointer, so both modes share one tail), and the Vec3(float, float, float) COMDAT
// constructor 0x00404e60 (thiscall, ret 0xc) that ComputeBounds calls instead of inlining.
ShadowMatrix* ShadowMatrixMultiplyInto(ShadowMatrix* out, ShadowMatrix a, ShadowMatrix b);
struct ShadowVec3Call : ShadowVec3 {
    ShadowVec3Call(float x_, float y_, float z_);
};
static inline void ShadowMatrixProduct(ShadowMatrix* out, const ShadowMatrix& a, const ShadowMatrix& b)
{
    ShadowMatrix product;
    *out = *ShadowMatrixMultiplyInto(&product, a, b);
}
static inline float AbsF(float v) { return v < 0.0f ? -v : v; }

// The nine row products go into a 3x3 array (strong inference from retail's homes): retail
// spills a[0][1]..a[2][2] to 0x68..0x84 in computation order, exactly a float[3][3] based at
// 0x64 (overlaying the block-scoped projection), and never stores a[0][0], which stays on the
// x87 stack.  Nine named float products are homed one by one and land in shuffled slots
// (two of them in the homes of fov and sq).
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

// 0x004db0d0 (2020 B): recomputes the light-space bounds of all casters and derives the shadow
// camera set-up.  Each caster's local bounds (casterCenter, half extents ext) are carried through the
// caster's world matrix at +0xf8 (extents by the sum of absolute row contributions, centre as a
// row vector); the running min/max give this->center / this->halfExtents, and lensScale is the
// length of halfExtents.  Mode 3 (directional) builds an orthographic matrix and looks along
// -lightDir*1000; mode 1 (point light) derives lightDir from the centre, a field of view from
// atan2(lensScale, distance) and normalises the direction.  The result, camera matrix times a
// local scale/translate matrix, goes to lightMatrix (+0xd8).  Every exit returns 1 (retail's
// shared epilogue sets eax = 1).  The extents and centre are transformed through out-pointer
// helpers with by-value inputs, centre/halfExtents, the mode-3 eye and the mode-1 direction are
// built through by-value temporaries, and the mode-1 normalisation is written out with the
// out-of-line constructor.  Mode 1 sets the projection diagonal with one chained assignment:
// retail stores m[1][1] first (fst) and m[0][0] second (fstp), which two statements reverse.
// Not exact (227/2020 strict, 1984 B, 556 of 560 instructions aligned, frame 0xa8 against
// 0xc0; 131 of 189 frame accesses at retail's offsets, 24 before the product array):
// - Retail's frame has ONE 64-byte slot (0x64): the identity result, projection and the product's
//   result all live there, because VC6 overlays temporaries and block-scoped locals whose
//   lifetimes only touch.  A function-scope `ShadowMatrix product` is live everywhere and cost
//   64 bytes (0xf4/0x100); with the product buffer local to an inline helper (or to a block
//   around the call, same bytes) both modes share the tail.  The by-value
//   `lightMatrix = ShadowMatrixMultiply(..)` copies the result twice (temporary, then the
//   member; 2055 B); passing &projection as the result keeps a second 64-byte identity
//   temporary (2021 B).
// - Retail copies the GetBounds extents into three float slots before the products; a
//   constructor temporary (`ShadowConstVec3(ext.x, ext.y, ext.z)`, or ShadowScale(ext, 1.0f),
//   same code) as the by-value argument keeps that copy.  VC6 propagates every other spelling
//   (float locals or parameters, a const reference, `ShadowVec3 h = ext`, field-wise or brace
//   initialised copies, a float h[3] array, a pointer to ext).
// Remaining gap, displacements only (confirmed by tools/frame_layout.py and an aligned slot
// map).  Retail from esp: temporary T1 0 (lo, the scale temporaries), fov 0xc, temporary T2
// 0x10 (the sum and *1000 temporaries, the Vec3 constructor temporary at 0x10), casterCenter
// 0x1c, boundsMin 0x28, boundsMax 0x34, ext 0x40, the by-value centre copy 0x4c, hi 0x58,
// projection 0x64 (products overlaid), the mode-3 eye 0xa4, sq 0xb0, a 12-byte region at 0xb4
// of which only the first word is used.  The extent copy is split by field across three
// regions: x at 0xb4 (+0), y at 0xa8 (eye +4), z at 0x18 (T2 +8).  Here the copy is one
// contiguous temporary at 0x58, hi shares T2, the eye shares the centre copy's 0x4c, sq is at
// 0xa4, boundsMin/boundsMax are swapped and the Vec3 constructor temporary is in T1, so the
// frame is 24 bytes short.  Forms that leave the layout unchanged: lo/hi/casterCenter/ext/fov/
// unitDir/projection at function scope (eye at function scope gets its own slot at the top but
// moves the copy, not hi), lo/hi written field by field or assigned after declaration, min/max
// helpers by value or pointer, the centre transform through a named copy or a const reference,
// the eye through a named *1000 vector, the mode-1 normalisation as an inline returning by
// value or in place (those change the instructions), and the products written in the loop
// body.  The other differing instruction is the load of `camera` for LookAt, one store late.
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
        ShadowTransformCoord(&casterCenter, casterCenter, *(const ShadowMatrix*)&casters[i]->worldMatrix);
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
        ShadowMatrix projection = ShadowMatrixIdentity();
        float half = (float)texture->textureWidth * 0.5f;
        projection.m[0][0] = half / lensScale;
        projection.m[1][1] = -(half / lensScale);
        projection.m[3][0] = half;
        projection.m[3][1] = half;
        ShadowVec3 eye = ShadowDifference(center, ShadowScale(lightDir, 1000.0f));
        camera->SetFrame((const Vector3*)&eye, 0, 0, 0, 0);
        camera->LookAt(*(Vector3*)&center);
        camera->UpdateMatrices();
        ShadowMatrixProduct(&lightMatrix, projection, *(ShadowMatrix*)&camera->viewMatrix);
        return 1;
    } else if (mode == 1) {
        lightDir = ShadowDifference(center, lightVec2);
        float dist = ShadowMagnitude(lightDir);
        float fov = (float)atan2(lensScale, dist) * 114.59156f;
        camera->SetFrame((const Vector3*)&lightVec2, 0, 0, 0, &fov);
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
        ShadowMatrix projection = ShadowMatrixIdentity();
        projection.m[0][0] = projection.m[1][1] = (float)texture->textureWidth;
        ShadowMatrixProduct(&lightMatrix, projection, *(ShadowMatrix*)&camera->screenMatrix[0]);
    }
    return 1;
}

// 0x004db8c0 (1074 B): renders the casters into the 16-bit height texture.  Locks the texture,
// clears the previous dirty rectangle to colorKeyLow, resets the rectangle to "empty" and the
// depth to FLT_MAX, then for every part of every caster transforms its vertices into
// vertexBuffer (ortho for mode 3, projective otherwise), culls back-facing triangles by the
// signed screen area, requires all three projected points to lie inside (1, size-1), grows
// clipRect and minDepth, and rasterises the triangle with the height word shadowPixel.
// Not exact (strict 159/1136): the 16-bit clear goes through FillShortsUnrolled (retail's 15-entry jump table) and
// the size matches; the vertex helpers are inlined differently.  Retail 0x004dbb5c and
// 0x004dbb8b are the inline-asm fistp helper (math/FloatToIntFistp.h), which
// also gives the function its ebp frame.
// s15 reference diff: the missing immediates
// (0xb980004d ...) are the jump table after the ret at 0x004dbcf1 read as code (false positive).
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

void ProjectedShadow::RenderShadow()
{
    int vertexBase = 0;
    heightMap = (short*)texture->LockSurface(0, 0, 0);
    if (!heightMap)
        return;

    if (clipRect.right >= clipRect.left) {
        short* row = heightMap + clipRect.top * texture->textureWidth + clipRect.left;
        for (int y = clipRect.top; y <= clipRect.bottom; y++) {
            FillShortsUnrolled(row, clipRect.right - clipRect.left + 1, colorKeyLow, colorKeyPair);
            row += texture->textureWidth;
        }
    }

    clipRect.left = texture->textureWidth - 1;
    clipRect.right = 0;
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
                TransformPoints(vertexBuffer + vertexBase, vertices, reinterpret_cast<const Matrix4*>(&lightMatrix), count, 0xc, 0x20);
            else
                ProjectPoints(vertexBuffer + vertexBase, vertices, reinterpret_cast<const Matrix4*>(&lightMatrix), count, 0xc, 0x20);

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
    texture->UnlockSurface(0);
}

// 0x004dbd30 (1218 B plus three 15-entry jump tables): after rendering, halves the dirty
// rectangle and box-filters the 2x2 height blocks of the locked texture into it.  For
// formatA == 9 the four-sample sum is matched against the exact sums of colorKeyLow /
// shadowPixel combinations and mapped to a blended 4-bit-per-channel value (n*0x111 - ...),
// otherwise the average (sum >> 2) is stored; retail has one row loop per case.  Each row's
// tail and the rows the halved rectangle no longer covers are cleared to colorKeyLow with
// the Duff's-device fill (its three expansions are the three jump tables).
// Near miss: block structure, the fill expansions and the counted inner loops match; left:
// register assignment of the clip fields and of the format-9 constants (retail computes the
// nibble masks with byte operations on the low byte of shadowPixel).
// s15 reference diff (masked match): its missing immediates lie in the three jump tables after
// the ret at 0x004dc1f1, read as code (false positive).
// Not exact (strict 282/1432).
void ProjectedShadow::Present()
{
    if (surfaceFormat == 0x613)
        return;
    if (!downsampleOnPresent)
        return;

    heightMap = (short*)texture->LockSurface(0, 0, 0);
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
    texture->UnlockSurface(0);
}

// 0x004dc2b0 (352 B): paints shadowColor into the colour word (+0x10 of 0x20-byte vertices) of
// every caster vertex whose projected position lands on a height-map cell equal to colorKeyLow.
// Retail 0x004dc351 and 0x004dc36c are the inline-asm fistp helper of math/FloatToIntFistp.h
// (docs/INLINE_ASM_FLOATTOINT.md), which also gives the function its ebp frame.
// Not exact (350/352): the two element loads take base and index in the other order
// (fld [edx+eax] for retail's fld [eax+edx], buffer base first in retail). These stay at 350:
// [i + totalVertices], (vertexBuffer + totalVertices)[i], a named index, a float* subscript,
// (&element)->x, a split `totalVertices = 0;` clear, `c` or `i` at function scope, x/y
// declared apart or outside the loop (348), count declared before vertices.
// Probe (2026-11-29): a test the optimiser folds late gives 352/352 at any of several places
// (`int ok = 1; if (!ok) return;` at the top, after the useLighting `continue`, after GetPart
// or at the loop top; `if (totalVertices != 0) return;` after the clear), so the order is the
// known-value-test effect. No wording a programmer would plausibly have written was found:
// a plain `int ok = 1;`, `if (casterCount <= 0) return;`, the inside-flag spellings and
// `int i = 0; if (i < count) for ...` stay at 350; null tests of casters or vertexBuffer and
// a count guard around the loop lose 24-114. Kept as a near miss.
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

// 0x004dc4c0 (slot 23, folded with Terrain's slot 22 and StatsOverlay's slot 23).
int ProjectedShadow::OnControlPress(ControlEvent*, InputButtonState*)
{
    return 0;
}

// 0x004dc410 (slot 13): after a dirty update, uploads the union of the previous and current
// dirty rectangles (previous 0x78..0x84, current clipRect) to the texture, then makes the
// current one the previous one.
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
