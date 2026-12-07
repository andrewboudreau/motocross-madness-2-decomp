#ifndef GEAR_RATIOS_H
#define GEAR_RATIOS_H

#include "MatrixUtil.h"

// Gearbox and RPM/torque curve of a vehicle engine (code
// 0x004d2940..0x004d333f, followed by its kVec3 `$E` set
// 0x004d3340..0x004d347b). No source string names the unit; GearRatios.cpp
// is a descriptive file name, not an attested TU name. Vehicle.cpp allocates
// 0x1e4 bytes and constructs it (0x005260df). Names are descriptive.

// Shift window for one gear (+0x30 + 8 * gear).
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
    // The empty out-of-line destructor that `delete engineState` in ~Vehicle calls
    // before freeing the object (a 1-byte ret shared with other empty destructors; see
    // GameplayDefaults.cpp).
    ~EngineGearbox();

    void UpdateThrottle(float dt, int engaged, unsigned char disengaged);
    void AutoShift(int throttleOn, float speed);
    // Inline in Vehicle slot 49: counts the shift timer down to zero (retail loads dt before the
    // timer, the inline-parameter order).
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

    // Curve lookups at currentRpm (+0x04); inline in retail.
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
    int driveCut;                             // set off the throttle and on a shift; else UpdateThrottle's third argument (Vehicle slot 49 passes its driveDisengaged flag +0x479); DriveForce gives no engine torque while set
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
