// MouseDevice.h
//
// The mouse: its buttons and the bindings its movement drives.
#ifndef MOUSE_DEVICE_H
#define MOUSE_DEVICE_H

#include "ContainerList.h"
#include "ControlInterface.h"
#include "PCInputDevice.h"

// The mouse device; PCMouseDevice reads it through DirectInput.
class MouseDevice : public PCInputDevice {
public:
    MouseDevice();

    virtual void RemoveBindings(int id);
    virtual int CreateDevice() = 0;
    virtual void DetectSubtype() = 0;
    virtual int IsControlDown(int control, int modifier, InputButtonState* entry) = 0;
    virtual int IsButtonDown(int button, int modifier, InputButtonState* entry) = 0;
    virtual int Update(int value) = 0;

    // Moves every binding on `axis` by `amount` scaled to its
    // maximum.
    void MoveAxis(int axis, float amount);
    // Attaches `binding` to the list for its axis (GUIManager.cpp).
    int AttachBinding(ControlBinding* binding);

    friend class ControlInterface; // reads the input entries

protected:
    InputButtonState buttonStates[4];
    ContainerList<ControlBinding*> axisBindings[2]; // bindings per axis
};

#endif
