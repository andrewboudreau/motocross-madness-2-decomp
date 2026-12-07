// RTTI: Point2D (no bases; vtable 0x00556f78, one slot: the deleting
// destructor 0x004d28d0, which calls 0x004d2910). 0xc bytes: two floats.
// The out-of-line methods sit at 0x004d28b0..0x004d2936 (Point2D.cpp).
// Names are provisional.
#ifndef RECTANGLE2D_H
#define RECTANGLE2D_H

class Point2D {
public:
    Point2D(float x, float y);
    Point2D(const Point2D& other);
    virtual ~Point2D();
    Point2D& operator=(const Point2D& other);

    float x;
    float y;
};

// RTTI: Rectangle2D (vtable 0x005577fc, one slot: the deleting destructor
// 0x004e8b40). 0x1c bytes: two points at +0x04 and +0x10, built by
// 0x004d28b0 from two values and copied by 0x004d28f0. Its code sits among
// ResourceManager.cpp's literals. Only what FontTexture.cpp and
// TextService.cpp use is declared; names are provisional.
class Rectangle2D {
public:
    Rectangle2D(float x1, float y1, float x2, float y2); // points (x1, y1) and (x2, y2)
    Rectangle2D(const Rectangle2D& other);
    virtual ~Rectangle2D();
    Rectangle2D& operator=(const Rectangle2D& other);

    // Inline (TextService.cpp's constructor addresses the rectangle once).
    void SetCorners(float x1, float y1, float x2, float y2)
    {
        topLeft.x = x1;
        topLeft.y = y1;
        bottomRight.x = x2;
        bottomRight.y = y2;
    }

    Point2D topLeft;                             // (x1, y1): the glyph origin TextService scales
    Point2D bottomRight;                         // (x2, y2): minus topLeft, the extent
};

// Globals holding 0 (0x0057972c, .bss), 1 (0x00568468), 2 (0x0056846c) and
// 3 (0x00568470): FontTexture.cpp reads them as indices into a four-value
// rectangle record (x1, y1, x2, y2 order presumed).
extern int g_UnknownGlobal57972c;
extern int g_UnknownGlobal568468;
extern int g_UnknownGlobal56846c;
extern int g_UnknownGlobal568470;

#endif
