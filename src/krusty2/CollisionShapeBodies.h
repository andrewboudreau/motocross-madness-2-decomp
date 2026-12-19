// CollisionShapeBodies.h
//
// The shape payloads behind CollisionObject::shape: a hull, a model of hulls
// and a static mesh, and the box that roots a hull's triangle tree.
// CollisionShapeTests.h adds the tests that read them.
#ifndef COLLISION_SHAPE_BODIES_H
#define COLLISION_SHAPE_BODIES_H

#include "CollisionTypes.h"
#include "Matrix4.h"

// The box of a tree node: its centre and half extents. A hull's triangle tree
// starts with one.
struct CollisionBoxBounds {
    int volume;  // BoxTreeNode volume (a float there)
    CollisionVec3 center;
    CollisionVec3 halfExtents;
    void* child[2];                // the two child nodes
};

// A hull (kShapeHull) as the shape tests see it; CollisionHullShape names part
// of the same payload. The tests take worldTransform as the hull's frame, and
// bodyTransform and prevBodyTransform as its motion. swept selects the swept
// tests.
struct CollisionHullBody {
    int swept;                // nonzero: use the swept/matrix-history test
    void* sceneNode;              // scene node; the tests read its world position
    Matrix4 motionTransform;  // SetTransform: CollisionRelativeTransform of the new and previous body matrices; DrawTreeMotion draws with it
    Matrix4 worldTransform;  // SetTransform: localTransform times the body transform; the frame of every hull test
    Matrix4 localTransform;  // the hull in its body's frame
    Matrix4 bodyTransform;  // the matrix SetTransform was given last; the swept tests' current frame
    Matrix4 prevBodyTransform;  // the bodyTransform before it
    Matrix4 relativeFrame;  // HullVsHullSwept's relative frame (CollisionRelativeFrame); DrawPointTree draws with it
    CollisionBoxBounds* triangleTree;  // the triangle tree; its root's box bounds the hull
    void* pointTree;             // the convex geometry TreeTreeQuery tests
    void* vertices;  // the triangle tree's vertices
    int field_0x194;               // not used by the shape tests
};

// A model (kShapeModel) as the shape tests see it: an array of hulls with its
// own bounds.
struct CollisionModelBody {
    int elementCount;
    int* elementEnabled;           // one flag per element
    int* elementHighlight;               // one flag per element (DrawModel draws a set
                                   // element green)
    int swept;                     // nonzero selects the swept element test
    int sceneNode;
    CollisionHullBody* elements;   // the hulls
    CollisionVec3 center;          // model bounds center
    CollisionVec3 halfExtents;     // model bounds half extents
    CollisionVec3 prevCenter;      // UpdateModelBounds saves center here before refitting
    CollisionVec3 prevHalfExtents; // UpdateModelBounds saves halfExtents here; the swept
                                   // tests grow it by motionTransform
    Matrix4 prevBodyTransform;     // SetTransform keeps the previous bodyTransform here
    Matrix4 bodyTransform;         // SetTransform stores the new body matrix here
    Matrix4 motionTransform;       // SetTransform: CollisionRelativeTransform of the new
                                   // and previous body matrices, as in a hull
    CollisionVec3 sweptCenter;     // written by the swept tests
    CollisionVec3 sweptHalfExtents;  // second output of GrowBoxByTransformedBox; the box test's half extents
};

// A static mesh (kShapeStaticMesh) as GetWorldBounds and TestMeshAgainst see it.
struct CollisionMeshBody {
    void* sceneNode;
    CollisionBoxBounds* boxTree;      // the root of the box tree
    Matrix4 bodyTransform;            // mesh -> world; SetTransform stores the matrix here
};

#endif
