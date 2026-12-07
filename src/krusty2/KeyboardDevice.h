// KeyboardDevice.h
//
// The keyboard: each key's state, the bindings its keys step, and the
// modifier keys held.
#ifndef KEYBOARD_DEVICE_H
#define KEYBOARD_DEVICE_H

#include "ContainerList.h"
#include "ControlInterface.h"
#include "PCInputDevice.h"

// The keyboard device; PCKeyboardDevice reads it through DirectInput.
class KeyboardDevice : public PCInputDevice {
public:
    KeyboardDevice();

    virtual void RemoveBindings(int id);
    virtual int CreateDevice() = 0;
    virtual void DetectSubtype() = 0;
    virtual int IsControlDown(int control, int modifier, InputButtonState* entry) = 0;
    virtual int IsButtonDown(int key, int modifier, InputButtonState* entry) = 0;
    virtual int Update(int value) = 0;

    // Attaches `binding` to the keys `key` and `key2` with a
    // repeat step and interval (ControlSetup::BindAxis).
    int BindKeys(ControlBinding* binding, int key, int key2, float step,
                              float interval);
    // Key-repeat stepping for the bindings in list `list`.
    void RepeatKeys(int list, int value);
    // Whether modifier state `modifier` holds.
    int ModifierHolds(int modifier);

    friend class ControlInterface; // reads the input entries

protected:
    InputButtonState keyStates[256];
    ContainerList<ControlBinding*> axisBindings[6];
    int modifierState;             // current modifier state
};

#endif
