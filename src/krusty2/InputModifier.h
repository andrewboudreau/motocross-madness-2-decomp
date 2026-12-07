// The `modifier` argument of the input queries (TestInputEvent 0x0043caa0,
// ControlInterface::IsControlDown/IsDeviceButtonDown/ModifierHolds, the
// devices' IsControlDown/IsButtonDown), all of which end in
// KeyboardDevice::ModifierHolds (0x0048a240). Kept out of KeyboardDevice.h
// and ControlInterface.h, which Terrain.cpp and gameui.cpp include; only the
// units that spell the values include this file. Tier 2: the bits are the
// keys PCKeyboardDevice::RefreshModifierState (0x004c4830) tests
// (DIK_LSHIFT .. DIK_RMENU, DIK_GRAVE); the special values are ModifierHolds'
// own tests. The names are the reconstruction's.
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
