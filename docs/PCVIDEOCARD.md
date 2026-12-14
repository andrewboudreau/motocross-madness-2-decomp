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

Exact: 30 calibration cases (23 PCVideoCard, 7 VideoCard). Not exact, in
retail order in PCVideoCard.cpp and tagged `//! nonmatching`:
[CreateModeSurfaces](#pcvideocardcreatemodesurfaces),
[ProbeNonLocalTextureMemory](#pcvideocardprobenonlocaltexturememory),
[ProbePartialTextureUploads](#pcvideocardprobepartialtextureuploads) and
[MeanTextureChannelDifference](#meantexturechanneldifference). Their
behaviour tests, extents and further forms tried are in
[DISPLAY_SURFACE_HELPERS.md](DISPLAY_SURFACE_HELPERS.md) (mode surfaces and
channel difference), [NONLOCAL_TEXTURE_MEMORY.md](NONLOCAL_TEXTURE_MEMORY.md)
and [PARTIAL_TEXTURE_UPLOADS.md](PARTIAL_TEXTURE_UPLOADS.md); each test
compiles its body out of PCVideoCard.cpp. Compiled behind 0..63 prepended
typedefs, the four have the same code at every count, so their differences
are not a declaration-count effect
([VC6_OPERAND_ORDER.md](VC6_OPERAND_ORDER.md) section 2).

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
More forms: [DISPLAY_SURFACE_HELPERS.md](DISPLAY_SURFACE_HELPERS.md#forms-tried).

### PCVideoCard::ProbeNonLocalTextureMemory

`0x004ca5a0`, 486 bytes, to its final `ret 8`. Near miss: strict 430 of 486,
126 of 148 instructions aligned, census score 0.770 (2026-12-07). The mode
search is a guarded do-while (`int i = 0; if (displayModeCount > 0) do ...
i++; while (i < displayModeCount)`), the form SetGDISurfaceVisible's flip
loop has; as a `for` it gave 66 of 490, 109 aligned and 0.646, and a `for`
over a function-scope `i` or a `while` compile to that same code
(`tools/mutation_search.py` found it; with registers and frame slots masked
19 instructions differed, now 9). The body now equals retail's up to the
loop's bottom test: retail branches back with `jl` and jumps out, the
candidate leaves with `jge` and jumps back (+0x6d), where the `for` gave retail's bottom
(`jl` back, `jmp` out) but compared the immediate 0x1e0 and never pushed ebp: a form with
both is the original's and is still to find. After the loop the surface description
takes other registers and schedules the 0x80 store and `add esp, 8` apart
(+0xff..+0x12f).

The shape check (`tools/variant_checks.py 0x004ca5a0`, 2026-12-08) shows the split: the
do-while's bottom is contradicted (`jge out; jmp back` against retail's `jl back; jmp
out`) while its guard (`jle`), counter (`inc; cmp reg`), cached 0x10 and 0x1e0 and
prologue are retail's; the `for` has the bottom with 0x10 alone cached and no ebp.
Fourteen more spellings, none with both:
- the `for`'s code (66 of 490): the `for` over an `i` declared before it, a `while`, a
  guarded `while`, a `for` with a `count` local, a `for` with nested ifs, a `for` that
  `continue`s on a mismatch and a `for` that jumps to the match's actions after it
  (`goto found`);
- the `for`'s registers and loop with other code: a guarded `for` (76 of 498, the guard
  twice), a pointer walking the table beside `i` (65 of 490), a found index set before the
  `break` (75 of 494);
- the do-while's loop: `while (++i < displayModeCount)` and `continue` on a mismatch
  (its code, 430 of 486), the guard and `i` in one block (418 of 486);
- a `for` that only finds the mode, with the actions after it behind `if (i <
  displayModeCount && SetFullscreenDisplayMode(i, 1))` (104 of 486), has retail's loop
  and prologue (`jl` back, 0x10 and 0x1e0 cached, ebp pushed) but leaves the loop through
  that test again (`cmp ecx, edx; jge`), which retail does not have.

The notes on the `for` form: retail keeps `target` in ebp, caches 480/16 in
registers for the mode search and has one more 4-byte local; the flow
(EH-guarded new PCRenderTarget, 128x128 probe surface, caps bit 0x20000000)
is as written. Retail's ebp holds `target` outside the mode loop (reloaded
from its argument slot after it) and 480 inside it; VC6 with the `for` never
pushed ebp. Tried (66 of 490 base):
`if (!target) {loop} else render = target` (77), `render != target` or plain
`!target` before each delete (65-85), `*value = 0` after the `render`
declaration, `render = target` as the initialiser; none puts `target` in a
register. Early-failure forms (70 base): the CreateSurface failure tested
first, with its delete and a goto to `failed` (67, retail's block order
lost) or its own `return 0` (94). More:
[NONLOCAL_TEXTURE_MEMORY.md](NONLOCAL_TEXTURE_MEMORY.md#forms-tried).

### PCVideoCard::ProbePartialTextureUploads

`0x004cab00`, 1129 bytes: the PartialTexBlt driver. Near miss: strict 425
of 1129, 1120 bytes compiled, 286 of 352 instructions aligned (re-measured
2026-12-07). Retail matches it up to 0x004cac5c. Left: the `this` and
first-texture frame slots are swapped, the texture is cached in ebx
instead of keeping ebx as the zero register, and retail places the
CreateTextureSurface success arm after the `ret`. More:
[PARTIAL_TEXTURE_UPLOADS.md](PARTIAL_TEXTURE_UPLOADS.md#forms-tried).

### MeanTextureChannelDifference

`0x004cb330`, 629 bytes with its zero-height cold branch. Near miss: strict
561 of 629, 182 of 205 instructions aligned (re-measured 2026-12-07).
Instructions, frame and x87 sequence match; the set-up block and the row
latch colour the format, width and skips into other scratch registers
([DISPLAY_SURFACE_HELPERS.md](DISPLAY_SURFACE_HELPERS.md#forms-tried)).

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
