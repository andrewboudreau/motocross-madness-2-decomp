// DemoDlg.h
//
// The constructor of DemoDlg, the dialog shown over a demo replay;
// DlgProcs.h declares the class.
#ifndef DEMO_DLG_H
#define DEMO_DLG_H

#include "DlgProcs.h"

//! codegen: defined apart from DlgProcs.h, where an inline body changes another file's code -> DIALOGPROCS.md#demodlg
inline DemoDlg::DemoDlg() : UIDialog(1, "credits.dtm") {}

#endif
