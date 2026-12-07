// Rectangle2D.h
//
// Screen points and rectangles: a rectangle is two points, its top-left
// corner and its bottom-right corner. The font textures and the text service
// use them.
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

// Only what FontTexture.cpp and TextService.cpp use is declared.
class Rectangle2D {
public:
    Rectangle2D(float x1, float y1, float x2, float y2); // points (x1, y1) and (x2, y2)
    Rectangle2D(const Rectangle2D& other);
    virtual ~Rectangle2D();
    Rectangle2D& operator=(const Rectangle2D& other);

    // Inline: TextService's constructor addresses the rectangle once.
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

// Globals holding 0, 1, 2 and 3: FontTexture::Load reads a font cell's
// rectangle through them, in x1, y1, x2, y2 order.
extern int g_UnknownGlobal57972c;
extern int g_UnknownGlobal568468;
extern int g_UnknownGlobal56846c;
extern int g_UnknownGlobal568470;

#endif
