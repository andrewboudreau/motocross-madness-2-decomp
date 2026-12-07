// PCKeyboardDevice.h
//
// The DirectInput keyboard.
#ifndef PC_KEYBOARD_DEVICE_H
#define PC_KEYBOARD_DEVICE_H

#include "KeyboardDevice.h"

// The system keyboard. Update reads the keys from buffered events (NumLock
// from the immediate state) and queues them on the ControlInterface.
class PCKeyboardDevice : public KeyboardDevice {
public:
    // No destructor: the compiler generates it.
    PCKeyboardDevice();

    virtual int CreateDevice();
    // The keyboard records no subtype.
    virtual void DetectSubtype() {}
    virtual int IsControlDown(int control, int modifier, InputButtonState* entry);
    virtual int IsButtonDown(int key, int modifier, InputButtonState* entry);
    virtual int Update(int value);

    // Rebuilds modifierState from the keys.
    void RefreshModifierState();
};

#endif
