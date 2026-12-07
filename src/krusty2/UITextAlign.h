// UIControl::SetTextAlign values, for the dialog procedures that pass them.
// Kept out of GameUi.h (the API's header) for the same reason as
// UIControlType.h. The names are the reconstruction's (docs/NAMING.md).
#ifndef UI_TEXT_ALIGN_H
#define UI_TEXT_ALIGN_H

// UIControl::SetTextAlign (0x00470da0) bits, stored in textAlign (+0xd8).
// Tier 1: the resource parser (0x0046a920) maps "TextAlignV" "TOP" to 8,
// "BOTTOM" to 0x20 and anything else to 0x10, then ORs "TextAlign" "RIGHT"
// as 4, "CENTER" as 2 and otherwise 1 (2 for button, check box, radio
// button, static and scroll-arrow controls). The text placement
// (0x0046f6c0) centres on 2, right-aligns on 4, centres vertically on 0x10
// and bottom-aligns on 0x20.
enum UITextAlign {
    kTextAlignLeft = 0x01,     // "TextAlign" default
    kTextAlignCenter = 0x02,   // "CENTER"
    kTextAlignRight = 0x04,    // "RIGHT"
    kTextAlignTop = 0x08,      // "TextAlignV" "TOP"
    kTextAlignMiddle = 0x10,   // "TextAlignV" default
    kTextAlignBottom = 0x20    // "BOTTOM"
};

#endif
