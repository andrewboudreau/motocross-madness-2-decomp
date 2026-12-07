#pragma once

// Retail debug allocator entry points (all cdecl). Call targets and argument
// order are decoded from retail call sites; the names are provisional. The
// file/line arguments are the original __FILE__/__LINE__ values, so callers
// pass the retail line number literally. See docs/ALLOCATION.md.

// malloc(size, file, line) with category accounting.
void* DebugMalloc(unsigned int size, const char* file, int line);

// free(ptr, file, line) with category accounting; the target of
// every explicit (pointer, __FILE__, __LINE__) free.
void DebugFree(void* p, const char* file, int line);

// calloc(count, size, file, line) with category accounting.
void* DebugCalloc(unsigned int count, unsigned int size, const char* file, int line);

// Operator new(size, __FILE__, __LINE__).
void* operator new(unsigned int size, const char* file, int line);

// The matching placement delete; only the compiler-generated
// unwind funclets of `new(__FILE__, __LINE__)` expressions call it.
void operator delete(void* p, const char* file, int line);

// realloc(ptr, size, __FILE__, __LINE__).
void* DebugRealloc(void* p, unsigned int size, const char* file, int line);
