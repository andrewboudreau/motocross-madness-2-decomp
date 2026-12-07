// AgeManager.cpp
//
// The resource age manager: registration, use stamps, the stale total and
// the eviction of stale entries.
#include "AgeEntry.h"
#include "AgeManager.h"

#include <stdlib.h>

#include "DebugAlloc.h"

AgeManager::AgeManager()
{
    entryCount = 0;
    entryCapacity = 0;
    entryList = NULL;
    currentAge = 0;
    totalBytes = 0;
}

AgeManager::~AgeManager()
{
    if (entryList)
        DebugFree(entryList, __FILE__, 17);
}

void AgeManager::AdvanceAge()
{
    currentAge++;
}

void AgeManager::Register(AgeEntry* entry, int (*callback)(void* owner, int context),
                                       void* owner, int context, int size)
{
    if (entryCount == entryCapacity) {
        AgeEntry** entries = (AgeEntry**)DebugRealloc(entryList, (entryCapacity + 1000) * sizeof(AgeEntry*),
                                                      __FILE__, 38);
        if (!entries)
            return;
        entryList = entries;
        entryCapacity += 1000;
    }
    entryList[entryCount] = entry;
    entry->callback = callback;
    entry->context = context;
    entry->owner = owner;
    entry->age = currentAge;
    entry->size = size;
    entryCount++;
    totalBytes += size;
}

void AgeManager::Unregister(AgeEntry* entry)
{
    if (entryList && entryCount) {
        for (int i = 0; i < entryCount; i++) {
            if (entryList[i] == entry) {
                if (--entryCount) {
                    entryList[i] = entryList[entryCount];
                    entryList[entryCount] = NULL;
                } else {
                    entryList[0] = NULL;
                }
                return;
            }
        }
    }
}

int AgeManager::TotalSize(int* stale)
{
    if (stale) {
        *stale = 0;
        for (int i = 0; i < entryCount; i++) {
            AgeEntry* entry = entryList[i];
            if (entry->age < currentAge)
                *stale += entry->size;
        }
    }
    return totalBytes;
}

// qsort comparator, most recently used first.
//! order: not static, which would put it after EvictStale -> UNIT_LAYOUT.md#rules
int CompareByRecentUse(const void* a, const void* b)
{
    int delta = (*(AgeEntry**)b)->age - (*(AgeEntry**)a)->age;
    if (delta < 0)
        return -1;
    return delta != 0;
}

int AgeManager::EvictStale(int limit)
{
    if (totalBytes < limit)
        return 0;
    qsort(entryList, entryCount, sizeof(AgeEntry*), CompareByRecentUse);
    int freed = 0;
    int evicted = 0;
    for (int i = entryCount - 1; i >= 0; i--) {
        AgeEntry* entry = entryList[i];
        if (entry->age < currentAge) {
            int size = entry->size;
            if (entry->callback(entry->owner, entry->context)) {
                freed += size;
                evicted++;
                if (totalBytes - freed <= limit)
                    break;
            }
        }
    }
    entryCount -= evicted;
    totalBytes -= freed;
    return freed;
}

void AgeManager::MarkUsed(AgeEntry* entry)
{
    entry->age = currentAge;
}
