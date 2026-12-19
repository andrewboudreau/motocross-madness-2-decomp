# TaskSwitch.cpp: the task-switch hook

`src/krusty2/TaskSwitch.cpp` holds the four functions of
`0x005053b0..0x0050547b`, all strict exact. No source string attributes
the unit, so its file name is descriptive. It sits between SurfaceMap
(`0x005051ed`) and Terrain.cpp's static initializers (`0x00505480`);
whether it is the top of Terrain.cpp is open
([UNITS.md](UNITS.md#unattributed-text-gap-map-and-attribution)). KrustyUI's shutdown step calls the
cdecl `SetTaskSwitchAllowed` (`0x005053b0`) with 0
([KRUSTYUI.md](KRUSTYUI.md)).

## Functions

### TaskSwitchHookProc

`0x005053d0`, the WH_KEYBOARD hook procedure. While task switching is not
allowed it swallows VK_TAB and VK_ESCAPE pressed with Alt (KF_ALTDOWN in
the high word of lParam). Retail shifts the signed LPARAM (`sar`) and
tests the 32-bit result, which is the WORD cast of the signed shift: the
SDK HIWORD macro casts to DWORD first and would shift unsigned, and the
plain `(lParam >> 16) & KF_ALTDOWN` folds into one test against
0x20000000.

Retail emits it between SetTaskSwitchAllowed and InstallTaskSwitchHook, so
it is not static: VC6 would emit a static one after its caller
InstallTaskSwitchHook ([UNITS.md](UNITS.md#rules)).
TaskSwitch.cpp tags it `//! codegen`.
