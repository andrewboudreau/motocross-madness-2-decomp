// ControlInterface.cpp
//
// The control bindings, the control mapping table and the interface that
// reads the input devices and passes their events to the game.

#include "ControlInterface.h"
#include "InputDevice.h"
#include "JoystickDevice.h"
#include "KeyboardDevice.h"
#include "MouseDevice.h"
#include "TrackGame.h"

// Two-value helpers for the binding's clamp.
//! codegen: an inline function, which keeps its operands as spilled arguments -> INPUT_DEVICES.md#controlinterface
static inline float BindingMax(float a, float b)
{
    return a > b ? a : b;
}

//! codegen: an inline function, which keeps its operands as spilled arguments -> INPUT_DEVICES.md#controlinterface
static inline float BindingMin(float a, float b)
{
    return a < b ? a : b;
}

int TestInputEvent(int control, int kind, const ControlEvent* event, int modifier)
{
    if (event->control == control && event->kind == kind &&
        (!g_TrackGame->controlInterface->keyboard ||
         g_TrackGame->controlInterface->keyboard->ModifierHolds(modifier)))
        return 1;
    return 0;
}

ControlMapping::ControlMapping()
{
    Clear();
}

void ControlMapping::Clear()
{
    for (int i = 0; i < 50; i++) {
        keys[i] = -1;
        for (int j = 0; j < 8; j++)
            joystickButtons[j][i] = -1;
        mouseButtons[i] = -1;
    }
}

void ControlMapping::SetKey(int control, int key)
{
    if (control >= 0 && control < 50)
        keys[control] = key;
}

void ControlMapping::SetJoystickButton(int control, int button, int device)
{
    if (control >= 0 && control < 50 && device < 8)
        joystickButtons[device][control] = button;
}

void ControlMapping::SetMouseButton(int control, int button)
{
    if (control >= 0 && control < 50)
        mouseButtons[control] = button;
}

void ControlMapping::GetKey(int control, int* result)
{
    if (control >= 0 && control < 50)
        *result = keys[control];
    else
        *result = -1;
}

void ControlMapping::GetJoystickButton(int control, int* result, int device)
{
    if (control >= 0 && control < 50 && device < 8)
        *result = joystickButtons[device][control];
    else
        *result = -1;
}

void ControlMapping::GetMouseButton(int control, int* result)
{
    if (control >= 0 && control < 50)
        *result = mouseButtons[control];
    else
        *result = -1;
}

ControlBinding::ControlBinding()
{
    Reset();
}

ControlBinding::ControlBinding(float minimum, float maximum, float center,
                                             int id, int axis, float deadZone)
{
    Reset();
    minValue = minimum;
    maxValue = maximum;
    currentValue = center;
    centerValue = center;
    bindingId = id;
    axisIndex = axis;
    deadZoneHigh = center + deadZone;
    deadZoneLow = center - deadZone;
}

void ControlBinding::Reset()
{
    currentValue = 0;
    centerValue = 0;
    minValue = 0;
    maxValue = 0;
    deadZoneHigh = 0;
    deadZoneLow = 0;
    owner = NULL;
    bindingId = 0;
    axisIndex = -1;
    firstKey = -1;
    secondKey = -1;
    firstKeyTimer = 0;
    secondKeyTimer = 0;
    repeatStep = 0;
    repeatInterval = 0;
}

void ControlBinding::SetKeys(int first, int second)
{
    firstKey = first;
    secondKey = second;
}

ControlBinding::~ControlBinding()
{
    Unbind();
}

void ControlBinding::Recenter()
{
    currentValue = centerValue;
}

// Maps value/range onto [min, max]; inside the dead zone the
// value snaps to the centre.
void ControlBinding::SetFromAxis(float value, float range)
{
    float mapped = (maxValue - minValue) * (value / range) + minValue;
    if (mapped < deadZoneHigh && mapped > deadZoneLow)
        mapped = centerValue;
    currentValue = BindingMin(BindingMax(mapped, minValue), maxValue);
}

void ControlBinding::Adjust(float delta)
{
    currentValue += delta;
    currentValue = BindingMin(BindingMax(currentValue, minValue), maxValue);
}

// Asks the owning device to drop bindings with this id.
void ControlBinding::Unbind()
{
    if (g_TrackGame->controlInterface && owner)
        owner->RemoveBindings(bindingId);
}

ControlInterface::ControlInterface()
{
    joystickCount = 0;
    activeJoystickIndex = 0;
    activeJoystick = NULL;
    for (int i = 0; i < 8; i++)
        joysticks[i] = NULL;
    mouse = NULL;
    keyboard = NULL;
    mapping = NULL;
    queuedEventCount = 0;
}

ControlInterface::~ControlInterface() {}

int ControlInterface::SetMapping(ControlMapping* newMapping)
{
    if (!newMapping)
        return 0;
    mapping = newMapping;
    return 1;
}

// The last binding id handed out, shared by every interface.
int g_LastBindingId;

// A member, though it uses only the shared counter.
int ControlInterface::NextBindingId()
{
    return ++g_LastBindingId;
}

void ControlInterface::QueueEvent(int control, int kind, int pressed, int device)
{
    events[queuedEventCount].control = control;
    events[queuedEventCount].device = device;
    events[queuedEventCount].kind = kind;
    events[queuedEventCount].pressed = pressed;
    events[queuedEventCount].modifiers = 0x3f;
    queuedEventCount++;
}

// Has the keyboard, mouse and joysticks read their input, then
// passes each queued event, stamped with the keyboard's modifier state, to
// the game (OnControlRelease or OnControlPress) with the device's entry for
// that control.
//! codegen: the keyboard pointer itself is the zero modifier state without a keyboard -> INPUT_DEVICES.md#controlinterface
int ControlInterface::DispatchInput(int value)
{
    queuedEventCount = 0;
    if (keyboard)
        keyboard->Update(value);
    if (mouse)
        mouse->Update(value);
    for (int i = 0; i < 8; i++) {
        if (joysticks[i])
            joysticks[i]->Update(value);
    }
    for (int j = 0; j < queuedEventCount; j++) {
        ControlEvent* event = &events[j];
        // The keyboard's modifier state; without a keyboard, its null
        // pointer is the 0.
        int modifiers = (int)keyboard;
        if (modifiers)
            modifiers = keyboard->modifierState;
        event->modifiers = modifiers;
        switch (event->kind) {
        case 0:
            if (event->pressed == 0)
                g_TrackGame->OnControlRelease(
                    event, &keyboard->keyStates[event->control]);
            if (event->pressed == 1)
                g_TrackGame->OnControlPress(
                    event, &keyboard->keyStates[event->control]);
            break;
        case 1:
            if (event->pressed == 0)
                g_TrackGame->OnControlRelease(
                    event, &mouse->buttonStates[event->control]);
            if (event->pressed == 1)
                g_TrackGame->OnControlPress(
                    event, &mouse->buttonStates[event->control]);
            break;
        case 2:
        case 3:
            if (event->pressed == 0)
                g_TrackGame->OnControlRelease(
                    event, &joysticks[event->device]->buttonStates[event->control]);
            if (event->pressed == 1)
                g_TrackGame->OnControlPress(
                    event, &joysticks[event->device]->buttonStates[event->control]);
            break;
        }
    }
    return 1;
}

int DecodeTextureSize(int bits, int index, int byteIndex)
{
    switch (bits >> (index * 2) >> (byteIndex * 8) & 3) {
    case 0:
        return 0x200;
    case 1:
        return 0x40;
    case 2:
        return 0x80;
    case 3:
        return 0x100;
    }
    return 0;
}
