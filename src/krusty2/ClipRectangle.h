// ClipRectangle.h
//
// An axis-aligned clip rectangle in the x/y plane, with an outcode
// (Cohen-Sutherland) segment clipper and a polygon clipper that walks the
// rectangle's corners when the polygon wraps around it. The shadows clip their
// polygons with it.
#ifndef CLIP_RECTANGLE_H
#define CLIP_RECTANGLE_H

// A plain x/y/z point.
//! codegen: no constructor, so the corner array needs no constructor loop -> CDAUDIO_CLIPRECT.md#clippoint
struct ClipPoint {
    float x;
    float y;
    float z;
};

struct ClipSegment {
    ClipPoint start;
    ClipPoint end;
};

class ClipRectangle {
public:
    ClipRectangle();
    ~ClipRectangle();   // empty

    // Sets the edges and the corners.
    void Set(float left, float bottom, float right, float top);
    // The point's outcode: 1 left, 2 right, 4 below, 8 above.
    int Outcode(ClipPoint point);
    // Moves the segment's outside end onto the edge of one outcode bit.
    int IntersectEdge(const ClipSegment* segment, int outcode, ClipPoint* out);
    // Clips a segment to the rectangle.
    int ClipLine(const ClipSegment* segment, ClipSegment* out, int* enterEdge, int* exitEdge);
    // Clips a closed polygon; returns the output vertex count.
    int ClipPolygon(ClipPoint* points, ClipPoint* out, int count);

    float left;
    float bottom;
    float right;
    float top;
    ClipPoint corners[8];   // the four corners, twice
};

extern ClipRectangle* g_clipRectangle;  // the static instance

#endif
