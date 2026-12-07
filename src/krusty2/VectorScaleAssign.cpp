// VectorScaleAssign.cpp
//
// The out-of-line vector *=, for the bike code, which calls it rather than
// expand it.
#include "VectorScaleAssign.h"

BikeVec3ScaleAssign& BikeVec3ScaleAssign::operator*=(float scale)
{
    x *= scale;
    y *= scale;
    z *= scale;
    return *this;
}

