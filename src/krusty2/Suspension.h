// Suspension.h
//
// The wheels' suspension. Shock holds the spring and damper; InlineShock slides
// along an axis (the bike's front fork) and RotatingShock swings an arm about
// one (the rear swing arm). Shock.cpp defines them.
#ifndef SUSPENSION_H
#define SUSPENSION_H

#include "GameObject.h"

// The shocks' vector, shaped like Math3D.h's Vec3. It is declared here so that
// the files that include this header do not take in Math3D.h's per-file
// constant vectors; Shock.cpp defines its own four below.
//! codegen: kept; Vec3 with a free LengthSquared changes InlineShock::SolveContact -> NAMING.md#vector-folds
struct ShockVec3 {
    float x, y, z;
    ShockVec3() {}
    ShockVec3(float x_, float y_, float z_) { x = x_; y = y_; z = z_; }
    float LengthSquared() const { return z * z + (x * x + y * y); }
    ShockVec3 operator-(const ShockVec3& o) const { return ShockVec3(x - o.x, y - o.y, z - o.z); }
    ShockVec3 operator+(const ShockVec3& o) const { return ShockVec3(x + o.x, y + o.y, z + o.z); }
    ShockVec3 operator*(float s) const { return ShockVec3(x * s, y * s, z * s); }
    ShockVec3& operator+=(const ShockVec3& o) { x += o.x; y += o.y; z += o.z; return *this; }
};

//! codegen: the x and y products bracketed -> compiler/OPERAND_ORDER.md#11-written-order-and-reassociation
inline float ShockDot(const ShockVec3& a, const ShockVec3& b) { return a.z * b.z + (a.x * b.x + a.y * b.y); }

// The out-of-line vector calls, the same functions Math3D.h declares for Vec3
// (Vec3DotCall, Vec3ScaleCall).
float ShockDotCall(const ShockVec3& a, const ShockVec3& b);
ShockVec3 ShockScaleCall(const ShockVec3& v, float s);
ShockVec3 ShockAddCall(const ShockVec3& a, const ShockVec3& b);
float ShockLength(const ShockVec3& v);                                       // 1.0 when |v|^2 == 1, else FastSqrt

//! codegen: the first products bracketed -> compiler/OPERAND_ORDER.md#31-the-cross-product-copy
inline ShockVec3 ShockCross(const ShockVec3& a, const ShockVec3& b)
{
    return ShockVec3((a.y * b.z) - a.z * b.y, (a.z * b.x) - a.x * b.z, (a.x * b.y) - a.y * b.x);
}

// Shock.cpp's constant vectors: zero and the three axes.
extern const ShockVec3 kShockZero;
extern const ShockVec3 kShockAxisX;
extern const ShockVec3 kShockAxisY;
extern const ShockVec3 kShockAxisZ;

// A scene node (SoultreeObject) as the shocks see it: only the calls they make.
//! codegen: kept with ShockVec3 -> NAMING.md#remaining-views-w6-t4
class ShockNode {
public:
    void SetPosition(float x, float y, float z);
    void SetPosition(ShockVec3 p);                           // the same call, the position by value
    void SetPositionVec(const ShockVec3& p);
    void GetPositionIn(ShockNode* frame, ShockVec3* out);
    void SetMatrixLike(const void* m);
    void Rotate(ShockVec3 axis, float angle);
};

// Every shock is a MovingPart, the part of the model it moves.
#include "MovingPart.h"

class Shock : public MovingPart {
public:
    Shock(const char* name, SoultreeObject* root, float stiffnessMin, float stiffnessMax, float dampingRatio,
          float speedThreshold, float retractScale);
    ~Shock();
    virtual void Reset();
    virtual void ClearForces();      // (shared by InlineShock/RotatingShock)
    // speedOut is not used.
    void ApplyDamping(float loadWeight, float massFactor, float dt, float* speedOut);

    int atLimit;
    int extending;
    ShockVec3 spring;
    ShockVec3 damper;
    float ratio;
    ShockVec3 displacement;
    ShockVec3 stepDisplacement;      // this step's share of displacement: (length - prevLength) / length of it, zero at length 0;
                                     //       SolveContact's load subtracts its normal component, the tire adds it to the contact
    float prevLength;
    float clearedLength;             // the length when ClearForces ran; the swing arm's SolveContact measures from it
    float impulseScale;              // the bike's launch impulse sets it; the vehicle's shock forces use it
    float length;
    float stiffnessMin;
    float stiffnessMax;
    float dampingRatio;
    float speedThreshold;
    float retractScale;              // Retract divides the retraction by carrier->leanCos * it
    ShockVec3 velocity;
    float speed;
};


// The wheel, as the vehicle passes it to Retract.
struct ShockCarrier {
    char field_0x00[0x2a4];
    float leanCos;  // the wheel's leanCos (Tire.h)
};

class InlineShock : public Shock {
public:
    InlineShock(const char* name, SoultreeObject* root, ShockNode* anchorNode, float minLength, float stiffnessMin,
                float stiffnessMax, float dampingRatio, float speedThreshold,
                float retractScale);
    ~InlineShock();
    virtual void Reset();
    void UpdateAxis(ShockNode* wheelNode, ShockNode* mountNode);
    void Retract(float amount, const ShockCarrier* carrier);
    void ClampAndStep(float maxDelta, float dt, ShockVec3& pos);
    void SolveContact(float dt, const ShockVec3* offset, const ShockVec3* base,
                      const ShockVec3* point, const ShockVec3* normal, float limit,
                      float* outLoad, int* outActive);

    ShockVec3 axis;
    float minLength;                 // UpdateAxis lowers it to the measured length
    ShockNode* anchorNode;           // SolveContact reads its position
    float axisLength;                // minLength at first; UpdateAxis stores the measured length
};

// Projection of v onto 'onto' (zero when 'onto' is the zero vector), cdecl with a
// hidden return pointer.
ShockVec3 ShockProject(const ShockVec3& v, const ShockVec3& onto);

class RotatingShock : public Shock {
public:
    RotatingShock(const char* name, SoultreeObject* root, float maxAngle, float armLength, float stiffnessMin,
                  float stiffnessMax, float dampingRatio, float speedThreshold, float retractScale,
                  int axisId, const ShockVec3* axisOverride);
    ~RotatingShock();
    virtual void Reset();
    void Retract(float amount, const ShockCarrier* carrier);
    void ClampAndStep(float maxDelta, float dt);
    void SolveContact(float dt, const ShockVec3* axisA, const ShockVec3* axisB,
                      const ShockVec3* point, const ShockVec3* normal, const ShockVec3* offsetA,
                      const ShockVec3* offsetB, float limit, float* outLoad,
                      int* outActive);

    float maxAngle;                  // the arm's swing at full travel
    float chord;                     // 2 * sin(maxAngle * 0.5) * armLength: the travel at full swing
    float armLength;
    float armLengthSq;               // armLength * armLength
    float angle;                     // zeroed in Reset, accumulates the rotation applied by Retract
    ShockVec3 rotationAxis;          // axisOverride when given, else +/-X or +/-Z picked by axisId
    int axisId;                      // 1: -X, 2: -Z, 3: +Z, otherwise +X
};

#endif
