#ifndef TRACK_RECORD_DLG_H
#define TRACK_RECORD_DLG_H

#include "DialogProc.h"
#include "DirectoryList.h"
#include "GameUi.h"
#include "UIDialog.h"

// An 8-byte list row (0x0051ffe0, TrackRecord.cpp line 535): a strdup'd
// name and a value.
struct TrackRecordRow {
    char* fileName;                           // strdup of the high-score file's name; LstTrack's selection passes it to ShowTrackScores
    int field_0x04;
};

// RTTI: TrackRecordDlg : UIDialog (vtable 0x0055177c; 0x7f68 bytes, the size
// allocated at 0x0044c27b and 0x0049a2e6, with an inline constructor).
// Names are provisional (docs/TRACKRECORD.md).
class TrackRecordDlg : public UIDialog {
public:
    TrackRecordDlg() : UIDialog(1, "HiScores.dtm") {} // inline (KrustyUI 0x00499b20)
    // The dialog's procedure; its +0x08 is the type (1..6) and
    // +0x0c the dialog whose controls the list helpers fill.
    virtual void HandleEvent(DialogEvent* event);
    void LabelTabs(int series);                                 // labels the tabs
    void ShowTab(DialogEvent* event, int series); // shows a tab
    void FreeRows();                                            // frees the rows
    void ListHighScoreTracks(UIControl* list, DirectoryList* directory, int series);
    void FillLists(DialogEvent* event, int series); // fills the lists
    void AddStatsRow(DialogEvent* event, const char* name, float value,
                               const char* text);
    // The high scores of `name` (points for series 0, else lap times).
    void ShowTrackScores(DialogEvent* event, int times, const char* name);

    int selectedSeries;                       // selected series (0..5)
    int selectedSubTab;                       // TabLeft/TabMiddle/TabRight (0..2); mirrors highScores->extensionIndex, LabelTabs selects it
    TrackRecordRow** rows;             // the listed tracks (FreeRows)
    int rowCount;                             // row count
};

#endif
