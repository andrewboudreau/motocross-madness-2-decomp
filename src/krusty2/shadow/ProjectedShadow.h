// ProjectedShadow.h -- ProjectedShadow (D:\aardvark\VC\krusty2\ProjectedShadow.cpp).
//
// Evidence (tier 1 unless noted):
//  * RTTI .?AVProjectedShadow@@ COL 0x0055ea10, vtable 0x005575c8 (object_offset 0), one direct
//    base GameObject (mdisp 0, no virtual base), base chain GameObject -> BaseObject.
//  * Overrides (vtable_overrides.json): slot 0 (deleting dtor 0x004da6c0 -> core 0x004da6e0),
//    10 0x004dafc0, 12 0x004db000, 13 0x004dc410, 23 0x004dc4c0 (the shared "return 0" stub,
//    which Terrain's slot 22 and StatsOverlay's slot 23 share).
//  * Ctor 0x004da570 (ret 4: one argument forwarded to the GameObject ctor 0x00468ca0).
//  * Object size >= 0x134 (last ctor store at +0x130).
//  * __FILE__ 0x00571fd8 "D:\aardvark\VC\krusty2\ProjectedShadow.cpp".
// The class renders a projected shadow into a small texture: the ctor/dtor, the caster list,
// the DriverInfo\<name>\DestColorShadow registry probe in Init and the per-frame update.
// Member names are tier 3 and each carries the evidence for its role.
#ifndef SHADOW_PROJECTEDSHADOW_H
#define SHADOW_PROJECTEDSHADOW_H

#include "../../reconstructed/TrackGameGlobal.h"
#include "../core/GameObject.h"
#include "../math/FastMath.h"
#include "../core/DebugAlloc.h"

// The casters are soultree models (src/reconstructed/D3DIMSoulTree.h): the calls on them are
// D3DIMSoultreeObject::GetVertexCount 0x00444fe0, GetSurfaceCount 0x00445030 and GetPart
// 0x004433f0, and SoultreeObject::GetSubtreeBounds 0x004fe850 and MarkSubtreeDirty 0x004fdab0.
class D3DIMSoultreeObject;

// Stand-in for the shared Vec3 (the real one lives in src/krusty2/math/Math3D.h, which
// is not included here: every includer would get its static const Vec3 objects and their
// $E initializers).  The zero vector read by the ctor (0x00689b48) is one of
// ProjectedShadow.cpp's own four vector constants, defined in that file.
struct ShadowMatrix {
    float m[4][4];   // row-major, translation in row 3 (caster +0xf8 +0x30 is added by 0x004db0d0)
};
// Returns a 64-byte matrix by hidden pointer (copied to a local in 0x004db0d0, then
// diagonal / translation entries are overwritten) -- identity-like.  Tier 3 name.
ShadowMatrix ShadowMatrixIdentity();
// Two 64-byte matrices by value, matrix returned by hidden pointer (tier 3 name).
ShadowMatrix ShadowMatrixMultiply(ShadowMatrix a, ShadowMatrix b);

struct ShadowVec3 {
    float x, y, z;
};

// The render target the shadow renders into (GameObject::renderContext, set in Init; RTTI
// PCRenderTarget, src/reconstructed/PCRenderTarget.h) and the texture manager Init builds with.
class PCRenderTarget;
class TextureMapManager;

// The shadow texture at ProjectedShadow+0x54: Init allocates 0x80 bytes and runs PCTextureMap's
// constructor 0x004c5f00(owner, 1) (src/reconstructed/PCTextureMap.h).
class PCTextureMap;
struct DirectDrawSurface;

// The light camera at ProjectedShadow+0x58 (src/reconstructed/ShadowCamera.h: ShadowCamera :
// PCCamera : Camera; Init allocates 0x220 bytes and runs its constructor 0x004da520).
class ShadowCamera;

// Settings object at *0x0056e26c; slot 22 (0x58) reads a named flag.  PROVISIONAL.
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
    virtual int QueryFlag(const char* name, int defaultValue);   // slot 22 (0x58), ret 8 (tier 3)
};

struct ShadowRect {
    int left, top, right, bottom;
    void Set(int l, int t, int r, int b) { left = l; top = t; right = r; bottom = b; }
};

// Objects in the receiver list at ProjectedShadow+0x12c (RTTI .?AVShadowReceiver@@ COL via
// vtable 0x005515ec: direct base GameObject, 31 slots).  Slots 14/27/28/29/30 point at the
// shared stubs 0x00468c90 (return 1), 0x004aa190 (return 0), 0x0044d710 (ret); slot 0 is the
// deleting dtor 0x004477a0 over the ~ShadowReceiver body 0x004477c0 (set vptr, jmp 0x00468d60),
// slot 8 is 0x00447780 (calls GameObject slot 8 non-virtually, returns this).  All of that is
// inline code, so it is written here in the header (VC6 emits a COMDAT copy per using TU).
// Slot 28 returns int: the stub 0x004aa190 is `xor eax,eax; ret` and the D3DIM override
// returns 0 in eax.  Names tier 3; slots 27-30 are named for what both overrides do and how
// PrepareGeometry uses them (Waves 13 and 16).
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
    virtual ~ProjectedShadow();                     // deleting wrapper 0x004da6c0, core 0x004da6e0
    virtual int Tick(float dt);                     // 0x004dafc0
    virtual int PrepareGeometry();                  // 0x004db000
    virtual int RenderPre3D();                      // 0x004dc410
    virtual int OnControlPress(ControlEvent* event, InputButtonState* entry);  // returns 0

    ProjectedShadow* Init(PCRenderTarget* target, TextureMapManager* textures);
    PCRenderTarget* Host() const { return (PCRenderTarget*)renderContext; }  // GameObject::renderContext set by Init
    void AddCaster(D3DIMSoultreeObject* caster);
    void ClearCasters();
    void AddReceiver(ShadowReceiver* receiver);
    void ResizeVertexBuffer();
    void SetShadowStrength(int strength);
    void SetShadowGrey(int level);
    // The mode is the last argument: KrustyUI 0x004998c0 and QuarryStuntEvent
    // 0x004e00e2 push it first (push 3), then the direction, then the position.
    int SetLight(const ShadowVec3* pos, const ShadowVec3* dir, int newMode);
    int ComputeBounds();                            // every exit returns 1
    void RenderShadow();
    void Present();
    void TintCasterVertices();

    D3DIMSoultreeObject** casters; // pointer array (dtor frees at line 0x5f; AddCaster appends)
    int casterCount;              // number of entries in casters
    int casterCapacity;           // allocated entries of casters
    ShadowVec3 lightDir;          // ctor zero vector; 0x004dae50 stores the normalised direction
    ShadowVec3 lightVec2;         // ctor zero vector; 0x004dae50 (mode 1) copies its 1st argument
    int field_0x50;               // ctor 0
    PCTextureMap* texture;        // created in Init, released by dtor
    ShadowCamera* camera;         // created in Init, released by dtor
    PCRenderTarget* renderTarget; // Init stores its first argument (the render target)
    DirectDrawSurface* textureSurface; // Init copies texture->textureSurface (+0x74)
    short* heightMap;             // ctor 0
    ShadowRect clipRect;          // left/top/right/bottom ints (ctor 0, Init 0,0,size-1,size-1)
    int prevMinX;                 // ctor 0x7fffffff
    int prevMinY;                 // ctor 0x7fffffff
    int prevMaxX;                 // ctor 0x80000000
    int prevMaxY;                 // ctor 0x80000000
    int sizeShift;                // Init adds 6 (log2 of 0x40) to it
    int mode;                     // ctor 1; 0x004dae50 stores its first argument
    float minDepth;               // 0x004db8c0 resets it to FLT_MAX, then keeps the smallest projected z
    short shadowPixel;            // texel value RenderShadow rasterises the casters with: SetShadowStrength's quantised alpha (0x8000 outside 4444)
    char pad_0x96[2];
    int downsampleOnPresent;      // ctor 1, Init clears it for format 0x613; Present (0x004dbd30) only box-filters 2x2 when set, and the receivers then use 0.5 / size texels. Tier 2
    int formatA;                  // Init selects 9/5/1/0xc from the device caps
    int formatB;
    int vertexCapacity;           // allocated vertex count of the buffer at +0xa8
    ShadowVec3* vertexBuffer;     // 12 bytes per vertex (ResizeVertexBuffer)
    unsigned int shadowColor;     // ctor 0xff000000
    int surfaceFormat;            // Init picks 0x115c or 0x613
    unsigned short colorKeyLow;
    char pad_0xb6[2];
    unsigned int colorKeyPair;
    float lensScale;              // ctor 1.0f
    ShadowVec3 halfExtents;       // ctor zero vector; 0x004db0d0 stores (max-min)*0.5 of the caster bounds
    ShadowVec3 center;            // ctor zero vector; 0x004db0d0 stores (max+min)*0.5 of the caster bounds
    ShadowMatrix lightMatrix;     // 0x004db0d0 stores ShadowMatrixMultiply(local, camera matrix) via rep movsd
    int frameCounter;             // slot 10 increments it
    int updateThisFrame;          // ctor 1; slot 10 sets 0, then 1 every updatePeriod frames
    int updatePeriod;             // ctor 1
    int receiverCapacity;
    int receiverCount;
    ShadowReceiver** receivers;
    int dirtyFlags;               // ctor 0
};

// The light-space transforms are TransformPoints 0x004a1b00 (D3DIMSoulTree.h; orthographic
// shadows, mode 3) and ProjectPoints 0x004a1a50 (MatrixUtil.h; perspective). Callers cast
// lightMatrix to Matrix4.
// 0x00461e60 (src/reconstructed/ShadowFill.cpp): rasterises a triangle of 2D integer points
// (3 x {x,y}) into a (1<<shift)-wide 16-bit buffer, value = height word; with plotVertices
// (1 here, 0 in the terrain and soultree shadows) the corners are written first. Returns 1:
// retail sets eax at both exits, and no caller reads it.
int ShadowFillTriangle(int shift, short* buffer, short value, int* points, int plotVertices);

#endif
