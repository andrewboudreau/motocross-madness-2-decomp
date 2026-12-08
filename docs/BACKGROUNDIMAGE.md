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
stores immediates ([VC6_ZERO_REGISTER.md](VC6_ZERO_REGISTER.md)). Its
algorithm is unchanged. [DC-selection evidence](BACKGROUND_DC.md) records
complete object preservation, the scratch globals' writable zero storage,
actual strict helper integration and 21,611 native comparisons with
scripted COM boundaries.

### DrawBackground

Slot 27, the shared `return 1` body `0x004627f0`, an identical-code fold
inside Fog.cpp's span. The unit defines it before RenderPre3D, its caller,
with an `//! order` tag (`BackgroundImageHooks.cpp` until W4 U5, which kept
it apart for the caller's sake; the virtual calls stay calls, and the object
gains only the function). Its evidence is in
[STARTUP_DEFAULT_METHODS.md](STARTUP_DEFAULT_METHODS.md).

## Function names

Names given from each function's behaviour (string literals, D3D/DirectDraw
method slots and arguments, callers); the address-derived names they
replace are in Git history. Tier 3 unless the entry says otherwise.

- `0x004040b0` `SetImage`
- `0x004042e0` `RestoreRegions`
- `0x004043c0` `ClearRegionDepth`
- `0x00404cd0` `ResetPendingRects`
