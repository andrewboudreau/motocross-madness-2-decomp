// Rectangle2D.cpp
//
// The rectangle's constructors, destructor and assignment, which the font
// textures and the text service call.

#include "Rectangle2D.h"

Rectangle2D::Rectangle2D(float x1, float y1, float x2, float y2) : topLeft(x1, y1), bottomRight(x2, y2)
{
}

Rectangle2D::Rectangle2D(const Rectangle2D& other) : topLeft(other.topLeft), bottomRight(other.bottomRight)
{
}

Rectangle2D::~Rectangle2D()
{
}

Rectangle2D& Rectangle2D::operator=(const Rectangle2D& other)
{
    if (this != &other) {
        topLeft = other.topLeft;
        bottomRight = other.bottomRight;
    }
    return *this;
}
