// VisibilityClipper.h
//
// The visibility clipper: tests boxes, spheres, quads and polygons against
// the camera's frustum and projects points and vertices to the screen. The
// game keeps one, g_visibilityClipper.
#ifndef VISIBILITY_CLIPPER_H
#define VISIBILITY_CLIPPER_H

class Camera;
struct Vec3;
struct Matrix4;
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
    void TransformVectors(const Vec3* src, Vec3* dst,
                          const Matrix4* m, int count);
    int TestDot(const Camera* camera, const Vec3* a,
                const Vec3* b);
    void ProjectVertices(const Camera* camera, const Matrix4* m, int count,
                         const VisibilityVertex* vertices, Vec3* out,
                         int* codes);
    int ProjectPoint(const Camera* camera, const Matrix4* m,
                     const Vec3* p, Vec3* screen,
                     unsigned int* outCode);
    int CullQuad(const Camera* camera, const Vec3* points, int i0,
                 int i1, int i2, int i3);
    int CullPolygon(const Camera* camera, VisibilityCullPoint* points,
                    int count);
    int SphereInFrustum(const Camera* camera, const Matrix4* m,
                        const Vec3* center, float radius,
                        int* fullyInside);
};

#include "VisibilityClipperGlobal.h"

#endif
