// D3DIMSoulTree.h
//
// The Direct3D soultree model: a soultree node hierarchy with levels of
// detail, each a set of surfaces of lit vertices drawn with the model's
// materials.
#ifndef D3DIM_SOUL_TREE_H
#define D3DIM_SOUL_TREE_H

#include "GameObject.h"
#include "MatrixUtil.h"
#include "SoultreeLodSettings.h"
#include "TextureLoader.h"

struct Vec3;
class LightManager;
class RenderTarget;
class SoultreeMaterial;
class TextureMapManager;
class ParameterBlock;
class FileStream;

// The soultree node, declared once for every unit.
#include "SoultreeObject.h"

// A vertex in the D3DLVERTEX layout: position, reserved, colour, specular,
// texture coordinates.
struct SoultreeVertex {
    Vector3 position;
    int reserved;
    unsigned int diffuse;
    unsigned int specular;
    float tu;
    float tv;
};

// A vertex group of a surface: the vertices one node moves.
// TransformVertexGroups carries its local vertices through the node's world
// matrix into vertices.
struct SoultreeVertexGroup {
    SoultreeObject* node;                      // node
    int vertexCount;                           // vertex count
    SoultreeVertex* vertices;                  // this group's range of the surface's drawn vertices
    SoultreeVertex* localVertices;             // the same range of its local (node-space) vertices
    Vector3* normals;                          // normals
};

// The texture coordinates of one vertex.
struct SoultreeUV {
    float u;
    float v;
};

// A surface's materials.
//! codegen: a struct, as retail copies the pair as one value -> D3DIMSOULTREE.md#soultreemateriallist
struct SoultreeMaterialList {
    int count;                                 // material count
    int* indices;                              // material indices
};

// A surface of a level of detail ("LOD %i - Surface %i" in the .slt keys).
struct SoultreeSurface {
    int groupCount;                            // face group count
    SoultreeVertexGroup* groups;
    int vertexCount;                           // vertex count
    int faceCount;                             // face count
    SoultreeVertex* vertices;                  // drawn vertices (world space; DrawIndexedPrimitive)
    SoultreeVertex* localVertices;             // node-space vertices as loaded; TransformVertexGroups carries them into vertices
    Vector3* normals;                          // normals
    unsigned short* indices;                   // indices, three per face
    SoultreeMaterialList materials;            // copied as one value by MorphBastardModifier's mesh copy
    SoultreeUV* uvs;                           // texture coordinates
    float mappingScale;                        // 1.0 after loading
    int mappingOffsetU;
    int mappingOffsetV;
};

// A rectangle on the screen, in pixels.
struct SoultreeScreenRect {
    int left;
    int top;
    int right;
    int bottom;
};

// A level of detail.
struct SoultreeLod {
    int surfaceCount;                          // surface count
    SoultreeSurface* surfaces;
};



// Transforms `count` points from `source` by `matrix` into `target`;
// `sourceStride` 0 means `targetStride` (MatrixUtil.h's ProjectPoints takes the same arguments).
void TransformPoints(void* target, const void* source, const Matrix4* matrix, int count,
                     int targetStride, int sourceStride);

class D3DIMSoultreeObject : public SoultreeObject {
public:
    explicit D3DIMSoultreeObject(int flags);
    virtual ~D3DIMSoultreeObject();
    virtual void LoadHierarchy(FileStream* stream);
    virtual void LoadHierarchyFromParameters();
    virtual void CreateNode(SoultreeObject** out);
    virtual void UpdateLocalBounds();
    virtual void ResetLocalMatrices();
    virtual void CloneFrom(SoultreeObject* source);
    virtual void CopySubtree(SoultreeObject* source, SoultreeObject* target);
    // Loads the model `name` (".slb" from the resource manager, else ".slt")
    // and returns the GameObject base, which callers hand straight to
    // AppendChild. `owner` becomes the render context, `lights` lights the
    // vertices, `textures` is copied into textureOptions when `useOptions` is
    // set, and `useOptions` is also the load flag handed to the materials.
    virtual GameObject* LoadModel(RenderTarget* owner, const char* name, const LightManager* lights,
                                  const TextureContext* textures, int useOptions);

    // GameObject slots (`this` is the GameObject subobject).
    virtual void Disable();
    virtual void Enable();
    virtual int Tick(float frameTime);
    virtual int PrepareGeometry();
    virtual int Render3D();

    void AddModifier(GameObject* modifier);        // appends to the first list
    // Remove a modifier from the first or the second modifier list.
    void RemoveModifier(GameObject* modifier);
    void RemoveSecondModifier(GameObject* modifier);

    void UpdateMaterialTexelRatios();
    void TransformVertexGroups(int lod);           // transforms the vertex groups
    void DrawCurrentLod();                         // draws the current level of detail
    void SelectLod(Vector3* center, Vector3* extents);             // picks the level of detail
    void DrawScreenRect(SoultreeScreenRect* rect); // outlines a screen rectangle
    void ComputeSubtreeBounds();                   // bounding boxes of the subtree
    void DrawAxisGizmo();                  // axes of the subtree
    void DrawBoxOutline(Vector3 center, Vector3 extents, int flag); // outlines a box
    void DrawWireframe(SoultreeSurface* surface);                 // wireframe
    void DrawNormals(SoultreeSurface* surface);                   // normals
    void DrawVertexCrosses(SoultreeSurface* surface);             // vertex crosses
    void GetPart(int surface, SoultreeVertex** vertices, int* vertexCount,
                               unsigned short** indices, int* indexCount, int unused, int lod);
    int ReadLods();                                // reads the levels of detail
    void ComputeAllBounds();                       // local bounds on every node, then subtree bounds
    void SetUseLighting(int value);         // sets useLighting and the dirty flag
    void ClearScreenRects();                  // zeroes both screen rectangles, then SetFlag14c
    void CopyMaterials(D3DIMSoultreeObject* source); // new materials copied from source
    int ReplaceMaterialTexture(int index, const char* name, TextureContext* textures); // textures unused
    void SetLod(int lod);
    void SetLowestLod(int lod);
    void SetLodThreshold(float value);
    void RemoveAllModifiers();
    void AddSecondModifier(GameObject* modifier);
    void RemoveAllSecondModifiers();
    int GetVertexCount();
    int GetSurfaceCount(int lod);         // surface count
    int NodeMovesVertices(SoultreeObject* node, int lod);     // node moves vertices
    void ApplyLodSettings(int index);

    int useLighting;                           // gates the light manager's vertex lighting (SetUseLighting)
    int showNormals;                           // DrawNormals per surface (debug)
    int showVertexCrosses;                     // DrawVertexCrosses per surface (debug)
    int showWireframe;                         // DrawWireframe per surface (debug)
    int texturePerspective;                    // D3DRENDERSTATE_TEXTUREPERSPECTIVE while drawing
    int gouraudShading;                        // D3DRENDERSTATE_SHADEMODE: gouraud when set, else flat
    LightManager* lightManager;                // lights the vertices (LoadModel's `lights`)
    char modelName[0x80];                      // name (0x7f characters)
    TextureMapManager* textureManager;         // texture manager (first option dword)
    int textureFormat;                         // texture format, 555
    TextureContext textureOptions;             // LoadModel's texture context; the materials' Attach takes its address
    int field_0x260;
    int modifierCount;                         // first modifier list
    GameObject** modifierList;
    int secondModifierCount;                   // second modifier list
    GameObject** secondModifierList;
    int lodCount;                              // level-of-detail count
    int lowestLod;                             // lowest level of detail
    int currentLod;                            // current level of detail
    float* autoLodDistances;                   // "AutoLOD#%i" distances
    float inverseLodThreshold;                 // 1 / SetLodThreshold's value; SelectLod takes level i + 1 while scale * autoLodDistances[i] < threshold
    int useAutoLod;                            // "UseAutoLOD"
    SoultreeLod* lodTable;
    SoultreeMaterial** materialTable;          // materials
    int materialCount;                         // material count
    SoultreeScreenRect screenRect;      // projected bounds (PrepareGeometry); Render3D bumps right and bottom
    SoultreeScreenRect field_0x2a8;
    float lastFrameTime;                       // frame time (Tick)
    Vector3 lastScrollPosition;                // world position at the last mode 2 texture scroll
    float textureScroll;                       // texture scroll (drawing modes 1 and 2)
    int loadFlag;                              // load flag (LoadModel)
    int showBounds;                            // Render3D outlines screenRect and draws bounds and axes (debug)
    int visible;                               // 1 after construction; PrepareGeometry sets it from the clipper test, Render3D skips drawing when 0
};

#endif
