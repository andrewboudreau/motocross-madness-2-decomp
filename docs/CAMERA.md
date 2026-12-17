# Camera.cpp

`src/krusty2/Camera.h` / `Camera.cpp`: the base camera that PCCamera and the
follow cameras derive from. The unit evidence is in
[ORIGINAL_UNITS.md](ORIGINAL_UNITS.md) (no `__FILE__` anchor; the file is named
for its class). UpdateMatrices has its own page,
[CAMERA.md](#camera-matrix-update).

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
([BOUNDINGBOXTREE.md](BOUNDINGBOXTREE.md#out-of-line-vector-constructors)).

### UpdateMatrices

The radian field of view is cast to float.
[CAMERA.md](#functional-build-review) has the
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

## Camera matrix update

### Functional build review

[Camera.cpp](../src/krusty2/Camera.cpp) holds the strict-exact
`Camera::UpdateMatrices` body at `0x0042ee30`, between `0x0042eb10` and
`0x0042f090` as in retail. Its full 492-byte extent ends
at `0x0042f01b`, before four padding bytes; VC6 emits all 492 bytes as retail
(calibration case "Camera slot 28 matrices").
The semantic name is inferred from behavior. The test links a validation unit
holding only this definition (`tools/unit_source.py`).

The five direct calls use the existing `ViewMatrix`, `ProjectionMatrix`,
`IdentityMatrix` and `MatrixMult` providers. Hidden result buffers and by-value
matrix/vector arguments matter here. The routine writes the view, projection,
viewport-scaled projection and screen matrices, then computes focal length
using x87 tangent. The intermediate float cast in the half-angle calculation
and the compiler's actual viewport integer conversions are retained.

`tests/test_camera_update_behavior.py` compiles the complete candidate with
authentic VC6 SP3 and checks the hash-pinned retail body, complete extent and
all five direct dependency calls. Its native fixture compares all camera
bytes and adjacent guards, helper arguments and ordering, intermediate state
at callbacks, exception results and floating-point status.

The scripted lane passes **76,288 cases**. These vary viewport dimensions
through zero, signed boundaries and integers beyond float's exact range;
field-of-view inputs include signed zeros, subnormal values, infinities and
NaNs. Helpers can change camera state or throw at each of the five call
boundaries. This verifies observed finite cases, not every possible invalid
pointer or callback behavior.

An additional **9,216 cases** link the actual `MatrixUtil.cpp`,
`VectorCalls.cpp` and `FastMath.cpp` providers and call `InitFastMath()` first.
Both retail caller and candidate use these same source providers, so this
lane checks their integration and argument contracts. The providers' separate
strict byte checks establish their individual retail matches. Neither lane
constitutes rendering or gameplay testing.

Only the private validation fixture maps retail bytes and redirects decoded
calls. The production build uses the C++ candidate and existing C++ providers.
The fix: the radian field of view passed to ProjectionMatrix carries a
`(float)` cast, `(float)(fieldOfView * 0.017453290f)`, the same cast the
half-angle in the focal-length line needs. It emits nothing, but it adds one
IL unit before the first MatrixMult, and that unit is what moves the
`sub esp, 0x40` into the slot after `mov edi, esp` (a one-store probe anywhere
between the ProjectionMatrix call and the first MatrixMult does the same, two
do not). `(float)((float)viewport[2] / viewport[3])` for the aspect also
gives 492; the field-of-view cast was kept because the function writes the
same cast on the other field-of-view product. The cast is inferred from the
bytes.

### Forms tried before the fix

Camera::UpdateMatrices (0x0042ee30, 492 bytes, 487/492): one
scheduling difference: retail emits `sub esp, 0x40` before the `rep movsd`
that copies the projection matrix (MatrixMult's second argument), VC6 after.
Assigning through a named product, a nested assignment, m[][] stores, the
viewport built by an inline helper and the store order do not move it.
Also unchanged (487): a projection copy (local, Matrix4(...) temporary,
through a pointer or this->), a viewport temporary, `Matrix4 viewport;`
declared apart or at the top, the stores through a float pointer or a
reference, a named 0.5f constant, -viewport(0, 0) for the -0.5 and a block
around the viewport. Chained stores, a projection local assigned after
the viewport, the view matrix built after it and the products nested into
the second MatrixMult call are worse.
The half field of view needs the (float) cast: without it VC6 folds
0.5f * 0.01745329f into one constant, while retail multiplies twice.
0..15 dead initialised int locals at the top of the function leave the `sub esp, 0x40` in place.
In the second MatrixMult both compilers hoist the `sub esp, 0x40` over the
copy of `b`, whose space is left over from the first call; in the first
call `b`'s space comes from `sub esp, 0x28` plus deferred argument pops, and
only retail hoists there. Also worse: building the viewport (identity, or
identity and stores) before the projection (29-40 of 492) and /G6
(42 of 492); a `projection` copy right before the product is inert (487).
Session 18: `Matrix4 viewportScale(IdentityMatrix());` is inert (487) and a
named `Matrix4& screen = screenMatrix[1]` for the second product is worse (350).
2026-11-14: the slot between `mov edi, esp` and `rep movsd` is the address
register's delay slot, and VC6 fills it with a nearby independent
instruction: with a single viewport store left before the product, that
store lands there instead of the `sub esp, 0x40`. Not moved (487 or worse):
dropping the viewport stores, `viewMatrix` as the second operand, one to
eight member stores before, between or after the two products, the product
declared and then assigned, and a named result.
2026-11-28 block-length ruler: the function is one basic block, and exactly
one extra IL unit before the first product (a single `g_probe[0] = 100;` store
at the top, after the view matrix, after IdentityMatrix, between any two
viewport stores or right before the product) gives retail's schedule with
every other instruction identical; 2..29 stores do not. So retail's block is
one unit longer before that point, not a different shape. Forms that cost no
unit (487): viewport copies (`(3, 0) = (0, 0)`, `(3, 1) = (3, 0)`, `(1, 1) =
-(0, 0)`), a `float half` local, `Matrix4 viewportScale;` then assigned, a
`Matrix4*` to it, the viewport matrix from an inline helper (as a local),
`(float)viewport[3]`, a DegreesToRadians(float) helper in the projection, an
aspect helper over (unsigned, unsigned), (float, unsigned), (float, float) or
a divide helper. Too far: a `float aspect` local (two units, 321), `float fov`
(157), DegreesToRadians in tan (427), an (int, int) aspect helper (both
products hoist but the unsigned conversions change, 164), extra (2, 2) or
(3, 3) stores (emit code, 314) and the helper as the call argument (38).

2026-11-28, also 487: `/ (float)viewport[3]`, both viewport reads cast, a
`Matrix4&` alias of the projection (for the assignment or the product).
Worse: named `aspect` or `fov` locals (149-321) and a `viewportScale(2, 2)`
store (311).

```powershell
$env:VC6_ROOT = (Resolve-Path work/vc6sp3-disc).Path
$env:MCM2_EXE = (Resolve-Path work/game/mcm2.exe).Path
python -m unittest discover -s tests -p test_camera_update_behavior.py -v
```
