// Reconstruction of D:\aardvark\VC\krusty2\dirlist.cpp (literal __FILE__ at
// 0x00569204; code 0x00449e60..0x0044b09f). Evidence and the per-function
// table are in docs/DIRLIST.md. Field roles follow the Win32 calls that fill
// them; method names are provisional.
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

// The logical drives. TrackGameMode allocates 8 bytes and calls the constructor
// at 0x005221d2; 0x005221e7 calls Rescan. It looks for the CD-ROM whose
// volume is "MCM2" (0x00523bf0).
class DriveList {
public:
    DriveList();                                   // called at 0x005221d2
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

// RTTI: DirectoryList (root; CombinedDirectoryList derives from it; vtable
// 0x005516e0; 0x21c bytes, the size TrackGame slot 4 allocates).
class DirectoryList {
public:
    DirectoryList();
    virtual ~DirectoryList();                              // 0x0044aae0 (deleting wrapper 0x0044a1b0)
    // Lists `pattern` in `directory` (FindFirstFileA/FindNextFileA)
    // into `entries`; 0 when nothing matches. Name tier 3 (decoded behaviour).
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
    // The entry count (an out-of-line accessor that the linker
    // folded with FontTexture's identical 0x004673b0).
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

// RTTI: CombinedDirectoryList : DirectoryList (vtable 0x005516ec): lists
// the union of two directories.
class CombinedDirectoryList : public DirectoryList {
public:
    CombinedDirectoryList();
    virtual ~CombinedDirectoryList();                      // 0x0044aba0 (deleting wrapper 0x0044ab80)
    virtual int Scan();
    void SetDirectories(const char* first, const char* second);

    char firstDirectory[0x104];                            // listed first
    char secondDirectory[0x104];                           // merged into the first
};

#endif
