// GearRatios.h
//
// A vehicle engine's gearbox and its rpm, torque and power curves.
// Vehicle.cpp creates one for each vehicle.
#ifndef GEAR_RATIOS_H
#define GEAR_RATIOS_H

#include "MatrixUtil.h"

// The shift window of one gear (an entry of shiftRanges).
struct GearShiftRange {
    float lowerRpm;                           // lower rpm
    float upperRpm;                           // upper rpm
};

class EngineGearbox {
public:
    // Builds the curve from `rpmTable` between `rpmLow` and
    // `rpmHigh` (or a built-in curve when `rpmHigh` <= 0) and picks the shift
    // windows. `name` is only used by the debug messages.
    EngineGearbox(const char* name, float unused, int* torqueTable, int rpmLow, int rpmHigh,
                  int rpmStep, int arg6, float riseRate, float fallRate);
    // Empty and out of line: ~Vehicle calls it on its engineState before
    // freeing it. GameplayDefaults.cpp defines it.
    ~EngineGearbox();

    void UpdateThrottle(float dt, int engaged, unsigned char disengaged);
    void AutoShift(int throttleOn, float speed);
    // Counts the shift timer down to zero (inline in Vehicle::SimulateFrame).
    //! codegen: an inline taking dt, so dt loads before the timer -> VEHICLE_GEARBOX_CONNECTIONS.md#tickshifttimer
    void TickShiftTimer(float dt)
    {
        if (shiftTimer != 0.0f) {
            shiftTimer -= dt;
            if (shiftTimer < 0.0f)
                shiftTimer = 0.0f;
        }
    }
    // Drive force along `direction` and its magnitude.
    void DriveForce(float speedRatio, const Vector3* direction, float scale, char reversing,
                               float reverseForce, Vector3* force, float* magnitude);

    // The curve values at currentRpm.
    //! codegen: these two inline, as in retail -> VEHICLE_GEARBOX_CONNECTIONS.md#the-curve-lookups
    float TorqueAtCurrentRpm() const
    {
        int i = 0;
        while (i < curvePointCount && curveRpm[i] < currentRpm) {
            i++;
        }
        return (currentRpm - curveRpm[i]) * torqueSlope[i] + curveTorque[i];
    }
    float PowerAtCurrentRpm() const
    {
        int i = 0;
        while (i < curvePointCount && curveRpm[i] < currentRpm) {
            i++;
        }
        return (currentRpm - curveRpm[i]) * powerSlope[i] + curvePower[i];
    }

    float throttleFraction;                   // throttle fraction, clamped to [0, 1]
    float currentRpm;                         // current rpm
    int driveCut;                             // set off the throttle and on a shift; else UpdateThrottle's third argument (Vehicle::SimulateFrame passes its driveDisengaged flag); DriveForce gives no engine torque while set
    float shiftTimer;                         // shift timer
    unsigned char currentGear;                // current gear
    char pad_0x11[3];
    float gearRatios[7];                      // gear ratios; a negative entry ends the list
    GearShiftRange shiftRanges[6];
    float shiftWindowWidths[5];               // shift window widths
    int field_0x74;
    float upShiftRpm;                         // randomised up-shift rpm
    float downShiftRpm;                       // down-shift rpm
    float field_0x80;
    float lastUpdateRpm;                      // rpm at the last update
    float shiftTime;                          // shift time
    float throttleTimeScale;                  // ctor 1.0; UpdateThrottle raises the throttle by dt / it * throttleRiseRate
    int gearCount;                            // gear count
    int curvePointCount;                      // curve point count
    float curveRpm[15];                       // curve rpm
    float curveTorque[15];                    // curve torque
    float torqueSlope[15];                    // torque slope
    float field_0x14c;
    float rpmLowLimit;                        // rpm low limit
    float rpmHighLimit;                       // rpm high limit
    float peakPower;                          // peak power
    int peakPowerPoint;                       // peak power point
    float curvePower[15];                     // power
    float powerSlope[15];                     // power slope
    int field_0x1d8;
    float throttleRiseRate;                   // ctor riseRate
    float throttleFallRate;                   // ctor fallRate; off the throttle it falls by dt * it * 0.6 (0.2 while shifting)
};

#endif
