# Published sources

Retail functions whose code follows code published between 1990 and 2000.
Each entry gives the evidence at the [AGENTS.md](../AGENTS.md) levels.

A published listing is external context:
- Names taken from it are provisional (tier 3).
- Its shape is a source form to try. Only retail's bytes confirm it.
- Where an entry says *from memory*, the listing was recalled from memory,
  not checked against a copy. Treat every claim about the published text
  there as unverified. What the bytes show is confirmed either way.

Writing a body in the published shape can decide register allocation. The
crash reporter went from 146/998 masked to 1290/1290 strict this way.
GetDXVersion went from 170/1011 to exact once its last block used the
sample's form.

## Identified derivations

| Retail VA | Function | Status | Published source | Evidence |
|---|---|---|---|---|
| `0x0045ff80..0x00460acb` | crash reporter (8 functions) | 8 of 8 exact | Bruce Dawson, ExceptionHandler.cpp (Game Developer, 1999) | Confirmed: literals `"errorlog.txt"`, `"Error creating exception report"`, the `"a Control-C"`..`"a Microsoft C++ Exception"` table, `" - file date is "`. See [EXCEPTIONHANDLER](EXCEPTIONHANDLER.md). |
| `0x00448560` | `GetDXVersion` | exact (was 170/1011) | DirectX SDK sample GetDXVer.cpp: the DirectX 6 body with the DirectX 7 SDK's DirectDraw7 test (from memory) | Confirmed: strings `DINPUT.DLL`, `DirectInputCreateA`, `DDRAW.DLL`, `DirectDrawCreate`, `DirectDrawCreateEx` (`0x00568d44..0x00568d98`). The test order and the 0x100..0x700 version codes are the sample's. The sample's last block matched. See below and [DEVICESETUP](DEVICESETUP.md). |
| `0x004a13e0..0x004a18e0` | `ZeroMatrix`, `IdentityMatrix`, `ProjectionMatrix`, `ViewMatrix`, `RotateZMatrix`, `MatrixMult`, `MatrixInverse` | exact | DirectX 5 SDK d3dutils.cpp; `MatrixInverse` has the shape of d3dmath.cpp's `D3DMath_MatrixInvert` (from memory) | Strong inference: the function order and bodies, with the differences listed in [MATRIX_UTIL](MATRIX_UTIL.md). No strings. |
| `0x004a2560` | `MediaControl::Open` | exact (was 53/646) | DirectShow SDK multimedia-streaming samples (ShowStrm: `OpenMMStream`, `RenderStreamToSurface`), whose `CHECK_ERROR` macro keeps each result in `hr` (from memory) | Confirmed: the call sequence through the `IAMMultiMediaStream`, `IDirectDrawMediaStream` and `IDirectDrawStreamSample` interfaces (CLSID/IID operands), and that keeping each result in `hr` matches. Provisional: that the code came from the samples. There are no strings, and the sequence is the documented API order. See below and [MEDIACONTROL](MEDIACONTROL.md). |
| `0x004af8e0` | `ReceiveMessages` | exact (was 274/338) | DirectX SDK DirectPlay samples' `ReceiveMessages` (Duel, DPChat): nested do/while around `IDirectPlay::Receive` (from memory) | Confirmed: NetThread.cpp `__FILE__` `0x0056ec6c` at lines 221/223, `DPERR_BUFFERTOOSMALL` (0x8877001e) and `DPERR_OUTOFMEMORY` (0x8007000e) compared and stored, `DPRECEIVE_ALL`; Strong inference: the loop shape is the sample's, because it alone reproduces retail's jump threading |
| `0x00460ae0`, `0x00460b50` | square-root mantissa table and its lookup | exact | Paul Lalonde and Robert Dawson, "A High Speed, Low Precision Square Root", Graphics Gems I (1990) (from memory) | Provisional: a 256-entry table over the top mantissa bits and the exponent's low bit, then a halved exponent. No strings. See `src/reconstructed/FastMath.cpp`. |

## GetDXVersion `0x00448560`

Retail has the sample's declarations, test order and failure blocks.

Changes from the sample, each confirmed from retail's bytes:
- A third pointer reports whether `"Blade.dll"` loads. Blade.dll is loaded
  on NT 5, and on Windows 9x in place of DDRAW.DLL when present.
- NT 5 reports 0x700 without probing DirectDraw.
- A failed DDRAW.DLL load returns without FreeLibrary.
- Failed Surface3 and Surface4 queries also release the surface.
- 0x501 for builds above 1353 is tested after the Surface3 query.
- There are no OutputDebugString strings in retail's data.
- There is no DirectMusic test.

Kept from the sample, also confirmed from the bytes:
- NT below 4 clears the platform output, not the version.
- DINPUT.DLL is freed before `DirectInputCreateA` is tested.

My recollection is that the DX6 sample reports 0x501 on NT 5 and does not
release the surface after a failed Surface3 query. Neither point is checked
against a copy.

Load-bearing forms, each measured as strict bytes:

| Form | Score |
|---|---:|
| DirectDraw7 test as the sample's two early-return blocks | 1011/1011 |
| the same test as `if (create != NULL && SUCCEEDED(...))`, nested ifs or an `hr` temporary | 165-170/1011 (1006-1015 bytes) |
| `LOWORD(dwBuildNumber) > 1353` instead of `& 0xffff` | 835/1011 |
| no `pSurf->Release()` on the Surface3 failure | 808/1011 |
| without the sample's `= 0` initialisers | 1011/1011 (does not matter) |

The DirectDraw7 block is the function's last. Its form still moves the zero
constant between `edi` and `ebp` for the whole function.

Source: `src/reconstructed/DirectXVersion.cpp`. The file name is ours.
Calibration case `DirectXVersion.cpp 0x448560 GetDXVersion`.
`tests/test_device_setup_behavior.py` compares 720 scenarios with retail.

## MediaControl::Open `0x004a2560`

The DirectShow SDK samples check each call through
`CHECK_ERROR(x)`, which is `if (FAILED(hr = (x))) goto Exit;` (from memory).
Retail's Open keeps the signed tests and the zero tests that the bytes show,
and its single failure label calls `Release`. Keeping every result in a
local `hr` gives retail's registers. The tests themselves are unchanged.

| Form | Score |
|---|---:|
| results tested directly (`if (call < 0)`) | 53/646 (656 bytes) |
| results kept in `hr`, height stored before width | 642/646 |
| results kept in `hr`, width stored before height | 646/646 |
| the zero tests also through `hr` | 646/646 (does not matter) |

`tests/test_media_control_open_behavior.py` compares 11,125 scenarios with
retail. Calibration case `MediaControl open`.

## ReceiveMessages `0x004af8e0`

The DirectPlay samples drain the receive queue with two loops (from
memory): an inner `do { ... } while (hr == DPERR_BUFFERTOOSMALL)` that frees
and reallocates the buffer and sets `DPERR_OUTOFMEMORY` when the allocation
fails, and an outer `do { ... } while (!FAILED(hr))` that dispatches each
message. VC6 threads the constant results through both loop tests. That
gives retail's single buffer load at the loop head and its jump targets,
which no single-loop form reached.

Changes from the sample, each confirmed from retail's bytes:
- The buffer and its size are file statics (`0x006886d8`/`0x006886dc`), and
  the size static is cleared before the allocation and set after it.
- The buffer is freed only when non-NULL, through `DebugFree`/`DebugMalloc`
  with NetThread.cpp lines 221 and 223.
- Every message of 4 or more bytes goes to one dispatcher,
  `HandleReceivedMessage` `0x004afa90`; there is no system/player split here.
- The whole loop runs under the network critical section, with two
  invalid-interface returns before it.

| Form | Score |
|---|---:|
| one `for (;;)` loop with a reassigned buffer local (the earlier form) | 274/338 (339 bytes) |
| about 1800 single-loop, goto and label-only renderings | at most 274 |
| the sample's nested do/while, the statics used directly | 338/338 |
| the same with a buffer local reloaded at the top of the outer loop | 338/338 |
| a `goto` past both loops on a failed allocation, `while (1)` with `if (hr < 0) break;` | 338/338 |

Source: `src/reconstructed/NetThread.cpp`. Calibration case
`NetThread.cpp NetThread.cpp 0x4af8e0 DirectPlay receive loop`.
`tools/emu_diff.py` ran 4000 cases against retail with 0 mismatches.

## Surveyed, nothing found

Searched in retail's code, strings, tables and imports:
- **CRC32, Adler-32, MD5, zlib and IJG JPEG.** No polynomial tables,
  constants or version strings.
- **PNG and RIFF/WAVE readers.** The WINMM imports are only the aux, mci and
  time functions, so there is no `mmio` wave reader such as the SDK's
  wavread.cpp.
- **The ANSI C `rand` constants.** They are present only in the CRT
  (`0x00534c25`).

The TGA, BMP and LZW code has its own `__FILE__` units and is already exact
([TGAFILE](TGAFILE.md), [FONTTEXTURE](FONTTEXTURE.md), [LZW](LZW.md)).
Nothing ties it to a published listing.

Compared with the DirectX SDK samples (from memory) on 2026-11-29:
- **DirectDraw/Direct3D enumeration.** `PCVideoCard`'s display, device and
  mode callbacks, the texture- and Z-buffer-format callbacks of
  `PCRenderTarget` and `EnumerateDisplays` `0x004c9600` (the SDK pattern
  of `DirectDrawEnumerateExA` from `"ddraw.dll"` with a fallback) are
  already exact. Nothing is left to convert.
- **DirectInput.** The joystick, mouse and keyboard enumeration callbacks
  and device setup are exact. The joystick's buffered and immediate reads
  are not exact, but they are game code with no sample counterpart.
- **DirectPlay.** The Net.cpp session, player and service-provider
  enumeration callbacks are exact. `ReceiveMessages` is converted above.
  `NetworkInterface::DispatchMessages` `0x004aced0` (361/370) is the game's
  own ring dispatcher: six forms of its system-message block gave 82-232.
- **DirectSound.** `PCSoundInterface::SetPrimaryFormat` `0x004be910`
  stays at 108/158. The SDK documentation's `PCMWAVEFORMAT` block (zeroed with `memset(&format, 0, 16)`,
  then tag, channels, rate, bits, block align, bytes per second; from
  memory) in all 48 orders of the field stores gave at most 108.
- **ddutil, dsutil, d3dtextr.** Not present. Retail imports no
  `CreateCompatibleDC`, `StretchBlt`, `BitBlt`, `GetDIBits`,
  `FindResource`/`LoadResource`, `mmio*` or `LoadBitmap`. Its one
  `LoadImageA` call loads the window icon (`Main.cpp`). So `DDLoadBitmap`,
  `DDCopyBitmap`, dsutil's resource wave loader and d3dtextr's
  bitmap-to-surface copy cannot be linked in.
- **`PickDevice`** (`0x004ccbd0..0x004cde20`) is exact. Its list-box
  windows are the game's own.

## Reproduce

```bash
python tools/match_one.py src/reconstructed/DirectXVersion.cpp 0x00448560 1011 '?GetDXVersion@@YAXPAK00@Z' -q
python tools/match_one.py src/reconstructed/MediaControl.cpp 0x004a2560 646 '?Open@MediaControl@@QAEPAV1@PAXPBDP6AXPAVUIDialog@@@Z2@Z' -q
python tools/match_one.py src/reconstructed/NetThread.cpp 0x004af8e0 338 '?ReceiveMessages@@YAJI@Z' -q
python -m unittest discover -s tests -p test_device_setup_behavior.py
python -m unittest discover -s tests -p test_media_control_open_behavior.py
```
