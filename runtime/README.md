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
| `MCM2_KEYS=<file>` | Scripted keys: lines of `<race frame> <scancode hex> <1 or 0>`, replacing the keyboard, for repeatable riding. |
| `MCM2_STATE_LOG=1` | Per-frame racer state to `statelog.txt` (below). |
| `MCM2_WATCH=<file>` | Watch list: logs value changes of globals and pointer chains to `watchlog.txt`; entries marked `break` get hardware breakpoints (below). |
| `MCM2_POKE=<file>` | With `MCM2_WATCH`: writes watched values at a frame or on a function key (below). |
| `MCM2_SAMPLE=<seconds>` | Profiles the main thread after that many seconds (`sampler.c`). |

Two more aids need no variable. An `inject.txt` in the working directory, one
`dx dy buttons calls` step per line (bit 0 of `buttons` is the left button,
`calls` counts GetDeviceState calls, about two a frame), feeds the DirectInput
mouse for unattended runs; `vtrace.c` reads it once, then deletes it.

The runtime log always records what the mouse delivered: a `mouse:` line every
five seconds of polling (polls, failed polls, distance in each direction,
presses, and whether the game has the foreground), and every Acquire and
Unacquire. For a dead cursor, no `mouse:` lines mean the game stopped reading,
`0 moving` means Windows delivered nothing, and steady distance in one
direction means a device is pushing it.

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
  `EnumDisplayModes` reports a fixed mode table (below), whatever the
  desktop offers.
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
- The mode table is the same on every desktop, so the mode the player
  picks stays the same mode. The game saves the choice as an index into its
  mode list (`displayModeIndex` in the profile's `.prf`,
  `TrackGameMode::SaveProfile` 0x523580), and the list is what
  `EnumDisplayModes` reported, sorted by `CompareDisplayModes` (0x52d120:
  depth, then height, then width). A list taken from the desktop changed
  with the monitor, a remote session or the driver, and the saved index then
  named another mode, or one past the end, which `ChooseDisplayMode`
  (0x522e20) reads unchecked. The table is listed in the game's own order,
  so index *n* in the log is the game's mode *n*:

  | Index | Modes |
  |---|---|
  | 0-11 | the twelve sizes below at 8 bits |
  | 12-23 | 640x480, 800x600, 1280x720, 1024x768, 1152x864, 1600x900, 1280x960, 1400x1050, 1920x1080, 2048x1152, 1600x1200, 2048x1536 at 16 bits (RGB 565) |

  - 16 bits is the only depth the game renders at; `FilterDisplayModes`
    (0x4c05a0) takes every other depth out of Options, so the Options >
    Graphics list shows the twelve sizes in this order. 640x480x16, the
    menus' mode, is index 12.
  - The 8-bit modes are there because `ChooseDisplayMode` treats index 0 as
    "none found": with 640x480x16 at index 0 it would not pick it as the
    default. Cards of the time listed 8-bit modes first. No 32-bit mode is
    listed, since the game would only drop it.
  - No mode is wider or taller than 2048. Both of the game's devices refuse
    a larger render target: on Windows 11, `CreateDevice` for the HAL device
    and for `blade.dll`'s fails with `DDERR_INVALIDOBJECT` (0x88760082) on
    2049x480 or 640x2049 and succeeds up to 2048x2048 (an offline probe of
    the game's surface sequence in a normal-level DirectDraw, 2026-12-18).
    The failure made `PCRenderTarget::InitializeRenderTarget` (0x4c4f80)
    delete itself, and the race start after picking 2560x1440 or 3840x2160
    in Options then crashed in `UIDialog::ReadDialogResource` on the null
    render target (#36).
  - Every mode has refresh rate 0. `LoadDisplayProfile` (0x4c16f0) compares
    size, depth and refresh rate with the mode list saved under
    `DriverInfo\{driver GUID}\Modes`, so the saved card profile keeps
    matching. The other descriptor fields come from the first 32-bit mode
    the system lists (a built-in RGB descriptor if there is none).
  - A filter descriptor (`DDSD_WIDTH`, `DDSD_HEIGHT`, `DDSD_PIXELFORMAT` bit
    count, `DDSD_REFRESHRATE`) selects from the table as in ddraw; the game
    passes none (`InitializeDisplay` 0x4c9830).
  - `SetDisplayMode` accepts every listed mode, and the emulated primary and
    its back buffer take the mode's size; the log names the mode's index,
    or says the mode is not in the table.
  - The first start after this change finds a mode list of another length,
    so the game profiles the card again (no message box), and a profile's
    saved resolution may name another mode or none; choose it once more in
    Options. From then on it stays.

  With `MCM2_NATIVE_FULLSCREEN=1` the system's modes pass through unchanged.
- Releasing the emulated primary releases its back buffer as often as it was
  handed out by `GetAttachedSurface`, so the back buffer and the Z-buffer the
  game attached to it go with the chain, as with real DirectDraw. They used to
  leak at every mode switch. The log line reports the back buffer's
  remaining references (0 unless a device still holds it).
- `AddAttachedSurface` of a second Z-buffer to a surface that has one detaches
  the old one first; ddraw would answer `DDERR_CANNOTATTACHSURFACE`. That
  happens when the profile's saved mode index is past the end of a shorter
  mode list (a profile saved with an earlier, desktop-dependent list):
  `SetFullscreenDisplayMode` (0x4ca900) then returns before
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
seconds, counted as 60 presented frames each, to exercise the return-to-menu path: it opens
the pause menu (`TrackGame::SetMenuOpen`), then makes the calls its Quit Event button makes,
ending in `EventManager::LeaveRaceForMenu(kMenuMain)`. `MCM2_AUTORACE_ROUNDS=<n>` repeats the race and the return
n times and then stays at the menu; `autorace.log` gets a `leaving` and a `back` line a round.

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

## Memory watch, poke and breakpoints (`MCM2_WATCH`)

`watch.c` observes game memory while someone plays, for naming the
placeholders static evidence left (`config/placeholders.json`). It runs once
per presented frame on the game thread, after the state log, on retail and on
a source build alike. Unset, it does nothing.

- `MCM2_WATCH=<file>` (an absolute path; the game's working directory is its
  own) names a watch list, one entry per line, `#` starting a comment:
  ```
  name  base  [op ...]  [: type]  [break | breakrw | breakx]
  game.field_0x4c  ?LpGame@@3PAVTrackGame@@A -> +0x4c : i32
  Terrain::field_0xbe8  0x0059aebc -> +0x44 -> vt=0x0055825c +0xbe8 : i32
  ```
  - `base` is a VA or a decorated symbol (`GameSymbol`: retail knows only the
    symbols in `replay.c`'s table, a source build every symbol in its map).
  - `->` reads the pointer at the current address, `+0x4c`/`-8` add an offset,
    and `vt=0xA|0xB` requires the object there to have one of those vtables.
  - Types: `i8 u8 i16 u16 i32 u32 f32 ptr bytes:N` (N up to 64, default
    `i32`). Names may hold `::` and `#`.
  - Up to 1024 entries, 24 operations and 16 vtables each. A malformed line is
    logged in `mcm2_runtime.log` and skipped.
- Each frame every entry is read under SEH. A fault, a null pointer or a
  failed `vt=` reads `-`. `watchlog.txt` beside the executable (rewritten each
  run) gets a tab-separated line per change: frame, time (fixed-clock
  milliseconds with `MCM2_FIXED_CLOCK`, else wall milliseconds since the first
  frame), state, event, name, old, new, note.
  - The state is `M<menu id>`, with ` R` while a race view exists (` Rb` while
    it is blocked or several play), or `-` before the game object exists.
  - Events: `init` (first read; the note is the type), `change`, `busy`,
    `poke`, `mark`, `arm`, and `write`, `access`, `exec` for breakpoint hits.
  - An entry that changes more than 10 times in 60 frames is summarised once
    per 60 frames instead (`busy`, with the count and range in the note).
  - Scroll Lock logs a numbered `mark`, so the player can note what they did.
  - The last summaries and hit counts are written when the DLL unloads; a
    crash keeps every line before it.
- `MCM2_POKE=<file>`: `<frame> <name> <value>` writes once at that watch frame,
  `key F<1-12> <name> <value>` on each press. The name is a watch entry; the
  value is decimal, `0x` hex, a float for `f32` or hex bytes for `bytes:N`.
  Each write is logged. A poke can crash the game.
- `break` (write), `breakrw` (read or write) and `breakx` (execute), at most
  four entries: a hardware breakpoint in the game thread's debug registers,
  set by a helper thread (a thread cannot load its own). A vectored handler
  records each hit without stopping the game: the EIP after the access (for
  `breakx` the address executed) and the nearest return address into
  `mcm2.exe` on the stack. The next frame logs each distinct pair once, then
  its count every 600 frames. The breakpoint follows the chain when it moves
  (`arm` lines). Limits: other threads are not covered; a write hit names
  the instruction after the store; a 4-byte breakpoint needs a 4-aligned
  address, else 2 or 1 bytes are covered; the runtime's own pokes hit too.

`tools/runtime_watchlist.py` writes the watch lists from the placeholders,
`tools/watchlog_report.py` summarises a log, and `tests/test_runtime_watch.py`
drives `watch.c` (parser, logging, pokes, both breakpoint kinds) without the
game.

## Naming session

A play session at the console, recording which placeholders change and when.
Nothing here needs the agent to run the game.

1. Build and stage, then write the watch list (from the main checkout; the
   layout comes from `tools/layout_report.py`):
   ```
   python runtime/build.py --stage work/run/demo
   PYTHONPATH=. python tools/runtime_watchlist.py --analysis analysis --layout work/layout/layout.json
   ```
   This writes `work/runtime-watch/watch.txt` and `summary.txt` (which keys are
   watched, through which chains, and which cannot be and why).
2. In PowerShell, in the same window you start the game from:
   ```
   $env:MCM2_WATCH = "$PWD\work\runtime-watch\watch.txt"
   work\run\demo\mcm2.exe
   ```
   `mcm2_runtime.log` should say `watch: N entries`. Accept the EULA and the
   hardware-test message as usual.
3. Play for about 30 minutes, pressing Scroll Lock before each step and noting
   the mark number and what you did (if no `mark` lines appear, note the
   clock time instead; the log's time column is milliseconds since the first
   frame):
   - Menus (5 minutes): create a new profile; in Options visit every tab and
     change something on each (resolution, detail levels, sound volumes and
     toggles, controls, game settings, garage); back out; open the track
     records.
   - Nationals, Voodoo Basin (10 minutes): Single Player, Practice. Change the
     bike, its class and the rider before starting. Ride a lap, crash on
     purpose a few times, switch camera views, pause (and restart if the pause
     menu offers it), then finish a race and stay on the results.
   - Stunt Quarry, Donner Pass (5 minutes): big jumps, a few stunts, crashes,
     then quit to the menu from the pause menu.
   - Nationals again with another bike (two-stroke or four-stroke, another
     engine size) and other options; finish the race.
   - Quit from the main menu, so the last counts are written.
4. Keep the log: copy `work/run/demo/watchlog.txt` (rewritten by the next run)
   and the notes beside it, then
   ```
   python tools/watchlog_report.py work/run/demo/watchlog.txt --watch work/runtime-watch/watch.txt --json work/runtime-watch/report.json
   ```
   lists, per name, its changes, values, range, menu or race state at each
   change, the marks before them and a shape hint, for proposing names.
5. Optional second session, for up to four names that changed: write
   `watch-break.txt` with
   `tools/runtime_watchlist.py ... --break NAME` (repeat up to four times) and
   play the steps that changed them with `MCM2_WATCH` pointing at it. The
   report then names the writing functions. Pokes (`MCM2_POKE`) are for a
   later step: set a value and watch how the game reacts.

