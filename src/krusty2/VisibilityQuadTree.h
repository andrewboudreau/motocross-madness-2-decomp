// VisibilityQuadTree.h
//
// The scene's object tree: a QuadTree that is also a GameObject. Each frame it
// walks its nodes from the camera, back to front, and gathers the ones inside
// the view frustum; the collision queries search it too. With the debug toggle
// on it draws the visible nodes' boxes. VisibilityClipper holds the frustum
// tests and projections the walk and other units use.
#ifndef VISIBILITY_QUAD_TREE_H
#define VISIBILITY_QUAD_TREE_H

#include "Quadtree.h"
#include "core/GameObject.h"

// The render context (GameObject's, which Setup sets) is the RenderTarget the
// tree draws through. Its current camera is the one the walks and the clipper
// take: the eye position starts the query, and the clipper reads the
// matrices, the viewport, the field of view and the near and far planes.
class Camera;
class RenderTarget;

struct VisibilityResultList {
    QuadTreeResultLink* head;
    QuadTreeResultLink* item;  // overlays QuadTreeResultLink::item: Query passes the list as a link; never accessed
};

// The query timer uses the same 12-byte peak holder as Game's profile page.
#include "PeakHold.h"
#include "DebugOverlay.h"

#include "core/MemTag.h"

struct VisibilityBoxVec;
struct VisibilityMatrix {
    float m[4][4];
};
// A clip-space point of the projections; the last four floats are never used.
struct VisibilityClipPoint {
    float x, y, z, w;
    //! codegen: four unused floats, as the projections reserve 32 bytes a point -> VISIBILITYQUADTREE.md#visibilityclippoint
    float field_0x10[4];
};
// View-space point of CullPolygon: position and its outcode.
struct VisibilityCullPoint {
    float x, y, z;
    unsigned int code;
};
// A vertex as ProjectVertices reads it: 32 bytes, the position first.
struct VisibilityVertex {
    float x, y, z;
    char field_0x0c[0x14];
};

#include "VisibilityClipper.h"

struct VisibilityBoxVec {
    float x, y, z;
};

class VisibilityQuadTreeNode : public QuadTreeNode {
public:
    VisibilityQuadTreeNode();

    // The frustum walk over the four children, the farthest quadrant first.
    // Takes the query cell (x, z) in tree units, the tail link of the result
    // list (the new cell is stored through it), the node's origin and size and
    // the camera; returns the new tail. Not virtual: a child that is
    // completely inside the frustum is gathered whole through QuadTreeNode's
    // GatherNodesBackToFront instead.
    QuadTreeResultLink* Traverse(int x, int z, QuadTreeResultLink* tail, int nodeX, int nodeZ,
                                 int size, Camera* camera);

    __forceinline QuadTreeResultLink* VisitChild(int i, int x, int z, QuadTreeResultLink* tail,
                                                 int nodeX, int nodeZ, int midX, int midZ, int half,
                                                 float centerX, float centerZ, float halfExtent,
                                                 Camera* camera,
                                                 VisibilityBoxVec* center, VisibilityBoxVec* extent, int* cornersInside);

    // The same walk as a debug draw, with no result list.
    void DebugDraw(int x, int z, int nodeX, int nodeZ, int size, Camera* camera);

    __forceinline void DrawChild(int i, int x, int z, int nodeX, int nodeZ, int midX, int midZ,
                                 int half, float centerX, float centerZ, float halfExtent,
                                 Camera* camera, VisibilityBoxVec* center,
                                 VisibilityBoxVec* extent, int* cornersInside);

    // Draws a node's box (centre and half extents) through the camera's render
    // target, as a line strip of sixteen vertices.
    void DrawBox(RenderTarget* renderer, const float* center, const float* extent);
    // No declared destructor: the implicit one only runs QuadTreeNode's.
};

class VisibilityQuadTree : public QuadTree, public GameObject {
public:
    explicit VisibilityQuadTree(int flags);
    virtual ~VisibilityQuadTree();
    virtual QuadTreeNode* CreateNode();   // node factory

    // Takes the render context, then clears the tree and sets it up over x0..x1
    // and z0..z1.
    GameObject* Setup(int parentArg, float x0, float z0, float x1, float z1, float minCell);

    // Starts a visibility query from the camera's ground position (x, z) with
    // the camera's frustum.
    int Query(float x, float z, Camera* camera);

    RenderTarget* View() const { return (RenderTarget*)renderContext; }

    virtual int PrepareGeometry();            // the frame's query
    virtual int Render3D();    // the debug boxes
    virtual int RenderPost3D();               // ends the query
    virtual int OnControlPress(ControlEvent* a, InputButtonState* b);            // the debug keys
};

// The debug box strip DrawBox fills and draws, in the D3DLVERTEX layout; the
// constructor sets every vertex's colour, so the lines come out 0x2000ffff.
struct VisibilityBoxVertex {
    float x, y, z;
    int reserved;
    int color;
    int specular;
    float tu, tv;
};
extern VisibilityBoxVertex g_visibilityBoxVertices[16];

#endif
