// UITextAlign.h
//
// How a control aligns its text, as the .dtm "TextAlign" and "TextAlignV"
// keywords set it; the dialog procedures pass these to
// UIControl::SetTextAlign.
#ifndef UI_TEXT_ALIGN_H
#define UI_TEXT_ALIGN_H

// UIControl::SetTextAlign's bits, kept in textAlign. The .dtm parser maps
// "TextAlignV" "TOP" to 8, "BOTTOM" to 0x20 and anything else to 0x10, then
// ORs "TextAlign" "RIGHT" as 4, "CENTER" as 2 and otherwise 1 (2 for
// button, check box, radio button, static and scroll-arrow controls).
//! codegen: a header of its own, which only the units that spell the values include -> NAMING.md#mode-flag-and-type-arguments-of-the-games-own-apis-2026-11-28
enum UITextAlign {
    kTextAlignLeft = 0x01,     // "TextAlign" default
    kTextAlignCenter = 0x02,   // "CENTER"
    kTextAlignRight = 0x04,    // "RIGHT"
    kTextAlignTop = 0x08,      // "TextAlignV" "TOP"
    kTextAlignMiddle = 0x10,   // "TextAlignV" default
    kTextAlignBottom = 0x20    // "BOTTOM"
};

#endif
