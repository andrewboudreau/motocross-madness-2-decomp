// ExceptionHandler.h
//
// The crash reporter, after Bruce Dawson's published ExceptionHandler.cpp
// (Game Developer, 1999), whose function names it keeps.
#ifndef EXCEPTION_HANDLER_H
#define EXCEPTION_HANDLER_H

#include <windows.h>

// The __except filter of the program's thread wrappers; WinMain passes
// "main thread".
int __cdecl RecordExceptionInfo(PEXCEPTION_POINTERS data, const char* Message);

void hprintf(HANDLE LogFile, char* Format, ...);
void RecordModuleList(HANDLE LogFile);
void ShowModuleInfo(HANDLE LogFile, HINSTANCE ModuleHandle);
void PrintTime(char* output, FILETIME TimeToPrint);
void RecordSystemInformation(HANDLE LogFile);
const char* GetExceptionDescription(DWORD ExceptionCode);
char* GetFilePart(char* source);

#endif
