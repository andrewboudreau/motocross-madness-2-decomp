// Crash reporter, 0x0045ff80..0x00460acb (provisional file name, see
// ExceptionHandler.h). It sits between EventManager.cpp's vector set
// (ends 0x0045ff7b) and the FastMath table initializer 0x00460ad0. Every
// Win32 call binds to the KERNEL32/USER32/ADVAPI32 IAT; strrchr is LIBCMT's
// (0x00534a60).

#include <windows.h>
#include <string.h>

#include "ExceptionHandler.h"

#define ONEK        1024
#define SIXTYFOURK  (64 * ONEK)
#define ONEM        (ONEK * ONEK)
#define ONEG        (ONEK * ONEK * ONEK)

const int NumCodeBytes = 16;    // Number of code bytes to record.
const int MaxStackDump = 2048;  // Maximum number of DWORDS in stack dumps.
const int StackColumns = 8;     // Number of columns in stack dump.

// 0x0045ff80: the __except filter. Appends one report to errorlog.txt beside
// the executable and returns EXCEPTION_CONTINUE_SEARCH. The one-shot guard
// (0x0059af58) is a DWORD in retail, not the listing's bool.
int __cdecl RecordExceptionInfo(PEXCEPTION_POINTERS data, const char* Message)
{
    static int BeenHere;
    if (BeenHere)   // Going recursive: this routine itself crashed.
        return EXCEPTION_CONTINUE_SEARCH;
    BeenHere = 1;

    char ModuleName[MAX_PATH];
    char FileName[MAX_PATH] = "Unknown";
    if (GetModuleFileName(0, ModuleName, sizeof(ModuleName)) <= 0)
        ModuleName[0] = 0;
    char* FilePart = GetFilePart(ModuleName);

    // The executable's name without its extension names the program; the
    // log replaces the executable's file name in the same directory.
    lstrcpy(FileName, FilePart);
    char* lastperiod = strrchr(FileName, '.');
    if (lastperiod)
        lastperiod[0] = 0;
    lstrcpy(FilePart, "errorlog.txt");
    HANDLE LogFile = CreateFile(ModuleName, GENERIC_WRITE, 0, 0, OPEN_ALWAYS,
                                FILE_ATTRIBUTE_NORMAL | FILE_FLAG_WRITE_THROUGH, 0);
    if (LogFile == INVALID_HANDLE_VALUE) {
        OutputDebugString("Error creating exception report");
        return EXCEPTION_CONTINUE_SEARCH;
    }

    // Append, separated from any previous report.
    SetFilePointer(LogFile, 0, 0, FILE_END);
    hprintf(LogFile, "\r\n\r\n\r\n\r\n");
    PEXCEPTION_RECORD Exception = data->ExceptionRecord;
    PCONTEXT Context = data->ContextRecord;

    // The allocation base of the faulting address is its module handle.
    char CrashModulePathName[MAX_PATH];
    char* CrashModuleFileName = "Unknown";
    MEMORY_BASIC_INFORMATION MemInfo;
    if (VirtualQuery((void*)Context->Eip, &MemInfo, sizeof(MemInfo)) &&
        GetModuleFileName((HINSTANCE)MemInfo.AllocationBase,
                          CrashModulePathName, sizeof(CrashModulePathName)) > 0)
        CrashModuleFileName = GetFilePart(CrashModulePathName);

    // The Win95 error window's format.
    hprintf(LogFile, "%s caused %s in module %s at %04x:%08x.\r\n",
            FileName, GetExceptionDescription(Exception->ExceptionCode),
            CrashModuleFileName, Context->SegCs, Context->Eip);
    hprintf(LogFile, "Exception handler called in %s.\r\n", Message);

    RecordSystemInformation(LogFile);
    if (Exception->ExceptionCode == STATUS_ACCESS_VIOLATION &&
        Exception->NumberParameters >= 2) {
        char DebugMessage[1000];
        const char* readwrite = "Read from";
        if (Exception->ExceptionInformation[0])
            readwrite = "Write to";
        wsprintf(DebugMessage, "%s location %08x caused an access violation.\r\n",
                 readwrite, Exception->ExceptionInformation[1]);
        hprintf(LogFile, "%s", DebugMessage);
    }

    hprintf(LogFile, "\r\n");
    hprintf(LogFile, "Registers:\r\n");
    hprintf(LogFile, "EAX=%08x CS=%04x EIP=%08x EFLGS=%08x\r\n",
            Context->Eax, Context->SegCs, Context->Eip, Context->EFlags);
    hprintf(LogFile, "EBX=%08x SS=%04x ESP=%08x EBP=%08x\r\n",
            Context->Ebx, Context->SegSs, Context->Esp, Context->Ebp);
    hprintf(LogFile, "ECX=%08x DS=%04x ESI=%08x FS=%04x\r\n",
            Context->Ecx, Context->SegDs, Context->Esi, Context->SegFs);
    hprintf(LogFile, "EDX=%08x ES=%04x EDI=%08x GS=%04x\r\n",
            Context->Edx, Context->SegEs, Context->Edi, Context->SegGs);
    hprintf(LogFile, "Bytes at CS:EIP:\r\n");

    // The instruction pointer may itself be bad: every byte read has its own
    // handler, which prints "??".
    unsigned char* code = (unsigned char*)Context->Eip;
    for (int codebyte = 0; codebyte < NumCodeBytes; codebyte++) {
        __try {
            hprintf(LogFile, "%02x ", code[codebyte]);
        } __except (EXCEPTION_EXECUTE_HANDLER) {
            hprintf(LogFile, "?? ");
        }
    }

    hprintf(LogFile, "\r\n"
                     "Stack dump:\r\n");
    __try {
        // Esp is the bottom of the used stack; the thread information block
        // holds its top (highest address).
        DWORD* pStack = (DWORD*)Context->Esp;
        DWORD* pStackTop;
        // Retail 0x004602ef. VC6 has no FS-segment intrinsic, so this is the
        // one inline assembly block in the unit.
        __asm {
            mov eax, fs:[4]
            mov pStackTop, eax
        }
        if (pStackTop > pStack + MaxStackDump)
            pStackTop = pStack + MaxStackDump;
        int Count = 0;
        // Buffered, so a crash does not cost one WriteFile per word.
        char buffer[1000] = "";
        const int safetyzone = 50;
        char* nearend = buffer + sizeof(buffer) - safetyzone;
        char* output = buffer;
        while (pStack + 1 <= pStackTop) {
            if ((Count % StackColumns) == 0)
                output += wsprintf(output, "%08x: ", pStack);
            char* Suffix = " ";
            if ((++Count % StackColumns) == 0 || pStack + 2 > pStackTop)
                Suffix = "\r\n";
            output += wsprintf(output, "%08x%s", *pStack, Suffix);
            pStack++;
            if (output > nearend) {
                hprintf(LogFile, "%s", buffer);
                buffer[0] = 0;
                output = buffer;
            }
        }
        hprintf(LogFile, "%s", buffer);
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        hprintf(LogFile, "Exception encountered during stack dump.\r\n");
    }

    RecordModuleList(LogFile);

    CloseHandle(LogFile);
    return EXCEPTION_CONTINUE_SEARCH;
}

// 0x00460490: printf to the log handle through wvsprintf and WriteFile, so
// the reporter never touches the C runtime's stdio.
void hprintf(HANDLE LogFile, char* Format, ...)
{
    char buffer[2000];

    va_list arglist;
    va_start(arglist, Format);
    wvsprintf(buffer, Format, arglist);
    va_end(arglist);

    DWORD NumBytes;
    WriteFile(LogFile, buffer, lstrlen(buffer), &NumBytes, 0);
}

// 0x004604e0: walks the address space with VirtualQuery and reports every
// new committed allocation base as a module.
void RecordModuleList(HANDLE LogFile)
{
    hprintf(LogFile, "\r\n"
                     "\tModule list: names, addresses, sizes, time stamps "
                     "and file times:\r\n");
    SYSTEM_INFO SystemInfo;
    GetSystemInfo(&SystemInfo);
    const size_t PageSize = SystemInfo.dwPageSize;
    const size_t NumPages = 4 * size_t(ONEG / PageSize);
    size_t pageNum = 0;
    void* LastAllocationBase = 0;
    while (pageNum < NumPages) {
        MEMORY_BASIC_INFORMATION MemInfo;
        if (VirtualQuery((void*)(pageNum * PageSize), &MemInfo, sizeof(MemInfo))) {
            if (MemInfo.RegionSize > 0) {
                pageNum += MemInfo.RegionSize / PageSize;
                if (MemInfo.State == MEM_COMMIT && MemInfo.AllocationBase > LastAllocationBase) {
                    LastAllocationBase = MemInfo.AllocationBase;
                    ShowModuleInfo(LogFile, (HINSTANCE)LastAllocationBase);
                }
            } else
                pageNum += SIXTYFOURK / PageSize;
        } else
            pageNum += SIXTYFOURK / PageSize;
    }
}

// 0x00460580: one line per code module (path, base, file size, link time
// stamp, file date). Bad module headers fault inside the __try.
void ShowModuleInfo(HANDLE LogFile, HINSTANCE ModuleHandle)
{
    char ModName[MAX_PATH];
    __try {
        if (GetModuleFileName(ModuleHandle, ModName, sizeof(ModName)) > 0) {
            IMAGE_DOS_HEADER* DosHeader = (IMAGE_DOS_HEADER*)ModuleHandle;
            if (IMAGE_DOS_SIGNATURE != DosHeader->e_magic)
                return;
            IMAGE_NT_HEADERS* NTHeader = (IMAGE_NT_HEADERS*)((char*)DosHeader + DosHeader->e_lfanew);
            if (IMAGE_NT_SIGNATURE != NTHeader->Signature)
                return;
            HANDLE ModuleFile = CreateFile(ModName, GENERIC_READ, FILE_SHARE_READ, 0,
                                           OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, 0);
            char TimeBuffer[100] = "";
            DWORD FileSize = 0;
            if (ModuleFile != INVALID_HANDLE_VALUE) {
                FileSize = GetFileSize(ModuleFile, 0);
                FILETIME LastWriteTime;
                if (GetFileTime(ModuleFile, 0, 0, &LastWriteTime)) {
                    wsprintf(TimeBuffer, " - file date is ");
                    PrintTime(TimeBuffer + lstrlen(TimeBuffer), LastWriteTime);
                }
                CloseHandle(ModuleFile);
            }
            hprintf(LogFile, "%s, loaded at 0x%08x - %d bytes - %08x%s\r\n",
                    ModName, ModuleHandle, FileSize,
                    NTHeader->FileHeader.TimeDateStamp, TimeBuffer);
        }
    } __except (EXCEPTION_EXECUTE_HANDLER) {
    }
}

// 0x00460700: "m/d/yyyy hh:mm:ss" in local time, or an empty string.
void PrintTime(char* output, FILETIME TimeToPrint)
{
    WORD Date, Time;
    if (FileTimeToLocalFileTime(&TimeToPrint, &TimeToPrint) &&
        FileTimeToDosDateTime(&TimeToPrint, &Date, &Time)) {
        wsprintf(output, "%d/%d/%d %02d:%02d:%02d",
                 (Date / 32) & 15, Date & 31, (Date / 512) + 1980,
                 (Time / 2048), (Time / 32) & 63, (Time & 31) * 2);
    } else
        output[0] = 0;
}

// 0x004607a0: time, executable, user, processor count/type and memory.
void RecordSystemInformation(HANDLE LogFile)
{
    FILETIME CurrentTime;
    GetSystemTimeAsFileTime(&CurrentTime);
    char TimeBuffer[100];
    PrintTime(TimeBuffer, CurrentTime);
    hprintf(LogFile, "Error occurred at %s.\r\n", TimeBuffer);
    char ModuleName[MAX_PATH];
    if (GetModuleFileName(0, ModuleName, sizeof(ModuleName)) <= 0)
        lstrcpy(ModuleName, "Unknown");
    char UserName[200];
    DWORD UserNameSize = sizeof(UserName);
    if (!GetUserName(UserName, &UserNameSize))
        lstrcpy(UserName, "Unknown");
    hprintf(LogFile, "%s, run by %s.\r\n", ModuleName, UserName);

    SYSTEM_INFO SystemInfo;
    GetSystemInfo(&SystemInfo);
    hprintf(LogFile, "%d processor(s), type %d.\r\n",
            SystemInfo.dwNumberOfProcessors, SystemInfo.dwProcessorType);

    MEMORYSTATUS MemInfo;
    MemInfo.dwLength = sizeof(MemInfo);
    GlobalMemoryStatus(&MemInfo);
    hprintf(LogFile, "%d MBytes physical memory.\r\n", (MemInfo.dwTotalPhys + ONEM - 1) / ONEM);
}

// 0x004608c0: the exception code's name, from a table built on the stack.
const char* GetExceptionDescription(DWORD ExceptionCode)
{
    struct ExceptionNames {
        DWORD ExceptionCode;
        char* ExceptionName;
    };

    ExceptionNames ExceptionMap[] = {
        {0x40010005, "a Control-C"},
        {0x40010008, "a Control-Break"},
        {0x80000002, "a Datatype Misalignment"},
        {0x80000003, "a Breakpoint"},
        {0xc0000005, "an Access Violation"},
        {0xc0000006, "an In Page Error"},
        {0xc0000017, "a No Memory"},
        {0xc000001d, "an Illegal Instruction"},
        {0xc0000025, "a Noncontinuable Exception"},
        {0xc0000026, "an Invalid Disposition"},
        {0xc000008c, "a Array Bounds Exceeded"},
        {0xc000008d, "a Float Denormal Operand"},
        {0xc000008e, "a Float Divide by Zero"},
        {0xc000008f, "a Float Inexact Result"},
        {0xc0000090, "a Float Invalid Operation"},
        {0xc0000091, "a Float Overflow"},
        {0xc0000092, "a Float Stack Check"},
        {0xc0000093, "a Float Underflow"},
        {0xc0000094, "an Integer Divide by Zero"},
        {0xc0000095, "an Integer Overflow"},
        {0xc0000096, "a Privileged Instruction"},
        {0xc00000fd, "a Stack Overflow"},
        {0xc0000142, "a DLL Initialization Failed"},
        {0xe06d7363, "a Microsoft C++ Exception"},
    };

    for (int i = 0; i < sizeof(ExceptionMap) / sizeof(ExceptionMap[0]); i++)
        if (ExceptionCode == ExceptionMap[i].ExceptionCode)
            return ExceptionMap[i].ExceptionName;

    return "Unknown exception type";
}

// 0x00460ab0: the file name part of a path.
char* GetFilePart(char* source)
{
    char* result = strrchr(source, '\\');
    if (result)
        result++;
    else
        result = source;
    return result;
}
