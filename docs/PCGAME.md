# PCGame

RTTI: `PCGame : Game` (vtable `0x00555e50`, 38 slots; `TrackGame : PCGame`
derives from it). The literal `__FILE__` `D:\aardvark\VC\krusty2\PCGame.cpp`
(slot 31) names the translation unit. Canonical source is
`src/krusty2/PCGame.h` / `PCGame.cpp`. Names are provisional.

PCGame is the Windows layer. It holds:
- the Direct3D device GUID (+0x2f8);
- the window rectangle (+0x308);
- the instance and window handles (+0x318, +0x31c);
- the registry names "Rainbow Studios", "Rainbow Demo" and
  `SOFTWARE\Rainbow Studios\Demo` (+0x320, +0x3a0, +0x4b8);
- the OS version (+0x424);
- the IME state (+0x538..+0x540).

PCGame.cpp declares its Win32 imports itself rather than including
`<windows.h>`; the registry, message-box and version values it uses
(`HKEY_LOCAL_MACHINE`, `KEY_*`, `REG_*`, `MB_*`, `IDCANCEL`,
`VER_PLATFORM_WIN32_NT`, `MAX_PATH`) and the two `D3DANTIALIAS_*` modes come
from `src/sdk/SdkCompat.h`. Print Screen is `DIK_SYSRQ` (`DIKeyCodes.h`).

## Game's display and render target

Two of Game's members are now typed:
- **+0x0c is the display (`PCVideoCard`, `PCVideoCard.h`).** PCGame slot 31 hands it to
  PCRenderTarget `0x004c4f80`, which stores it at RenderTarget+0x04 through
  `0x004e8ca0`. This is the same object Camera reads display modes from.
- **+0x10 is a RenderTarget.** Slot 31 allocates 0xbc4 bytes and runs
  PCRenderTarget's constructor `0x004c4ee0`. Slot 13 calls PCRenderTarget
  `0x004c5d00`, and slot 19 calls RenderTarget's set-camera `0x004e8cf0`.

PCGame reaches the PCRenderTarget members through `PCTarget()`, a cast
accessor.

PCRenderTarget+0x4c is a surface: PCGame slot 5 calls its methods 24 and 27.
Those are the IDirectDrawSurface IsLost/Restore positions, which is
inference.

## Status

The following are exact (35 calibration cases):
- the constructor, both destructors and the time stamp function
  `0x004bfa80`;
- slots 2, 5, 6, 7, 13, 14, 15, 19, 31, 32, 34, 35, 36 and 37 (every
  override);
- the non-virtual `0x004c0470` and `0x004c0760`;
- every registry slot, 20-29.

The registry slots read and write values under
`HKEY_LOCAL_MACHINE\<+0x4b8>`. A `Sub\Value` name selects a subkey.
`BUILD_SETTING_PATH` stands for the path-building code that every one of
them repeats. Slots 25-27 are one folded body. Names: 20
`GetRegistryInt`, 21 `GetRegistryFloat`, 22 `GetRegistryFlag`, 23
`GetRegistryString`, 24 `GetRegistryBinary`, 25 `SetRegistryInt` (its
values are read back with slot 20), 27 `SetRegistryFlag` (its keys are read
back with slot 22), 28 `SetRegistryString`, 29 `SetRegistryBinary`. Slot
26 has no known caller and keeps its provisional name.

`0x004bfa80` is placed in PCGame.cpp by position only: it sits immediately
before the constructor.

Slot 7 sets the render target's states (numbers matching Direct3D render
state IDs) and texture stage 0's filters. Slot 34 filters the display modes:
- duplicates that differ only in refresh rate ("HighestRefreshOnly");
- modes other than 16-bit;
- modes that do not fit video memory with "MinimumTextureMB" spare.

Display profiles live under `DriverInfo\<driver name>`. They hold a
display's saved device identifier, its mode list and per-mode flags, video
memory, and the disabled/partial-blit settings. The following are exact:
- `0x004c1610` saves a profile and `0x004c16b0` saves one for every display
  in `g_Displays` `0x0068a754` (count `g_DisplayCount` `0x0068a764`);
- `0x004c1410` reports whether any profile is stale;
- `0x004c1a00` deletes them all.

The display's identifier (+0x5c0) is 0x430 bytes, the size of
DDDEVICEIDENTIFIER2 (inference). Its description at +0x7c0 is what Game
slot 8 prints.

The profile loader `0x004c16f0` is exact; [its entry](#loaddisplayprofile)
has its shape. Not exact, in PCGame.cpp in retail order: the profiling pass
`0x004c0d10` ([ProfileDisplays](#profiledisplays)).

### Functional build review

`PCGame::ProfileDisplays` is in PCGame.cpp after `0x004c0c60`; the behaviour
test links a validation unit holding only it. `StartUp` calls it after
display enumeration.
The source emits all 1790 bytes under authentic VC6 SP3 `/O2 /GR /GX /MT`;
1776 positions match after relocation resolution. The remaining difference is
instruction scheduling around the surface-description size store and
`FillPixelFormat`. This is a reviewed behavioral candidate, not a strict match.

Its initial admission to the build supplied `ProfileDisplays` but exposed a previously unlinked dependency,
`int PCVideoCard::ProbePartialTextureUploads(RenderTarget*)`
(`0x004cab00`, 1129 retail bytes). Its complete body is now independently
reviewed and in [PCVideoCard.cpp](PCVIDEOCARD.md#partial-texture-upload-probe),
along with the [non-local memory probe](PCVIDEOCARD.md#non-local-texture-memory-probe).
The profiling fixture still scripts these dependencies; their separate native
tests establish bounded behavior, not integrated display startup.

The full decoded control flow includes loading every cached profile, returning
early if all load successfully, and otherwise profiling **every** display,
including those with a successful cached load. It retains the disabled-mode
registry gates, software/hardware mode attempts, video-memory queries,
capability-dependent mode limits, AGP probe, ten 256-by-256 surface attempts,
ordered surface releases and target deletion. During the partial-upload probe,
Game's display and render-target fields temporarily expose the tested objects;
normal return resets both to null. A previously disabled full-screen display
skips the final cooperative-level reset, as retail does.

`tests/test_profile_displays_behavior.py` compiles this unchanged standalone
candidate and a separate fixture using VC6. The fixture compares against the
hash-pinned retail body and its complete exception cleanup/handler. Its 8,486
finite scenarios compare all game/display/target bytes, mode tables, allocation
ownership, surface lifetimes and ordered dependency calls. Calls record registry
names and binary payloads, complete surface descriptions, mode arguments,
receiver identities and transient Game display/target values. The cases cover
zero through four displays and all cached-profile masks, all disable masks,
cooperative-level/mode/initializer failures, each of the ten surface failure
boundaries, capability and OS branches, zero through four modes, signed
partial-upload settings, negative display counts and exceptions from allocation,
construction, initialization and the partial-upload probe. Normal completion
also independently requires return value 1 and no live fixture resources.

Retail's one-state C++ unwind map is at `0x00562870`, with placement-delete
cleanup `0x0054cbf0` and handler `0x0054cc0a`. The test verifies the corresponding
candidate metadata and executes constructor-throw cleanup. Exceptions after
construction retain the retail ownership and transient state, including any
unreleased target; the fixture does not add cleanup absent from retail.

The comparison scripts registry, allocation, display, DirectDraw and render
target dependencies. It does not validate real driver behavior, registry access
or end-to-end startup. The allocator-null case uses an initializer dependency
that accepts the null receiver, proving the caller passes it through; it does
not establish that the real initializer can safely accept null. Diagnostic
source-file paths are checked before that argument is normalized. The fixture
uses `/Od` because VC6 SP3 `/O2` encounters an internal compiler error in its
seven-argument scripted display callback; the production candidate remains
compiled and measured with `/O2`. All reference mapping and call patching stays
inside this private validation executable.

Reproduce in PowerShell with private inputs:

```powershell
$env:VC6_ROOT = (Resolve-Path work/vc6sp3-disc).Path
$env:MCM2_EXE = (Resolve-Path work/game/mcm2.exe).Path
python -m unittest discover -s tests -p test_profile_displays_behavior.py -v
```


## Start-up (`0x004bfc50`)

The start-up function runs before Game's initialiser `0x00467b70`, which it
calls last; its argument is the failure message buffer. In order, it:
1. Maps the "Renderer" setting to a device GUID. HAL, RGB, MMX, Ramp, Null and
   Ref are confirmed by their values, which equal the DirectX IIDs of those
   names. "Blade" (`0x00556040`) is not a DirectX GUID and sets +0x2d0.
2. Runs slot 37 and enumerates the displays (`0x004c9600`).
3. When any profile is stale, asks through a message box (string 0x13d8),
   then re-profiles.
4. Runs the profiling pass and chooses the display (`0x004ccd60`).
5. Reads its `Allow*` flags into +0x2d4 bits 3-7.
6. Selects the joystick (`0x004cd610`) on the ControlInterface.

PCRenderTarget+0x54 receives that GUID.

## Names

Function names (tier 3, from behaviour): `0x004bfc50` `StartUp`,
`0x004c0470` `SetWindowRect`, `0x004c0760` `LimitDisplayModes`,
`0x004c0d10` `ProfileDisplays`, `0x004c1410` `IsAnyProfileStale`,
`0x004c1610` `SaveDisplayProfile`, `0x004c16b0` `ProfileEveryDisplay`,
`0x004c16f0` `LoadDisplayProfile`, `0x004c1a00` `DeleteDisplayProfiles`.
Fields: `deviceGuid` (+0x2f8, "Renderer"), `companyName` (+0x320,
"Rainbow Studios") and the texture-stage filters `magFilter`, `minFilter`,
`mipFilter` (+0x54c..+0x554, D3DTSS_MAGFILTER/MINFILTER/MIPFILTER in slot
7). Windows members now use `windowRect` (+0x308), `instanceHandle`
(+0x318), `windowHandle` (+0x31c), `applicationName` (+0x3a0),
`resourceInstance` (+0x420), `osVersion` (+0x424), `registryKey` (+0x4b8),
`imeLibrary` (+0x538), `inputContext` (+0x53c) and `previousInputContext`
(+0x540). `displayProfilesStale` names bit 0 at +0x548. UI, input and
TrackGame callers use these provisional names; the declarations retain
the decoded offsets and layout.

## Functions

The tagged definitions of PCGame.cpp, in retail order.

### ProfileDisplays

`0x004c0d10`, 1790 bytes, tagged `//! nonmatching`: 1776 of 1790
positions match. It returns 1 from both exits. Only the scheduling of one
surface-description store differs: retail stores the size (0x7c) right
after the memset, VC6 here after pushing the arguments of FillPixelFormat
(`0x005119c0`). The pass uses the display's DirectDraw-shaped interface
(+0x190) for the following, which are inference:
- SetDisplayMode (method 21);
- GetAvailableVidMem (method 23);
- CreateSurface (method 6), to test whether ten 256x256 textures fit.

[Functional build review](#functional-build-review) has its behaviour test.

Forms tried. The capability block is cleared
with memset before its caps word is set (retail stores 0 then
0x10000000 to +0x20); with four field stores the block ranked above the
name buffer and every frame offset and register differed (208 of 1772).
`display` is assigned before `renderTarget` (retail loads the display
pointer before the renderTarget store). Remaining: retail stores the
surface description's size (0x7c) right after the memset, VC6 here after
pushing the 0x005119c0 arguments. Not moved by sizeof/0x7c spellings, a
pointer to the description, an inline clear helper (reference or
pointer), a format local or the description declared outside the loop.
Also unchanged: a memset+size helper (pointer or reference), a helper
that also makes the 0x005119c0 call, a derived description whose
constructor clears and sizes it, a pixel-format pointer local (before or
after the clear), a format local after the size store, `(char*)&desc +
0x48`, a PCRenderTarget cast for the format and sizeof(type); storing
the size through memset's return value is worse (1344). The canonical
PCRenderTarget::MeasureTextureMemory (0x004c5950) has the same three
statements and retail there does store the size after the pushes.
Also unchanged (still 1776/1790, one instruction out of place): a
`fmt = target->surfacePixelFormat` local, a PCRenderTarget cast for the
format, and storing flags or width/height right after the size (both much
worse, 1190 and 1197 masked). The candidate already walks `&surfaces[count]`
as a running pointer like retail ([esp+0x10]/[esp+0x14] set before the
clear), so the loop shape is not the difference; only the size store's
scheduling relative to the 0x005119c0 pushes is.
Flags: /ML, /Op, /GB and /G5 keep 1776; /Oa (674), /Ow (677)
and /G6 (1288) are worse.
Unchanged (1776): the format read through an `unsigned long`
view or an `unsigned long` local, the size stored through an `int` view or
a `DDSurfaceDesc2*` local, and a PCRenderTarget cast.
Unchanged at 1776 (2026-11): template inline accessors
for the format (with and without a temporary) and for the pixel-format
address (reference or pointer), inline clear helpers for the descriptor,
an init helper returning the descriptor for the size store, and the
memset result cast and used.
2026-11-28: a dead-store ruler (one to four probe stores after the memset,
after the size store or at the loop head) never moves the size store after
the two pushes (1167-1178).
Diagnostic probes (not equivalent source): reading the format through a
pointer loaded inside the loop (`g_Displays[i]->...`) keeps the size store
right after the clear, as retail does, and so do a constant or a global
format; `count` (held in ebx) puts it after the pushes as `target` does.
VC6 here delays the store only when the format comes off a register-held
value; retail reads `[ebx+0x28]` and still stores first.

### LoadDisplayProfile

`0x004c16f0`, 771 bytes, exact. It reads the cache limit, video memory and
mode count, compares the saved mode list with the display's and copies the
saved per-mode flags across, then the partial blit, 8-bit texture, AGP and
disabled settings. A disabled display (`DisabledFullScreen` or
`DisabledWindowed`, as the game runs, or `DisabledHardware`) sets the
display's `keepAllDisplayModes` bit and returns 1 without freeing the saved
mode list; retail leaks it on both paths, and so does the source (tagged
`//! retail-quirk`). Only the normal path frees it.

Its copy loop counts the remaining modes down with a named
`count - remaining` index: an ascending index swaps the SIB base and index
registers of the four stores (the same difference as EcoSystem's
`0x00458da0`).
