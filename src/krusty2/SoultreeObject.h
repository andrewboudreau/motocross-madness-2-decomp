// SoultreeObject.h
//
// The scene-graph node: models and characters are trees of these, and each
// physics body moves one. A node has a name, a local matrix relative to its
// parent and a cached world matrix, bounds and a quadtree cell. soultree.cpp
// defines it; the physics code (through Math3D.h) and the rendering code
// (D3DIMSoulTree.h) share this declaration.
#ifndef MCM2_PHYSICS_COMMON_SOULTREEOBJECT_H
#define MCM2_PHYSICS_COMMON_SOULTREEOBJECT_H

class ParameterBlock;
class FileStream;

#include "QuadTreeObject.h"
#include "core/GameObject.h"
#include "Vec3.h"
#include "Matrix4.h"

struct Vector3;

class SoultreeObject : public QuadTreeObject, public GameObject {
public:
    // InitializePhysics passes 1; what the argument means is not known.
    explicit SoultreeObject(int flags);

    // Transforms.

    // Recomputes worldMatrix = localMatrix * parent->worldMatrix
    // (recursing up the parent chain first) unless worldValid is set.
    void UpdateWorldMatrix();

    // Clears worldValid on this node and invalidates the children.
    void InvalidateWorldMatrix();

    // Local direction -> world: returns v * R(world) (3x3, no translation).
    Vec3 LocalToWorldDirection(const Vec3& v);

    // Local point -> world: returns p * worldMatrix (with translation).
    Vec3 LocalToWorldPoint(const Vec3& p);

    // World direction -> local: returns v * transpose(R(world)), i.e.
    // the inverse rotation for an orthonormal world matrix. Copies worldMatrix to a
    // local and transposes it inline before the multiply.
    Vec3 WorldToLocalDirection(const Vec3& v);

    // World point -> local: returns p * inverse(worldMatrix) where the
    // inverse is the rigid-transform inverse (transposed rotation, translation
    // -(t * R^T)).
    Vec3 WorldToLocalPoint(const Vec3& p);

    // Write the local translation (localMatrix row 3) and invalidate the
    // world matrix.
    void SetPosition(float x, float y, float z);
    void SetPosition(const Vec3& p);

    // Writes the local translation to *out and returns out.
    //! codegen: an explicit out pointer, which the callers fill in place -> SOULTREE.md#getposition
    Vec3* GetPosition(Vec3* out);

    // Position of this node expressed in 'frame' space: the local
    // translation when frame == this, else the world translation, transformed by
    // frame->WorldToLocalPoint when frame is non-null.
    void GetPositionIn(SoultreeObject* frame, Vec3* out);

    // World matrix rows 2 and 1 expressed in 'frame' space via
    // frame->WorldToLocalDirection; (0,0,1) and (0,1,0) when frame == this.
    // Either output may be null.
    void GetAxesIn(SoultreeObject* frame, Vec3* axisZ, Vec3* axisY);

    // Depth-first search by name, visiting nextSibling before firstChild.
    // Returns 0 if absent.
    SoultreeObject* FindByName(const char* name);

    // Matrices and positions in another node's space. 'frame' conventions:
    // frame == this -> local space, frame == 0 -> world space, otherwise the
    // space of that node.

    // *out = this node's matrix in frame space: identity when frame ==
    // this, the world matrix when frame == 0, else world re-expressed in frame.
    // PhysicsRigidBody passes frame = 0 and feeds the result to QuatFromMatrix.
    void GetMatrixIn(SoultreeObject* frame, Matrix4* out);

    // Sets this node's matrix so that it equals *m in frame space.
    // frame == this copies *m to localMatrix (SetLocalMatrix). Otherwise *m is
    // converted in place, so m is not const.
    void SetMatrixIn(SoultreeObject* frame, Matrix4* m);

    // Despite the name this TRANSLATES: it converts the offset *p from 'frame'
    // space (directions through frame->LocalToWorldDirection and
    // parent->WorldToLocalDirection; frame == 0 through parent->WorldToLocalPoint
    // when there is a parent) and adds it with Translate.
    void SetPositionIn(SoultreeObject* frame, const Vec3* p);

    // The inverse of GetAxesIn. It builds a rotation whose row 2 is *axisZ and
    // row 1 is *axisY, given in 'frame' space, and stores it into localMatrix.
    // The local translation is saved first and restored afterwards, then
    // InvalidateWorldMatrix runs. With orthogonalize != 0 it forms
    // r = axisY x axisZ. keepZ != 0 recomputes axisY = axisZ x r; otherwise
    // axisZ = r x axisY. It then normalizes both (Vec3Normalize), and row 0 is
    // the cross of the other two (CrossProduct). frame == this multiplies by the
    // prior local matrix and returns without restoring its translation;
    // otherwise it goes through the frame's and the parent's matrices
    // (MatrixMultiply).
    void SetAxesIn(SoultreeObject* frame, const Vec3* axisZ, const Vec3* axisY,
                   int orthogonalize, int keepZ);

    // The hierarchy.

    // Sets subtreeDirty on this node and on every ancestor.
    void MarkSubtreeDirty();

    // Clears worldValid on this node and everything below it: recurses along
    // nextSibling first, then walks down firstChild while the flag was set.
    void InvalidateSiblingChain();

    // Makes 'child' the last child of this node, detaching it from its old parent.
    void AddChild(SoultreeObject* child);

    // Appends 'node' at the end of this node's sibling list (walks nextSibling).
    void AppendSibling(SoultreeObject* node);

    // Unlinks 'child' from this node's child list and clears its links. The
    // child's world matrix is invalidated first.
    void RemoveChild(SoultreeObject* child);

    // localMatrix = localMatrix * R(axis, angle) through MatrixMultiply, keeping
    // the local translation; the axis is normalized first (the same inline
    // axis-angle matrix as RotateAbout and SetRotation).
    void Rotate(Vec3 axis, float angle);

    // Rotates this node about the local-space point 'pivot'
    // so that the pivot stays where it was in the parent's space.
    void RotateAboutPoint(Vec3 pivot, Vec3 axis, float angle);

    // localMatrix = diag(x, y, z, 1) * localMatrix through an inline product
    // that leaves the local translation untouched, then InvalidateWorldMatrix.
    void Scale(float x, float y, float z);

    // For SteeringControl and D3DIMSoultreeMotnctrl.

    // A SetAxesIn-style setter taking the two axes by pointer
    // (axisZ, axisY, orthogonalize, keepZ); the pose and steering callers pass
    // them straight through.
    void SetAxesPtr(const Vec3* axisZ, const Vec3* axisY, int orthogonalize, int keepZ);

    // Rotate with the axis passed as three loose floats, as SteeringControl
    // calls it.
    void RotateAbout(float x, float y, float z, float angle);

    // For frame == this it adds 'delta' to the local translation and
    // invalidates the world matrix; otherwise it SETS the position to 'delta'
    // given in 'frame' space (frame->LocalToWorldPoint, then
    // parent->WorldToLocalPoint; frame == 0 stores it unchanged) through
    // SetPosition.
    void TranslateIn(SoultreeObject* frame, Vec3 delta);

    // Local rotation rows 2 and 1: the frame-less form of GetAxesIn.
    void GetAxes(Vec3* axisZ, Vec3* axisY);

    // The float SetPosition with the position as one Vec3, for the pose callers
    // in D3DIMSoultreeMotnctrl, which copy a Vec3 to the arguments word by word.
    void SetPositionVec3(Vec3 p);

    // The rendering code's Vector3 spellings of LocalToWorldPoint and
    // SetPositionVec3: the same functions.
    Vector3 LocalToWorldPoint(const Vector3& p);
    void SetPositionVec3(Vector3 p);

    // Appends this node to the node list (g_soultreeNodes) unless it is
    // already listed.
    void RegisterNode();

    // Removes this node from that list.
    void UnregisterNode();

    // 1 + the counts of nextSibling and firstChild, i.e. the nodes of
    // this node's subtree plus those of its later siblings.
    int CountNodes();

    // For the physics bodies.

    // *center / *extents = subtreeBoundsCenter / subtreeBoundsHalfExtent, after
    // UpdateSubtreeBounds when subtreeDirty is set (InitializePhysics derives the
    // box inertia from the extents).
    void GetSubtreeBounds(Vec3* center, Vec3* extents);

    // SetAxesPtr with the two axes as loose floats. InitializePhysics passes
    // 0,0,1, 0,1,0, 0, 1.
    void SetAxes(float zx, float zy, float zz, float yx, float yy, float yz,
                     int orthogonalize, int keepZ);

    // Placement, matrices and bounds.

    // Places this node so that its position is *p given in 'frame'
    // space: frame == this adds *p to the local translation; otherwise *p goes through
    // frame->LocalToWorldPoint (frame != 0) and parent->WorldToLocalPoint, then SetPosition.
    void SetPositionInFrame(SoultreeObject* frame, const Vec3* p);

    // Adds *delta to the local translation and invalidates the world matrix.
    void Translate(const Vec3* delta);

    // localMatrix = *m, then InvalidateWorldMatrix.
    void SetLocalMatrix(const Matrix4* m);

    // *out = localMatrix.
    void GetLocalMatrix(Matrix4* out);

    // Resets the local and world matrices of this node, its later siblings and
    // its descendants to identity (IdentityMatrix) and marks the world matrices stale.
    void ResetMatrices();

    // Appends every descendant to out[] (children first, level by level
    // per parent), advancing *count.
    void CollectDescendants(int* count, SoultreeObject** out);

    // Replaces the local rotation by the rotation about (x, y, z) by
    // 'angle' (radians), keeping the local translation.
    void SetRotation(float x, float y, float z, float angle);

    // Set and clear hidden.
    void SetFlag14c();
    void ClearFlag14c();

    // Creates the parameter block parameterBlock, attaches it to 'stream'
    // (index 1), loads through LoadHierarchyFromParameters and deletes the
    // block. The stream type is the one Parameterblocks.h names.
    void LoadFromParameters(FileStream* stream, int offset);

    // *center / *halfExtent = localBoundsCenter / localBoundsHalfExtent, after
    // UpdateLocalBounds when localBoundsValid is 0.
    void GetLocalBounds(Vec3* center, Vec3* halfExtent);

    // Refreshes subtreeBoundsCenter and subtreeBoundsHalfExtent from this node's
    // local bounds (when boundsFound is set) and every child's AccumulateBounds.
    void UpdateSubtreeBounds();

    // Grows the box (*have, *lo, *hi) by this node's subtree, expressed
    // through 'frame' (a world matrix).
    void AccumulateBounds(int* have, Vec3* lo, Vec3* hi, const Matrix4* frame);

    // World-space box (lo, hi) of the subtree bounds: the center goes through
    // the world matrix and the half extents through |R(world)|.
    void GetWorldBounds(Vec3* lo, Vec3* hi);

    // Inserts this node in the collision quadtree or updates its range,
    // using GetWorldBounds; the quadtree code is kept in quadtreeCell (15 = none).
    void UpdateQuadtreeCell();

    // Removes this node from the quadtree when inQuadtree is set and resets
    // inQuadtree / quadtreeCell.
    void RemoveFromQuadtree();

    virtual ~SoultreeObject();
    // The node's own virtual methods; D3DIMSoultreeObject overrides them.
    virtual void LoadHierarchy(FileStream* stream);   // node count, names, matrices, parent indices
    virtual void LoadHierarchyFromParameters();               // the "Object Hierarchy" rows of parameterBlock
    virtual void CreateNode(SoultreeObject** out);            // *out = new node (the loaders' and clone's factory)
    virtual void UpdateLocalBounds();                         // empty here; GetLocalBounds calls it while localBoundsValid is 0
    virtual void ResetLocalMatrices();                        // identity local matrices
    virtual void CloneFrom(SoultreeObject* src);              // clone src's tree into this
    virtual void CopySubtree(SoultreeObject* src, SoultreeObject* dst);
    // Forwards to every node of the chain that starts at firstChild, then runs
    // GameObject's own AttachRenderContext.
    virtual int AttachRenderContext(void* context);

    char name[0x80];               // compared by FindByName
    Matrix4 localMatrix;           // identity after construction
    Matrix4 worldMatrix;           // local * parent world
    int worldValid;                // 0 = worldMatrix stale
    SoultreeObject* parent;
    SoultreeObject* firstChild;
    SoultreeObject* nextSibling;
    SoultreeObject* prevSibling;   // previous sibling (AppendSibling/RemoveChild link it)
    // The constructor zeroes hidden through subtreeBoundsHalfExtent. LoadHierarchy
    // reads hidden, then localBoundsValid through subtreeBoundsHalfExtent, from
    // the node record; CopySubtree copies hidden and clears localBoundsValid.
    int hidden;                    // set/cleared by SetFlag14c / ClearFlag14c; read from
                                   // the node record; nonzero skips drawing
    int boundsFound;               // D3DIMSoulTree.h's name; UpdateSubtreeBounds / AccumulateBounds use the local bounds only when set
    int localBoundsValid;          // 0 makes GetLocalBounds call UpdateLocalBounds first
    Vec3 localBoundsCenter;        // returned by GetLocalBounds
    Vec3 localBoundsHalfExtent;    // half size per axis
    int subtreeBoundsValid;
    Vec3 subtreeBoundsCenter;      // returned by GetSubtreeBounds (refreshed when subtreeDirty)
    Vec3 subtreeBoundsHalfExtent;
    int subtreeDirty;              // set on self and all ancestors by MarkSubtreeDirty
    int drawsItself;               // 1 after construction; cleared while the quadtree renderer owns the node, D3DIMSoultreeObject's PrepareGeometry only prepares it when set
    int inQuadtree;                // nonzero while inserted in the quadtree (RemoveFromQuadtree tests and clears it)
    int quadtreeCell;              // quadtree cell code (15 = none) passed to Remove/UpdateRange
    int loadedNodeCount;           // node count of a loaded hierarchy (LoadHierarchy reads it, LoadHierarchyFromParameters stores the "Object Hierarchy" count)
    ParameterBlock* parameterBlock; // the parameter block LoadFromParameters and
                                   // LoadHierarchyFromParameters use
};

#endif
