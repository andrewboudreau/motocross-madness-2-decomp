// Mechanics.cpp
//
// The math helpers of the rigid body: the zero matrix, the integration step,
// normalising a quaternion, turning one into a rotation matrix and back, the
// quaternion derivative and the vector normalisation. Math3D.h declares them,
// but the file does not include it: the header would give it a second copy
// of the vector constants, and retail's object has one.

#include <math.h>
#include <string.h>
#include "MatrixUtil.h"
#include "Vec3.h"
#include "FastMath.h"

// The file's own copy of the vector constants (zero and the three axes), as
// MatrixUtil.cpp has them; nothing here reads them.
static const Vector3 kVec3Zero = Vector3(0.0f, 0.0f, 0.0f);
static const Vector3 kVec3XAxis = Vector3(1.0f, 0.0f, 0.0f);
static const Vector3 kVec3YAxis = Vector3(0.0f, 1.0f, 0.0f);
static const Vector3 kVec3ZAxis = Vector3(0.0f, 0.0f, 1.0f);

// The quaternion, scalar part first.
#include "Quat.h"

// The quaternion QuatNormalize returns for a zero quaternion, and the rigid
// body's reset reads. It starts out as zero bytes; despite its name, nothing
// is known to set it to the identity.
Quat g_QuatIdentity;

// An all-zero matrix.
Matrix4 MatrixZero()
{
    Matrix4 m;
    memset(&m, 0, sizeof(m));
    return m;
}

// The two-step Adams-Bashforth update of n values: state += (3 * deriv - prev)
// * dt / 2, where prev, the second half of deriv, keeps the last step's.
//! codegen: the second half of deriv through a named pointer -> PHYSICS_MATH.md#integrateadamsbashforth2
void IntegrateAdamsBashforth2(float dt, int n, float* state, float* deriv)
{
    float* prev = deriv + n;
    for (int i = 0; i < n; i++) {
        state[i] += (deriv[i] * 3.0f - prev[i]) * dt * 0.5f;
        prev[i] = deriv[i];
    }
}

// q / |q|, or the shared fallback for a zero quaternion.
Quat QuatNormalize(const Quat& q)
{
    Quat result;
    float lengthSq = q.w * q.w + q.x * q.x + q.y * q.y + q.z * q.z;
    if (lengthSq == 0.0) {
        result = g_QuatIdentity;
    } else {
        float scale = 1.0f / (float)sqrt(lengthSq);
        result.w = q.w * scale;
        result.x = q.x * scale;
        result.y = q.y * scale;
        result.z = q.z * scale;
    }
    return result;
}

// The rotation matrix of q (row vectors, D3D layout), scaled by
// 2 / |q|^2 so that q need not be normalized.
Matrix4 QuatToMatrix(const Quat& q)
{
    Matrix4 m;
    float lengthSq = q.w * q.w + q.x * q.x + q.y * q.y + q.z * q.z;
    float s = lengthSq > 0.0f ? 2.0f / lengthSq : 0.0f;
    float xs = q.x * s;
    float ys = q.y * s;
    float zs = q.z * s;
    float wx = q.w * xs;
    float wy = q.w * ys;
    float wz = q.w * zs;
    float xy = q.x * ys;
    float xz = q.x * zs;
    float yz = q.y * zs;
    float xx = q.x * xs;
    float yy = q.y * ys;
    float zz = q.z * zs;

    m(0, 0) = 1.0f - (yy + zz);
    m(0, 1) = xy + wz;
    m(0, 2) = xz - wy;
    m(0, 3) = 0.0f;
    m(1, 0) = xy - wz;
    m(1, 1) = 1.0f - (xx + zz);
    m(1, 2) = yz + wx;
    m(1, 3) = 0.0f;
    m(2, 0) = xz + wy;
    m(2, 1) = yz - wx;
    m(2, 2) = 1.0f - (xx + yy);
    m(2, 3) = 0.0f;
    m(3, 0) = 0.0f;
    m(3, 1) = 0.0f;
    m(3, 2) = 0.0f;
    m(3, 3) = 1.0f;
    return m;
}

// dq/dt = 0.5 * q (x) (0, w). The scalar part is scaled by -0.5 rather than
// negating the sum.
Quat QuatDerivative(const Quat& q, const Vec3& w)
{
    Quat r;
    r.w = (q.x * w.x + q.y * w.y + q.z * w.z) * -0.5f;
    r.x = (q.w * w.x + q.y * w.z - q.z * w.y) * 0.5f;
    r.y = (q.w * w.y + q.z * w.x - q.x * w.z) * 0.5f;
    r.z = (q.w * w.z + q.x * w.y - q.y * w.x) * 0.5f;
    return r;
}

// The unit quaternion of the rotation in m's upper 3x3, from
// the largest of the four squared components.
Quat QuatFromMatrix(const Matrix4& m)
{
    Quat q;
    float s;
    float ww = (m(0, 0) + m(1, 1) + m(2, 2) + 1.0f) * 0.25f;
    float xx = (m(0, 0) + 1.0f - m(1, 1) - m(2, 2)) * 0.25f;
    float yy = (1.0f - m(0, 0) + m(1, 1) - m(2, 2)) * 0.25f;
    float zz = (1.0f - m(0, 0) - m(1, 1) + m(2, 2)) * 0.25f;

    if (ww > xx && ww > yy && ww > zz) {
        q.w = (float)sqrt(ww);
        s = 0.25f / q.w;
        q.x = (m(1, 2) - m(2, 1)) * s;
        q.y = (m(2, 0) - m(0, 2)) * s;
        q.z = (m(0, 1) - m(1, 0)) * s;
    } else if (xx > yy && xx > zz) {
        q.x = (float)sqrt(xx);
        s = 0.25f / q.x;
        q.w = (m(1, 2) - m(2, 1)) * s;
        q.y = (m(1, 0) + m(0, 1)) * s;
        q.z = (m(2, 0) + m(0, 2)) * s;
    } else if (yy > zz) {
        q.y = (float)sqrt(yy);
        s = 0.25f / q.y;
        q.w = (m(2, 0) - m(0, 2)) * s;
        q.x = (m(1, 0) + m(0, 1)) * s;
        q.z = (m(2, 1) + m(1, 2)) * s;
    } else {
        q.z = (float)sqrt(zz);
        s = 0.25f / q.z;
        q.w = (m(0, 1) - m(1, 0)) * s;
        q.x = (m(2, 0) + m(0, 2)) * s;
        q.y = (m(2, 1) + m(1, 2)) * s;
    }
    return q;
}

// The unit vector, from the table reciprocal square root. A vector whose
// squared length is already exactly 1 is returned unchanged.
//! codegen: y, x, z read in that order, x and y summed first -> PHYSICS_MATH.md#vec3normalize
Vec3 Vec3Normalize(const Vec3& v)
{
    float y = v.y, x = v.x, z = v.z;
    float sq = z * z + (x * x + y * y);
    if (sq == 1.0f)
        return v;
    float inv = FastInvSqrt(sq);
    return Vec3(v.x * inv, v.y * inv, v.z * inv);
}
