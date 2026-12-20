# VisibilityQuadTree.cpp

The scene's object tree, `VisibilityQuadTree`: a QuadTree that is also a
GameObject. Each frame its nodes' walk gathers the ones inside the view
frustum, and a debug toggle draws their boxes. The unit also holds the
clipper's frustum tests and projections, which other units call
(`src/krusty2/VisibilityQuadTree.cpp`, `src/krusty2/VisibilityQuadTree.h`).
Every function matches retail except VisibilityClipper::TestBox.

## Unit

The `__FILE__` string confirms the unit; TestBox and its corner array moved
in from a sample ([UNITS.md](UNITS.md)). The slices that
joined other units to it have their own docs:
[VISIBILITYQUADTREE.md](#visibility-call-connections) (the clipper's
methods), [VISIBILITYQUADTREE.md](#shared-visibility-clipper-pointer) (the
clipper pointer), [VISIBILITYQUADTREE.md](#frozen-visibility-camera-lifecycle)
(the frozen camera) and [VISIBILITYQUADTREE.md](#visibility-control-storage)
(the debug toggles and the query time). [NAMING.md](NAMING.md) has the
names' evidence, among it the render context and the camera the walks read.

## Class

From RTTI and the bytes (tier 1):

- `.?AVVisibilityQuadTree@@` derives from QuadTree (mdisp 0) and GameObject
  (mdisp 0x874), plain inheritance. The primary vtable `0x00558dfc` at
  offset 0 has QuadTree's two slots; the secondary vtable `0x00558d8c` at
  0x874 has GameObject's 27. QuadTree is 0x874 bytes (Quadtree.h), so
  GameObject sits right behind it.
- `.?AVVisibilityQuadTreeNode@@` derives from QuadTreeNode, vtable
  `0x00558e08`. The node declares no destructor: its deleting destructor
  `0x0052d530` calls the core `0x0052d550`, a jump to QuadTreeNode's
  `0x004dd0c0`.
- The constructor `0x0052d340` inlines QuadTree's (there is no out-of-line
  QuadTree constructor) and calls GameObject's constructor `0x00468ca0` on
  this+0x874.

## Data

### The file statics

The unit's `.CRT$XCU` entries 340-347 run in this order: an empty static
(`0x0052d2c0`), the frozen camera (`0x0052d2e0`), the query timer
(`0x0052d320`), Math3D.h's four vectors (`0x0052fdc0..`) and a second empty
static (`0x0052f080`, after RenderPost3D in the code, where the source
defines it). The empty statics' addresses never appear in the code, so
their types are unknown; a type with an empty user constructor reproduces
their initializers. VisibilityQuadTree.cpp tags `UnknownVisibilityStatic`
`//! codegen`.

### The clipper object

`g_visibilityClipper` (`0x00575a98`, initialised `.data`) holds `0x0068acd4`,
the address of a `.bss` object no method reads fields from
([VISIBILITYQUADTREE.md](#shared-visibility-clipper-pointer)). Best
guess: that object is the second empty static (its initializer `0x0052f080`
is a bare return), a VisibilityClipper. The class has no constructor, so the
source's VisibilityClipper static does not reproduce that initializer.
Every caller loads ecx from the pointer and the methods are thiscall;
CullQuad keeps ecx intact to pass it on to CullPolygon. The methods lie
between that initializer and the Math3D.h vector initializers (`0x0052fdc0`), so
they are this unit's (strong inference from the code range). TestBox's matrix
is camera+0xec; its seventh argument is never read, but its callers pass an
address there (`lea` at `0x00443d74` and `0x004822f2`), so it is a pointer.

### VisibilityClipPoint

Retail reserves 0x20 bytes for a clip-space point in ProjectPoint,
ProjectVertices and SphereInFrustum, and `s_boxCorners` is eight of them; the
last four floats are never used. VisibilityQuadTree.h tags the unused member
`//! codegen`.

## Functions

### VisibilityClipper::TransformVectors

`0x0052f0a0`, exact. Accumulating `t += ...` statements keep retail's x, z, y
term order; VC6 reorders a single sum expression (the term order of
a + b + c does not follow the source). VisibilityQuadTree.cpp tags it
`//! codegen`.

### VisibilityClipper::ProjectVertices

`0x0052f190`, exact. The x87 operand order of the twelve products follows
the age of their leaves ([OPERAND_ORDER.md](compiler/OPERAND_ORDER.md)):
`vertex`, a local copy of the vertex cursor, makes the vertex components
newer than the matrix parameter's elements; the parenthesised x sum and the
second matrix name (`matrix`) used by the row-0 terms of y and z give
retail's order in every product. VisibilityQuadTree.cpp tags it
`//! codegen`.

### VisibilityClipper::TestBox

`0x0052f570`, near miss: strict 1000 of 1358 bytes, 388 of 464 instructions
aligned, 1353 bytes compiled (re-measured 2026-12-07). VisibilityQuadTree.cpp
tags it `//! nonmatching`. Not taken (2026-12-07): the first corner's y scale
written `corner->y * ((float)camera->viewport[3] * inverse)`, the form the
loop's x scale has, which the mutation sweep scored 0.816 -> 0.882 (strict
984, 419 aligned). The first corner's own instructions are the same in both
forms; the gain is in the screen-rectangle loop after them, and a copy of a
corner field into a new local, which no one would write, gives almost the
same gain (0.880). Griddraw.cpp and D3DIMSoultreeShadow.cpp call this
body directly, as retail has a single function.

Retail rounds the screen rectangle with its inline-asm fistp helper (current
rounding mode, round-to-nearest-even; `0x0052f92a..0x0052fa17`;
FloatToIntFistp.h, [INLINE_ASM.md](compiler/INLINE_ASM.md#inline-asm-float-to-int-helper)),
which also gives the body its EBP frame. A box corner near or behind the eye
plane (small or negative w) projects outside int, or to an infinity or NaN
when w is 0, where the 32-bit store gives 0x80000000.

Compared with retail instruction by instruction, the outcodes, the trivial
accepts, the shared-bit reject, the projection, the clamp and the viewport
offset agree. With the split arrays and the parenthesised x scale, 0 of 6000
runs of `tools/emu_cases/visibility_testbox.py` differ under 53- and 24-bit
precision.

The source shapes that give retail's code:

- The centre's trivial accept sums each row's z term first and tests x, then
  y, then z on the unrounded sums.
- The corner products sit in twelve two-float arrays, written in retail's
  straight-line order, rather than one `px[4][2]`: with one array VC6
  reassociates the corner sums as x+z+y, which rounds differently from
  retail's x+y+z under 24-bit precision (`tools/emu_cases/visibility_testbox.py`).
- The corner outcode is written out in the loop on `s_boxCorners[i]`. An
  inline taking floats by value copies w and x to temporaries; one taking the
  point keeps a corner pointer at .w, where retail indexes from .y.
- One `code` serves the centre and corner tests (retail's frame 0x68 and the
  zero in esi).
- The camera's viewport size is read per use, and the clamp is written back
  into screenRect before the origin offset. Reading the height per use lets
  VC6 reassociate the corner y scale to (h * inverse) * y, which differs under
  24-bit precision (86 of 1000 runs); the parenthesised (h * y) * inverse
  keeps retail's order. The clamp compares signed, as retail does.

What remains is in the screen-rectangle loop and the clamp. Retail steps a
pointer at `s_boxCorners[i].x` with a signed compare against `0x0068acc8`.
It copies each corner value into the helper's argument through the FPU
(`fld; fstp`), reusing the dead matrix and extent argument slots, where VC6
gives an integer move. It compares as `r >= viewport` with the viewport size
as the default, and orders the px/py frame arrays the other way.

Forms tried on 2026-11-29 (none kept):

- `s_boxCorners[i]` indexed directly in that loop: retail's .x base and
  signed compare; strict 999, aligned 440/464.
- The same, with the clamps written `viewport < r ? viewport : r`: aligned
  444/464, but strict 998 (the code is 1 byte short, so the bytes after it
  shift). Still left: the four integer-move argument copies, the cmp operand
  order and the px/py frame-slot swap.
- A `for (corner = ...; corner < &s_boxCorners[8]; corner++)` loop: strict
  1107/1361, but only by position. It compares with an unsigned jb, while
  retail's signed jl shows an int index, and it is 3 bytes longer.
- Locals for the projected x/y; an inline range-extend helper by value or
  reference; locals for the clamped edges. All of these are worse (strict
  586 to 984).

2026-12-20 (census 0.816; match_one strict 1000 of 1358, 1353 bytes):
retail's width clamp keeps the viewport as the default. The two upper clamps
written as `if (r > viewport) r = viewport;` or with `>=` give 982 at 1334
bytes. The `>=` ternary with the viewport first scores the current 1000. No
form gives retail's branch, and it stays.

### VisibilityClipper::SphereInFrustum

`0x0052fbb0`, exact. `side` is taken before the depth is computed: VC6 homes
`depth` and `nearDepth` in the dead camera and center argument slots in the
order of the arguments' first use, and the address of the side-plane column
is the camera's first use ([FRAME_LAYOUT.md](compiler/FRAME_LAYOUT.md)).
VisibilityQuadTree.cpp tags it `//! codegen`.

## Visibility control storage

`src/krusty2/VisibilityQuadTree.cpp` defines three mutable four-byte cells
that its debug drawing, key handler and query use. Their retail addresses lie
in the writable `.data` section's zero-filled virtual tail (`.bss`); none has
file-backed initial bytes.

| Cell | Retail address | Decoded use |
| --- | --- | --- |
| `g_visibilityQueryTicks` | `0x0068ab88` | Stores the clock difference around the query and supplies profiling reads |
| `g_visibilityDebugDraw` | `0x0068ab9c` | Updated to `1 - value` for input code `0x44`; gates debug drawing |
| `g_visibilityFreeze` | `0x0068aba0` | Updated to `1 - value` for input code `0x57`; selects the saved camera |

The names are provisional. The unit is strong inference: all three cells lie
inside VisibilityQuadTree.cpp's own `.bss` block, between statics the unit
defines and binds. The query cell follows the frozen camera
(`0x0068a968`..`0x0068ab87`) and precedes the query timer at `0x0068ab90`;
the two toggle cells follow the timer and precede `g_collisionQuadTree`
(`0x0068aba4`) and the unit's Math3D.h vectors (`0x0068aba8`..). They are
separate globals, not a recovered contiguous structure. Until W4 U5 they were
defined in a file of their own, `VisibilityControlState.cpp`; the unit now
defines them where it declared them `extern`, before their first user.

The exhaustive encoded-address scan finds nine references:

| Cell | Operand addresses |
| --- | --- |
| Query ticks | `0x52ef99`, `0x52efc2`, `0x52f02d` |
| Debug draw | `0x52e3b1`, `0x52eee0`, `0x52eeed` |
| Freeze | `0x52ef11`, `0x52ef1e`, `0x52ef5c` |

Every reference belongs to one of three complete, independently strict source
consumers: debug drawing at `0x52e3b0` (148 bytes), OnControlPress at `0x52eec0`
(135 bytes), and PrepareGeometry at `0x52ef50` (252 bytes). Their declarations,
instructions and destination bindings are unchanged. The regression retains
all nine DIR32 destinations and the actual read/write sequences. It also
checks the camera copy's 0x88 DWORD count and the per-frame query's explicit
`-0x874` receiver adjustment; it does not collapse the secondary GameObject
base into the primary QuadTree pointer.

In the unit's authentic VC6 object the three are public definitions in its
`.bss` section, at offsets VC6 chooses; no code section changed when they
moved in.

`tests/test_visibility_control_state.py` checks PE section flags and zero-fill
extent, complete explicit address coverage, all three full strict consumers,
and the three definitions in the unit's `.bss`. This is storage and
instruction evidence; it does not execute keyboard events, camera freezing,
scene queries or rendering. The explicit address scan does not exclude
possible indirect uses.

```powershell
$env:VC6_ROOT=(Resolve-Path work/vc6sp3-disc).Path
$env:MCM2_EXE=(Resolve-Path work/game/mcm2.exe).Path
$env:PYTHONPATH='.;tests'
python -m unittest test_visibility_control_state -v
```

## Shared visibility clipper pointer

The units that read the visibility clipper use one declaration,
`VisibilityClipper* g_visibilityClipper` (VisibilityClipperGlobal.h), for the
retail pointer cell at `0x00575a98`.

`VisibilityQuadTree.cpp` defines the cell. The cell lies in that unit's `.data`, after
its `__FILE__` literal (0x00575a3c) and before wrecker.cpp's (0x00575ab8). Its
target 0x0068acd4 lies between the unit's `kVec3XAxis` and `kVec3YAxis` in
`.bss`. The definition points it at an empty file-static `VisibilityClipper`.
That type is a best guess: retail gives the object no size, and no method reads
its fields. The definition is one `.data` section and one relocation in the
unit's object.

The retired pointer types are `D3DIMShadowClipper`, `CubeVisibilityClipperView`,
`EcoVisibilityClipperView`, `FollowCameraVisibilityClipperView`,
`GridVisibilityClipper`, and `OverlayVisibilityClipperView`. The last view used the variable
name `g_UnknownGlobal575a98`; the other five used `g_visibilityClipper`.
All now import `?g_visibilityClipper@@3PAVVisibilityClipper@@A`.
Shared pointer storage alone did not prove their type identity. The Cube,
FollowCamera and Overlay views lost their last users when their calls moved to
`VisibilityClipper` methods (docs/VISIBILITYQUADTREE.md#visibility-call-connections), and their
declarations are gone. EcoSystem calls `VisibilityClipper::SphereInFrustum`
`0x0052fbb0` directly; its view and link alias are gone too.

### Pointer and receiver evidence

The retail writable `.data` cell contains `0x0068acd4`. An all-byte scan of the
pinned retail image finds exactly 46 encoded references to `0x00575a98`, all
decoded as `mov ecx, [0x00575a98]`. The retained test checks every instruction
and its subsequent direct call. The consumers include CubeDraw, FollowCamera,
TrackOverlay, EcoSystem, Griddraw, the shadow source and VisibilityQuadTree.
This establishes the direct pointer loads and receiver bits; it does not
exclude arbitrary indirect writes.

Calls already using the canonical clipper methods keep their existing
boundaries. Griddraw's three box tests now call `VisibilityClipper::TestBox`
directly; the `GridVisibilityClipper` view and its forwarding bring-up are
gone, and Griddraw.obj changes only those three relocations' symbol name. There are no new method
joins, wrappers, pointer adjustments or copied object storage. The complete
object comparison checks those casts generate the same instructions and call
destinations.

`VisibilityClipperGlobal.h` contains only the forward declaration and extern
pointer. Headers which only share that pointer include this narrow declaration;
code requiring the class methods continues to include `VisibilityClipper.h`.
The class declaration and layouts are unchanged. This distinction matters to
VC6: exposing the full class through all these headers exchanged two relocation
targets in Terrain's 3,173-byte rendering method. The narrow dependency restores
both original targets and every byte. That exchange is not an accepted
normalization or partial-match exception.

### Storage remains unresolved

`0x0068acd4` lies in the zero-filled tail of the writable retail section. The
neighboring vector initializers finish at `0x0068acd4` and begin at
`0x0068acd8`. This leaves a four-byte interval, but does not establish the
object's size, padding or construction identity.

The nearby CRT entry at `0x00566570` points to a five-byte jump at `0x0052f080`
and a one-byte return at `0x0052f090`. It supplies no receiver address, store or
registration that independently identifies the object at `0x0068acd4`.
The image has no COFF symbols or relevant relocation/debug directory to supply
the missing size and ownership evidence. An empty constructor or fieldless
method declarations therefore do not justify a one-byte singleton, four-byte
substitute, or null pointer definition. The canonical pointer remains an
undefined external in every affected object.

### Retained verification

`tests/test_collision_connections.py` compiles the actual sources with
authentic VC6 SP3 and checks:

- 353 complete strict calibration/physics comparisons.
- Ten complete canonical and sample objects: 940 nondebug sections and
  4,589 relocations, including Terrain's 87 sections and 528 relocations.
- All section flags, complete payloads, relocation types/addends and defined
  target section/offset identities. External identities change only under the
  six enumerated pointer-name substitutions.
- Every applicable compiled pointer load, all 46 retail loads and direct call
  destinations, the initialized retail pointer, and the still-undefined
  canonical import.

The object pins were derived from the published pre-change objects and checked
against independently compiled final objects. Only recognized complete source
filenames are made portable between checkout paths. The previous visibility
regression's seven pins were likewise checked against their old values before
applying these same six names; their bytes, extents and relocation destinations
did not change. The existing TrackOverlay sample's genuine include repair was
already part of the published baseline, rather than a new prerequisite here.

Terrain's older named-relocation fingerprint also needed a narrow correction:
the Load EH label changes from `$L6170` to `$L6172`, still targeting section 29
`.text$x+182` with zero addend. The published game object, final game object and
fresh test-profile object preserve all 85 sections and 517 relocation
destinations, including the complete handler. Only that named digest and its
explanation change; QueryGround's fingerprint and the fingerprint format remain
unchanged.

The previous method-boundary regression also passes: 217 strict comparisons,
six complete objects and 66,845 native cases (including 432 access faults).
Those finite method tests execute the actual clipper helpers, including
`CullPolygon`; their prepared-storage and masked-FP limits remain documented in
[VISIBILITYQUADTREE.md](#visibility-call-connections). This pointer declaration
slice adds no new native simulation, global constructor or integrated renderer
claim.

Before the game linked, the isolated real source build compiled all 251
translation units and reduced the unresolved-name count from **256 to 250**,
removing exactly the six obsolete pointer names with no additions. The
subsequent rectangle index storage slice is separate.

```powershell
$env:PYTHONPATH='.;tests'
$env:VC6_ROOT=(Resolve-Path work/vc6sp3-disc).Path
$env:MCM2_EXE=(Resolve-Path work/game/mcm2.exe).Path
python -m unittest test_collision_connections test_ecosystem_connections -v
```

## Frozen visibility camera lifecycle

The camera snapshot at retail `0x0068a968` now uses the existing `PCCamera`
constructor and implicit destructor. `VisibilityQuadTree.cpp` defines the actual
`PCCamera` object; the control handler copies the current camera over it with a
0x220-byte `memcpy` and the preparation method queries through it as a `Camera*`
(the former `VisibilityCamera` record is retired; see docs/NAMING.md). This connects
two missing lifecycle names; it introduces no new storage or handwritten
constructor/destructor implementation.

### Identity and storage

The raw PCCamera complete-object locator at `0x0055e190` has object offset zero,
type descriptor `0x00566b48` names `.?AVPCCamera@@`, and primary table `0x00555da4`
points back to that locator. PCCamera, Camera, GameObject and BaseObject base
records all have `mdisp=0`, `pdisp=-1`. Authentic VC6 layout checks establish
`sizeof(PCCamera)==sizeof(Camera)==0x220`, the context pointer at `+0x18`
and eye position at `+0x170`. This supports the primary-pointer boundary without
asserting that every provisional field or camera-like object has the same C++ type.

The entire `0x0068a968..0x0068ab88` range lies in writable PE zero-fill storage.
Retail references the base explicitly at four sites: constructor setup, destructor
setup, the snapshot destination, and selection of the frozen snapshot. The scan
covers encoded addresses, not arbitrary indirect accesses.

The lifecycle has direct instruction evidence:

| Operation | Retail body | Behavior |
| --- | --- | --- |
| CRT entry | `0x00566558` | Points to initializer thunk `0x0052d2e0` |
| Initializer thunk | `0x0052d2e0`, 10 bytes | Calls construction, then registers cleanup |
| Construction | `0x0052d2f0`, 13 bytes | Passes flags `1`, receiver `0x0068a968`, calls `0x004bed80` |
| Registration | `0x0052d300`, 12 bytes | Registers `0x0052d310` through actual `atexit` |
| Cleanup | `0x0052d310`, 10 bytes | Loads the same receiver and jumps to `0x004624d0` |
| PCCamera constructor | `0x004bed80`, 25 bytes | Calls Camera construction, installs primary table `0x00555da4`, returns the receiver, `ret 4` |
| Implicit destructor | `0x004624d0`, 5 bytes | Jumps to the existing Camera destructor `0x0042f020` |

The complete 135-byte control handler copies `0x88` DWORDs into the snapshot. The
complete 252-byte preparation method selects that same address when freezing is
active. The copy includes vptr, ownership and file-related fields, exactly as
retail does; this connection does not add new ownership or cleanup rules.

### Compiler and preservation evidence

`tests/test_camera_connections.py` checks 44 complete strict bodies: all 41
registered VisibilityQuadTree targets, its newly emitted implicit destructor, and
the constructor/destructor in the actual PCCamera provider. The compile-only
layout fixture also checks the unchanged primary conversion and selected offsets.
No constructor or destructor is replaced by a test stub.

All 87 original nondebug sections and 341 relocations retain their raw bytes,
flags, addends and destinations under these exact names:

- `??0VisibilityCamera@@QAE@H@Z` → `??0PCCamera@@QAE@H@Z`
- `??1VisibilityCamera@@QAE@XZ` → `??1PCCamera@@UAE@XZ`
- `?g_frozenCamera@@3UVisibilityCamera@@A` → `?g_frozenCamera@@3VPCCamera@@A`

There is one explicitly checked definition-resolution change: cleanup's destructor
reference now targets the canonical implicit destructor emitted in this object.
Its new COMDAT section contains the exact five-byte jump plus eleven alignment
NOPs, with one relocation to Camera's destructor. The resulting object has 88
sections and 342 relocations. This is not a rename-only whole-object claim.

The retained test verifies the complete current object, then reverses only that
proven cleanup resolution and removes only the fully checked new COMDAT to compare
against the complete prior-object pin. BSS remains 620 bytes, with the camera at
`+64`; the same eight `.CRT$XCU` entries remain in the same order. There is no new
initializer or private header storage.

The existing visibility, clipper-global and EcoSystem object pins were independently
reproduced before updating only their VisibilityQuadTree entries. Their focused
regressions pass: 214 strict checks and 66,845 visibility cases; 345 strict checks
and 46 clipper pointer loads; 120 strict checks and 13,347 QuadTree Insert cases.
These native suites cover their documented operations, not this camera lifecycle.

### Runtime boundary

This slice proves source linkage, storage and complete retail lifecycle bytes. It
does not claim native execution of full camera startup or teardown. A private
actual-source link probe reached the broader virtual-method dependency graph:
adding real Game, rendering, input and TGA providers exposed unrelated unresolved
startup/display methods and `WriteTga`. No substitute camera methods were supplied
to force a successful executable. The compile-only layout fixture constructs no
objects. The provisional record casts describe the preserved VC6 memory boundary,
not portable equivalence of the complete classes.

The independent Terrain camera at `0x0068a090` is unchanged. Its proposed header
connection altered strict relocation ordering in Terrain's draw method and was
not included here.

Before the game linked, the isolated game build compiled all 258 translation
units and reduced unresolved names from 230 to 228, removing exactly the two
visibility camera lifecycle names with no additions.

```powershell
$env:PYTHONPATH='.;tests'
$env:VC6_ROOT=(Resolve-Path work/vc6sp3-disc).Path
$env:MCM2_EXE=(Resolve-Path work/game/mcm2.exe).Path
python -m unittest test_camera_connections test_ecosystem_connections test_collision_connections test_ecosystem_connections -v
```

## Visibility call connections

Five existing method imports now use `VisibilityClipper`, whose implementation
was already present in `src/krusty2/VisibilityQuadTree.cpp`. This joins
cube-face visibility, follow-camera projection and racer-name projection to the
same source methods. It does not supply the still-missing clipper global storage
or establish that the game can render a frame.

| Previous declaration | Existing method | Complete retail extent | Strict caller and direct site |
| --- | --- | --- | --- |
| `CubeVisibilityClipperView::TransformPoints` | `VisibilityClipper::TransformVectors` | `0x52f0a0`, 156 bytes | `DrawableCube::MarkVisibleCells`, 398 bytes; `0x43e43b` |
| `CubeVisibilityClipperView::CanFaceCamera` | `VisibilityClipper::TestDot` | `0x52f140`, 72 bytes | same caller; `0x43e3c1` |
| `CubeVisibilityClipperView::IsQuadOnScreen` | `VisibilityClipper::CullQuad` | `0x52f4d0`, 155 bytes | same caller; `0x43e46e` |
| `FollowCameraVisibilityClipperView::ProjectPoint` | `VisibilityClipper::ProjectPoint` | `0x52f340`, 389 bytes | `FollowCamera::SteerToKeepPointsOnScreen`, 780 bytes; `0x463754` |
| `OverlayVisibilityClipperView::ProjectPoint` | same `ProjectPoint` | same 389 bytes | `NameOverlay::Render3D` (slot 14), 654 bytes; `0x519300` |

`CullQuad` calls the existing complete 234-byte `CullPolygon` at `0x52fac0`.
All five provider bodies and the three affected callers remain strict with
relocations resolved. No provider body, argument evaluation order or temporary
lifetime changes in this slice.

### Receiver and argument evidence

The five sites load ECX from the same retail pointer cell, `0x575a98`. The
selected methods do not access receiver fields; `CullQuad` forwards the unchanged
receiver to `CullPolygon`. `VisibilityClipper` remains a provisional source view,
not a newly recovered RTTI identity. Its existing class declaration moves
verbatim into `VisibilityClipper.h`, with forward declarations for argument
records. The original header includes that one declaration at its original
location. The caller globals retain their existing declarations, with casts only
at the verified method boundaries.

The global is not a null default: retail `0x575a98` contains `0x68acd4`. This
slice neither defines that pointer nor infers the target object's complete
storage or initialization from these fieldless methods.

Camera evidence is separate from clipper identity. Raw Camera, PCCamera and
FollowCamera COLs identify their primary tables, and PCCamera/FollowCamera's
Camera base has displacement zero. PCCamera's complete 25-byte constructor
calls the 402-byte Camera constructor without an adjustment, then installs its
primary vptr. `RenderTarget::SetCamera` stores its actual argument at `+8`;
CubeDraw and NameOverlay load that field. FollowCamera passes its own primary
Camera address. The retained test checks the raw constructor, receiver-load,
matrix-address and viewport-store instructions, as well as complete strict
constructor and SetCamera/SetViewport bodies.

The argument records are verified prefixes: three adjacent float words for
vectors, a 64-byte matrix, and the Camera fields read by these methods. The
actual Camera declaration independently verifies screen matrices at `+0xec`,
field of view at `+0x16c`, viewport width/height at `+0x1a8/+0x1ac`, aspect ratio
at `+0x1b8` and near plane at `+0x1bc`. This does not assert whole provisional
camera-record type equivalence or C++ object lifetimes in prepared storage.

The old TransformPoints parameter names suggested destination/source, while
the canonical method takes source/destination. This caller passes the same
`s_viewPoints` pointer in both positions, preserving the actual in-place call.
ProjectPoint's last argument is a writable unsigned four-byte outcode. The
follow-camera switch already tests its bit values; NameOverlay never reads its
former `float depth` local. Both now use unsigned locals directly. No depth
conversion, hidden result argument, or pointer adjustment was introduced.

### Complete-object preservation

The retained baseline fingerprints cover every nondebug section byte, flags,
relocation kind/addend and resolved section/offset destination in four objects
(current pins; the CubeDrawNearMisses object went away when BuildFaceGeometry
moved into cubedraw.cpp, FollowCameraNearMisses when its four bodies moved
into FollowCam.cpp, and TrackOverlayNearMisses when its bodies moved into
TrackOverlay.cpp; eleven duplicate COMDATs went away with it):

| Object | Sections | Relocations |
| --- | ---: | ---: |
| CubeDraw | 52 | 224 |
| FollowCamera | 120 | 469 |
| TrackOverlay | 231 | 1031 |
| VisibilityQuadTree | 88 | 342 |
| Total | 491 | 2,066 |

The same-path private before/after comparison allows exactly the five decorated
method-name substitutions recorded in
`tests/fixtures/visibility_connections_objects.json`. It excludes no data,
initializer, exception metadata or partial function. The portable retained pins
make only recognized complete source filenames relative to the checkout; local
symbols resolve to actual section identities and offsets. The included
FollowCameraTick source filename is explicitly covered.

The isolated game link removed exactly these five missing names, with no added
undefined symbols. Parent integration checks cover all existing game objects
because this declaration header also has transitive consumers.

### Native validation

`test_ecosystem_connections.py` reports **217 strict comparisons**, six
complete-object pins and **66,845 native scenarios**, including 432 access-fault
outcomes. It extracts the unchanged five complete source method definitions,
compiles them separately with authentic VC6 SP3, and requires both their full
bytes/relocations and their strict retail matches to equal the canonical TU.
The extracted object has no nonempty data, BSS or CRT initializer sections and
only the `__fltused` undefined marker. Its CullQuad executes the actual source
CullPolygon. The reference executes the corresponding complete hash-pinned
retail methods with **no call patches, dependency mocks or substituted math**.

The finite scenario matrix is:

- 38,400 TransformVectors cases: counts `-1/0/1/4/8`, independent, in-place and
  shifted input/output overlap, plus matrix and camera-storage output aliases.
- 7,680 TestDot and 10,560 ProjectPoint cases: viewport unsigned edges, affine
  and perspective matrices, zero `w`, overlapping point/screen/code storage,
  and optional null screen/outcode outputs.
- 4,800 CullQuad and 4,800 CullPolygon cases: repeated indices, negative/zero
  counts where applicable, near-plane, aspect and field-of-view branches.
- 600 null/guard-page cases across all five methods, comparing partial writes,
  exact access kind/address and floating-point flags at the fault boundary.
- Five independent identity projection and inside/outside/cull outcome checks.

The ordinary matrix uses 80 deterministic seeds across four rounding modes and
three x87 precision modes, including signed zero, denormal, infinity and NaN
inputs in a bounded subset. Complete prepared storage, guards, return values,
floating-point status and control are compared. Every ordinary case must finish
without an exception. Only access violations are caught in deliberate invalid
pointer cases; unexpected exception kinds fail. Null and inaccessible receiver
addresses also confirm these particular methods do not read receiver fields.

Floating-point exceptions remain masked. This is finite evidence for these
methods, not exhaustive real arithmetic, unmasked exception timing, transient
x87 register/TOP identity, camera lifetimes, the full three callers, a renderer
or a complete frame. Real caller preservation is established by the complete
strict/object comparisons above.

```powershell
$env:PYTHONPATH='.;tests'
$env:VC6_ROOT=(Resolve-Path work/vc6sp3-disc).Path
$env:MCM2_EXE=(Resolve-Path work/game/mcm2.exe).Path
python -m unittest test_ecosystem_connections -v
```
