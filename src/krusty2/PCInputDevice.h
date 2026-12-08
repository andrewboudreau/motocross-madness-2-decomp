// PCInputDevice.h
//
// The DirectInput side of the input devices: the interfaces, parameter
// blocks and constants the PC keyboard, mouse and joysticks use, and
// PCInputDevice, the DirectInput device they share.
#ifndef PC_INPUT_DEVICE_H
#define PC_INPUT_DEVICE_H

#include "Guid.h"

#include "InputDevice.h"

// DirectInput constants the PC device readers use. The property identifiers
// are plain ints, as DirectInputDevice takes them.
enum DIPropertyId { DIPROP_BUFFERSIZE = 1, DIPROP_RANGE = 4, DIPROP_AUTOCENTER = 9 };
enum DIPropertyAddressing { DIPH_DEVICE = 0, DIPH_BYOFFSET = 1, DIPH_BYID = 2 };
enum DICooperativeLevelFlags { DISCL_EXCLUSIVE = 1, DISCL_NONEXCLUSIVE = 2, DISCL_FOREGROUND = 4 };
enum DIEnumerationFlags { DIEDFL_ATTACHEDONLY = 1 };
enum DIObjectTypeFlags { DIDFT_AXIS = 3 };
enum DIDeviceType { DIDEVTYPE_JOYSTICK = 4 };
enum DIDataFlags { DIGDD_PEEK = 1 };
enum DIKeyCode {
    DIK_LCONTROL = 0x1d, DIK_GRAVE = 0x29, DIK_LSHIFT = 0x2a,
    DIK_RSHIFT = 0x36, DIK_LMENU = 0x38, DIK_NUMLOCK = 0x45,
    DIK_RCONTROL = 0x9d, DIK_RMENU = 0xb8
};
#define DIERR_INPUTLOST ((long)0x8007001e)
#define DIERR_NOTACQUIRED ((long)0x8007000c)

// A DirectInput device (PCInputDevice::device), with IDirectInputDevice2A's
// methods in their order.
struct IDirectInputDevice7A {
    virtual long __stdcall QueryInterface(const struct Guid& iid, void** object);
    virtual long __stdcall AddRef();
    virtual long __stdcall Release();
    virtual long __stdcall GetCapabilities(struct DIDevCaps* caps);
    virtual long __stdcall EnumObjects(int (__stdcall* callback)(const struct DIDeviceObjectInstance*, void*),
                                          void* context, unsigned long flags);
    virtual long __stdcall GetProperty(int property, void* value);
    virtual long __stdcall SetProperty(int property, struct DIPropDword* value);
    virtual long __stdcall Acquire();
    virtual long __stdcall Unacquire();
    virtual long __stdcall GetDeviceState(unsigned long size, void* state);
    virtual long __stdcall GetDeviceData(unsigned long size, struct DIDeviceObjectData* data,
                                           long* count, unsigned long flags);
    virtual long __stdcall SetDataFormat(const struct DIDataFormat* format);
    virtual long __stdcall SetEventNotification(void* event);
    virtual long __stdcall SetCooperativeLevel(void* window, unsigned long flags);
    virtual long __stdcall GetObjectInfo(struct DIDeviceObjectInstance* info, unsigned long object,
                                           unsigned long how);
    virtual long __stdcall GetDeviceInfo(struct DIDeviceInstance* info);
    virtual long __stdcall RunControlPanel(void* owner, unsigned long flags);
    virtual long __stdcall Initialize(void* instance, unsigned long version, const struct Guid& guid);
    virtual long __stdcall CreateEffect(const struct Guid& type,
                                           const struct DIEffect* params,
                                           struct IDirectInputEffect** effect,
                                           void* outer);
    virtual long __stdcall EnumEffects(int (__stdcall* callback)(const struct DIEffectInfo*, void*),
                                           void* context, unsigned long type);
    virtual long __stdcall GetEffectInfo(struct DIEffectInfo* info, const struct Guid& guid);
    virtual long __stdcall GetForceFeedbackState(unsigned long* state);
    virtual long __stdcall SendForceFeedbackCommand(int command);
    virtual long __stdcall EnumCreatedEffectObjects(void* callback, void* context, unsigned long flags);
    virtual long __stdcall Escape(void* escape);
    virtual long __stdcall Poll();
};

// The value the keyboard and mouse stamp into their input entries when they
// are constructed.
unsigned int ReadClock();

// An input entry, one per key (KeyboardDevice::keyStates) or mouse button
// (MouseDevice::buttonStates): a state and four stamped values.
struct InputButtonState {
    int state;
    unsigned int releaseTime;
    unsigned int pressTime;
    unsigned int previousReleaseTime;
    unsigned int previousPressTime;
};

// A one-value property for SetProperty: DIPROPDWORD's layout, a header,
// then the value.
struct DIPropDword {
    unsigned long size;
    unsigned long headerSize;
    unsigned long object;
    unsigned long how;
    unsigned long data;
};

// A device's description (PCInputDevice::deviceInfo): DIDEVICEINSTANCEA's
// layout.
struct DIDeviceInstance {
    unsigned long size;
    Guid instanceGuid;
    Guid productGuid;
    unsigned long deviceType;      // subtype in bits 8-15
    char instanceName[260];
    char productName[260];
    Guid driverGuid;
    unsigned short usagePage;
    unsigned short usage;
};

// dinput.h's GET_DIDEVICE_SUBTYPE: bits 8-15 of a device type, with windef.h's
// HIBYTE written out. Like the two DIERR values above, it stays in this header
// rather than SdkCompat.h: without it here, KrustyUI.obj's and BikeRace.obj's
// RTTI COMDATs come out in another order.
//! codegen: the HIBYTE cast chain, for the byte load and the second mask -> INPUT_DEVICES.md#get_didevice_subtype
#define GET_DIDEVICE_SUBTYPE(dwDevType) ((unsigned char)(((unsigned short)(dwDevType) >> 8) & 0xFF))

// An effect's description, as EnumEffects' callback receives it:
// DIEFFECTINFOA's layout.
struct DIEffectInfo {
    unsigned long size;
    Guid guid;
    unsigned long effectType;
    unsigned long staticParams;
    unsigned long dynamicParams;
    char name[260];
};

// The effect type GUIDs, named as GetForceFeedbackEffectName reports them.
extern "C" const Guid GUID_ConstantForce;
extern "C" const Guid GUID_RampForce;
extern "C" const Guid GUID_Square;
extern "C" const Guid GUID_Sine;
extern "C" const Guid GUID_Triangle;
extern "C" const Guid GUID_SawtoothUp;
extern "C" const Guid GUID_SawtoothDown;
extern "C" const Guid GUID_Spring;
extern "C" const Guid GUID_Damper;
extern "C" const Guid GUID_Inertia;
extern "C" const Guid GUID_Friction;
extern "C" const Guid GUID_CustomForce;

// Writes a name for a known effect GUID; nonzero if known.
int GetForceFeedbackEffectName(Guid guid, char* name);

// Reports a failed result with the caller's __FILE__ and __LINE__ (it maps
// DirectX error codes to text).
void ReportDirectInputError(long result, const char* file, int line);

// The DirectInput object (PCControlInterface's), with IDirectInput7A's methods
// in their order; CreateDeviceEx creates the devices.
struct IDirectInput7A {
    virtual long __stdcall QueryInterface();
    virtual long __stdcall AddRef();
    virtual long __stdcall Release();
    virtual long __stdcall CreateDevice();
    virtual long __stdcall EnumDevices(unsigned long type,
                                          int (__stdcall* callback)(const struct DIDeviceInstance*, void*),
                                          void* context, unsigned long flags);
    virtual long __stdcall GetDeviceStatus(const Guid& device);
    virtual long __stdcall RunControlPanel();
    virtual long __stdcall Initialize();
    virtual long __stdcall FindDevice();
    virtual long __stdcall CreateDeviceEx(const Guid& device, const Guid& iid,
                                          IDirectInputDevice7A** result, void* outer);
};

// A data format (DIDATAFORMAT's layout).
struct DIDataFormat {
    unsigned long size;
    unsigned long objectSize;
    unsigned long flags;
    unsigned long dataSize;
    unsigned long objectCount;
    const void* objects;
};

// Device capabilities (DIDEVCAPS layout).
struct DIDevCaps {
    unsigned long size;
    unsigned long flags;
    unsigned long deviceType;
    int axes;
    int buttons;
    int povs;
    unsigned long field_0x18[5];
};

// The system mouse and keyboard, and the interface IDs the devices and
// DirectInput are created with.
extern "C" const Guid GUID_SysMouse;
extern "C" const Guid GUID_SysKeyboard;
extern "C" const Guid IID_IDirectInputDevice7A;
extern "C" const Guid IID_IDirectInput7A;

// dinput.dll's entry point.
extern "C" long __stdcall DirectInputCreateEx(void* instance, unsigned long version,
                                              const Guid& iid, void** result,
                                              void* outer);
extern "C" const DIDataFormat c_dfDIKeyboard;
extern "C" const DIDataFormat c_dfDIMouse;

// A buffered input event (DIDEVICEOBJECTDATA's layout).
struct DIDeviceObjectData {
    unsigned long offset;      // key or object
    unsigned long data;        // bit 7: pressed
    unsigned long timeStamp;
    unsigned long sequence;
};

// An object's description (DIDEVICEOBJECTINSTANCEA's layout).
struct DIDeviceObjectInstance {
    unsigned long size;
    Guid guidType;
    unsigned long offset;
    unsigned long type;
    unsigned long flags;
    char name[260];
    unsigned char field_0x124[0x18];
};

// An axis range property (DIPROPRANGE's layout).
struct DIPropRange {
    unsigned long size;
    unsigned long headerSize;
    unsigned long object;
    unsigned long how;
    long minimum;
    long maximum;
};

// The six joystick axes and the joystick data format.
extern "C" const Guid GUID_XAxis;
extern "C" const Guid GUID_YAxis;
extern "C" const Guid GUID_ZAxis;
extern "C" const Guid GUID_RxAxis;
extern "C" const Guid GUID_RyAxis;
extern "C" const Guid GUID_RzAxis;
extern "C" const DIDataFormat c_dfDIJoystick;

// An input device read through DirectInput: its description and the
// DirectInput device.
class PCInputDevice : public InputDevice {
public:
    explicit PCInputDevice(int id);
    virtual ~PCInputDevice();

    // Acquire when nonzero, else Unacquire; 1 on success.
    int SetAcquired(int acquire);
    // Sets a one-value property through SetProperty.
    int SetDwordProperty(int property, unsigned long object, unsigned long how,
        unsigned long data);

    friend class PCVideoCard* ChooseDisplay(int flag, int useLast, int* blade); // PickDevice.cpp
    friend int ChooseJoystick(int useLast);                                           // PickDevice.cpp

protected:
    DIDeviceInstance deviceInfo;          // cleared by the constructor
    IDirectInputDevice7A* device;
};

#endif
