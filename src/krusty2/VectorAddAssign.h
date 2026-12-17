// VectorAddAssign.h
//
// The in-place vector addition the bounding-box tree queries and the
// constraint collision model call out of line.
#ifndef VECTOR_ADD_ASSIGN_H
#define VECTOR_ADD_ASSIGN_H
#include "Vec3.h"

//! codegen: the out-of-line operator+= the callers call -> VECTORADDASSIGN.md#source-and-call-boundaries
struct Vec3AddAssignCall : Vec3 {
    Vec3AddAssignCall() {}
    Vec3AddAssignCall& operator+=(const Vec3& v);
};

#endif
