// UIControlDefaults.cpp
//
// The controls' default callbacks.
#include "GameUi.h"

// A control ignores losing the focus, a change of its bound value and its
// timer.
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
void UIStaticText::SetState(int state)
{
    needsRedraw = 1;
    currentState = state;
}
