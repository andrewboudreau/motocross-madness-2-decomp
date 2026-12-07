// PCInputDeviceType.cpp
//
// The DirectInput devices: the joysticks with their force-feedback effects,
// the keyboard and the mouse. Each opens its device, reads it every frame,
// queues button changes on the ControlInterface and feeds its axes to the
// bindings.
#include <math.h>
#include <stdio.h>
#include <string.h>

#include "PCJoystickDevice.h"
#include "PCKeyboardDevice.h"
#include "PCMouseDevice.h"

#include "TrackGame.h"
#include "InputModifier.h"

// SendForceFeedbackCommand commands, with the values of VC98 DINPUT.H.
#define DISFFC_RESET    0x00000001
#define DISFFC_PAUSE    0x00000004
#define DISFFC_CONTINUE 0x00000008

// Joystick values with the definitions of VC98 DINPUT.H: data offsets in
// DIJOYSTATE (the SDK spells them with FIELD_OFFSET), the gamepad subtype,
// the force-feedback capability and effect flags.
#define DIJOFS_X                    0x00
#define DIJOFS_Y                    0x04
#define DIJOFS_Z                    0x08
#define DIJOFS_RX                   0x0c
#define DIJOFS_RY                   0x10
#define DIJOFS_RZ                   0x14
#define DIJOFS_POV(n)               (0x20 + (n) * 4)
#define DIJOFS_BUTTON(n)            (0x30 + (n))
#define DIDEVTYPEJOYSTICK_GAMEPAD   4
#define DIDEVTYPEJOYSTICK_RUDDER    5
#define DIDEVTYPEJOYSTICK_WHEEL     6
#define DIDEVTYPEJOYSTICK_HEADTRACKER 7
#define DIDC_FORCEFEEDBACK          0x00000100
#define DIEFF_OBJECTOFFSETS         0x00000002
#define DIEFF_POLAR                 0x00000020
#define DIEP_DIRECTION              0x00000040
#define DIEP_TYPESPECIFICPARAMS     0x00000100
#define DIEB_NOTRIGGER              0xFFFFFFFF
#define DIEGES_PLAYING              0x00000001

// Mouse subtypes, with the values of VC98 DINPUT.H.
#define DIDEVTYPEMOUSE_FINGERSTICK 3
#define DIDEVTYPEMOUSE_TOUCHPAD    4
#define DIDEVTYPEMOUSE_TRACKBALL   5

// Repeats JoystickDevice's initialisation with PCJoystickDevice's
// own fields interleaved.
PCJoystickDevice::PCJoystickDevice(int index) : JoystickDevice(index)
{
    joystickIndex = index;
    for (int k = 0; k < 5; k++)
        effects[k] = 0;
    for (int i = 0; i < 6; i++) {
        axisMaximums[i] = 0;
        axisValues[i] = 0;
        previousRawAxes[i] = 0;
        axisBindings[i].Init(1, 1);
    }
    for (int j = 0; j < 32; j++)
        buttonStates[j].state = 0;
    for (int n = 0; n < 4; n++)
        povValues[n] = -1;
    povCount = 0;
    bufferedInput = 1;
    axisRepeatEnabled = 1;
    joystickFilter = 0;
    directionFlipped = g_TrackGame->GetRegistryFlag("JoyDirectionFlipped", 0);
}

// Releases the effects and resets the device (in a destructor the two
// calls bind statically).
PCJoystickDevice::~PCJoystickDevice()
{
    ReleaseEffects();
    ResetForceFeedback();
}

// Creates the device, takes its description and capabilities
// (force feedback makes it type 3), enumerates the axes and reads each axis
// range, with a 5% dead zone. On failure the device is released.
int PCJoystickDevice::OpenDevice(const DIDeviceInstance* instance)
{
    DIPropRange range;
    DIDevCaps caps;
    int half;
    const Guid& guid = instance->instanceGuid;
    if (g_TrackGame->controlInterface->directInput->CreateDeviceEx(
            guid, IID_IDirectInputDevice7A, &device, 0) < 0)
        goto failed;
    deviceInfo = *instance;
    deviceInfo.size = sizeof(deviceInfo);
    device->GetDeviceInfo(&deviceInfo);
    DetectSubtype();
    if (g_TrackGame->controlInterface->directInput->GetDeviceStatus(guid) < 0)
        goto failed;
    if (device->SetDataFormat(&c_dfDIJoystick) < 0)
        goto failed;
    if (device->SetCooperativeLevel(g_TrackGame->windowHandle, DISCL_EXCLUSIVE | DISCL_FOREGROUND) < 0)
        goto failed;
    caps.size = sizeof(caps);
    if (device->GetCapabilities(&caps) < 0)
        goto failed;
    buttonCount = caps.buttons;
    axisCount = caps.axes;
    if (caps.flags & DIDC_FORCEFEEDBACK)
        deviceKind = 3;
    povCount = caps.povs > 1 ? caps.povs : 1;
    device->EnumObjects(EnumAxisObjectsCallback, this, DIDFT_AXIS);
    range.size = sizeof(range);
    range.headerSize = 0x10;
    range.how = DIPH_BYOFFSET;
    if (hasXAxis) {
        range.object = 0;
        if (device->GetProperty(DIPROP_RANGE, &range) < 0)
            goto failed;
        axisMaximums[0] = (float)range.maximum;
        half = (range.maximum + 1) / 2;
        deadZoneScales[0] = half / (half - half * 0.05f);
    }
    if (hasYAxis) {
        range.object = 4;
        if (device->GetProperty(DIPROP_RANGE, &range) < 0)
            goto failed;
        axisMaximums[1] = (float)range.maximum;
        half = (range.maximum + 1) / 2;
        deadZoneScales[1] = half / (half - half * 0.05f);
    }
    if (hasZAxis) {
        range.object = 8;
        if (device->GetProperty(DIPROP_RANGE, &range) < 0)
            goto failed;
        axisMaximums[2] = (float)range.maximum;
        half = (range.maximum + 1) / 2;
        deadZoneScales[2] = half / (half - half * 0.05f);
    }
    if (hasRxAxis) {
        range.object = 12;
        if (device->GetProperty(DIPROP_RANGE, &range) < 0)
            goto failed;
        axisMaximums[3] = (float)range.maximum;
        half = (range.maximum + 1) / 2;
        deadZoneScales[3] = half / (half - half * 0.05f);
    }
    if (hasRyAxis) {
        range.object = 16;
        if (device->GetProperty(DIPROP_RANGE, &range) < 0)
            goto failed;
        axisMaximums[4] = (float)range.maximum;
        half = (range.maximum + 1) / 2;
        deadZoneScales[4] = half / (half - half * 0.05f);
    }
    if (hasRzAxis) {
        range.object = 20;
        if (device->GetProperty(DIPROP_RANGE, &range) < 0)
            goto failed;
        axisMaximums[5] = (float)range.maximum;
        half = (range.maximum + 1) / 2;
        deadZoneScales[5] = half / (half - half * 0.05f);
    }
    if (deviceKind == 3)
        SetAutoCenter(0);
    SetBufferedInput(g_TrackGame->GetRegistryFlag("BufferedJoystick", 1));
    return 1;
failed:
    if (device) {
        device->Release();
        device = 0;
    }
    return 0;
}

int __stdcall PCJoystickDevice::EnumAxisObjectsCallback(const DIDeviceObjectInstance* object,
    void* context)
{
    PCJoystickDevice* device = (PCJoystickDevice*)context;
    DIDeviceObjectInstance info;
    info.size = sizeof(info);
    if (device->device->GetObjectInfo(&info, object->type, DIPH_BYID) >= 0) {
        if (!memcmp(&object->guidType, &GUID_XAxis, sizeof(Guid)))
            device->hasXAxis = 1;
        if (!memcmp(&object->guidType, &GUID_YAxis, sizeof(Guid)))
            device->hasYAxis = 1;
        if (!memcmp(&object->guidType, &GUID_ZAxis, sizeof(Guid)))
            device->hasZAxis = 1;
        if (!memcmp(&object->guidType, &GUID_RxAxis, sizeof(Guid)))
            device->hasRxAxis = 1;
        if (!memcmp(&object->guidType, &GUID_RyAxis, sizeof(Guid)))
            device->hasRyAxis = 1;
        if (!memcmp(&object->guidType, &GUID_RzAxis, sizeof(Guid)))
            device->hasRzAxis = 1;
    }
    return 1;
}

// Like KeyboardDevice's RepeatKeys, with the axis below 16384
// stepping the bindings down and above 49152 stepping them up.
void PCJoystickDevice::UpdateAxisRepeat(int axis, int value)
{
    for (int i = 0; i < axisBindings[axis].m_count; i++) {
        ControlBinding* binding = axisBindings[axis].Get(i);
        binding->secondKeyTimer += g_TrackGame->frameTime;
        binding->firstKeyTimer += g_TrackGame->frameTime;
        if (axisValues[axis] < 16384.0f) {
            if (binding->firstKeyTimer - g_TrackGame->frameTime > binding->repeatInterval) {
                binding->Recenter();
                binding->firstKeyTimer = 0;
            }
            while (binding->firstKeyTimer > binding->repeatInterval) {
                binding->Adjust(-binding->repeatStep);
                binding->firstKeyTimer -= binding->repeatInterval;
            }
        } else if (axisValues[axis] > 49152.0f) {
            if (binding->secondKeyTimer - g_TrackGame->frameTime > binding->repeatInterval) {
                binding->Recenter();
                binding->secondKeyTimer = 0;
            }
            while (binding->secondKeyTimer > binding->repeatInterval) {
                binding->Adjust(binding->repeatStep);
                binding->secondKeyTimer -= binding->repeatInterval;
            }
        } else {
            binding->Recenter();
        }
    }
}

// The button whose state is at `offset` (DIJOFS_BUTTON), or -1.
int PCJoystickDevice::ButtonIndexFromOffset(int offset)
{
    switch (offset) {
    case DIJOFS_BUTTON(0):
        return 0;
    case DIJOFS_BUTTON(1):
        return 1;
    case DIJOFS_BUTTON(2):
        return 2;
    case DIJOFS_BUTTON(3):
        return 3;
    case DIJOFS_BUTTON(4):
        return 4;
    case DIJOFS_BUTTON(5):
        return 5;
    case DIJOFS_BUTTON(6):
        return 6;
    case DIJOFS_BUTTON(7):
        return 7;
    case DIJOFS_BUTTON(8):
        return 8;
    case DIJOFS_BUTTON(9):
        return 9;
    case DIJOFS_BUTTON(10):
        return 10;
    case DIJOFS_BUTTON(11):
        return 11;
    case DIJOFS_BUTTON(12):
        return 12;
    case DIJOFS_BUTTON(13):
        return 13;
    case DIJOFS_BUTTON(14):
        return 14;
    case DIJOFS_BUTTON(15):
        return 15;
    case DIJOFS_BUTTON(16):
        return 16;
    case DIJOFS_BUTTON(17):
        return 17;
    case DIJOFS_BUTTON(18):
        return 18;
    case DIJOFS_BUTTON(19):
        return 19;
    case DIJOFS_BUTTON(20):
        return 20;
    case DIJOFS_BUTTON(21):
        return 21;
    case DIJOFS_BUTTON(22):
        return 22;
    case DIJOFS_BUTTON(23):
        return 23;
    case DIJOFS_BUTTON(24):
        return 24;
    case DIJOFS_BUTTON(25):
        return 25;
    case DIJOFS_BUTTON(26):
        return 26;
    case DIJOFS_BUTTON(27):
        return 27;
    case DIJOFS_BUTTON(28):
        return 28;
    case DIJOFS_BUTTON(29):
        return 29;
    case DIJOFS_BUTTON(30):
        return 30;
    case DIJOFS_BUTTON(31):
        return 31;
    }
    return -1;
}

// The larger and the smaller of two values.
//! codegen: these two are inline, so their operands stay on the FPU stack -> INPUT_DEVICES.md#pcjoystickdeviceapplyaxisdeadzone
static inline float AxisMax(float a, float b)
{
    return a > b ? a : b;
}

static inline float AxisMin(float a, float b)
{
    return a < b ? a : b;
}

int PCJoystickDevice::ApplyAxisDeadZone(int axis, int value)
{
    float scaled = (value - 32768) * deadZoneScales[axis] + 32768.0f;
    return (int)AxisMin(AxisMax(scaled, 0.0f), 65535.0f);
}

static inline int AxisAbs(int value)
{
    return value < 0 ? -value : value;
}

inline int PCJoystickDevice::FilterAxisSpike(int axis, unsigned long value)
{
    if (joystickFilter) {
        int current = (int)axisValues[axis];
        return (AxisAbs(current - (int)value) > 10000 && (int)previousRawAxes[axis] == current) ? current : value;
    }
    return value;
}

// Reads up to 16 buffered events (re-acquiring a lost device).
// Buttons are queued on the ControlInterface; gamepads store raw axes,
// other joysticks filter spikes, apply the X/Y dead zone and feed the
// bindings; POV values are kept.
//! nonmatching -> JOYSTICK_BUFFERED_STATE.md#identity-and-complete-extent
int PCJoystickDevice::ReadBufferedState(int)
{
    DIDeviceObjectData events[16];
    long count;
    int i;
    unsigned long value;
    float axis;
    if (!device)
        return 0;
    count = 16;
    long result = device->GetDeviceData(sizeof(DIDeviceObjectData), events, &count, 0);
    if (result == DIERR_INPUTLOST || result == DIERR_NOTACQUIRED) {
        if (device->Acquire() < 0) {
            ReportDirectInputError(result, __FILE__, 317);
            return 0;
        }
        result = device->GetDeviceData(sizeof(DIDeviceObjectData), events, &count, 0);
    }
    if (result < 0)
        return 0;
    for (i = 0; i < count; i++) {
        int button = ButtonIndexFromOffset(events[i].offset);
        if (button != -1) {
            if (events[i].data & 0x80) {
                buttonStates[button].state = 1;
                buttonStates[button].previousPressTime = buttonStates[button].pressTime;
                buttonStates[button].pressTime = events[i].timeStamp;
                g_TrackGame->controlInterface->QueueEvent(button, 2, 1, joystickIndex);
            } else {
                buttonStates[button].state = 0;
                buttonStates[button].previousReleaseTime = buttonStates[button].releaseTime;
                buttonStates[button].releaseTime = events[i].timeStamp;
                g_TrackGame->controlInterface->QueueEvent(button, 2, 0, joystickIndex);
            }
            continue;
        }
        if (DEVICE_SUBTYPE(deviceInfo.deviceType) == DIDEVTYPEJOYSTICK_GAMEPAD) {
            switch (events[i].offset) {
            case DIJOFS_X:
                axisValues[0] = (float)events[i].data;
                break;
            case DIJOFS_Y:
                axisValues[1] = (float)events[i].data;
                break;
            case DIJOFS_Z:
                axisValues[2] = (float)events[i].data;
                break;
            case DIJOFS_RX:
                axisValues[3] = (float)events[i].data;
                break;
            case DIJOFS_RY:
                axisValues[4] = (float)events[i].data;
                break;
            case DIJOFS_RZ:
                axisValues[5] = (float)events[i].data;
                break;
            }
        } else {
            switch (events[i].offset) {
            case DIJOFS_X:
                value = ApplyAxisDeadZone(0, FilterAxisSpike(0, events[i].data));
                axis = axisValues[0] = (float)value;
                previousRawAxes[0] = (float)events[i].data;
                FeedAxis(0, axis, axisMaximums[0]);
                break;
            case DIJOFS_Y:
                value = ApplyAxisDeadZone(1, FilterAxisSpike(1, events[i].data));
                axis = axisValues[1] = (float)value;
                previousRawAxes[1] = (float)events[i].data;
                if (directionFlipped)
                    axis = axisMaximums[1] - axis;
                FeedAxis(1, axis, axisMaximums[1]);
                break;
            case DIJOFS_Z:
                value = FilterAxisSpike(2, events[i].data);
                axis = axisValues[2] = (float)value;
                previousRawAxes[2] = (float)events[i].data;
                FeedAxis(2, axisMaximums[2] - axis, axisMaximums[2]);
                break;
            case DIJOFS_RX:
                value = FilterAxisSpike(3, events[i].data);
                axis = axisValues[3] = (float)value;
                previousRawAxes[3] = (float)events[i].data;
                FeedAxis(3, axis, axisMaximums[3]);
                break;
            case DIJOFS_RY:
                value = FilterAxisSpike(4, events[i].data);
                axis = axisValues[4] = (float)value;
                previousRawAxes[4] = (float)events[i].data;
                FeedAxis(4, axis, axisMaximums[4]);
                break;
            case DIJOFS_RZ:
                value = FilterAxisSpike(5, events[i].data);
                axis = axisValues[5] = (float)value;
                previousRawAxes[5] = (float)events[i].data;
                FeedAxis(5, axis, axisMaximums[5]);
                break;
            }
        }
        switch (events[i].offset) {
        case DIJOFS_POV(0):
            povValues[0] = events[i].data;
            break;
        case DIJOFS_POV(1):
            povValues[1] = events[i].data;
            break;
        case DIJOFS_POV(2):
            povValues[2] = events[i].data;
            break;
        case DIJOFS_POV(3):
            povValues[3] = events[i].data;
            break;
        }
    }
    return 1;
}

// Reads the immediate state. Non-gamepads feed the six axes to
// their bindings (axis 1 flipped by the JoyDirectionFlipped bit, axis 2
// always); button changes are queued as events, and the POV values kept.
//! nonmatching -> JOYSTICK_IMMEDIATE_STATE.md#identity-and-complete-extent
int PCJoystickDevice::ReadImmediateState(int value)
{
    DIJoyState state;
    if (!device)
        return 0;
    if (device->GetDeviceState(sizeof(state), &state) < 0)
        return 0;
    if (DEVICE_SUBTYPE(deviceInfo.deviceType) != DIDEVTYPEJOYSTICK_GAMEPAD) {
        float axis;
        axis = (float)state.axes[0];
        axisValues[0] = axis;
        FeedAxis(0, axis, axisMaximums[0]);
        axis = axisValues[1] = (float)state.axes[1];
        if (directionFlipped)
            axis = axisMaximums[1] - axis;
        FeedAxis(1, axis, axisMaximums[1]);
        axis = (float)state.axes[2];
        axisValues[2] = axis;
        FeedAxis(2, axisMaximums[2] - axis, axisMaximums[2]);
        axis = (float)state.axes[3];
        axisValues[3] = axis;
        FeedAxis(3, axis, axisMaximums[3]);
        axis = (float)state.axes[4];
        axisValues[4] = axis;
        FeedAxis(4, axis, axisMaximums[4]);
        axis = (float)state.axes[5];
        axisValues[5] = axis;
        FeedAxis(5, axis, axisMaximums[5]);
    }
    for (int i = 0; i < 32; i++) {
        int previous = buttonStates[i].state;
        int pressed = buttonStates[i].state = state.buttons[i] >> 7;
        if (pressed != previous) {
            if (pressed == 0) {
                buttonStates[i].previousReleaseTime = 0;
                buttonStates[i].releaseTime = 0;
                g_TrackGame->controlInterface->QueueEvent(i, 2, pressed, joystickIndex);
            } else {
                buttonStates[i].previousPressTime = 0;
                buttonStates[i].pressTime = 0;
                g_TrackGame->controlInterface->QueueEvent(i, 2, 1, joystickIndex);
            }
        }
    }
    for (int j = 0; j < 4; j++)
        povValues[j] = state.pov[j];
    return 1;
}

// A failed poll is retried by re-acquiring a lost or unacquired device
// (DIERR_INPUTLOST, DIERR_NOTACQUIRED); any other failure is reported.
// Nonzero when reading can go ahead.
//! codegen: inline, with no body of its own -> INPUT_DEVICES.md#pcjoystickdevicecheckpollresult
inline int PCJoystickDevice::CheckPollResult(long result)
{
    if (result < 0) {
        if (result == DIERR_INPUTLOST || result == DIERR_NOTACQUIRED) {
            if (device->Acquire() < 0) {
                ReportDirectInputError(result, __FILE__, 540);
                return 0;
            }
        } else {
            ReportDirectInputError(result, __FILE__, 544);
            return 0;
        }
    }
    return 1;
}

// Polls the device (see CheckPollResult), then reads it with the buffered
// or the immediate reader (bufferedInput). Gamepads with axisRepeatEnabled
// also run UpdateAxisRepeat for each of the six lists.
int PCJoystickDevice::Update(int value)
{
    if (!device)
        return 0;
    if (!CheckPollResult(device->Poll()))
        return 0;
    if (bufferedInput)
        ReadBufferedState(value);
    else
        ReadImmediateState(value);
    if (DEVICE_SUBTYPE(deviceInfo.deviceType) == DIDEVTYPEJOYSTICK_GAMEPAD && axisRepeatEnabled) {
        for (int i = 0; i < 6; i++)
            UpdateAxisRepeat(i, value);
    }
    return 1;
}

// Switches buffered input on (16 entries) or off, with the device
// unacquired around the change.
int PCJoystickDevice::SetBufferedInput(int buffered)
{
    if (!device)
        return 0;
    device->Unacquire();
    DIPropDword property;
    memset(&property, 0, sizeof(property));
    property.size = sizeof(property);
    property.headerSize = 0x10;
    property.object = 0;
    property.how = DIPH_DEVICE;
    property.data = buffered ? 16 : 0;
    long result = device->SetProperty(DIPROP_BUFFERSIZE, &property);
    if (result < 0) {
        ReportDirectInputError(result, __FILE__, 590);
        goto failed;
    }
    bufferedInput = buffered;
    if (device->Acquire() < 0)
        goto failed;
    return 1;
failed:
    return 0;
}

void PCJoystickDevice::SetJoystickFilter(unsigned char value)
{
    joystickFilter = value;
}

// Joystick subtypes 4-7 (gamepad, rudder, wheel, head tracker) are recorded
// in deviceSubtype.
void PCJoystickDevice::DetectSubtype()
{
    int subtype = DEVICE_SUBTYPE(deviceInfo.deviceType);
    if (subtype == DIDEVTYPEJOYSTICK_GAMEPAD)
        deviceSubtype = subtype;
    else if (subtype == DIDEVTYPEJOYSTICK_RUDDER)
        deviceSubtype = subtype;
    else if (subtype == DIDEVTYPEJOYSTICK_WHEEL)
        deviceSubtype = subtype;
    else if (subtype == DIDEVTYPEJOYSTICK_HEADTRACKER)
        deviceSubtype = subtype;
}

// POV index in hundredths of a degree, as radians; -1 when
// centred (-1 or 0xffff) or out of range.
int PCJoystickDevice::GetPovAngle(int index, float* angle)
{
    if (povCount > index) {
        unsigned long value = povValues[index];
        if (value != (unsigned long)-1 && value != 0xffff) {
            *angle = value * (0.01f * 3.1415926f / 180.0f);
            return 1;
        }
        *angle = -1.0f;
        return 1;
    }
    *angle = -1.0f;
    return 0;
}

// GetPovAngle's angle as a direction (0, 0 when centred).
int PCJoystickDevice::GetPovDirection(int index, float* x, float* y)
{
    float angle;
    if (GetPovAngle(index, &angle)) {
        if (angle == -1.0f) {
            *y = 0.0f;
            *x = 0.0f;
            return 1;
        }
        *x = (float)sin(angle);
        *y = (float)cos(angle);
        return 1;
    }
    *x = 0.0f;
    return 0;
}

// Sets DIPROP_AUTOCENTER, for force-feedback devices (type 3).
int PCJoystickDevice::SetAutoCenter(int enable)
{
    if (deviceKind == 3)
        return SetDwordProperty(DIPROP_AUTOCENTER, 0, DIPH_DEVICE, enable != 0);
    return 0;
}

// Creates effect `effect` as a constant force on the X and Y
// axes (gain 9000, no trigger).
int PCJoystickDevice::CreateConstantForce(int effect, long magnitude, unsigned long duration)
{
    if (device && deviceKind == 3 && effect < 5) {
        unsigned long axes[2];
        long direction[2];
        DIEffect params;
        long force = magnitude;
        direction[0] = 0;
        direction[1] = 0;
        axes[0] = DIJOFS_X;
        axes[1] = DIJOFS_Y;
        params.size = sizeof(params);
        params.flags = DIEFF_OBJECTOFFSETS | DIEFF_POLAR;
        params.duration = duration;
        params.samplePeriod = 0;
        params.gain = 9000;
        params.triggerButton = DIEB_NOTRIGGER;
        params.triggerRepeatInterval = 0;
        params.axisCount = 2;
        params.axes = axes;
        params.direction = direction;
        params.envelope = 0;
        params.typeSpecificSize = sizeof(force);
        params.typeSpecific = &force;
        return device->CreateEffect(GUID_ConstantForce, &params, &effects[effect], 0) >= 0;
    }
    return 0;
}

// Sets the direction (SetDirection), then the magnitude.
int PCJoystickDevice::SetConstantForce(int effect, long* direction, long magnitude)
{
    if (device && deviceKind == 3 && effect < 5) {
        long force = magnitude;
        SetDirection(effect, direction);
        DIEffect params = { sizeof(params) };
        params.typeSpecificSize = sizeof(force);
        params.typeSpecific = &force;
        return effects[effect]->SetParameters(&params, DIEP_TYPESPECIFICPARAMS) >= 0;
    }
    return 0;
}

// Sets a two-value direction.
int PCJoystickDevice::SetDirection(int effect, long* direction)
{
    if (device && deviceKind == 3 && effect < 5) {
        long value[2];
        value[0] = direction[0];
        value[1] = direction[1];
        DIEffect params = { sizeof(params) };
        params.flags = DIEFF_OBJECTOFFSETS | DIEFF_POLAR;
        params.axisCount = 2;
        params.axes = 0;
        params.direction = value;
        return effects[effect]->SetParameters(&params, DIEP_DIRECTION) >= 0;
    }
    return 0;
}

// Creates a constant force with an envelope; `button` (or -1)
// triggers it.
int PCJoystickDevice::CreateEnvelopedForce(int effect, unsigned long duration, long direction,
                                           long magnitude, unsigned long attackTime,
                                           unsigned long attackLevel, unsigned long fadeTime,
                                           unsigned long fadeLevel, int button)
{
    if (device && deviceKind == 3 && effect < 5) {
        unsigned long axes[2];
        long directions[2];
        DIEnvelope envelope;
        DIEffect params;
        long force = magnitude;
        envelope.size = sizeof(envelope);
        envelope.attackTime = attackTime;
        envelope.attackLevel = attackLevel;
        envelope.fadeTime = fadeTime;
        envelope.fadeLevel = fadeLevel;
        axes[0] = DIJOFS_X;
        axes[1] = DIJOFS_Y;
        directions[0] = direction;
        directions[1] = 0;
        params.size = sizeof(params);
        params.flags = DIEFF_OBJECTOFFSETS | DIEFF_POLAR;
        params.duration = duration;
        params.samplePeriod = 10000;
        params.gain = 10000;
        params.triggerButton = button == -1 ? DIEB_NOTRIGGER : DIJOFS_BUTTON(button);
        params.triggerRepeatInterval = 0;
        params.axisCount = 2;
        params.axes = axes;
        params.direction = directions;
        params.envelope = &envelope;
        params.typeSpecificSize = sizeof(force);
        params.typeSpecific = &force;
        return device->CreateEffect(GUID_ConstantForce, &params, &effects[effect], 0) >= 0;
    }
    return 0;
}

// Creates a square wave with an envelope; `button` (or -1)
// triggers it.
int PCJoystickDevice::CreateSquareWave(int effect, unsigned long duration, unsigned long period,
                                       unsigned long magnitude, unsigned long attackTime,
                                       unsigned long attackLevel, unsigned long fadeTime,
                                       unsigned long fadeLevel, int button)
{
    if (device && deviceKind == 3 && effect < 5) {
        unsigned long axes[2];
        long direction[2];
        DIPeriodic wave;
        DIEnvelope envelope;
        DIEffect params;
        wave.magnitude = magnitude;
        wave.offset = 0;
        wave.phase = 0;
        wave.period = period;
        envelope.size = sizeof(envelope);
        envelope.attackTime = attackTime;
        envelope.attackLevel = attackLevel;
        envelope.fadeTime = fadeTime;
        envelope.fadeLevel = fadeLevel;
        axes[0] = DIJOFS_X;
        axes[1] = DIJOFS_Y;
        direction[0] = 0;
        direction[1] = 0;
        params.size = sizeof(params);
        params.flags = DIEFF_OBJECTOFFSETS | DIEFF_POLAR;
        params.duration = duration;
        params.samplePeriod = 0;
        params.gain = 10000;
        params.triggerButton = button == -1 ? DIEB_NOTRIGGER : DIJOFS_BUTTON(button);
        params.triggerRepeatInterval = 0;
        params.axisCount = 2;
        params.axes = axes;
        params.direction = direction;
        params.envelope = &envelope;
        params.typeSpecificSize = sizeof(wave);
        params.typeSpecific = &wave;
        return device->CreateEffect(GUID_Square, &params, &effects[effect], 0) >= 0;
    }
    return 0;
}

// Stops effect `effect`.
int PCJoystickDevice::StopEffect(int effect)
{
    if (device && effect < 5 && effects[effect] && deviceKind == 3)
        return effects[effect]->Stop() >= 0;
    return 0;
}

// Starts effect `effect`.
int PCJoystickDevice::StartEffect(int effect, unsigned long iterations,
                                  unsigned long flags)
{
    if (device && effect < 5 && effects[effect] && deviceKind == 3)
        return effects[effect]->Start(iterations, flags) >= 0;
    return 0;
}

// Nonzero while effect `effect` reports status 1 (playing).
int PCJoystickDevice::IsEffectPlaying(int effect)
{
    if (device && effect < 5 && effects[effect] && deviceKind == 3) {
        unsigned long status;
        effects[effect]->GetEffectStatus(&status);
        return status == DIEGES_PLAYING;
    }
    return 0;
}

// Effects stored by the enumeration callback.
static int s_UnknownEffectCount;

// The enumeration callback, below EnumEffects.
static int __stdcall EnumEffectsCallback(const DIEffectInfo* info, void* context);

// Clears five entries, then enumerates the device's effects into
// `effects` and stores how many were found.
int PCJoystickDevice::EnumEffects(DIEffectInfo* effects, int* count)
{
    if (deviceKind != 3)
        return 0;
    for (int i = 0; i < 5; i++) {
        memset(&effects[i], 0, sizeof(effects[i]));
        effects[i].size = sizeof(effects[i]);
    }
    if (!device)
        return 0;
    char text[256];
    sprintf(text, "ForceFeedback Joystick Detected\nJoystickDevice::EnumEffects ('%s')\n",
            deviceInfo.productName);
    s_UnknownEffectCount = 0;
    if (device->EnumEffects(EnumEffectsCallback, effects, 0) < 0)
        return 0;
    *count = s_UnknownEffectCount;
    return 1;
}

// EnumEffects' callback: copies each effect into the caller's array,
// stopping at 32.
//! retail-quirk: the formatted line is not used -> INPUT_DEVICES.md#enumeffectscallback
static int __stdcall EnumEffectsCallback(const DIEffectInfo* info, void* context)
{
    DIEffectInfo* effects = (DIEffectInfo*)context;
    if (!effects)
        return 0;
    effects[s_UnknownEffectCount] = *info;
    char typeName[260];
    GetForceFeedbackEffectName(effects[s_UnknownEffectCount].guid, typeName);
    char text[528];
    sprintf(text, "\t '%s' '%s'\n", typeName, effects[s_UnknownEffectCount].name);
    s_UnknownEffectCount++;
    return s_UnknownEffectCount < 32;
}

void PCJoystickDevice::ReleaseEffects()
{
    for (int i = 0; i < 5; i++) {
        if (effects[i]) {
            effects[i]->Release();
            effects[i] = 0;
        }
    }
}

int PCJoystickDevice::ResetForceFeedback()
{
    if (device && deviceKind == 3)
        return SendForceFeedbackCommand(DISFFC_RESET);
    return 0;
}

int PCJoystickDevice::SendForceFeedbackCommand(int command)
{
    if (device && deviceKind == 3)
        device->SendForceFeedbackCommand(command);
    return 0;
}

int PCJoystickDevice::PauseForceFeedback(int paused)
{
    if (deviceKind == 3) {
        if (paused)
            return SendForceFeedbackCommand(DISFFC_PAUSE);
        return SendForceFeedbackCommand(DISFFC_CONTINUE);
    }
    return 1;
}

PCKeyboardDevice::PCKeyboardDevice() {}

// Creates the system keyboard device with the keyboard data
// format, cooperative level 6 and a 16-entry buffer, then acquires it; on
// any failure the device is released.
int PCKeyboardDevice::CreateDevice()
{
    if (g_TrackGame->controlInterface->directInput->CreateDeviceEx(
            GUID_SysKeyboard, IID_IDirectInputDevice7A, &device, 0) < 0)
        goto failed;
    if (device->SetDataFormat(&c_dfDIKeyboard) < 0)
        goto failed;
    if (device->SetCooperativeLevel(g_TrackGame->windowHandle, DISCL_NONEXCLUSIVE | DISCL_FOREGROUND) < 0)
        goto failed;
    deviceInfo.size = sizeof(deviceInfo);
    device->GetDeviceInfo(&deviceInfo);
    DetectSubtype();
    if (!SetDwordProperty(DIPROP_BUFFERSIZE, 0, DIPH_DEVICE, 16))
        goto failed;
    if (device->Acquire() < 0)
        goto failed;
    return 1;
failed:
    if (device) {
        device->Release();
        device = 0;
    }
    return 0;
}

// Maps `control` to a key through the mapping table and asks IsButtonDown.
int PCKeyboardDevice::IsControlDown(int control, int modifier, InputButtonState* entry)
{
    ControlMapping* mapping = g_TrackGame->controlInterface->mapping;
    if (!mapping)
        return 0;
    mapping->GetKey(control, &control);
    if (control == -1)
        return 0;
    return IsButtonDown(control, modifier, entry);
}

// Whether `key` is down with `modifier` held; copies its entry.
int PCKeyboardDevice::IsButtonDown(int key, int modifier, InputButtonState* entry)
{
    if (ModifierHolds(modifier) && keyStates[key].state == 1) {
        if (entry) {
            entry->state = 1;
            entry->releaseTime = keyStates[key].releaseTime;
            entry->pressTime = keyStates[key].pressTime;
            entry->previousReleaseTime = keyStates[key].previousReleaseTime;
            entry->previousPressTime = keyStates[key].previousPressTime;
        }
        return 1;
    }
    return 0;
}

// Reads the keyboard. A lost device is re-acquired; NumLock
// (0x45) is taken from the immediate state, every other key from the
// buffered events, which are queued on the ControlInterface. Then the key
// repeat runs for the six lists and the modifiers are refreshed.
int PCKeyboardDevice::Update(int value)
{
    unsigned char keys[256];
    DIDeviceObjectData events[16];
    long count;
    if (!device)
        return 0;
    RefreshModifierState();
    count = -1;
    long result = device->GetDeviceState(sizeof(keys), keys);
    if (result < 0) {
        if (result == DIERR_INPUTLOST) {
            if (device->Acquire() < 0) {
                ReportDirectInputError(result, __FILE__, 1090);
                return 0;
            }
            return 1;
        }
        ReportDirectInputError(result, __FILE__, 1096);
        return 0;
    }
    if (keys[DIK_NUMLOCK] & 0x80)
        keyStates[DIK_NUMLOCK].state = 1;
    else
        keyStates[DIK_NUMLOCK].state = 0;
    result = device->GetDeviceData(sizeof(DIDeviceObjectData), 0, &count, DIGDD_PEEK);
    if (result == DIERR_INPUTLOST || result == DIERR_NOTACQUIRED) {
        if (device->Acquire() < 0) {
            ReportDirectInputError(result, __FILE__, 1113);
            return 0;
        }
        result = device->GetDeviceData(sizeof(DIDeviceObjectData), 0, &count, DIGDD_PEEK);
    }
    if (result >= 0)
        result = device->GetDeviceData(sizeof(DIDeviceObjectData), events, &count, 0);
    if (result < 0)
        return 0;
    for (int i = 0; i < count; i++) {
        int key = events[i].offset;
        if (events[i].data & 0x80) {
            keyStates[key].state = 1;
            keyStates[key].previousPressTime = keyStates[key].pressTime;
            keyStates[key].pressTime = events[i].timeStamp;
            g_TrackGame->controlInterface->QueueEvent(key, deviceKind, 1, 0);
        } else if (key != DIK_NUMLOCK) {
            keyStates[key].state = 0;
            keyStates[key].previousReleaseTime = keyStates[key].releaseTime;
            keyStates[key].releaseTime = events[i].timeStamp;
            g_TrackGame->controlInterface->QueueEvent(key, deviceKind, 0, 0);
        }
    }
    for (int list = 0; list < 6; list++)
        RepeatKeys(list, value);
    RefreshModifierState();
    return 1;
}

// Bit 0 left Shift, 1 right Shift, 2 left Ctrl, 3 right Ctrl,
// 4 left Alt, 5 right Alt (DirectInput key codes), 7 the grave key.
void PCKeyboardDevice::RefreshModifierState()
{
    modifierState = 0;
    if (keyStates[DIK_LSHIFT].state == 1)
        modifierState = 1;
    if (keyStates[DIK_RSHIFT].state == 1)
        modifierState |= 2;
    if (keyStates[DIK_LMENU].state == 1)
        modifierState |= 0x10;
    if (keyStates[DIK_RMENU].state == 1)
        modifierState |= 0x20;
    if (keyStates[DIK_LCONTROL].state == 1)
        modifierState |= 4;
    if (keyStates[DIK_RCONTROL].state == 1)
        modifierState |= 8;
    if (keyStates[DIK_GRAVE].state == 1)
        modifierState |= 0x80;
}

PCMouseDevice::PCMouseDevice()
{
    memset(movement, 0, sizeof(movement));
}

// Creates the system mouse device, records its axis and button
// counts, sets the mouse data format, cooperative level 5 and a 16-entry
// buffer, then acquires it.
int PCMouseDevice::CreateDevice()
{
    DIDevCaps caps;
    if (g_TrackGame->controlInterface->directInput->CreateDeviceEx(
            GUID_SysMouse, IID_IDirectInputDevice7A, &device, 0) < 0)
        goto failed;
    caps.size = sizeof(caps);
    if (device->GetCapabilities(&caps) < 0)
        goto failed;
    buttonCount = caps.buttons;
    axisCount = caps.axes;
    if (device->SetDataFormat(&c_dfDIMouse) < 0)
        goto failed;
    if (device->SetCooperativeLevel(g_TrackGame->windowHandle, DISCL_EXCLUSIVE | DISCL_FOREGROUND) < 0)
        goto failed;
    deviceInfo.size = sizeof(deviceInfo);
    device->GetDeviceInfo(&deviceInfo);
    DetectSubtype();
    if (!SetDwordProperty(DIPROP_BUFFERSIZE, 0, DIPH_DEVICE, 16))
        goto failed;
    if (device->Acquire() < 0)
        goto failed;
    return 1;
failed:
    return 0;
}

// Mouse subtypes 3-5 (fingerstick, touchpad, trackball) select modes 0-2
// in deviceSubtype.
void PCMouseDevice::DetectSubtype()
{
    int subtype = DEVICE_SUBTYPE(deviceInfo.deviceType);
    if (subtype == DIDEVTYPEMOUSE_FINGERSTICK)
        deviceSubtype = 0;
    else if (subtype == DIDEVTYPEMOUSE_TOUCHPAD)
        deviceSubtype = 1;
    else if (subtype == DIDEVTYPEMOUSE_TRACKBALL)
        deviceSubtype = 2;
}

// Whether `button` is down (with `modifier` held, when there is
// a keyboard); copies its entry.
int PCMouseDevice::IsButtonDown(int button, int modifier, InputButtonState* entry)
{
    KeyboardDevice* keyboard = g_TrackGame->controlInterface->keyboard;
    if ((!keyboard || keyboard->ModifierHolds(modifier)) &&
        buttonStates[button].state == 1) {
        if (entry) {
            entry->state = 1;
            entry->releaseTime = buttonStates[button].releaseTime;
            entry->pressTime = buttonStates[button].pressTime;
            entry->previousReleaseTime = buttonStates[button].previousReleaseTime;
            entry->previousPressTime = buttonStates[button].previousPressTime;
        }
        return 1;
    }
    return 0;
}

// Controls -2 to -5 are movement directions (beyond 30),
// -14 and -15 a double click of buttons 0 and 1 (presses under 175 apart),
// and -16 to -19 a direction while button 0 is down; others go through the
// mapping table to IsButtonDown.
int PCMouseDevice::IsControlDown(int control, int modifier, InputButtonState* entry)
{
    if (control < 0) {
        switch (control) {
        case -2:
            if (movement[0] < -30)
                return 1;
            break;
        case -3:
            if (movement[0] > 30)
                return 1;
            break;
        case -4:
            if (movement[1] < -30)
                return 1;
            break;
        case -5:
            if (movement[1] > 30)
                return 1;
            break;
        case -14:
            if (buttonStates[0].pressTime != buttonStates[0].previousPressTime &&
                buttonStates[0].state == 1 &&
                buttonStates[0].pressTime - buttonStates[0].previousPressTime < 175)
                return 1;
            break;
        case -15:
            if (buttonStates[1].pressTime != buttonStates[1].previousPressTime &&
                buttonStates[1].state == 1 &&
                buttonStates[1].pressTime - buttonStates[1].previousPressTime < 175)
                return 1;
            break;
        case -16:
            if (buttonStates[0].state == 1 && IsControlDown(-2, kModifierAny, 0))
                return 1;
            break;
        case -17:
            if (buttonStates[0].state == 1 && IsControlDown(-3, kModifierAny, 0))
                return 1;
            break;
        case -18:
            if (buttonStates[0].state == 1 && IsControlDown(-4, kModifierAny, 0))
                return 1;
            break;
        case -19:
            if (buttonStates[0].state == 1 && IsControlDown(-5, kModifierAny, 0))
                return 1;
            break;
        }
        return 0;
    }
    ControlMapping* mapping = g_TrackGame->controlInterface->mapping;
    if (!mapping)
        return 0;
    mapping->GetMouseButton(control, &control);
    if (control == -1)
        return 0;
    return IsButtonDown(control, modifier, entry);
}

// Reads the buffered button events (offsets 12-15, re-acquiring
// a lost device) and queues them on the ControlInterface, then reads the
// mouse state into movement and feeds x and y to the bindings.
int PCMouseDevice::Update(int value)
{
    DIDeviceObjectData events[16];
    long count;
    int i;
    if (!device)
        return 0;
    count = -1;
    long result;
    result = device->GetDeviceData(sizeof(DIDeviceObjectData), 0, &count, DIGDD_PEEK);
    if (result == DIERR_INPUTLOST || result == DIERR_NOTACQUIRED) {
        if (device->Acquire() < 0) {
            ReportDirectInputError(result, __FILE__, 1316);
            return 0;
        }
        result = device->GetDeviceData(sizeof(DIDeviceObjectData), 0, &count, DIGDD_PEEK);
    }
    if (result < 0)
        goto failed;
    if (device->GetDeviceData(sizeof(DIDeviceObjectData), events, &count, 0) < 0)
        goto failed;
    for (i = 0; i < count; i++) {
        int button;
        switch (events[i].offset) {
        case 12:
            button = 0;
            break;
        case 13:
            button = 1;
            break;
        case 14:
            button = 2;
            break;
        case 15:
            button = 3;
            break;
        default:
            continue;
        }
        if (events[i].data & 0x80) {
            buttonStates[button].state = 1;
            buttonStates[button].previousPressTime = buttonStates[button].pressTime;
            buttonStates[button].pressTime = events[i].timeStamp;
            g_TrackGame->controlInterface->QueueEvent(button, deviceKind, 1, 0);
        } else {
            buttonStates[button].state = 0;
            buttonStates[button].previousReleaseTime = buttonStates[button].releaseTime;
            buttonStates[button].releaseTime = events[i].timeStamp;
            g_TrackGame->controlInterface->QueueEvent(button, deviceKind, 0, 0);
        }
    }
    if (device->GetDeviceState(sizeof(movement), movement) < 0)
        goto failed;
    MoveAxis(0, (float)movement[0]);
    MoveAxis(1, (float)movement[1]);
    return 1;
failed:
    return 0;
}
