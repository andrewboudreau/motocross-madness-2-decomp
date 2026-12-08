// dirlist.cpp
//
// The drive list and the directory lists: finding the drives and their
// volumes, listing, walking, searching and sorting a directory, merging two,
// and deleting a directory tree.

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <windows.h>

#include "DirectoryList.h"

#include "DebugAlloc.h"

// Copies at most MAX_PATH - 1 characters of `source` and terminates `dest`.
//! codegen: a macro, not an inline function -> DIRLIST.md#copy_name
#define COPY_NAME(dest, source)                                      \
    {                                                               \
        int length = strlen(source);                                \
        int copied = length > MAX_PATH - 1 ? MAX_PATH - 1 : length; \
        strncpy(dest, source, copied);                              \
        (dest)[copied] = 0;                                         \
    }

// Sets the entry's name (truncated) and attributes.
//! codegen: an inline method, not COPY_NAME at each copy -> DIRLIST.md#combineddirectorylistscan
inline void DirectoryEntry::Set(const char* fileName, unsigned int fileAttributes)
{
    COPY_NAME(name, fileName);
    attributes = fileAttributes;
}

// The drive list TrackGameMode's constructor allocates.
//! order: an identical-code fold, so its place is unknown -> ORIGINAL_UNITS.md#definition-order
DriveList::DriveList()
{
    drives = NULL;
    count = 0;
}

int DriveList::Rescan()
{
    return ListDrives();
}

int DriveList::ListDrives()
{
    char root[4];
    char* strings;
    int size;
    int length;
    int found;
    char fileSystem[MAX_PATH];

    count = 0;
    if (drives)
        delete drives;
    size = GetLogicalDriveStringsA(0, NULL) * 2;
    strings = (char*)DebugMalloc(size, __FILE__, 32);
    if (!strings)
        return 0;
    GetLogicalDriveStringsA(size, strings);
    found = 0;
    for (length = 0; strings[length]; length += 4)
        ;
    drives = new (__FILE__, 44) DriveEntry[length];
    if (!drives)
        return 0;
    for (length = 0; strings[length]; length += 4) {
        sprintf(root, "%c:\\", strings[length]);
        strcpy(drives[found].root, root);
        drives[found].type = GetDriveTypeA(drives[found].root);
        if (drives[found].type == DRIVE_FIXED || drives[found].type == DRIVE_CDROM) {
            GetVolumeInformationA(drives[found].root, drives[found].volumeName, MAX_PATH, NULL, NULL, NULL, fileSystem,
                                  MAX_PATH);
            found++;
        }
    }
    count = found;
    DebugFree(strings, __FILE__, 63);
    return 1;
}

DriveList::~DriveList()
{
    if (drives)
        delete drives;
}

int DriveList::FindVolume(const char* volumeName, int* index, unsigned int type)
{
    int i;

    *index = 0;
    if (!drives)
        return 0;
    for (i = 0; i < count; i++) {
        if (!strcmp(volumeName, drives[i].volumeName)) {
            if (type) {
                if (type == drives[i].type) {
                    *index = i;
                    return 1;
                }
            } else {
                *index = i;
                return 1;
            }
        }
    }
    return 0;
}

int DriveList::GetDriveRoot(int index, char* root)
{
    strcpy(root, "");
    if (!drives)
        return 0;
    strcpy(root, drives[index].root);
    return 1;
}

DirectoryList::DirectoryList()
{
    GetCurrentDirectoryA(MAX_PATH, directory);
    COPY_NAME(pattern, "");
    entries = NULL;
    count = 0;
    current = 0;
    includeFiles = 1;
    DirectoryList::Scan();
}

void DirectoryList::SetDirectory(const char* directory)
{
    COPY_NAME(this->directory, directory);
}

void DirectoryList::SetPattern(const char* pattern, int includeFiles)
{
    COPY_NAME(this->pattern, pattern);
    this->includeFiles = includeFiles;
}

int DirectoryList::GetEntryName(int index, char* path)
{
    strcpy(path, "");
    if (!entries || index < 0 || index >= count)
        return 0;
    strcpy(path, entries[index].name);
    return 1;
}

int DirectoryList::GetEntryStem(int index, char* name)
{
    char drive[_MAX_DRIVE];
    char fileName[_MAX_FNAME];
    char path[MAX_PATH];
    char extension[_MAX_EXT];
    char dir[_MAX_DIR];

    strcpy(name, "");
    if (!GetEntryName(index, path))
        return 0;
    _splitpath(path, drive, dir, fileName, extension);
    strcpy(name, fileName);
    return 1;
}

int DirectoryList::NextEntry(char* path)
{
    strcpy(path, "");
    if (++current >= count) {
        current = count - 1;
        return 0;
    }
    strcpy(path, entries[current].name);
    return 1;
}

int DirectoryList::CurrentEntry(char* path)
{
    strcpy(path, "");
    if (count > 0) {
        strcpy(path, entries[current].name);
        return 1;
    }
    return 0;
}

int DirectoryList::NextName(char* name)
{
    char drive[_MAX_DRIVE];
    char fileName[_MAX_FNAME];
    char path[MAX_PATH];
    char extension[_MAX_EXT];
    char dir[_MAX_DIR];

    if (!NextEntry(path))
        return 0;
    _splitpath(path, drive, dir, fileName, extension);
    strcpy(name, fileName);
    return 1;
}

int DirectoryList::CurrentName(char* name)
{
    char drive[_MAX_DRIVE];
    char fileName[_MAX_FNAME];
    char path[MAX_PATH];
    char extension[_MAX_EXT];
    char dir[_MAX_DIR];

    strcpy(name, "");
    if (!CurrentEntry(path))
        return 0;
    _splitpath(path, drive, dir, fileName, extension);
    strcpy(name, fileName);
    return 1;
}

int DirectoryList::IsListed(const char* name, unsigned int attributes)
{
    if (!_stricmp("", name) || !_stricmp(".", name) || !_stricmp("..", name))
        return 0;
    if (!includeFiles) {
        if (attributes & FILE_ATTRIBUTE_DIRECTORY)
            return 1;
        return 0;
    }
    return 1;
}

int DirectoryList::Scan()
{
    char search[MAX_PATH];
    WIN32_FIND_DATAA data;
    HANDLE find;
    int found;

    count = 0;
    current = 0;
    if (entries) {
        delete entries;
        entries = NULL;
    }
    if (directory[strlen(directory) - 1] == '\\')
        sprintf(search, "%s%s", directory, pattern);
    else
        sprintf(search, "%s\\%s", directory, pattern);

    found = 0;
    find = FindFirstFileA(search, &data);
    if (find == INVALID_HANDLE_VALUE)
        return 0;
    if (IsListed(data.cFileName, data.dwFileAttributes))
        found = 1;
    while (FindNextFileA(find, &data)) {
        if (IsListed(data.cFileName, data.dwFileAttributes))
            found++;
    }
    FindClose(find);
    count = found;

    found = 0;
    if (count > 0) {
        entries = new (__FILE__, 328) DirectoryEntry[count];
        find = FindFirstFileA(search, &data);
        if (find == INVALID_HANDLE_VALUE)
            return 0;
        if (IsListed(data.cFileName, data.dwFileAttributes)) {
            entries[0].Set(data.cFileName, data.dwFileAttributes);
            found = 1;
        }
        while (FindNextFileA(find, &data)) {
            if (IsListed(data.cFileName, data.dwFileAttributes)) {
                entries[found].Set(data.cFileName, data.dwFileAttributes);
                found++;
            }
        }
        FindClose(find);
    }
    return 1;
}

int DirectoryList::Contains(const char* name)
{
    int i;

    for (i = 0; i < count; i++) {
        if (!_stricmp(name, entries[i].name))
            return 1;
    }
    return 0;
}

// The entry count.
//! order: an identical-code fold, so its place is unknown -> ORIGINAL_UNITS.md#definition-order
int DirectoryList::GetCount()
{
    return count;
}

int DirectoryList::DeleteTree(const char* path)
{
    char child[MAX_PATH];
    DirectoryList* list = new (__FILE__, 374) DirectoryList;
    int i;

    if (!list)
        return 0;
    list->SetDirectory(path);
    list->SetPattern("*", 1);
    list->Scan();
    for (i = 0; i < list->count; i++) {
        sprintf(child, "%s\\%s", path, list->entries[i].name);
        if (list->entries[i].attributes & FILE_ATTRIBUTE_DIRECTORY) {
            DeleteTree(child);
        } else if (!DeleteFileA(child)) {
            delete list;
            return 0;
        }
    }
    delete list;
    return RemoveDirectoryA(path);
}

int DirectoryList::CompareNames(const void* a, const void* b)
{
    return _stricmp((const char*)a, (const char*)b);
}

void DirectoryList::SortByName()
{
    if (count > 0)
        qsort(entries, count, sizeof(DirectoryEntry), CompareNames);
}

DirectoryList::~DirectoryList()
{
    if (entries) {
        delete entries;
        entries = NULL;
    }
}

CombinedDirectoryList::CombinedDirectoryList()
{
    strcpy(firstDirectory, "");
    strcpy(secondDirectory, "");
}

CombinedDirectoryList::~CombinedDirectoryList()
{
}

void CombinedDirectoryList::SetDirectories(const char* first, const char* second)
{
    COPY_NAME(firstDirectory, first);
    COPY_NAME(secondDirectory, second);
}

// Lists both directories, then merges them: the second
// directory's entries tagged 5, each first-directory name found there
// retagged 3 and the others appended with 3.
int CombinedDirectoryList::Scan()
{
    DirectoryList* first;
    DirectoryList* second;
    DirectoryEntry* merged;
    int total;
    int found;
    int i;
    int j;

    count = 0;
    current = 0;
    if (entries) {
        delete entries;
        entries = NULL;
    }
    first = new (__FILE__, 464) DirectoryList;
    second = new (__FILE__, 465) DirectoryList;
    if (!first || !second)
        return 0;
    first->SetPattern(pattern, 1);
    first->SetDirectory(firstDirectory);
    first->Scan();
    first->SortByName();
    second->SetPattern(pattern, 1);
    second->SetDirectory(secondDirectory);
    second->Scan();
    second->SortByName();

    total = second->count;
    merged = new (__FILE__, 480) DirectoryEntry[total + first->count];
    for (i = 0; i < second->count; i++) {
        merged[i].Set(second->entries[i].name, 5);
    }
    for (i = 0; i < first->count; i++) {
        for (j = 0, found = 0; j < total; j++) {
            if (!strcmp(first->entries[i].name, merged[j].name)) {
                merged[j].field_0x108 = 3;
                found = 1;
                total--;
            }
        }
        if (!found) {
            merged[total].Set(first->entries[i].name, 3);
            total++;
        }
    }

    count = total;
    entries = new (__FILE__, 512) DirectoryEntry[total];
    if (!entries) {
        delete first;
        delete second;
        delete merged;
        return 0;
    }
    for (i = 0; i < count; i++) {
        entries[i].Set(merged[i].name, merged[i].field_0x108);
    }
    delete first;
    delete second;
    delete merged;
    return 1;
}
