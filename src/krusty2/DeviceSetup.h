// DeviceSetup.h
//
// What the control layout uses besides ControlSetup itself, which
// TrackGame.h declares: the DirectX version probe, the control-file
// readers and writer, and the key names.
#ifndef DEVICE_SETUP_H
#define DEVICE_SETUP_H

// The DirectX SDK's GetDXVersion sample with a "Blade.dll" probe
// (DirectXVersion.cpp); the start-up code calls it.
void GetDXVersion(unsigned long* dxVersion, unsigned long* dxPlatform, unsigned long* blade);

// Control-file helpers: each joins the current directory and `file`
// ("%s\\%s") and calls GetPrivateProfileString, GetPrivateProfileInt or
// WritePrivateProfileString.
void ReadIniString(const char* section, const char* key, const char* defaultValue,
                           char* buffer, int size, const char* file);
int ReadIniInt(const char* section, const char* key, int defaultValue,
                          const char* file);
void WriteIniString(const char* section, const char* key, const char* value,
                           const char* file);

// "<resource 0x1406> <GetKeyNameText>" for DirectInput scan code
// `code`; "Unknown" and 0 when Windows has no name for it.
int FormatKeyName(int code, char* text);
// `code` translated through the NEC PC-98 table when that
// keyboard is in use on Windows 9x.
int TranslatePc98ScanCode(int code);
// Detects the keyboard layout and the platform once.
void DetectKeyboardLayout();
// Whether Windows is NT.
int IsWindowsNTPlatform();
// Japanese keyboard subtype (0x62, 0x65, 0x6a; 0 otherwise).
int GetJapaneseKeyboardSubtype();
// `value`, or 0 with the NEC PC-98 keyboard on Windows 9x.
int ValueUnlessPc98(int code, int value);

#endif
