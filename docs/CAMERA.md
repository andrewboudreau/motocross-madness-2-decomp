# Camera.cpp

`src/krusty2/Camera.h` / `Camera.cpp`: the base camera that PCCamera and the
follow cameras derive from. The unit evidence is in
[ORIGINAL_UNITS.md](ORIGINAL_UNITS.md) (no `__FILE__` anchor; the file is named
for its class). UpdateMatrices has its own page,
[CAMERA_UPDATE.md](CAMERA_UPDATE.md).

## Class

RTTI `Camera : GameObject : BaseObject`, vtable `0x00550f78`. Camera
introduces primary slots 27-32 and overrides, among others, slots 5, 13 and
18. Slot 27 (TakeScreenshot) is LIBCMT `_purecall` (`0x00534cfe`) in Camera's
vtable, so it is declared pure; PCCamera's version saves the screenshot. The
strict-exact constructor `0x0042e340` and methods confirm the member offsets,
and the class ends at +0x220, where FollowCamera's members begin
([FOLLOW_CAMERA.md](FOLLOW_CAMERA.md)). The names are provisional.

The default near and far planes (`0x00550f6c` and `0x00550f70`, 1.0 and
100000.0) are `.rdata` floats just before Camera's vtable, which suggests they
belong to this unit's constants. GraphicsState.cpp supplies their storage
([GRAPHICS_STATE.md](GRAPHICS_STATE.md)).

## Fields

`viewport` holds the D3DVIEWPORT7 layout: x, y, width and height as DWORDs,
then the depth range as floats. UpdateViewport submits it through the owner's
slot 14. It is `unsigned int` because every reader converts, divides and
compares the first four as unsigned (`fild` with a zero high dword, `shr`,
`ja`/`jb`); only VisibilityClipper::TestBox `0x0052f570` clamps against the
size with signed compares. [NAMING.md](NAMING.md) ("Left numeric") says why
the array is not typed as a structure.
