// GUIManager::ShowDialog's `flags` (0x00485a70), kept by the dialog as
// showFlags (+0x144). Kept out of GUIManagerCore.h (the API's header), which
// gameui.cpp and bikerace.cpp include; like DialogEventKind.h, only the units
// that spell the values include this file. Tier 2: the names describe the
// decoded behaviour and are the reconstruction's.
//
// UIDialog::Create (0x0046a300) makes the dialog modal for 2 or 4. ShowDialog
// then pauses a parent behind a grab of the screen (UIDialog::SetModalPause
// 0x00470070); with 4 and 0x10 and no parent the GUI grabs the screen as its
// own background instead (GrabBackground 0x004860a0), which ~UIDialog
// (0x0046a070) releases. AttachDialog (0x00485bd0) adds a dialog with 1 and a
// parent to the parent's controls rather than to the GUI's dialogs.
#ifndef DIALOG_SHOW_FLAGS_H
#define DIALOG_SHOW_FLAGS_H

enum DialogShowFlags {
    kShowInParent = 0x01,      // a page among the parent's controls (AttachDialog)
    kShowModal = 0x02,         // modal; a parent pauses behind it
    kShowModalGrab = 0x04,     // modal like 2; with kShowFullScreen and no parent the GUI grabs the screen
    kShowDim = 0x08,           // the grab is dimmed (GUIManager::CopyScreenToTexture 0x00486170 halves each pixel)
    kShowFullScreen = 0x10     // the grab covers the render target, not the dialog's area
};

#endif
