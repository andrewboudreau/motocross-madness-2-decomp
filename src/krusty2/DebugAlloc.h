// DebugAlloc.h
//
// The debug allocator: malloc, free, calloc, realloc and operator new told
// the caller's file and line, each charging the current allocation category.
#ifndef DEBUG_ALLOC_H
#define DEBUG_ALLOC_H

// Like malloc, with the caller's file and line; charges the current category.
void* DebugMalloc(unsigned int size, const char* file, int line);

// Like free, with the caller's file and line; every explicit free that
// names a file and line comes here.
void DebugFree(void* p, const char* file, int line);

// Like calloc, with the caller's file and line; charges the current category.
void* DebugCalloc(unsigned int count, unsigned int size, const char* file, int line);

// The operator new that takes the caller's file and line.
void* operator new(unsigned int size, const char* file, int line);

// The matching placement delete; only the compiler-generated unwind code
// of a file-and-line `new` whose constructor throws calls it.
void operator delete(void* p, const char* file, int line);

// Like realloc, with the caller's file and line.
void* DebugRealloc(void* p, unsigned int size, const char* file, int line);

#endif
