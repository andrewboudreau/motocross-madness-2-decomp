// PCInputDevice.cpp
//
// The DirectInput device the PC keyboard, mouse and joysticks share: its
// release, acquisition and properties.
#include <string.h>

#include "PCInputDevice.h"

PCInputDevice::PCInputDevice(int id) : InputDevice(id)
{
    device = NULL;
    memset(&deviceInfo, 0, sizeof(deviceInfo));
}

// Method 8, then a release of the device.
PCInputDevice::~PCInputDevice()
{
    if (device) {
        device->Unacquire();
        if (device) {
            device->Release();
            device = NULL;
        }
    }
}

int PCInputDevice::SetAcquired(int acquire)
{
    if (device) {
        if (acquire) {
            if (device->Acquire() >= 0)
                return 1;
        } else {
            if (device->Unacquire() >= 0)
                return 1;
        }
    }
    return 0;
}

int PCInputDevice::SetDwordProperty(int property, unsigned long object, unsigned long how,
    unsigned long data)
{
    if (!device)
        return 0;
    DIPropDword value;
    value.size = sizeof(value);
    value.headerSize = 0x10;
    value.object = object;
    value.how = how;
    value.data = data;
    return device->SetProperty(property, &value) >= 0;
}
