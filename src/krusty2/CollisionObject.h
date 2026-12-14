// CollisionObject.h
//
// A collision object is a shape placed in the world. It is a QuadTreeObject, so
// the collision quadtree can hold it, and a GraphicsTest, so it can draw a debug
// view of its shape.
#ifndef COLLISION_OBJECT_H
#define COLLISION_OBJECT_H

#include "CollisionTypes.h"
#include "GraphicsTest.h"   // canonical BaseObject, GameObject, GraphicsTest

class QuadTree;               // Quadtree.h
class FileStream;
class CollisionModelSource;   // a scene node, as the model setup reads it
struct CollisionHullBody;      // CollisionShapeTests.h
struct CollisionModelBody;
struct CollisionSweepQuery;
struct CollisionTreeNode;      // CollisionObject.cpp
struct Vec3;                   // Math3D.h
struct Matrix4;

#include "QuadTreeObject.h"

// CollisionObject::shapeType: which payload shape points to.
enum CollisionShapeType {
    kShapeHull = 0,          // an oriented box tree over triangles
    kShapeModel = 1,         // an array of hulls with shared bounds
    kShapeStaticMesh = 2,    // a polyline tree
    kShapeCapsule = 3,
    kShapeSphere = 4
};


// The shape payloads CollisionObject::shape points to; shapeType says which.
struct CollisionHullShape {                // kShapeHull, as the free function sees it
    int swept;                             // set: the shape tests use their swept variants
    int sceneNode;                         // the scene node the hull follows
    char field_0x08[0x80];
    char field_0x88[0xc0];                 // filled by the tree builders
    CollisionMatrix4 relativeFrame;        // starts as the identity
    void* triangleTree;
    void* pointTree;
    CollisionVec3* vertices;               // the hull's vertices, freed with it
};

struct CollisionCapsuleShape {             // kShapeCapsule
    CollisionVec3 p0;                      // the end points
    CollisionVec3 p1;
    float radius;
    float radiusSquared;
    float radiusScale;                     // 1.0f to start with
    float endpointScale;                   // 1.0f to start with
    CollisionMatrix4 transform;            // the identity to start with
};

struct CollisionSphereShape {              // kShapeSphere
    CollisionVec3 center;
    float radius;
    float radiusSquared;
    float radiusScale;                     // 1.0f to start with
    float centerScale;                     // 1.0f to start with
    CollisionMatrix4 transform;            // the identity to start with
};

// A hit callback: the object it belongs to, then the other object.
class CollisionObject;
typedef void (*CollisionCallback)(CollisionObject* self, CollisionObject* other);

class CollisionObject : public QuadTreeObject, public GraphicsTest {
public:
    CollisionObject(int flags);
    virtual ~CollisionObject();
    virtual int Tick(float dt);
    virtual int Render3D();            // the debug overlay
    virtual int OnControlPress(ControlEvent* a, InputButtonState* b);  // the overlay's debug keys

    void FreeShape();
    // Sets the three collision switches and the render context.
    void Configure(RenderTarget* context, int useBroadphase, int collisionEnabled, int collidable);
    void SetUseBroadphase(int enable);                         // puts the object in the quadtree or takes it out
    // Shape setters: each frees the old shape and builds a new payload.
    void SetSphereShape(CollisionVec3 center, float radius); // kShapeSphere
    void SetCapsuleShape(CollisionVec3 p0, CollisionVec3 p1, float radius);  // kShapeCapsule
    void SetModelShape(void* node, int buildPointTrees, int swept, int filter, int d);  // kShapeModel: a hull per accepted scene node
    void SetHullShape(void* node, int buildPointTree, int swept, int c, int d);         // kShapeHull, from a scene node
    void LoadShape(void* node, const char* path);               // from a .col file
    void SetTriangleMeshHullShape(const CollisionVec3* verts, const int* indices, int triCount, int vertCount);  // kShapeHull, from vertex and index arrays
    void ReadHullShape(FileStream* stream, CollisionHullBody* hull);                                   // reads a hull payload
    void ReadModelShape(void* node, FileStream* stream, CollisionModelBody* model);                     // reads a model payload
    void ReadShape(void* node, FileStream* stream);             // reads the shape type, then its payload
    void SetMeshShape(int count, void* points);                 // kShapeStaticMesh
    // The translation of the shape's body transform. A capsule or a sphere leaves
    // *out alone.
    void GetShapePosition(CollisionVec3* out);
    void ResetHitState();            // clears the hit state and the contact record
    void StoreHitResult();           // sets hitPoint and hitNormal after a hull or model test
    void StoreHitNormal();           // StoreHitResult for the contact record only
    // SetTransform with the body transform of the shape's scene node.
    void SyncTransformFromNode();
    void UpdatePlacement();          // SyncTransformFromNode, then UpdateQuadtreeCell when in the quadtree
    void UpdateQuadtreeCell();       // moves the object to the quadtree cell of its world bounds
    void SnapPlacement();
    // Broad-phase candidates -> TestAgainst -> hit callbacks; returns hasContact.
    int QueryCollisions();
    inline void ReportHit();                                  // QueryCollisions' hit bookkeeping
    // Places the shape with the body transform m.
    void SetTransform(const Matrix4* m);
    // Refits a model's bounds around its enabled elements, for SetTransform.
    void UpdateModelBounds();
    void SetIgnoreListMode(int mode);
    // Adds owner to the ignore list unless it is there already, reusing a free
    // slot when there is one.
    void AddIgnoredOwner(void* owner);
    // Clears owner's slot in the ignore list.
    void RemoveIgnoredOwner(void* owner);
    void SetOwner(void* owner, int tag);

    // The shape tests. Most of them ignore `this`; the dispatchers pass it down
    // unchanged.
    void GetWorldBounds(CollisionVec3* outMin, CollisionVec3* outMax);
    int TestAgainst(CollisionObject* other);
    int HullVsHull(CollisionHullBody* a, CollisionHullBody* b, CollisionSweepQuery* q);
    int HullVsHullSwept(CollisionHullBody* a, CollisionHullBody* b, CollisionSweepQuery* q);
    int HullVsModel(CollisionHullBody* a, CollisionModelBody* b, CollisionSweepQuery* q);
    int HullVsModelSwept(CollisionHullBody* a, CollisionModelBody* b, CollisionSweepQuery* q);
    int HullVsSphere(CollisionHullBody* hull, CollisionSphereShape* sphere);
    int HullVsCapsule(CollisionHullBody* hull, CollisionCapsuleShape* capsule);
    int ModelVsHull(CollisionModelBody* a, CollisionHullBody* b, CollisionSweepQuery* q);
    int ModelVsHullSwept(CollisionModelBody* a, CollisionHullBody* b, CollisionSweepQuery* q);
    int ModelVsModel(CollisionModelBody* a, CollisionModelBody* b, CollisionSweepQuery* q);
    int ModelVsModelSwept(CollisionModelBody* a, CollisionModelBody* b, CollisionSweepQuery* q);
    int ModelVsSphere(CollisionModelBody* model, CollisionSphereShape* sphere);
    int ModelVsCapsule(CollisionModelBody* model, CollisionCapsuleShape* capsule);
    int TestHullAgainst(CollisionObject* other);                         // this object is a hull
    int TestModelAgainst(CollisionObject* other);                        // this object is a model
    int TestMeshBounds(CollisionObject* other);                             // the bounds test of TestMeshAgainst
    int TestMeshAgainst(CollisionObject* other);                         // this object is a static mesh

    // Debug drawing of the trees. DrawHull and DrawModel pass a hull's triangle or
    // point tree, its world transform, its motion and its vertices.
    void DrawTree(CollisionTreeNode* node, int depth, const Matrix4* xf,
                  const Vec3* verts);
    void DrawTreeMotion(CollisionTreeNode* node, int depth, const Matrix4* xf,
                        const Matrix4* motion, const Vec3* verts);
    void DrawPointTree(CollisionTreeNode* node, const Matrix4* xf,
                       const Matrix4* motion);
    void DrawTreeNormals(CollisionTreeNode* node, const Vec3* verts,
                         const Matrix4* xf);
    void DrawBoxTree(CollisionTreeNode* node, int depth, const Matrix4* xf);
    void DrawSegmentTree(CollisionTreeNode* node, const Matrix4* xf);
    void DrawSegmentTreeLevel(CollisionTreeNode* node, int depth, const Matrix4* xf);
    void DrawHull(CollisionHullBody* hull, int depth, int mode);
    void DrawModel(CollisionModelBody* model, int depth, int mode);

    // The world bounding sphere, set by SetTransform.
    CollisionVec3 boundCenter;
    float boundRadius;
    int shapeType;                     // a CollisionShapeType
    void* shape;                       // the payload for shapeType
    int hasContact;                    // the last QueryCollisions found a hit
    void* contactRecord;               // what the shape tests fill in; ResetHitState allocates it
    void* ownerObject;                 // the object this one belongs to
    int ownerType;                     // a CollisionOwnerType (CollisionOwnerType.h), which the owner sets
    int ignoreVegetation;              // QueryCollisions skips vegetation
    int collisionEnabled;              // 0: QueryCollisions finds nothing
    int collidable;                    // 0: no other object tests against this one
    int ignoreListMode;                // 1: ignore the objects in ignoreList; 0: collide only with them
    void** ignoreList;                 // owners, grown by AddIgnoredOwner
    int ignoreCount;                   // entries in ignoreList
    int useBroadphase;                 // the object is in the collision quadtree
    int quadtreeCell;                  // its quadtree cell, from the world bounds
    CollisionCallback onHitCallback;   // called when this object hits another
    CollisionCallback onHitByCallback; // called when another object hits this one
    int debugTreeDepth;                // how deep into the trees the overlay draws (keys 9 and 0)
    int debugDrawMode;                 // the overlay's view, 0 to 7 (key C)
    int queryTouched;                  // set on every object a query visits; cleared after drawing
    CollisionObject* hitObject;        // the candidate under test, so the last object hit
    CollisionVec3 hitPoint;            // the last hit's contact point
    CollisionVec3 hitNormal;           // and its normal
};

typedef char collision_object_assert_sizeof[(sizeof(CollisionObject) == 0xb8) ? 1 : -1];

#endif
