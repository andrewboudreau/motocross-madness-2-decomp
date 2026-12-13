// InputDevice.h
//
// The base of the input devices (the keyboard, the mouse and the
// joysticks): their axis and button counts, kind and subtype.
#ifndef INPUT_DEVICE_H
#define INPUT_DEVICE_H

class InputDevice {
public:
    explicit InputDevice(int id);

    //! codegen: declared before the destructor, which the vtable has second -> INPUT_DEVICES.md#classes
    virtual void RemoveBindings(int id) = 0; // drops bindings by id
    virtual ~InputDevice();

    int IsDeviceSubtype(int value);
    friend class GUIInputDevice;  // reads deviceKind
    friend class OptControlsDlg;  // reads deviceKind
    friend class UIDialog;        // reads deviceKind
    friend class UIScrollBar;     // reads deviceKind
    friend class UIListBox;       // reads deviceKind
    friend class KrustyBike;      // reads deviceKind (force feedback)
    friend class ControlSetup; // reads buttonCount, deviceSubtype (ChooseDefaultDevice)

protected:
    int axisCount;
    int buttonCount;
    int deviceKind;                 // id passed to the constructor
    int deviceSubtype;              // -1 initially
    unsigned char hasXAxis : 1;  // axis present bits (EnumAxisObjectsCallback);
    unsigned char hasYAxis : 1;  // JoystickDevice::GetControlState tests one per axis
    unsigned char hasZAxis : 1;
    unsigned char hasRxAxis : 1;
    unsigned char hasRyAxis : 1;
    unsigned char hasRzAxis : 1;
};

#endif
