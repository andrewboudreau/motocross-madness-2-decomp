// Math3D.cpp
//
// The out-of-line math helpers Math3D.h declares: the zero matrix, the
// integration step, the quaternion derivative and the vector normalisation.
#include <string.h>
#include "Math3D.h"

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
