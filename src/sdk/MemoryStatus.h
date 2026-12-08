// Stands in for the Win32 SDK's MEMORYSTATUS (winbase.h); not original source.
//
// MemoryStatus.h -- KERNEL32's memory report, for the units that declare
// their Win32 imports themselves (GlobalMemoryStatus among them) rather than
// include <windows.h>.
#ifndef MEMORY_STATUS_H
#define MEMORY_STATUS_H

// MEMORYSTATUS.
struct MemoryStatus {
    unsigned long length;
    unsigned long memoryLoad;
    unsigned long totalPhys;
    unsigned long availPhys;
    unsigned long totalPageFile;
    unsigned long availPageFile;
    unsigned long totalVirtual;
    unsigned long availVirtual;
};

#endif
