// InputModifier.h
//
// The `modifier` argument of the input queries (TestInputEvent,
// ControlInterface::IsControlDown/IsDeviceButtonDown/ModifierHolds, the
// devices' IsControlDown/IsButtonDown), all of which end in
// KeyboardDevice::ModifierHolds: which modifier keys must be held. The bits
// are the keys PCKeyboardDevice::RefreshModifierState tests. Kept out of
// KeyboardDevice.h and ControlInterface.h, which Terrain.cpp and gameui.cpp
// include; only the units that spell the values include this file.
#ifndef INPUT_MODIFIER_H
#define INPUT_MODIFIER_H

enum InputModifier {
    kModifierLShift = 0x01,
    kModifierRShift = 0x02,
    kModifierShift = 0x03,          // either Shift key
    kModifierLCtrl = 0x04,
    kModifierRCtrl = 0x08,
    kModifierCtrl = 0x0c,           // either Ctrl key
    kModifierLAlt = 0x10,
    kModifierRAlt = 0x20,
    kModifierAny = 0x3f,            // ModifierHolds returns 1 whatever is held
    kModifierExact = 0x40,          // with other bits: exactly those keys are held
    kModifierDebug = 0x80,          // the grave key, honoured only when testKey is set
    kModifierNone = (int)0x80000000 // no modifier key is held
};

#endif
