// Math3D.h
//
// The vector, matrix and quaternion math of the physics and the scene. Vec3
// is three floats; Matrix4 multiplies row vectors (v' = v * M) and keeps the
// translation in its last row. Every file that includes this header gets its
// own copy of the four vector constants.
#ifndef MCM2_PHYSICS_COMMON_MATH3D_H
#define MCM2_PHYSICS_COMMON_MATH3D_H

#include "Vec3.h"
#include "Vec3Ops.h"

inline float DotProduct(const Vec3& a, const Vec3& b) { return a.x * b.x + a.y * b.y + a.z * b.z; }
inline float SquareMagnitude(const Vec3& v) { return v.x * v.x + v.y * v.y + v.z * v.z; }

// a x b.
//! codegen: both products bracketed -> PHYSICS_MATH.md#crossproduct
inline Vec3 CrossProduct(const Vec3& a, const Vec3& b)
{
    Vec3 r;
    r.x = (a.y * b.z) - (a.z * b.y);
    r.y = (a.z * b.x) - (a.x * b.z);
    r.z = (a.x * b.y) - (a.y * b.x);
    return r;
}

// The 4x4 matrix, row-major (D3DMATRIX layout).
#include "Matrix4.h"

// FastSqrt and FastInvSqrt.
#include "FastMath.h"

// Quaternion {w, x, y, z}, scalar part first.
#include "Quat.h"

// An all-zero matrix; not an identity.
Matrix4 MatrixZero();

// The inverse of the upper 3x3 of m, taken by value; zero when its
// determinant is 0.
Matrix4 MatrixInverse(Matrix4 m);

// The unit quaternion of the rotation in the upper 3x3 of m, by the trace
// and the largest diagonal.
Quat QuatFromMatrix(const Matrix4& m);

// The rotation matrix of q (row vectors, no translation). It scales by
// 2 / |q|^2, so q need not be a unit quaternion; a zero q gives the identity.
Matrix4 QuatToMatrix(const Quat& q);

// q / |q|, or g_QuatIdentity when |q|^2 is 0.
Quat QuatNormalize(const Quat& q);

// The rate of change of an orientation q turning at the angular velocity w:
// dq/dt = 0.5 * q (x) (0, w).
Quat QuatDerivative(const Quat& q, const Vec3& w);

// PhysicsBody.h's default IntegrateFn, which the PhysicsBody constructor
// installs: a two-step Adams-Bashforth step,
//   state[i] += (3*deriv[i] - deriv[n+i]) * dt * 0.5f;  deriv[n+i] = deriv[i];
void IntegrateAdamsBashforth2(float dt, int n, float* state, float* deriv);

// QuatNormalize's answer for a zero quaternion; PhysicsRigidBody::ResetState
// clears the orientation derivatives with it. Nothing writes it, so it stays
// all zero, not {1, 0, 0, 0}.
extern Quat g_QuatIdentity;

// Row-vector rotation v * M using only the upper 3x3 (no translation):
//   r.x = v.x*_11 + v.y*_21 + v.z*_31, and so on.
// The PhysicsRigidBody step rotates by the inertia (I*w) and by the
// inverse inertia (invInertia*tau) with it.
//! codegen: v by value: retail copies it to the stack before the multiply -> PHYSICS_MATH.md#rotatevector
inline Vec3 RotateVector(Vec3 v, const Matrix4& m)
{
    Vec3 r;
    r.x = v.x * m._11 + v.y * m._21 + v.z * m._31;
    r.y = v.x * m._12 + v.y * m._22 + v.z * m._32;
    r.z = v.x * m._13 + v.y * m._23 + v.z * m._33;
    return r;
}

// The zero vector and the three unit axes. Each file that includes this
// header has its own four, built when the program starts.
//! codegen: these four copy-initialised: each is built in a temporary and copied -> PHYSICS_MATH.md#the-vector-constants
static const Vec3 kVec3Zero = Vec3(0.0f, 0.0f, 0.0f);
static const Vec3 kVec3XAxis = Vec3(1.0f, 0.0f, 0.0f);
static const Vec3 kVec3YAxis = Vec3(0.0f, 1.0f, 0.0f);
static const Vec3 kVec3ZAxis = Vec3(0.0f, 0.0f, 1.0f);

// v at unit length; v itself when |v|^2 is exactly 1.
Vec3 Vec3Normalize(const Vec3& v);

// out = b * a for row vectors (b applied first); both by value.
void MatrixMultiply(Matrix4* out, Matrix4 a, Matrix4 b);

// The angles of the frame given by a forward vector a and an up vector b,
// written through seven pointers; returns 0 when any of the first three
// pointers is null, else 1. The callers ignore the result.
int OrientationAnglesFromVectors(Vec3 a, Vec3 b, float* yaw, float* pitch, float* roll,
                                 float* sinRoll, float* cosRoll, float* cosPitch,
                                 float* sinPitch);

// Adds an acceleration to a body's acceleration without letting it start an
// axis at rest or reverse a moving one. Each pointer is 3 floats. For
// each axis k (bit 1<<k of mask), when added[k] != 0:
//   * mask bit clear and velocity[k] == 0: if accel[k] != 0 and its sign differs from
//     added[k]'s, accel[k] += added[k] when |accel[k]| > |added[k]|, else accel[k] = 0.
//     Nothing happens when the signs are equal or accel[k] == 0.
//   * otherwise, with t = velocity[k] + dt*accel[k] and d = dt*added[k]:
//     accel[k] += added[k] when sign(t) == sign(d), when |t| > |d|, or when t == 0.
//     Otherwise velocity[k] = accel[k] = 0.
// ApplyWorldTorque passes the angular velocity, the angular acceleration and
// the torque's local acceleration.
void AddAccelerationWithoutReversal(float* velocity, float* accel, const float* added,
                                    float dt, unsigned char mask);

// The vector operators as functions of their own, for the calls the game
// makes to them instead of expanding them inline.

// a.b
float Vec3DotCall(const Vec3* a, const Vec3* b);

// *out = s * *v, the vector-times-float operator; returns out.
Vec3* Vec3ScaleCall(Vec3* out, const Vec3* v, float s);

// *out = *a + *b, the vector sum operator; returns out.
Vec3* Vec3AddCall(Vec3* out, const Vec3* a, const Vec3* b);

// *out = *a - *b, the vector difference operator; returns out.
Vec3* Vec3SubtractCall(Vec3* out, const Vec3* a, const Vec3* b);

// a x b, the out-of-line CrossProduct.
Vec3 CrossProductCall(const Vec3& a, const Vec3& b);

// The scene nodes' local and world transforms are SoultreeObject's, which
// the physics reaches through its node pointers.
#include "SoultreeObject.h"

#endif
