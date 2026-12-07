// DirectoryList.h
//
// The logical drives, and the files or subdirectories of one directory or
// of two merged.
#ifndef DIRECTORY_LIST_H
#define DIRECTORY_LIST_H

// One logical drive: its root ("%c:\\"), GetDriveTypeA's
// result and, for fixed (3) and CD-ROM (5) drives, GetVolumeInformationA's
// volume name.
struct DriveEntry {
    char root[4];
    unsigned int type;
    char volumeName[0x104];
};

// The logical drives. TrackGameMode creates the list, and its FindCdDirectory
// looks among them for the CD-ROM whose volume is "MCM2".
class DriveList {
public:
    DriveList();
    ~DriveList();
    int Rescan();                          // rescans
    // Lists the fixed and CD-ROM drives; 0 when out of memory.
    int ListDrives();
    // The index of the drive whose volume is `volumeName` (and
    // whose type is `type`, unless 0); 1 when found.
    int FindVolume(const char* volumeName, int* index, unsigned int type);
    int GetDriveRoot(int index, char* root);

    DriveEntry* drives;
    int count;
};

// One directory entry: the found file's name and attributes
// (FILE_ATTRIBUTE_NORMAL until set) and a tag CombinedDirectoryList uses.
struct DirectoryEntry {
    DirectoryEntry()
    {
        name[0] = 0;
        field_0x108 = 3;
        attributes = 0x80;                                 // FILE_ATTRIBUTE_NORMAL
    }
    void Set(const char* fileName, unsigned int fileAttributes);

    char name[0x104];
    unsigned int attributes;
    int field_0x108;
};

// The files or subdirectories of a directory that match a pattern: an array
// of entries to walk, sort and search.
class DirectoryList {
public:
    DirectoryList();
    virtual ~DirectoryList();
    // Lists `pattern` in `directory` (FindFirstFileA/FindNextFileA)
    // into `entries`; 0 when nothing matches.
    virtual int Scan();
    void SetDirectory(const char* directory);
    void SetPattern(const char* pattern, int includeFiles);
    int GetEntryName(int index, char* path);      // entry `index`'s name
    int GetEntryStem(int index, char* name);      // ... without its extension
    int NextEntry(char* path);                 // advances to the next entry
    int CurrentEntry(char* path);                 // the current entry
    int NextName(char* name);                 // next listed name
    int CurrentName(char* name);                 // current listed name
    // Whether a found file is listed: not "", "." or "..", and
    // a directory unless `includeFiles` is set.
    int IsListed(const char* name, unsigned int attributes);
    int Contains(const char* name);           // whether `name` is listed
    // The entry count.
    int GetCount();
    // Deletes the directory `path` and everything below it.
    int DeleteTree(const char* path);
    void SortByName();                          // sorts the entries by name
    static int CompareNames(const void* a, const void* b); // qsort order

    int count;
    int current;
    char pattern[0x104];
    char directory[0x104];
    DirectoryEntry* entries;
    int includeFiles;
};

// Lists the union of two directories.
class CombinedDirectoryList : public DirectoryList {
public:
    CombinedDirectoryList();
    virtual ~CombinedDirectoryList();
    virtual int Scan();
    void SetDirectories(const char* first, const char* second);

    char firstDirectory[0x104];                            // listed first
    char secondDirectory[0x104];                           // merged into the first
};

#endif
