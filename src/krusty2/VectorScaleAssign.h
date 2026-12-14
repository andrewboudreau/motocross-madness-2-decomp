// VectorScaleAssign.h
//
// The vector scale the bike code calls out of line.
#ifndef VECTOR_SCALE_ASSIGN_H
#define VECTOR_SCALE_ASSIGN_H
#include "Vec3.h"

//! codegen: Bike.cpp's out-of-line operator*= -> BIKE.md#data-and-views
struct BikeVec3ScaleAssign : Vec3 {
    BikeVec3ScaleAssign& operator*=(float scale);
};

#endif
