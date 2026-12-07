// PCControl.h
//
// The control interface on DirectInput, which reads the game's controls
// from the keyboard, the mouse and the joysticks.
#ifndef PC_CONTROL_H
#define PC_CONTROL_H

#include "ControlInterface.h"

struct DIDeviceInstance;

// The PC control interface: it owns DirectInput (directInput) and the
// keyboard, mouse and up to eight joysticks it creates.
class PCControlInterface : public ControlInterface {
public:
    PCControlInterface();
    virtual ~PCControlInterface();
    virtual int CreateDevices();
    virtual int IsControlDown(int control, int modifier);
    virtual int IsDeviceButtonDown(int control, int kind, int modifier, int device);
    virtual int ModifierHolds(int modifier);

    // Acquires (nonzero) or unacquires every device.
    void SetDevicesAcquired(int acquire);
    // Joystick enumeration callback.
    static int __stdcall EnumJoystickCallback(const DIDeviceInstance* instance,
        void* context);

    int devicesAcquired;                       // 1 initially
};

#endif
