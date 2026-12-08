// ControlInterface.h
//
// The game's controls: the bindings of controls to device axes and keys,
// the mapping of each control to a key, joystick button or mouse button,
// and the interface that reads the input devices and queues their events.
#ifndef CONTROL_INTERFACE_H
#define CONTROL_INTERFACE_H

class InputDevice;
class KeyboardDevice;
class JoystickDevice;
class MouseDevice;

// A control bound to an input device's axis or keys: the devices keep lists
// of these and step or set their values.
struct ControlBinding {
    ControlBinding();
    ControlBinding(float minimum, float maximum, float center, int id,
                          int axis, float deadZone);

    ~ControlBinding();                                 // unbinds

    void Reset();                                             // clears everything, ids -1
    void SetKeys(int first, int second);                      // the keyboard's keys (firstKey, secondKey)
    void Recenter();                                          // value = centre
    void SetFromAxis(float value, float range);               // maps value/range, dead zone
    void Adjust(float delta);                                 // adds delta, clamped
    void Unbind();                                            // the device drops this id

    InputDevice* owner;
    int bindingId;                            // id the device's RemoveBindings drops it by
    int axisIndex;                            // axis or list index; -1 when reset
    int firstKey;                             // -1 when reset
    int secondKey;                            // -1 when reset
    float firstKeyTimer;                      // firstKey's repeat timer (KeyboardDevice::RepeatKeys)
    float secondKeyTimer;                     // secondKey's
    float repeatStep;                         // step per repeat
    float repeatInterval;
    float currentValue;                       // current value, kept within [min, max]
    float centerValue;                        // centre; used inside the dead zone
    float minValue;
    float maxValue;
    float deadZoneHigh;                       // centre + dead zone
    float deadZoneLow;                        // centre - dead zone
};

// An input event, as ControlInterface::QueueEvent queues it.
struct ControlEvent {
    int control;
    int kind;
    int device;
    int pressed;
    int modifiers;            // 0x3f when queued; the keyboard's state when dispatched
};

// The mapping table ControlInterface::SetMapping installs: the keyboard key,
// joystick button (per joystick) and mouse button for each of 50 controls,
// -1 when unmapped.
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

// Whether `event` is control `control` of device kind `kind` with
// `modifier` held (when there is a keyboard).
int TestInputEvent(int control, int kind, const ControlEvent* event, int modifier);

// Maps the 2-bit field `index` of byte `byteIndex` of `bits` to 0x200, 0x40,
// 0x80 or 0x100, a texture size: Cube::LoadTexture reads that many pixels
// squared and DrawableCube::LoadTexturesAndCoords takes 1/size.
int DecodeTextureSize(int bits, int index, int byteIndex);

// The interface the game reads its controls through (TrackGame's
// controlInterface; PCControlInterface is the DirectInput one): the device
// readers queue their events on it and read its mapping.
class ControlInterface {
public:
    ControlInterface();
    virtual ~ControlInterface();
    virtual int CreateDevices() = 0;
    virtual int IsControlDown(int control, int modifier) = 0;
    virtual int IsDeviceButtonDown(int control, int kind, int modifier, int device) = 0;
    virtual int ModifierHolds(int modifier) = 0;

    int SetMapping(ControlMapping* newMapping);        // 0 for a null mapping
    void QueueEvent(int control, int kind, int pressed, int device); // the device readers call it
    int DispatchInput(int value);                             // reads the devices, dispatches the events
    // The id each new ControlBinding gets (GUIManager, DeviceSetup,
    // ObjectPicker), counted in g_LastBindingId.
    int NextBindingId();

    int joystickCount;
    int activeJoystickIndex;
    JoystickDevice* activeJoystick;
    JoystickDevice* joysticks[8];
    MouseDevice* mouse;
    KeyboardDevice* keyboard;
    int queuedEventCount;
    ControlEvent events[160];
    ControlMapping* mapping;
    struct IDirectInput7A* directInput;
};

#endif
