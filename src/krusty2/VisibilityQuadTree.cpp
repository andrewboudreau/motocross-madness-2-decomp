// VisibilityQuadTree.cpp
//
// The scene's object tree and its visibility walk, the debug drawing and keys
// that go with it, and the clipper's frustum tests and projections.

#include "TrackGameGlobal.h"
#include "TrackGame.h"
#include "ControlInterface.h"
#include "VisibilityQuadTree.h"
#include "PCCamera.h"
#include "D3DConstants.h"

// The unit's file statics, in the order of their initializers: an empty
// static, the frozen camera and the query timer, then Math3D.h's four vectors
// and a second empty static. Nothing reads the empty statics, so their types
// are unknown.
//! codegen: an empty user constructor gives each empty static its initializers -> VISIBILITYQUADTREE.md#the-file-statics
struct UnknownVisibilityStatic {
    UnknownVisibilityStatic() {}
};
static UnknownVisibilityStatic s_visibilityUnknownStatic0;
// The camera F11 freezes: OnControlPress copies the whole current camera over
// it.
PCCamera g_frozenCamera(1);
// Fed the query times; the debug overlay shows their peak.
PeakHold g_visibilityTickStat(5000);

#include "Math3D.h"
#include "FloatToIntFistp.h"
#include "InputModifier.h"
#include "DIKeyCodes.h"

// The clipper every visibility test goes through. No method reads the
// object, so its type is a best guess.
static VisibilityClipper s_visibilityClipperObject;
VisibilityClipper* g_visibilityClipper = &s_visibilityClipperObject;

// The tree of collision objects, for the broad-phase queries; the constructor
// installs it. g_pQuadTree is the separate context of the walk in progress.
QuadTree* g_collisionQuadTree;

// The debug box strip DrawBox emits (VisibilityQuadTree.h); the constructor
// resets each vertex's colour to 0x2000ffff.
VisibilityBoxVertex g_visibilityBoxVertices[16];

// The debug toggles and the query time.
extern int g_visibilityDebugDraw;          // F10: Render3D draws the visible nodes' boxes
extern int g_visibilityFreeze;             // F11: PrepareGeometry queries through g_frozenCamera
extern int g_visibilityQueryTicks;         // the clock ticks the last query took

unsigned int ReadClock();

VisibilityQuadTree::VisibilityQuadTree(int flags)
    : GameObject(flags)
{
    g_collisionQuadTree = this;
    liveNodeCount = 0;
    rootNode = NULL;
    for (int i = 0; i < 16; i++) {
        g_visibilityBoxVertices[i].color = 0x2000ffff;
        g_visibilityBoxVertices[i].specular = 0;
        g_visibilityBoxVertices[i].reserved = 0;
    }
}

VisibilityQuadTree::~VisibilityQuadTree()
{
    g_collisionQuadTree = NULL;
}

GameObject* VisibilityQuadTree::Setup(int parentArg, float x0, float z0, float x1, float z1, float minCell)
{
    GameObject::SetRenderContext((void*)parentArg);
    Reset();
    Init(x0, z0, x1, z1, minCell);
    return this;
}

QuadTreeNode* VisibilityQuadTree::CreateNode()
{
    return new(__FILE__, 79) VisibilityQuadTreeNode;
}

VisibilityQuadTreeNode::VisibilityQuadTreeNode()
{
}

int VisibilityQuadTree::Query(float x, float z, Camera* camera)
{
    if (stateFlags & 1)
        return 0;
    queryStamp++;
    g_pQuadTree = this;
    resultArray = NULL;
    stateFlags |= 1;
    VisibilityResultList list;
    list.head = NULL;
    if (rootNode) {
        ((VisibilityQuadTreeNode*)rootNode)->Traverse((int)((x - worldMinX - worldMinX) * quantScale),
                                                      (int)(z * quantScale), (QuadTreeResultLink*)&list, 0, 0, 0x4000, camera);
    }
    queryListHead = queryCursor = list.head;
    sortedCount = 0;
    itemCursor = NULL;
    stateFlags |= 1;
    return 1;
}

// One child of the walk: skipped when absent or outside the frustum, gathered whole when all 8
// box corners are inside and recursed into otherwise.
__forceinline QuadTreeResultLink* VisibilityQuadTreeNode::VisitChild(
    int i, int x, int z, QuadTreeResultLink* tail, int nodeX, int nodeZ, int midX, int midZ,
    int half, float centerX, float centerZ, float halfExtent, Camera* camera,
    VisibilityBoxVec* center, VisibilityBoxVec* extent, int* cornersInside)
{
    if (!children[i])
        return tail;
    center->y = children[i]->yCenter;
    extent->y = children[i]->yHalfExtent;
    center->x = (i & 2) ? centerX + halfExtent : centerX - halfExtent;
    center->z = (i & 1) ? centerZ + halfExtent : centerZ - halfExtent;
    if (!g_visibilityClipper->TestBox(camera, camera->screenMatrix[0].m[0], &center->x,
                                      &extent->x, NULL, cornersInside, NULL))
        return tail;
    int childX = (i & 2) ? midX : nodeX;
    int childZ = (i & 1) ? midZ : nodeZ;
    if (*cornersInside == 8)
        return children[i]->GatherNodesBackToFront(x, z, tail, childX, childZ, half);
    VisibilityQuadTreeNode* child = (VisibilityQuadTreeNode*)children[i];
    return child->Traverse(x, z, tail, childX, childZ, half, camera);
}

// Back-to-front walk: the quadrant containing the query point is visited last.
QuadTreeResultLink* VisibilityQuadTreeNode::Traverse(int x, int z, QuadTreeResultLink* tail,
                                                     int nodeX, int nodeZ, int size,
                                                     Camera* camera)
{
    int midX = nodeX + size;
    int midZ = nodeZ + size;
    float centerX = (float)midX * g_quadTreeInvScale;
    float centerZ = (float)midZ * g_quadTreeInvScale;
    size >>= 1;
    float halfExtent = (float)size * g_quadTreeInvScale;
    VisibilityBoxVec center;
    VisibilityBoxVec extent;
    int cornersInside;
    extent.x = halfExtent;
    extent.z = halfExtent;
    if (children) {
        if (x >= midX) {
            if (z >= midZ) {
                tail = VisitChild(0, x, z, tail, nodeX, nodeZ, midX, midZ, size, centerX, centerZ, halfExtent, camera, &center, &extent, &cornersInside);
                tail = VisitChild(1, x, z, tail, nodeX, nodeZ, midX, midZ, size, centerX, centerZ, halfExtent, camera, &center, &extent, &cornersInside);
                tail = VisitChild(2, x, z, tail, nodeX, nodeZ, midX, midZ, size, centerX, centerZ, halfExtent, camera, &center, &extent, &cornersInside);
                tail = VisitChild(3, x, z, tail, nodeX, nodeZ, midX, midZ, size, centerX, centerZ, halfExtent, camera, &center, &extent, &cornersInside);
            } else {
                tail = VisitChild(1, x, z, tail, nodeX, nodeZ, midX, midZ, size, centerX, centerZ, halfExtent, camera, &center, &extent, &cornersInside);
                tail = VisitChild(0, x, z, tail, nodeX, nodeZ, midX, midZ, size, centerX, centerZ, halfExtent, camera, &center, &extent, &cornersInside);
                tail = VisitChild(3, x, z, tail, nodeX, nodeZ, midX, midZ, size, centerX, centerZ, halfExtent, camera, &center, &extent, &cornersInside);
                tail = VisitChild(2, x, z, tail, nodeX, nodeZ, midX, midZ, size, centerX, centerZ, halfExtent, camera, &center, &extent, &cornersInside);
            }
        } else if (z >= midZ) {
            tail = VisitChild(2, x, z, tail, nodeX, nodeZ, midX, midZ, size, centerX, centerZ, halfExtent, camera, &center, &extent, &cornersInside);
            tail = VisitChild(3, x, z, tail, nodeX, nodeZ, midX, midZ, size, centerX, centerZ, halfExtent, camera, &center, &extent, &cornersInside);
            tail = VisitChild(0, x, z, tail, nodeX, nodeZ, midX, midZ, size, centerX, centerZ, halfExtent, camera, &center, &extent, &cornersInside);
            tail = VisitChild(1, x, z, tail, nodeX, nodeZ, midX, midZ, size, centerX, centerZ, halfExtent, camera, &center, &extent, &cornersInside);
        } else {
            tail = VisitChild(3, x, z, tail, nodeX, nodeZ, midX, midZ, size, centerX, centerZ, halfExtent, camera, &center, &extent, &cornersInside);
            tail = VisitChild(2, x, z, tail, nodeX, nodeZ, midX, midZ, size, centerX, centerZ, halfExtent, camera, &center, &extent, &cornersInside);
            tail = VisitChild(1, x, z, tail, nodeX, nodeZ, midX, midZ, size, centerX, centerZ, halfExtent, camera, &center, &extent, &cornersInside);
            tail = VisitChild(0, x, z, tail, nodeX, nodeZ, midX, midZ, size, centerX, centerZ, halfExtent, camera, &center, &extent, &cornersInside);
        }
    }
    if (itemList) {
        QuadTreeResultLink* cell = (QuadTreeResultLink*)g_pQuadTree->resultPool->Alloc();
        if (tail)
            tail->next = cell;
        cell->item = this;
        cell->next = NULL;
        return cell;
    }
    return tail;
}

// Builds the 16-vertex line strip that traces the box (bottom square, one vertical edge, top
// square, the remaining vertical edges) and draws it.
void VisibilityQuadTreeNode::DrawBox(RenderTarget* renderer, const float* center, const float* extent)
{
    VisibilityBoxVertex* strip = g_visibilityBoxVertices;
    float x0 = center[0] - extent[0];
    float x1 = center[0] + extent[0];
    float y0 = center[1] - extent[1];
    float y1 = extent[1] + center[1];
    float z0 = center[2] - extent[2];
    float z1 = extent[2] + center[2];
    strip[0].x = x0;  strip[0].y = y0;  strip[0].z = z0;
    strip[1].x = x1;  strip[1].y = y0;  strip[1].z = z0;
    strip[2].x = x1;  strip[2].y = y1;  strip[2].z = z0;
    strip[3].x = x0;  strip[3].y = y1;  strip[3].z = z0;
    strip[4].x = x0;  strip[4].y = y0;  strip[4].z = z0;
    strip[5].x = x0;  strip[5].y = y0;  strip[5].z = z1;
    strip[6].x = x1;  strip[6].y = y0;  strip[6].z = z1;
    strip[7].x = x1;  strip[7].y = y1;  strip[7].z = z1;
    strip[8].x = x0;  strip[8].y = y1;  strip[8].z = z1;
    strip[9].x = x0;  strip[9].y = y0;  strip[9].z = z1;
    strip[10].x = x1; strip[10].y = y0; strip[10].z = z1;
    strip[11].x = x1; strip[11].y = y0; strip[11].z = z0;
    strip[12].x = x1; strip[12].y = y1; strip[12].z = z0;
    strip[13].x = x1; strip[13].y = y1; strip[13].z = z1;
    strip[14].x = x0; strip[14].y = y1; strip[14].z = z1;
    strip[15].x = x0; strip[15].y = y1; strip[15].z = z0;
    renderer->DrawPrimitive(D3DPT_LINESTRIP, D3DFVF_LVERTEX, (int)strip, 16, 0);
}

// With the debug toggle on, draws the boxes of the nodes the camera sees.
int VisibilityQuadTree::Render3D()
{
    if (!g_visibilityDebugDraw)
        return 1;
    RenderTarget* view = View();
    Camera* cam = view->currentCamera;
    int x = (int)((cam->eyePosition.x - worldMinX - worldMinX) * quantScale);
    int z = (int)(cam->eyePosition.z * quantScale);
    View()->SetTextureStageState(0, D3DTSS_COLOROP, D3DTOP_DISABLE);
    View()->SetTextureStageState(0, D3DTSS_ALPHAOP, D3DTOP_DISABLE);
    if (rootNode)
        ((VisibilityQuadTreeNode*)rootNode)->DebugDraw(x, z, 0, 0, 0x4000, View()->currentCamera);
    return 1;
}

// One child of the debug walk: draws the child's box when it is at least partly visible and
// recurses unless it is completely inside.
__forceinline void VisibilityQuadTreeNode::DrawChild(
    int i, int x, int z, int nodeX, int nodeZ, int midX, int midZ, int half, float centerX,
    float centerZ, float halfExtent, Camera* camera, VisibilityBoxVec* center, VisibilityBoxVec* extent, int* cornersInside)
{
    if (!children[i])
        return;
    center->y = children[i]->yCenter;
    extent->y = children[i]->yHalfExtent;
    center->x = (i & 2) ? centerX + halfExtent : centerX - halfExtent;
    center->z = (i & 1) ? centerZ + halfExtent : centerZ - halfExtent;
    if (!g_visibilityClipper->TestBox(camera, camera->screenMatrix[0].m[0], &center->x,
                                      &extent->x, NULL, cornersInside, NULL))
        return;
    DrawBox(camera->Owner(), &center->x, &extent->x);
    if (*cornersInside != 8)
        ((VisibilityQuadTreeNode*)children[i])->DebugDraw(x, z, (i & 2) ? midX : nodeX,
                                                          (i & 1) ? midZ : nodeZ, half, camera);
}

// Same back-to-front walk as Traverse, drawing the box of every visible node.
void VisibilityQuadTreeNode::DebugDraw(int x, int z, int nodeX, int nodeZ, int size,
                                       Camera* camera)
{
    int midX = nodeX + size;
    int midZ = nodeZ + size;
    float centerX = (float)midX * g_quadTreeInvScale;
    float centerZ = (float)midZ * g_quadTreeInvScale;
    size >>= 1;
    float halfExtent = (float)size * g_quadTreeInvScale;
    VisibilityBoxVec center;
    VisibilityBoxVec extent;
    int cornersInside;
    extent.x = halfExtent;
    extent.z = halfExtent;
    if (!children)
        return;
    if (x >= midX) {
        if (z >= midZ) {
            DrawChild(0, x, z, nodeX, nodeZ, midX, midZ, size, centerX, centerZ, halfExtent, camera, &center, &extent, &cornersInside);
            DrawChild(1, x, z, nodeX, nodeZ, midX, midZ, size, centerX, centerZ, halfExtent, camera, &center, &extent, &cornersInside);
            DrawChild(2, x, z, nodeX, nodeZ, midX, midZ, size, centerX, centerZ, halfExtent, camera, &center, &extent, &cornersInside);
            DrawChild(3, x, z, nodeX, nodeZ, midX, midZ, size, centerX, centerZ, halfExtent, camera, &center, &extent, &cornersInside);
        } else {
            DrawChild(1, x, z, nodeX, nodeZ, midX, midZ, size, centerX, centerZ, halfExtent, camera, &center, &extent, &cornersInside);
            DrawChild(0, x, z, nodeX, nodeZ, midX, midZ, size, centerX, centerZ, halfExtent, camera, &center, &extent, &cornersInside);
            DrawChild(3, x, z, nodeX, nodeZ, midX, midZ, size, centerX, centerZ, halfExtent, camera, &center, &extent, &cornersInside);
            DrawChild(2, x, z, nodeX, nodeZ, midX, midZ, size, centerX, centerZ, halfExtent, camera, &center, &extent, &cornersInside);
        }
    } else if (z >= midZ) {
        DrawChild(2, x, z, nodeX, nodeZ, midX, midZ, size, centerX, centerZ, halfExtent, camera, &center, &extent, &cornersInside);
        DrawChild(3, x, z, nodeX, nodeZ, midX, midZ, size, centerX, centerZ, halfExtent, camera, &center, &extent, &cornersInside);
        DrawChild(0, x, z, nodeX, nodeZ, midX, midZ, size, centerX, centerZ, halfExtent, camera, &center, &extent, &cornersInside);
        DrawChild(1, x, z, nodeX, nodeZ, midX, midZ, size, centerX, centerZ, halfExtent, camera, &center, &extent, &cornersInside);
    } else {
        DrawChild(3, x, z, nodeX, nodeZ, midX, midZ, size, centerX, centerZ, halfExtent, camera, &center, &extent, &cornersInside);
        DrawChild(2, x, z, nodeX, nodeZ, midX, midZ, size, centerX, centerZ, halfExtent, camera, &center, &extent, &cornersInside);
        DrawChild(1, x, z, nodeX, nodeZ, midX, midZ, size, centerX, centerZ, halfExtent, camera, &center, &extent, &cornersInside);
        DrawChild(0, x, z, nodeX, nodeZ, midX, midZ, size, centerX, centerZ, halfExtent, camera, &center, &extent, &cornersInside);
    }
}

// F10 toggles the box drawing; F11 freezes the camera the query uses, or
// frees it.
int VisibilityQuadTree::OnControlPress(ControlEvent* a, InputButtonState* b)
{
    if (TestInputEvent(DIK_F10, 0, a, kModifierDebug)) {
        g_visibilityDebugDraw = 1 - g_visibilityDebugDraw;
        return 1;
    }
    if (TestInputEvent(DIK_F11, 0, a, kModifierDebug)) {
        g_visibilityFreeze = 1 - g_visibilityFreeze;
        if (g_visibilityFreeze)
            memcpy(&g_frozenCamera, View()->currentCamera, sizeof(g_frozenCamera));
        return 1;
    }
    return 0;
}

// Runs the frame's query from the camera, or the frozen one, and shows the
// tree's memory and the query's time on the debug overlay.
int VisibilityQuadTree::PrepareGeometry()
{
    unsigned int start = ReadClock();
    Camera* cam;
    if (g_visibilityFreeze)
        cam = &g_frozenCamera;
    else
        cam = View()->currentCamera;
    Query(cam->eyePosition.x, cam->eyePosition.z, cam);
    g_visibilityQueryTicks = ReadClock() - start;
    if (g_TrackGame->debugOverlay) {
        if (statsId < 0) {
            DebugOverlay* log = g_TrackGame->debugOverlay;
            int line = log->nextPage++;
            statsId = line;
        }
        g_visibilityTickStat.Record(g_visibilityQueryTicks);
        g_TrackGame->debugOverlay->Title(statsId, "QuadTree");
        g_TrackGame->debugOverlay->Print(statsId, "Memory %d", g_MemTagStack->GetBytes("QuadTree"));
        g_TrackGame->debugOverlay->Print(statsId, "PrepareGeometry %d %d", g_visibilityQueryTicks,
                g_visibilityTickStat.Peak());
    }
    return 1;
}

// Ends the frame's query.
int VisibilityQuadTree::RenderPost3D()
{
    EndQuery();
    return 1;
}

// The second empty file static (see the first).
static UnknownVisibilityStatic s_visibilityUnknownStatic1;

// ==============================================================================================
// VisibilityClipper: the frustum tests and projections. None of them reads
// the object.
// ==============================================================================================

// Rotates `count` vectors by the upper 3x3 of the matrix (row vectors:
// x' = x*m[0][0] + y*m[1][0] + z*m[2][0]); the translation row is not applied.
//! codegen: each sum accumulated term by term -> VISIBILITYQUADTREE.md#visibilityclippertransformvectors
void VisibilityClipper::TransformVectors(const VisibilityBoxVec* src, VisibilityBoxVec* dst,
                                         const VisibilityMatrix* m, int count)
{
    for (int i = 0; i < count; i++) {
        VisibilityBoxVec v = src[i];
        float t = v.x * m->m[0][0];
        t += v.z * m->m[2][0];
        t += v.y * m->m[1][0];
        dst[i].x = t;
        t = v.x * m->m[0][1];
        t += v.z * m->m[2][1];
        t += v.y * m->m[1][1];
        dst[i].y = t;
        t = v.x * m->m[0][2];
        t += v.z * m->m[2][2];
        t += v.y * m->m[1][2];
        dst[i].z = t;
    }
}

// Compares a dot product with a threshold from the camera's field of view:
// returns 0 when a.b > (fieldOfView - 10) * 0.00461538.
int VisibilityClipper::TestDot(const Camera* camera, const VisibilityBoxVec* a,
                               const VisibilityBoxVec* b)
{
    float dot = a->y * b->y;
    dot += a->x * b->x;
    dot += a->z * b->z;
    if (dot > (camera->fieldOfView - 10.0f) * 0.00461538f)
        return 0;
    return 1;
}

// Projects `count` vertices as ProjectPoint does: the viewport-scaled
// projections go to `out`, the outcodes to `codes` when it is given.
//! codegen: the vertex cursor copied, the x sum parenthesised, a second matrix name -> VISIBILITYQUADTREE.md#visibilityclipperprojectvertices
void VisibilityClipper::ProjectVertices(const Camera* camera, const VisibilityMatrix* m,
                                        int count, const VisibilityVertex* v,
                                        VisibilityBoxVec* out, int* codes)
{
    const VisibilityMatrix* matrix = m;
    for (int i = 0; i < count; i++) {
        const VisibilityVertex* vertex = v;
        VisibilityClipPoint clip;
        int code = 0;
        clip.w = vertex->x * m->m[0][3];
        clip.w += vertex->y * m->m[1][3];
        clip.w += vertex->z * m->m[2][3];
        clip.w += m->m[3][3];
        float inv = 1.0f / clip.w;
        clip.x = vertex->y * m->m[1][0] + (vertex->z * m->m[2][0] + vertex->x * m->m[0][0]);
        clip.x += m->m[3][0];
        if (clip.x < 0.0)
            code = 1;
        else if (clip.w - clip.x < 0.0)
            code = 2;
        clip.y = vertex->z * m->m[2][1];
        clip.y += vertex->y * m->m[1][1];
        clip.y += vertex->x * matrix->m[0][1];
        clip.y += m->m[3][1];
        if (clip.y < 0.0)
            code |= 4;
        else if (clip.w - clip.y < 0.0)
            code |= 8;
        clip.z = vertex->y * m->m[1][2];
        clip.z += vertex->x * matrix->m[0][2];
        clip.z += vertex->z * m->m[2][2];
        clip.z += m->m[3][2];
        if (clip.z < 0.0)
            code |= 0x10;
        else if (clip.w - clip.z < 0.0)
            code |= 0x20;
        out->x = camera->viewport[2] * clip.x * inv;
        out->y = camera->viewport[3] * clip.y * inv;
        out->z = camera->viewport[3] * clip.z * inv;
        if (codes)
            *codes++ = code;
        v++;
        out++;
    }
}

// Projects a point with the matrix, writes the outcode (x: 1 / 2 for x' < 0 /
// x' > w, y: 4 / 8, z: 0x10 / 0x20) and, when `screen` is given, the
// coordinates scaled by the camera's viewport size (converted as unsigned
// values). Returns 1 when the point is inside.
int VisibilityClipper::ProjectPoint(const Camera* camera, const VisibilityMatrix* m,
                                    const VisibilityBoxVec* p, VisibilityBoxVec* screen,
                                    unsigned int* outCode)
{
    unsigned int code = 0;
    VisibilityClipPoint c;
    c.w = p->z * m->m[2][3];
    c.w += p->y * m->m[1][3];
    c.w += p->x * m->m[0][3];
    c.w += m->m[3][3];
    c.x = p->z * m->m[2][0];
    c.x += p->y * m->m[1][0];
    c.x += p->x * m->m[0][0];
    c.x += m->m[3][0];
    if (c.x < 0.0)
        code = 1;
    else if (c.w - c.x < 0.0)
        code = 2;
    c.y = p->z * m->m[2][1];
    c.y += p->y * m->m[1][1];
    c.y += p->x * m->m[0][1];
    c.y += m->m[3][1];
    if (c.y < 0.0)
        code |= 4;
    else if (c.w - c.y < 0.0)
        code |= 8;
    c.z = p->z * m->m[2][2];
    c.z += p->y * m->m[1][2];
    c.z += p->x * m->m[0][2];
    c.z += m->m[3][2];
    if (c.z < 0.0)
        code |= 0x10;
    else if (c.w - c.z < 0.0)
        code |= 0x20;
    if (screen) {
        float inv = 1.0f / c.w;
        screen->x = camera->viewport[2] * inv * c.x;
        screen->y = camera->viewport[3] * inv * c.y;
        screen->z = camera->viewport[3] * inv * c.z;
    }
    if (outCode)
        *outCode = code;
    return code == 0;
}

// Gathers four of the points by index into a quadrilateral and culls it with
// CullPolygon.
int VisibilityClipper::CullQuad(const Camera* camera, const VisibilityBoxVec* points,
                                int i0, int i1, int i2, int i3)
{
    VisibilityCullPoint quad[4];
    quad[0].x = points[i0].x;
    quad[0].y = points[i0].y;
    quad[0].z = points[i0].z;
    quad[1].x = points[i1].x;
    quad[1].y = points[i1].y;
    quad[1].z = points[i1].z;
    quad[2].x = points[i2].x;
    quad[2].y = points[i2].y;
    quad[2].z = points[i2].z;
    quad[3].x = points[i3].x;
    quad[3].y = points[i3].y;
    quad[3].z = points[i3].z;
    return CullPolygon(camera, quad, 4);
}

// The eight clip-space box corners. TestBox writes them and then turns the
// first two floats of each into screen coordinates in place; nothing else
// touches them.
static VisibilityClipPoint s_boxCorners[8];


// Box (center +- extent) against the frustum of `matrix`
// (row-major 4x4, row vector times matrix). Returns 0 when all eight corners
// are outside one plane (the rectangle, when given, is cleared). With
// neither `screenRect` nor `cornersInside`, a centre or any corner inside
// accepts at once. Otherwise `screenRect` receives the clamped screen
// bounds {left, top, right, bottom} and `cornersInside` the number of
// corners inside the frustum. The last argument is unused.
//! nonmatching -> VISIBILITYQUADTREE.md#visibilityclippertestbox
int VisibilityClipper::TestBox(Camera* camera, const float* matrix, const float* center,
                               const float* extent, int* screenRect, int* cornersInside, int* unused)
{
    const float* m = matrix;
    unsigned int code = 0;
    int inside = 0;
    int i;
    if (!screenRect && !cornersInside) {
        // Trivial accept when the centre is inside.
        float w = m[11] * center[2] + m[3] * center[0] + m[7] * center[1] + m[15];
        float x = m[8] * center[2] + m[4] * center[1] + m[0] * center[0] + m[12];
        if (x < 0.0)
            code = 1;
        else if (w - x < 0.0)
            code = 2;
        float y = m[9] * center[2] + m[1] * center[0] + m[5] * center[1] + m[13];
        if (y < 0.0)
            code |= 4;
        else if (w - y < 0.0)
            code |= 8;
        float z = m[10] * center[2] + m[2] * center[0] + m[6] * center[1] + m[14];
        if (z < 0.0)
            code |= 0x10;
        else if (w - z < 0.0)
            code |= 0x20;
        if (code == 0)
            return 1;
    }

    // Per-axis products of the low and high box faces with the matrix rows
    // (pxK[low/high] for column K). Separate arrays, not one: one array adds
    // the corner sums up in another order, which rounds differently.
    float lowX = center[0] - extent[0];
    float lowY = center[1] - extent[1];
    float lowZ = center[2] - extent[2];
    float highX = center[0] + extent[0];
    float highY = center[1] + extent[1];
    float highZ = center[2] + extent[2];
    float px0[2], px1[2], px2[2], px3[2];
    float py0[2], py1[2], py2[2], py3[2];
    float pz0[2], pz1[2], pz2[2], pz3[2];
    px0[0] = lowX * m[0];
    px1[0] = lowX * m[1];
    px2[0] = lowX * m[2];
    px3[0] = lowX * m[3];
    px0[1] = highX * m[0];
    px1[1] = highX * m[1];
    px2[1] = highX * m[2];
    px3[1] = highX * m[3];
    py0[0] = lowY * m[4];
    py1[0] = lowY * m[5];
    py2[0] = lowY * m[6];
    py3[0] = lowY * m[7];
    py0[1] = highY * m[4];
    py1[1] = highY * m[5];
    py2[1] = highY * m[6];
    py3[1] = highY * m[7];
    pz0[0] = lowZ * m[8];
    pz1[0] = lowZ * m[9];
    pz2[0] = lowZ * m[10];
    pz3[0] = lowZ * m[11];
    pz0[1] = highZ * m[8];
    pz1[1] = highZ * m[9];
    pz2[1] = highZ * m[10];
    pz3[1] = highZ * m[11];

    unsigned int common = 0xffffffff;
    for (i = 0; i < 8; i++) {
        int a = i & 1;
        int b = (i >> 1) & 1;
        int c = i >> 2;
        // Outcode against 0 <= x, y, z <= w: x 1/2, y 4/8, z 0x10/0x20 (below /
        // above), y first.
        code = 0;
        s_boxCorners[i].w = px3[a] + py3[b] + pz3[c] + m[15];
        s_boxCorners[i].x = px0[a] + py0[b] + pz0[c] + m[12];
        s_boxCorners[i].y = px1[a] + py1[b] + pz1[c] + m[13];
        s_boxCorners[i].z = px2[a] + py2[b] + pz2[c] + m[14];
        if (s_boxCorners[i].y < 0.0)
            code = 4;
        else if (s_boxCorners[i].w - s_boxCorners[i].y < 0.0)
            code = 8;
        if (s_boxCorners[i].x < 0.0)
            code |= 1;
        else if (s_boxCorners[i].w - s_boxCorners[i].x < 0.0)
            code |= 2;
        if (s_boxCorners[i].z < 0.0)
            code |= 0x10;
        else if (s_boxCorners[i].w - s_boxCorners[i].z < 0.0)
            code |= 0x20;
        if (code == 0) {
            if (!screenRect && !cornersInside)
                return 1;
            inside++;
        }
        common &= code;
    }

    if (common) {
        if (screenRect) {
            screenRect[0] = 0;
            screenRect[2] = 0;
            screenRect[1] = 0;
            screenRect[3] = 0;
        }
        return 0;
    }

    if (screenRect) {
        VisibilityClipPoint* corner = &s_boxCorners[0];
        float inverse = 1.0f / corner->w;
        corner->x = (float)camera->viewport[2] * inverse * corner->x;
        corner->y = (float)camera->viewport[3] * inverse * corner->y;
        FloatToIntFistp(corner->x, &screenRect[0]);
        FloatToIntFistp(corner->y, &screenRect[1]);
        screenRect[3] = screenRect[1];
        screenRect[2] = screenRect[0];
        for (i = 1; i < 8; i++) {
            corner = &s_boxCorners[i];
            inverse = 1.0f / corner->w;
            corner->x = corner->x * ((float)camera->viewport[2] * inverse);
            corner->y = ((float)camera->viewport[3] * corner->y) * inverse;
            if ((float)screenRect[0] > corner->x)
                FloatToIntFistp(corner->x, &screenRect[0]);
            else if ((float)screenRect[2] < corner->x)
                FloatToIntFistp(corner->x, &screenRect[2]);
            if ((float)screenRect[1] > corner->y)
                FloatToIntFistp(corner->y, &screenRect[1]);
            else if ((float)screenRect[3] < corner->y)
                FloatToIntFistp(corner->y, &screenRect[3]);
        }
        // Clamp to the viewport (signed compares) and offset by its origin.
        screenRect[0] = screenRect[0] > 0 ? screenRect[0] : 0;
        screenRect[2] = screenRect[2] < (int)camera->viewport[2] ? screenRect[2] : (int)camera->viewport[2];
        screenRect[1] = screenRect[1] > 0 ? screenRect[1] : 0;
        screenRect[3] = screenRect[3] < (int)camera->viewport[3] ? screenRect[3] : (int)camera->viewport[3];
        screenRect[0] += (int)camera->viewport[0];
        screenRect[2] += (int)camera->viewport[0];
        screenRect[1] += (int)camera->viewport[1];
        screenRect[3] += (int)camera->viewport[1];
    }
    if (cornersInside)
        *cornersInside = inside;
    return 1;
}

// View-space polygon cull. Returns 0 when every point lies nearer than the
// camera's near plane, or when the points' outcodes (|y| against z times the
// height-to-width ratio, |x| against z) share a bit, so the polygon is
// entirely outside one side of the frustum; the second test is skipped when
// the field of view is above 90 degrees.
int VisibilityClipper::CullPolygon(const Camera* camera, VisibilityCullPoint* points,
                                   int count)
{
    int i;
    int allBehind = 1;
    for (i = 0; i < count; i++) {
        if (points[i].z < camera->nearPlane && allBehind)
            allBehind = 1;
        else
            allBehind = 0;
    }
    if (allBehind)
        return 0;
    if (camera->fieldOfView <= 90.0) {
        for (i = 0; i < count; i++) {
            unsigned int code = 0;
            float slope = points[i].z * camera->heightWidthRatio;
            if (slope < points[i].y)
                code = 4;
            else if (-slope > points[i].y)
                code = 8;
            if (points[i].x > points[i].z)
                code |= 2;
            else if (-points[i].z > points[i].x)
                code |= 1;
            points[i].code = code;
        }
        unsigned int common = 0xffffffff;
        for (i = 0; i < count; i++)
            common &= points[i].code;
        if (common)
            return 0;
    }
    return 1;
}

// Sphere against the view frustum. The camera supplies the depth axis (the
// view matrix's z column), the near and far planes and the side-plane scale
// (`side`: column 0 of screenMatrix[1]); `m` gives x', y' and w. Returns 0
// when the sphere is outside; `fullyInside`, when given, receives 1 only if
// the sphere crosses no plane.
//! codegen: side taken before the depth is computed -> VISIBILITYQUADTREE.md#visibilityclippersphereinfrustum
int VisibilityClipper::SphereInFrustum(const Camera* camera, const VisibilityMatrix* m,
                                       const VisibilityBoxVec* center, float radius,
                                       int* fullyInside)
{
    int crosses = 0;
    float depth, nearDepth, spread, xHigh, xLow, yHigh, yLow;
    VisibilityClipPoint c;
    const float* side = camera->screenMatrix[1].m[0];
    depth = center->y * camera->viewMatrix.m[1][2];
    depth += center->z * camera->viewMatrix.m[2][2];
    depth += center->x * camera->viewMatrix.m[0][2];
    depth += camera->viewMatrix.m[3][2];
    nearDepth = depth - radius;
    if (nearDepth > camera->farPlane || depth + radius < camera->nearPlane) {
        if (fullyInside)
            *fullyInside = 0;
        return 0;
    }
    if (depth + radius > camera->farPlane || nearDepth < camera->nearPlane)
        crosses = 1;
    spread = (side[4] + side[0]) * radius;
    spread += depth * side[8];
    spread += side[12];
    c.w = center->y * m->m[1][3];
    c.w += center->z * m->m[2][3];
    c.w += center->x * m->m[0][3];
    c.w += m->m[3][3];
    c.x = center->y * m->m[1][0];
    c.x += center->z * m->m[2][0];
    c.x += center->x * m->m[0][0];
    c.x += m->m[3][0];
    xHigh = c.x + spread;
    if (xHigh < 0.0f || (xLow = c.x - spread) > c.w) {
        if (fullyInside)
            *fullyInside = 0;
        return 0;
    }
    c.y = center->y * m->m[1][1];
    c.y += center->z * m->m[2][1];
    c.y += center->x * m->m[0][1];
    c.y += m->m[3][1];
    yHigh = c.y + spread;
    if (yHigh < 0.0f || (yLow = c.y - spread) > c.w) {
        if (fullyInside)
            *fullyInside = 0;
        return 0;
    }
    if (!fullyInside)
        return 1;
    if (!crosses && !(xLow < 0.0f) && !(xHigh > c.w) && !(yLow < 0.0f) && !(yHigh > c.w))
        *fullyInside = 1;
    else
        *fullyInside = 0;
    return 1;
}
