// AgeEntry.h
//
// One resource registered with an AgeManager. The manager keeps pointers to
// entries owned by the callers; an entry is stamped with the manager's
// current age when it is registered or used.
#ifndef AGE_ENTRY_H
#define AGE_ENTRY_H

struct AgeEntry {
    unsigned int age;                          // last use
    int (*callback)(void* owner, int context); // evicts the resource, nonzero on success
    void* owner;
    int context;                               // second callback argument
    int size;                                  // accounted bytes
};

#endif
