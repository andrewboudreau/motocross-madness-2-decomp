// PCMouseDevice.h
//
// The DirectInput mouse.
#ifndef PC_MOUSE_DEVICE_H
#define PC_MOUSE_DEVICE_H

#include "MouseDevice.h"

// The system mouse. Update queues its button events on the ControlInterface
// and feeds x and y to the bindings.
class PCMouseDevice : public MouseDevice {
public:
    // No destructor: the compiler generates it.
    PCMouseDevice();

    virtual int CreateDevice();
    virtual void DetectSubtype();
    virtual int IsControlDown(int control, int modifier, InputButtonState* entry);
    virtual int IsButtonDown(int button, int modifier, InputButtonState* entry);
    virtual int Update(int value);

protected:
    int movement[4];           // DIMOUSESTATE: x, y, the wheel and the buttons; the constructor clears it
};

#endif
