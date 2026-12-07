// LightEmitter.cpp
//
// The scene's lights. A LightEmitter is one light: its colour, range,
// position and direction, and the Direct3D light type it maps to. A
// LightManager keeps a scene's lights and lights vertices with them, for the
// terrain, the particles and the models.

#include <float.h>
#include <math.h>

#include "LightEmitter.h"

#include "DebugAlloc.h"
#include "Matrix4.h"
#include "FastMath.h"
#include "FloatToIntFistp.h"
#include <string.h>

// The zero vector and the three unit axes, the set Math3D.h gives every unit
// that includes it; nothing in this file reads them.
static const Vector3 kVec3Zero = Vector3(0.0f, 0.0f, 0.0f);
static const Vector3 kVec3XAxis = Vector3(1.0f, 0.0f, 0.0f);
static const Vector3 kVec3YAxis = Vector3(0.0f, 1.0f, 0.0f);
static const Vector3 kVec3ZAxis = Vector3(0.0f, 0.0f, 1.0f);

void UnknownLightEmitterTarget::SetRgbColor(unsigned int color)
{
    rgbColor = color & 0xffffff;
}

void UnknownLightEmitterTarget::SetPosition(const Vector3* position)
{
    targetPosition = *position;
}

LightEmitter::LightEmitter(int flags) : GameObject(flags)
{
    lightType = 0;
    debugSphere = NULL;
    linkedTarget = NULL;
    d3dLightType = 3;
    colorRGBA[0] = 1.0f;
    colorRGBA[1] = 1.0f;
    colorRGBA[2] = 1.0f;
    colorRGBA[3] = 0.0f;
    specularRGBA[0] = 1.0f;
    specularRGBA[1] = 1.0f;
    specularRGBA[2] = 1.0f;
    specularRGBA[3] = 0.0f;
    ambientRGBA[0] = 1.0f;
    ambientRGBA[1] = 1.0f;
    ambientRGBA[2] = 1.0f;
    ambientRGBA[3] = 0.0f;
    lightPosition = Vector3(0.0f, 0.0f, 0.0f);
    lightDirection = Vector3(1.0f, 0.0f, 0.0f);
    lightRange = (float)sqrt(FLT_MAX);
    falloff = 1.0f;
    attenuation0 = 1.0f;
    attenuation1 = 0.0f;
    attenuation2 = 0.0f;
    spotOuterAngle = 1.5707964f;
    spotInnerAngle = 0.7853982f;
    lightIndex = -1;
    manager = NULL;
    lastColor = 0;
}

LightEmitter::~LightEmitter()
{
}

// A light has no geometry to prepare.
//! order: an identical-code fold, so its place is unknown -> ORIGINAL_UNITS.md#definition-order
int LightEmitter::PrepareGeometry()
{
    return 1;
}

unsigned int LightEmitter::PackedColor()
{
    return (((((int)(colorRGBA[3] * 255.0f) << 8) | (int)(colorRGBA[0] * 255.0f)) << 8 |
             (int)(colorRGBA[1] * 255.0f)) << 8) | (int)(colorRGBA[2] * 255.0f);
}

void LightEmitter::SetColor(unsigned int color)
{
    if (color == lastColor)
        return;
    colorRGBA[0] = (float)((color >> 16) & 0xff) * (1.0f / 255.0f);
    colorRGBA[1] = (float)((color >> 8) & 0xff) * (1.0f / 255.0f);
    colorRGBA[2] = (float)(color & 0xff) * (1.0f / 255.0f);
    colorRGBA[3] = 0.0f;
    specularRGBA[0] = colorRGBA[0];
    specularRGBA[1] = colorRGBA[1];
    specularRGBA[2] = colorRGBA[2];
    specularRGBA[3] = 0.0f;
    ambientRGBA[0] = colorRGBA[0];
    ambientRGBA[1] = colorRGBA[1];
    ambientRGBA[2] = colorRGBA[2];
    ambientRGBA[3] = 0.0f;
    if (linkedTarget)
        linkedTarget->SetRgbColor(color);
    if (manager)
        manager->MarkChanged();
}

void LightEmitter::SetRange(float range)
{
    if (range == 0.0f || range > (float)sqrt(FLT_MAX))
        range = (float)sqrt(FLT_MAX);
    if (range != lightRange) {
        lightRange = range;
        if (manager)
            manager->MarkChanged();
    }
}

void LightEmitter::SetPosition(const Vector3* position)
{
    if (position->x != lightPosition.x || position->y != lightPosition.y || position->z != lightPosition.z) {
        if (debugSphere)
            debugSphere->SetPositionVec3(*position);
        lightPosition = *position;
        if (linkedTarget)
            linkedTarget->SetPosition(position);
        if (manager)
            manager->MarkChanged();
    }
}

void LightEmitter::SetDirection(const Vector3* direction)
{
    if (direction->x != lightDirection.x || direction->y != lightDirection.y || direction->z != lightDirection.z) {
        lightDirection = *direction;
        if (manager)
            manager->MarkChanged();
    }
}

// Sets the light up: an optional debug sphere, the colour, range, position
// and direction, and the Direct3D light type for `type`.
//! codegen: the switch lists the types that keep the mode, so its table spans 0..7 -> LIGHTEMITTER.md#lightemittercreate
LightEmitter* LightEmitter::Create(void* context, int type, unsigned int color,
                                                  const Vector3* position, const Vector3* direction,
                                                  float range, int sphere, int a8, TextureMapManager* flareTextures, const char* flareName,
                                                  int index)
{
    GameObject::SetRenderContext(context);
    lightType = type;
    lightIndex = index;
    if (sphere) {
        debugSphere = new(__FILE__, 183) D3DIMSoultreeObject(1);
        AppendChild(debugSphere->LoadModel(renderContext, "sphere.slt", NULL, NULL, 1), -1);
        if (debugSphere)
            debugSphere->Scale(0.4f, 0.4f, 0.4f);
    }
    SetColor(color);
    SetRange(range);
    if (position)
        SetPosition(position);
    if (direction)
        SetDirection(direction);
    // Types 0, 3, 6 and 7 keep the current mode.
    switch (type) {
    case 0:
    case 3:
    case 6:
    case 7:
        return this;
    case 1:
        d3dLightType = 1;
        break;
    case 5:
        d3dLightType = 2;
        break;
    case 4:
        d3dLightType = 3;
        break;
    case 2:
        d3dLightType = 4;
        break;
    }
    return this;
}

LightManager::LightManager(int flags) : GameObject(flags)
{
    lightCount = 0;
    vertexCapacity = 0;
    vertexRed = NULL;
    vertexGreen = NULL;
    vertexBlue = NULL;
    field_0x104 = 0;
    field_0x108 = 0;
    field_0x10c = 0;
    changeCount = 0;
}

LightManager::~LightManager()
{
    if (vertexRed)
        DebugFree(vertexRed, __FILE__, 271);
}

// Passes the context on to GameObject.
//! retail-quirk: an override that only passes on to GameObject -> LIGHTEMITTER.md#lightmanagersetrendercontext
GameObject* LightManager::SetRenderContext(void* context)
{
    return GameObject::SetRenderContext(context);
}

void LightManager::AddLight(LightEmitter* light)
{
    lights[lightCount] = light;
    light->manager = this;
    lightCount++;
}

void LightManager::MarkChanged()
{
    changeCount++;
}

// ---- Vertex lighting ----
//
// LightVertices lights the vertices of the terrain, the particles and the
// D3DIMSoulTree models with the scene's lights, through three private
// workers: any number of lights, one light, and one light over an ambient
// one. Light terms are rounded with the fistp helper, in the current
// rounding mode; the light colours are truncated (LightingColorByte). The
// `- 0.5f` before a rounding is the original's. The sums are grouped as the
// original groups them: each grouping rounds differently in the last bit,
// which can move a colour by one.

// LightEmitter.h's lightType values the workers distinguish.
enum {
    kLightPoint = 1,        // position, per-vertex direction
    kLightPositional = 2,   // position used as one direction
    kLightDirectional = 4,  // lightDirection
    kLightAmbient = 6       // constant colour
};

// The vector functions the workers call out of line; the game build links
// each to its definition elsewhere.
// a.b, summed as (a.y*b.y + a.x*b.x) + a.z*b.z (Vec3DotCall).
float Vec3Dot(const Vector3* a, const Vector3* b);
// v * s (Math3D.h's Vec3ScaleCall).
Vector3 Vec3ScaleCall(const Vector3& v, float s);
// v times the upper 3x3 of m (BoundingBoxTreeQuery.cpp's).
void Vec3TransformNormal(Vector3* out, Vector3 v, const Matrix4* m);
// Vector3's constructor, out of line (Vec3Call's, the same body).
//! codegen: the constructor called, not expanded -> LIGHTEMITTER.md#helpers
struct Vector3Call : Vector3 {
    Vector3Call(float x_, float y_, float z_);
};

// A lit vertex is 32 bytes: its position first, its packed diffuse colour 16
// bytes in. The normals come through their own pointer and stride (the
// terrain's sit in the same vertices, after each position).
static inline const Vector3* LightingVertexPosition(void* buffer, int i)
{
    return (const Vector3*)((char*)buffer + i * 0x20);
}
static inline unsigned int* LightingVertexDiffuse(void* buffer, int i)
{
    return (unsigned int*)((char*)buffer + i * 0x20 + 0x10);
}
static inline const Vector3* LightingVertexNormal(void* normals, int stride, int i)
{
    return (const Vector3*)((char*)normals + i * stride);
}

static inline int LightingClamp255(int value)
{
    return value < 0xff ? value : 0xff;
}

// Opaque packed colour; the red term is or-ed with 0xffffff00 first, so an
// in-range red gives alpha 0xff.
static inline unsigned int LightingPackOpaque(int r, int g, int b)
{
    return (((r | 0xffffff00) << 8 | g) << 8) | b;
}

// a.b, summed as z + (x + y).
//! codegen: __forceinline, as LightAny expands it at every site -> LIGHTEMITTER.md#helpers
static __forceinline float LightingDot(const Vector3& a, const Vector3* b)
{
    return a.z * b->z + (a.x * b->x + a.y * b->y);
}

// The facing value as a stored float: the colour multiplies read it rounded
// to single precision.
//! codegen: the memcpy stores and reloads the value -> LIGHTEMITTER.md#helpers
static inline float LightingBinary32(float value)
{
    float stored;
    memcpy(&stored, &value, sizeof(stored));
    return stored;
}

// Rounds in the current rounding mode, with the fistp helper.
static inline int LightingRound(float value)
{
    int result;
    FloatToIntFistp(value, &result);
    return result;
}

// One channel of a light's colour scaled to 0..255, truncated.
//! codegen: inline, as the workers expand the cast -> LIGHTEMITTER.md#helpers
inline int LightingColorByte(float channel)
{
    return (int)(channel * 255.0f);
}

// Sets n ints to value, sixteen at a time, entering the first block through
// a switch on the remainder (Duff's device).
static inline void LightingFill(int* p, int value, int n)
{
    if (n > 0) {
        do {
            switch (n) {
            default: p[15] = value;
            case 15: p[14] = value;
            case 14: p[13] = value;
            case 13: p[12] = value;
            case 12: p[11] = value;
            case 11: p[10] = value;
            case 10: p[9] = value;
            case 9: p[8] = value;
            case 8: p[7] = value;
            case 7: p[6] = value;
            case 6: p[5] = value;
            case 5: p[4] = value;
            case 4: p[3] = value;
            case 3: p[2] = value;
            case 2: p[1] = value;
            case 1: p[0] = value;
            }
            p += 16;
            n -= 16;
        } while (n > 0);
    }
}

// Inverse of a rigid object transform (row-major 4x4, row vector times
// matrix), in place on the workers' copy: the rotation transposed and the
// translation rotated back, all three components computed before any is
// stored. The second is LightOne's, which groups the sums its own way.
//! codegen: these two group the sums as their workers do -> LIGHTEMITTER.md#helpers
static inline void LightingInvertRigid(Matrix4& m)
{
    float t;
    t = m._12;
    m._12 = m._21;
    m._21 = t;
    t = m._13;
    m._13 = m._31;
    m._31 = t;
    t = m._23;
    m._23 = m._32;
    m._32 = t;
    float x = -((m._41 * m._11 + m._43 * m._31) + m._42 * m._21);
    float y = -((m._43 * m._32 + m._42 * m._22) + m._41 * m._12);
    float z = -((m._43 * m._33 + m._42 * m._23) + m._41 * m._13);
    m._41 = x;
    m._42 = y;
    m._43 = z;
}
static inline void LightingInvertRigidOne(Matrix4& m)
{
    float t;
    t = m._12;
    m._12 = m._21;
    m._21 = t;
    t = m._13;
    m._13 = m._31;
    m._31 = t;
    t = m._23;
    m._23 = m._32;
    m._32 = t;
    float x = -((m._43 * m._31 + m._42 * m._21) + m._41 * m._11);
    float y = -((m._42 * m._22 + m._41 * m._12) + m._43 * m._32);
    float z = -((m._43 * m._33 + m._42 * m._23) + m._41 * m._13);
    m._41 = x;
    m._42 = y;
    m._43 = z;
}

// A point times the matrix, translation included. The first is LightAny's,
// forced inline; the second the other workers'.
//! codegen: these two: the point by value and the workers' groupings, the first forced inline -> LIGHTEMITTER.md#helpers
static __forceinline void LightingTransformPointAny(Vector3* out, Vector3 v, const Matrix4& m)
{
    out->x = ((v.z * m._31 + v.y * m._21) + v.x * m._11) + m._41;
    out->y = ((v.y * m._22 + v.z * m._32) + v.x * m._12) + m._42;
    out->z = ((v.z * m._33 + v.y * m._23) + v.x * m._13) + m._43;
}
static inline void LightingTransformPoint(Vector3* out, Vector3 v, const Matrix4& m)
{
    out->x = ((v.z * m._31 + v.y * m._21) + v.x * m._11) + m._41;
    out->y = ((v.y * m._22 + v.x * m._12) + v.z * m._32) + m._42;
    out->z = ((v.z * m._33 + v.y * m._23) + v.x * m._13) + m._43;
}

// v at unit length, unchanged when its squared length is exactly 1. The
// first scales through Vec3ScaleCall, the second through Vector3's
// out-of-line constructor.
//! codegen: these two, as the workers normalise both ways -> LIGHTEMITTER.md#helpers
static inline Vector3 LightingNormalizedByScaleCall(const Vector3& v)
{
    float lengthSquared = Vec3Dot(&v, &v);
    if (lengthSquared == 1.0f)
        return v;
    return Vec3ScaleCall(v, FastInvSqrt(lengthSquared));
}
static inline Vector3 LightingNormalizedByConstructor(const Vector3& v)
{
    float lengthSquared = Vec3Dot(&v, &v);
    if (lengthSquared == 1.0f)
        return v;
    float scale = FastInvSqrt(lengthSquared);
    return Vector3Call(v.x * scale, v.y * scale, v.z * scale);
}

// Lights `count` vertices of `buffer` (normals at `vertices` + i * stride)
// under the object transform `matrix`, growing the per-vertex colour sums
// first. With a colour array (`colors`, the same vertex layout) each vertex's
// diffuse becomes that colour scaled by the per-vertex sums / 256.
//! codegen: the flag set by if/else, each colour channel read and rounded on its own -> LIGHTEMITTER.md#lightmanagerlightvertices
void LightManager::LightVertices(void* matrix, int count, void* vertices, void* buffer, int stride,
                                 void* colors)
{
    LightManager* manager = this;
    if (colors)
        manager->storeVertexColors = 1;
    else
        manager->storeVertexColors = 0;

    if (count > manager->vertexCapacity) {
        if (manager->vertexRed)
            DebugFree(manager->vertexRed, "D:\\aardvark\\VC\\krusty2\\LightEmitter.cpp", 316);
        manager->vertexRed = (int*)DebugMalloc(count * 3 * sizeof(int),
                                               "D:\\aardvark\\VC\\krusty2\\LightEmitter.cpp", 323);
        manager->vertexGreen = manager->vertexRed + count;
        manager->vertexBlue = manager->vertexGreen + count;
        if (!manager->vertexRed) {
            manager->vertexCapacity = 0;
            return;
        }
        manager->vertexCapacity = count;
    }

    const Matrix4* m = (const Matrix4*)matrix;
    if (manager->lightCount == 1)
        LightOne(m, count, vertices, buffer, stride);
    else if (manager->lightCount == 2 && (manager->lights[0]->lightType == kLightAmbient ||
                                          manager->lights[1]->lightType == kLightAmbient))
        LightAmbientPlusOne(m, count, vertices, buffer, stride);
    else
        LightAny(m, count, vertices, buffer, stride);

    if (colors) {
        for (int i = 0; i < count; i++) {
            int r, g, b;
            FloatToIntFistp(((float)manager->vertexRed[i] * (1.0f / 256.0f)) *
                                (float)((*LightingVertexDiffuse(colors, i) >> 16) & 0xff) - 0.5f, &r);
            FloatToIntFistp(((float)manager->vertexGreen[i] * (1.0f / 256.0f)) *
                                (float)((*LightingVertexDiffuse(colors, i) >> 8) & 0xff) - 0.5f, &g);
            FloatToIntFistp(((float)manager->vertexBlue[i] * (1.0f / 256.0f)) *
                                (float)(*LightingVertexDiffuse(colors, i) & 0xff) - 0.5f, &b);
            *LightingVertexDiffuse(buffer, i) = ((r << 8 | g) << 8) | b;
        }
    }
}

// Any number of lights. The first ambient light seeds the
// per-vertex sums (zero without one); point, positional and directional
// lights add their rounded diffuse terms where they face the vertex; the sums
// are clamped and packed.
//! nonmatching -> LIGHTEMITTER.md#lightmanagerlightany
void LightManager::LightAny(const Matrix4* matrix, int count, void* normals, void* buffer,
                              int stride)
{
    LightManager* manager = this;
    Matrix4 inverse = *matrix;
    int i;
    int light;
    LightingInvertRigid(inverse);

    for (light = 0; light < manager->lightCount; light++) {
        if (manager->lights[light]->lightType == kLightAmbient)
            break;
    }
    if (light != manager->lightCount) {
        LightEmitter* ambient = manager->lights[light];
        int ambientR = LightingColorByte(ambient->ambientRGBA[0]);
        int ambientG = LightingColorByte(ambient->ambientRGBA[1]);
        int ambientB = LightingColorByte(ambient->ambientRGBA[2]);
        LightingFill(manager->vertexRed, ambientR, count);
        LightingFill(manager->vertexGreen, ambientG, count);
        LightingFill(manager->vertexBlue, ambientB, count);
    } else {
        LightingFill(manager->vertexRed, 0, count);
        LightingFill(manager->vertexGreen, 0, count);
        LightingFill(manager->vertexBlue, 0, count);
    }

    for (light = 0; light < manager->lightCount; light++) {
        LightEmitter* emitter = manager->lights[light];
        int r = LightingColorByte(emitter->ambientRGBA[0]);
        int g = LightingColorByte(emitter->ambientRGBA[1]);
        int b = LightingColorByte(emitter->ambientRGBA[2]);
        switch (emitter->lightType) {
        case kLightDirectional: {
            Vector3 direction;
            Vec3TransformNormal(&direction, -emitter->lightDirection, &inverse);
            for (i = 0; i < count; i++) {
                float dot = Vec3Dot(LightingVertexNormal(normals, stride, i), &direction);
                float facing = LightingBinary32(dot);
                if (dot > 0.0f) {
                    manager->vertexRed[i] += LightingRound((float)r * facing);
                    manager->vertexGreen[i] += LightingRound((float)g * facing);
                    manager->vertexBlue[i] += LightingRound((float)b * facing);
                }
            }
            break;
        }
        case kLightPositional: {
            Vector3 position;
            LightingTransformPointAny(&position, emitter->lightPosition, inverse);
            position = LightingNormalizedByScaleCall(position);
            for (i = 0; i < count; i++) {
                float dot = LightingDot(position, LightingVertexNormal(normals, stride, i));
                float facing = LightingBinary32(dot);
                if (dot > 0.0f) {
                    manager->vertexRed[i] += LightingRound((float)r * facing);
                    manager->vertexGreen[i] += LightingRound((float)g * facing);
                    manager->vertexBlue[i] += LightingRound((float)b * facing);
                }
            }
            break;
        }
        case kLightPoint: {
            Vector3 position;
            LightingTransformPointAny(&position, emitter->lightPosition, inverse);
            for (i = 0; i < count; i++) {
                const Vector3* vertex = LightingVertexPosition(buffer, i);
                Vector3 direction = LightingNormalizedByScaleCall(
                    Vector3Call(position.x - vertex->x, position.y - vertex->y,
                                position.z - vertex->z));
                float dot = LightingDot(direction, LightingVertexNormal(normals, stride, i));
                float facing = LightingBinary32(dot);
                if (dot > 0.0f) {
                    manager->vertexRed[i] += LightingRound((float)r * facing);
                    manager->vertexGreen[i] += LightingRound((float)g * facing);
                    manager->vertexBlue[i] += LightingRound((float)b * facing);
                }
            }
            break;
        }
        }
    }

    for (i = 0; i < count; i++) {
        *LightingVertexDiffuse(buffer, i) = LightingPackOpaque(
            LightingClamp255(manager->vertexRed[i]), LightingClamp255(manager->vertexGreen[i]),
            LightingClamp255(manager->vertexBlue[i]));
    }
}

Vector3 operator-(const Vector3& v)
{
    return Vector3(-v.x, -v.y, -v.z);
}

// A single light writes the diffuse colours directly (the
// per-vertex sums are left alone). Point and positional lights leave
// back-facing vertices unwritten; a directional light writes every vertex,
// back-facing ones with negative terms, unclamped.
//! nonmatching -> LIGHTEMITTER.md#lightmanagerlightone
void LightManager::LightOne(const Matrix4* matrix, int count, void* normals, void* buffer,
                              int stride)
{
    LightManager* manager = this;
    LightEmitter* emitter = manager->lights[0];
    int i;
    int r = LightingColorByte(emitter->ambientRGBA[0]);
    int g = LightingColorByte(emitter->ambientRGBA[1]);
    int b = LightingColorByte(emitter->ambientRGBA[2]);
    switch (emitter->lightType) {
    case kLightPoint: {
        Matrix4 inverse = *matrix;
        Vector3 position;
        LightingInvertRigidOne(inverse);
        LightingTransformPoint(&position, emitter->lightPosition, inverse);
        for (i = 0; i < count; i++) {
            const Vector3* vertex = LightingVertexPosition(buffer, i);
            Vector3 direction = LightingNormalizedByScaleCall(Vector3(
                position.x - vertex->x, position.y - vertex->y, position.z - vertex->z));
            float dot = LightingDot(direction, LightingVertexNormal(normals, stride, i));
            float facing = LightingBinary32(dot);
            if (dot > 0.0f) {
                *LightingVertexDiffuse(buffer, i) =
                    LightingPackOpaque(LightingRound((float)r * facing - 0.5f),
                                         LightingRound((float)g * facing - 0.5f),
                                         LightingRound((float)b * facing - 0.5f));
            }
        }
        break;
    }
    case kLightPositional: {
        Matrix4 inverse = *matrix;
        Vector3 position;
        LightingInvertRigidOne(inverse);
        LightingTransformPoint(&position, emitter->lightPosition, inverse);
        position = LightingNormalizedByScaleCall(position);
        for (i = 0; i < count; i++) {
            float dot = LightingDot(position, LightingVertexNormal(normals, stride, i));
            float facing = LightingBinary32(dot);
            if (dot > 0.0f) {
                *LightingVertexDiffuse(buffer, i) =
                    LightingPackOpaque(LightingRound((float)r * facing - 0.5f),
                                         LightingRound((float)g * facing - 0.5f),
                                         LightingRound((float)b * facing - 0.5f));
            }
        }
        break;
    }
    case kLightDirectional: {
        Matrix4 inverse = *matrix;
        Vector3 direction;
        LightingInvertRigidOne(inverse);
        Vec3TransformNormal(&direction, -emitter->lightDirection, &inverse);
        float red = (float)r;
        float green = (float)g;
        float blue = (float)b;
        for (i = 0; i < count; i++) {
            float facing =
                LightingBinary32(Vec3Dot(LightingVertexNormal(normals, stride, i), &direction));
            *LightingVertexDiffuse(buffer, i) =
                LightingPackOpaque(LightingRound(red * facing - 0.5f),
                                     LightingRound(green * facing - 0.5f),
                                     LightingRound(blue * facing - 0.5f));
        }
        break;
    }
    case kLightAmbient: {
        unsigned int color = LightingPackOpaque(r, g, b);
        for (i = 0; i < count; i++)
            *LightingVertexDiffuse(buffer, i) = color;
        break;
    }
    }
}

// One vertex of LightAmbientPlusOne: ambient plus the other light's rounded
// term where the vertex faces it (`dot` > 0), otherwise the ambient colour
// alone. When a colour array is pending (storeVertexColors) the clamped sums
// are kept per vertex too.
//! codegen: __forceinline, expanded in each of the three loops -> LIGHTEMITTER.md#lightmanagerlightambientplusone
static __forceinline void LightingOverAmbient(LightManager* manager, void* buffer, int i,
                                                    float dot, int r, int g, int b,
                                                    int ambientR, int ambientG, int ambientB,
                                                    unsigned int ambientColor)
{
    float facing = LightingBinary32(dot);
    if (dot > 0.0f) {
        int red = LightingRound((float)r * facing) + ambientR;
        int green = LightingRound((float)g * facing) + ambientG;
        int blue = LightingRound((float)b * facing) + ambientB;
        *LightingVertexDiffuse(buffer, i) = LightingPackOpaque(
            LightingClamp255(red), LightingClamp255(green), LightingClamp255(blue));
        if (manager->storeVertexColors) {
            manager->vertexRed[i] = LightingClamp255(red);
            manager->vertexGreen[i] = LightingClamp255(green);
            manager->vertexBlue[i] = LightingClamp255(blue);
        }
    } else {
        *LightingVertexDiffuse(buffer, i) = ambientColor;
        if (manager->storeVertexColors) {
            manager->vertexRed[i] = ambientR;
            manager->vertexGreen[i] = ambientG;
            manager->vertexBlue[i] = ambientB;
        }
    }
}

// Two lights, one of them ambient (the caller guarantees it).
// The colours of both are taken where the search finds the ambient one; each
// light type then has its own vertex loop.
//! nonmatching -> LIGHTEMITTER.md#lightmanagerlightambientplusone
void LightManager::LightAmbientPlusOne(const Matrix4* matrix, int count, void* normals,
                                         void* buffer, int stride)
{
    LightManager* manager = this;
    Matrix4 inverse = *matrix;
    int i;
    int ambientR, ambientG, ambientB;
    unsigned int ambientColor;
    int other;
    int r, g, b;
    LightingInvertRigid(inverse);
    // Without an ambient light `other` and the colours stay unset; the caller
    // rules that out.
    for (i = 0; i < manager->lightCount; i++) {
        if (manager->lights[i]->lightType == kLightAmbient) {
            LightEmitter* ambient = manager->lights[i];
            ambientR = LightingColorByte(ambient->ambientRGBA[0]);
            ambientG = LightingColorByte(ambient->ambientRGBA[1]);
            ambientB = LightingColorByte(ambient->ambientRGBA[2]);
            ambientColor = LightingPackOpaque(ambientR, ambientG, ambientB);
            other = 1 - i;
            LightEmitter* emitter = manager->lights[other];
            r = LightingColorByte(emitter->ambientRGBA[0]);
            g = LightingColorByte(emitter->ambientRGBA[1]);
            b = LightingColorByte(emitter->ambientRGBA[2]);
            break;
        }
    }

    LightEmitter* emitter = manager->lights[other];
    switch (emitter->lightType) {
    case kLightDirectional: {
        // The negation and the rotation written out, each sum grouped as the
        // original groups it.
        float x = -emitter->lightDirection.x;
        float y = -emitter->lightDirection.y;
        float z = -emitter->lightDirection.z;
        Vector3 toLight;
        toLight.x = (x * inverse._11 + z * inverse._31) + y * inverse._21;
        toLight.y = (z * inverse._32 + y * inverse._22) + x * inverse._12;
        toLight.z = (z * inverse._33 + y * inverse._23) + x * inverse._13;
        for (i = 0; i < count; i++) {
            float dot = LightingDot(toLight, LightingVertexNormal(normals, stride, i));
            LightingOverAmbient(manager, buffer, i, dot, r, g, b, ambientR, ambientG,
                                       ambientB, ambientColor);
        }
        break;
    }
    case kLightPositional: {
        Vector3 toLight;
        LightingTransformPoint(&toLight, emitter->lightPosition, inverse);
        toLight = LightingNormalizedByConstructor(toLight);
        for (i = 0; i < count; i++) {
            float dot = LightingDot(toLight, LightingVertexNormal(normals, stride, i));
            LightingOverAmbient(manager, buffer, i, dot, r, g, b, ambientR, ambientG,
                                       ambientB, ambientColor);
        }
        break;
    }
    case kLightPoint: {
        Vector3 position;
        LightingTransformPoint(&position, emitter->lightPosition, inverse);
        for (i = 0; i < count; i++) {
            const Vector3* vertex = LightingVertexPosition(buffer, i);
            Vector3 toLight = LightingNormalizedByConstructor(
                Vector3(position.x - vertex->x, position.y - vertex->y, position.z - vertex->z));
            float dot = LightingDot(toLight, LightingVertexNormal(normals, stride, i));
            LightingOverAmbient(manager, buffer, i, dot, r, g, b, ambientR, ambientG,
                                       ambientB, ambientColor);
        }
        break;
    }
    }
}

LightEmitter* LightManager::FindLightOfType(int type)
{
    int i;

    for (i = 0; i < lightCount; i++) {
        if (lights[i]->lightType == type)
            return lights[i];
    }
    return NULL;
}
