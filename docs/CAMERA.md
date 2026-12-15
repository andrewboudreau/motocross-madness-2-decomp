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
100000.0) are `.rdata` floats just before Camera's vtable. VC6 emits an
object's plain `.rdata` ahead of its COMDATs, so they open this unit's
`.rdata`, and only its code reads them: Camera.cpp defines them
(GraphicsState.cpp until W4 U5; strong inference,
[GRAPHICS_STATE.md](GRAPHICS_STATE.md#owners)).

## Fields

`viewport` holds the D3DVIEWPORT7 layout: x, y, width and height as DWORDs,
then the depth range as floats. UpdateViewport submits it through the owner's
slot 14. It is `unsigned int` because every reader converts, divides and
compares the first four as unsigned (`fild` with a zero high dword, `shr`,
`ja`/`jb`); only VisibilityClipper::TestBox `0x0052f570` clamps against the
size with signed compares. [NAMING.md](NAMING.md) ("Left numeric") says why
the array is not typed as a structure.

## Functions

Camera.cpp's tagged definitions, in retail order. Every function of the unit
and the vector constants that close it (up to `0x0042f38b`, where
CarProcedural.cpp begins) are strict exact; FOLLOW_CAMERA.md lists them by
slot ([Camera, PCCamera and ShadowCamera](FOLLOW_CAMERA.md#camera-pccamera-and-shadowcamera)).

### Constructor

The last two statements copy the vectors just stored, which is what retail's
register reuse shows (FOLLOW_CAMERA.md's constructor evidence, in the section
linked above).

### UpdateViewport

The height reads the display mode through `owner->targetDisplay` again, so
the current mode's index is loaded a second time, as in retail. Retail keeps
the display-mode table in a register meanwhile; two reads through the
`display` local would share one index load.

### Tick

The inline `Dot` adds the z term last and multiplies b's components into
a's, retail's order in both dot products. Member expressions written out in
place, in any term order, give the wrong x87 operand order.

### LookAt

`up` is a reference for the x and y stores and the first cross product, while
z is stored through the member: that gives the cross product's fld/fmul
operand order (all three stores through the reference score 675/690, none
659/690). The right vector is normalised through
`Vector3Call` (Vector3Call.h), a call of the out-of-line constructor
([VECTOR_CONSTRUCTORS.md](VECTOR_CONSTRUCTORS.md)).

### UpdateMatrices

The radian field of view is cast to float.
[CAMERA_UPDATE.md](CAMERA_UPDATE.md#functional-build-review) has the
diagnosis and the forms tried.

### Disable

An override that only calls GameObject's version, which retail has (slot 4,
`0x00499ad0`). Another class's identical forwarding body shares the address,
outside Camera.cpp's range, so its place in the file is not known.

### SetViewport

The width is stored before y, as retail does.

### The vector constants

The zero vector and the three unit axes
([PHYSICS_MATH.md](PHYSICS_MATH.md#the-vector-constants)). Retail
initialises them after every Camera function, and a dynamic initializer is
emitted where its object is defined ([UNIT_LAYOUT.md](UNIT_LAYOUT.md#rules)),
so they close the file.
