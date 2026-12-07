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

## Camera.cpp, the remaining functions

Camera.cpp ends at `0x0042f38b`, before CarProcedural.cpp. Its last three
functions are now exact:
- `0x0042f0e0` (`SetViewportWidth`) sets the viewport x and width. The height is the width
  times +0x1b8, which is now typed float.
- `0x0042f190` sets the viewport. Retail stores the width before y.
- `0x0042f210` (`GetViewportRect`) returns the viewport rectangle.

So are its eight kVec3 `$E` (`0x0042f250..0x0042f38b`). That is 11 more
calibration cases.

Also exact: slot 10 `0x0042e690` (distance moved and angle turned since the
last frame, then the field-of-view and viewport-width keys; its two dot
products need an inline `Dot(a, b)` returning `a.z*b.z + (a.x*b.x +
a.y*b.y)`, while plain member expressions in any term order get the x87
operand order wrong), `0x0042e930` (`SetFieldOfView`) and `0x0042e9b0` (the frame setter,
whose roll and fov arguments are `const float*`) and `0x0042e550` (the
viewport setup; retail reads the display-mode index again for the height,
which VC6 does when the height goes through `owner->field_0x04` and the
width through the `display` local). The kVec3
statics sit at the end of Camera.cpp because the `$E` code follows every
Camera function.

Slot 29 `0x0042eb10` (690 bytes) is strict exact: it aims the camera at a
point (returns `int`: 0 when the point is the position). Up becomes (0, 1,
0), forward the direction normalised through the out-of-line dot
`0x0040ae30`, right = up × forward normalised through the `0x00404e60`
constructor copy (the x axis when looking straight up or down) and up =
forward × right. The first cross product's fld/fmul operand order needs an
`up` reference to +0x188 used for the x and y stores and as the cross's
first argument, with z stored through the member (all three stores through
the reference give 675/690, none 659/690).

Slot 28 sits in `Camera.cpp` between `0x0042eb10` and `0x0042f090` and is exact:

- Slot 28 `0x0042ee30` (492 bytes, exact) rebuilds the matrices: view =
  `ViewMatrix(+0x170, +0x17c, +0x188, +0x194)`, projection =
  `ProjectionMatrix(+0x1bc, +0x1c0, fov +0x16c in degrees, width / height)`,
  +0x12c = `MatrixMult(viewport, projection)` with the viewport scale (0.5,
  −0.5, offset 0.5, 0.5), +0xec = that times the view, and +0x198 = half
  the viewport width / tan(fov / 2) (a float; Camera.h now types +0xec as
  two matrices). The half angle needs a `float` cast: VC6 folds
  `fov * 0.5f * k` into one constant, retail multiplies twice. The radian
  field of view passed to ProjectionMatrix carries the same cast; without
  it one `sub esp, 0x40` lands after a `rep movsd` (487/492).

The body is in the functional source build after [native state, call-contract and source-provider integration checks](CAMERA_UPDATE.md#functional-build-review).
Rendering and gameplay still require runtime validation.

## Function names

Names given from each function's behaviour (string literals, D3D/DirectDraw
method slots and arguments, callers); the address-derived names they
replace are in Git history. Tier 3 unless the entry says otherwise.

- `0x004b6380` `LayOutQuad`
