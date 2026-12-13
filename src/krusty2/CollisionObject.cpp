// CollisionObject.cpp
//
// Collision objects. Each one holds a shape (a hull, a model made of hulls, a
// static mesh, a capsule or a sphere) placed in the world and kept in the
// collision quadtree. QueryCollisions tests an object against the objects near
// it; each hit sets hitPoint and hitNormal and calls both objects' hit callbacks.
#include "TrackGameGlobal.h"
#include "TrackGame.h"
#include "ControlInterface.h"
#include "CollisionObject.h"
#include "CollisionShapeTests.h"
#include "Quadtree.h"
#include "Math3D.h"
#include "MatrixUtil.h"
#include "BoundingBoxTreeFunctions.h"
#include "BoundingBoxTreeQueryFunctions.h"
#include "SoultreePhysicsObject.h"
#include "D3DConstants.h"
#include "InputModifier.h"

void CollisionHullShape_Free(CollisionHullShape* s);
// A model's hull, as its element array holds it.
struct CollisionHullElement : CollisionHullBody {
    //! codegen: an empty constructor, for array new -> COLLISIONOBJECT.md#collisionhullelement
    CollisionHullElement() {}
};
// The model payload (kShapeModel), as the free function sees it.
struct CollisionModelShapeData {
    int hullCount;
    void* elementEnabled;
    void* elementHighlight;
    char field_0x0c[8];
    CollisionHullElement* hulls;
};
// The static mesh payload (kShapeStaticMesh), as the free function sees it.
struct CollisionMeshShapeData {
    int sceneNode;
    void* boxTree;
};
void CollisionModelShape_Free(void* s);
void CollisionMeshShape_Free(void* s);

// Frees a hull's trees and vertices; the caller frees the hull itself.
void CollisionHullShape_Free(CollisionHullShape* s)
{
    if (s->triangleTree)
        FreeBoxTree(static_cast<QueryTreeNode*>(s->triangleTree));
    if (s->pointTree)
        FreeBoxTree(static_cast<QueryTreeNode*>(s->pointTree));
    if (s->vertices)
        DebugFree(s->vertices, __FILE__, 36);
}

// Frees a model payload: its elements' trees, the element arrays and the payload.
//! codegen: the hulls indexed through a reference -> COLLISIONOBJECT.md#collisionmodelshape_free
void CollisionModelShape_Free(void* shape)
{
    CollisionModelShapeData* shapeData = (CollisionModelShapeData*)shape;
    CollisionModelShapeData& model = *shapeData;
    for (int i = 0; i < model.hullCount; i++)
        CollisionHullShape_Free((CollisionHullShape*)&model.hulls[i]);
    operator delete(shapeData->hulls);
    operator delete(shapeData->elementEnabled);
    operator delete(shapeData->elementHighlight);
    operator delete(shapeData);
}

// Frees a static mesh payload and its box tree.
void CollisionMeshShape_Free(void* shape)
{
    CollisionMeshShapeData* shapeData = (CollisionMeshShapeData*)shape;
    if (shapeData->boxTree)
        FreeBoxTree(static_cast<QueryTreeNode*>(shapeData->boxTree));
    operator delete(shapeData);
}

#include "TypeRegistry.h"

// The type ids that tell collision objects and vegetation patches apart in the
// quadtree, looked up by the first constructor call.
static char g_CollisionObjectTypeId = (char)0xff;
static char g_VegetationTypeId = (char)0xff;

CollisionObject::CollisionObject(int flags)
    : GraphicsTest(flags)
{
    if (g_CollisionObjectTypeId == (char)0xff)
        g_CollisionObjectTypeId = g_TypeRegistry->FindTypeId("CollisionObject");
    if (g_VegetationTypeId == (char)0xff)
        g_VegetationTypeId = g_TypeRegistry->FindTypeId("Vegetation");
    AppendClassName(this);
    QuadTreeObject::objectTypeId = g_TypeRegistry->FindTypeId("CollisionObject");
    shapeType = kShapeHull;
    shape = NULL;
    contactRecord = NULL;
    hasContact = 0;
    onHitCallback = NULL;
    onHitByCallback = NULL;
    debugTreeDepth = 0;
    debugDrawMode = 0;
    quadtreeCell = 15;
    ignoreVegetation = 0;
    collisionEnabled = 1;
    collidable = 1;
    ignoreListMode = 1;
    ignoreList = 0;
    ignoreCount = 0;
    ownerObject = NULL;
    ownerType = 0;
    queryTouched = 0;
    hitObject = NULL;
    hitPoint = reinterpret_cast<const CollisionVec3&>(kVec3Zero);
    hitNormal = reinterpret_cast<const CollisionVec3&>(kVec3Zero);
}

// Takes the object out of the quadtree and frees its shape and ignore list.
//! retail-quirk: FreeShape has cleared shape, so the switch below never runs -> COLLISIONOBJECT.md#destructor
CollisionObject::~CollisionObject()
{
    if (g_collisionQuadTree && useBroadphase)
        g_collisionQuadTree->Remove(this, quadtreeCell);
    FreeShape();
    if (ignoreList)
        DebugFree((void*)ignoreList, __FILE__, 108);
    if (shape) {
        switch (shapeType) {
        case kShapeHull:
            CollisionHullShape_Free((CollisionHullShape*)shape);
            delete shape;
            break;
        case kShapeModel:
            CollisionModelShape_Free(shape);
            break;
        case kShapeStaticMesh:
            CollisionMeshShape_Free(shape);
            break;
        case kShapeCapsule:
        case kShapeSphere:
            delete shape;
            break;
        }
    }
}

// Sets the three collision switches and passes the render context on to
// GameObject.
void CollisionObject::Configure(RenderTarget* context, int broadphase, int enabled, int collidableValue)
{
    useBroadphase = broadphase;
    collisionEnabled = enabled;
    collidable = collidableValue;
    GameObject::SetRenderContext(context);
}

#include "CollisionTransforms.h"
#include "DIKeyCodes.h"

#include "GameObjectIterator.h"

#include "Vegetation.h"
#include "EcoSystemGlobal.h"

#include "FileStream.h"

extern "C" void* memset(void* dest, int c, unsigned int count);

#pragma intrinsic(memset)

// Toggles useBroadphase; the object is only in the quadtree while it is set.
void CollisionObject::SetUseBroadphase(int requested)
{
    if (g_collisionQuadTree) {
        int wasSet = useBroadphase;
        int enable = requested;
        if (wasSet) {
            if (!enable) {
                g_collisionQuadTree->Remove(this, quadtreeCell);
                useBroadphase = enable;
                return;
            }
            UpdateQuadtreeCell();
        } else if (enable) {
            UpdateQuadtreeCell();
        }
        useBroadphase = enable;
    } else {
        useBroadphase = requested;
    }
}

// out = to * inverse(from), for rigid transforms.
void CollisionRelativeTransform(Matrix4* out, const Matrix4* from, const Matrix4* to)
{
    Matrix4 inv;
    CollisionInvertRigid(&inv, from);
    CollisionMatrixMultiply(out, &inv, to);
}

// Expresses m1 in frame m2 and in frame m3 and returns the transform that takes
// the first result to the second.
//! nonmatching -> COLLISIONOBJECT.md#collisionrelativeframe
void CollisionRelativeFrame(Matrix4* out, const Matrix4* m1, const Matrix4* m2, const Matrix4* m3)
{
    Matrix4 inv;
    Matrix4 t1;
    Matrix4 t2;
    CollisionInvertRigidRelFrame(&inv, m2);
    CollisionMatrixMultiply(&t1, &inv, m1);
    CollisionInvertRigidRelFrame(&inv, m3);
    CollisionMatrixMultiply(&t2, &inv, m1);
    CollisionRelativeTransform(out, &t1, &t2);
}

void CollisionObject::FreeShape()
{
    if (shape != NULL) {
        switch (shapeType) {
        case kShapeHull:
            CollisionHullShape_Free((CollisionHullShape*)shape);
            delete shape;
            break;
        case kShapeModel:
            CollisionModelShape_Free(shape);
            break;
        case kShapeStaticMesh:
            CollisionMeshShape_Free(shape);
            break;
        case kShapeCapsule:
        case kShapeSphere:
            delete shape;
            break;
        }
    }
    if (contactRecord != NULL)
        delete contactRecord;
    shape = NULL;
    contactRecord = NULL;
}

// The node and vertex types of the tree builders and readers.
struct BoxTreeNode;
struct TreeVec3;

// A scene node, as the model setup and reader see it.
class CollisionSourceNode {
public:
    char field_0x00[0x13c];
    CollisionSourceNode* parent;   // climbed to the root before the nodes are collected
};

// Model shape: one hull for each node of the scene subtree that NodeMovesVertices
// accepts with `filter`. buildPointTrees adds the point trees; d only goes on to
// the triangle-tree builder.
void CollisionObject::SetModelShape(void* nodeArg, int buildPointTrees, int swept, int filter, int d)
{
    CollisionSourceNode* node = (CollisionSourceNode*)nodeArg;
    FreeShape();
    CollisionModelBody* model = (CollisionModelBody*)operator new(0x120, __FILE__, 216);
    shapeType = kShapeModel;
    shape = model;
    model->swept = swept;
    int total = reinterpret_cast<SoultreeObject*>(node)->CountNodes();
    CollisionSourceNode** list = (CollisionSourceNode**)operator new(total * 4, __FILE__, 228);
    int one = 1;
    list[0] = node;
    reinterpret_cast<SoultreeObject*>(node)->CollectDescendants(&one, reinterpret_cast<SoultreeObject**>(list));
    model->elementCount = 0;
    for (int i = 0; i < total; i++) {
        if (reinterpret_cast<D3DIMSoultreeObject*>(node)->NodeMovesVertices(reinterpret_cast<SoultreeObject*>(list[i]), filter))
            model->elementCount++;
    }
    model->sceneNode = (int)node;
    model->elements = new(__FILE__, 243) CollisionHullElement[model->elementCount];
    model->elementEnabled = (int*)operator new(model->elementCount * 4, __FILE__, 244);
    model->elementHighlight = (int*)operator new(model->elementCount * 4, __FILE__, 245);
    int index = 0;
    for (int j = 0; j < total; j++) {
        if (reinterpret_cast<D3DIMSoultreeObject*>(node)->NodeMovesVertices(reinterpret_cast<SoultreeObject*>(list[j]), filter)) {
            model->elements[index].swept = swept;
            model->elementEnabled[index] = 1;
            model->elements[index].triangleTree = (CollisionBoxBounds*)operator new(0x24, __FILE__, 253);
            model->elements[index].sceneNode = list[j];
            model->elements[index].relativeFrame = IdentityMatrix();
            BuildModelTriangleTree(reinterpret_cast<BoxTreeNode*>(model->elements[index].triangleTree),
                                   reinterpret_cast<TreeMatrix4*>(&model->elements[index].localTransform),
                                   reinterpret_cast<TreeModelSource*>(node),
                                   reinterpret_cast<TreeVec3**>(&model->elements[index].vertices),
                                   reinterpret_cast<SoultreeObject*>(list[j]), d);
            model->elements[index].pointTree = NULL;
            if (buildPointTrees) {
                model->elements[index].pointTree = operator new(0x24, __FILE__, 263);
                BuildModelPointTree(reinterpret_cast<BoxTreeNode*>(model->elements[index].pointTree),
                                   reinterpret_cast<TreeMatrix4*>(&model->elements[index].localTransform),
                                   reinterpret_cast<TreeModelSource*>(node),
                                   reinterpret_cast<SoultreeObject*>(list[j]));
            }
            index++;
        }
    }
}

// Hull shape for a scene node. buildPointTree adds the point tree; c is not used
// and d only goes on to the triangle-tree builder.
void CollisionObject::SetHullShape(void* node, int buildPointTree, int swept, int c, int d)
{
    FreeShape();
    CollisionHullBody* hull = (CollisionHullBody*)operator new(0x198, __FILE__, 278);
    hull->relativeFrame = IdentityMatrix();
    hull->swept = swept;
    shapeType = kShapeHull;
    shape = hull;
    hull->sceneNode = node;
    hull->vertices = NULL;
    hull->triangleTree = (CollisionBoxBounds*)operator new(0x24, __FILE__, 291);
    BuildModelTriangleTree(reinterpret_cast<BoxTreeNode*>(hull->triangleTree),
                           reinterpret_cast<TreeMatrix4*>(&hull->localTransform),
                           reinterpret_cast<TreeModelSource*>(node),
                           reinterpret_cast<TreeVec3**>(&hull->vertices), NULL, d);
    hull->pointTree = NULL;
    if (buildPointTree) {
        hull->pointTree = operator new(0x24, __FILE__, 296);
        BuildModelPointTree(reinterpret_cast<BoxTreeNode*>(hull->pointTree),
                            reinterpret_cast<TreeMatrix4*>(&hull->localTransform),
                            reinterpret_cast<TreeModelSource*>(node), NULL);
    }
}

extern ResourceManager* g_ResourceManager;

// Shape from a .col file.
void CollisionObject::LoadShape(void* node, const char* path)
{
    FileStream* file = new(__FILE__, 303) FileStream(g_ResourceManager);
    file->Open(path, "rb", 0);
    ReadShape(node, file);
    delete file;
}

// Hull shape from vertex and index arrays. The hull keeps its own copy of the
// vertices; it is never swept and has no point tree.
void CollisionObject::SetTriangleMeshHullShape(const CollisionVec3* verts, const int* indices, int triCount,
                                  int vertCount)
{
    FreeShape();
    CollisionHullBody* hull = (CollisionHullBody*)operator new(0x198, __FILE__, 316);
    hull->relativeFrame = IdentityMatrix();
    hull->swept = 0;
    shapeType = kShapeHull;
    shape = hull;
    hull->sceneNode = NULL;
    hull->vertices = DebugMalloc(vertCount * sizeof(CollisionVec3), __FILE__, 329);
    for (int i = 0; i < vertCount; i++)
        ((CollisionVec3*)hull->vertices)[i] = verts[i];
    hull->triangleTree = (CollisionBoxBounds*)operator new(0x24, __FILE__, 335);
    BuildTriangleMeshTree(reinterpret_cast<BoxTreeNode*>(hull->triangleTree),
                          reinterpret_cast<TreeMatrix4*>(&hull->localTransform),
                          reinterpret_cast<TreeVec3*>(hull->vertices), indices, triCount, vertCount, 0);
    hull->pointTree = NULL;
}

static inline void SetIdentity(CollisionMatrix4* r)
{
    memset(r, 0, sizeof(CollisionMatrix4));
    r->m[15] = 1.0f;
    r->m[10] = 1.0f;
    r->m[5] = 1.0f;
    r->m[0] = 1.0f;
}

void CollisionObject::SetSphereShape(CollisionVec3 center, float radius)
{
    FreeShape();
    CollisionSphereShape* sphere = (CollisionSphereShape*)operator new(0x5c, __FILE__, 347);
    shapeType = kShapeSphere;
    shape = sphere;
    sphere->center = center;
    sphere->radius = radius;
    sphere->radiusSquared = radius * radius;
    sphere->radiusScale = 1.0f;
    sphere->centerScale = 1.0f;
    SetIdentity(&sphere->transform);
}

void CollisionObject::SetCapsuleShape(CollisionVec3 p0, CollisionVec3 p1, float radius)
{
    FreeShape();
    CollisionCapsuleShape* capsule = (CollisionCapsuleShape*)operator new(0x68, __FILE__, 366);
    shapeType = kShapeCapsule;
    shape = capsule;
    capsule->p0 = p0;
    capsule->radiusSquared = radius * radius;
    capsule->radiusScale = 1.0f;
    capsule->endpointScale = 1.0f;
    capsule->p1 = p1;
    capsule->radius = radius;
    SetIdentity(&capsule->transform);
}

// The static mesh payload (kShapeStaticMesh), as SetMeshShape builds it.
struct CollisionMeshShapeBlock {
    int sceneNode;
    void* boxTree;
    CollisionMatrix4 bodyTransform;              // the identity
};

void CollisionObject::SetMeshShape(int count, void* points)
{
    FreeShape();
    CollisionMeshShapeBlock* mesh = (CollisionMeshShapeBlock*)operator new(0x48, __FILE__, 387);
    shapeType = kShapeStaticMesh;
    shape = mesh;
    mesh->sceneNode = 0;
    mesh->boxTree = operator new(0x24, __FILE__, 394);
    SetIdentity(&mesh->bodyTransform);
    BuildModelBoxTree(reinterpret_cast<BoxTreeNode*>(mesh->boxTree),
                      reinterpret_cast<const TreeMatrix4*>(&mesh->bodyTransform),
                      reinterpret_cast<TreeVec3*>(points), count);
}

// A node of a hull's triangle or point tree, or of a static mesh's polyline
// tree: a box with two children or, with a negative volume, a leaf.
struct CollisionTreeNode {
    float volume;                  // negative for a leaf
    Vec3 center;                   // a point leaf's point
    Vec3 halfExtents;
    CollisionTreeNode* child[2];
};

// Draws a model's bounds in green, then each element in the view `mode` picks.
// Mode 1 draws each element's point-tree box: blue, red when the element is
// disabled, green when it is highlighted.
void CollisionObject::DrawModel(CollisionModelBody* model, int depth, int mode)
{
    SetDrawColor(0, 0xff, 0);
    DrawBox((const Vec3*)&model->center, (const Vec3*)&model->halfExtents, &model->bodyTransform);
    for (int i = 0; i < model->elementCount; i++) {
        if (mode == 1) {
            if (model->elements[i].pointTree) {
                SetDrawColor(0, 0, 0xff);
                if (!model->elementEnabled[i]) {
                    SetDrawColor(0xff, 0, 0);
                }
                if (model->elementHighlight[i]) {
                    SetDrawColor(0, 0xff, 0);
                }
                CollisionTreeNode* box = (CollisionTreeNode*)model->elements[i].pointTree;
                DrawBox(&box->center, &box->halfExtents, &model->elements[i].worldTransform);
            }
        } else if (mode == 2) {
            if (model->elements[i].pointTree) {
                DrawTree((CollisionTreeNode*)model->elements[i].triangleTree, depth, &model->elements[i].worldTransform,
                         (const Vec3*)model->elements[i].vertices);
            }
        } else if (mode == 3) {
            if (model->elements[i].pointTree) {
                DrawBoxTree((CollisionTreeNode*)model->elements[i].pointTree, depth, &model->elements[i].worldTransform);
            }
        } else if (mode == 4) {
            DrawTreeMotion((CollisionTreeNode*)model->elements[i].triangleTree, depth, &model->elements[i].worldTransform,
                           &model->elements[i].motionTransform, (const Vec3*)model->elements[i].vertices);
        } else if (mode == 5) {
            if (model->elements[i].pointTree) {
                DrawPointTree((CollisionTreeNode*)model->elements[i].pointTree, &model->elements[i].worldTransform,
                              &model->elements[i].motionTransform);
            }
        } else if (mode == 6) {
            if (model->elements[i].pointTree) {
                DrawPointTree((CollisionTreeNode*)model->elements[i].pointTree, &model->elements[i].worldTransform, NULL);
            }
        } else if (mode == 7) {
            DrawTreeNormals((CollisionTreeNode*)model->elements[i].triangleTree,
                            (const Vec3*)model->elements[i].vertices, &model->elements[i].worldTransform);
        }
    }
}

// Draws a hull's trees in the view `mode` (1 to 7) picks. Mode 4 also draws the
// triangle tree where the hull was the frame before.
//! codegen: mode 4's product written out through references -> COLLISIONOBJECT.md#drawhull
void CollisionObject::DrawHull(CollisionHullBody* hull, int depth, int mode)
{
    if (mode == 1) {
        DrawTree((CollisionTreeNode*)hull->triangleTree, depth, &hull->worldTransform,
                 (const Vec3*)hull->vertices);
    } else if (mode == 2) {
        if (hull->pointTree) {
            DrawBoxTree((CollisionTreeNode*)hull->pointTree, depth, &hull->worldTransform);
        }
    } else if (mode == 3) {
        DrawTreeMotion((CollisionTreeNode*)hull->triangleTree, depth, &hull->worldTransform,
                       &hull->motionTransform, (const Vec3*)hull->vertices);
    } else if (mode == 4) {
        DrawTreeMotion((CollisionTreeNode*)hull->triangleTree, depth, &hull->worldTransform,
                       &hull->motionTransform, (const Vec3*)hull->vertices);
        Matrix4 m;
        const Matrix4& a = hull->localTransform;
        const Matrix4& b = hull->prevBodyTransform;
        m._11 = a._11 * b._11 + a._12 * b._21 + a._13 * b._31 + a._14 * b._41;
        m._12 = a._11 * b._12 + a._12 * b._22 + a._13 * b._32 + a._14 * b._42;
        m._13 = a._11 * b._13 + a._12 * b._23 + a._13 * b._33 + a._14 * b._43;
        m._14 = a._11 * b._14 + a._12 * b._24 + a._13 * b._34 + a._14 * b._44;
        m._21 = a._21 * b._11 + a._22 * b._21 + a._23 * b._31 + a._24 * b._41;
        m._22 = a._21 * b._12 + a._22 * b._22 + a._23 * b._32 + a._24 * b._42;
        m._23 = a._21 * b._13 + a._22 * b._23 + a._23 * b._33 + a._24 * b._43;
        m._24 = a._21 * b._14 + a._22 * b._24 + a._23 * b._34 + a._24 * b._44;
        m._31 = a._31 * b._11 + a._32 * b._21 + a._33 * b._31 + a._34 * b._41;
        m._32 = a._31 * b._12 + a._32 * b._22 + a._33 * b._32 + a._34 * b._42;
        m._33 = a._31 * b._13 + a._32 * b._23 + a._33 * b._33 + a._34 * b._43;
        m._34 = a._31 * b._14 + a._32 * b._24 + a._33 * b._34 + a._34 * b._44;
        m._41 = a._41 * b._11 + a._42 * b._21 + a._43 * b._31 + a._44 * b._41;
        m._42 = a._41 * b._12 + a._42 * b._22 + a._43 * b._32 + a._44 * b._42;
        m._43 = a._41 * b._13 + a._42 * b._23 + a._43 * b._33 + a._44 * b._43;
        m._44 = a._41 * b._14 + a._42 * b._24 + a._43 * b._34 + a._44 * b._44;
        DrawTree((CollisionTreeNode*)hull->triangleTree, depth, &m,
                 (const Vec3*)hull->vertices);
    } else if (mode == 5) {
        if (hull->pointTree) {
            DrawPointTree((CollisionTreeNode*)hull->pointTree, &hull->worldTransform,
                          &hull->motionTransform);
        }
    } else if (mode == 6) {
        if (hull->pointTree) {
            DrawPointTree((CollisionTreeNode*)hull->pointTree, &hull->worldTransform,
                          &hull->relativeFrame);
        }
    } else if (mode == 7) {
        DrawTreeNormals((CollisionTreeNode*)hull->triangleTree, (const Vec3*)hull->vertices,
                        &hull->worldTransform);
    }
}

// A triangle leaf of the same tree.
struct CollisionTreeTriangle {
    float marker;                  // -1.0f
    unsigned short vertex[3];      // indices into the hull's vertices
    Vec3 normal;
};

// v * m, plus m's translation.
//! codegen: the _RC names, for the inline budget -> COLLISIONOBJECT.md#debugtransformpoint
inline void DebugTransformPoint(Vec3* out, Vec3 v, const Matrix4* m)
{
    out->x = v.x * m->_11 + v.y * m->_21 + v.z * m->_31 + m->_41;
    out->y = v.x * m->_12 + v.y * m->_22 + v.z * m->_32 + m->_42;
    out->z = v.x * m->_13 + v.y * m->_23 + v.z * m->_33 + m->_43;
}

// Draws the tree `depth` levels down: a box node in red, a triangle leaf in blue.
// Leaves above that depth are not drawn.
void CollisionObject::DrawTree(CollisionTreeNode* node, int depth, const Matrix4* xf,
                               const Vec3* verts)
{
    if (depth == 0) {
        if (node->volume >= 0.0f) {
            SetDrawColor(0xff, 0, 0);
            DrawBox(&node->center, &node->halfExtents, xf);
        } else {
            SetDrawColor(0, 0, 0xff);
            const CollisionTreeTriangle* tri = (const CollisionTreeTriangle*)node;
            Vec3 p[3];
            DebugTransformPoint(&p[0], verts[tri->vertex[0]], xf);
            DebugTransformPoint(&p[1], verts[tri->vertex[1]], xf);
            DebugTransformPoint(&p[2], verts[tri->vertex[2]], xf);
            DrawLine(&p[0], &p[1]);
            DrawLine(&p[1], &p[2]);
            DrawLine(&p[2], &p[0]);
        }
    } else if (node->volume >= 0.0f) {
        DrawTree(node->child[0], depth - 1, xf, verts);
        DrawTree(node->child[1], depth - 1, xf, verts);
    }
}

// DebugTransformPoint for DrawTreeMotion's moved corners.
//! codegen: scalar copies and a bracketed z row -> COLLISIONOBJECT.md#drawtreemotion
inline void DebugTransformPointQ(Vec3* out, const Vec3& v, const Matrix4* m)
{
    float x = v.x, y = v.y, z = v.z;
    out->x = x * m->_11 + y * m->_21 + z * m->_31 + m->_41;
    out->y = x * m->_12 + y * m->_22 + z * m->_32 + m->_42;
    out->z = x * m->_13 + (y * m->_23 + z * m->_33) + m->_43;
}

// Like DrawTree, but also shows where `motion` moves each node: a box is drawn,
// moved by MoveBox and drawn again, and each corner of a triangle is joined in
// red to where `motion` takes it.
void CollisionObject::DrawTreeMotion(CollisionTreeNode* node, int depth, const Matrix4* xf,
                                     const Matrix4* motion, const Vec3* verts)
{
    if (depth == 0) {
        if (node->volume < 0.0f) {
            SetDrawColor(0, 0, 0xff);
        } else {
            SetDrawColor(0xff, 0, 0);
        }
        Vec3 center = node->center;
        Vec3 halfExtents = node->halfExtents;
        if (node->volume >= 0.0f) {
            DrawBox(&center, &halfExtents, xf);
            MoveBox(&center, &halfExtents, motion);
            DrawBox(&center, &halfExtents, xf);
        } else {
            SetDrawColor(0, 0, 0xff);
            const CollisionTreeTriangle* tri = (const CollisionTreeTriangle*)node;
            Vec3 p[3];
            Vec3 q[3];
            DebugTransformPoint(&p[0], verts[tri->vertex[0]], xf);
            DebugTransformPoint(&p[1], verts[tri->vertex[1]], xf);
            DebugTransformPoint(&p[2], verts[tri->vertex[2]], xf);
            DebugTransformPointQ(&q[0], p[0], motion);
            DebugTransformPointQ(&q[1], p[1], motion);
            DebugTransformPointQ(&q[2], p[2], motion);
            DrawLine(&p[0], &p[1]);
            DrawLine(&p[1], &p[2]);
            DrawLine(&p[2], &p[0]);
            SetDrawColor(0xff, 0, 0);
            DrawLine(&p[0], &q[0]);
            DrawLine(&p[1], &q[1]);
            DrawLine(&p[2], &q[2]);
        }
    } else if (node->volume >= 0.0f) {
        DrawTreeMotion(node->child[0], depth - 1, xf, motion, verts);
        DrawTreeMotion(node->child[1], depth - 1, xf, motion, verts);
    }
}

// DebugTransformPoint with v by reference.
//! codegen: by reference, for DrawPointTree -> COLLISIONOBJECT.md#drawpointtree
inline void DebugTransformPointRef(Vec3* out, const Vec3& v, const Matrix4* m)
{
    out->x = v.x * m->_11 + v.y * m->_21 + v.z * m->_31 + m->_41;
    out->y = v.x * m->_12 + v.y * m->_22 + v.z * m->_32 + m->_42;
    out->z = v.x * m->_13 + v.y * m->_23 + v.z * m->_33 + m->_43;
}

// Draws every leaf point of a point tree in green. With a motion matrix each point
// is drawn with where `motion` takes it, and a line joins the two.
void CollisionObject::DrawPointTree(CollisionTreeNode* node, const Matrix4* xf,
                                    const Matrix4* motion)
{
    if (node->volume >= 0.0f) {
        DrawPointTree(node->child[0], xf, motion);
        DrawPointTree(node->child[1], xf, motion);
    } else {
        Vec3 point = node->center;
        if (motion) {
            Vec3 moved;
            DebugTransformPointRef(&moved, point, motion);
            DebugTransformPoint(&point, node->center, xf);
            DebugTransformPoint(&moved, moved, xf);
            SetDrawColor(0, 0xff, 0);
            DrawLine(&point, &moved);
            DrawMarker(&point, 0.05f);
            DrawMarker(&moved, 0.05f);
        } else {
            SetDrawColor(0, 0xff, 0);
            DebugTransformPoint(&point, point, xf);
            DrawMarker(&point, 0.25f);
        }
    }
}

// v * m, without the translation.
inline void DebugRotateVector(Vec3* out, Vec3 v, const Matrix4* m)
{
    out->x = v.x * m->_11 + v.y * m->_21 + v.z * m->_31;
    out->y = v.x * m->_12 + v.y * m->_22 + v.z * m->_32;
    out->z = v.x * m->_13 + v.y * m->_23 + v.z * m->_33;
}

// For every triangle leaf: its corners as green markers, its edges in blue, and a
// red line of length 0.1 from its centroid along its normal.
//! codegen: the line's tip reuses normal -> COLLISIONOBJECT.md#drawtreenormals
void CollisionObject::DrawTreeNormals(CollisionTreeNode* node, const Vec3* verts,
                                      const Matrix4* xf)
{
    if (node->volume >= 0.0f) {
        DrawTreeNormals(node->child[0], verts, xf);
        DrawTreeNormals(node->child[1], verts, xf);
    } else {
        const CollisionTreeTriangle* tri = (const CollisionTreeTriangle*)node;
        Vec3 corner0 = verts[tri->vertex[0]];
        Vec3 corner1 = verts[tri->vertex[1]];
        Vec3 corner2 = verts[tri->vertex[2]];
        Vec3 center = (corner0 + corner1 + corner2) * (1.0f / 3.0f);
        Vec3 normal = tri->normal;
        DebugRotateVector(&normal, normal, xf);
        SetDrawColor(0, 0xff, 0);
        DebugTransformPoint(&corner0, corner0, xf);
        DebugTransformPoint(&corner1, corner1, xf);
        DebugTransformPoint(&corner2, corner2, xf);
        DebugTransformPoint(&center, center, xf);
        normal = center + normal * 0.1f;   // the tip of the normal line
        DrawMarker(&corner0, 0.1f);
        DrawMarker(&corner1, 0.1f);
        DrawMarker(&corner2, 0.1f);
        SetDrawColor(0, 0, 0xff);
        DrawLine(&corner0, &corner1);
        DrawLine(&corner1, &corner2);
        DrawLine(&corner2, &corner0);
        SetDrawColor(0xff, 0, 0);
        DrawLine(&center, &normal);
    }
}

// Like DrawTree, for a point tree: at depth 0 a box node is drawn in red and a
// leaf point as a magenta marker.
void CollisionObject::DrawBoxTree(CollisionTreeNode* node, int depth, const Matrix4* xf)
{
    if (depth == 0) {
        if (node->volume < 0.0f) {
            SetDrawColor(0, 0, 0xff);
        } else {
            SetDrawColor(0xff, 0, 0);
        }
        if (node->volume >= 0.0f) {
            DrawBox(&node->center, &node->halfExtents, xf);
        } else {
            SetDrawColor(0xff, 0, 0xff);
            Vec3 point = node->center;
            DebugTransformPoint(&point, point, xf);
            DrawMarker(&point, 0.25f);
        }
    } else if (node->volume >= 0.0f) {
        DrawBoxTree(node->child[0], depth - 1, xf);
        DrawBoxTree(node->child[1], depth - 1, xf);
    }
}

// A segment leaf of a polyline tree.
struct CollisionTreeSegment {
    float marker;
    Vec3 end[2];
};

// Draws every segment of a polyline tree as two magenta markers joined by a
// green line.
void CollisionObject::DrawSegmentTree(CollisionTreeNode* node, const Matrix4* xf)
{
    if (node->volume >= 0.0f) {
        DrawSegmentTree(node->child[0], xf);
        DrawSegmentTree(node->child[1], xf);
    } else {
        SetDrawColor(0xff, 0, 0xff);
        Vec3 segStart, segEnd;
        const Vec3* ends = &((const CollisionTreeSegment*)node)->end[0];
        DebugTransformPoint(&segStart, ends[0], xf);
        DebugTransformPoint(&segEnd, ends[1], xf);
        DrawMarker(&segStart, 0.25f);
        DrawMarker(&segEnd, 0.25f);
        SetDrawColor(0, 0xff, 0);
        DrawLine(&segStart, &segEnd);
    }
}

// The capsule's end points in world space, for Render3D.
//! codegen: reference locals -> COLLISIONOBJECT.md#render3d
inline void DebugTransformCapsuleStart(Vec3* out, const Vec3& v, const Matrix4* m)
{
    const float& x = v.x;
    const float& y = v.y;
    const float& z = v.z;
    out->x = x * m->_11 + y * m->_21 + z * m->_31 + m->_41;
    out->y = x * m->_12 + y * m->_22 + z * m->_32 + m->_42;
    out->z = x * m->_13 + y * m->_23 + z * m->_33 + m->_43;
}

//! codegen: the source by pointer, y and z rows bracketed -> COLLISIONOBJECT.md#render3d
inline void DebugTransformCapsuleEnd(Vec3* out, const Vec3* p, const Matrix4* m)
{
    const Vec3& v = *p;
    const float& x = v.x;
    const float& y = v.y;
    const float& z = v.z;
    out->x = x * m->_11 + y * m->_21 + z * m->_31 + m->_41;
    out->y = x * m->_12 + (y * m->_22 + z * m->_32) + m->_42;
    out->z = x * m->_13 + (y * m->_23 + z * m->_33) + m->_43;
}

// v normalised; a unit vector comes back as it is.
//! codegen: the sum order and CollisionVec3's constructor -> COLLISIONOBJECT.md#render3d
inline CollisionVec3 DebugNormalized(const CollisionVec3& v)
{
    float lengthSquared = v.z * v.z + (v.y * v.y + v.x * v.x);
    if (lengthSquared == 1.0f)
        return v;
    float inverseLength = FastInvSqrt(lengthSquared);
    return CollisionVec3(v.x * inverseLength, v.y * inverseLength, v.z * inverseLength);
}

// The render target behind renderContext, as far as Render3D uses it.
class CollisionDebugDevice {
public:
    virtual void DeletingDestructor();
    virtual void BeginScene();
    virtual void EndScene();
    virtual void Blit();
    virtual void LockSurface();
    virtual void UnlockSurface();
    virtual void GetTextureStageState();
    virtual void SetTextureStageState(int stage, int type, int value);
    virtual void SetRenderState(int state, int value, int force);
    virtual void GetRenderState();
    virtual void SetTextureBlend(int mode, int flag);
};

// Like DrawBoxTree, for a polyline tree: at depth 0 a box node is drawn in red
// and a segment leaf as in DrawSegmentTree.
void CollisionObject::DrawSegmentTreeLevel(CollisionTreeNode* node, int depth, const Matrix4* xf)
{
    if (depth == 0) {
        if (node->volume < 0.0f) {
            SetDrawColor(0, 0, 0xff);
        } else {
            SetDrawColor(0xff, 0, 0);
        }
        if (node->volume >= 0.0f) {
            DrawBox(&node->center, &node->halfExtents, xf);
        } else {
            SetDrawColor(0xff, 0, 0xff);
            Vec3 segStart, segEnd;
            const Vec3* ends = &((const CollisionTreeSegment*)node)->end[0];
            DebugTransformPoint(&segStart, ends[0], xf);
            DebugTransformPoint(&segEnd, ends[1], xf);
            DrawMarker(&segStart, 0.25f);
            DrawMarker(&segEnd, 0.25f);
            SetDrawColor(0, 0xff, 0);
            DrawLine(&segStart, &segEnd);
        }
    } else if (node->volume >= 0.0f) {
        DrawSegmentTreeLevel(node->child[0], depth - 1, xf);
        DrawSegmentTreeLevel(node->child[1], depth - 1, xf);
    }
}

// A collision object's frame is GameObject's.
//! order: an identical-code fold, so its place is unknown -> ORIGINAL_UNITS.md#definition-order
int CollisionObject::Tick(float frameTime)
{
    return GameObject::Tick(frameTime);
}

// The collision debug overlay. debugDrawMode 0 draws nothing and 5 adds the
// translucent bounding sphere. A hull or a model draws its trees, a static mesh
// its polyline tree, a sphere a wire sphere, and a capsule its two end spheres
// joined by ten rings along its axis.
//! codegen: the ring step divides by 10.0f -> COLLISIONOBJECT.md#render3d
int CollisionObject::Render3D()
{
    ((CollisionDebugDevice*)renderContext)->SetRenderState(D3DRENDERSTATE_ALPHABLENDENABLE, 0, 0);
    ((CollisionDebugDevice*)renderContext)->SetTextureBlend(D3DTBLEND_COPY, 0);
    ((CollisionDebugDevice*)renderContext)->SetTextureStageState(0, D3DTSS_COLOROP, D3DTOP_DISABLE);
    Vec3 center;
    if (shape && debugDrawMode) {
        if (debugDrawMode == 5) {
            SetDrawRGBA(0, 0xff, 0xff, 0x80);
            BeginAlphaBlend();
            DrawSphere((const Vec3*)&this->boundCenter, boundRadius, 8);
        }
        switch (shapeType) {
        case kShapeHull:
            DrawHull((CollisionHullBody*)shape, debugTreeDepth, debugDrawMode);
            break;
        case kShapeModel:
            DrawModel((CollisionModelBody*)shape, debugTreeDepth, debugDrawMode);
            break;
        case kShapeStaticMesh:
            DrawSegmentTreeLevel((CollisionTreeNode*)((CollisionMeshBody*)shape)->boxTree,
                                 debugTreeDepth, &((CollisionMeshBody*)shape)->bodyTransform);
            DrawSegmentTree((CollisionTreeNode*)((CollisionMeshBody*)shape)->boxTree,
                            &((CollisionMeshBody*)shape)->bodyTransform);
            break;
        case kShapeSphere: {
            SetDrawColor(0xff, 0xff, 0xff);
            CollisionSphereShape* sphere = (CollisionSphereShape*)shape;
            center = *(Vec3*)&sphere->center * sphere->centerScale;
            DebugTransformPoint(&center, center, (Matrix4*)&sphere->transform);
            DrawSphere(&center, sphere->radius * sphere->radiusScale, 8);
            break;
        }
        case kShapeCapsule: {
            SetDrawColor(0xff, 0xff, 0xff);
            CollisionCapsuleShape* capsule = (CollisionCapsuleShape*)shape;
            Vec3 ends[2];
            DebugTransformCapsuleStart(&ends[0], *(Vec3*)&capsule->p0, (Matrix4*)&capsule->transform);
            DebugTransformCapsuleEnd(&ends[1], (Vec3*)&capsule->p1, (Matrix4*)&capsule->transform);
            DrawSphere(&ends[0], capsule->radius, 0x10);
            DrawSphere(&ends[1], ((CollisionCapsuleShape*)shape)->radius, 0x10);
            Vec3 span = ends[1] - ends[0];
            CollisionVec3 axis = DebugNormalized(*(CollisionVec3*)&span);
            Vec3 step = span / 10.0f;
            for (int i = 0; i < 10; i++) {
                Vec3 ring = ends[0] + step * (float)i;
                DrawCircle(&ring, ((CollisionCapsuleShape*)shape)->radius, (Vec3*)&axis, 0x20);
            }
            break;
        }
        }
    }
    queryTouched = 0;
    return GameObject::Render3D();
}

// The overlay's debug keys: 9 and 0 step the tree depth down and up, C cycles the
// draw mode.
int CollisionObject::OnControlPress(ControlEvent* a, InputButtonState* b)
{
    if (TestInputEvent(DIK_9, 0, a, kModifierDebug)) {
        debugTreeDepth--;
        if (debugTreeDepth < 0)
            debugTreeDepth = 0;
    }
    if (TestInputEvent(DIK_0, 0, a, kModifierDebug))
        debugTreeDepth++;
    if (TestInputEvent(DIK_C, 0, a, kModifierDebug)) {
        debugDrawMode++;
        if (debugDrawMode > 7)
            debugDrawMode = 0;
    }
    return GameObject::OnControlPress(a, b);
}

// The first scratch entry the next StoreHitResult sums.
int g_CollisionScratchHits;
void SetCollisionBoxResult(CollisionBoxResult* record);

// Clears the hit state and readies the contact record the shape tests fill. The
// record is allocated on first use.
void CollisionObject::ResetHitState()
{
    hasContact = 0;
    g_CollisionScratchCount = 0;
    g_CollisionScratchHits = 0;
    switch (shapeType) {
    case kShapeHull: {
        if (contactRecord == NULL)
            contactRecord = operator new(0x2c, __FILE__, 843);
        SetCollisionBoxResult((CollisionBoxResult*)contactRecord);
        CollisionSweepQuery* record = (CollisionSweepQuery*)contactRecord;
        *(Vec3*)&record->contactOffset = Vec3(0.0f, 0.0f, 0.0f);
        *(Vec3*)&record->contactNormal = Vec3(0.0f, 0.0f, 0.0f);
        record->contactCount = 0;
        *(float*)&record->fraction = 1.0f;
        break;
    }
    case kShapeModel: {
        if (contactRecord == NULL)
            contactRecord = operator new(0x2c, __FILE__, 858);
        SetCollisionBoxResult((CollisionBoxResult*)contactRecord);
        CollisionSweepQuery* record = (CollisionSweepQuery*)contactRecord;
        *(Vec3*)&record->contactOffset = Vec3(0.0f, 0.0f, 0.0f);
        *(Vec3*)&record->contactNormal = Vec3(0.0f, 0.0f, 0.0f);
        record->contactCount = 0;
        *(float*)&record->fraction = 1.0f;
        break;
    }
    case kShapeStaticMesh: {
        if (contactRecord == NULL)
            contactRecord = operator new(0x14, __FILE__, 873);
        SetCollisionBoxResult((CollisionBoxResult*)contactRecord);
        int* record = (int*)contactRecord;
        record[1] = 0;
        *(float*)&record[0] = 1.0f;
        break;
    }
    }
}

// v normalised; a unit vector comes back as it is.
//! codegen: y, x and z read first, and the bracketed sum -> COLLISIONOBJECT.md#storehitresult
static inline Vec3 ContactNormalized(const Vec3& v)
{
    float y = v.y, x = v.x, z = v.z;
    float lengthSquared = z * z + (x * x + y * y);
    if (lengthSquared == 1.0f)
        return v;
    float inverseLength = FastInvSqrt(lengthSquared);
    return Vec3(inverseLength * v.x, inverseLength * v.y, inverseLength * v.z);
}

// After a hull or model test: sets hitPoint from the contact record, and sets
// hitNormal and the record's normal to the normalised sum of the scratch normals
// this test added.
//! codegen: the sum through Vec3's += -> COLLISIONOBJECT.md#storehitresult
void CollisionObject::StoreHitResult()
{
    if ((unsigned int)shapeType > kShapeModel)
        return;
    CollisionSweepQuery* record = (CollisionSweepQuery*)contactRecord;
    hitPoint = record->contact;
    Vec3* sum = (Vec3*)&record->contactNormal;
    *sum = Vec3(0.0f, 0.0f, 0.0f);
    for (int i = g_CollisionScratchHits; i < g_CollisionScratchCount; i++) {
        *sum += *(Vec3*)&g_CollisionScratchPoints[i];
    }
    Vec3 normal = ContactNormalized(*sum);
    *sum = normal;
    *(Vec3*)&hitNormal = normal;
    g_CollisionScratchHits = g_CollisionScratchCount;
}

// Like StoreHitResult for the record only: normalises the summed scratch normals
// into the record, then pushes the record's contact offset out along its own
// direction by 0.075.
void CollisionObject::StoreHitNormal()
{
    if ((unsigned int)shapeType > kShapeModel)
        return;
    CollisionSweepQuery* record = (CollisionSweepQuery*)contactRecord;
    Vec3* sum = (Vec3*)&record->contactNormal;
    *sum = Vec3(0.0f, 0.0f, 0.0f);
    if (g_CollisionScratchCount > 0) {
        for (int i = 0; i < g_CollisionScratchCount; i++) {
            *sum += *(Vec3*)&g_CollisionScratchPoints[i];
        }
        *sum = ContactNormalized(*sum);
    }
    Vec3* offset = (Vec3*)&record->contactOffset;
    Vec3 direction = ContactNormalized(*offset);
    Vec3 push = Vec3(direction.x * 0.075f, direction.y * 0.075f, direction.z * 0.075f);
    offset->x += push.x;
    offset->y += push.y;
    offset->z += push.z;
}

// A vector with an inline constructor, for the minimum and maximum below.
//! codegen: the inline constructor -> COLLISIONOBJECT.md#collisionvec3min
struct CollisionInlineVec3 {
    float x, y, z;
    CollisionInlineVec3(float x_, float y_, float z_) : x(x_), y(y_), z(z_) {}
};

// Componentwise minimum.
//! order: before UpdateModelBounds, which needs the declaration -> ORIGINAL_UNITS.md#definition-order
CollisionInlineVec3 CollisionVec3Min(const CollisionVec3& a, const CollisionVec3& b)
{
    return CollisionInlineVec3(a.x < b.x ? a.x : b.x, a.y < b.y ? a.y : b.y, a.z < b.z ? a.z : b.z);
}

// Componentwise maximum.
//! order: before UpdateModelBounds, which needs the declaration -> ORIGINAL_UNITS.md#definition-order
CollisionInlineVec3 CollisionVec3Max(const CollisionVec3& a, const CollisionVec3& b)
{
    return CollisionInlineVec3(a.x > b.x ? a.x : b.x, a.y > b.y ? a.y : b.y, a.z > b.z ? a.z : b.z);
}

// Inverts a rigid transform in place.
//! codegen: InvertRigidTransform written inline -> COLLISIONOBJECT.md#inline-copies
static inline void CollisionInvertRigidInPlace(Matrix4* m)
{
    float t;
    t = m->_12; m->_12 = m->_21; m->_21 = t;
    t = m->_13; m->_13 = m->_31; m->_31 = t;
    t = m->_23; m->_23 = m->_32; m->_32 = t;
    CollisionVec3 p;
    p.x = -((m->_43 * m->_31 + m->_42 * m->_21) + m->_41 * m->_11);
    p.y = -((m->_42 * m->_22 + m->_41 * m->_12) + m->_43 * m->_32);
    p.z = -((m->_43 * m->_33 + m->_42 * m->_23) + m->_41 * m->_13);
    m->_41 = p.x;
    m->_42 = p.y;
    m->_43 = p.z;
}

// v * m, without the translation, for the bounds refit.
static inline void CollisionRotateInline(Vec3* out, Vec3 v, const Matrix4* m)
{
    out->x = v.x * m->_11 + v.y * m->_21 + v.z * m->_31;
    out->y = v.x * m->_12 + v.y * m->_22 + v.z * m->_32;
    out->z = v.x * m->_13 + v.y * m->_23 + v.z * m->_33;
}

// Refits the model's bounds around its enabled elements, in the model's frame,
// after keeping the old bounds in prevCenter and prevHalfExtents. Each element's
// box is turned into the model frame axis by axis, so its extent is the sum of
// the absolute components. The first element starts the running minimum and
// maximum, and the others extend them.
//! nonmatching -> COLLISIONOBJECT.md#updatemodelbounds
void CollisionObject::UpdateModelBounds()
{
    CollisionModelBody* model = (CollisionModelBody*)shape;
    model->prevCenter = model->center;
    model->prevHalfExtents = model->halfExtents;
    Matrix4 inv = model->bodyTransform;
    CollisionInvertRigidInPlace(&inv);
    const Matrix4* toModel = &inv;
    Vec3 minBound;
    Vec3 maxBound;
    if (model->elementCount > 0) {
        int i = 0;
        do {
            if (!model->elementEnabled[i])
                continue;
            CollisionHullBody* element = &model->elements[i];
            Vec3 ax = Vec3(element->triangleTree->halfExtents.x, 0.0f, 0.0f);
            Vec3 ay = Vec3(0.0f, element->triangleTree->halfExtents.y, 0.0f);
            Vec3 az = Vec3(0.0f, 0.0f, element->triangleTree->halfExtents.z);
            CollisionRotateInline(&ax, ax, &element->worldTransform);
            CollisionRotateInline(&ax, ax, toModel);
            CollisionRotateInline(&ay, ay, &element->worldTransform);
            CollisionRotateInline(&ay, ay, toModel);
            CollisionRotateInline(&az, az, &element->worldTransform);
            CollisionRotateInline(&az, az, toModel);
            Vec3 extent;
            extent.x = CollisionAbs(ax.x) + CollisionAbs(ay.x) + CollisionAbs(az.x);
            extent.y = CollisionAbs(ax.y) + CollisionAbs(ay.y) + CollisionAbs(az.y);
            extent.z = CollisionAbs(ax.z) + CollisionAbs(ay.z) + CollisionAbs(az.z);
            Vec3 center;
            DebugTransformPoint(&center, *(Vec3*)&element->triangleTree->center, &element->worldTransform);
            DebugTransformPoint(&center, center, toModel);
            if (i != 0) {
                Vec3 lo = center - extent;
                *(CollisionInlineVec3*)&minBound = CollisionVec3Min(*(CollisionVec3*)&minBound, *(CollisionVec3*)&lo);
                *(CollisionInlineVec3*)&maxBound = CollisionVec3Max(*(CollisionVec3*)&maxBound, *(CollisionVec3*)&(center + extent));
            } else {
                minBound = center - extent;
                maxBound = center + extent;
            }
        } while (++i < model->elementCount);
    }
    *(Vec3*)&model->center = (minBound + maxBound) * 0.5f;
    *(Vec3*)&model->halfExtents = (maxBound - minBound) * 0.5f;
}

// out = b * a, as CollisionMatrixMultiply, for SetTransform's hull case.
//! codegen: the bracketing is the addition order -> COLLISIONOBJECT.md#settransform
static inline void CollisionMatrixMultiplyInline(Matrix4* out, const Matrix4* a, const Matrix4* b)
{
    out->_11 = (a->_41 * b->_14) + ((b->_11 * a->_11) + ((b->_12 * a->_21) + (b->_13 * a->_31)));
    out->_12 = (b->_12 * a->_22) + ((a->_42 * b->_14) + ((b->_13 * a->_32) + (b->_11 * a->_12)));
    out->_13 = (b->_13 * a->_33) + ((b->_11 * a->_13) + ((b->_12 * a->_23) + (a->_43 * b->_14)));
    out->_14 = (b->_14 * a->_44) + ((b->_12 * a->_24) + ((b->_13 * a->_34) + (b->_11 * a->_14)));
    out->_21 = (b->_21 * a->_11) + ((b->_23 * a->_31) + ((b->_22 * a->_21) + (b->_24 * a->_41)));
    out->_22 = (a->_32 * b->_23) + ((a->_42 * b->_24) + ((b->_21 * a->_12) + (a->_22 * b->_22)));
    out->_23 = (b->_21 * a->_13) + ((a->_33 * b->_23) + ((a->_43 * b->_24) + (b->_22 * a->_23)));
    out->_24 = (b->_22 * a->_24) + ((b->_23 * a->_34) + ((b->_24 * a->_44) + (b->_21 * a->_14)));
    out->_31 = (b->_31 * a->_11) + ((b->_33 * a->_31) + ((b->_32 * a->_21) + (b->_34 * a->_41)));
    out->_32 = (a->_32 * b->_33) + ((a->_42 * b->_34) + ((b->_31 * a->_12) + (a->_22 * b->_32)));
    out->_33 = (b->_31 * a->_13) + ((a->_33 * b->_33) + ((a->_43 * b->_34) + (b->_32 * a->_23)));
    out->_34 = (b->_32 * a->_24) + ((b->_33 * a->_34) + ((b->_34 * a->_44) + (b->_31 * a->_14)));
    out->_41 = (b->_41 * a->_11) + ((b->_43 * a->_31) + ((b->_42 * a->_21) + (b->_44 * a->_41)));
    out->_42 = (a->_32 * b->_43) + ((a->_42 * b->_44) + ((b->_41 * a->_12) + (a->_22 * b->_42)));
    out->_43 = (b->_41 * a->_13) + ((a->_33 * b->_43) + ((a->_43 * b->_44) + (b->_42 * a->_23)));
    out->_44 = (b->_42 * a->_24) + ((b->_43 * a->_34) + ((b->_44 * a->_44) + (b->_41 * a->_14)));
}

// v * m plus the translation, the products summed first, for SetTransform's hull
// case.
//! codegen: written out where the other cases call -> COLLISIONOBJECT.md#settransform
static inline void CollisionTransformPointInline(Vec3* out, const Vec3& v, const Matrix4* m)
{
    out->x = (v.x * m->_11 + v.y * m->_21 + v.z * m->_31) + m->_41;
    out->y = (v.x * m->_12 + v.y * m->_22 + v.z * m->_32) + m->_42;
    out->z = (v.x * m->_13 + v.y * m->_23 + v.z * m->_33) + m->_43;
}

// Length of v; a unit vector skips the square root.
//! codegen: written out around the dot product call -> COLLISIONOBJECT.md#settransform
static inline float CollisionLengthInline(const Vec3& v)
{
    float s = Vec3DotCall(&v, &v);
    return s == 1.0f ? 1.0f : FastSqrt(s);
}

// Places the shape with the body transform m.
//   hull:    the old body transform goes to prevBodyTransform, worldTransform is
//            localTransform * m and motionTransform is prev * inverse(m). The
//            bounding sphere is the tree's box moved by the motion and then by m.
//   model:   the same for the model and, with the body transforms of their scene
//            nodes, for every element; then the bounds are refitted and the
//            sphere comes from them.
//   mesh:    m is stored; the sphere is the tree's box.
//   sphere:  the sphere's own centre and radius, through its transform.
//   capsule: nothing.
//! nonmatching -> COLLISIONOBJECT.md#settransform
void CollisionObject::SetTransform(const Matrix4* m)
{
    switch (shapeType) {
    case kShapeHull: {
        CollisionHullBody* hull = (CollisionHullBody*)shape;
        CollisionVec3* boundCenter = &this->boundCenter;
        Matrix4* prev = &hull->prevBodyTransform;
        Matrix4* body = &hull->bodyTransform;
        *prev = *body;
        *body = *m;
        CollisionMatrixMultiplyInline(&hull->worldTransform, m, &hull->localTransform);
        CollisionRelativeTransform(&hull->motionTransform, m, prev);
        *boundCenter = hull->triangleTree->center;
        Vec3 half = *(Vec3*)&hull->triangleTree->halfExtents;
        MoveBox((Vec3*)boundCenter, &half, &hull->motionTransform);
        boundRadius = CollisionLengthInline(half);
        Vec3 c = *(Vec3*)boundCenter;
        CollisionTransformPointInline((Vec3*)boundCenter, c, body);
        break;
    }
    case kShapeModel: {
        CollisionModelBody* model = (CollisionModelBody*)shape;
        model->prevBodyTransform = model->bodyTransform;
        model->bodyTransform = *m;
        CollisionRelativeTransform(&model->motionTransform, m, &model->prevBodyTransform);
        for (int i = 0; i < model->elementCount; i++) {
            CollisionHullBody* e = &model->elements[i];
            e->prevBodyTransform = e->bodyTransform;
            reinterpret_cast<SoultreeObject*>(e->sceneNode)->GetMatrixIn(NULL, &e->bodyTransform);
            CollisionMatrixMultiply(&e->worldTransform, &e->bodyTransform, &e->localTransform);
            CollisionRelativeTransform(&e->motionTransform, &e->bodyTransform, &e->prevBodyTransform);
        }
        UpdateModelBounds();
        CollisionVec3* boundCenter = &this->boundCenter;
        *boundCenter = model->center;
        Vec3 half = *(Vec3*)&model->halfExtents;
        MoveBox((Vec3*)boundCenter, &half, &model->motionTransform);
        boundRadius = CollisionLengthInline(half);
        Vec3TransformPoint(reinterpret_cast<Vec3*>(boundCenter), reinterpret_cast<const Vec3&>(*boundCenter),
            &model->bodyTransform);
        break;
    }
    case kShapeStaticMesh: {
        CollisionMeshBody* mesh = (CollisionMeshBody*)shape;
        mesh->bodyTransform = *m;
        CollisionVec3* boundCenter = &this->boundCenter;
        *boundCenter = mesh->boxTree->center;
        CollisionVec3 half = mesh->boxTree->halfExtents;
        boundRadius = CollisionLength(&half);
        Vec3TransformPoint(reinterpret_cast<Vec3*>(boundCenter), reinterpret_cast<const Vec3&>(*boundCenter),
            &mesh->bodyTransform);
        break;
    }
    case kShapeCapsule:
        break;
    case kShapeSphere: {
        CollisionSphereShape* sphere = (CollisionSphereShape*)shape;
        CollisionVec3* boundCenter = &this->boundCenter;
        *boundCenter = sphere->center;
        boundRadius = sphere->radius;
        Vec3TransformPoint(reinterpret_cast<Vec3*>(boundCenter), reinterpret_cast<const Vec3&>(*boundCenter),
            (const Matrix4*)&sphere->transform);
        break;
    }
    }
}

// Length of v; a unit vector skips the square root.
//! codegen: the squares written out -> COLLISIONOBJECT.md#collisionlength
float CollisionLength(const CollisionVec3* v)
{
    float s = (v->x * v->x + v->y * v->y) + v->z * v->z;
    return s == 1.0f ? 1.0f : FastSqrt(s);
}

// SetTransform with the body transform of the shape's scene node.
void CollisionObject::SyncTransformFromNode()
{
    Matrix4 m;
    switch (shapeType) {
    case kShapeHull:
        reinterpret_cast<SoultreeObject*>(((CollisionHullBody*)shape)->sceneNode)->GetMatrixIn(NULL, &m);
        SetTransform(&m);
        break;
    case kShapeModel:
        reinterpret_cast<SoultreeObject*>(((CollisionModelBody*)shape)->sceneNode)->GetMatrixIn(NULL, &m);
        SetTransform(&m);
        break;
    case kShapeStaticMesh:
        reinterpret_cast<SoultreeObject*>(((CollisionMeshBody*)shape)->sceneNode)->GetMatrixIn(NULL, &m);
        SetTransform(&m);
        break;
    case kShapeSphere:
        SetTransform(NULL);
        break;
    }
}

void CollisionObject::UpdatePlacement()
{
    SyncTransformFromNode();
    if (g_collisionQuadTree && useBroadphase)
        UpdateQuadtreeCell();
}

// UpdatePlacement twice. SetTransform moves the current body transform into the
// previous one, so the second pass leaves no motion between them (callers use it
// after teleporting a body).
void CollisionObject::SnapPlacement()
{
    UpdatePlacement();
    UpdatePlacement();
}

// The translation row of the payload's body transform.
void CollisionObject::GetShapePosition(CollisionVec3* out)
{
    switch (shapeType) {
    case kShapeHull:
        {
            CollisionHullBody* hull = (CollisionHullBody*)shape;
            out->x = hull->bodyTransform._41;
            out->y = hull->bodyTransform._42;
            out->z = hull->bodyTransform._43;
        }
        break;
    case kShapeModel:
        {
            CollisionModelBody* model = (CollisionModelBody*)shape;
            out->x = model->bodyTransform._41;
            out->y = model->bodyTransform._42;
            out->z = model->bodyTransform._43;
        }
        break;
    case kShapeStaticMesh:
        {
            CollisionMeshBody* mesh = (CollisionMeshBody*)shape;
            out->x = mesh->bodyTransform._41;
            out->y = mesh->bodyTransform._42;
            out->z = mesh->bodyTransform._43;
        }
        break;
    }
}

void CollisionObject::UpdateQuadtreeCell()
{
    CollisionVec3 maxBounds;
    CollisionVec3 minBounds;
    GetWorldBounds(&minBounds, &maxBounds);
    unsigned int code = g_collisionQuadTree->ComputeCode(minBounds.x, minBounds.z, maxBounds.x, maxBounds.z);
    if (code != (unsigned int)quadtreeCell) {
        g_collisionQuadTree->Remove(this, quadtreeCell);
        quadtreeCell = code;
        g_collisionQuadTree->Insert(this, code, minBounds.y, maxBounds.y);
    }
}

// r = d * m for the 3x3 blocks.
inline void CollisionMul3x3(float r[3][3], const float d[3][3], const Matrix4& m)
{
    r[0][0] = d[0][0] * m.m[0][0] + d[0][1] * m.m[1][0] + d[0][2] * m.m[2][0];
    r[0][1] = d[0][0] * m.m[0][1] + d[0][1] * m.m[1][1] + d[0][2] * m.m[2][1];
    r[0][2] = d[0][0] * m.m[0][2] + d[0][1] * m.m[1][2] + d[0][2] * m.m[2][2];
    r[1][0] = d[1][0] * m.m[0][0] + d[1][1] * m.m[1][0] + d[1][2] * m.m[2][0];
    r[1][1] = d[1][0] * m.m[0][1] + d[1][1] * m.m[1][1] + d[1][2] * m.m[2][1];
    r[1][2] = d[1][0] * m.m[0][2] + d[1][1] * m.m[1][2] + d[1][2] * m.m[2][2];
    r[2][0] = d[2][0] * m.m[0][0] + d[2][1] * m.m[1][0] + d[2][2] * m.m[2][0];
    r[2][1] = d[2][0] * m.m[0][1] + d[2][1] * m.m[1][1] + d[2][2] * m.m[2][1];
    r[2][2] = d[2][0] * m.m[0][2] + d[2][1] * m.m[1][2] + d[2][2] * m.m[2][2];
}

// The world box around this object's box (Arvo's transformed box): the centre is
// moved by m, and each half extent of the result is the sum of the box's half
// extents times the absolute matrix entries.
//! retail-quirk: other shape types leave c, h and m unset -> COLLISIONOBJECT.md#getworldbounds
void CollisionObject::GetWorldBounds(CollisionVec3* outMin, CollisionVec3* outMax)
{
    Matrix4 m;
    const CollisionVec3* c;
    const CollisionVec3* h;
    switch (shapeType) {
    case kShapeHull: {
        CollisionHullBody* hull = (CollisionHullBody*)shape;
        c = &hull->triangleTree->center;
        h = &hull->triangleTree->halfExtents;
        m = hull->worldTransform;
        break;
    }
    case kShapeModel: {
        CollisionModelBody* model = (CollisionModelBody*)shape;
        c = &model->center;
        h = &model->halfExtents;
        m = model->bodyTransform;
        break;
    }
    case kShapeStaticMesh: {
        CollisionMeshBody* mesh = (CollisionMeshBody*)shape;
        c = &mesh->boxTree->center;
        h = &mesh->boxTree->halfExtents;
        m = mesh->bodyTransform;
        break;
    }
    }
    // diag(half), a row at a time
    float hm[3][3];
    Vec3* rows = reinterpret_cast<Vec3*>(hm);
    rows[0] = Vec3(h->x, 0.0f, 0.0f);
    rows[1] = Vec3(0.0f, h->y, 0.0f);
    rows[2] = Vec3(0.0f, 0.0f, h->z);
    CollisionVec3 center = CollisionTransformPoint(*c, &m);
    float r[3][3];
    CollisionMul3x3(r, hm, m);
    float ex = CollisionAbs(r[0][0]) + CollisionAbs(r[1][0]) + CollisionAbs(r[2][0]);
    float ey = CollisionAbs(r[0][1]) + CollisionAbs(r[1][1]) + CollisionAbs(r[2][1]);
    float ez = CollisionAbs(r[0][2]) + CollisionAbs(r[1][2]) + CollisionAbs(r[2][2]);
    outMin->x = center.x - ex;
    outMin->y = center.y - ey;
    outMin->z = center.z - ez;
    outMax->x = center.x + ex;
    outMax->y = center.y + ey;
    outMax->z = center.z + ez;
}

// Runs the shape test against `other` if the two may collide. `other` must be
// another object, collidable and enabled, and each side's ignore list must let
// the other through: with ignoreListMode 1 the list names the objects to ignore,
// with 0 the only objects to collide with.
//! codegen: a found flag, and the list read inside the loop -> COLLISIONOBJECT.md#testagainst
int CollisionObject::TestAgainst(CollisionObject* other)
{
    if (other == this)
        return 0;
    if (other->collidable == 0)
        return 0;
    if ((other->isEnabled) == 0)
        return 0;

    if (ignoreCount > 0) {
        int found = 0;
        for (int i = 0; i < ignoreCount; i++) {
            if ((CollisionObject*)((int**)ignoreList)[i] == other) {
                found = 1;
                break;
            }
        }
        if (found) {
            if (ignoreListMode == 1)
                return 0;
        } else if (ignoreListMode == 0) {
            return 0;
        }
    }
    if (other->ignoreCount > 0) {
        int found = 0;
        for (int i = 0; i < other->ignoreCount; i++) {
            if ((CollisionObject*)((int**)other->ignoreList)[i] == this) {
                found = 1;
                break;
            }
        }
        if (found) {
            if (other->ignoreListMode == 1)
                return 0;
        } else if (other->ignoreListMode == 0) {
            return 0;
        }
    }

    switch (shapeType) {
    case kShapeHull:
        return TestHullAgainst(other);
    case kShapeModel:
        return TestModelAgainst(other);
    case kShapeStaticMesh:
        return TestMeshAgainst(other);
    }
    return 0;
}

// out = b * a for row vectors: out[i][j] is the sum of b[i][k] * a[k][j].
void CollisionMatrixMultiply(Matrix4* out, const Matrix4* a, const Matrix4* b)
{
    out->m[0][0] = b->m[0][0] * a->m[0][0] + b->m[0][1] * a->m[1][0] +
                   b->m[0][2] * a->m[2][0] + b->m[0][3] * a->m[3][0];
    out->m[0][1] = b->m[0][0] * a->m[0][1] + b->m[0][1] * a->m[1][1] +
                   b->m[0][2] * a->m[2][1] + b->m[0][3] * a->m[3][1];
    out->m[0][2] = b->m[0][0] * a->m[0][2] + b->m[0][1] * a->m[1][2] +
                   b->m[0][2] * a->m[2][2] + b->m[0][3] * a->m[3][2];
    out->m[0][3] = b->m[0][0] * a->m[0][3] + b->m[0][1] * a->m[1][3] +
                   b->m[0][2] * a->m[2][3] + b->m[0][3] * a->m[3][3];
    out->m[1][0] = b->m[1][0] * a->m[0][0] + b->m[1][1] * a->m[1][0] +
                   b->m[1][2] * a->m[2][0] + b->m[1][3] * a->m[3][0];
    out->m[1][1] = b->m[1][0] * a->m[0][1] + b->m[1][1] * a->m[1][1] +
                   b->m[1][2] * a->m[2][1] + b->m[1][3] * a->m[3][1];
    out->m[1][2] = b->m[1][0] * a->m[0][2] + b->m[1][1] * a->m[1][2] +
                   b->m[1][2] * a->m[2][2] + b->m[1][3] * a->m[3][2];
    out->m[1][3] = b->m[1][0] * a->m[0][3] + b->m[1][1] * a->m[1][3] +
                   b->m[1][2] * a->m[2][3] + b->m[1][3] * a->m[3][3];
    out->m[2][0] = b->m[2][0] * a->m[0][0] + b->m[2][1] * a->m[1][0] +
                   b->m[2][2] * a->m[2][0] + b->m[2][3] * a->m[3][0];
    out->m[2][1] = b->m[2][0] * a->m[0][1] + b->m[2][1] * a->m[1][1] +
                   b->m[2][2] * a->m[2][1] + b->m[2][3] * a->m[3][1];
    out->m[2][2] = b->m[2][0] * a->m[0][2] + b->m[2][1] * a->m[1][2] +
                   b->m[2][2] * a->m[2][2] + b->m[2][3] * a->m[3][2];
    out->m[2][3] = b->m[2][0] * a->m[0][3] + b->m[2][1] * a->m[1][3] +
                   b->m[2][2] * a->m[2][3] + b->m[2][3] * a->m[3][3];
    out->m[3][0] = b->m[3][0] * a->m[0][0] + b->m[3][1] * a->m[1][0] +
                   b->m[3][2] * a->m[2][0] + b->m[3][3] * a->m[3][0];
    out->m[3][1] = b->m[3][0] * a->m[0][1] + b->m[3][1] * a->m[1][1] +
                   b->m[3][2] * a->m[2][1] + b->m[3][3] * a->m[3][1];
    out->m[3][2] = b->m[3][0] * a->m[0][2] + b->m[3][1] * a->m[1][2] +
                   b->m[3][2] * a->m[2][2] + b->m[3][3] * a->m[3][2];
    out->m[3][3] = b->m[3][0] * a->m[0][3] + b->m[3][1] * a->m[1][3] +
                   b->m[3][2] * a->m[2][3] + b->m[3][3] * a->m[3][3];
}

// ---------------------------------------------------------------------------
// Hull tests. TreeTreeQuery leaves its contact points in g_CollisionScratchPoints
// and counts its hits in the query's contactCount; the tests then bring the
// results back into world space.
// ---------------------------------------------------------------------------

// m * v, v * m and v * m plus the translation, for row-vector matrices.
//! order: these three are identical-code folds, so their place is unknown -> ORIGINAL_UNITS.md#definition-order
inline void CollisionRotateRowsTo(CollisionVec3* out, CollisionVec3 v, const Matrix4* m)
{
    out->x = v.x * m->m[0][0] + v.y * m->m[0][1] + v.z * m->m[0][2];
    out->y = v.x * m->m[1][0] + v.y * m->m[1][1] + v.z * m->m[1][2];
    out->z = v.x * m->m[2][0] + v.y * m->m[2][1] + v.z * m->m[2][2];
}

inline void CollisionRotateColsTo(CollisionVec3* out, CollisionVec3 v, const Matrix4* m)
{
    out->x = v.x * m->m[0][0] + v.y * m->m[1][0] + v.z * m->m[2][0];
    out->y = v.x * m->m[0][1] + v.y * m->m[1][1] + v.z * m->m[2][1];
    out->z = v.x * m->m[0][2] + v.y * m->m[1][2] + v.z * m->m[2][2];
}

inline void CollisionTransformPointTo(CollisionVec3* out, CollisionVec3 v, const Matrix4* m)
{
    out->x = v.x * m->m[0][0] + v.y * m->m[1][0] + v.z * m->m[2][0] + m->m[3][0];
    out->y = v.x * m->m[0][1] + v.y * m->m[1][1] + v.z * m->m[2][1] + m->m[3][1];
    out->z = v.x * m->m[0][2] + v.y * m->m[1][2] + v.z * m->m[2][2] + m->m[3][2];
}

// v * s, the three products made before the result is filled.
//! codegen: the products before the stores -> COLLISIONOBJECT.md#hullvshull
inline CollisionVec3 CollisionScaledProducts(const CollisionVec3& v, float s)
{
    float x = v.x * s;
    float y = v.y * s;
    float z = v.z * s;
    CollisionVec3 r;
    r.x = x;
    r.y = y;
    r.z = z;
    return r;
}

// Hull a against hull b; a swept hull goes to HullVsHullSwept. The query vectors
// and the scratch points are turned into b's frame and the box test runs; a hit's
// contact point is averaged over contactCount and moved back. The vectors and the
// points always go back.
//! codegen: the named copy of the contact normal -> COLLISIONOBJECT.md#hullvshull
int CollisionObject::HullVsHull(CollisionHullBody* a, CollisionHullBody* b, CollisionSweepQuery* q)
{
    if (a->swept)
        return HullVsHullSwept(a, b, q);

    CollisionRotateRowsTo(&q->contactOffset, q->contactOffset, &b->worldTransform);
    CollisionVec3 normal = q->contactNormal;
    CollisionRotateRowsTo(&q->contactNormal, normal, &b->worldTransform);
    CollisionVec3 zero;
    zero.x = 0.0f;
    zero.y = 0.0f;
    zero.z = 0.0f;
    q->contact = zero;
    q->contactCount = 0;
    for (int i = 0; i < g_CollisionScratchCount; i++)
        CollisionRotateRowsTo(&g_CollisionScratchPoints[i], g_CollisionScratchPoints[i], &b->worldTransform);

    int hit = TreeTreeQuery(reinterpret_cast<QueryTreeNode*>(a->pointTree),
        reinterpret_cast<QueryTreeNode*>(b->triangleTree), &a->worldTransform, &b->worldTransform, 2,
        reinterpret_cast<Vec3*>(b->vertices), &a->motionTransform);
    if (hit) {
        float invCount = 1.0f / q->contactCount;
        q->contact = CollisionScaledProducts(q->contact, invCount);
        CollisionTransformPointTo(&q->contact, q->contact, &b->worldTransform);
    }
    CollisionRotateColsTo(&q->contactOffset, q->contactOffset, &b->worldTransform);
    CollisionRotateColsTo(&q->contactNormal, q->contactNormal, &b->worldTransform);
    for (int j = 0; j < g_CollisionScratchCount; j++)
        Vec3TransformNormal(reinterpret_cast<Vec3*>(&g_CollisionScratchPoints[j]),
            reinterpret_cast<const Vec3&>(g_CollisionScratchPoints[j]), &b->worldTransform);
    return hit;
}

// -v and v * s, through CollisionVec3's constructor.
inline CollisionVec3 operator-(const CollisionVec3& v)
{
    return CollisionVec3(-v.x, -v.y, -v.z);
}

inline CollisionVec3 CollisionScaled(const CollisionVec3& v, float s)
{
    return CollisionVec3(v.x * s, v.y * s, v.z * s);
}

// m * -v, in place.
//! codegen: grouped rows, for HullVsHullSwept -> COLLISIONOBJECT.md#hullvshullswept
inline void CollisionRotateRowsNegated(CollisionVec3* v, const Matrix4* m)
{
    float x = -v->x;
    float y = -v->y;
    float z = -v->z;
    v->x = (z * m->m[0][2] + y * m->m[0][1]) + x * m->m[0][0];
    v->y = (z * m->m[1][2] + y * m->m[1][1]) + x * m->m[1][0];
    v->z = (z * m->m[2][2] + y * m->m[2][1]) + x * m->m[2][0];
}

// Swept hull test; a is the moving hull. The scratch points left from the last
// test are turned by a's transform, the query vectors are negated and turned into
// a's frame, b's frame relative to a's current and previous body transforms goes
// into b's relativeFrame, and the box test runs with b first. A hit's contact is
// averaged and moved by a's transform; the vectors and the points always go back.
//! nonmatching -> COLLISIONOBJECT.md#hullvshullswept
int CollisionObject::HullVsHullSwept(CollisionHullBody* a, CollisionHullBody* b, CollisionSweepQuery* q)
{
    for (int i = 0; i < g_CollisionScratchCount; i++)
        CollisionRotateRowsTo(&g_CollisionScratchPoints[i], g_CollisionScratchPoints[i], &a->worldTransform);
    const Matrix4* xf = &a->worldTransform;
    CollisionRotateRowsNegated(&q->contactOffset, xf);
    CollisionRotateRowsNegated(&q->contactNormal, &a->worldTransform);
    CollisionVec3 zero;
    zero.x = 0.0f;
    zero.y = 0.0f;
    zero.z = 0.0f;
    q->contact = zero;
    q->contactCount = 0;
    CollisionRelativeFrame(&b->relativeFrame, &b->worldTransform, &a->bodyTransform, &a->prevBodyTransform);

    int hit;
    if (!TreeTreeQuery(reinterpret_cast<QueryTreeNode*>(b->pointTree),
        reinterpret_cast<QueryTreeNode*>(a->triangleTree), &b->worldTransform, xf, 2,
        reinterpret_cast<Vec3*>(a->vertices), &b->relativeFrame))
        hit = 0;
    else {
        hit = 1;
        float s = 1.0f / q->contactCount;
        q->contact = CollisionScaled(q->contact, s);
        CollisionTransformPointTo(&q->contact, q->contact, &a->worldTransform);
    }
    Vec3TransformNormal(reinterpret_cast<Vec3*>(&q->contactOffset),
        reinterpret_cast<const Vec3&>(-q->contactOffset), &a->worldTransform);
    Vec3TransformNormal(reinterpret_cast<Vec3*>(&q->contactNormal),
        reinterpret_cast<const Vec3&>(-q->contactNormal), &a->worldTransform);
    for (int j = 0; j < g_CollisionScratchCount; j++)
        Vec3TransformNormal(reinterpret_cast<Vec3*>(&g_CollisionScratchPoints[j]),
            reinterpret_cast<const Vec3&>(g_CollisionScratchPoints[j]), &a->worldTransform);
    return hit;
}

// MatrixMultiply written out, with its operands by value: *out = b * a.
//! codegen: written out where the other tests call -> COLLISIONOBJECT.md#hullvsmodel
static inline void MatrixMultiplyInline(Matrix4* out, Matrix4 a, Matrix4 b)
{
    out->_11 = a._11 * b._11 + a._21 * b._12 + a._31 * b._13 + a._41 * b._14;
    out->_12 = a._12 * b._11 + a._22 * b._12 + a._32 * b._13 + a._42 * b._14;
    out->_13 = a._13 * b._11 + a._23 * b._12 + a._33 * b._13 + a._43 * b._14;
    out->_14 = a._14 * b._11 + a._24 * b._12 + a._34 * b._13 + a._44 * b._14;
    out->_21 = a._11 * b._21 + a._21 * b._22 + a._31 * b._23 + a._41 * b._24;
    out->_22 = a._12 * b._21 + a._22 * b._22 + a._32 * b._23 + a._42 * b._24;
    out->_23 = a._13 * b._21 + a._23 * b._22 + a._33 * b._23 + a._43 * b._24;
    out->_24 = a._14 * b._21 + a._24 * b._22 + a._34 * b._23 + a._44 * b._24;
    out->_31 = a._11 * b._31 + a._21 * b._32 + a._31 * b._33 + a._41 * b._34;
    out->_32 = a._12 * b._31 + a._22 * b._32 + a._32 * b._33 + a._42 * b._34;
    out->_33 = a._13 * b._31 + a._23 * b._32 + a._33 * b._33 + a._43 * b._34;
    out->_34 = a._14 * b._31 + a._24 * b._32 + a._34 * b._33 + a._44 * b._34;
    out->_41 = a._11 * b._41 + a._21 * b._42 + a._31 * b._43 + a._41 * b._44;
    out->_42 = a._12 * b._41 + a._22 * b._42 + a._32 * b._43 + a._42 * b._44;
    out->_43 = a._13 * b._41 + a._23 * b._42 + a._33 * b._43 + a._43 * b._44;
    out->_44 = a._14 * b._41 + a._24 * b._42 + a._34 * b._43 + a._44 * b._44;
}

// Hull a against model b; a swept hull goes to HullVsModelSwept. b's body
// transform is expressed in a's frame, the bounding boxes are tested, and each
// enabled element of b gets the same steps as in HullVsHull. The contact is the
// mean of the hits.
//! nonmatching -> COLLISIONOBJECT.md#hullvsmodel
int CollisionObject::HullVsModel(CollisionHullBody* a, CollisionModelBody* b, CollisionSweepQuery* q)
{
    if (a->swept)
        return HullVsModelSwept(a, b, q);

    int hit = 0;
    Matrix4 rel;
    CollisionInvertRigidRelFrame(&rel, &a->bodyTransform);
    MatrixMultiplyInline(&rel, rel, b->bodyTransform);
    CollisionBoxBounds* tree = a->triangleTree;
    if (SweptBoxOverlap(reinterpret_cast<const Vec3&>(tree->center),
        reinterpret_cast<const Vec3&>(tree->halfExtents), reinterpret_cast<const Vec3*>(&b->center),
        reinterpret_cast<const Vec3*>(&b->halfExtents), &rel, &a->motionTransform)) {
        Vec3 sum = Vec3(0.0f, 0.0f, 0.0f);
        CollisionVec3 nodePos;
        int count = 0;
        // nodePos is not used.
        reinterpret_cast<SoultreeObject*>(a->sceneNode)->GetPositionIn(
            NULL, reinterpret_cast<Vec3*>(&nodePos));
        for (int i = 0; i < b->elementCount; i++) {
            // Nor is elementPos.
            CollisionVec3 elementPos;
            reinterpret_cast<SoultreeObject*>(b->elements[i].sceneNode)->GetPositionIn(
            NULL, reinterpret_cast<Vec3*>(&elementPos));
            if (!b->elementEnabled[i])
                continue;
            CollisionHullBody* element = &b->elements[i];
            const Matrix4* xf = &element->worldTransform;
            CollisionRotateRowsTo(&q->contactOffset, q->contactOffset, xf);
            CollisionRotateRowsTo(&q->contactNormal, q->contactNormal, xf);
            q->contact = CollisionVec3(0.0f, 0.0f, 0.0f);
            q->contactCount = 0;
            for (int j = 0; j < g_CollisionScratchCount; j++)
                CollisionRotateRowsTo(&g_CollisionScratchPoints[j], g_CollisionScratchPoints[j], xf);
            if (TreeTreeQuery(reinterpret_cast<QueryTreeNode*>(a->pointTree),
                reinterpret_cast<QueryTreeNode*>(element->triangleTree), &a->worldTransform, xf, 2,
                reinterpret_cast<Vec3*>(element->vertices), &a->motionTransform)) {
                CollisionVec3 mean;
                q->contact = *CollisionDivide(&mean, &q->contact, (float)q->contactCount);
                CollisionTransformPointTo(&q->contact, q->contact, xf);
                sum += *(Vec3*)&q->contact;
                hit = 1;
                count++;
            }
            CollisionRotateColsTo(&q->contactOffset, q->contactOffset, xf);
            CollisionRotateColsTo(&q->contactNormal, q->contactNormal, xf);
            for (int k = 0; k < g_CollisionScratchCount; k++)
                CollisionRotateColsTo(&g_CollisionScratchPoints[k], g_CollisionScratchPoints[k], xf);
        }
        if (hit) {
            CollisionVec3 mean;
            q->contact = *CollisionDivide(&mean, (const CollisionVec3*)&sum, (float)count);
        }
        return hit;
    }
    return 0;
}

// ---------------------------------------------------------------------------
// Model tests. A model is an array of hulls with shared bounds. The tests move
// a's frame into b's, reject on the bounding boxes (SweptBoxOverlap), then test
// the enabled elements and average the contact points they leave in the query.
// ---------------------------------------------------------------------------

// The query's contact point as a Vec3, for the model tests' sums.
static inline Vec3& QueryContact(CollisionSweepQuery* q)
{
    return *(Vec3*)&q->contact;
}

// Swept hull a against model b: the bounding boxes first, then every enabled
// element of b with HullVsHullSwept. The contact is the mean of the hits.
//! nonmatching -> COLLISIONOBJECT.md#hullvsmodelswept
int CollisionObject::HullVsModelSwept(CollisionHullBody* a, CollisionModelBody* b, CollisionSweepQuery* q)
{
    int hit = 0;
    Matrix4 rel;
    CollisionInvertRigid(&rel, &a->bodyTransform);
    MatrixMultiply(&rel, rel, b->bodyTransform);
    if (SweptBoxOverlap(reinterpret_cast<const Vec3&>(a->triangleTree->center),
        reinterpret_cast<const Vec3&>(a->triangleTree->halfExtents), reinterpret_cast<const Vec3*>(&b->center),
        reinterpret_cast<const Vec3*>(&b->halfExtents), &rel, &a->motionTransform)) {
        Vec3 sum;
        sum = Vec3(0.0f, 0.0f, 0.0f);
        CollisionVec3 nodePos;
        int count = 0;
        // nodePos is not used.
        reinterpret_cast<SoultreeObject*>(a->sceneNode)->GetPositionIn(
            NULL, reinterpret_cast<Vec3*>(&nodePos));
        for (int i = 0; i < b->elementCount; i++) {
            if (b->elementEnabled[i]) {
                CollisionHullBody* element = &b->elements[i];
                if (HullVsHullSwept(a, element, q)) {
                    sum += QueryContact(q);
                    hit = 1;
                    count++;
                }
            }
        }
        if (hit) {
            Vec3 mean;
            float invCount;
            mean.x = sum.x * (invCount = 1.0f / count);
            mean.y = sum.y * invCount;
            mean.z = sum.z * invCount;
            QueryContact(q) = mean;
        }
        return hit;
    }
    return 0;
}

// Hull against sphere. The sphere's centre is scaled by centerScale and moved by
// its transform and its radius is scaled by radiusScale; SphereTreeQuery does the
// rest.
int CollisionObject::HullVsSphere(CollisionHullBody* hull, CollisionSphereShape* sphere)
{
    CollisionVec3 localCenter = sphere->center * sphere->centerScale;
    CollisionVec3 world = localCenter;
    const float* m = sphere->transform.m;
    world.x = localCenter.z * m[8] + localCenter.y * m[4] + localCenter.x * m[0] + m[12];
    world.y = localCenter.z * m[9] + localCenter.y * m[5] + localCenter.x * m[1] + m[13];
    world.z = localCenter.z * m[10] + localCenter.y * m[6] + localCenter.x * m[2] + m[14];
    float scaledRadius = sphere->radiusScale * sphere->radius;
    float scaledRadiusSq = scaledRadius * scaledRadius;
    return SphereTreeQuery(reinterpret_cast<const Vec3*>(&world), scaledRadius, scaledRadiusSq,
        reinterpret_cast<QueryTreeNode*>(hull->pointTree), &hull->worldTransform, 0);
}

// Hull against capsule. Both end points are scaled by endpointScale and moved by
// the capsule's transform and its radius is scaled by radiusScale;
// CapsuleTreeQueryWithVertices does the rest.
int CollisionObject::HullVsCapsule(CollisionHullBody* hull, CollisionCapsuleShape* capsule)
{
    CollisionVec3 ends[2];
    CollisionVec3 localStart = capsule->p0 * capsule->endpointScale;
    ends[0] = localStart;
    CollisionVec3 localEnd = capsule->p1 * capsule->endpointScale;
    ends[1] = localEnd;
    const float* m = capsule->transform.m;
    ends[0].x = (localStart.z * m[8] + localStart.y * m[4]) + localStart.x * m[0] + m[12];
    ends[0].y = (localStart.z * m[9] + localStart.y * m[5]) + localStart.x * m[1] + m[13];
    ends[0].z = (localStart.z * m[10] + localStart.y * m[6]) + localStart.x * m[2] + m[14];
    ends[1].x = (localEnd.z * m[8] + localEnd.y * m[4]) + localEnd.x * m[0] + m[12];
    ends[1].y = (localEnd.z * m[9] + localEnd.y * m[5]) + localEnd.x * m[1] + m[13];
    ends[1].z = (localEnd.z * m[10] + localEnd.y * m[6]) + localEnd.x * m[2] + m[14];
    float scaledRadius = capsule->radiusScale * capsule->radius;
    return CapsuleTreeQueryWithVertices(reinterpret_cast<const Vec3*>(ends), scaledRadius,
        scaledRadius * scaledRadius,
        reinterpret_cast<QueryTreeNode*>(hull->pointTree), &hull->worldTransform, 0,
        reinterpret_cast<Vec3*>(hull->vertices));
}

// Model a against hull b; a swept model goes to ModelVsHullSwept. Each enabled
// element is tested against the hull with HullVsHull, and the contact is the
// mean of the hits.
//! nonmatching -> COLLISIONOBJECT.md#modelvshull
int CollisionObject::ModelVsHull(CollisionModelBody* a, CollisionHullBody* b, CollisionSweepQuery* q)
{
    if (a->swept)
        return ModelVsHullSwept(a, b, q);

    int hit = 0;
    Matrix4 rel;
    CollisionInvertRigid(&rel, &a->bodyTransform);
    MatrixMultiply(&rel, rel, b->worldTransform);
    if (SweptBoxOverlap(reinterpret_cast<const Vec3&>(a->center), reinterpret_cast<const Vec3&>(a->halfExtents),
        reinterpret_cast<const Vec3*>(&b->triangleTree->center),
        reinterpret_cast<const Vec3*>(&b->triangleTree->halfExtents), &rel, &a->motionTransform)) {
        Vec3 sum;
        sum = Vec3(0.0f, 0.0f, 0.0f);
        int count = 0;
        for (int i = 0; i < a->elementCount; i++) {
            if (a->elementEnabled[i]) {
                CollisionHullBody* element = &a->elements[i];
                if (HullVsHull(element, b, q)) {
                    sum += QueryContact(q);
                    hit = 1;
                    count++;
                }
            }
        }
        if (hit) {
            Vec3 mean;
            float invCount;
            mean.x = sum.x * (invCount = 1.0f / count);
            mean.y = sum.y * invCount;
            mean.z = sum.z * invCount;
            QueryContact(q) = mean;
        }
        return hit;
    }
    return 0;
}

// Swept model a against hull b: like ModelVsHull, but against the hull's body
// transform, with the model's box first grown to cover its motion and kept in
// sweptCenter and sweptHalfExtents, and with HullVsHullSwept for the elements.
//! nonmatching -> COLLISIONOBJECT.md#modelvshullswept
int CollisionObject::ModelVsHullSwept(CollisionModelBody* a, CollisionHullBody* b, CollisionSweepQuery* q)
{
    int hit = 0;
    Matrix4 rel;
    CollisionInvertRigid(&rel, &a->bodyTransform);
    MatrixMultiply(&rel, rel, b->bodyTransform);
    CollisionVec3 center = a->center;
    CollisionVec3 half = a->halfExtents;
    GrowBoxByTransformedBox(reinterpret_cast<Vec3*>(&center), reinterpret_cast<Vec3*>(&half),
        reinterpret_cast<const Vec3&>(a->prevCenter), reinterpret_cast<const Vec3&>(a->prevHalfExtents),
        &a->motionTransform);
    a->sweptCenter = center;
    a->sweptHalfExtents = half;
    if (SweptBoxOverlap(reinterpret_cast<const Vec3&>(center), reinterpret_cast<const Vec3&>(half),
        reinterpret_cast<const Vec3*>(&b->triangleTree->center),
        reinterpret_cast<const Vec3*>(&b->triangleTree->halfExtents), &rel, &a->motionTransform)) {
        Vec3 sum;
        sum = Vec3(0.0f, 0.0f, 0.0f);
        int count = 0;
        for (int i = 0; i < a->elementCount; i++) {
            if (a->elementEnabled[i]) {
                CollisionHullBody* element = &a->elements[i];
                if (HullVsHullSwept(element, b, q)) {
                    sum += QueryContact(q);
                    hit = 1;
                    count++;
                }
            }
        }
        if (hit) {
            Vec3 mean;
            float invCount;
            mean.x = sum.x * (invCount = 1.0f / count);
            mean.y = sum.y * invCount;
            mean.z = sum.z * invCount;
            QueryContact(q) = mean;
        }
        return hit;
    }
    return 0;
}

// Model a against model b; a swept model goes to ModelVsModelSwept. After the
// bounding boxes, every element of b is tested against the whole of a with
// ModelVsHull.
//! nonmatching -> COLLISIONOBJECT.md#modelvsmodel
int CollisionObject::ModelVsModel(CollisionModelBody* a, CollisionModelBody* b, CollisionSweepQuery* q)
{
    if (a->swept)
        return ModelVsModelSwept(a, b, q);

    int hit = 0;
    Matrix4 rel;
    CollisionInvertRigid(&rel, &a->bodyTransform);
    MatrixMultiply(&rel, rel, b->bodyTransform);
    if (SweptBoxOverlap(reinterpret_cast<const Vec3&>(a->center), reinterpret_cast<const Vec3&>(a->halfExtents),
        reinterpret_cast<const Vec3*>(&b->center), reinterpret_cast<const Vec3*>(&b->halfExtents), &rel,
        &a->motionTransform)) {
        Vec3 sum;
        sum = Vec3(0.0f, 0.0f, 0.0f);
        int count = 0;
        for (int i = 0; i < b->elementCount; i++) {
            CollisionHullBody* element = &b->elements[i];
            if (ModelVsHull(a, element, q)) {
                sum += QueryContact(q);
                hit = 1;
                count++;
            }
        }
        if (hit) {
            Vec3 mean;
            float invCount;
            mean.x = sum.x * (invCount = 1.0f / count);
            mean.y = sum.y * invCount;
            mean.z = sum.z * invCount;
            QueryContact(q) = mean;
        }
        return hit;
    }
    return 0;
}

// The rigid inverse for ModelVsModelSwept.
//! codegen: its own translation term order -> COLLISIONOBJECT.md#modelvsmodelswept
static inline void CollisionInvertRigidModel(Matrix4* out, const Matrix4* src)
{
    *out = *src;
    float t;
    t = out->m[0][1]; out->m[0][1] = out->m[1][0]; out->m[1][0] = t;
    t = out->m[0][2]; out->m[0][2] = out->m[2][0]; out->m[2][0] = t;
    t = out->m[1][2]; out->m[1][2] = out->m[2][1]; out->m[2][1] = t;
    CollisionVec3 p;
    p.x = -((out->m[3][2] * out->m[2][0] + out->m[3][0] * out->m[0][0]) + out->m[3][1] * out->m[1][0]);
    p.y = -((out->m[3][1] * out->m[1][1] + out->m[3][0] * out->m[0][1]) + out->m[3][2] * out->m[2][1]);
    p.z = -((out->m[3][2] * out->m[2][2] + out->m[3][1] * out->m[1][2]) + out->m[3][0] * out->m[0][2]);
    out->m[3][0] = p.x;
    out->m[3][1] = p.y;
    out->m[3][2] = p.z;
}

// Swept model a against model b: as ModelVsModel, with a's swept bounds and
// ModelVsHullSwept for each element of b. The contact is the last hit's, not the
// mean.
//! nonmatching -> COLLISIONOBJECT.md#modelvsmodelswept
int CollisionObject::ModelVsModelSwept(CollisionModelBody* a, CollisionModelBody* b, CollisionSweepQuery* q)
{
    int hit = 0;
    Matrix4 rel;
    CollisionInvertRigidModel(&rel, &a->bodyTransform);
    MatrixMultiply(&rel, rel, b->bodyTransform);
    CollisionVec3 center = a->center;
    CollisionVec3 half = a->halfExtents;
    GrowBoxByTransformedBox(reinterpret_cast<Vec3*>(&center), reinterpret_cast<Vec3*>(&half),
        reinterpret_cast<const Vec3&>(a->prevCenter), reinterpret_cast<const Vec3&>(a->prevHalfExtents),
        &a->motionTransform);
    a->sweptCenter = center;
    a->sweptHalfExtents = half;
    if (SweptBoxOverlap(reinterpret_cast<const Vec3&>(center), reinterpret_cast<const Vec3&>(half),
        reinterpret_cast<const Vec3*>(&b->center), reinterpret_cast<const Vec3*>(&b->halfExtents), &rel,
        &a->motionTransform)) {
        Vec3 last;
        last = Vec3(0.0f, 0.0f, 0.0f);
        for (int i = 0; i < b->elementCount; i++) {
            CollisionHullBody* element = &b->elements[i];
            if (ModelVsHullSwept(a, element, q)) {
                hit = 1;
                last = QueryContact(q);
            }
        }
        if (hit)
            QueryContact(q) = last;
        return hit;
    }
    return 0;
}

// Model against sphere, the sphere as in HullVsSphere. The model's bounds are
// tested first, then each element until one touches.
int CollisionObject::ModelVsSphere(CollisionModelBody* model, CollisionSphereShape* sphere)
{
    CollisionVec3 localCenter = sphere->center * sphere->centerScale;
    CollisionVec3 world = localCenter;
    const float* m = sphere->transform.m;
    world.x = localCenter.z * m[8] + localCenter.y * m[4] + localCenter.x * m[0] + m[12];
    world.y = localCenter.z * m[9] + localCenter.y * m[5] + localCenter.x * m[1] + m[13];
    world.z = localCenter.z * m[10] + localCenter.y * m[6] + localCenter.x * m[2] + m[14];
    float scaledRadius = sphere->radiusScale * sphere->radius;
    float scaledRadiusSq = scaledRadius * scaledRadius;
    if (BoxSphereOverlap(reinterpret_cast<const Vec3*>(&model->center),
        reinterpret_cast<const Vec3*>(&model->halfExtents), reinterpret_cast<const Vec3&>(world),
        scaledRadius, scaledRadiusSq,
        &model->bodyTransform)) {
        for (int i = 0; i < model->elementCount; i++) {
            if (SphereTreeQuery(reinterpret_cast<const Vec3*>(&world), scaledRadius, scaledRadiusSq,
                reinterpret_cast<QueryTreeNode*>(model->elements[i].pointTree),
                &model->elements[i].worldTransform, 0))
                return 1;
        }
    }
    return 0;
}

// Model against capsule: as ModelVsSphere, with the capsule's two end points.
int CollisionObject::ModelVsCapsule(CollisionModelBody* model, CollisionCapsuleShape* capsule)
{
    CollisionVec3 ends[2];
    CollisionVec3 localStart = capsule->p0 * capsule->endpointScale;
    ends[0] = localStart;
    CollisionVec3 localEnd = capsule->p1 * capsule->endpointScale;
    ends[1] = localEnd;
    const float* m = capsule->transform.m;
    ends[0].x = (localStart.z * m[8] + localStart.y * m[4]) + localStart.x * m[0] + m[12];
    ends[0].y = (localStart.z * m[9] + localStart.y * m[5]) + localStart.x * m[1] + m[13];
    ends[0].z = (localStart.z * m[10] + localStart.y * m[6]) + localStart.x * m[2] + m[14];
    ends[1].x = (localEnd.z * m[8] + localEnd.y * m[4]) + localEnd.x * m[0] + m[12];
    ends[1].y = (localEnd.z * m[9] + localEnd.y * m[5]) + localEnd.x * m[1] + m[13];
    ends[1].z = (localEnd.z * m[10] + localEnd.y * m[6]) + localEnd.x * m[2] + m[14];
    float scaledRadius = capsule->radiusScale * capsule->radius;
    float scaledRadiusSq = scaledRadius * scaledRadius;
    if (BoxCapsuleOverlap(&model->center, &model->halfExtents, ends, scaledRadius, scaledRadiusSq,
                          &model->bodyTransform)) {
        for (int i = 0; i < model->elementCount; i++) {
            if (CapsuleTreeQueryWithVertices(reinterpret_cast<const Vec3*>(ends), scaledRadius, scaledRadiusSq,
                reinterpret_cast<QueryTreeNode*>(model->elements[i].pointTree),
                &model->elements[i].worldTransform, 0, reinterpret_cast<Vec3*>(model->elements[i].vertices)))
                return 1;
        }
    }
    return 0;
}

// This object is a hull: picks the test by the other object's shape type.
int CollisionObject::TestHullAgainst(CollisionObject* other)
{
    CollisionHullBody* mine = (CollisionHullBody*)shape;
    switch (other->shapeType) {
    case kShapeHull:
        return HullVsHull(mine, (CollisionHullBody*)other->shape, (CollisionSweepQuery*)contactRecord);
    case kShapeModel:
        return HullVsModel(mine, (CollisionModelBody*)other->shape, (CollisionSweepQuery*)contactRecord);
    case kShapeSphere:
        return HullVsSphere(mine, (CollisionSphereShape*)other->shape);
    case kShapeCapsule:
        return HullVsCapsule(mine, (CollisionCapsuleShape*)other->shape);
    }
    return 0;
}

// This object is a model: picks the test by the other object's shape type.
int CollisionObject::TestModelAgainst(CollisionObject* other)
{
    CollisionModelBody* mine = (CollisionModelBody*)shape;
    switch (other->shapeType) {
    case kShapeHull:
        return ModelVsHull(mine, (CollisionHullBody*)other->shape, (CollisionSweepQuery*)contactRecord);
    case kShapeModel:
        return ModelVsModel(mine, (CollisionModelBody*)other->shape, (CollisionSweepQuery*)contactRecord);
    case kShapeSphere:
        return ModelVsSphere(mine, (CollisionSphereShape*)other->shape);
    case kShapeCapsule:
        return ModelVsCapsule(mine, (CollisionCapsuleShape*)other->shape);
    }
    return 0;
}

// v * m, written back through out.
//! codegen: v by value, the y and z rows from z -> COLLISIONOBJECT.md#testmeshagainst
inline void CollisionRotateColsInPlace(CollisionVec3* out, CollisionVec3 v, const Matrix4* m)
{
    out->x = v.x * m->m[0][0] + v.y * m->m[1][0] + v.z * m->m[2][0];
    out->y = v.z * m->m[2][1] + v.y * m->m[1][1] + v.x * m->m[0][1];
    out->z = v.z * m->m[2][2] + v.y * m->m[1][2] + v.x * m->m[0][2];
}

// This object is a static mesh: tests it against a hull or a model with the box
// test, and turns a hit's normal by the hull's transform. A model is first
// checked on its bounds (TestMeshBounds), then element by element.
//! codegen: the element pointer before the enabled test -> COLLISIONOBJECT.md#testmeshagainst
int CollisionObject::TestMeshAgainst(CollisionObject* other)
{
    CollisionMeshBody* mesh = (CollisionMeshBody*)shape;
    switch (other->shapeType) {
    case kShapeHull: {
        CollisionHullBody* hull = (CollisionHullBody*)other->shape;
        if (TreeTreeQuery(reinterpret_cast<QueryTreeNode*>(mesh->boxTree),
            reinterpret_cast<QueryTreeNode*>(hull->triangleTree), &mesh->bodyTransform, &hull->worldTransform, 1,
            reinterpret_cast<Vec3*>(hull->vertices), NULL)) {
            CollisionRotateColsInPlace(&reinterpret_cast<CollisionBoxResult*>(g_CollisionBoxResult)->normal,
                reinterpret_cast<CollisionBoxResult*>(g_CollisionBoxResult)->normal, &hull->worldTransform);
            return 1;
        }
        break;
    }
    case kShapeModel: {
        CollisionModelBody* model = (CollisionModelBody*)other->shape;
        int hit = 0;
        if (TestMeshBounds(other)) {
            for (int i = 0; i < model->elementCount; i++) {
                CollisionHullBody* element = &model->elements[i];
                if (model->elementEnabled[i]) {
                    if (TreeTreeQuery(reinterpret_cast<QueryTreeNode*>(mesh->boxTree),
                        reinterpret_cast<QueryTreeNode*>(element->triangleTree), &mesh->bodyTransform,
                        &element->worldTransform, 1, reinterpret_cast<Vec3*>(element->vertices), NULL)) {
                        hit = 1;
                        CollisionRotateColsInPlace(&reinterpret_cast<CollisionBoxResult*>(g_CollisionBoxResult)->normal,
                            reinterpret_cast<CollisionBoxResult*>(g_CollisionBoxResult)->normal,
                            &element->worldTransform);
                    }
                }
            }
        }
        return hit;
    }
    }
    return 0;
}

struct CollisionBoundingSphere;

// A vegetation patch, as QueryCollisions finds it in the quadtree.
class CollisionVegetation : public QuadTreeObject {
public:
    float GetRadius();
    int GetObjectCount();
    CollisionObject* GetObject(int index);
    unsigned short cellX;
    unsigned short cellY;
    unsigned short cellZ;
};
// The ecosystem, as QueryCollisions reads it.
struct CollisionVegetationGrid {
    char field_0x00[0x5a8];
    float cellSize;                // world size of a vegetation cell
};

int SphereContainsPointXZ(const CollisionBoundingSphere* sphere, const Vec3* p, float r);
int BoundingSpheresOverlap(const CollisionBoundingSphere* a, const CollisionBoundingSphere* b);

// Records a hit on hitObject and calls both objects' hit callbacks.
inline void CollisionObject::ReportHit()
{
    hasContact = 1;
    StoreHitResult();
    hitObject->hitPoint = hitPoint;
    hitObject->hitNormal = hitNormal;
    if (onHitCallback)
        onHitCallback(this, hitObject);
    if (hitObject->onHitByCallback)
        hitObject->onHitByCallback(hitObject, this);
}

// Tests this object against everything near it. With the collision quadtree
// (and useBroadphase) the candidates are the quadtree objects overlapping the
// world bounds: collision objects, bounding spheres first, and vegetation
// patches, whose objects are tested after a circle test in XZ. Without it every
// CollisionObject in the game-object tree is a candidate. Returns hasContact.
//! retail-quirk: an unused GetRadius call, and Next's result cast twice -> COLLISIONOBJECT.md#querycollisions
int CollisionObject::QueryCollisions()
{
    if (!collisionEnabled) {
        hasContact = 0;
        return 0;
    }
    ResetHitState();
    if (g_collisionQuadTree && useBroadphase) {
        queryTouched = 1;
        CollisionVec3 maxBounds;
        CollisionVec3 minBounds;
        GetWorldBounds(&minBounds, &maxBounds);
        g_collisionQuadTree->BeginQuery(minBounds.x, minBounds.z, maxBounds.x, maxBounds.z);
        for (QuadTreeObject* o = g_collisionQuadTree->NextObject(); o; o = g_collisionQuadTree->NextObject()) {
            if (o->objectTypeId == g_CollisionObjectTypeId) {
                hitObject = (CollisionObject*)o;
                hitObject->queryTouched = 1;
                if (BoundingSpheresOverlap((CollisionBoundingSphere*)this, (CollisionBoundingSphere*)hitObject)
                    && TestAgainst(hitObject))
                    ReportHit();
            } else if (!ignoreVegetation && o->objectTypeId == g_VegetationTypeId) {
                CollisionVegetation* vegetation = (CollisionVegetation*)o;
                Vec3 center;
                center.x = vegetation->cellX * reinterpret_cast<CollisionVegetationGrid*>(g_EcoSystem)->cellSize;
                center.z = vegetation->cellZ * reinterpret_cast<CollisionVegetationGrid*>(g_EcoSystem)->cellSize;
                float radius = reinterpret_cast<Vegetation*>(vegetation)->GetRadius();   // not used
                if (SphereContainsPointXZ((CollisionBoundingSphere*)this, &center, reinterpret_cast<Vegetation*>(vegetation)->GetRadius())) {
                    for (int i = 0; i < reinterpret_cast<Vegetation*>(vegetation)->GetCollisionCount(); i++) {
                        hitObject = reinterpret_cast<Vegetation*>(vegetation)->GetCollisionObject(i);
                        hitObject->queryTouched = 1;
                        if (TestAgainst(hitObject))
                            ReportHit();
                    }
                }
            }
        }
        g_collisionQuadTree->EndQuery();
    } else {
        queryTouched = 1;
        GameObjectIterator* it = new(__FILE__, 2010) GameObjectIterator(LpGame->childRoot, 1, "");
        GameObject* object;
        while ((object = (CollisionObject*)it->Next()) != NULL) {
            hitObject = dynamic_cast<CollisionObject*>(object);
            if (hitObject) {
                hitObject->queryTouched = 1;
                if (TestAgainst(hitObject))
                    ReportHit();
            }
        }
        delete it;
    }
    if (hasContact)
        StoreHitNormal();
    return hasContact;
}

// Do the bounding boxes of this object and `other` overlap?
//! codegen: the second model case sets boundsB before reading the shape -> COLLISIONOBJECT.md#testmeshbounds
int CollisionObject::TestMeshBounds(CollisionObject* other)
{
    CollisionBoxBounds modelBoundsA;
    CollisionBoxBounds modelBoundsB;
    CollisionBoxBounds* boundsA;
    const Matrix4* xfA;
    CollisionBoxBounds* boundsB;
    const Matrix4* xfB;

    switch (shapeType) {
    case kShapeHull: {
        CollisionHullBody* hull = (CollisionHullBody*)shape;
        boundsA = hull->triangleTree;
        xfA = &hull->bodyTransform;
        break;
    }
    case kShapeModel: {
        CollisionModelBody* model = (CollisionModelBody*)shape;
        boundsA = &modelBoundsA;
        boundsA->center = model->center;
        boundsA->halfExtents = model->halfExtents;
        xfA = &model->bodyTransform;
        break;
    }
    case kShapeStaticMesh: {
        CollisionMeshBody* mesh = (CollisionMeshBody*)shape;
        boundsA = mesh->boxTree;
        xfA = &mesh->bodyTransform;
        break;
    }
    }
    switch (other->shapeType) {
    case kShapeHull: {
        CollisionHullBody* hull = (CollisionHullBody*)other->shape;
        boundsB = hull->triangleTree;
        xfB = &hull->bodyTransform;
        break;
    }
    case kShapeModel: {
        boundsB = &modelBoundsB;
        CollisionModelBody* model = (CollisionModelBody*)other->shape;
        boundsB->center = model->center;
        boundsB->halfExtents = model->halfExtents;
        xfB = &model->bodyTransform;
        break;
    }
    case kShapeStaticMesh: {
        CollisionMeshBody* mesh = (CollisionMeshBody*)other->shape;
        boundsB = mesh->boxTree;
        xfB = &mesh->bodyTransform;
        break;
    }
    }
    return TreeBoxOverlap(reinterpret_cast<QueryTreeNode*>(boundsA), reinterpret_cast<QueryTreeNode*>(boundsB),
        xfA, xfB);
}

void CollisionObject::SetIgnoreListMode(int mode)
{
    ignoreListMode = mode;
}

void CollisionObject::AddIgnoredOwner(void* owner)
{
    int i;
    for (i = 0; i < ignoreCount; i++) {
        if (((void**)ignoreList)[i] == owner)
            return;
    }
    for (i = 0; i < ignoreCount; i++) {
        if (((void**)ignoreList)[i] == NULL) {
            ((void**)ignoreList)[i] = owner;
            return;
        }
    }
    ignoreList = (int)DebugRealloc((void*)ignoreList, (ignoreCount + 1) * 4, __FILE__, 2115);
    ((void**)ignoreList)[ignoreCount] = owner;
    ignoreCount++;
}

void CollisionObject::RemoveIgnoredOwner(void* owner)
{
    for (int i = 0; i < ignoreCount; i++) {
        if (((void**)ignoreList)[i] == owner) {
            ((void**)ignoreList)[i] = NULL;
            return;
        }
    }
}

void CollisionObject::SetOwner(void* owner, int tag)
{
    ownerObject = owner;
    ownerType = tag;
}

// Dot product, by reference.
//! codegen: grouped (x + y) + z -> COLLISIONOBJECT.md#capsuletouchesobject
inline float CapsuleSegmentDot(const CollisionVec3& a, const CollisionVec3& b)
{
    return (a.x * b.x + a.y * b.y) + a.z * b.z;
}

// A Vec3 whose constructor is out of line.
//! codegen: the segment query's arithmetic calls the constructor -> COLLISIONOBJECT.md#segmenttouchesobject
struct CollisionVec3Call : Vec3 {
    CollisionVec3Call(float x_, float y_, float z_);
};

// Does a sphere (world centre, radius and its square) touch an enabled object's
// triangles? A hull is tested directly, a model on its bounds and then element by
// element. Other shapes never touch.
//! codegen: keep the empty case 2 -> COLLISIONOBJECT.md#spheretouchesobject
int SphereTouchesObject(const CollisionVec3* center, float radius, float radiusSq, CollisionObject* object)
{
    if (!(object->isEnabled))
        return 0;
    switch (object->shapeType) {
    case kShapeHull: {
        CollisionHullBody* hull = (CollisionHullBody*)object->shape;
        return SphereTreeQueryWithVertices(reinterpret_cast<const Vec3*>(center), radius, radiusSq,
            reinterpret_cast<QueryTreeNode*>(hull->triangleTree), &hull->worldTransform, 1,
            reinterpret_cast<Vec3*>(hull->vertices));
    }
    case kShapeModel: {
        CollisionModelBody* model = (CollisionModelBody*)object->shape;
        if (BoxSphereOverlap(reinterpret_cast<const Vec3*>(&model->center),
            reinterpret_cast<const Vec3*>(&model->halfExtents), reinterpret_cast<const Vec3&>(*center), radius,
            radiusSq, &model->bodyTransform)) {
            for (int i = 0; i < model->elementCount; i++) {
                CollisionHullBody* hull = &model->elements[i];
                if (SphereTreeQueryWithVertices(reinterpret_cast<const Vec3*>(center), radius, radiusSq,
                    reinterpret_cast<QueryTreeNode*>(hull->triangleTree), &hull->worldTransform, 1,
                    reinterpret_cast<Vec3*>(hull->vertices)))
                    return 1;
            }
        }
        return 0;
    }
    case kShapeStaticMesh:
        return 0;
    }
    return 0;
}

// The capsule version of SphereTouchesObject. The point of the segment nearest
// the object's bounding-sphere centre must lie within radius + boundRadius before
// the hull or model tests run.
//! codegen: the denominator written out -> COLLISIONOBJECT.md#capsuletouchesobject
int CapsuleTouchesObject(CollisionVec3* ends, float radius, float radiusSq, CollisionObject* object)
{
    if (object->isEnabled) {
        const CollisionVec3* center = (const CollisionVec3*)&object->boundCenter;
        CollisionVec3 d = ends[1] - ends[0];
        CollisionVec3 v = *center - ends[0];
        float t = CapsuleSegmentDot(v, d) / ((d.y * d.y + d.x * d.x) + d.z * d.z);
        if (t >= 1.0f)
            t = 1.0f;
        else if (t <= 0.0f)
            t = 0.0f;
        CollisionVec3 closest = ends[0] + d * t;
        CollisionVec3 diff = *center - closest;
        float distSq = CapsuleSegmentDot(diff, diff);
        float dist = distSq == 1.0f ? 1.0f : FastSqrt(distSq);
        if (dist < radius + object->boundRadius) {
            switch (object->shapeType) {
            case kShapeHull: {
                CollisionHullBody* hull = (CollisionHullBody*)object->shape;
                return CapsuleTreeQueryWithVertices(reinterpret_cast<const Vec3*>(ends), radius, radiusSq,
                    reinterpret_cast<QueryTreeNode*>(hull->triangleTree), &hull->worldTransform, 1,
                    reinterpret_cast<Vec3*>(hull->vertices));
            }
            case kShapeModel: {
                CollisionModelBody* model = (CollisionModelBody*)object->shape;
                if (BoxCapsuleOverlap(&model->center, &model->halfExtents, ends, radius, radiusSq, &model->bodyTransform)) {
                    for (int i = 0; i < model->elementCount; i++) {
                        CollisionHullBody* hull = &model->elements[i];
                        if (CapsuleTreeQueryWithVertices(reinterpret_cast<const Vec3*>(ends), radius, radiusSq,
                                reinterpret_cast<QueryTreeNode*>(hull->triangleTree), &hull->worldTransform, 1,
                                reinterpret_cast<Vec3*>(hull->vertices)))
                            return 1;
                    }
                }
                return 0;
            }
            case kShapeStaticMesh:
                return 0;
            }
        }
    }
    return 0;
}

CollisionVec3Call::CollisionVec3Call(float x_, float y_, float z_)
{
    x = x_;
    y = y_;
    z = z_;
}

// Vec3 subtraction and addition, out of line.
Vec3 SegmentSubtract(const Vec3& a, const Vec3& b);
Vec3 SegmentAdd(const Vec3& a, const Vec3& b);

// From BoundingBoxTree.cpp.
int SegmentBoxOverlap(const Vec3* center, const Vec3* halfExtents, Vec3 p0, Vec3 p1,
                      const Matrix4* m);

static inline Vec3 SubtractCtorCall(const Vec3& a, const Vec3& b)
{
    return CollisionVec3Call(a.x - b.x, a.y - b.y, a.z - b.z);
}
static inline Vec3 AddCtorCall(const Vec3& a, const Vec3& b)
{
    return CollisionVec3Call(a.x + b.x, a.y + b.y, a.z + b.z);
}
static inline Vec3 ScaleCtorCall(const Vec3& v, float s)
{
    return CollisionVec3Call(v.x * s, v.y * s, v.z * s);
}

// Distance from center to the nearest point of the segment p[0]..p[1].
//! codegen: inline, each temporary bound to a reference -> COLLISIONOBJECT.md#segmenttouchesobject
static inline float SegmentPointDistance(const Vec3* p, const Vec3& center)
{
    Vec3 d = SegmentSubtract(p[1], p[0]);
    float t = Vec3DotCall(&d, &static_cast<const Vec3&>(SegmentSubtract(center, p[0]))) / Vec3DotCall(&d, &d);
    if (t >= 1.0f)
        t = 1.0f;
    else if (t <= 0.0f)
        t = 0.0f;
    Vec3 scaled = CollisionVec3Call(d.x * t, d.y * t, d.z * t);
    return CollisionLength(reinterpret_cast<const CollisionVec3*>(&static_cast<const Vec3&>(SegmentSubtract(center, SegmentAdd(scaled, p[0])))));
}

// The segment version of SphereTouchesObject: the segment ends[0]..ends[1]
// against the object. The segment must pass within the bounding sphere; then the
// segment tree query runs on the hull, or on each element of the model after the
// model's bounds test, with a local hit record as the box result. On a hit
// *outPoint is the point at the hit fraction and *outNormal the hit normal in
// world space.
//! nonmatching -> COLLISIONOBJECT.md#segmenttouchesobject
int SegmentTouchesObject(const CollisionVec3* ends, CollisionObject* object, CollisionVec3* outPoint,
                         CollisionVec3* outNormal)
{
    if (object->isEnabled) {
        const Vec3* segment = (const Vec3*)ends;
        if (SegmentPointDistance(segment, *(const Vec3*)&object->boundCenter) < object->boundRadius) {
            switch (object->shapeType) {
            case kShapeHull: {
                CollisionHullBody* hull = (CollisionHullBody*)object->shape;
                CollisionBoxResult hit;
                hit.point = NULL;
                *(Vec3*)&hit.normal = Vec3(0.0f, 0.0f, 0.0f);
                hit.fraction = 1.0f;
                SetCollisionBoxResult(&hit);
                Matrix4 inv = hull->worldTransform;
                CollisionInvertRigidInPlace(&inv);
                int result = SegmentTreeQueryWithVertices(segment,
                                                          reinterpret_cast<QueryTreeNode*>(hull->triangleTree),
                                                          &inv, (Vec3*)hull->vertices);
                if (result) {
                    Vec3 direction = SubtractCtorCall(segment[1], segment[0]);
                    Vec3 scaled = ScaleCtorCall(direction, hit.fraction);
                    *(Vec3*)outPoint = AddCtorCall(scaled, segment[0]);
                    CollisionRotateColsTo(outNormal, hit.normal, &hull->worldTransform);
                }
                return result;
            }
            case kShapeModel: {
                CollisionModelBody* model = (CollisionModelBody*)object->shape;
                CollisionBoxResult hit;
                hit.point = NULL;
                *(Vec3*)&hit.normal = Vec3(0.0f, 0.0f, 0.0f);
                hit.fraction = 1.0f;
                SetCollisionBoxResult(&hit);
                Matrix4 inv = model->bodyTransform;
                InvertRigidTransform(&inv);
                if (SegmentBoxOverlap((Vec3*)&model->center, (Vec3*)&model->halfExtents, segment[0],
                                      segment[1], &inv)) {
                    for (int i = 0; i < model->elementCount; i++) {
                        CollisionHullBody* element = &model->elements[i];
                        inv = element->worldTransform;
                        InvertRigidTransform(&inv);
                        if (SegmentTreeQueryWithVertices(segment,
                                reinterpret_cast<QueryTreeNode*>(element->triangleTree), &inv,
                                (Vec3*)element->vertices)) {
                            Vec3 direction = SubtractCtorCall(segment[1], segment[0]);
                            Vec3 scaled = ScaleCtorCall(direction, hit.fraction);
                            *(Vec3*)outPoint = SegmentAdd(scaled, segment[0]);
                            Vec3TransformNormal(reinterpret_cast<Vec3*>(outNormal),
                                reinterpret_cast<const Vec3&>(hit.normal), &element->worldTransform);
                            return 1;
                        }
                    }
                }
                return 0;
            }
            case kShapeStaticMesh:   // no test
                return 0;
            }
        }
    }
    return 0;
}

// Installs the record the box tests write their result into.
void SetCollisionBoxResult(CollisionBoxResult* result)
{
    g_CollisionBoxResult = reinterpret_cast<QueryHit*>(result);
}

// Reads the shape type from a .col stream, then a hull or model payload.
void CollisionObject::ReadShape(void* node, FileStream* stream)
{
    FreeShape();
    stream->Read(&shapeType, 4, 1);
    switch (shapeType) {
    case kShapeHull: {
        CollisionHullBody* hull = (CollisionHullBody*)operator new(0x198, __FILE__, 2536);
        hull->sceneNode = node;
        hull->relativeFrame = IdentityMatrix();
        shape = hull;
        ReadHullShape(stream, hull);
        break;
    }
    case kShapeModel: {
        CollisionModelBody* model = (CollisionModelBody*)operator new(0x120, __FILE__, 2544);
        model->sceneNode = (int)node;
        shape = model;
        ReadModelShape(node, stream, model);
        break;
    }
    }
}

void ReadTriangleMesh(BoxTreeNode** tree, TreeVec3** vertices, FileStream* stream);
void ReadPointNode(BoxTreeNode** tree, FileStream* stream);

// Reads one hull payload: the 3x4 local transform (the w column is set to
// 0, 0, 0, 1 here), the swept flag, then the triangle tree with its vertices and
// the point tree, each behind a presence flag.
void CollisionObject::ReadHullShape(FileStream* stream, CollisionHullBody* hull)
{
    stream->Read(&hull->localTransform.m[0][0], 4, 1);
    stream->Read(&hull->localTransform.m[0][1], 4, 1);
    stream->Read(&hull->localTransform.m[0][2], 4, 1);
    hull->localTransform.m[0][3] = 0.0f;
    stream->Read(&hull->localTransform.m[1][0], 4, 1);
    stream->Read(&hull->localTransform.m[1][1], 4, 1);
    stream->Read(&hull->localTransform.m[1][2], 4, 1);
    hull->localTransform.m[1][3] = 0.0f;
    stream->Read(&hull->localTransform.m[2][0], 4, 1);
    stream->Read(&hull->localTransform.m[2][1], 4, 1);
    stream->Read(&hull->localTransform.m[2][2], 4, 1);
    hull->localTransform.m[2][3] = 0.0f;
    stream->Read(&hull->localTransform.m[3][0], 4, 1);
    stream->Read(&hull->localTransform.m[3][1], 4, 1);
    stream->Read(&hull->localTransform.m[3][2], 4, 1);
    hull->localTransform.m[3][3] = 1.0f;
    stream->Read(&hull->swept, 4, 1);
    int hasTriangles;
    stream->Read(&hasTriangles, 4, 1);
    if (hasTriangles)
        ReadTriangleMesh((BoxTreeNode**)&hull->triangleTree, (TreeVec3**)&hull->vertices, stream);
    hull->pointTree = NULL;
    int hasPoints;
    stream->Read(&hasPoints, 4, 1);
    if (hasPoints)
        ReadPointNode((BoxTreeNode**)&hull->pointTree, stream);
}

// Reads a model payload. Each element names its scene node by its index in the
// list of the scene tree's nodes.
void CollisionObject::ReadModelShape(void* nodeArg, FileStream* stream, CollisionModelBody* model)
{
    CollisionSourceNode* node = (CollisionSourceNode*)nodeArg;
    while (node->parent)
        node = node->parent;
    int total = reinterpret_cast<SoultreeObject*>(node)->CountNodes();
    CollisionSourceNode** list = (CollisionSourceNode**)operator new(total * 4, __FILE__, 2718);
    int one = 1;
    list[0] = node;
    reinterpret_cast<SoultreeObject*>(node)->CollectDescendants(&one, reinterpret_cast<SoultreeObject**>(list));
    stream->Read(&model->elementCount, 4, 1);
    stream->Read(&model->swept, 4, 1);
    model->elements = new(__FILE__, 2728) CollisionHullElement[model->elementCount];
    model->elementEnabled = (int*)operator new(model->elementCount * 4, __FILE__, 2729);
    model->elementHighlight = (int*)operator new(model->elementCount * 4, __FILE__, 2730);
    for (int i = 0; i < model->elementCount; i++) {
        int index;
        stream->Read(&index, 4, 1);
        model->elements[i].sceneNode = list[index];
        model->elements[i].relativeFrame = IdentityMatrix();
        ReadHullShape(stream, &model->elements[i]);
        model->elementEnabled[i] = 1;
    }
    operator delete(list);
}
