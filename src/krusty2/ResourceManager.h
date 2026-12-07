// ResourceManager.h
//
// The named-resource table: the files in "RS2" archives and on disk, and
// the objects loaded from them, found by name.
#ifndef RESOURCE_MANAGER_H
#define RESOURCE_MANAGER_H

#include "BaseObject.h"

class FileStream;

// One named file: the archive holding it and where, or the object it was
// loaded as.
class ResourceItem : public BaseObject {
public:
    ResourceItem();
    virtual ~ResourceItem();
    void Reset();         // empty name, no archive

    char* name;                           // name (DebugMalloc'd)
    int nameSize;                         // name size including the NUL
    void* object;                         // object loaded from the entry
    FileStream* archive;            // archive holding the file
    int offset;                               // offset of the file in it
    int size;                                 // size of the file (FileStream copies it to the stream's end limit)
};

// The table: two grown arrays, the items and the archives they come from.
// The scene's CountObjects and CountTextures each build one of their own.
class ResourceManager {
public:
    ResourceManager();
    ~ResourceManager();

    // When an item named like `item` exists, moves `item`'s
    // location onto it (deleting the old archive when unused) and returns
    // 1; 0 when there is none or the existing item's archive chain has a
    // nonzero fileEncoded.
    int MergeWithExisting(ResourceItem* item);
    // Records `object` on `entry`; drops the entry when both
    // the object and its archive are gone.
    void SetItemObject(void* entry, void* object);
    // Opens the "RS2" archive `path` and adds its items.
    FileStream* AddArchive(const char* path, int flags);
    ResourceItem* FindItem(const char* name, int seek); // finds `name`
    void* FindItemByObject(void* object);       // the item recording `object`
    int AddLooseFile(const char* name, const char* path); // adds a loose file
    int AddObject(const char* name, void* object);     // adds an object
    int RemoveArchiveItems(FileStream* archive);     // removes an archive's items
    void ReleaseItem(ResourceItem* item);               // releases `item`

    // Whether an item still comes from `archive`.
    //! codegen: written inline, not open-coded in MergeWithExisting -> RESOURCEMANAGER.md#mergewithexisting
    int IsArchiveInUse(FileStream* archive)
    {
        for (int i = 0; i < itemCount; i++) {
            if (archive == items[i]->archive)
                return 1;
        }
        return 0;
    }

    int itemCapacity;                     // items capacity
    int archiveCapacity;                  // archives capacity
    int itemCount;                        // items count
    int archiveCount;                     // archives count
    FileStream** archives;      // archives
    ResourceItem** items;                 // items
};

// The game's table, and the pointer every other unit reads it through.
extern ResourceManager g_GlobalResourceManager;
extern ResourceManager* g_ResourceManager;

#endif
