// SoultreeQuadTreeRenderer.cpp
//
// The quadtree renderer: puts the models in the quadtree and takes them out,
// marks the visible ones each frame and shows the counts on the debug overlay.
#include "TrackGameGlobal.h"
#include "TrackGame.h"
#include "ControlInterface.h"
#include "SoultreeQuadTreeRenderer.h"

#ifdef SOULTREE_OBJECT_H
#error "SoultreeQuadTreeRenderer.cpp declares its own polymorphic SoultreeObject view"
#endif
#include "CollisionObject.h"   // QuadTreeObject

// SoultreeObject as the renderer sees it: its real name and bases, so that
// dynamic_cast finds it, and only the members the renderer uses. SoultreeObject.h
// declares the same class for the physics; never include both.
class SoultreeObject : public QuadTreeObject, public GameObject {
public:
    char pad_0x38[0x14c - 0x38];
    int hidden;                       // PrepareGeometry skips hidden models
    char pad_0x150[0x18c - 0x150];
    int subtreeDirty;                 // the node moved; Tick re-files it
    int drawsItself;                  // 0 while the node is in the quadtree
    int inQuadtree;                   // set by InsertNodesInQuadtree
    int quadtreeCell;                 // quadtree cell code
    void UpdateQuadtreeCell();
    void RemoveFromQuadtree();                 // releases the inQuadtree entry
};

struct Vector3;

// D3DIMSoultreeObject as the renderer sees it.
class D3DIMSoultreeObject : public SoultreeObject {
public:
    char pad_0x19c[0x28c - 0x19c];
    int lodTable;                     // D3DIMSoulTree.h's SoultreeLod*; only models with one go in the quadtree
    char pad_0x290[0x2d4 - 0x290];
    int visible;                      // set by PrepareGeometry before it picks the level of detail
    void TransformVertexGroups(int lod);
    void SelectLod(Vector3* center, Vector3* extents);  // null bounds pick the node's own
};

// The walks go over the object tree with gameobj.cpp's iterator, from the debug
// allocator.
#include "GameObjectIterator.h"

// Game::debugOverlay prints the counts; Game::testKey turns the debug keys on.
#include "DebugOverlay.h"

#include "core/DebugAlloc.h"
#include "Quadtree.h"

#include "TypeRegistry.h"   // g_TypeRegistry
#include "InputModifier.h"
#include "DIKeyCodes.h"

extern QuadTree* g_collisionQuadTree;
extern SoultreeObject** g_soultreeNodes;     // every node, as RegisterNode lists them
extern int g_soultreeNodeCount;


SoultreeQuadTreeRenderer::SoultreeQuadTreeRenderer(int flags)
    : GraphicsTest(flags)
{
    sceneObjectCount = 0;
    statsId = -1;
    field_0x40 = 0;
    nodeTypeId = g_TypeRegistry->FindTypeId("SoultreeObject");
}

SoultreeQuadTreeRenderer::~SoultreeQuadTreeRenderer()
{
    RemoveNodesFromQuadtree();
}

// Shows the model counts on the debug overlay.
int SoultreeQuadTreeRenderer::Render3D()
{
    DebugOverlay* log = g_TrackGame->debugOverlay;
    if (log) {
        if (statsId < 0) {
            int line = log->nextPage++;
            statsId = line;
        }
        g_TrackGame->debugOverlay->Title(statsId, "SoultreeQuadTreeRenderer");
        g_TrackGame->debugOverlay->Print(statsId, "Total Objects in scene : %i\n", sceneObjectCount);
        g_TrackGame->debugOverlay->Print(statsId, "Objects Visible        : %i\n", visibleCount);
        g_TrackGame->debugOverlay->Print(statsId, "Objects in list        : %i\n", g_soultreeNodeCount);
    }
    return GraphicsTest::Render3D();
}

// Marks each model the quadtree query returns as visible, unless it is hidden,
// picks its level of detail and counts it.
int SoultreeQuadTreeRenderer::PrepareGeometry()
{
    g_collisionQuadTree->RestartQuery();
    visibleCount = 0;
    while (QuadTreeObject* obj = g_collisionQuadTree->NextObject()) {
        if (obj->objectTypeId == nodeTypeId) {
            D3DIMSoultreeObject* node = (D3DIMSoultreeObject*)obj;
            if (node->hidden == 0) {
                node->visible = 1;
                node->SelectLod(NULL, NULL);
                visibleCount++;
            }
        }
    }
    return GraphicsTest::PrepareGeometry();
}

// Re-files the models that moved in the quadtree.
int SoultreeQuadTreeRenderer::Tick(float dt)
{
    for (int i = 0; i < g_soultreeNodeCount; i++) {
        SoultreeObject* node = g_soultreeNodes[i];
        if (node->subtreeDirty && node->inQuadtree)
            node->UpdateQuadtreeCell();
    }
    return GraphicsTest::Tick(dt);
}

// Puts every model in the object tree that has levels of detail in the quadtree;
// from then on the renderer draws them.
void SoultreeQuadTreeRenderer::InsertNodesInQuadtree()
{
    GameObject* root = this;
    while (root->parent)
        root = root->parent;
    GameObjectIterator* it = new(__FILE__, 99) GameObjectIterator(root, 1, "");
    while (GameObject* obj = it->Next()) {
        D3DIMSoultreeObject* node = dynamic_cast<D3DIMSoultreeObject*>(obj);
        if (node && node->lodTable) {
            sceneObjectCount++;
            node->drawsItself = 0;
            node->subtreeDirty = 1;
            node->inQuadtree = 1;
            node->UpdateQuadtreeCell();
            node->TransformVertexGroups(-1);
        }
    }
    delete it;
}

// Takes every node out of the quadtree; the nodes draw themselves again.
void SoultreeQuadTreeRenderer::RemoveNodesFromQuadtree()
{
    GameObject* root = this;
    while (root->parent)
        root = root->parent;
    GameObjectIterator* it = new(__FILE__, 127) GameObjectIterator(root, 1, "");
    while (GameObject* obj = it->Next()) {
        SoultreeObject* node = dynamic_cast<SoultreeObject*>(obj);
        if (node) {
            node->RemoveFromQuadtree();
            node->drawsItself = 1;
        }
    }
    sceneObjectCount = 0;
    delete it;
}

// With the debug keys on, the X key puts the models in the quadtree or, when
// some are in, takes them out.
int SoultreeQuadTreeRenderer::OnControlPress(ControlEvent* event, InputButtonState* entry)
{
    if (g_TrackGame->testKey && TestInputEvent(DIK_X, 0, event, kModifierDebug)) {
        if (!sceneObjectCount)
            InsertNodesInQuadtree();
        else
            RemoveNodesFromQuadtree();
    }
    return GraphicsTest::OnControlPress(event, entry);
}

// Passes the context on to GameObject.
//! retail-quirk: an override that only passes on to GameObject -> SOULTREEQUADTREERENDERER.md#setrendercontext
GameObject* SoultreeQuadTreeRenderer::SetRenderContext(void* context)
{
    return GameObject::SetRenderContext(context);
}
