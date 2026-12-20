# PCVideoCard.cpp and VideoCard.cpp

## Unit

`src/krusty2/VideoCard.h`, `VideoCard.cpp`, `PCVideoCard.h` and
`PCVideoCard.cpp`. Evidence:
the `__FILE__` literals of both files (PCVideoCard.cpp lines 280, 307,
381 and 2053–2110, path `0x005714f4`; VideoCard.cpp line 63, xref
`0x0052d22a`), RTTI `PCVideoCard : VideoCard` (vtables `0x00556df4` and
`0x00558d74`, constructor `0x004c9760`, 0xb78 bytes) and the DirectDraw 7
API the code calls (IIDs confirmed by their GUID bytes). PCVideoCard.cpp
spans `0x004c94a0..0x004cb667`; VideoCard.cpp spans
`0x0052d0d0..0x0052d2bc`, after vfwdeco.cpp's code and before the next
unit's initializers (`0x0052d2e0`). Names other than the RTTI classes are
provisional.

Exact: 30 calibration cases (23 PCVideoCard, 7 VideoCard) and
[ProbeNonLocalTextureMemory](#pcvideocardprobenonlocaltexturememory). Not
exact, in retail order in PCVideoCard.cpp and tagged `//! nonmatching`:
[CreateModeSurfaces](#pcvideocardcreatemodesurfaces),
[ProbePartialTextureUploads](#pcvideocardprobepartialtextureuploads) and
[MeanTextureChannelDifference](#meantexturechanneldifference). Their
behaviour tests, extents and further forms tried are in
[PCVIDEOCARD.md](#display-surface-setup-and-pixel-comparison) (mode surfaces and
channel difference), [PCVIDEOCARD.md](#non-local-texture-memory-probe)
and [PCVIDEOCARD.md](#partial-texture-upload-probe); each test
compiles its body out of PCVideoCard.cpp. Compiled behind 0..63 prepended
typedefs, the four (ProbeNonLocalTextureMemory then nonexact) had the same
code at every count, so their differences are not a declaration-count effect
([OPERAND_ORDER.md](compiler/OPERAND_ORDER.md) section 2).

## The GUID block

PCVideoCard.obj's `.rdata` is retail's GUID block, `0x00556040..0x00556def`:
219 GUIDs, 3,504 bytes, between PCTexMap.obj's vtable and PhysicsBody's
(strong inference: the only objects linked between have no other `.rdata`,
and this is the DirectDraw unit). The unit defines `INITGUID` and emits them
in order: the blade renderer's device (`g_BladeDeviceGuid`); every GUID of
the DirectX 7 headers ddraw.h, d3d.h, d3drmobj.h, d3drm.h, dplay.h,
dplobby.h, dinput.h and dsound.h, of Creative's EAX 1.0 eax.h and of the
Zone lobby header, each header's in its own order, used or not
(`src/sdk/SdkGuids.h` stands in for those lists); then the Zone score
object's three and the game's network tags. No code names 192 of them. The
link needs no DXGUID.LIB.

Names: the SDK names as the VC6 headers, Wine's DirectX headers (for the
DirectX 7 additions) and Descent 3's released eax.h spell them. The Zone
lobby's four and the Zone score header's middle GUID have no public names
and keep placeholders (`UnknownZoneLobbyGuid0..3`, `UnknownZoneScoreGuid`);
the network tags keep the names their uses give (NET.md). The compiled
block equals retail's byte for byte (`tests/test_directx_guids.py`), and
the data comparer binds all 219.

## Class

The display object (Game+0x0c) is a `PCVideoCard`: its constructor
`0x004c9760` writes vtable `0x00556df4` (`0x004c9771`), and both
DirectDraw enumeration callbacks construct it. It is also kept at
RenderTarget+0x04: PCGame's CreateRenderTarget hands it to PCRenderTarget
`0x004c4f80`, which stores it through `0x004e8ca0`, and RenderTarget
`0x004e8cc0` reads `freezeFrameIndex` (+0x6c). PCVideoCard declares no
destructor; the implicit one (`0x004c9820`, deleting wrapper `0x004c9800`)
jumps to VideoCard's. VideoCard's table holds the deleting destructor
`0x0052d200`, ReleaseResources `0x0052d220` and three `_purecall` slots; its
constructor sets +0x04..+0x18f, and PCVideoCard's fields start at +0x190.

The class is declared in `PCVideoCard.h`; its callers (GUIManager, PCGame,
Game, EventManager, PickDevice, PCRenderTarget, RenderTarget) bind the real
mangled names, and the source-built game's `PCVideoCard` and `VideoCard`
vtables match every retail slot (`tools/audit_game_vtables.py`). It
enumerates DirectDraw devices and display modes (`DirectDrawEnumerateExA`,
`EnumDisplayModes`, a sorted 36-byte mode table), creates the device, sets
cooperative level and display mode (full screen or windowed with a
clipper), builds the flip chain and render surfaces with a gamma ramp,
presents frames, and reads the back buffer back for partial texture blits.
`0x004ca790` and `0x004ca900` return int.

Display creation and mode changes have names such as `InitializeDisplay`,
`SetFullscreenCooperativeLevel`, `CreateFlipChain`, `CreateWindowedSurfaces`
and `SetFullscreenDisplayMode`. The partial-upload probes use
`CopyRenderSurfaceToTexture`, `ProbePartialTextureUploads`,
`TestPartialTextureUpload` and `MeanTextureChannelDifference`. The base
helpers are `CompareDisplayModes`, `FindDisplayMode` and `RecordFrameTime`.
These names describe decoded calls, arguments and data flow (tier 3);
retail entry addresses are in the bindings.

The DirectDraw/Direct3D objects, primary/back/render surfaces, driver
identity, mode table, presentation flags and timing fields have role names.
DirectX interface methods and flag values follow the SDK layouts (strong
inference from IIDs, slot order and call shapes). Remaining uncertain fields
keep their offset names.

## Header

`DDDeviceIdentifier2` is taken for DDDEVICEIDENTIFIER2 by its 0x430-byte
size (inference); the hardware caps from +0x1b4 are the 0x17c-byte DDCAPS
layout, with the emulation caps from +0x330.

## Functions

### PCVideoCard::CreateModeSurfaces

`0x004ca520`, 116 bytes. Near miss: strict 26 of 124 compiled, 29 of 51
instructions aligned (re-measured 2026-12-07 with `tools/match_one.py`).
Logic and calls match; retail loads +0x74 and all four mode fields into
registers before testing the argument and computes the free memory as
neg/lea (memory - pixels * 2); local orders and pixel temporaries tried,
as were a `memory` local read first and `width * height` written twice.
Negated tests sharing one trailing `return 1` (with and without a
`pixels` local or `memory` local) let VC6 sink every load into the
full-screen block (6-21 of 110-125). Sweeps (1152 + 1920 combinations:
all orders of the four field locals and an optional `memory` local, a
`pixels` local, three return structures, both comparison directions and
ten spellings of the budget: `m - p * 2`, `2 * p`, `-p * 2 + m`,
`p + p`, `p << 1`, sizeof(short) with casts, ...) give at most 27/124:
VC6 emits the same shl/sub for every spelling and loads +0x74 late.
Also 26 at best: the fields read through a `mode` pointer (retail does
form one with `lea` for +8) with or without `memory`/`pixels` locals,
and the budget written `m + -p * 2`, `m + 2 * -p` or `m - 2 * p`.
Retail forms width * height once (edi) and reuses it for the budget
(`neg edi ; lea edi, [ebp + edi*2]`); VC6 here reassociates the total
as bitDepth * height * width and multiplies width * height again. A
`pixels` local in the block (with the budget written into it, into a
`free` local, as `memory -= pixels * 2` or inline) or at the top gives
the shared product but sinks every field load (6 of 116).

Mechanism (a probe): VC6 forwards a local that has a single use into that
use, so the bitDepth and budget loads move into the `hardware` (flip
chain) block, and the forwarded bitDepth load then reorders the product
(bitDepth * height * width), which breaks the shared width * height.
Giving bitDepth and a `memory` local a second use in the system-surface
call (a wrong-code probe) loads all five values at the top in retail's
registers, with retail's `lea` mode pointer for +8. So in retail every
local was materialised. These leave the loads forwarded (26): dead copies
of bitDepth and memory, register or const locals, an unused label before
the test, an inline reader with out-parameters, inline fit/size check
helpers (three forms), and the budget and need computed into locals at the
top. /G6 scores 10 and /O1 18. An empty inline function given all five
values, before the test or in the system-surface branch, is removed before
the decision (26); a `pixels` and `memory` local pair at the top gives 6.
More forms: [PCVIDEOCARD.md](#forms-tried).

2026-12-20 (census 0.547): by [CROSS_JUMP](compiler/CROSS_JUMP.md) retail's
windowed success jumps into the hardware arm's `return 1` copy (the `jne` at
+0x69 targets +0x54). Writing the windowed arm first (`if (!hardware) { if
(CreateSystemRenderSurface(buffers - 1)) return 1; } else { ... }`) lays the
arms out in that source order, windowed first, the opposite of retail's, and
still keeps both epilogues. `tools/decl_shift_scan.py` 26 at every k = 0..63.
Stays.

### PCVideoCard::ProbeNonLocalTextureMemory

`0x004ca5a0`, 486 bytes, to its final `ret 8`. Exact (2026-12-19). The mode
search is a `for` (`for (int i = 0; i < displayModeCount; i++)`) and the
failed InitializeRenderTarget arm has its own copy of the failure tail
(`*value = 0; return 0;`) instead of a `goto failed` to the function's
closing copy. The goto was the blocker: with it, the `for` gave retail's
loop bottom (`jl` back, `jmp` out) but not retail's registers (66 of 490,
`target` never in ebp), and the guarded do-while gave retail's registers
but the inverted bottom (`jge` out, `jmp` back; 430 of 486). With the copy,
the do-while scores 483 of 486 (the bottom alone differs) and the `for` is
exact. `tools/mutation_search.py`'s `tail` kind found the copy.

Forms that did not pay off before the copy (all with the goto): fourteen
spellings of the mode search (`while`, guarded `while`/`for`, `count` or
pointer locals, nested ifs, `continue`, `goto found`, a found index, a
find-then-act split); `if (!target) {loop} else render = target`, other
`!target`/`render` tests before the deletes, `*value = 0` after the
declaration, `render = target` as the initialiser; the CreateSurface
failure tested first. The shape check (`tools/variant_checks.py
0x004ca5a0`) still shows the do-while's bottom contradicted
(`tests/test_variant_checks.py`).

### PCVideoCard::ProbePartialTextureUploads

`0x004cab00`, 1129 bytes: the PartialTexBlt driver. Near miss: strict 425
of 1129, 1120 bytes compiled, 286 of 352 instructions aligned (re-measured
2026-12-07). Retail matches it up to 0x004cac5c. Left: the `this` and
first-texture frame slots are swapped, the texture is cached in ebx
instead of keeping ebx as the zero register, and retail places the
CreateTextureSurface success arm after the `ret`. More:
[PCVIDEOCARD.md](#forms-tried-1).

2026-12-20 (census 0.786): retail lays the -4 arm out falling into the cleanup
and puts the success arm after `ret 4`, as VC6 does here with the missing-file
`-2` else. `goto release;` from the -4 arm, with the success code after the
`if` and the label on the releases, gives the same object (425 of 1129); the
swapped arms keep source order (152, and ebx then caches -1). No
[CROSS_JUMP](compiler/CROSS_JUMP.md) row covers it: no tail is merged, only
placed. `tools/decl_shift_scan.py` 425 at every k = 0..63. Stays.

### MeanTextureChannelDifference

`0x004cb330`, 629 bytes with its zero-height cold branch. Near miss: strict
561 of 629, 182 of 205 instructions aligned (re-measured 2026-12-07).
Instructions, frame and x87 sequence match; the set-up block and the row
latch colour the format, width and skips into other scratch registers
([PCVIDEOCARD.md](#forms-tried)).

2026-12-20: `tools/decl_shift_scan.py` 561 at every k = 0..63;
`tools/register_web.py --all-r` web swaps on eax, ebx and edx, the set-up
block's colouring above; `tools/shift_score.py` 0.870. Stays R.

### PCVideoCard::SetGDISurfaceVisible

`0x004cb5b0`, exact. It returns int (0 when a flip, the GDI surface query
or the flip budget fails); its flip loop is a guarded do-while (`int i = 0;
if (primarySurface != gdi) do ... while (primarySurface != gdi)`), which
keeps retail's unrotated `je; jmp top` exit with the shared `return 0`
after it.

### VideoCard constructor

`0x0052d180`, exact once `lastFlipFailed` (bit 2 of +0x70) and +0x68 are
cleared before the two 0x7fffffff times: that order schedules retail's
`xor esi, esi` ahead of the bit-2 mask.

## Display surface setup and pixel comparison

Two complete, nonexact helpers are in
[PCVideoCard.cpp](../src/krusty2/PCVideoCard.cpp) (retail
`PCVideoCard.cpp`) in retail order, each tagged `//! nonmatching`.
Their tests link a validation unit named `PCVideoCard.cpp` holding only the
tested definition. Semantic names remain provisional.

| Function | Retail address | Full retail / VC6 bytes | Matching positions |
|---|---|---:|---:|
| `PCVideoCard::CreateModeSurfaces` | `0x004ca520` | 116 / 124 | 26 |
| `MeanTextureChannelDifference` | `0x004cb330` | 629 / 629 | 561 |

The channel comparison's complete reachable CFG includes `fstp st(0)` at `0x004cb5a1` and the two-byte jump at
`0x004cb5a3` back to the unlock sequence. Eleven alignment bytes separate it
from the next function at `0x004cb5b0`. The native test proves coverage of every
byte in that extent. No candidate extent is trimmed to match retail.

### Functional build review

Mode-surface creation uses the selected display mode's dimensions, depth and
buffer count. Full-screen setup compares the signed frame-chain cost with the
video-memory budget minus two 16-bit frames, then calls `CreateFlipChain`.
Windowed setup calls `CreateSystemRenderSurface`. Both receive buffer count
minus one, and any nonzero success becomes return value 1. The existing
canonical providers supply both dependencies.

`tests/test_mode_surfaces_behavior.py` compiles the validation unit with VC6 SP3 and compares it against hash-pinned retail in 200,448 scenarios.
It checks full display/mode storage, callback arguments and mutations, signed
arithmetic edges and overflow behavior emitted by this compiler, ordinary
display sizes, exact budget boundaries and their neighbors, both branches and
zero/positive/negative callback results. These tests use valid mode storage;
they do not establish equivalent fault timing for malformed pointers or
partially readable objects. The candidate differs in load scheduling and
register allocation.

The channel helper locks two textures through slots 13 and 14, expands 16-bit
555 pixels when the first format is `0x22b` and 565 otherwise, and computes
the mean absolute RGB difference in units of 1/256. Dimensions and format are
read after both locks. A failed first lock returns -1 without unlocking;
a failed second lock unlocks the second texture, as retail does. Successful
calls unlock first then second. Zero dimensions retain the retail NaN result.
The candidate has retail's instructions, frame and x87 sequence; it differs
only in register colouring (see Forms tried).

`tests/test_texture_channel_difference_behavior.py` compares 144,944 native
scenarios. These cover every 16-bit first-pixel value with a distinct partner,
both expansions, nonstandard formats, zero dimensions, padded and odd byte
pitches, identical objects, both lock failures, and callbacks that change
dimensions/format or return negative unlock results. Larger 256-, 512- and
1024-square images exercise accumulation and the actual probe's image size.
The test compares result bits and ordered callbacks, complete texture object
storage, and independently verifies that pixels and surrounding guards remain
unchanged. Negative dimensions and invalid image pointers are outside this
finite validation. There are no external call dependencies; float constants
and complete function bytes are checked with resolved relocations.

Both fixtures script dependencies and map retail only inside private test
executables. They do not test actual DirectDraw surfaces, rendered images or
the source-built game's startup, and neither body is a strict byte match.

```powershell
$env:VC6_ROOT = (Resolve-Path work/vc6sp3-disc).Path
$env:MCM2_EXE = (Resolve-Path work/game/mcm2.exe).Path
python -m unittest discover -s tests -p test_mode_surfaces_behavior.py -v
python -m unittest discover -s tests -p test_texture_channel_difference_behavior.py -v
```

### Forms tried

`CreateModeSurfaces` (26 of 116 kept; retail keeps every mode field and the budget
load in the entry block, VC6 sinks the single-use locals): `if (!..) return
0; return 1` 21, a goto to a failure return 22, an `ok` result local 22 or
14, a budget local (first or top), split declarations, a mode pointer and
extra parentheses 26, a w * h local 6, the sum form 16. Retail has one shared
`return 1` epilogue (the system-surface test jumps back to it); a `return cond ? 1 : 0`
form gives 22 or 21 and does not share it either.
2026-12-07 (strict of 124 / aligned of 51; the canonical form is 26/29): retail
multiplies `width * height` first and keeps it (`mov edi, eax` after the first
`imul`) for the budget term; VC6 multiplies `bitDepth * height * width`, so the
budget term recomputes `width * height`, and it loads `bitDepth` and the budget
after the `hardware` test. A by-value copy of the mode record (with or without
field locals, or with the budget read first) is a block copy, 2/26 (160 bytes);
`if (!CreateFlipChain(..)) return 0; return 1;` with the system path after the
`if` 21/18 (118 bytes); a `required` local beside a budget local is unchanged.

`MeanTextureChannelDifference` 2026-12-07 (strict of 629 / aligned of 205;
was 35/94, 620 bytes): kept 561/182, 629 bytes, frame identical
(`tools/frame_layout.py`). Four changes, each singled out by the bytes
(scores cumulative):
- The sums are added straight into `total`
  (`total += (float)fabs(...)` three times, no `difference` local): this
  alone gives retail's x87 sequence (the green difference kept on the
  stack, the blue one stored) and 59.
- No `width` local: `first->textureWidth` read in both skips and the column
  loop is hoisted into the compiler temporary that holds retail's slot
  (147).
- The two lock results stay `void*` (`firstBits`, `secondBits`) and the
  typed walking pointers are formed after both locks, as in
  Overlay::TintRows; this gives retail's late `mov edi, eax` and the pixel
  pointers in esi/edi.
- Each channel's product is parenthesised (`(b * k) - (a * k)`): only the
  red minuend's node is visible in the bytes (all 64 combinations: 561 with
  it, 532 without); the other five are written the same way for
  consistency (docs/compiler/OPERAND_ORDER.md section 3).

Set-up order: all 5040 orders of the seven set-up statements were
compiled. Exactly the 42 orders with `firstSkip`, `is555`, `b`,
`secondSkip` and `count` in that relative order reach 561 (`a` and `total`
are free); every other order scores at most 560. `is555` ahead of both
skips stays at or below 54 (`first` moves out of ebp), `is555` after both
skips at or below 559, the two skips adjacent at or below 556. The kept
order groups the first texture's lines, then the second's, then the
accumulators.

Left: retail loads mapFormat into edx and the width into edi and keeps the
skips in edx/ebx (reloaded there in the row latch); VC6 gives the first
skip ecx, the width ebx and the second skip edx. Also tried, none closer:
the row advance written in the latch without skip locals (49), the counters
declared before the loops or as `while` loops (560), the pixel locals and
counters in other scopes, `count++` and the pointer increments elsewhere
in the body (flat), and typed lock results (33 to 48 instruction diffs).
2026-12-19: all 120 orders of the five set-up statements after the locks
compiled, best 561 (the kept order).

## Non-local texture memory probe

`PCVideoCard::ProbeNonLocalTextureMemory` at `0x004ca5a0` is complete and
readable in [PCVideoCard.cpp](../src/krusty2/PCVideoCard.cpp), between
`CreateModeSurfaces` and `CreateWindowedSurfaces`. It is exact: authentic VC6 SP3
`/O2 /GR /GX /MT /Z7` emits retail's 486 bytes with relocations resolved.

### Extent and source evidence

The reachable retail CFG covers every byte in `[0x004ca5a0, 0x004ca786)`.
Its final `ret 8` starts at `0x004ca783`; the old 484-byte target stopped
inside this three-byte instruction. Ten NOPs follow before the separate
`CreateWindowedSurfaces` entry at `0x004ca790`. The regression decodes all
reachable branches, checks the complete return, padding and next entry, and
requires the candidate's full COFF auxiliary-symbol extent. No bytes are
trimmed to obtain a match.

The debug allocation records line 1185 and the literal retail path
`D:\aardvark\VC\krusty2\PCVideoCard.cpp` at `0x005714f4`. This supports the
file the body now sits in. The test's validation unit is named
`PCVideoCard.cpp`, and the private comparison checks that file name before
normalizing the path. Method
and field names remain reconstructed names.

### Decoded behavior

The method first writes zero through `value`. With a supplied target, it uses
that target without taking ownership. Otherwise it scans modes for the first
640 by 480, 16-bit entry, calls `SetFullscreenDisplayMode(index, 1)`, and
allocates a `0xbc4`-byte `PCRenderTarget`. Initialization receives this display,
`IID_IDirect3DHALDevice`, the current back buffer, `1`, and the current frame
buffer count. An initializer returning null takes the failure return.

The code zeroes a `0x7c`-byte surface descriptor, sets its size, calls
`FillPixelFormat` using target offset `0x28`, then requests a 128 by 128 surface
with flags `0x1007` and caps `0x20005000`. The DirectDraw call is slot 6;
`GetCaps` is surface slot 14 and `Release` is slot 2. Only a zero HRESULT from
both creation and the caps query can produce return value 1, and only when
caps bit `0x20000000` is set. The surface is released after a successful
creation. A temporary render target is deleted through virtual slot 0 on
ordinary completion; a caller-supplied target is never deleted.

The existing unusual failure behavior is preserved. With no supplied target,
a missing compatible mode or failed mode switch leaves the target null and
faults on its format load at address `0x28`. A null `value` faults on the initial
write. A null allocation is passed to the initializer; the initializer's
behavior then determines whether the call returns or faults. No recovery or
replacement value is invented. Constructor failure runs the placement-delete
cleanup. Later dependency exceptions do not gain new RAII cleanup: the
observed allocation/surface state agrees with retail, including retained
resources. These are caller-body observations, not claims about which failures
a real driver or allocator will produce.

### Functional build review

Mode-surface creation uses the selected display mode's dimensions, depth and
buffer count. Full-screen setup compares the signed frame-chain cost with the
video-memory budget minus two 16-bit frames, then calls `CreateFlipChain`.
Windowed setup calls `CreateSystemRenderSurface`. Both receive buffer count
minus one, and any nonzero success becomes return value 1. The existing
canonical providers supply both dependencies.

`tests/test_mode_surfaces_behavior.py` compiles the validation unit with VC6 SP3 and compares it against hash-pinned retail in 200,448 scenarios.
It checks full display/mode storage, callback arguments and mutations, signed
arithmetic edges and overflow behavior emitted by this compiler, ordinary
display sizes, exact budget boundaries and their neighbors, both branches and
zero/positive/negative callback results. These tests use valid mode storage;
they do not establish equivalent fault timing for malformed pointers or
partially readable objects. The candidate differs in load scheduling and
register allocation.

The channel helper locks two textures through slots 13 and 14, expands 16-bit
555 pixels when the first format is `0x22b` and 565 otherwise, and computes
the mean absolute RGB difference in units of 1/256. Dimensions and format are
read after both locks. A failed first lock returns -1 without unlocking;
a failed second lock unlocks the second texture, as retail does. Successful
calls unlock first then second. Zero dimensions retain the retail NaN result.
The candidate has retail's instructions, frame and x87 sequence; it differs
only in register colouring (see Forms tried).

`tests/test_texture_channel_difference_behavior.py` compares 144,944 native
scenarios. These cover every 16-bit first-pixel value with a distinct partner,
both expansions, nonstandard formats, zero dimensions, padded and odd byte
pitches, identical objects, both lock failures, and callbacks that change
dimensions/format or return negative unlock results. Larger 256-, 512- and
1024-square images exercise accumulation and the actual probe's image size.
The test compares result bits and ordered callbacks, complete texture object
storage, and independently verifies that pixels and surrounding guards remain
unchanged. Negative dimensions and invalid image pointers are outside this
finite validation. There are no external call dependencies; float constants
and complete function bytes are checked with resolved relocations.

Both fixtures script dependencies and map retail only inside private test
executables. They do not test actual DirectDraw surfaces, rendered images or
the source-built game's startup, and neither body is a strict byte match.

```powershell
$env:VC6_ROOT = (Resolve-Path work/vc6sp3-disc).Path
$env:MCM2_EXE = (Resolve-Path work/game/mcm2.exe).Path
python -m unittest discover -s tests -p test_mode_surfaces_behavior.py -v
python -m unittest discover -s tests -p test_texture_channel_difference_behavior.py -v
```

### Forms tried

`CreateModeSurfaces` (26 of 116 kept; retail keeps every mode field and the budget
load in the entry block, VC6 sinks the single-use locals): `if (!..) return
0; return 1` 21, a goto to a failure return 22, an `ok` result local 22 or
14, a budget local (first or top), split declarations, a mode pointer and
extra parentheses 26, a w * h local 6, the sum form 16. Retail has one shared
`return 1` epilogue (the system-surface test jumps back to it); a `return cond ? 1 : 0`
form gives 22 or 21 and does not share it either.
2026-12-07 (strict of 124 / aligned of 51; the canonical form is 26/29): retail
multiplies `width * height` first and keeps it (`mov edi, eax` after the first
`imul`) for the budget term; VC6 multiplies `bitDepth * height * width`, so the
budget term recomputes `width * height`, and it loads `bitDepth` and the budget
after the `hardware` test. A by-value copy of the mode record (with or without
field locals, or with the budget read first) is a block copy, 2/26 (160 bytes);
`if (!CreateFlipChain(..)) return 0; return 1;` with the system path after the
`if` 21/18 (118 bytes); a `required` local beside a budget local is unchanged.

`MeanTextureChannelDifference` 2026-12-07 (strict of 629 / aligned of 205;
was 35/94, 620 bytes): kept 561/182, 629 bytes, frame identical
(`tools/frame_layout.py`). Four changes, each singled out by the bytes
(scores cumulative):
- The sums are added straight into `total`
  (`total += (float)fabs(...)` three times, no `difference` local): this
  alone gives retail's x87 sequence (the green difference kept on the
  stack, the blue one stored) and 59.
- No `width` local: `first->textureWidth` read in both skips and the column
  loop is hoisted into the compiler temporary that holds retail's slot
  (147).
- The two lock results stay `void*` (`firstBits`, `secondBits`) and the
  typed walking pointers are formed after both locks, as in
  Overlay::TintRows; this gives retail's late `mov edi, eax` and the pixel
  pointers in esi/edi.
- Each channel's product is parenthesised (`(b * k) - (a * k)`): only the
  red minuend's node is visible in the bytes (all 64 combinations: 561 with
  it, 532 without); the other five are written the same way for
  consistency (docs/compiler/OPERAND_ORDER.md section 3).

Set-up order: all 5040 orders of the seven set-up statements were
compiled. Exactly the 42 orders with `firstSkip`, `is555`, `b`,
`secondSkip` and `count` in that relative order reach 561 (`a` and `total`
are free); every other order scores at most 560. `is555` ahead of both
skips stays at or below 54 (`first` moves out of ebp), `is555` after both
skips at or below 559, the two skips adjacent at or below 556. The kept
order groups the first texture's lines, then the second's, then the
accumulators.

Left: retail loads mapFormat into edx and the width into edi and keeps the
skips in edx/ebx (reloaded there in the row latch); VC6 gives the first
skip ecx, the width ebx and the second skip edx. Also tried, none closer:
the row advance written in the latch without skip locals (49), the counters
declared before the loops or as `while` loops (560), the pixel locals and
counters in other scopes, `count++` and the pointer increments elsewhere
in the body (flat), and typed lock results (33 to 48 instruction diffs).
2026-12-19: all 120 orders of the five set-up statements after the locks
compiled, best 561 (the kept order).

## Non-local texture memory probe

`PCVideoCard::ProbeNonLocalTextureMemory` at `0x004ca5a0` is complete and
readable in [PCVideoCard.cpp](../src/krusty2/PCVideoCard.cpp), between
`CreateModeSurfaces` and `CreateWindowedSurfaces`. It is exact: authentic VC6 SP3
`/O2 /GR /GX /MT /Z7` emits retail's 486 bytes with relocations resolved.

### Extent and source evidence

The reachable retail CFG covers every byte in `[0x004ca5a0, 0x004ca786)`.
Its final `ret 8` starts at `0x004ca783`; the old 484-byte target stopped
inside this three-byte instruction. Ten NOPs follow before the separate
`CreateWindowedSurfaces` entry at `0x004ca790`. The regression decodes all
reachable branches, checks the complete return, padding and next entry, and
requires the candidate's full COFF auxiliary-symbol extent. No bytes are
trimmed to obtain a match.

The debug allocation records line 1185 and the literal retail path
`D:\aardvark\VC\krusty2\PCVideoCard.cpp` at `0x005714f4`. This supports the
file the body now sits in. The test's validation unit is named
`PCVideoCard.cpp`, and the private comparison checks that file name before
normalizing the path. Method
and field names remain reconstructed names.

### Decoded behavior

The method first writes zero through `value`. With a supplied target, it uses
that target without taking ownership. Otherwise it scans modes for the first
640 by 480, 16-bit entry, calls `SetFullscreenDisplayMode(index, 1)`, and
allocates a `0xbc4`-byte `PCRenderTarget`. Initialization receives this display,
`IID_IDirect3DHALDevice`, the current back buffer, `1`, and the current frame
buffer count. An initializer returning null takes the failure return.

The code zeroes a `0x7c`-byte surface descriptor, sets its size, calls
`FillPixelFormat` using target offset `0x28`, then requests a 128 by 128 surface
with flags `0x1007` and caps `0x20005000`. The DirectDraw call is slot 6;
`GetCaps` is surface slot 14 and `Release` is slot 2. Only a zero HRESULT from
both creation and the caps query can produce return value 1, and only when
caps bit `0x20000000` is set. The surface is released after a successful
creation. A temporary render target is deleted through virtual slot 0 on
ordinary completion; a caller-supplied target is never deleted.

The existing unusual failure behavior is preserved. With no supplied target,
a missing compatible mode or failed mode switch leaves the target null and
faults on its format load at address `0x28`. A null `value` faults on the initial
write. A null allocation is passed to the initializer; the initializer's
behavior then determines whether the call returns or faults. No recovery or
replacement value is invented. Constructor failure runs the placement-delete
cleanup. Later dependency exceptions do not gain new RAII cleanup: the
observed allocation/surface state agrees with retail, including retained
resources. These are caller-body observations, not claims about which failures
a real driver or allocator will produce.

### Forms tried

Retail loads `target` into ebp at entry and keeps it there except inside
the mode loop, where ebp holds 480 and edi 16; it reloads `target` after
the loop. The candidate never saves ebp, so every frame offset is four
bytes off. A dead `if (target) return 0;` after the loop (diagnostic
only, not a candidate) gives one more use of `target` and 433/486 at
retail's size: VC6 then enregisters it as retail does. The rest of that
diff is push order around `FillPixelFormat` and the CreateSurface
arguments. Plausible forms that add a use do not move (2026-11-29):

- 66/490: the `failed` label above the second cleanup; the two cleanups
  through a static inline `DeleteTemporaryTarget(target, render)`;
  `render && !target`; `if (!target) delete render;`; an `hr` result.
- 62/489: `render = target; if (!render)` and
  `RenderTarget* render = target; if (!target)`.
- 77/491: the arms swapped (`if (!target) { loop } else render = target;`).
- Redundant `!target` tests in the loop or the cleanup are folded.

### Functional build review

`tests/test_nonlocal_texture_memory_behavior.py` compiles the actual standalone
candidate object with authentic VC6 and links it unchanged into the native
fixture. The fixture executes that body and a hash-pinned private retail copy;
it patches only the five decoded direct body callees, the constructor-unwind
placement delete, and the native CRT exception dispatcher. Both the retail and
candidate one-state constructor cleanup maps are checked. COM calls and virtual
deletion retain their ordinary ABI. The candidate defines exactly one external
function, imports only its enumerated dependencies, and has no CRT initializer
section. Unused scripted virtual methods fail immediately.

**12,912 scenarios pass**, comparing returns, complete display/target/mode/COM
object storage, ordered call arguments and initialized descriptor data,
callback-time state, resource ownership, C++ exceptions and access violations
(including fault kind and accessed address). Coverage includes:

- Supplied or temporary targets; negative/zero mode counts; first, middle,
  last and absent compatible modes; independent width/height/depth rejection.
- Allocation failure; initializer failure with and without dependency cleanup;
  an initializer returning a different target; positive and negative failing
  HRESULTs; a successful surface call returning null; null DirectDraw storage.
- Both caps-bit outcomes with unrelated caps bits, output aliases into mode,
  display and target fields, a null output pointer, and mutating callbacks.
- Throws at mode setup, allocation, construction, initialization, format fill,
  surface creation, caps query, release and target destruction. Constructor
  unwind is also checked independently for placement delete and deallocation.

The descriptor's zeroed pre-format state, final dimensions/flags/caps,
null-output fault, ordinary success/failure results and selected cleanup paths
have independent assertions in addition to the retail differential comparison.
Only initialized callback payload is read: the caps query's incoming stack
storage and the failed surface call's unwritten output are not sampled.

The scripted boundaries are not a real DirectDraw driver, allocator or target
initializer. The finite cases establish behavior at these interfaces, not
universal equivalence for arbitrary invalid pointers, driver reentrancy, or
end-to-end startup, menus or racing. No private retail bytes or executable
reference code are used by the game build.

Existing source providers for the direct dependencies are
`PCVideoCard.cpp` (`SetFullscreenDisplayMode`), `PCRenderTarget.cpp`
(constructor/initializer), `Tgafile.cpp` (`FillPixelFormat`), `MemTag.cpp`
(debug allocation/placement deletion), and PCVideoCard.cpp (HAL identifier, in its GUID block).
The CRT supplies exception dispatch. This test scripts these boundaries and
therefore does not itself establish their integrated driver behavior.

The complete standalone candidate was first admitted as nonexact in
`config/game_build.json`. Before the game linked, the real link removed its
missing name without introducing another.

```powershell
$env:PYTHONPATH='.'
$env:VC6_ROOT=(Resolve-Path work/vc6sp3-disc).Path
$env:MCM2_EXE=(Resolve-Path work/game/mcm2.exe).Path
python tests/test_nonlocal_texture_memory_behavior.py -v
```

## Partial texture upload probe

[PCVideoCard.cpp](../src/krusty2/PCVideoCard.cpp) holds the complete
provisional `int PCVideoCard::ProbePartialTextureUploads(RenderTarget*)` body,
between `0x004ca9f0` and `0x004caf70`, tagged `//! nonmatching`
([PCVIDEOCARD.md](#pcvideocardprobepartialtextureuploads)
has its entry). The `int`
return is confirmed by the epilogue: retail loads `result` into eax before the
`+0x5bc` store and the single `ret 4`. The
declaration in `PCVideoCard.h` and its caller in `PCGame::ProfileDisplays` use the
same thiscall symbol. Retail starts at `0x004cab00`; the extent is **1129 bytes**.
The only `ret 4` is at `0x004caeae`, followed by a reachable upload-success block
at `0x004caeb1` and a missing-file block at `0x004caf5c`. The latter ends with
the complete five-byte jump at `0x004caf64` back to cleanup. The next function
starts at `0x004caf70`, after seven padding bytes. The native test independently
checks complete decoding and every branch destination, including these tails.

The method name is provisional. Its diagnostic file argument is retail's
`PCVideoCard.cpp`, the unit that holds the body. Compiled with VC6 SP3
`/O2 /GR /GX /MT`, in the unit or alone, it is **1120 bytes with 425 matching
positions** against the complete retail extent (the strict linked census of
2026-12-07 scores it 0.786). It is not a strict match, and no extent is
shortened to accommodate it.

The candidate matches retail instruction for instruction through the mode
search, up to `0x004cac5c`. Three source changes moved it there from 140:
returning `result` (as `void`, VC6 duplicated the epilogue for every jump to
the final store); starting `render` at 0, taking a supplied target in the
then-arm and assigning the created target straight to `render`, so the mode
index, the created target and `render` share ESI and the exhausted loop jumps
to the final store; and placing the temporary-target cleanup after the
`if (render)` block. Remaining: retail homes `this` at `[esp+0x14]` and the
first texture at `[esp+0x18]` and keeps EBX as the zero register throughout;
the candidate swaps those slots and caches the texture in EBX. Retail also
places the `CreateTextureSurface` success arm after the `ret`. Tried without
gain on this form: permuted texture declarations or the first texture declared
at its assignment (unchanged), swapped `CreateTextureSurface` arms (150), one
`FreeFile` after a named `CreateTextureSurface` result (397), an early store
and return on exhaustion (324, adds a return retail lacks).

### Functional build review

The probe loads `partblt.tga`, uses the supplied target or searches for a
640-by-480, 16-bit display mode and creates a temporary target. It creates three
texture objects, attempts a full upload, then tests sixteen 64-by-64 tiles. The
result is stored at display offset `0x5bc`. All seventeen `CreateSurface`
arguments, including signed file dimensions, formats, palette pointers, key and
alpha threshold, are retained. The initial full-upload result must equal 1;
subsequent tile results only need to be nonzero. It releases image, rendered
texture and expected texture in that order. A temporary target is deleted and
the global game's target/display fields cleared; a supplied target is retained.

Some behavior is deliberately unusual because it follows decoded retail:

- The file is loaded before finding a target. If no mode matches, result stays
  1 and the loaded file is not released. Failed target creation can instead
  leave result -3, with the same file ownership behavior.
- A missing file still permits temporary-target creation before reporting -2.
- Failure of the first texture's `CreateSurface` reports -2. The return values
  from the second and third `CreateSurface` calls are ignored. Failure of
  `CreateTextureSurface` reports -4; failed full upload reports -1; a zero tile
  result reports 0.
- Texture allocation returning null faults at the virtual-call boundary. No
  new null checks or recovery paths are added.
- Exceptions after construction do not acquire cleanup absent from retail.
  Existing files, textures, targets and transient global fields can remain live.

The function has four independent constructor-unwind states. Their complete
cleanup funclets are `0x0054cdd0`, `0x0054cde7`, `0x0054cdfe` and `0x0054ce15`,
each 23 bytes, followed by the ten-byte handler at `0x0054ce2c`. The fixture
checks candidate/retail exception-map shape and executes all four constructor
failure paths, including their matching placement deletes.

`tests/test_partial_texture_uploads.py` compiles a validation unit holding the
body after PCVideoCard.cpp's includes as an `/O2` object and a separate `/Od`
fixture with authentic VC6 SP3.
The hash-pinned private retail code and unwind funclets are mapped only inside
the test executable. Only decoded direct dependency calls within those extents
are redirected. Production never maps or calls retail code.

The **26,600 finite scenarios** compare complete game/display/target storage,
texture allocation bytes and ownership, file state, mode records and ordered
call arguments. They record every upload rectangle and the transient global
game display/target pointers at every dependency boundary. The grid covers
supplied and created targets, zero through four modes, matching/nonmatching
modes and setup/initialization failures, missing files, signed dimensions,
pixel depths, each surface-creation return, full-upload return values and every
tile failure boundary. Additional cases exercise null allocations, allocation
and constructor exceptions, and exceptions during initialization, surface
creation, upload testing and release. Exactly **23 C++ exceptions and six access
violations** are observed and asserted. Fault comparisons include exception
code, read/write operation, accessed address and resulting ownership/state;
instruction addresses differ between executables and are not compared.

All allocation, image-loader, target, texture and upload-test dependencies are
scripted. The test does not establish real DirectDraw behavior, file decoding,
rendered pixel correctness or successful game startup. The scripted target
initializer accepts a null receiver to compare that caller boundary; this does
not claim the real initializer can safely do so. Diagnostic source-file paths
are checked before normalization. The finite cases are behavioral evidence,
not a proof for arbitrary dependency side effects or all possible inputs.

The body's game-owned direct dependencies have canonical providers: `LoadFile`, `FreeFile`, `SetFullscreenDisplayMode`, the render-target
and texture constructors, `InitializeRenderTarget`, `TestPartialTextureUpload`,
debug allocation, the HAL GUID and `LpGame`. Its virtual texture operations
use the existing canonical declarations. `TestPartialTextureUpload` itself
depends on the separate channel-difference candidate; validating this probe
does not validate that dependency.

Reproduce with private inputs in PowerShell:

```powershell
$env:VC6_ROOT = (Resolve-Path work/vc6sp3-disc).Path
$env:MCM2_EXE = (Resolve-Path work/game/mcm2.exe).Path
python -m unittest discover -s tests -p test_partial_texture_uploads.py -v
```

### Forms tried

Standalone VC6 SP3 vc6_o2_mt: 425 of 1129 strict positions (candidate 1120
bytes; was 140 of 1145, 423 before 2026-11-28). Matches retail instruction for instruction up to
0x004cac5c. What moved codegen:
- The method returns `result`. Retail leaves it in eax at the single
  `ret 4` (`mov eax, [esp+0x10]` before the +0x5bc store). As `void`,
  VC6 duplicated the epilogue for each jump to the final store.
- `render = 0` with the supplied target taken in the then-arm, and the
  created target assigned straight to `render`. The created target, `render`
  and the mode index then share esi as in retail, and the exhausted loop
  jumps directly to the final store.
- The temporary-target cleanup sits after the `if (render)` block.
- `expected = 0;` before `rendered = 0;` (2026-11-28, 423 -> 425): retail
  stores `[esp+0x30]` before `[esp+0x2c]` in the prologue; the other order
  swapped those two stores. Emu case `pcvideocard_probe_partial_uploads`:
  600 runs, 0 mismatches.
Left: retail keeps `this` at [esp+0x14] and `image` only in memory at
[esp+0x18], with ebx as the zero register throughout. Ours swaps the two
slots and caches `image` in ebx. Retail also places the CreateTextureSurface
success arm after the `ret`.
Ruled out on this form: permuting the image/expected/rendered
declarations, or declaring `image` at its assignment (both unchanged);
swapped CreateTextureSurface arms (150, size 1129); FreeFile once after a
named CreateTextureSurface result (397); braces on the -2 arm (unchanged).
Earlier: `render = 0` inside `if (!render)` (unchanged); an early store and
return on exhaustion (324, adds a return retail lacks).
