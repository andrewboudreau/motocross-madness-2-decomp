// Point2D.cpp
//
// The point's constructors, destructor and assignment; the rectangle's methods
// call them.

#include "Rectangle2D.h"

Point2D::Point2D(float x, float y) : x(x), y(y)
{
}

Point2D::Point2D(const Point2D& other) : x(other.x), y(other.y)
{
}

Point2D::~Point2D()
{
}

Point2D& Point2D::operator=(const Point2D& other)
{
    if (this != &other) {
        x = other.x;
        y = other.y;
    }
    return *this;
}
