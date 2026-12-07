#ifndef MOUSE_DEVICE_H
#define MOUSE_DEVICE_H

#include "ContainerList.h"
#include "ControlInterface.h"
#include "PCInputDevice.h"

// RTTI: MouseDevice : PCInputDevice. It overrides slot 0; slots 2-6 are _purecall here
// (PCMouseDevice implements them). TU not established.
class MouseDevice : public PCInputDevice {
public:
    // No destructor is declared: retail's 0x0048a3c0 is compiler-generated
    // (wrapper 0x0048a3a0).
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
