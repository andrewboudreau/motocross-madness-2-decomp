// Vec3.h
//
// The 3D vector: three floats, with d3dvec.inl's constructors, index accessor
// and compound operators. Vec3Ops.h has the free operators, Math3D.h the rest
// of the vector math.
#ifndef VEC3_H
#define VEC3_H

struct Vec3 {
    float x, y, z;

    Vec3() {}
    Vec3(float x_, float y_, float z_) { x = x_; y = y_; z = z_; }
    // d3dvec.inl's single-value constructor.
    //! codegen: the chained assignment, which stores z, y, x -> VEHICLE.md#distributecontactforce
    Vec3(float f) { x = y = z = f; }

    float& operator[](int i) { return (&x)[i]; }
    const float& operator[](int i) const { return (&x)[i]; }

    Vec3& operator+=(const Vec3& v) { x += v.x; y += v.y; z += v.z; return *this; }
    Vec3& operator-=(const Vec3& v) { x -= v.x; y -= v.y; z -= v.z; return *this; }
    Vec3& operator*=(float s) { x *= s; y *= s; z *= s; return *this; }
    Vec3& operator/=(float s) { x /= s; y /= s; z /= s; return *this; }
};

#endif
