// SteeringControl.h
//
// The steering of a wheel: a scene node that follows a frame, turned about the
// steering axis by the steering angle.
#ifndef STEERING_CONTROL_H
#define STEERING_CONTROL_H

class SteeringControl {
public:
    SteeringControl(float scale, float t, const Vec3* axisZ, const Vec3* axisY);
    // The vehicle's destructor deletes it.
    ~SteeringControl();
    int SetAxisFromDirection(const Vec3* worldDir, SoultreeObject* frame);
    int SetAxisFromPoints(SoultreeObject* from, SoultreeObject* to, SoultreeObject* frame);
    void SetAngle(float newAngle, SoultreeObject* frame);
    void AddAngle(float delta, SoultreeObject* frame);

    SoultreeObject* node; // the turned node, created by the constructor
    float angle;          // set by SetAngle, accumulated by AddAngle; a tiny angle is flushed to zero
    float maxAngle;                           // scale * t, t clamped to 0..1; the vehicle's steering limit (VehicleSteerState is this class)
    Vec3 axis;            // the steering axis in the frame's space, from SetAxisFromDirection or SetAxisFromPoints
};

#endif
