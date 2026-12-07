// FilePrintf.h
//
// Formatted output to a file, for the eco system's vegetation text file and
// the texture caches' debug report. FileStream.cpp defines it.
#ifndef FILE_PRINTF_H
#define FILE_PRINTF_H

#include <stdio.h>

// cdecl varargs; returns the CRT vfprintf result.
int FilePrintf(FILE* file, const char* format, ...);

#endif
