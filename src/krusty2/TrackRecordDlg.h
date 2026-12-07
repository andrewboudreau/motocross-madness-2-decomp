// TrackRecordDlg.h
//
// The high-score dialog (HiScores.dtm): a tab for each series, the tracks
// that have a high-score file, and the scores of the chosen track.
#ifndef TRACK_RECORD_DLG_H
#define TRACK_RECORD_DLG_H

#include "DialogProc.h"
#include "DirectoryList.h"
#include "GameUi.h"
#include "UIDialog.h"

// A row of the track list (ListHighScoreTracks): a strdup'd name and a
// value.
struct TrackRecordRow {
    char* fileName;                           // strdup of the high-score file's name; LstTrack's selection passes it to ShowTrackScores
    int field_0x04;
};

class TrackRecordDlg : public UIDialog {
public:
    TrackRecordDlg() : UIDialog(1, "HiScores.dtm") {} // inline at the `new` sites in dlgprocs.cpp and krustyui.cpp
    // The dialog's procedure; the event's kind (1..6) is the message and
    // its dialog the one whose controls the list helpers fill.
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
