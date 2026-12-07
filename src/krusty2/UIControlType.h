// UIControl::controlType values, for the dialog procedures that pass them to
// UIDialog::FindControl. Kept out of GameUi.h and UIDialog.h (the API's
// headers), which gameui.cpp includes; like DialogEventKind.h, only the units
// that spell the values include this file. The names are the
// reconstruction's (docs/NAMING.md).
#ifndef UI_CONTROL_TYPE_H
#define UI_CONTROL_TYPE_H

// UIControl::controlType (+0x5c), set by the UIControl constructor
// (0x00470170) and filtered by UIDialog::FindControl (0x0046ebf0), which
// takes 0 for any type and accepts a vertical scroll bar when asked for 8.
// Tier 1: the .dtm resource parser (0x0046a920) builds each type for the
// "Type" keyword in the comment: "BUTTON" -> UIButton (0x004731f0, 1),
// "MULTISTATE" -> UIMultiState (0x004781f0, 2), "LISTBOX" -> UIListBox
// (0x00475c70, 3), "RADIOBUTTON" -> UIRadioButton (0x00479240, 4),
// "STATIC" -> UIStatic (0x00478f60, 5), "DROPDOWNLIST" -> UIDropDownList
// (0x00479ea0, 6), "VSCROLLBAR" -> UIScrollBar(7) and "HSCROLLBAR" sets 8,
// "SCROLLUP"/"SCROLLDOWN" -> UIScrollCtl(9/10) (0x00474820), "EDITBOX" ->
// UIEditBox (0x00473630, 11), "STATICTEXT" -> UIStaticText (0x00478ff0, 12).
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
