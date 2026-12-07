// InputDevice.cpp
//
// The base of the input devices: what a new device starts with, and its
// subtype test.
#include "InputDevice.h"

InputDevice::InputDevice(int id)
{
    hasXAxis = 0;
    hasYAxis = 0;
    hasZAxis = 0;
    hasRxAxis = 0;
    hasRyAxis = 0;
    hasRzAxis = 0;
    deviceSubtype = -1;
    axisCount = 0;
    buttonCount = 0;
    deviceKind = id;
}

InputDevice::~InputDevice() {}

int InputDevice::IsDeviceSubtype(int value)
{
    return deviceSubtype == value;
}
