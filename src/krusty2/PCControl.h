#ifndef PC_CONTROL_H
#define PC_CONTROL_H

#include "ControlInterface.h"

struct DIDeviceInstance;

// RTTI: PCControlInterface : ControlInterface. Its functions pass the literal
// __FILE__ "D:\\aardvark\\VC\\krusty2\\PCControl.cpp", which names the TU.
// It owns the DirectInput object (+0xcc0) and the keyboard, mouse and up to
// eight joysticks it creates.
class PCControlInterface : public ControlInterface {
public:
    PCControlInterface();
    virtual ~PCControlInterface();         // 0x004bf600 (deleting wrapper 0x004bf220)
    virtual int CreateDevices();
    virtual int IsControlDown(int control, int modifier);
    virtual int IsDeviceButtonDown(int control, int kind, int modifier, int device);
    virtual int ModifierHolds(int modifier);

    // Acquires (nonzero) or unacquires every device.
    void SetDevicesAcquired(int acquire);
    // Joystick enumeration callback.
    static int __stdcall EnumJoystickCallback(const DIDeviceInstance* instance,
        void* context);

    int devicesAcquired;                       // acquired; 1 initially
};

#endif
