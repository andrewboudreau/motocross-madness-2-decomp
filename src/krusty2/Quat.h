// Quat.h
//
// The quaternion, apart from Math3D.h so that PhysicsBody.h can declare its
// derivative arrays without taking in Math3D.h's per-file constant vectors
// (wrecker.cpp, which includes PhysicsBody.h, defines its own set). Math3D.h
// includes this header.
#ifndef QUAT_H
#define QUAT_H

// A quaternion {w, x, y, z}, the scalar part first.
//! codegen: no constructors -> QUATUTIL.md#types
struct Quat {
    float w, x, y, z;
};

#endif
