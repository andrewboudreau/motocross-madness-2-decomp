// KeyboardDevice.cpp
//
// The keyboard device: its key states, the bindings its keys step, and the
// modifier test.

#include "KeyboardDevice.h"

#include "TrackGame.h"
#include "InputModifier.h"

KeyboardDevice::KeyboardDevice() : PCInputDevice(0)
{
    unsigned int stamp = ReadClock();
    buttonCount = 256;
    for (int i = 0; i < 256; i++) {
        keyStates[i].state = 0;
        keyStates[i].releaseTime = stamp;
        keyStates[i].pressTime = stamp;
        keyStates[i].previousReleaseTime = stamp;
        keyStates[i].previousPressTime = stamp;
    }
    for (int j = 0; j < 6; j++)
        axisBindings[j].Init(1, 1);
    modifierState = 0;
}

// Attaches `binding` to this device's list for its axis and
// gives it the keys that step it down and up.
int KeyboardDevice::BindKeys(ControlBinding* binding, int key, int key2,
                                          float step, float interval)
{
    binding->owner = this;
    binding->repeatStep = step;
    binding->repeatInterval = interval;
    axisBindings[binding->axisIndex].Add(binding);
    binding->SetKeys(key, key2);
    return 1;
}

// Drops every binding with id `id`.
void KeyboardDevice::RemoveBindings(int id)
{
    for (int list = 0; list < 6; list++) {
        for (int i = 0; i < axisBindings[list].m_count; i++) {
            ControlBinding* binding = axisBindings[list].Get(i);
            if (binding->bindingId == id)
                axisBindings[list].Remove(binding);
        }
    }
}

// While a binding's firstKey (or secondKey) is held, its timer advances by
// the frame time and every elapsed interval steps the binding down (or up);
// with neither key held the binding recentres.
void KeyboardDevice::RepeatKeys(int list, int value)
{
    for (int i = 0; i < axisBindings[list].m_count; i++) {
        ControlBinding* binding = axisBindings[list].Get(i);
        binding->secondKeyTimer += g_TrackGame->frameTime;
        binding->firstKeyTimer += g_TrackGame->frameTime;
        if (IsButtonDown(binding->firstKey, kModifierAny, NULL)) {
            if (binding->firstKeyTimer - g_TrackGame->frameTime > binding->repeatInterval) {
                binding->Recenter();
                binding->firstKeyTimer = 0;
            }
            while (binding->firstKeyTimer > binding->repeatInterval) {
                binding->Adjust(-binding->repeatStep);
                binding->firstKeyTimer -= binding->repeatInterval;
            }
        }
        if (IsButtonDown(binding->secondKey, kModifierAny, NULL)) {
            if (binding->secondKeyTimer - g_TrackGame->frameTime > binding->repeatInterval) {
                binding->Recenter();
                binding->secondKeyTimer = 0;
            }
            while (binding->secondKeyTimer > binding->repeatInterval) {
                binding->Adjust(binding->repeatStep);
                binding->secondKeyTimer -= binding->repeatInterval;
            }
        }
        if (!IsButtonDown(binding->firstKey, kModifierAny, NULL) &&
            !IsButtonDown(binding->secondKey, kModifierAny, NULL))
            binding->Recenter();
    }
}

// kModifierAny always holds. Without the game's testKey, a state with
// kModifierDebug never does; with it, kModifierDebug alone holds while
// DIK_GRAVE is down. kModifierNone holds when no modifier key is held, and
// kModifierExact asks for exactly the given keys.
int KeyboardDevice::ModifierHolds(int modifier)
{
    if (!g_TrackGame->testKey && (modifier & kModifierDebug))
        return 0;
    if (modifier == kModifierAny)
        return 1;
    if (g_TrackGame->testKey && modifier == kModifierDebug && keyStates[DIK_GRAVE].state == 1)
        return 1;
    if (modifier == kModifierNone)
        return modifierState == 0;
    if (modifier & kModifierExact)
        return (modifierState | kModifierExact) == modifier;
    return (modifierState & modifier) != 0;
}
