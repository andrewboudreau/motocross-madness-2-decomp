// DialogEventKind.h
//
// The kinds of DialogEvent (DialogProc.h), named after their senders in
// gameui.cpp; kinds 3, 9, 11, 12 and 14 to 17 have no name.
#ifndef DIALOG_EVENT_KIND_H
#define DIALOG_EVENT_KIND_H

//! codegen: kept out of DialogProc.h, where it changes BikeRace::CreateRacers -> GAMEUI.md#names
enum DialogEventKind {
    kDialogCommand = 1,          // a button or check box was clicked (controlName names it)
    kDialogListSelect = 2,       // UIListBox::ReportClick: a row was clicked
    kDialogCreate = 4,           // UIDialog::Create, before the controls exist
    kDialogInit = 5,             // UIDialog::SendInitEvent: the controls exist
    kDialogClose = 6,            // UIDialog::Release
    kDialogTimer = 7,            // a UITimer without a control ran out (code is its id)
    kDialogEditDone = 10,        // UIEditBox: Enter or the focus left it
    kDialogListDoubleClick = 13, // UIListBox::ReportClick: the same row twice within the double-click time
    kDialogFrame = 18,           // UIDialog::Tick, once a frame when asked for
    kDialogEditChange = 19       // UIEditBox: a character was typed
};

#endif
