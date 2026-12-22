/* Shared declarations of the d3drm.dll runtime module. */
#ifndef MCM2_RUNTIME_H
#define MCM2_RUNTIME_H

/* Return address of a __stdcall function, read just below its first argument. */
#define CALLER_OF(firstArgument) (((DWORD*)&(firstArgument))[-1])

void LogLine(const char* format, ...);
void InstallStartupTrace(void);
void TraceDirectDrawObject(void* object);
void TraceInnerDirectDrawObject(void* object);
void TraceDirectInputObject(void* object);
void InstallSampler(void);
int IsRetailDemo(void);

/* replay.c: repeatable runs (fixed clock, retail autorace, state log). */
void SetGameThread(void);
int FixedClockEnabled(void);
DWORD FixedClockNow(void);
void FixedClockFrame(void);
DWORD FixedClockFrames(void);
DWORD FixedClockTime(void);
DWORD GameSymbol(const char* decoratedName);
void PortedAutoRaceTick(void);
void LogFrameState(void);
int ScriptedKeysEnabled(void);
DWORD ScriptedKeyEvents(DWORD size, BYTE* data, DWORD room);
void CountRaceFrame(void);
void DescribeGameState(char* out, int size);

/* watch.c: memory watch, poke and data breakpoints (MCM2_WATCH, MCM2_POKE). */
void WatchFrame(void);
void WatchShutdown(void);

/* present.c: emulated 16-bit full screen. */
int EmulatesFullscreen(void);
DWORD EmulatedCooperativeLevel(HWND window, DWORD flags);
void SetEmulatedDisplayMode(DWORD width, DWORD height, DWORD depth);
void GetEmulatedDisplayMode(DWORD* desc);
void InjectDisplayFormat(DWORD* desc);
void NameSurfaceType(DWORD* desc);
int ModeFitsDevice(DWORD width, DWORD height);
int EmulatedModeCount(void);
void GetEmulatedMode(int index, const DWORD* system, DWORD* desc);
int EmulatedModeIndex(DWORD width, DWORD height, DWORD depth);
HRESULT AttachSurface(void* surface, void* attached,
                      HRESULT(__stdcall* attach)(void*, void*));
void* RealSurface(void* surface);
void* CurrentEmulatedPrimary(void);
void MapCursorToGame(POINT* point);
LONG PresentedFrames(void);
HRESULT CreateEmulatedPrimary(void* directDraw, const DWORD* desc, void** out,
                              HRESULT(__stdcall* create)(void*, void*, void**, void*));

#endif
