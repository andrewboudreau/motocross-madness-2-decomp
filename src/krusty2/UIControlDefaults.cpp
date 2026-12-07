// UIControlDefaults.cpp
//
// The controls' default callbacks.
#include "GameUi.h"

// A control ignores losing the focus, a change of its bound value and its
// timer.
//! order: these three are identical-code folds, so their place is unknown -> ORIGINAL_UNITS.md#definition-order
void UIControl::KillFocus(int next)
{
}

void UIControl::SyncBoundValue(int value)
{
}

void UIControl::HandleTimer(int value)
{
}

// Whether the control takes input: static text does not, a drop-down list
// does.
//! order: these three are identical-code folds, so their place is unknown -> ORIGINAL_UNITS.md#definition-order
int UIControl::IsInteractive()
{
    return 1;
}

int UIDropDownList::IsInteractive()
{
    return 1;
}

int UIStaticText::IsInteractive()
{
    return 0;
}

// Changes the state and asks for a redraw; a drop-down list does the same.
//! order: an identical-code fold, so its place is unknown -> ORIGINAL_UNITS.md#definition-order
void UIStaticText::SetState(int state)
{
    needsRedraw = 1;
    currentState = state;
}
