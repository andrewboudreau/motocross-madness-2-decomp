// TerrainShadow.cpp -- TerrainShadow (vtable 0x005582d4), every function of 0x00508ae0..0x0050a58f
// in retail order: the constructor, Attach, slots 27, 28, 29 and 30 and the slot 14 render
// (Render3D).  The class is declared in TerrainShadow.h.
// Owner TU unknown (bracket only, tier 3): no __FILE__ xref lies in 0x00508ae0..0x0050a58f
// (Terrain.cpp's last is 0x00507b38, Texmap.cpp's first 0x0050a6bc).  The vector $E block at
// 0x005089a0 just before it closes Terrain.cpp (docs/INITIALIZERS.md), so this code starts a unit
// of its own or continues Terrain.cpp; the file therefore has the class's name, not a retail path.
// Slots 27 (0x00508bc0), 28 (0x005097d0) and 30 (0x00509aa0) moved in from
// samples/physics/shadow/TerrainShadow.cpp: they lie between this file's exact Attach 0x00508b80,
// slot 29 0x005099c0 and Render3D 0x0050a1a0 (strong inference).  Slot 28 is strict exact;
// slots 27 and 30 are not (their comments give the scores).
// This TU also emits the empty ~ShadowReceiver COMDAT retail keeps at 0x00508b70 and the
// TerrainShadow vtable.
#include "TerrainShadow.h"
#include "ShadowCamera.h"
#include "PCTextureMap.h"
#include "AgeManager.h"
#include "Griddraw.h"
#include "ClipRectangle.h"
#include "PCRenderTarget.h"
#include "Camera.h"
#include "D3DIMSoulTree.h"   // TransformPoints 0x004a1b00; MatrixUtil.h ProjectPoints
#include "../krusty2/visibility/VisibilityClipper.h"   // g_visibilityClipper 0x00575a98
#include "../krusty2/math/FloatToIntFistp.h"
#include "D3DConstants.h"
#include <math.h>

// 0x00508ae0 (ret 4).
TerrainShadow::TerrainShadow(int flags)
    : ShadowReceiver(flags)
{
    caster = 0;
    vertexCount = 0;
    for (int i = 0; i < 0x300; i++)
        indexTable[i] = (short)i;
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

// 0x00508b80 (ret 0xc).
TerrainShadow* TerrainShadow::Attach(int host, Terrain* c, ProjectedShadow* s)
{
    if (s) {
        GameObject::SetRenderContext((void*)host);
        if (this) {
            caster = c;
            shadow = s;
            s->AddReceiver(this);
            return this;
        }
    }
    return 0;
}

// ---------------------------------------------------------------------------------------------
// 0x00508bc0 (slot 27, 3087 bytes): the shadow's footprint on the terrain.  Casts the light
// frustum's corner rays at the height field and accumulates the hit cells' grid rectangle
// (minX..maxZ) and the hits' screen rectangle (screenMinX..screenMaxY); returns whether
// the footprint is on screen and large enough (tier 3 semantics).
// The accumulate macro is braced under each CastSegment test: unbraced, only its first
// statement was conditional.  hit, cell, right and up are declared once at function scope and
// both modes assign right and up, which gives retail's temporary-then-copy stores and its
// `add ecx, 0x188` for up; mode 2 reads lensScale once into a local, as mode 1 does its half
// size, so the scale stays on the x87 stack.  Retail's frame, from the call arguments
// (offsets from esp after the prologue): screen 0xc, the mode 2 step 0x18, hit 0x24, eye 0x30,
// cell 0x3c, up 0x40, right 0x4c, code 0x58, the corners 0x5c, the near corners 0x94; the
// mode 2 sum/difference results sit at 0 and 0xc4 and 8 bytes of select temporaries at 0x8c.
// This form has all of them.
// The cross product parenthesises the x term's second product and both y products
// (TerrainShadowCross; best of its 64 groupings, at both call sites): 1563/3099 -> 2749/3092,
// aligned instructions 791 -> 810 of 824.  Provisional: the grouping is a codegen lever.
// Remaining (18 differing instructions in 9 hunks): the scheduling of the mode 1 right/up
// component copies and corner loads, push order around ProjectVertices and two
// `add eax, 0x170/0x17c` row pointers.  One footprint test
// after the if/else shrinks the function to 2938 bytes (496): the inline budget needs both
// copies.
// Retail's `add eax, 0x17c` before the mode 2 step is a reference to look: a scale helper
// taking `const TerrainShadowVec&` gives it (3094 bytes, 51 differing instructions) but 1557
// strict here (before the cross grouping).  The 16 operand orders of the cross product's x
// and y terms compile the same.
// ---------------------------------------------------------------------------------------------

// The unit's vector with the d3dvec.inl constructors (ProjectedShadow.h's ShadowVec3 has none;
// slot 27's expanded operators build their results through the three-argument constructor,
// and the out-of-line sites call its COMDAT copy 0x00404e60).
struct TerrainShadowVec {
    TerrainShadowVec() {}
    TerrainShadowVec(float x_, float y_, float z_) { x = x_; y = y_; z = z_; }
    float x, y, z;
};

// Views of the objects slot 27 reaches (tier 2 from the call sites; the canonical
// declarations are src/krusty2/visibility/VisibilityQuadTree.h and broadphase/Terrain.h):
// the light camera's eye, look and up vectors behind ProjectedShadow::camera, the terrain's
// segment cast with the hit cell as its fourth argument.
struct TerrainShadowCamera {
    char pad_0x00[0x170];
    TerrainShadowVec eye;          // +0x170
    TerrainShadowVec look;         // +0x17c
    TerrainShadowVec up;           // +0x188
    float pad_0x194;
    float focalLength;             // +0x198 Camera::focalLength; the look distance in mode 1
};
class TerrainShadowCaster {
public:
    int CastSegment(const TerrainShadowVec* from, const TerrainShadowVec* to, TerrainShadowVec* hit,
                              DrawableGridNode** cell, int a, int b);              // 0x00506e90 (ret 0x18)
};

// Out-of-line call views (docs/VC6_INLINE_BUDGET.md): the far corners of mode 2 are built
// with the COMDAT constructor, difference and sum.  The sum and difference return by value:
// their results are statement temporaries, which VC6 lays over the loop's hit slots, and that
// gives retail's 0xd0 frame (named result locals add 0xc).
struct TerrainShadowVecCall : TerrainShadowVec {
    TerrainShadowVecCall(float x_, float y_, float z_);                            // 0x00404e60
};
TerrainShadowVec TerrainShadowSum(const TerrainShadowVec& a, const TerrainShadowVec& b);         // 0x00421cb0
TerrainShadowVec TerrainShadowDifference(const TerrainShadowVec& a, const TerrainShadowVec& b);  // 0x00421d00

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
static inline TerrainShadowVec TerrainShadowCross(const TerrainShadowVec& a, const TerrainShadowVec& b)
{
    return TerrainShadowVec(a.y * b.z - (a.z * b.y), (a.z * b.x) - (a.x * b.z), a.x * b.y - a.y * b.x);
}
static inline TerrainShadowVec TerrainShadowSubtractCtorCall(const TerrainShadowVec& a, const TerrainShadowVec& b)
{
    return TerrainShadowVecCall(a.x - b.x, a.y - b.y, a.z - b.z);
}
static inline TerrainShadowVec TerrainShadowAddCtorCall(const TerrainShadowVec& a, const TerrainShadowVec& b)
{
    return TerrainShadowVecCall(a.x + b.x, a.y + b.y, a.z + b.z);
}
// The light camera, re-read through the shadow at every use as retail does.
#define TERRAIN_SHADOW_CAMERA() ((TerrainShadowCamera*)shadow->camera)
#define TERRAIN_SHADOW_MIN(a, b) ((a) < (b) ? (a) : (b))
#define TERRAIN_SHADOW_MAX(a, b) ((a) > (b) ? (a) : (b))

// Grows the grid and screen rectangles by one terrain hit. A macro, not an inline helper:
// the two modes repeat this text and the final test, and that size is what gives the
// function the expansion budget retail shows (docs/VC6_INLINE_BUDGET.md); as inline helpers
// the budget is used up before the first corner.
#define TERRAIN_SHADOW_ACCUMULATE(cell, hit)                                                         \
    minX = TERRAIN_SHADOW_MIN(minX, (cell)->gridX);                                                   \
    maxX = TERRAIN_SHADOW_MAX(maxX, (cell)->gridX);                                                   \
    minZ = TERRAIN_SHADOW_MIN(minZ, (cell)->gridZ);                                                   \
    maxZ = TERRAIN_SHADOW_MAX(maxZ, (cell)->gridZ);                                                   \
    g_visibilityClipper->ProjectVertices(TERRAIN_SHADOW_VIEWER()->currentCamera,      \
        (VisibilityMatrix*)&TERRAIN_SHADOW_VIEWER()->currentCamera->screenMatrix[0], 1,                    \
        (VisibilityVertex*)&(hit), (VisibilityBoxVec*)&screen, &code);                                     \
    screenMinX = TERRAIN_SHADOW_MIN(screenMinX, screen.x);                                           \
    screenMaxX = TERRAIN_SHADOW_MAX(screenMaxX, screen.x);                                           \
    screenMinY = TERRAIN_SHADOW_MIN(screenMinY, screen.y);                                           \
    screenMaxY = TERRAIN_SHADOW_MAX(screenMaxY, screen.y)
#define TERRAIN_SHADOW_VIEWER() ((PCRenderTarget*)renderContext)

// The footprint is usable when its screen rectangle overlaps the viewport and is at least
// 10 x 5 pixels.  Each mode repeats the test (the inline budget needs both copies); both fall
// through to one shared exit that drops the cell list and the vertices.
#define TERRAIN_SHADOW_RETURN_IF_VISIBLE()                                                                      \
    if ((float)TERRAIN_SHADOW_VIEWER()->targetWidth > screenMinX && screenMaxX > 0.0f                       \
        && (float)TERRAIN_SHADOW_VIEWER()->targetHeight > screenMinY && screenMaxY > 0.0f                   \
        && screenMaxX - screenMinX > 10.0f && screenMaxY - screenMinY > 5.0f)                        \
        return 1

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

// 0x005097d0 (slot 28): sizes the shadow's light matrix to the terrain rectangle (tier 3).  Same
// two-mode matrix build as ProjectedShadow::ComputeBounds: mode 1 is a perspective camera whose
// field of view comes from the texture area over the larger rectangle edge, otherwise an
// orthographic scale by lensScale.  Returns 0 when the rectangle does not fit the texture.
// Each branch owns its matrix: with one shared `projection` VC6 cross-jumps the whole Multiply argument
// copy, retail only merges from the final push.  The chained stores give retail's fst order.
// The larger extent is an if/else over two named extents: retail's else arm copies extentZ
// into extent through edx (`mov edx, [S]; fstp st0; mov [S], edx`, both at [esp+0xc]) and
// reloads texture.  Strict exact; an inline max(extentX, extentZ) by value matches too.  One
// variable updated in place (`if (extentX > extent) extent = extentX;`, 121/486), `extent =
// extentZ; if (extentX > extentZ) extent = extentX;` (113) and max() over the two differences
// unnamed (104) drop the copy (Session 22; the Session 14 scores predate the `* extent` fix).
// The orthographic arm scales by the larger extent: retail's `fmul [esp+0x4c]` at 0x00509949
// sits under the identity call's pushed destination and the 0x3c-byte argument block (0x40),
// so it reads [esp+0xc], the extent stored at 0x0050981b.  An earlier reading counted only
// the 0x3c, took it for fov's home 0x10 and wrote `* fov`, unset on this path; VC6 then gave
// fov extent's slot, so the old body behaved the same by accident, and `extent` moves fov to
// retail's 0x10 (tools/emu_cases/terrain_shadow_slot28.py: 0/600 either way; `extentX` there
// differs in 8/200).
// Explicit-destination forms of 0x004a1410 / 0x004a1860 (cdecl, the destination is the first
// argument and is returned), as Math3D.h's MatrixMultiply(Matrix4* out, a, b) declares them.
ShadowMatrix* TerrainMatrixIdentityInto(ShadowMatrix* out);                       // 0x004a1410
ShadowMatrix* TerrainMatrixMultiplyInto(ShadowMatrix* out, ShadowMatrix a, ShadowMatrix b);  // 0x004a1860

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
            ShadowMatrix projection;
            fov = (float)atan2((float)(shadow->texture->textureWidth * shadow->texture->textureWidth) / extent * 0.5,
                               shadow->camera->focalLength) * 114.59156f;
            shadow->camera->SetFrame(&shadow->camera->eyePosition, 0, 0, 0, &fov);
            shadow->camera->UpdateMatrices();
            projection = *TerrainMatrixIdentityInto(&projection);
            projection.m[0][0] = projection.m[1][1] = (float)shadow->texture->textureWidth;
            shadow->lightMatrix = *TerrainMatrixMultiplyInto(&projection, projection,
                                                             *(ShadowMatrix*)&shadow->camera->screenMatrix[0]);
        } else {
            ShadowMatrix projection;
            projection = *TerrainMatrixIdentityInto(&projection);
            float half = (float)shadow->texture->textureWidth * 0.5f;
            projection.m[0][0] = 0.5f / shadow->lensScale * extent;
            projection.m[1][1] = -projection.m[0][0];
            projection.m[3][1] = projection.m[3][0] = half;
            shadow->lightMatrix = *TerrainMatrixMultiplyInto(&projection, projection,
                                                             *(ShadowMatrix*)&shadow->camera->viewMatrix);
        }
        return 1;
    }
    return 0;
}

// 0x005099c0 (slot 29): collects the distinct cell keys the shadow's grid rectangle
// (minX..maxX, minZ..maxZ in steps of 16) touches in the terrain's height field.  Returns whether
// any were found; when 0x40 are gathered it resets (tier 3 semantics).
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

// 0x00509aa0 (slot 30): builds the shadowed terrain vertices.  Every cell key slot 29 gathered has
// its mesh transformed by the shadow's light matrix (TransformPoints in mode 3, otherwise
// ProjectPoints with the perspective divide), each triangle is
// outcode-rejected against the clip rectangle (doubled while the shadow is not being updated),
// back-face culled, clipped, and then either rasterised into the shadow texture's height map
// (all three corners nearer than minDepth) or copied into the vertex array with the shadow colour
// and texture coordinates scaled by texelSize.  Cells that were drawn into are marked used.
// Tier 3 semantics; the retail body converts with the inline-asm fistp helper of
// math/FloatToIntFistp.h (docs/INLINE_ASM_FLOATTOINT.md), which also gives it its
// ebp frame; still a documented partial (see targets.json).
// The section records are reached through the mesh's pointer at +0x17c (retail `mov edx,
// [mesh + 0x17c]; movsx edx, word ptr [edx + 2]`).  An earlier Terrain.h laid them out inline
// at +0x17c, so sectioned meshes read the pointer and the following bytes as index ranges and
// produced indices past the transformed array; the bounds guard added for that is gone, as
// retail has none.  Checked against retail and equal apart from the rounding helper: the
// clip-rectangle doubling, the outcode tests, the cull sign, the minDepth test, the 0x300
// vertex limit, the colour constants and the MarkUsed address (mesh + 0x144).
// Not exact: 1781/1788 strict, every instruction but three (2026-12-02; was 296).  The shape is
// the exact D3DIM twin's (D3DIMSoultreeShadow.cpp): an indexed outcode loop, so the induction
// pointers form after the guard (retail's point pointer sits at .y), the corners used in place
// as (unsigned short)corner[c] + vertexBase, and `k <= count - 3`.  Retail's own forms:
// - The vertex-buffer test wraps the cell's body (no `continue`): a cell without vertices still
//   reaches the `vertexCount == 0x300` check (retail's je 0x0050a153).
// - The test and the transform's count go through a `data` local while the vertex argument
//   reads cell->data->vertexBuffer.  Retail compares [data + 0x134] in place
//   (`cmp dword ptr [eax + 0x134], edi`), keeps data in eax for the count, and reloads
//   [eax + 0x134] in each arm.  Read through one path, VC6 keeps the pointer in a register from
//   the test (10 bytes shorter); a local used only by the test is folded back into that path;
//   the local for the test and the vertex argument, or for all three, does the same.
// Session 23's other reload levers stay: shadow-> instead of a projected local,
// vertices[vertexCount].field instead of an out pointer, indices[indexStart + triStart + n]
// (retail's strength-reduced `lea ecx,[ecx+ecx+2]` base), the empty case after the body, and the
// first cross-product factor (tri[2].y - tri[0].y).
// Remaining: the trivially-rejected test pairs outcodes[c1] & outcodes[c2] and tests c0 in
// retail; the build pairs c0 & c1 and tests c2.  Writing the operands in any order or grouping,
// `vertexBase + c`, unsigned corner or outcode types, `!= 0`, or named i0..i2 locals (830 to
// 837 strict) does not move it.
// The mesh's 32-byte lit vertex; slot 30 reads only the position.
struct TerrainLitVertex {
    float x, y, z;
    char pad_0x0c[0x20 - 0x0c];
};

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
        short* pixels = (short*)shadow->texture->LockSurface(0, &pitch, 0);
        unsigned int color;
        if (shadow->surfaceFormat == 0x613)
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
                    TransformPoints(transformed, cell->data->vertexBuffer, reinterpret_cast<const Matrix4*>(&shadow->lightMatrix), data->vertexCount, 0xc, 0x20);
                else
                    ProjectPoints(transformed, cell->data->vertexBuffer, reinterpret_cast<const Matrix4*>(&shadow->lightMatrix), data->vertexCount, 0xc, 0x20);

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
        shadow->texture->UnlockSurface(0);
    } else {
        vertexCount = 0;
    }
}

// 0x0050a1a0 (slot 14): draws the collected terrain vertices (+0x34, vertexCount of them) with the
// shadow texture and modulating texture stages; D3DIMSoultreeShadow slot 14 without the world
// matrix.  The address mode and render state 4 are restored afterwards; format 0x613 textures
// also switch render state 0x21 on around the draw.
int TerrainShadow::Render3D()
{
    if (vertexCount) {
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
        ((PCRenderTarget*)renderContext)->DrawIndexedPrimitive(D3DPT_TRIANGLELIST, D3DFVF_LVERTEX, (int)vertices, vertexCount, (int)indexTable,
                                                           vertexCount, 0);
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
