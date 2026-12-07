// DebugAlloc.h
//
// The debug allocator's entry points for the core headers: krusty2's
// DebugAlloc.h declares the same ones and DebugCalloc.
#ifndef DEBUG_ALLOC_H
#define DEBUG_ALLOC_H

// Like malloc, with the caller's file and line; the plain-array sibling of
// operator new.
void* DebugMalloc(unsigned int size, const char* file, int line);

// Like free, with the caller's file and line; every explicit free that
// names a file and line comes here.
void DebugFree(void* p, const char* file, int line);

// The operator new that takes the caller's file and line.
void* operator new(unsigned int size, const char* file, int line);

// The matching placement delete; only the compiler-generated unwind code
// of a file-and-line `new` whose constructor throws calls it.
void operator delete(void* p, const char* file, int line);

// Like realloc, with the caller's file and line.
void* DebugRealloc(void* p, unsigned int size, const char* file, int line);

#endif
