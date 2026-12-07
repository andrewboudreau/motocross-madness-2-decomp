// DialogShowFlags.h
//
// How GUIManager::ShowDialog shows a dialog: among its parent's controls,
// modal, over a grab of the screen, dimmed.
#ifndef DIALOG_SHOW_FLAGS_H
#define DIALOG_SHOW_FLAGS_H

// GUIManager::ShowDialog's `flags`, which the dialog keeps as showFlags.
// UIDialog::Create makes the dialog modal for 2 or 4. ShowDialog then pauses
// a parent behind a grab of the screen (UIDialog::SetModalPause); with 4 and
// 0x10 and no parent the GUI grabs the screen as its own background instead
// (GUIManager::GrabBackground), which the dialog's destructor releases.
// GUIManager::AttachDialog adds a dialog with 1 and a parent to the parent's
// controls rather than to the GUI's dialogs.
//! codegen: a header of its own, which only the units that spell the values include -> NAMING.md#mode-flag-and-type-arguments-of-the-games-own-apis-2026-11-28
enum DialogShowFlags {
    kShowInParent = 0x01,      // a page among the parent's controls (AttachDialog)
    kShowModal = 0x02,         // modal; a parent pauses behind it
    kShowModalGrab = 0x04,     // modal like 2; with kShowFullScreen and no parent the GUI grabs the screen
    kShowDim = 0x08,           // the grab is dimmed (GUIManager::CopyScreenToTexture halves each pixel)
    kShowFullScreen = 0x10     // the grab covers the render target, not the dialog's area
};

#endif
