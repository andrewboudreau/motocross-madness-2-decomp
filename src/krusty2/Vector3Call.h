// Vector3Call.h
//
// Vector3 with its three-float constructor declared only, for the places
// where retail calls the constructor out of line instead of expanding it.
#ifndef VECTOR3_CALL_H
#define VECTOR3_CALL_H

#include "MatrixUtil.h"

// Its float arguments round each component.
//! codegen: the constructor called, not expanded -> VECTOR_CONSTRUCTORS.md#vector3call
struct Vector3Call : Vector3 {
    Vector3Call(float x_, float y_, float z_);
};

#endif
