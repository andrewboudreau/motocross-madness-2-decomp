// ResourceManager.cpp
//
// The named-resource table: opening "RS2" archives and adding their files,
// adding loose files and loaded objects, finding items by name or object,
// and releasing them.

#include <string.h>

#include "ResourceManager.h"

#include "DebugAlloc.h"
#include "TextureMap.h"

// The game's table, built before main and destroyed at exit.
ResourceManager g_GlobalResourceManager;
ResourceManager* g_ResourceManager = &g_GlobalResourceManager;

ResourceItem::ResourceItem()
{
    Reset();
}

void ResourceItem::Reset()
{
    nameSize = 1;
    name = (char*)DebugMalloc(1, __FILE__, 24);
    name[0] = 0;
    object = NULL;
    archive = NULL;
    offset = 0;
    size = 0;
}

ResourceItem::~ResourceItem()
{
    if (name)
        DebugFree(name, __FILE__, 42);
}

ResourceManager::ResourceManager()
{
    itemCount = 0;
    items = NULL;
    archiveCount = 0;
    archives = NULL;
    itemCapacity = 0;
    archiveCapacity = 0;
}

ResourceManager::~ResourceManager()
{
    int i;

    if (archives) {
        for (i = 0; i < archiveCount; i++) {
            if (archives[i])
                delete archives[i];
        }
        DebugFree(archives, __FILE__, 135);
    }
    if (items) {
        for (i = 0; i < itemCount; i++) {
            if (items[i])
                items[i]->Release();
        }
        DebugFree(items, __FILE__, 139);
    }
    itemCount = 0;
    items = NULL;
    archiveCount = 0;
    archives = NULL;
    itemCapacity = 0;
    archiveCapacity = 0;
}

int ResourceManager::MergeWithExisting(ResourceItem* item)
{
    for (int i = 0; i < itemCount; i++) {
        if (!_stricmp(item->name, items[i]->name)) {
            FileStream* archive = items[i]->archive;
            if (archive && archive->IsEncoded())
                return 0;

            items[i]->offset = item->offset;
            items[i]->size = item->size;
            ResourceItem* existing = items[i];
            FileStream* old = existing->archive;
            existing->archive = item->archive;
            if (old != item->archive) {
                if (!IsArchiveInUse(old) && old)
                    delete old;
            }
            return 1;
        }
    }
    return 0;
}

void ResourceManager::SetItemObject(void* entry, void* object)
{
    ResourceItem* item = (ResourceItem*)entry;

    item->object = object;
    if (!object && !item->archive)
        ReleaseItem(item);
}

// Opens an "RS2" archive and adds its items.
//! nonmatching -> RESOURCEMANAGER.md#addarchive
FileStream* ResourceManager::AddArchive(const char* path, int flags)
{
    int count;
    char magic[4];
    int i;

    FileStream* archive = new(__FILE__, 212) FileStream(this);
    if (archive->Open(path, "rb", flags || archive->IsValidFile(path))) {
        if (archive->Read(magic, 4, 1) == 1 && !_stricmp(magic, "RS2")
            && archive->Read(&count, 4, 1) == 1) {
            if (itemCount + count > itemCapacity) {
                items = (ResourceItem**)DebugRealloc(items, (itemCount + count) * 4, __FILE__, 231);
                if (items) {
                    for (i = itemCapacity; i < itemCount + count; i++)
                        items[i] = NULL;
                    itemCapacity = itemCount + count;
                }
            }
            if (archiveCount + 1 > archiveCapacity) {
                archives = (FileStream**)DebugRealloc(archives, (archiveCount + 8) * 4, __FILE__, 246);
                if (archives) {
                    archiveCapacity = archiveCount + 8;
                    archives[archiveCount++] = archive;
                }
            }
            if (archives && items) {
                for (i = 0; i < count; i++) {
                    items[itemCount + i] = new(__FILE__, 261) ResourceItem;
                    archive->Read(&items[itemCount + i]->nameSize, 4, 1);
                    items[itemCount + i]->name =
                        (char*)DebugRealloc(items[itemCount + i]->name,
                                            items[itemCount + i]->nameSize, __FILE__, 268);
                    archive->Read(items[itemCount + i]->name,
                                                   items[itemCount + i]->nameSize, 1);
                    archive->Read(&items[itemCount + i]->offset, 4, 1);
                    archive->Read(&items[itemCount + i]->size, 4, 1);
                    items[itemCount + i]->archive = archive;
                    if (MergeWithExisting(items[itemCount + i])) {
                        items[itemCount + i]->Release();
                        i--;
                        count--;
                    }
                }
            }
            itemCount += count;
            return archive;
        }
        if (archive)
            delete archive;
        return NULL;
    }
    if (archive)
        delete archive;
    return NULL;
}

ResourceItem* ResourceManager::FindItem(const char* name, int seek)
{
    for (int i = 0; i < itemCount; i++) {
        if (!_stricmp(items[i]->name, name)) {
            FileStream* archive = items[i]->archive;
            if (archive && (seek || archive->IsEncoded()))
                items[i]->archive->Seek(items[i]->offset, 0, 0);
            return items[i];
        }
    }
    return NULL;
}

void* ResourceManager::FindItemByObject(void* object)
{
    for (int i = 0; i < itemCount; i++) {
        if (items[i]->object == object)
            return items[i];
    }
    return NULL;
}

int ResourceManager::AddLooseFile(const char* name, const char* path)
{
    char buffer[0x104];

    if (path)
        strncpy(buffer, path, sizeof(buffer));
    else
        strncpy(buffer, name, sizeof(buffer));

    FileStream* archive = new(__FILE__, 387) FileStream(this);
    if (archive->Open(buffer, "rb", archive->IsValidFile(buffer))) {
        if (itemCount + 1 > itemCapacity) {
            items = (ResourceItem**)DebugRealloc(items, (itemCount + 1) * 4, __FILE__, 393);
            if (items) {
                items[itemCount] = NULL;
                itemCapacity = itemCount + 1;
            }
        }
        if (archiveCount + 1 > archiveCapacity) {
            archives = (FileStream**)DebugRealloc(archives, (archiveCount + 8) * 4, __FILE__, 405);
            if (archives) {
                archiveCapacity = archiveCount + 8;
                archives[archiveCount++] = archive;
            }
        }
        if (archives && items) {
            items[itemCount] = new(__FILE__, 418) ResourceItem;
            items[itemCount]->nameSize = strlen(name) + 1;
            items[itemCount]->name =
                (char*)DebugRealloc(items[itemCount]->name, items[itemCount]->nameSize,
                                    __FILE__, 420);
            strcpy(items[itemCount]->name, name);
            items[itemCount]->offset = 0;
            items[itemCount]->size = 0;
            items[itemCount]->archive = archive;
            if (MergeWithExisting(items[itemCount])) {
                items[itemCount]->Release();
                return 1;
            }
            itemCount++;
        }
        return 1;
    }
    if (archive)
        delete archive;
    return 0;
}

int ResourceManager::AddObject(const char* name, void* object)
{
    if (itemCount + 1 > itemCapacity) {
        items = (ResourceItem**)DebugRealloc(items, (itemCount + 1) * 4, __FILE__, 464);
        if (items) {
            items[itemCount] = NULL;
            itemCapacity = itemCount + 1;
        }
    }
    if (items) {
        items[itemCount] = new(__FILE__, 476) ResourceItem;
        items[itemCount]->nameSize = strlen(name) + 1;
        items[itemCount]->name =
            (char*)DebugRealloc(items[itemCount]->name, items[itemCount]->nameSize,
                                __FILE__, 478);
        strcpy(items[itemCount]->name, name);
        items[itemCount]->offset = 0;
        items[itemCount]->size = 0;
        items[itemCount]->archive = NULL;
        items[itemCount]->object = object;
        if (MergeWithExisting(items[itemCount]))
            items[itemCount]->Release();
        else
            itemCount++;
    }
    return 1;
}

// Refuses (0) while another holder references one of the
// archive's items; the archive itself is not deleted here.
//! codegen: the reference count compares unsigned -> RESOURCEMANAGER.md#removearchiveitems
int ResourceManager::RemoveArchiveItems(FileStream* archive)
{
    int used = 0;
    int i;

    for (i = 0; i < itemCount; i++) {
        if (items[i]->archive == archive) {
            used++;
            // held by anyone but the table
            if ((unsigned int)items[i]->GetRefCount() > 1)
                return 0;
        }
    }
    if (used) {
        for (i = 0; i < archiveCount; i++) {
            if (archives[i] == archive) {
                archives[i] = archives[archiveCount - 1];
                archiveCount--;
                break;
            }
        }
        for (i = 0; i < itemCount; i++) {
            if (items[i]->archive == archive && !items[i]->Release()) {
                items[i] = items[itemCount - 1];
                items[itemCount - 1] = NULL;
                itemCount--;
                i--;
            }
        }
    }
    return 1;
}

void ResourceManager::ReleaseItem(ResourceItem* item)
{
    for (int i = 0; i < itemCount; i++) {
        if (items[i] == item && !items[i]->Release()) {
            items[i] = items[itemCount - 1];
            items[itemCount - 1] = NULL;
            itemCount--;
            return;
        }
    }
}
