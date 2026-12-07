// Stands in for the Win32 SDK's GUID (basetyps.h); not original source.
#pragma once

// 16-byte GUID (Win32 GUID layout).
struct Guid {
    unsigned long data1;
    unsigned short data2;
    unsigned short data3;
    unsigned char data4[8];
};
