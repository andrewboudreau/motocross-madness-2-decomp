// DebugAlloc.h -- the retail debug allocator entry points (all cdecl).  One shared set of
// declarations; the addresses are the call targets (tier 1), the names are tier 3.
#ifndef DEBUG_ALLOC_H
#define DEBUG_ALLOC_H

// malloc(size, file, line) with category accounting; the plain-array sibling of
// operator new (same name as src/reconstructed/DebugAlloc.h).
void* DebugMalloc(unsigned int size, const char* file, int line);

// free(ptr, file, line) with category accounting; the target of every explicit
// (pointer, __FILE__, __LINE__) free.
void DebugFree(void* p, const char* file, int line);

// operator new(size, __FILE__, __LINE__).  The (size, file, line) push order
// is confirmed at 0x0043a344.
void* operator new(unsigned int size, const char* file, int line);

// The matching placement delete; only the compiler-generated unwind funclets
// of `new(__FILE__, __LINE__)` expressions call it.
void operator delete(void* p, const char* file, int line);

// realloc(ptr, size, __FILE__, __LINE__).
void* DebugRealloc(void* p, unsigned int size, const char* file, int line);

#endif
