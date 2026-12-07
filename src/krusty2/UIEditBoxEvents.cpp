// UIEditBoxEvents.cpp
//
// How an edit box answers the mouse button coming up, and when it redraws.
#include "GameUi.h"
#include "DialogEventKind.h"
#include "DialogProc.h"

// A release of the first button over the pressed box sends its dialog a
// command; unless the dialog handles it, the control's usual release follows.
//! order: an identical-code fold, so its place is unknown -> ORIGINAL_UNITS.md#definition-order
int UIEditBox::ButtonUp(int button, int* position)
{
    if (ownerDialog->guiUser->hoverControl == this && !button && currentState == 2) {
        DialogEvent event;
        event.handled = button;
        event.kind = kDialogCommand;
        event.code = eventCode;
        event.controlName = GetName();
        event.dialog = ownerDialog;
        event.gui = ownerGui;
        event.control = this;
        ownerDialog->HandleEvent(&event);
        if (event.handled)
            return 1;
    }
    return UIControl::ButtonUp(button, position);
}

// An empty or hidden box, or one whose last anchor is hidden or moving,
// counts its redraw frames down and asks for a redraw when they run out.
//! order: an identical-code fold, so its place is unknown -> ORIGINAL_UNITS.md#definition-order
void UIEditBox::UpdateNeedsRedraw()
{
    int empty = 0;
    if (!controlText || !controlTextLength)
        empty = 1;
    UIControl* last = FindLastAnchor(NULL);
    if (!shown || empty || (last && (!last->shown || last->transitionState))) {
        if (--redrawFrames < 0) {
            redrawFrames = 0;
            needsRedraw = 1;
        }
    }
}
