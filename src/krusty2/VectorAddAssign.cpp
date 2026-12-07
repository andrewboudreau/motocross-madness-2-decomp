// VectorAddAssign.cpp
//
// The out-of-line vector +=, for the box tree query, which calls it rather than
// expand it.
#include "VectorAddAssign.h"

// Each component is read and written before the next is read, so the vectors
// may overlap.
Vec3AddAssignCall& Vec3AddAssignCall::operator+=(const Vec3& vector)
{
    x += vector.x;
    y += vector.y;
    z += vector.z;
    return *this;
}
