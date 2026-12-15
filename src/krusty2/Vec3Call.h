// Vec3Call.h
//
// Vec3 with its three-float constructor declared only, for the places where
// retail calls the constructor out of line instead of expanding it.
#ifndef VEC3_CALL_H
#define VEC3_CALL_H

#include "Vec3.h"

//! codegen: the constructor called, not expanded -> VECTOR_CONSTRUCTORS.md#vec3call
struct Vec3Call : Vec3 {
    Vec3Call(float x_, float y_, float z_);
};

#endif
