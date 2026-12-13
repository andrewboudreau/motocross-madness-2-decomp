// SoultreeQuadTreeRenderer.h
//
// Draws the scene's models through the collision quadtree. Once the models are
// in the quadtree (the quarry event's loader puts them there), each frame the
// renderer marks the ones the quadtree finds visible, picks their level of detail
// and re-files the ones that moved. With the debug keys on, the X key takes the
// models out of the quadtree, so they draw themselves, or puts them back.
#ifndef SOULTREE_QUAD_TREE_RENDERER_H
#define SOULTREE_QUAD_TREE_RENDERER_H

#include "GraphicsTest.h"

class SoultreeQuadTreeRenderer : public GraphicsTest {
public:
    explicit SoultreeQuadTreeRenderer(int flags);
    virtual ~SoultreeQuadTreeRenderer();
    virtual GameObject* SetRenderContext(RenderTarget* context);
    virtual int Tick(float dt);
    virtual int PrepareGeometry();
    virtual int Render3D();
    virtual int OnControlPress(ControlEvent* event, InputButtonState* entry);

    void InsertNodesInQuadtree();    // puts the models in the quadtree
    void RemoveNodesFromQuadtree();    // takes them out again

    int sceneObjectCount;            // models in the quadtree ("Total Objects in scene")
    int statsId;                      // the renderer's debug overlay page; -1 until Render3D takes one
    int visibleCount;                 // models PrepareGeometry marked visible ("Objects Visible")
    int field_0x40;                   // zeroed by the constructor
    char nodeTypeId;                  // the type registry's id for SoultreeObject
};

typedef char renderer_assert_offset[(sizeof(SoultreeQuadTreeRenderer) >= 0x45) ? 1 : -1];

#endif
