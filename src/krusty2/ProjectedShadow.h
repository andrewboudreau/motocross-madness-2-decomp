// ProjectedShadow.h
//
// A shadow cast by a light. Its casters are rendered into a small texture
// from the light's point of view, and its receivers (soultree models and the
// terrain) draw that texture over themselves.
#ifndef SHADOW_PROJECTEDSHADOW_H
#define SHADOW_PROJECTEDSHADOW_H

#include "TrackGameGlobal.h"
#include "core/GameObject.h"
#include "FastMath.h"
#include "core/DebugAlloc.h"

// The casters are soultree models.
class D3DIMSoultreeObject;

// A row-major 4x4 matrix.
struct ShadowMatrix {
    float m[4][4];   // translation in row 3
};
// The identity matrix.
ShadowMatrix ShadowMatrixIdentity();
// a * b.
ShadowMatrix ShadowMatrixMultiply(ShadowMatrix a, ShadowMatrix b);

// A point or direction.
//! codegen: not Math3D.h's Vec3, whose header adds initializers to every includer -> PROJECTEDSHADOW.md#shadowvec3
struct ShadowVec3 {
    float x, y, z;
};

// The render target the shadow renders into, and the texture manager its
// texture comes from.
class PCRenderTarget;
class TextureMapManager;

// The shadow texture.
class PCTextureMap;
struct DirectDrawSurface;

// The camera at the light.
class ShadowCamera;

// The game's settings, as far as Init reads them.
class ShadowSettings {
public:
    virtual void Slot0();
    virtual void Slot1();
    virtual void Slot2();
    virtual void Slot3();
    virtual void Slot4();
    virtual void Slot5();
    virtual void Slot6();
    virtual void Slot7();
    virtual void Slot8();
    virtual void Slot9();
    virtual void Slot10();
    virtual void Slot11();
    virtual void Slot12();
    virtual void Slot13();
    virtual void Slot14();
    virtual void Slot15();
    virtual void Slot16();
    virtual void Slot17();
    virtual void Slot18();
    virtual void Slot19();
    virtual void Slot20();
    virtual void Slot21();
    virtual int QueryFlag(const char* name, int defaultValue);   // the named setting, else defaultValue
};

struct ShadowRect {
    int left, top, right, bottom;
    void Set(int l, int t, int r, int b) { left = l; top = t; right = r; bottom = b; }
};

// Something a projected shadow falls on. On each shadow update the shadow
// asks every receiver whether it is in the light's view (IsShadowVisible);
// one that is sets its texel size (UpdateTexelSize) and says whether it needs
// the shadow (NeedsShadowRender). When one does, the shadow renders its
// casters and every receiver builds its shadow geometry
// (BuildShadowVertices), which its Render3D draws.
//! codegen: every method inline, as retail has them with each user -> PROJECTEDSHADOW.md#shadowreceiver
class ShadowReceiver : public GameObject {
public:
    explicit ShadowReceiver(int flags) : GameObject(flags) {}
    virtual ~ShadowReceiver() {}
    virtual GameObject* SetRenderContext(void* context)
    {
        GameObject::SetRenderContext(context);
        return this;
    }
    virtual int Render3D() { return 1; }
    virtual int IsShadowVisible() { return 1; }
    virtual int UpdateTexelSize() { return 0; }
    virtual int NeedsShadowRender() { return 1; }
    virtual void BuildShadowVertices() {}
};

class ProjectedShadow : public GameObject {
public:
    explicit ProjectedShadow(int flags);
    virtual ~ProjectedShadow();
    virtual int Tick(float dt);
    virtual int PrepareGeometry();
    virtual int RenderPre3D();
    virtual int OnControlPress(ControlEvent* event, InputButtonState* entry);  // returns 0

    ProjectedShadow* Init(PCRenderTarget* target, TextureMapManager* textures);
    PCRenderTarget* Host() const { return (PCRenderTarget*)renderContext; }  // the render target Init attached
    void AddCaster(D3DIMSoultreeObject* caster);
    void ClearCasters();
    void AddReceiver(ShadowReceiver* receiver);
    void ResizeVertexBuffer();
    void SetShadowStrength(int strength);
    void SetShadowGrey(int level);
    // Places the light: mode 1 is a point light at `pos`, mode 3 a
    // directional light along `dir`.
    int SetLight(const ShadowVec3* pos, const ShadowVec3* dir, int newMode);
    int ComputeBounds();                            // every exit returns 1
    void RenderShadow();
    void Present();
    void TintCasterVertices();

    D3DIMSoultreeObject** casters; // the models that cast the shadow
    int casterCount;              // number of entries in casters
    int casterCapacity;           // allocated entries of casters
    ShadowVec3 lightDir;          // the light's unit direction
    ShadowVec3 lightVec2;         // the point light's position (mode 1)
    int field_0x50;               // the constructor clears it
    PCTextureMap* texture;        // the shadow texture
    ShadowCamera* camera;         // the camera at the light
    PCRenderTarget* renderTarget; // the render target Init attached
    DirectDrawSurface* textureSurface; // the shadow texture's surface
    short* heightMap;             // the shadow texture's texels, from its last lock
    ShadowRect clipRect;          // the texels the casters cover; the whole texture after Init
    int prevMinX;                 // the clipRect uploaded last time (RenderPre3D)
    int prevMinY;
    int prevMaxX;
    int prevMaxY;
    int sizeShift;                // log2 of the texture width: a texel row's shift
    int mode;                     // 1 for a point light, 3 for a directional light
    float minDepth;               // the casters' nearest projected depth (RenderShadow)
    short shadowPixel;            // the texel value the casters are drawn with (SetShadowStrength)
    char pad_0x96[2];
    int downsampleOnPresent;      // Present box-filters the texture to half size; off for the 0x613 format
    int formatA;                  // the shadow's source blend, from the device caps
    int formatB;                  // and its destination blend
    int vertexCapacity;           // vertices vertexBuffer has room for
    ShadowVec3* vertexBuffer;     // the casters' vertices in light space
    unsigned int shadowColor;     // the shadow's colour
    int surfaceFormat;            // the texture format: 0x115c, else 0x613
    unsigned short colorKeyLow;   // the texel value without shadow
    char pad_0xb6[2];
    unsigned int colorKeyPair;    // colorKeyLow twice, to fill two texels at a time
    float lensScale;              // the length of halfExtents
    ShadowVec3 halfExtents;       // half the casters' bounding box (ComputeBounds)
    ShadowVec3 center;            // and its centre
    ShadowMatrix lightMatrix;     // world to shadow texture
    int frameCounter;             // frames ticked
    int updateThisFrame;          // set on the frames the shadow updates, one in updatePeriod
    int updatePeriod;             // frames per shadow update
    int receiverCapacity;
    int receiverCount;
    ShadowReceiver** receivers;
    int dirtyFlags;               // set when a receiver needs the shadow this update
};

// The light-space transforms are TransformPoints (orthographic, mode 3) and
// ProjectPoints (perspective), from D3DIMSoulTree.h and MatrixUtil.h; the
// callers pass lightMatrix as a Matrix4.
// Fills a triangle of three integer points into a 16-bit buffer
// (1 << shift) texels wide with `value`; with plotVertices the corners are
// written first. Returns 1.
int ShadowFillTriangle(int shift, short* buffer, short value, int* points, int plotVertices);

#endif
