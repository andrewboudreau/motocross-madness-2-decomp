# Runtime

New code (not matching source) that lets the retail demo executable run on
current Windows and, later, hosts reconstructed functions and a replacement
renderer. Nothing here is built from or contains game code or data; the user
supplies the game directory.

```bash
python runtime/build.py                         # VC6 build -> work/runtime/*.dll
python runtime/build.py --stage work/run/demo   # copy the demo once, install the DLLs
work/run/demo/mcm2.exe
```

`--stage` copies `$MCM2_EXE`'s directory (default `work/game/MCM2demov2`) and
never modifies the source directory. The build uses `$VC6_ROOT` or
`work/vc6sp3-disc`; any VC6 install works, since these modules are not matched.
Close the game before rebuilding: Windows keeps the installed `d3drm.dll`
locked while it runs.

Status (Windows 11 26200, 3840x2160 desktop): the demo boots, shows the
title, profile and menu screens, and plays Voodoo Basin and the Donner Pass
stunt quarry at 60 frames a second with keyboard and mouse. It renders with
hardware Direct3D 7 (tested on an RTX 4080) or, if the game's hardware test
disabled that, with its own `blade.dll` software rasterizer. Our code only
emulates the 16-bit full-screen display around the game's renderer.

| Variable | Effect |
|---|---|
| `MCM2_FPS` | Frame limit for the emulated Flip (default 60, `0` for none). |
| `MCM2_NATIVE_FULLSCREEN=1` | Turns the display emulation off (does not work on current Windows; for comparison). |
| `MCM2_FORCE_RUNTIME=1` | Turns the hooks on for an executable that is neither the demo build nor a source build with its own `mcm2.map` beside it. |
| `MCM2_AUTORACE=1`, `MCM2_AUTORACE_EXIT` | Fast race start from `autorace.bin` (below). |
| `MCM2_FIXED_CLOCK=<ms>` | Repeatable game clock, advancing that many milliseconds per frame (below). |
| `MCM2_STATE_LOG=1` | Per-frame racer state to `statelog.txt` (below). |

Two more aids need no variable. An `inject.txt` in the working directory, one
`dx dy buttons calls` step per line (bit 0 of `buttons` is the left button,
`calls` counts GetDeviceState calls, about two a frame), feeds the DirectInput
mouse for unattended runs; `vtrace.c` reads it once, then deletes it. When a session lists fewer than four
32-bit display modes (a remote desktop, no monitor), the emulated full screen
adds 640x480, 800x600, 1024x768 and 1280x960, so the game still finds
640x480.

## Modules

| DLL | Why it exists | Behaviour |
|---|---|---|
| `d3drm.dll` | Retail imports `D3DRMVectorRotate` (hint 17, FollowCamera's only d3drm call). Windows Vista and later ship no `d3drm.dll`, so the stock demo does not start. | Implements the rotation (unit-length result, axis not modified). Checks the executable's SHA-256 against the target build, or accepts a source build whose `mcm2.map` beside it carries the executable's link timestamp; otherwise its hooks stay off. Writes `mcm2_runtime.log` next to the exe. Records a portable install (below). Patches the exe's imports before `WinMain` (`trace.c`) and emulates the display (`present.c`, `vtrace.c`). |
| `dplayx.dll` | Retail imports `DirectPlayLobbyCreateA` (ordinal 4). On Windows 10/11 the system `dplayx.dll` blocks the loader on the "Windows Features: DirectPlay" prompt (`Fondue.exe`). | Returns `DPERR_UNAVAILABLE`. Only `ConnectUsingLobby` calls it and it handles failure, so lobby-launched multiplayer is off. |

## Start-up requirements (Windows 11)

1. `d3drm.dll` missing: process fails to load. Fixed by the module above.
2. DirectPlay feature prompt: loader waits on `Fondue.exe`. Fixed by the stub.
3. "Installation error. Please reinstall" (string 0x13b3):
   `TrackGameMode::FindDataDirectory` (0x00523c90) reads `InstallType` and
   `HardDriveRootPath` from
   `HKLM\Software\Microsoft\Microsoft Games\Motocross Madness 2 Trial`.
   `InstallType` `Full` also skips the CD check (`FindCdDirectory`).
   `d3drm.dll` writes both (path without trailing backslash) only when
   `HardDriveRootPath` is absent. Unelevated, Windows virtualizes the write to
   `HKCU\Software\Classes\VirtualStore\MACHINE\SOFTWARE\WOW6432Node\...`
   because the exe has no manifest.
   The debug overlay's `TestKey` (`docs/GAME.md`) is read from
   `HKLM\SOFTWARE\Rainbow Studios\`. When it was added by hand to the
   VirtualStore copy of that key, virtualized HKLM still returns
   `ERROR_FILE_NOT_FOUND`. `trace.c` then opens the VirtualStore key directly:
   ```
   reg add "HKCU\Software\Classes\VirtualStore\MACHINE\SOFTWARE\WOW6432Node\Rainbow Studios" /v TestKey /t REG_DWORD /d 1 /f
   ```
   (From Git Bash, prefix `MSYS_NO_PATHCONV=1`.) Hold the grave key and
   press D in game.
4. The trial EULA dialog (`EBUEula.dll`) appears next; the user accepts it.
5. A hardware-test message box follows; OK continues.

## Display emulation

The game asks for exclusive full screen at 640x480x16. Current Windows only
offers 16-bit modes through the DWM8And16BitMitigation shim, under which the
flip chain is lost right after creation and never restored
(`DDERR_SURFACELOST`, then `DDERR_IMPLICITLYCREATED` from Restore on the
implicit back buffer). Setting the `16BITCOLOR` compatibility layer leads to
the same state. Instead, the game's DirectDraw object (from
`blade.dll!DirectDrawCreateEx`, which wraps the system ddraw) stays windowed
on the 32-bit desktop:

- `SetCooperativeLevel(EXCLUSIVE|FULLSCREEN)` becomes `NORMAL`, and the game
  window (which the game sizes to 22x56 for exclusive mode) becomes a
  borderless popup covering the primary monitor.
- `SetDisplayMode`/`GetDisplayMode` record and report the mode;
  `EnumDisplayModes` reports a 16-bit twin of each 32-bit mode.
- Surfaces created without a pixel format get RGB 565. On a 32-bit desktop
  ddraw rejects 16-bit system-memory surfaces that name no surface type (the
  game's `3DDEVICE|SYSTEMMEMORY` render target and its 2D images) with
  `DDERR_INVALIDPIXELFORMAT`; adding `DDSCAPS_OFFSCREENPLAIN` makes them
  valid, and blade's `CreateDevice` then succeeds.
- The primary is an `EmulatedPrimary`, a small `IDirectDrawSurface7` over two
  RGB 565 surfaces: a system-memory front buffer and a back buffer in video
  memory for hardware Direct3D (see below), system memory for Blade. Flip waits for the next frame slot
  (`MCM2_FPS`), then draws the back buffer into the window with
  `StretchDIBits`, aspect-correct with black bars.
- No mode wider or taller than 2048 is listed. Both of the game's devices
  refuse a larger render target: on Windows 11, `CreateDevice` for the HAL
  device and for `blade.dll`'s fails with `DDERR_INVALIDOBJECT` (0x88760082)
  on 2049x480 or 640x2049 and succeeds up to 2048x2048 (an offline probe of
  the game's surface sequence in a normal-level DirectDraw, 2026-12-18). The
  failure made `PCRenderTarget::InitializeRenderTarget` (0x4c4f80) delete
  itself, and the race start after picking 2560x1440 or 3840x2160 in Options
  then crashed in `UIDialog::ReadDialogResource` on the null render target
  (#36). The log line for `EnumDisplayModes` counts the modes left out.
  Leaving modes out changes the mode count, so the game profiles the card
  again once at the next start.
- Releasing the emulated primary releases its back buffer as often as it was
  handed out by `GetAttachedSurface`, so the back buffer and the Z-buffer the
  game attached to it go with the chain, as with real DirectDraw. They used to
  leak at every mode switch. The log line reports the back buffer's
  remaining references (0 unless a device still holds it).
- `AddAttachedSurface` of a second Z-buffer to a surface that has one detaches
  the old one first; ddraw would answer `DDERR_CANNOTATTACHSURFACE`. That
  happens when the profile's saved mode index is past the end of a shorter
  mode list: `SetFullscreenDisplayMode` (0x4ca900) then returns before
  releasing the old chain, and the new render target is built on the old back
  buffer. The game then stays in its current mode instead of losing the
  render target.

`apphelp.dll` redirects the system IDirectDraw7 vtable slots 6, 12, 20 and 21
before our hooks see them, so patching blade's inner ddraw object has no
effect (the log says "already redirected"); all emulation happens on blade's
outer object. The system shim database entry for MCM2 (matched on `MCM2.ICD`,
`MCM2.EXE`, `RIDERS\RIDER01.TGA`) applies only IgnoreAltTab and a
VirtualRegistry INDEO5 fix.

## Hardware Direct3D

`PCGame::StartUp` (0x4bfc50, `src/krusty2/PCGame.cpp`) reads the
`Renderer` setting (default `HAL`, hardware Direct3D 7); the display chooser
(0x4ccd60) falls back to the Blade device when the card's profile under
`DriverInfo\{driver GUID}` says `DisabledHardware = 1`. Two things kept the
hardware path from working on a current card:

- Video memory sizes are signed ints. `CreateModeSurfaces` (0x4ca520) fails
  when the flip chain does not fit in "video memory - 2 * mode size", and 2 GB
  or more reads as negative, so the game quit right after `SetDisplayMode`.
  `GetAvailableVidMem` and `GetCaps` now report at most 256 MB.
- The emulated primary's back buffer was in system memory, which a HAL device
  cannot render to. For a 3D flip chain requested in video memory it is now
  an RGB 565 video-memory surface; `CreateDevice(IID_IDirect3DHALDevice)`
  succeeds on it and Present reads it back.

With both fixes a fresh profile (no `DriverInfo` key) passes the game's
hardware test on an RTX 4080: every entry gets `DisabledHardware = 0` and
`TotalVideoMemory = 268435456`, and the game creates the HAL device.
Profiles written before these fixes may still hold `DisabledHardware = 1` and
a `TotalVideoMemory` of 2 GB or more; set them to 0 and 268435456 (or delete
`DriverInfo` so the game profiles the card again). With hardware rendering a
race uses about 22% of one core, against about 50% with Blade.

## Timing and input

- The game's clock (0x4bfa80) wraps every `timeGetTime` in
  `timeBeginPeriod(1)`/`timeEndPeriod(1)`. On current Windows each pair calls
  `NtSetTimerResolution`, which took about 94% of the process's time. The
  import hooks raise the resolution once and ignore the rest.
- Without vertical-blank waits the emulated Flip ran at about 1,200 frames a
  second. With the 60 Hz limit the menus use about 13% of one core and a race
  about 50%; the race clock still keeps wall time.
- Keyboard and mouse are DirectInput devices (mouse: exclusive|foreground,
  relative axes, cursor drawn by the game). PCKeyboardDevice slot 2
  (0x4c4460) releases the keyboard for the whole session when its first
  `Acquire` fails. That happens with `DIERR_OTHERAPPHASPRIO` when the window
  is not in the foreground at start-up. `vtrace.c` reports that first failure
  as `DI_NOEFFECT`, and the keyboard is acquired when the window gets focus
  (`WM_SETFOCUS`, `PCControlInterface::SetDevicesAcquired` 0x4bf490).
  `GetCursorPos` is only a fallback when no input axes exist; its hook maps
  the point into the 640x480 image anyway.
- The trial allows Voodoo Basin (Nationals) and the Donner Pass Stunt
  Quarry, in Practice mode; other tracks report "Track unavailable in Trial
  Version".

## Plan

1. M0 boot: done.
2. M1 hooks: `jmp` patches from `d3drm.dll`, first hand-written, then VC6
   objects from `src/` linked against retail addresses from `*.bindings.json`.
3. M2 trace: done for DirectDraw, surfaces and DirectInput (`vtrace.c`).
4. M3/M4: DirectX 7 subset on OpenGL behind `blade.dll!DirectDrawCreateEx`,
   2D (CPU surfaces, GDI through DIB sections) then 3D, replacing the
   software rasterizer.
5. M5: windowed mode, resolution choice, movies.

## Fast race start (`MCM2_AUTORACE`)

Set `MCM2_AUTORACE=1` to skip the
menus. `Present()` runs on the game thread and calls the runtime's
`PortedAutoRaceTick` (`runtime/d3drm/replay.c`) once per frame, on retail and on a
source build alike:

- The first time a race loads through the normal menus, the race settings are saved to
  `autorace.bin` in the game directory.
- Later launches wait about two seconds at the main menu, restore `autorace.bin`, and call
  `LeaveMenusForRace()`, so the saved event loads directly. Delete `autorace.bin` to pick a
  new event.
- Menu changes are logged to `autorace.log`. Add `MCM2_AUTO_EULA=1` to replace the EULA dialog with the runtime's stand-in; this is the
  developer's own opt-in for test runs, and without it the EULA must be accepted by hand.

Without `MCM2_AUTORACE` nothing is called. Run loop: build with `tools/build_game.py`, copy
`mcm2.exe` and `mcm2.map` next to the staged game, run, then read `mcm2_runtime.log`,
`errorlog.txt` (map the EIP through `mcm2.map`) and `frames/*.bmp`.

`MCM2_AUTORACE_EXIT=<seconds>` also leaves the race for the main menu after that many
seconds (`EventManager::LeaveRaceForMenu(kMenuMain)`), to exercise the return-to-menu path.

Neither build has an `AutoRaceTick` of its own: the game sources hold retail code only,
and the source build's former bring-up hook was removed on 2026-12-07. The port reaches
the game through `GameSymbol` (retail's addresses from a table, a source build's from its
`mcm2.map`), so both builds are driven by identical code. `autorace.bin` holds the
0x1ec-byte race settings at `TrackGame+0x2d70`.

## Repeatable runs and the state log

For comparing retail with a source build frame by frame (`docs/BUILDING.md#from-the-source-build-to-a-running-race`,
items 10 and 11):

- `MCM2_FIXED_CLOCK=<ms>` makes `timeGetTime` a virtual clock. Every game timer goes
  through the game's millisecond clock (0x4bfa80, the only `timeGetTime` call), and
  every `srand` is seeded from it.
  - Each presented frame moves the clock to start + frame Ã— ms.
  - Every 256th call from the game thread within a frame adds 1 ms, so loops that wait
    on the clock still end.
  - Calls from other threads read the clock without moving it.
  - Wall-clock pacing (`MCM2_FPS`) is unaffected.
- `MCM2_STATE_LOG=1` writes `statelog.txt` beside the executable, one line per presented
  frame: frame, clock, menu, the race clock, then each racer, local first.
  - Per racer: position, velocity, speed, laps, gates, place and total time.
  - Floats are logged as raw bits.
  - Each line is flushed, so a crash keeps every frame before it.
- `python tools/compare_state_logs.py A B` lines the logs up at their first race frame
  and reports the first differing field, with floats decoded.
- Addresses: a source build's come from its `mcm2.map`; retail's come from a table that
  `tests/test_runtime_replay.py` checks against the bindings. That test also checks every
  layout offset with VC6 `offsetof` over the reconstructed headers.
