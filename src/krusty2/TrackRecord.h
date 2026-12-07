// TrackRecord.h
//
// A track's high-score table: ten records, kept in a file per track with
// one of three extensions.
#ifndef TRACK_RECORD_H
#define TRACK_RECORD_H

class DirectoryList;

// A high-score entry; the table reads and writes its ten as one block.
struct TrackRecordEntry {
    TrackRecordEntry();

    char racerName[16];                       // racer name
    float score;                              // time or score
};

// qsort orders for the records: the lower value first, or the higher one.
int CompareRecordsAscending(const void* a, const void* b);
int CompareRecordsDescending(const void* a, const void* b);

// The high-score table, TrackGame's highScores.
class TrackRecord {
public:
    TrackRecord();
    ~TrackRecord();
    void Clear();             // clears the table
    int ReadRecord(short directory, const char* name);
    int Read(const char* path);                  // reads
    int Write(const char* path, int value);       // writes
    int WriteRecord(short directory, const char* name, int value);
    void ReadListedRecord(int unused, const char* name);
    int AddRacer(short kind, int racer);             // adds a racer

    int extensionIndex;                       // selects the file extension
    char extensions[3][5];                    // ".hs1", ".hs2", ".hs3"
    TrackRecordEntry records[10];
    DirectoryList* directoryList;
    int recordCount;                          // record count
    int series;                               // the file's first word; KrustyUI::RecordHighScoreTable writes the selected series there
};

#endif
