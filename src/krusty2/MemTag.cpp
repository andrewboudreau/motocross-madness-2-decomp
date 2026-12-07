// MemTag.cpp
//
// Allocation accounting: the category tracker and its one instance, and the
// debug allocators that charge each allocation to the current category.

#include <malloc.h>
#include <stdlib.h>
#include <string.h>

#include "MemTag.h"
#include "DebugAlloc.h"

// memcpy with the caller's file and line (DebugRealloc).
void* DebugMemcpy(void* destination, const void* source, unsigned int size, const char* file, int line);

static MemTagStack s_memTagStack;             // built before main
int g_UnclaimedBytes;                       // bytes the debug allocators count while
                                            // g_MemTagStack or its arrays are absent
MemTagStack* g_MemTagStack = &s_memTagStack;

MemTagStack::MemTagStack()
{
    field_0x18 = -1;
    current = 0;
    count = 1;
    field_0x14 = 0;
    names = (char(*)[0x80])malloc(0x80);
    ours = (int*)malloc(sizeof(int));
    directx = (int*)malloc(sizeof(int));
    strcpy(names[0], "Unclaimed");
    ours[0] = 0;
    directx[0] = 0;
}

MemTagStack::~MemTagStack()
{
    if (names) {
        free(names);
    }
    if (ours) {
        free(ours);
    }
    if (directx) {
        free(directx);
    }
    g_MemTagStack = NULL;
}

// Totals both counters for a report that is compiled out.
//! retail-quirk: the totals are never used
void MemTagStack::ReportTotals(const char* tag)
{
    int total = 0;
    int totalDirectX = 0;
    for (int i = 0; i < count; i++) {
        total += ours[i];
        totalDirectX += directx[i];
    }
}

int MemTagStack::FindOrAddTag(const char* tag)
{
    for (int i = 0; i < count; i++) {
        if (!strcmp(names[i], tag)) {
            return i;
        }
    }
    count++;
    names = (char(*)[0x80])realloc(names, count * 0x80);
    ours = (int*)realloc(ours, count * sizeof(int));
    directx = (int*)realloc(directx, count * sizeof(int));
    memset(names[count - 1], 0, 0x80);
    strcpy(names[count - 1], tag);
    ours[count - 1] = 0;
    directx[count - 1] = 0;
    return count - 1;
}

int MemTagStack::Push(const char* tag)
{
    int previous = current;
    current = FindOrAddTag(tag);
    return previous;
}

int MemTagStack::GetBytes(const char* tag)
{
    for (int i = 0; i < count; i++) {
        if (!strcmp(names[i], tag)) {
            return ours[i];
        }
    }
    return 0;
}

void MemTagStack::Pop(int previous)
{
    current = previous;
}

void MemTagStack::CopyCurrentName(char* name)
{
    strcpy(name, names[current]);
}

void MemTagStack::AddDirectXBytes(int bytes)
{
    directx[current] += bytes;
}

void MemTagStack::SubtractDirectXBytes(int bytes)
{
    directx[current] -= bytes;
}

void* DebugMalloc(unsigned int size, const char* file, int line)
{
    void* block = malloc(size);
    if (block) {
        if (g_MemTagStack && g_MemTagStack->ours) {
            g_MemTagStack->ours[g_MemTagStack->current] += size;
        } else {
            g_UnclaimedBytes += size;
        }
    }
    return block;
}

void DebugFree(void* p, const char* file, int line)
{
    if (p) {
        if (g_MemTagStack && g_MemTagStack->ours) {
            int size = _msize(p);
            g_MemTagStack->ours[g_MemTagStack->current] -= size;
        } else {
            g_UnclaimedBytes -= _msize(p);
        }
    }
    free(p);
}

void* DebugRealloc(void* p, unsigned int size, const char* file, int line)
{
    int oldSize = 0;
    if (p) {
        if (g_MemTagStack && g_MemTagStack->ours) {
            oldSize = _msize(p);
            g_MemTagStack->ours[g_MemTagStack->current] -= oldSize;
        } else {
            oldSize = _msize(p);
            g_UnclaimedBytes -= oldSize;
        }
        if (!size) {
            free(p);
            return NULL;
        }
    }
    void* moved = malloc(size);
    if (moved) {
        if (g_MemTagStack && g_MemTagStack->ours) {
            g_MemTagStack->ours[g_MemTagStack->current] += size;
        } else {
            g_UnclaimedBytes += size;
        }
        if (p) {
            if (oldSize >= (int)size) {
                oldSize = size;
            }
            DebugMemcpy(moved, p, oldSize, file, line);
            free(p);
        }
        return moved;
    }
    if (p) {
        if (g_MemTagStack && g_MemTagStack->ours) {
            g_MemTagStack->ours[g_MemTagStack->current] += oldSize;
        } else {
            g_UnclaimedBytes += oldSize;
        }
    }
    return p;
}

void* DebugCalloc(unsigned int count, unsigned int size, const char* file, int line)
{
    unsigned int bytes = count * size;
    void* block = calloc(count, size);
    if (block) {
        if (g_MemTagStack && g_MemTagStack->ours) {
            g_MemTagStack->ours[g_MemTagStack->current] += bytes;
        } else {
            g_UnclaimedBytes += bytes;
        }
    }
    return block;
}

// Counts before allocating, even when malloc fails.
void* operator new(unsigned int size, const char* file, int line)
{
    if (g_MemTagStack && g_MemTagStack->ours) {
        g_MemTagStack->ours[g_MemTagStack->current] += size;
    } else {
        g_UnclaimedBytes += size;
    }
    return malloc(size);
}

// Called only when the constructor after a file-and-line `new` throws.
void operator delete(void* p, const char* file, int line)
{
    if (p) {
        if (g_MemTagStack && g_MemTagStack->ours) {
            int size = _msize(p);
            g_MemTagStack->ours[g_MemTagStack->current] -= size;
        } else {
            g_UnclaimedBytes -= _msize(p);
        }
    }
    free(p);
}

// The plain delete, which the deleting destructors call.
void operator delete(void* p)
{
    if (p) {
        if (g_MemTagStack && g_MemTagStack->ours) {
            int size = _msize(p);
            g_MemTagStack->ours[g_MemTagStack->current] -= size;
        } else {
            g_UnclaimedBytes -= _msize(p);
        }
    }
    free(p);
}

void* DebugMemcpy(void* destination, const void* source, unsigned int size, const char* file, int line)
{
    return memcpy(destination, source, size);
}
