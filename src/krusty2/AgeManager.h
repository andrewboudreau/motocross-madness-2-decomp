// AgeManager.h
//
// The resource age manager. Callers register their cached resources and
// mark them used; when the accounted bytes grow too large, the manager
// evicts the entries not used during the current age, least recently used
// first. Terrain keeps two for its grid caches.
#ifndef AGE_MANAGER_H
#define AGE_MANAGER_H

struct AgeEntry;

class AgeManager {
public:
    AgeManager();
    ~AgeManager();                             // frees the pointer array, not the entries

    void AdvanceAge();                         // advances the age
    // Registers `entry`, growing the pointer array by 1000 when it is full.
    void Register(AgeEntry* entry, int (*callback)(void* owner, int context),
                  void* owner, int context, int size);
    void Unregister(AgeEntry* entry);          // unregisters `entry`
    // The accounted total; `stale` receives the bytes of the
    // entries not used during the current age.
    int TotalSize(int* stale);
    // Evicts stale entries, least recently used first, until at
    // most `limit` bytes remain; returns the bytes freed.
    int EvictStale(int limit);
    void MarkUsed(AgeEntry* entry);            // marks `entry` used

    unsigned int currentAge;                   // current age
    int entryCount;                            // entry count
    int entryCapacity;                            // capacity
    AgeEntry** entryList;                     // entries
    int totalBytes;                            // accounted bytes
};

#endif
