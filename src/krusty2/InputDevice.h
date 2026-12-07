// RTTI: InputDevice (root) -> PCInputDevice -> Joystick/Keyboard/MouseDevice
// -> PCJoystick/PCKeyboard/PCMouseDevice. InputDevice's slot 0 is _purecall and
// slot 1 its destructor, so a pure virtual is declared before the destructor.
// Its code sits near ContainerList.h references; the TU is not established.
// Names are provisional.
#ifndef INPUT_DEVICE_H
#define INPUT_DEVICE_H

class InputDevice {
public:
    explicit InputDevice(int id);

    virtual void RemoveBindings(int id) = 0; // drops bindings by id
    virtual ~InputDevice();       // 0x004897d0 (deleting wrapper 0x004897b0)

    int IsDeviceSubtype(int value);
    friend class GUIInputDevice;  // reads deviceKind (GUIManager.cpp 0x00487150)
    friend class OptControlsDlg;  // reads deviceKind (OptionProcs.cpp 0x004b2e00)
    friend class UIDialog;        // reads deviceKind (gameui.cpp 0x0046ef00)
    friend class UIScrollBar;     // reads deviceKind (gameui.cpp 0x00474cf0)
    friend class UIListBox;       // reads deviceKind (gameui.cpp 0x00476020)
    friend class ControlSetup; // reads buttonCount, deviceSubtype (0x00449220)

protected:
    int axisCount;
    int buttonCount;
    int deviceKind;                 // id passed to the constructor
    int deviceSubtype;              // -1 initially
    unsigned char hasXAxis : 1;  // axis present bits (EnumAxisObjectsCallback); JoystickDevice
    unsigned char hasYAxis : 1;  // 0x00489c60 tests one per axis
    unsigned char hasZAxis : 1;
    unsigned char hasRxAxis : 1;
    unsigned char hasRyAxis : 1;
    unsigned char hasRzAxis : 1;
};

#endif
