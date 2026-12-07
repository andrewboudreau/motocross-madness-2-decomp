// GUIManagerHooks.cpp
//
// The GUI manager's palette hook, which does nothing.
#include "GUIManagerCore.h"

// GUIManager::Tick calls it when the palette has changed, and a dialog's
// destructor in 8-bit modes when the GUI palette is not locked.
//! codegen: defined apart from GUIManager.cpp, so that its callers keep the call -> EMPTY_LIFECYCLE_PROVIDERS.md#complete-body-and-independent-roles
void GUIManager::OnPaletteChanged()
{
}
