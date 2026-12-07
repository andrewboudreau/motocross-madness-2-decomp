#ifndef CONTROL_INTERFACE_H
#define CONTROL_INTERFACE_H

class InputDevice;
class KeyboardDevice;
class JoystickDevice;
class MouseDevice;

// Binding of a control to an input device (not polymorphic). The
// joystick lists at JoystickDevice+0x4fc hold pointers to these, and
// JoystickDevice::0x00489a20 stores the device at +0x00. Its helpers sit
// just before ControlInterface's constructor; the TU is not established.
struct ControlBinding {
    ControlBinding();
    ControlBinding(float minimum, float maximum, float center, int id,
                          int axis, float deadZone);

    ~ControlBinding();                                 // unbinds

    void Reset();                                             // clears everything, ids -1
    void SetKeys(int first, int second);                      // +0x0c and +0x10 (the keyboard's keys)
    void Recenter();                                          // value = centre
    void SetFromAxis(float value, float range);               // maps value/range, dead zone
    void Adjust(float delta);                                 // adds delta, clamped
    void Unbind();                                            // the device drops this id

    InputDevice* owner;                       // owning device
    int bindingId;                            // id the device's slot 0 unbinds by
    int axisIndex;                            // axis or list index; -1 when reset
    int firstKey;                             // -1 when reset
    int secondKey;                            // -1 when reset
    float firstKeyTimer;                      // KeyboardDevice 0x0048a0c0: timer for key +0x0c
    float secondKeyTimer;                     // timer for key +0x10
    float repeatStep;                         // step per repeat
    float repeatInterval;                     // repeat interval
    float currentValue;                       // current value, kept within [min, max]
    float centerValue;                        // centre; used inside the dead zone
    float minValue;                           // minimum
    float maxValue;                           // maximum
    float deadZoneHigh;                       // centre + dead zone
    float deadZoneLow;                        // centre - dead zone
};

// 20-byte input event queued by 0x0043cea0.
struct ControlEvent {
    int control;
    int kind;
    int device;
    int pressed;
    int modifiers;            // 0x3f when queued; the keyboard's state when dispatched
};

// Mapping table at ControlInterface+0xcbc (installed by 0x0043ce70): the
// keyboard key, joystick button (per joystick) and mouse button for each of
// 50 controls, -1 when unmapped.
class ControlMapping {
public:
    ControlMapping();
    void Clear();                                             // unmaps every control
    void SetKey(int control, int key);
    void SetJoystickButton(int control, int button, int device);
    void SetMouseButton(int control, int button);
    void GetKey(int control, int* result);                    // -1 when out of range
    void GetJoystickButton(int control, int* result, int device);
    void GetMouseButton(int control, int* result);

    int keys[50];
    int joystickButtons[8][50];
    int mouseButtons[50];
};

// cdecl 0x0043caa0: whether `event` is control `control` of device kind
// `kind` with `modifier` held (when there is a keyboard).
int TestInputEvent(int control, int kind, const ControlEvent* event, int modifier);

// cdecl 0x0043d080: maps the 2-bit field `index` of byte `byteIndex` of
// `bits` to 0x200, 0x40, 0x80 or 0x100, a texture size: Cube 0x0043d460
// reads that many pixels squared and cubedraw 0x0043e179 takes 1/size.
int DecodeTextureSize(int bits, int index, int byteIndex);

// RTTI: ControlInterface (root; PCControlInterface derives from it). Slot 0
// is the deleting destructor and slots 1-4 are _purecall. The global object
// at 0x0056e26c holds one at +0x14: the input readers queue events through
// 0x0043cea0 on it and read its +0xcbc mapping, members this constructor
// initialises. Names are provisional.
class ControlInterface {
public:
    ControlInterface();
    virtual ~ControlInterface();           // 0x0043ce60 (deleting wrapper 0x0043ce40)
    virtual int CreateDevices() = 0;                             // set up the devices
    virtual int IsControlDown(int control, int modifier) = 0;       // control state
    virtual int IsDeviceButtonDown(int control, int kind, int modifier, int device) = 0;
    virtual int ModifierHolds(int modifier) = 0;                 // modifier test

    int SetMapping(ControlMapping* newMapping);        // 0 for a null mapping
    void QueueEvent(int control, int kind, int pressed, int device); // the device readers call it
    int DispatchInput(int value);                             // reads the devices, dispatches the events
    // ++0x0057985c (g_LastBindingId); the id each new
    // ControlBinding gets (GUIManager, DeviceSetup, ObjectPicker).
    int NextBindingId();

    int joystickCount;                        // joystick count
    int activeJoystickIndex;                        // active joystick index
    JoystickDevice* activeJoystick;            // active joystick
    JoystickDevice* joysticks[8];
    MouseDevice* mouse;
    KeyboardDevice* keyboard;    // keyboard (see above)
    int queuedEventCount;                        // queued events
    ControlEvent events[160];
    ControlMapping* mapping;
    struct DirectInput7* directInput;
};

#endif
