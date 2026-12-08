// PCJoystickDevice.h
//
// A DirectInput joystick, gamepad or wheel, with force-feedback effects when
// the device has them.
#ifndef PC_JOYSTICK_DEVICE_H
#define PC_JOYSTICK_DEVICE_H

#include "JoystickDevice.h"

// An effect's parameters, for CreateEffect and SetParameters: DIEFFECT's
// layout at its DirectX 6 size.
struct DIEffect {
    unsigned long size;
    unsigned long flags;
    unsigned long duration;
    unsigned long samplePeriod;
    unsigned long gain;
    unsigned long triggerButton;
    unsigned long triggerRepeatInterval;
    unsigned long axisCount;
    unsigned long* axes;
    long* direction;
    struct DIEnvelope* envelope;
    unsigned long typeSpecificSize;
    void* typeSpecific;
    unsigned long startDelay;
};

// Attack/fade envelope (DIENVELOPE layout).
struct DIEnvelope {
    unsigned long size;
    unsigned long attackLevel;
    unsigned long attackTime;
    unsigned long fadeLevel;
    unsigned long fadeTime;
};

// Periodic-force parameters (DIPERIODIC layout).
struct DIPeriodic {
    unsigned long magnitude;
    long offset;
    unsigned long phase;
    unsigned long period;
};

// Immediate joystick state (DIJOYSTATE layout).
struct DIJoyState {
    long axes[6];
    long sliders[2];
    unsigned long pov[4];
    unsigned char buttons[32];
};

// A force-feedback effect (PCJoystickDevice::effects), with
// IDirectInputEffect's methods in their order.
struct IDirectInputEffect {
    virtual long __stdcall QueryInterface(const struct Guid& iid, void** object);
    virtual long __stdcall AddRef();
    virtual long __stdcall Release();
    virtual long __stdcall Initialize(void* instance, unsigned long version, const struct Guid& guid);
    virtual long __stdcall GetEffectGuid(struct Guid* guid);
    virtual long __stdcall GetParameters(struct DIEffect* params, unsigned long flags);
    virtual long __stdcall SetParameters(const struct DIEffect* params,
                                          unsigned long flags);
    virtual long __stdcall Start(unsigned long iterations, unsigned long flags);
    virtual long __stdcall Stop();
    virtual long __stdcall GetEffectStatus(unsigned long* status);
};

// A DirectInput joystick. Force feedback works only on a device of type 3:
// ReleaseEffects through PauseForceFeedback send its commands.
class PCJoystickDevice : public JoystickDevice {
public:
    explicit PCJoystickDevice(int index);
    virtual ~PCJoystickDevice();

    virtual int GetPovAngle(int index, float* angle);
    virtual int GetPovDirection(int index, float* x, float* y);
    virtual int SetAutoCenter(int enable);
    virtual int CreateConstantForce(int effect, long magnitude, unsigned long duration);
    virtual int SetConstantForce(int effect, long* direction, long magnitude);
    virtual int SetDirection(int effect, long* direction);
    virtual int CreateEnvelopedForce(int effect, unsigned long duration, long direction,
                                     long magnitude, unsigned long attackTime,
                                     unsigned long attackLevel, unsigned long fadeTime,
                                     unsigned long fadeLevel, int button);
    virtual int CreateSquareWave(int effect, unsigned long duration, unsigned long period,
                                 unsigned long magnitude, unsigned long attackTime,
                                 unsigned long attackLevel, unsigned long fadeTime,
                                 unsigned long fadeLevel, int button);
    virtual int StopEffect(int effect);
    virtual int StartEffect(int effect, unsigned long iterations, unsigned long flags);
    virtual int IsEffectPlaying(int effect);
    virtual int EnumEffects(DIEffectInfo* effects, int* count);
    virtual void ReleaseEffects();
    virtual int ResetForceFeedback();
    virtual int SendForceFeedbackCommand(int command);
    virtual int PauseForceFeedback(int paused);
    virtual void DetectSubtype();
    virtual int Update(int value);

    // Opens the device described by `instance`.
    int OpenDevice(const DIDeviceInstance* instance);
    // Object enumeration callback; marks the axes present.
    static int __stdcall EnumAxisObjectsCallback(const DIDeviceObjectInstance* object,
        void* context);
    // Key-repeat stepping driven by an axis direction (gamepads).
    void UpdateAxisRepeat(int axis, int value);
    // Applies the axis dead-zone scale around 32768, clamped to
    // 0..65535.
    int ApplyAxisDeadZone(int axis, int value);
    // Button index for a joystick state offset, or -1.
    int ButtonIndexFromOffset(int offset);
    // The two readers of the device: buffered events or the immediate state.
    int ReadBufferedState(int value);
    int FilterAxisSpike(int axis, unsigned long value); // inline, for ReadBufferedState
    int ReadImmediateState(int value);
    int SetBufferedInput(int buffered);
    int CheckPollResult(long result);              // inline, for Update
    void SetJoystickFilter(unsigned char value);    // KrustyUI / OptionProcs pass the "JoystickFilter" registry flag

protected:
    IDirectInputEffect* effects[5];       // released by ReleaseEffects
    float axisMaximums[6];                     // axis ranges (flip base for axes 1, 2)
    float previousRawAxes[6];                  // previous raw axis values
    float deadZoneScales[6];                   // dead-zone scale per axis
    unsigned char bufferedInput : 1;
    unsigned char axisRepeatEnabled : 1;
    unsigned char joystickFilter;              // the "JoystickFilter" registry flag (SetJoystickFilter); FilterAxisSpike drops axis spikes when set
    int povValues[4];                          // -1 initially
    int povCount;
};

#endif
