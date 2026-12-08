# overlay.cpp, and the end of Camera.cpp

## overlay.cpp

`src/krusty2/overlay.cpp` and `OverlayIconService.h`, with the class in
`Overlay.h`. Evidence: the overlay.cpp `__FILE__` xref at `0x004b60a2` (line
107) and the Overlay vtable at `0x00555a28`. Two header literals also fall
inside the range: OverlayIconService.h at `0x004b605d` (line 90, an inline
allocation) and ContainerList.h at `0x004b6ab0` (line 59, its inlined Init).

Extent: `0x004b5e20..0x004b6b20`; Palette8.cpp follows at `0x004b6b30`.
OptionProcs.cpp runs to `0x004b5a5d`: the ConfirmRestoreDlg and
OptControlsDlg vtables point there. `0x004b5a60` and `0x004b5d00` are math
helpers with about 20 callers each and no strings, and they are not
attributed. Overlay's COL follows their constant at `0x00555a20`, so
overlay.cpp cannot be ruled out for them.

Exact: 10 calibration cases. These are the Overlay constructor, the
destructor and its deleting wrapper, the setup `0x004b5f50`, slot 14
(draw), the quad layout and clip `0x004b6380`, the colour-key texel copy
`0x004b6880`, and OverlayIconService's constructor and destructors. Retail
calls the OverlayIconService constructor out of line from this unit (the
destructor `0x004b6b10` and its deleting wrapper `0x004b6af0` follow
overlay.cpp's code too); whether it belongs to overlay.cpp or to a file of its
own is not established, nor is the element type of its list (4 bytes).

Source forms needed:
- The constructor clears +0xf8 with `memset`.
- The destructor tests `int count = Release(); if (count == 0)`.
- The setup reads the render target directly ([Attach](#attach)).
- The texel copy walks the rows with `s++`/`d++` pointers.

Overlay.h changes:
- `0x004b6710` returns int, so TrackOverlay.bindings.json now uses its new
  mangled name.
- +0x34 is a TextureMap and +0x3c an OverlayIconService.
- `0x004b6880` takes its colour as `unsigned short`: ChatOverlay `0x0051e910`
  builds the 4444 grey in 16-bit registers and pushes it unextended.

### Tick

Slot 10. It only calls GameObject's Tick, but retail gives Overlay an
override of its own. Retail's copy of this body was folded (/OPT:ICF) into
the identical 13-byte `0x00499ae0` in krustyui.cpp's code, so its place in
overlay.cpp is not known. overlay.cpp defines it after the destructor, as
the class declares it, and tags it `//! retail-quirk`.

### Attach

The setup `0x004b5f50`, exact. It reads the pixel format through
`((RenderTarget*)renderContext)->surfacePixelFormat` directly; through the
`Target()` accessor VC6 allocates the registers differently. overlay.cpp
tags it `//! codegen`.

### RestoreRect

`0x004b6710`, near miss: strict 105 of 365 bytes, 86 of 133 instructions
aligned, equal size (re-measured 2026-12-07), in retail order in
overlay.cpp and tagged `//! nonmatching`. Its instructions are the same, but
the registers are allocated differently. The rectangle is read through a
volatile view for retail's access order; the diagnosis and the forms tried
are in [OVERLAY_RESTORE_RECT.md](OVERLAY_RESTORE_RECT.md#complete-target-and-access-order-repair).
Not taken (2026-12-07): the mutation sweep's four edits (census score
0.475 -> 0.607, strict 105 -> 63; with frame slots and registers masked 36
instructions differ either way). Retail compares `cmp edi, [eax+0x14]`
(`width == overlayTexture->textureWidth`), stores `whole = 0` after the
byte count's call and steps the source before the destination, all as
the source has them; an `int right` local gives retail's 0x18 frame only
by spilling the width, where retail spills the byte count (`[esp+0x10]`
+0x4c, reloaded +0x111).

## Function names

Names given from each function's behaviour (string literals, D3D/DirectDraw
method slots and arguments, callers); the address-derived names they
replace are in Git history. Tier 3 unless the entry says otherwise.

- `0x004b6380` `LayOutQuad`
