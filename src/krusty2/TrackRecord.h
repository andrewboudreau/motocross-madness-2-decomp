// TrackRecord.cpp (literal __FILE__ "D:\aardvark\VC\krusty2\TrackRecord.cpp",
// 0x0057536c). Names are provisional (docs/TRACKRECORD.md).
#ifndef TRACK_RECORD_H
#define TRACK_RECORD_H

class DirectoryList;

// A high-score entry, 0x14 bytes: ten of them are read and written as one
// block. 0x0051ee90 is its constructor.
struct TrackRecordEntry {
    TrackRecordEntry();

    char racerName[16];                       // racer name
    float score;                              // time or score
};

// qsort orders for the records: 0x0051eed0 puts the lower value first,
// 0x0051ef00 the higher one.
int CompareRecordsAscending(const void* a, const void* b);
int CompareRecordsDescending(const void* a, const void* b);

// The high-score table at TrackGame+0x3400 (0xe8 bytes, the size TrackGame
// slot 4 allocates); its constructor references TrackRecord.cpp's __FILE__.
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
    int series;                               // the file's first word; RecordHighScoreTable's Write passes GetSelectedSeries()
};

#endif
