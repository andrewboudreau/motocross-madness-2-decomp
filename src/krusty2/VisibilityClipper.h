// VisibilityClipper.h
//
// The visibility clipper: tests boxes, spheres, quads and polygons against
// the camera's frustum and projects points and vertices to the screen. The
// game keeps one, g_visibilityClipper.
#ifndef VISIBILITY_CLIPPER_H
#define VISIBILITY_CLIPPER_H

class Camera;
struct VisibilityBoxVec;
struct VisibilityMatrix;
struct VisibilityVertex;
struct VisibilityCullPoint;

// TestBox takes the camera, its screen matrix, a box centre and half extents
// (three floats each) and an optional screen rect (0 here); it returns the
// number of box corners inside the frustum through `cornersInside`, and 0 when
// all eight corners fail one plane. `unused` is never read; callers pass an
// address there.
class VisibilityClipper {
public:
    int TestBox(Camera* camera, const float* matrix, const float* center,
                const float* extent, int* screenRect, int* cornersInside, int* unused);
    void TransformVectors(const VisibilityBoxVec* src, VisibilityBoxVec* dst,
                          const VisibilityMatrix* m, int count);
    int TestDot(const Camera* camera, const VisibilityBoxVec* a,
                const VisibilityBoxVec* b);
    void ProjectVertices(const Camera* camera, const VisibilityMatrix* m, int count,
                         const VisibilityVertex* vertices, VisibilityBoxVec* out,
                         int* codes);
    int ProjectPoint(const Camera* camera, const VisibilityMatrix* m,
                     const VisibilityBoxVec* p, VisibilityBoxVec* screen,
                     unsigned int* outCode);
    int CullQuad(const Camera* camera, const VisibilityBoxVec* points, int i0,
                 int i1, int i2, int i3);
    int CullPolygon(const Camera* camera, VisibilityCullPoint* points,
                    int count);
    int SphereInFrustum(const Camera* camera, const VisibilityMatrix* m,
                        const VisibilityBoxVec* center, float radius,
                        int* fullyInside);
};

#include "VisibilityClipperGlobal.h"

#endif
