# BackgroundImage.cpp

`src/krusty2/BackgroundImage.h` / `BackgroundImage.cpp`. Evidence: the
`__FILE__` literal `D:\aardvark\VC\krusty2\BackgroundImage.cpp`
(`0x00566978`, DebugMalloc/DebugRealloc/delete lines 212, 230, 270) and RTTI
`BackgroundImage : GameObject` (vtable `0x005506d8`, overriding slots 0, 8,
13, 15 and 18 and adding slot 27, the shared `return 1` body `0x004627f0`).
The file runs from `0x00403d50` to `0x00404de0`; Bike.cpp starts at
`0x00405190`. Names are provisional. BackgroundImage.cpp also holds
TrackGameViewOwner::SelectLapGates (`0x00404df0`), the function after
BackgroundImage's last method and before the unit's Vec3 constructor copy
(`0x00404e60`): its ownership rests on its position only.

The object draws a PCTextureMap (+0x2c) behind the scene into its render
target (GameObject+0x18, a PCRenderTarget: +0x08 camera, +0x0c/+0x10 size,
+0x14/+0x18/+0x1c buffered-frame counters, +0x48 back buffer, +0x50 device).
It keeps an off-screen copy of the background (+0x3c, created in slot 8
with the back buffer's surface description) and an array of 0x40-byte
regions (+0x50): a frames-left count, one rectangle per buffered frame, a
pending frame, the frame count when set and an owner value. Each frame it
copies the regions back from the copy (BltFast) and clears their depth
(device Clear), or restores the whole copy when the camera does not cover
the screen. It reads the target camera's Camera members directly:
`viewport[2]`/`[3]`, `viewportClearFrames` (+0x1cc) and
`projectionChangeFrames` (+0x1d0).

Exact (17 calibration cases): the constructor, the destructor and its deleting wrapper,
slots 8, 15 and 18, `0x004040b0` (set image), `0x00404200` (release a
region), `0x00404240` (record a region rectangle, clipped with `?:`),
`0x004042e0` (restore the regions), `0x00404480` (draw an image into a
rectangle), `0x00404700` (copy part of an image to a point, through
PCTextureMap `0x004c7b40`), `0x00404c80` (release the DC), `0x00404cb0`,
`0x00404cd0`, `0x00404d30` and `0x00404da0` (mark every frame dirty; an
unsigned viewport compare).

The region allocator `0x004040f0` and the depth clear `0x004043c0` are
exact. The allocator's failed realloc reaches the search's `return -1` by
VC6 merging the function's trailing `return -1` (after `if (regionTable)
{ ... return regionCapacity - 4; }`) into the earlier one; `goto failed`
or an early return places a second copy at the end. The depth clear's
region loop is a guarded do-while (`int i = 0; if (regionCapacity > 0) do
... while (i < regionCapacity)`), which VC6 leaves unrotated and exits with
retail's `jge; jmp top`.

The constructor's vptr store sits between the -1 and the 1 stores because
VC6 keeps the constant 1 in ecx from the start: `field_0x30 = 1` is the
first body statement, before the zeros, the two -1 stores and the other
two 1 stores. With the 1 stores last VC6 materialises 1 in eax after the
-1 stores and stores the vptr first.

## Functions

### RenderPre3D

`0x00403dc0`, exact. The display mode's height and width are read through
the inline helpers ModeHeight and ModeWidth, so each test indexes the mode
table afresh and loads the camera's field first, as retail does; written
inline, VC6 shares the row address. BackgroundImage.cpp tags the helpers
`//! codegen`.

### CurrentRegionRect

`0x004042e0`, `0x00404480` and `0x00404700` index the current frame's
region rectangle afresh for every field (`CurrentRegionRect`, an inline
accessor): retail reloads +0x50 and the target's frame index after each
global store, which could alias the rectangle. A local rectangle pointer or
reference keeps them in registers and does not match. BackgroundImage.cpp
tags DrawImage (`0x00404480`) `//! codegen`.

### GetDc

The complete DC lookup at `0x004049d0`, near miss: strict 115 of 678 bytes,
179 of 219 instructions aligned, equal size (re-measured 2026-12-07). It sits
in the unit between `0x00404700` and `0x00404c80`, tagged
`//! nonmatching` (it moved in from its sample). The zero register and the
place of the DC return block differ: VC6 caches 0 in edi where retail
stores immediates ([ZERO_REGISTER.md](compiler/ZERO_REGISTER.md)). Its
algorithm is unchanged. [DC-selection evidence](#background-drawing-context-selection) records
complete object preservation, the scratch globals' writable zero storage,
actual strict helper integration and 21,611 native comparisons with
scripted COM boundaries.

2026-12-20: a typedef-prefix scan (k = 0..63 typedefs ahead of the unit,
`tools/sweep_variants.py`, 64 compiles) is flat at 115/678, so no
declaration-count tie moves the zero register; `tools/shift_score.py` 0.730
(census 0.807), no code shift hides a gain. The difference is VC6's
zero-register choice, which no merged tail takes part in
([CROSS_JUMP](compiler/CROSS_JUMP.md) does not apply).

### DrawBackground

Slot 27, the shared `return 1` body `0x004627f0`, an identical-code fold
inside Fog.cpp's span. The unit defines it before RenderPre3D, its caller,
with an `//! order` tag (`BackgroundImageHooks.cpp` until W4 U5, which kept
it apart for the caller's sake; the virtual calls stay calls, and the object
gains only the function). Its evidence is in
[MSZONEINTERFACE.md](MSZONEINTERFACE.md#startup-and-background-default-methods).

## Function names

Names given from each function's behaviour (string literals, D3D/DirectDraw
method slots and arguments, callers); the address-derived names they
replace are in Git history. Tier 3 unless the entry says otherwise.

- `0x004040b0` `SetImage`
- `0x004042e0` `RestoreRegions`
- `0x004043c0` `ClearRegionDepth`
- `0x00404cd0` `ResetPendingRects`

## Background drawing-context selection

### Identity and complete extent

`BackgroundImage::GetDc` supplies the missing DC-selection step beneath dialog
text drawing. The complete strict UIDialog::BeginControlDraw body at
`0x0046ed70` (316 bytes) directly calls it at `0x0046edfa`. BackgroundImage's
class layout, render-target pointer and surface fields are established by the
existing canonical source; semantic member names and original translation-unit
ownership remain reconstructed.

The complete retail body spans **678 bytes**, `0x004049d0..0x00404c75` inclusive.
Its three `ret 28` instructions are at `0x00404c4a`, `0x00404c6b` and
`0x00404c73`; ten NOPs precede ReleaseDc at `0x00404c80`. Every decoded direct
branch stays within this extent. There is no EH registration or switch table.
Three direct calls select existing region/release helpers. Two indirect calls,
at `0x00404c36` and `0x00404c57`, invoke surface GetDC slot 17.

### Functional build review

GetDc sits in its unit, `src/krusty2/BackgroundImage.cpp`, in retail
order (it moved in from its standalone sample).
`tests/test_background_dc_behavior.py` compiles a validation unit holding only
its definition and its two scratch globals (`tools/unit_source.py`). Its algorithm is unchanged. VC6 SP3 `/O2 /GR /GX /MT` emits
**678 bytes with 115 matching positions** after binding both scratch globals.
It remains nonexact, with zero-register allocation and return-block placement
differences. The old 108/606 masked-byte figure was a different metric; it is
not the complete relocation-resolved score.

Before the move, a saved same-path object from baseline `938c7031` and the sample's object had
identical **three nondebug sections and 18 relocations**, including the full
function, data and scratch storage. There are no filename exceptions. The
private reproduction is `work/background-dc36/check_preservation.py`,
`same-path-preservation.json`, `before.obj` and `after.obj`. Only bindings and
source comments changed; no production wrapper or replacement implementation
was introduced.

The sole external requirements are these three existing canonical methods:

| Helper | Retail VA | Complete bytes |
| --- | --- | ---: |
| MarkRegionPending | `0x00404cb0` | 23 |
| SetRegionRect | `0x00404240` | 158 |
| ReleaseDc | `0x00404c80` | 41 |

The retained test proves all three full canonical bodies strict, then compiles
their actual source bodies into an isolated helper object under their original
names. That object must independently pass the same strict comparisons before
execution. Both candidate and reference use these actual helpers. Only the
underlying COM GetDC/ReleaseDC operations are scripted. The complete caller
also remains strict and its emitted source relocation resolves to this method.

### Scratch storage

The sample defines the method's index and rectangle scratch state:

| Source symbol | Retail range | Size |
| --- | --- | ---: |
| g_GetDcRegionIndex | `0x005777a0..0x005777a3` | 4 |
| g_GetDcClipRect | `0x005777a8..0x005777b7` | 16 |

Both retail ranges initially contain zeros in readable, writable `.data`
(characteristics `0xc0000040`). They are **raw-backed bytes**, not the PE
section's zero-fill tail. That observation does not determine their original
COFF section or translation unit. The four-byte gap between the ranges is not
claimed. A private whole-text direct-absolute-reference scan found 15 DWORD
accesses, all in GetDc; this is not proof against possible computed aliases.
The instructions and ranges are retained in `work/background-dc36/global-xrefs.json`.

Ordinary source declarations emit one 20-byte writable `.bss` section: the
rectangle at offset 0 and index at offset 16. The retained test proves exact
size, nonoverlap, zero initialization, section permissions, and absence of
initialization/EH sections. The native fixture checks both globals initially
zero before seeding comparison scenarios. Bindings associate each source
symbol independently with its retail range. No claim is made that source
storage order, inter-symbol gap or final executable layout matches retail.

### Preserved behavior

The method initializes the caller's DC and copy flag before selecting a surface.
When a background copy is valid and frames remain, copyDcNext alternates the
backbuffer and copy surface; only the backbuffer pass decrements frames. With
zero frames, it scans current-frame dirty regions, clips each to the requested
rectangle, and alternates the backbuffer/copy passes using lastDcRegion and
lastDcRegionCopied. Exhaustion resets the region state. The existing helpers
mark pending regions or copy/clamp region rectangles as prescribed.

A null selected surface returns zero. A matching cached surface reuses its DC
without a COM call. Switching surfaces releases the old DC before acquiring
the new one. GetDC's HRESULT is ignored: selecting a nonnull surface returns
one even if GetDC fails, writes null, or leaves its output untouched. The last
case preserves the prior held-DC value unless ReleaseDc has already cleared
it. ReleaseDc ignores its own COM HRESULT and clears its fields after return.
Faults or thrown callbacks retain the stores already performed; no cleanup or
argument validation is added.

### Native evidence and limits

`tests/test_background_dc_behavior.py` compiles the actual standalone candidate
as a separate object and compares it with hash-pinned retail in **21,611 native
scenarios**. It checks the complete CFG, all three direct and two indirect call
sites, real helper/caller bytes, relevant class layouts, scratch storage and
external-symbol closure. Each retail direct-call patch validates its opcode
and original destination before dispatching to the strict source helper.
Retail mapping and patches exist only in the private validation executable.

Every COM boundary and final result compares the complete allocated background
object, target prefix, region table, surfaces, output arguments and both scratch
globals, plus ordered calls, return values and exceptions/fault addresses.
Sequences compare state after every invocation, with up to eight calls. Cases
cover copy/dirty state, signed frame counts, capacities from -1 through 4,
frame indices 0 through 2, region masks, clipping and inverted/empty rectangles,
cached/switching surfaces, positive and negative HRESULTs, written/null/unwritten
DC outputs, callbacks that mutate state, and exceptions at each reached COM
boundary. Twelve alias arrangements include overlapping output integers,
clip/input rectangles, region storage and object fields; invalid-pointer cases
check exact prior state and fault information.

Independent assertions check selected receivers, clipped rectangles, frame
counts, dirty-region helper effects, cache hits without COM calls, release
before acquisition, ignored failures, retained unwritten handles, finite surface
alternation and region exhaustion. Native comparison found no algorithm change
necessary for these contracts.

This is finite source-helper integration with scripted COM surfaces. It does
not exercise real DirectDraw/GDI drawing, complete menus, arbitrary dimensions
or capacities, concurrent/reentrant use, or unrestricted aliasing. The shared
scratch state is preserved; no thread-safety claim or synthetic synchronization
is introduced. Original TU ownership, strict byte identity of GetDc, and a
complete runnable game remain separate questions.

```powershell
$env:VC6_ROOT = (Resolve-Path work/vc6sp3-disc).Path
$env:MCM2_EXE = (Resolve-Path work/game/mcm2.exe).Path
$env:PYTHONPATH = '.'
python -m unittest discover -s tests -p test_background_dc_behavior.py -v
```

Before the game linked, the admitted real link `work/game-build/build-r6snk7xp`
compiled 232 translation units and removed exactly `BackgroundImage::GetDc`:
**311 to 310 unresolved symbols**, with no newly missing names. This does not
establish integrated startup, menus or racing.
