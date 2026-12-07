// GraphicsTest.h
//
// The debug drawing base: a GameObject that draws lines, circles, spheres,
// boxes and markers in its draw colour. The collision objects and the physics
// bodies derive from it.
#ifndef GRAPHICS_TEST_H
#define GRAPHICS_TEST_H

#include "core/GameObject.h"

struct Vec3;
struct Matrix4;

class GraphicsTest : public GameObject {
public:
    explicit GraphicsTest(int flags);           // forwards flags to the GameObject constructor
    virtual ~GraphicsTest();

    // Non-virtual GraphicsTest methods used by CollisionObject::Render3D.
    // SetDrawColor with alpha: drawColor = a<<24 | r<<16 | g<<8 | b.
    void SetDrawRGBA(int r, int g, int b, int a);
    // No texture, diffuse alpha stage states, alpha blending on.
    void BeginAlphaBlend();
    // A wire sphere of `segments` rings about `center`.
    void DrawSphere(const Vec3* center, float radius, int segments);
    // A circle of `segments` line segments (at most 64) around `axis`.
    void DrawCircle(const Vec3* center, float radius, const Vec3* axis, int segments);
    // Debug line drawing: SetDrawColor packs 0xff000000 | r<<16 | g<<8 | b into
    // drawColor; DrawBox draws an oriented box from a centre, half extents and a
    // transform; DrawLine a line between two world points; DrawMarker three
    // short lines through a point.
    void SetDrawColor(int r, int g, int b);
    void DrawBox(const Vec3* center, const Vec3* halfExtents, const Matrix4* xf);
    void DrawLine(const Vec3* from, const Vec3* to);
    void DrawMarker(const Vec3* p, float size);

    int drawColor;                   // packed draw color (SetDrawColor)
    int specularColor;                // zeroed by the constructor; the debug lines copy it into each vertex's specular
};

typedef char graphics_test_assert_sizeof[(sizeof(GraphicsTest) == 0x34) ? 1 : -1];

#endif
