// UIControlType.h
//
// The types of a dialog's controls, as the .dtm "Type" keyword names them;
// the dialog procedures pass them to UIDialog::FindControl.
#ifndef UI_CONTROL_TYPE_H
#define UI_CONTROL_TYPE_H

// UIControl::controlType, set by the UIControl constructor and filtered by
// UIDialog::FindControl, which takes 0 for any type and accepts a vertical
// scroll bar when asked for a horizontal one. The .dtm parser builds the
// class each "Type" names: "BUTTON" a UIButton, "MULTISTATE" a
// UIMultiState, "LISTBOX" a UIListBox, "RADIOBUTTON" a UIRadioButton,
// "STATIC" a UIStatic, "DROPDOWNLIST" a UIDropDownList, "VSCROLLBAR" and
// "HSCROLLBAR" a UIScrollBar, "SCROLLUP" and "SCROLLDOWN" a UIScrollCtl,
// "EDITBOX" a UIEditBox and "STATICTEXT" a UIStaticText.
//! codegen: a header of its own, which only the units that spell the values include -> NAMING.md#mode-flag-and-type-arguments-of-the-games-own-apis-2026-11-28
enum UIControlType {
    kControlAny = 0,           // FindControl: any type
    kControlButton = 1,        // "BUTTON"
    kControlMultiState = 2,    // "MULTISTATE" (check boxes)
    kControlListBox = 3,       // "LISTBOX"
    kControlRadioButton = 4,   // "RADIOBUTTON"
    kControlStatic = 5,        // "STATIC"
    kControlDropDownList = 6,  // "DROPDOWNLIST"
    kControlVScrollBar = 7,    // "VSCROLLBAR"
    kControlHScrollBar = 8,    // "HSCROLLBAR"; FindControl also returns a VSCROLLBAR for it
    kControlScrollUp = 9,      // "SCROLLUP"
    kControlScrollDown = 10,   // "SCROLLDOWN"
    kControlEditBox = 11,      // "EDITBOX"
    kControlStaticText = 12    // "STATICTEXT"
};

#endif
