# wrecker.cpp (Wrecker)

`src/krusty2/Wrecker.h` / `wrecker.cpp` / `wrecker.bindings.json`
reconstruct `D:\aardvark\VC\krusty2\wrecker.cpp` in retail order: 31 functions
are strict exact under `vc6_o2_mt` (VC6 SP3 `/O2 /GR /GX /MT`), with every
relocation resolved by the bindings. The one near miss,
[PushProbesOutOfBox](#pushprobesoutofbox) (`0x005329e0`), sits in its retail
position, tagged `//! nonmatching`.

## Evidence

- Confirmed: the `__FILE__` literal `D:\aardvark\VC\krusty2\wrecker.cpp` is at
  `0x00575ab8`. Its code references are `0x005300f8`..`0x0053015c` (the
  destructor, lines 0x3e..0x47), `0x00530227`/`0x00530272`/`0x005302df`
  (`new` at lines 0x5b, 0x5f, 0x68), `0x005305b9`..`0x00530690` (the four
  appends, lines 0x9d..0xb4), `0x00532938`/`0x0053297c` (lines 0x308/0x30b),
  and three EH funclets at `0x0054f183`..`0x0054f1ab`.
- Confirmed RTTI: `Wrecker : GraphicsTest : GameObject : BaseObject`, all
  single inheritance at offset 0 (BCDs: mdisp 0, pdisp -1). The primary
  vtable is `0x00558e24` (COL `0x0055fb70`, 27 slots). Wrecker overrides
  slot 0 (`0x005300a0`), slot 10 (`0x005306e0`), slot 14 (`0x004de400`) and
  slot 23 (`0x00532890`). The other slots are inherited from GraphicsTest and
  GameObject (`analysis/class_dossiers.json`). The constructor and the
  destructor write the vptr at `0x0052ffc6` and `0x005300dd`.
- Slot 10 (`0x005306e0`) calls slot 11 of the gravity model, the rigid body
  and the collision model's GraphicsTest subobject (`lea ecx,[eax+0xc]`
  without a null check) with the sub-step length: the per-step update
  `Step(float dt)` of the shared GameObject declaration. wrecker.cpp calls it
  through two inline helpers, `WreckerStep` (a `GameObject*`) and
  `WreckerStepModel` (the collision model, whose `Step` resolves to the `+0xc`
  subobject without a null check); their parameters are part of the
  local-symbol count that orders slot 10's last carry-over product (see
  [Tick](#tick)), so neither is written as a direct call.
- Confirmed: Bike slot 97 (`0x00409420`) allocates 0x53c bytes and calls the
  constructor `0x0052ff90` with 1, then `0x00530190` with "rider.col"
  (`src/krusty2/Bike.cpp`, through the Wrecker class; see
  [the Bike caller connections](#bike-and-wrecker-connections)).
- Strong inference (TU extent): the linker placed the objects in name order
  and wrecker.cpp is the last `__FILE__` name. `.CRT$XCU` lists the
  previous TU's initializers (`0x0052fdc0`, `0x0052fe10`, `0x0052fe60`,
  `0x0052feb0`, then `0x0052f080`) and then wrecker.cpp's four
  (`0x00532f00`..`0x00532ff0`, entries `0x00566574`..`0x00566580`). Import
  thunks start at `0x00533040`. Wrecker's code is therefore
  `0x0052ff90..0x0053303b`. `0x0052ff00` and `0x0052ff20` (SystemParametersInfo
  0x6e/0x6f around a PeekMessage pump, globals `0x0068ace4`/`0x0068ace8`) lie
  between the previous TU's vector initializers and the Wrecker constructor.
  Their globals directly follow the previous TU's `.bss`, so their owner is
  open. They are not claimed here; both are strict exact in their own
  provisional unit, `src/krusty2/WinIme.cpp`.
- Every function start in `0x0052ff90..0x0053303b` is registered except the
  two near misses below; `0x00530000`, `0x005304c0` and `0x00530880` are
  branch targets inside the constructor, `0x005301c0` and slot 10. The
  inline-assembly rounding function `0x0052f570` (ebp frame, `fld; mov eax,
  [ebp+N]; fistp [eax]` x6), listed under wrecker.cpp in
  docs/REBUILD_GAPS.md as the nearest following `__FILE__`, lies before the
  previous unit's initializers and so belongs to that unit, not here.
- Collaborators, all confirmed from constructor vptr writes: `+0x38` is a
  ConstraintMethodCollisionModel (`0x0043b8d0`, `0x10c` bytes, GameObject
  table at `+0xc`). `+0x3c` is a SelectiveGravityModel (`0x004f9760`, `0x3c`
  bytes). `+0x40` is a PhysicsRigidBody (`0x004cc120`, `0x2a8` bytes).
  `+0x11c` receives Bike's particle manager (`0x004baa50` is
  `ParticleManager::AddParticle` in `src/krusty2`). The scene-node
  calls `0x004fc690`..`0x004fe850` are the SoultreeObject helpers documented
  in `src/krusty2/SoultreeObject.h`.
- How Wrecker uses them: its GameObject calls on the collision model (slots
  8 and 11, AppendChild) go through the model's `+0xc` subobject; it reads
  the model's `manualStep` and probes (32-byte ConstraintProbe records) and
  sets its damping and impulse limits. It calls the rigid body through slots
  8, 28, 29, 33, 34 and 44 and reads its mass for the box inertia, which
  `0x00532150` scales by 1/12. It adds the rigid body to the gravity model
  through slot 27 and sets the model's `manualStep`, so the model's slot 10
  leaves the stepping to Wrecker. `0x00531da0` adds particles through
  AddParticle; `0x00531740` fills the next free particle of the manager's
  table itself. EndWreck takes the collision model out of its cell of the
  collision quadtree (`g_collisionQuadTree`, which VisibilityQuadTree's
  constructor installs) through `0x004dcf20`.

## Shared model and motion calls

The rotation basis in `Tick` is built with `Vec3` locals, its three-float
constructor, `CrossProductCall` and `Vec3Normalize`: the 25-, 91- and
150-byte retail bodies at `0x00404e60`, `0x00515600` and `0x005087b0`,
defined in `Vec3.h`, `src/krusty2/CrossProduct.cpp` and
`src/krusty2/Mechanics.cpp`. The constructor is an inline COMDAT; the other two
are external definitions. `tests/test_camera_connections.py`
checks those callers, their call relocations, the providers' bytes and the
vector and matrix layouts. SprayContactParticles and PushProbesOutOfBox build
their vectors through the out-of-line constructor, `Vector3Call`
([Helpers](#helpers)). The math types' names and headers are provisional.

Wrecker's rider pointer is a `D3DIMSoultreeCharacter`. Its primary Character
subobject is at offset zero; the GameObject base is virtual.
The read/write sites agree with `currentMotion` at `+0x18`, `currentFrame` at
`+0x1c`, `blendActive` at `+0x34`, `poseList` at `+0x190`, and D3DIM's
`modelNode` at `+0x1a0`. Calls to Character's slot 7 dispatch through the
primary vtable at `+0x1c`, with the same float argument bits, and convert
nothing to the virtual GameObject base.

The scene-node pointer is the complete SoultreeObject start. Its GameObject
subobject is at `+0xc`; Wrecker calls its nonvirtual helpers through the flat
declaration, so no base-pointer conversion is needed. The `firstChild` and
`subtreeDirty` accesses are at `+0x140` and `+0x18c`.

Wrecker's character and scene-node calls go to these shared bodies:

| Retail VA | Bytes | Shared provider |
|---|---:|---|
| `0x004a8ac0` | 59 | Character::ApplyFullPoseList |
| `0x004a8b10` | 33 | Character::SetMotionByName |
| `0x004a8b40` | 27 | Character::SetMotion |
| `0x004a8b80` | 107 | Character::BlendToMotion(Motion*, float) |
| `0x004fc690` | 175 | SoultreeObject::SetPositionIn |
| `0x004fc740` | 265 | SoultreeObject::SetPositionInFrame |
| `0x004fc890` | 222 | SoultreeObject::TranslateIn |
| `0x004fc9a0` | 134 | SoultreeObject::GetPositionIn |
| `0x004fca80` | 494 | SoultreeObject::GetMatrixIn |
| `0x004fcc70` | 109 | SoultreeObject::ResetMatrices |
| `0x004fd660` | 168 | SoultreeObject::LocalToWorldPoint |
| `0x004fe850` | 74 | SoultreeObject::GetSubtreeBounds |

It also calls SetMatrixIn (`0x004fb8c0`, tagged `//! nonmatching` in
`src/krusty2/soultree.cpp`: [SOULTREE.md](SOULTREE.md#setmatrixin)) and
WorldToLocalDirection (`0x004fd710`, exact in the same file), and
PushProbesOutOfBox calls WorldToLocalPoint.

Wrecker's frames and matrices are row-oriented, with Vector3 rows. Casts at
the calls pass the same 12-byte vectors and 64-byte matrices, including the
hidden result buffer of the vector-returning methods. `Vec3` is declared in
the narrow `Vec3.h`, apart from Math3D.h's operators and per-unit constants,
so wrecker.cpp has only its own four Vector3 initializers. The motion arrays
and the pending animation hold the motions' pointer bits as integers,
converted to `Motion*` at the Character calls; Tick reads a motion's frame
count and rate from Motion itself.

`tests/test_bike_connections.py` compiles the Wrecker,
SoultreeObject and Character source units under VC6 SP3. It checks all 29
registered Wrecker cases plus the folded five-byte slot-14 body, the twelve
providers with resolved relocations, the COFF imports and the field and
argument layouts, which covers the 4178-byte update's hidden-result calls
and the 995-byte body-creation routine.

```powershell
$env:VC6_ROOT = (Resolve-Path work/vc6sp3-disc).Path
$env:MCM2_EXE = (Resolve-Path work/game/mcm2.exe).Path
python -m unittest discover -s tests -p test_bike_connections.py -v
```

## Layout (Wrecker, 0x53c bytes)

| Offset | Type | Evidence |
|---|---|---|
| `+0x00..+0x33` | GraphicsTest | vptr, GameObject `+0x04..+0x2b`, `+0x2c`/`+0x30` |
| `+0x34` | rider character | set by `0x005301c0`; `+0x1a0` is its skeleton |
| `+0x38`/`+0x3c`/`+0x40` | collision model, gravity model, rigid body | `new` at lines 0x68/0x5b/0x5f |
| `+0x44` | wreck state 0..3 | `0x00532220` sets 1, `0x00532310`/`0x00532490` set 2 |
| `+0x48`/`+0x4c`, `+0x50`/`+0x54`, `+0x58`/`+0x5c`, `+0x60`/`+0x64` | growable arrays and counts | the four appends; the destructor frees three |
| `+0x68` | `rigid->+0x178 * 1/12` | box inertia factor used by `0x00532150` |
| `+0x6c` | 4x4 frame (rows as Vector3) | old pose of `+0xb8` |
| `+0xbc`/`+0xc8` | linear and angular step | `0x00532580`, slot 10 |
| `+0xdc`, `+0xe8`/`+0xf4`/`+0x100` | vectors; box centre, half extents, frame | `0x005328b0`, `0x005329e0` |
| `+0x104`/`+0x108` | per-probe position and flag arrays | `0x00532900` grows both |
| `+0x10c`, `+0x118` | push impulse, its scale (5.0) | `0x005329e0` |
| `+0x11c`/`+0x120`/`+0x124` | particle manager, particle frames 0..12 (`0x00531da0`) and 0x1d..0x2c (`0x00531740`) | `0x00531da0`, `0x00531740` |
| `+0x128` | `float[256]` of `rand() * (1/32768)` | constructor |
| `+0x528` | index into `+0x128`, wraps at 256 | `0x00531740` |
| `+0x52c..+0x538` | flags | constructor, slot 10 |

## Functions

| VA | Size | Function | Source shape |
|---|---:|---|---|
| `0x0052ff90` | 261 | constructor | integer members first, then the two `Vector3` members (copy-assigned temporaries); `RANDOM_UNIT()` macro |
| `0x005300a0` | 30 | scalar deleting destructor | compiler generated |
| `0x005300c0` | 195 | destructor | `DebugFree(p, __FILE__, line)` per array |
| `0x00530190` | 36 | setup | qualified `GameObject::SetRenderContext`, returns `this` |
| `0x005301c0` | 995 | builds the physics objects | `boxCenter`, `boxHalfExtents`, then `boxFrame = 0` |
| `0x005305b0`, `0x005305f0`, `0x00530630`, `0x00530680` | 60-82 | appends | `DebugRealloc(p, n * 4 + 4, ...)`; `0x00530630` returns `count - 1` |
| `0x00531da0` | 634 | probe trail particles | `step = delta / (float)count` through an inline `operator/` returning `v * (1.0f / s)`; the squared length `(y*y + x*x) + z*z` |
| `0x00532020` | 293 | probe contact pass | index the probe array in every expression (a probe pointer local reorders the loads) |
| `0x00532150` | 193 | box inertia | `y*y + z*z`, `x*x + z*z`, `x*x + y*y` |
| `0x00532220`, `0x00532310`, `0x00532490` | 230-372 | wreck state changes | `RANDOM_UNIT() * count` |
| `0x005327c0` | 193 | ends the wreck | ignore-list loop, then resets |
| `0x004de400` | 5 | slot 14 | `return GameObject::Render3D();` (folded copy) |
| `0x00532890` | 18 | slot 23 | `return GameObject::OnControlPress(...);` (folded with VCRDlg slot 23) |
| `0x005328b0` | 73 | stores the box | three by-value arguments |
| `0x00532900` | 210 | adds a probe | two `DebugRealloc` growths |
| `0x00532f00`..`0x0053303b` | 4 x (5 + 60) | per-TU vectors | `static const Vector3 k = Vector3(...)` |

## Function notes

In source order. wrecker.cpp tags the helpers and functions these entries
explain. `GameObject.h` declares `friend class Wrecker`: the wreck state
changes and EndWreck clear and set the rigid body's `isEnabled`, bit 0 of
its `+0x25` byte (bitfield code: `and cl, 0xfe` and `or cl, bl`).

### Helpers

- The random factor `RANDOM_UNIT` is a macro. As an inline function, VC6
  moves the constant `1/32768` behind the caller's multiply (and once even
  negates it). Retail multiplies `rand()` by the constant first.
- Two groups are declared only ([INLINE_BUDGET.md](compiler/INLINE_BUDGET.md)):
  the sites where retail calls the COMDAT copy of a header inline instead of
  expanding it. `WreckerSubtractValue`, `Vec3Normalize` and
  `CrossProductCall` serve Tick's carry-over (the last two are the shared
  definitions of [Shared model and motion calls](#shared-model-and-motion-calls));
  `Vec3ScaleCall`, `Vector3Call`, `WreckerDotCall` and `WreckerAddCall`
  serve SprayContactParticles and PushProbesOutOfBox. The bindings map them
  to the retail copies.
- `WreckerScaleCtorCall` and `WreckerAddCtorCall` expand the scale and the
  sum around the out-of-line constructor. `WreckerNormalizeFirst` and
  `WreckerNormalizeTail` are v / |v| as `0x005087b0` computes it, with the
  dot product called out of line: SprayContactParticles' first site expands
  the scale around the out-of-line constructor, the second calls the scale.
- `WreckerCopy` copies a vector member by member into a returned local:
  retail copies the old position (and the forward row) through a stack
  temporary this way, in Tick and RebuildPoseSteps.
- `WreckerPoseFrame` (Wrecker.h) reads a 4x4 transform as four `Vector3`
  rows: retail copies these rows with integer moves, which is how VC6 copies
  a Vector3 struct (a Matrix4 element-wise copy would use the FPU).
  `WreckerD3DMatrix` keeps the D3DMATRIX element names: they, not `m[r][c]`
  indexing, give retail's operand order in Tick's inlined inverse and
  products.
- `WreckerCross` parenthesises the first product of the y and z components,
  which puts each `fsubp` between the load and the store of the previous
  component's copy, as retail does
  ([OPERAND_ORDER.md](compiler/OPERAND_ORDER.md) section 3).
- `WreckerStep`, `WreckerStepModel`, `WreckerInvertRigid` and
  `WreckerMatrixProduct` give Tick its frame and its carry-over's term order;
  see [Tick](#tick).

### Wrecker

In the constructor the integer members are zeroed before the two vector
members. Assigning `hitCenter` first makes VC6 build the temporary with
immediates instead of the zero register.

### SetupWrecker

`0x00530190` is `SetupWrecker`: GameObject's slot 8 (`SetRenderContext`)
with the owner, then CreateBodies. The krusty2 names `SetBody` (`0x0043b9e0`),
`AddProbePoint` (`0x0043c7f0`), `FindMotion`/`SetMotion`/`AdvanceMotion`/
`SetMotionByName` (`0x004a6b30`/`0x004a8b40`/`0x004a6bb0`/`0x004a8b10`)
replace the address names in the lane's views.

### CreateBodies

`0x005301c0` stores `boxCenter`, then `boxHalfExtents`, then `boxFrame`.
The other order makes VC6 address `boxHalfExtents` through `ebx`. It passes
the literal "Fall02" (`0x0056d418`) to `0x004a8b10`.

### Tick

Slot 10 `0x005306e0` (4178 bytes), exact (calibration case "Wrecker slot 10
tick 0x5306e0"). wrecker.cpp tags it and the helpers that shape it
`//! codegen`.

- Retail's frame (0x128) and order come from the rider carry-over written
  with inline helpers: the inverse's translation, the by-value product
  operands and the axis rebuild's locals live in sibling inline scopes that
  share slots (the inverse's `t` with the rebuild's `forward`). The old
  position is copied through `WreckerCopy` from a pointer to the member pose
  (the dead temporary at frame 0, the y/z loads through the `rep movsd`
  source); the subtract is called by value (its result a temporary). Retail
  rebuilds up as forward x right (`WreckerOrthonormalize`).
- `WreckerMatrixProduct` is MatrixMultiply's text (`0x0042a1a0`) with both
  operands by value, `*out = b * a` in the row-vector convention. Inlined,
  VC6 copies only the operands that can change under it: the member pose
  (`a`, `rep movsd`) in the first product and the output itself (`b`) in the
  second; an unmodified local is read in place.
- `WreckerStep` and `WreckerStepModel` are the inline calls of slot 11 (see
  [Evidence](#evidence)); the model's goes to its GameObject subobject at
  `+0xc` (`lea ecx,[eax+0xc]`, no null check). Their parameters are local
  symbols of Tick that the term order below counts; written as direct calls,
  Tick differs (4156).
- The rigid inverse `WreckerInvertRigid` reads the translation into scalars
  first (`float x = m->_41, y = m->_42, z = m->_43;`, as soultree.cpp's
  InvertRigid); without them the last term pair of the first carry-over
  product (`relative._23` adds `a._23 * b._22` before `a._33 * b._23`) sums
  the other way (4174/4178). VC6 orders those equal terms by the count of
  local symbols created before the product (modulo 8,
  [OPERAND_ORDER.md](compiler/OPERAND_ORDER.md)); the copies emit no code.
  Inferred from the bytes. Same bytes: `z, y, x` declaration order, the
  copies plus a TransposeRotation-style helper, two dead ints in the inverse,
  or a `GameObject* stepped = object;` copy in `WreckerStep` (one per
  expansion; dead, not applied). Worse: the translation as a `Vector3 t(...)`
  constructor (4089), three scalar results instead of `t` (879), three named
  swap temporaries (925), one to eight dead ints in the body of Tick (4163,
  4167, then 3466: two give the term order but move the hitCenter loop's
  `anyProbeHit` store), direct `->Step` calls (4156).

### SprayContactParticles

`0x00531740` (1624 bytes) is exact (2026-11-28; calibration case `Wrecker
contact particle spray 0x531740`). The loop reads the free-slot index into a
local (`int slot = particles->activeCount`), tests it against 1000 and
indexes the age store with it; the later stores re-read the field through
the manager after each call. Testing the local is what puts the age store's
particle pointer in edx as retail, so the first constructor call's
`push ecx` comes before its load. With the field tested directly the age
store's particle pointer reused the dead ecx where retail allocates edx,
which moved that `push ecx` after the load and shifted the second call's
copies (1606). A `ParticleManager* manager = particles` local read by the
test and the age store gives the same exact bytes, so the spelling is
provisional. Unchanged (1606): the local declared inside the `if`, a
manager local used only for the index or declared inside the `if`, a
particle pointer local, `!(count == 1000)`; the local through the whole
loop via the macro: 416 (manager) or 471 (index); `activeCount = slot + 1`
909; a manager local hoisted above the loop 63. The gravity drift per
particle is nested scales: the inner temporary shares the particle drift's
slot as retail's does.

Before the free-slot local: frame, slot order and every instruction but two
match with the normalisations written as nested expressions (their
temporaries share slots as retail's do) and the per-particle gravity drift
built from the nested out-of-line scale. The argument push of two
out-of-line constructor calls in the loop came one load earlier (`push ecx`
before the particle-pointer load, and before the copy of `along`'s y), which
also changed two registers. Tried without a change: a float copy of the
index, a particle pointer local, `along` declared at loop or function scope
or assigned, reusing `delta`/`step` for `along`, by-value or derived-type
returning helpers, `from + along`; prepending 0..63 typedefs
(tools/decl_shift_scan.py) never changes it.

Also (2026-11): the next-particle macro as inline accessors (pointer,
reference, index or count forms) exhausts the inline budget (303-318);
nested Add(Scale()) 441; the position through a named Vector3 917; a
`Vector3* at` 1535; the age store after `along` 943; the constructor
written out for `along` 1533 or for the position 1572; assign after
declare 917; a comma-expression age store and a float index local 1606.

Also (2026-11-28): a dead-store ruler (one to six probe stores at the loop
test, the age store and along each argument load) never gives retail's
push order (835-919); dead ints inside the add helper (one or two 1606,
then 441) or the scale helper (441, then 288: inline budget), and one to
eight in the body or the loop (1606). `(float)` casts on the helper
arguments: the sum's components 1606, the product's x 1590, z 1573, all
three 435; on `frameTime * 200.0f` 1589.

### EmitProbeTrail

`0x00531da0` (634 bytes).

- It divides the probe delta by the particle count through an inline
  `operator/` that multiplies by `1.0f / s`. Inlined, it keeps the
  reciprocal on the stack for the first component (`fld st(0); fmul
  [delta.x]`); the same product written in the body (`delta * (1.0f /
  count)`, a `scale` local, free or member `operator*`, per-component
  constructors) loads `delta.x` first.
- The squared length is written `(y*y + x*x) + z*z` (or
  `z*z + (x*x + y*y)`); `x*x + y*y + z*z` reuses `delta.z` from the FPU
  stack.

### RebuildPoseSteps

`0x00532580` (the linear and angular step) needs two references
([OPERAND_ORDER.md](compiler/OPERAND_ORDER.md) section 1.2). `target` for the
new forward row in the equality tests makes its components newer leaves
than the copied old forward, so each cross product loads them first as
retail does (511 -> 523 of 562; through the reference only in the cross
product it stays 511). `up` for the old up row gives retail's schedule of
the step's last store and the forward copy around the up-row loads (a
pointer, a reference to `linearStep` for the subtract or the reference for
`up.x` alone do the same); the old up row stays on the FPU stack in float
locals. The final scale writes an explicit output declared in a block,
which gives it the lifetime of a returned temporary.

### Render3D and OnControlPress

Slot 14 (`0x004de400`, 5 bytes) and slot 23 (`0x00532890`, 18 bytes) only
pass on to GameObject's. Slot 14 is a `jmp` to GameObject's slot 14: the
linker folded the body with identical ones of other classes, so the copy
that survives lies outside wrecker.cpp's code. Slot 23 is folded with
VCRDlg's slot 23. wrecker.cpp tags them `//! retail-quirk`.

### PushProbesOutOfBox

`0x005329e0` (1312 bytes), near miss: 1200/1312 strict inside wrecker.cpp,
1312 bytes compiled, 360 of 360 instructions aligned, equal but for frame
slots and two jump targets (re-measured 2026-12-07). wrecker.cpp tags it
`//! nonmatching`. It pushes the probes back out of the box
boxCenter/boxHalfExtents and turns the mean push into the impulse
pushImpulse. Every block matches in shape, including the per-axis clip
(`WreckerClipAxis`, an inline helper with by-value parameters, which
explains the local copies of the extent and the previous position) and the
retail use of the previous position's y for the x axis. Retail runs out of
inline budget at the end ([INLINE_BUDGET.md](compiler/INLINE_BUDGET.md)): it
expands `sum * pushScale` but calls the Vector3 constructor inside it
(`0x00404e60`), then calls the out-of-line `operator*` (`0x005015b0`) for
`* frameTime`; the scaled temporary is passed straight through, which gives
retail's 0x94 frame. The clip sums written `out = out + (extent - p)` and
the mean through the inline `operator/` give retail's instructions: with
`+=` VC6 computes the probe-array address base first (`mov ecx,
[esi+0x104]; add ecx, edi`) where retail adds the base to the index
register (240 against 763, compiled on its own). Compiled inside
wrecker.cpp every instruction is equal but for frame slots and two jump
targets (compiled on its own with copies of the unit's helpers, VC6 merged
the z clip's two `outPrevious` updates and scored 763).

Left: a block-layout difference and the slot order. The clip tests at
+0x326 and +0x364 enter the duplicated `fld; fsub; fadd; jmp` tail at its
first copy (+0x338) in retail, at its second (+0x376) here (linked census,
2026-12-07). The slots, nearest esp first: retail push, the y and x extent
copies, p, the z extent copy, previousPush, sum, a zero temporary, hits,
the three previous copies, previousSum; here p, previousPush, sum, push, a
zero temporary, then the six copies and hits as one group.

Tried without a change: every order of the clip's five parameters (120),
`else if`, an early return, the clip returning `out` by value, pointer
outputs, a macro with block locals, the clip written out with named
locals, push/previousPush declared at function or loop scope (also inside
wrecker.cpp), `sum = sum + push`, an empty block before p; previousPush
declared before push keeps the slots (1203). Worse inside wrecker.cpp:
direct-initialised push (370), push and previousPush (113), sum (124)
or previousSum (117), a component-wise sum (216), `sum = sum + push`
(259) and `hits++` before the sum (929); a direct-initialised p is
unchanged. The extent and previous copies have four accesses each in both
builds (the z extent five in retail), so the per-byte use count does not
explain retail ranking the extent copies among the vectors.
Also worse: separate world and local probe vectors (320), assigning
probePositions[i] directly and reading it back (212), previousPush or
previousSum copied from the other zero vector (208, 85).
Also unchanged (1200): `const` by-value clip parameters, a
non-static `inline` clip, push and previousPush in one declaration. Worse:
a `const Vector3& previous = probePositions[i]` alias for the previous
reads (391).

2026-12-19 (1200/1312, all 360 instructions aligned): retail's z clip
branches into the first copy of WreckerClipAxis's out tail, ours into the
second. Spellings of the clip: an early return after the positive arm 773,
the negative arm first 1061, `else if` and a `return` after the first arm's
out update unchanged (1200). `tools/frame_search.py` (budget 6) reports a
model gap; `tools/mutation_search.py` (all kinds, 300 variants) raises
nothing.

2026-12-20 (strict 1200 of 1312, all 360 aligned): by
[CROSS_JUMP.md](compiler/CROSS_JUMP.md#the-rule)'s branch-target row, VC6
keeps the copy written last. Here that is the negative arm's out update, and
retail keeps the positive arm's. Retail's negative-arm skip is a backward
`jne` to +0x338. Written with the negative arm first (`if (!(p >= 0.0f))` or
`if (p < 0.0f) ... else if (p < extent)`), the clip gives 1061 (319 of 360
aligned) because the arm layout moves too. `p >= 0.0f && p < extent` /
`else if (p < 0.0f && -extent > p)` gives 1200, the same jump. One shared
out update after early returns gives 773. No form found keeps the positive
arm first and also makes its copy the one kept. It stays.

## Naming

The collaborators' field names are the canonical krusty2 ones:
`SoultreeObject.h` (`firstChild`, `subtreeDirty`) and `ParticleManager.h`
(particle manager and particle). The collision model (`+0x38`), gravity model
(`+0x3c`) and rigid body (`+0x40`) are the canonical
`ConstraintMethodCollisionModel`, `SelectiveGravityModel` and
`PhysicsRigidBody` classes themselves, and the ignore list holds
`CollisionObject` pointers. The collision model takes the rigid body as
`PhysicsBody*`, probe offsets as `Vec3` and probe nodes as `SoultreeObject*`;
Wrecker passes its `Vector3` offset and `int` bone through `reinterpret_cast`.
Wrecker's own fields are named from the
data flow in the layout table: the three `int` arrays hold values passed to
the rider's animation calls `0x004a8b40`/`0x004a8b80` (`indexedAnimations`
by the index `0x00530630` returns, `randomAnimations` by `RANDOM_UNIT()`,
`contactAnimations` when the collision model reports contact), the
`ignoreObjects` list feeds `0x00439410` both ways, and `hitCenter` is the
mean of the hit probes' positions (`anyProbeHit` set when one hits).
`contactThisFrame` (+0xb0) is cleared before the frame's physics steps and
set when the collision model reports contact; `hadContact` (+0xac) is set
with it and cleared only when the wreck starts or is reset.

Function names (tier 3, from behaviour): `0x00531da0` `EmitProbeTrail`
(particles along a probe's movement) and `0x00532580` `RebuildPoseSteps`
(the pose's linear and angular steps from the node's frame), and
`0x00531740` `SprayContactParticles`. The list appenders
`0x005305b0`..`0x00530680` are `AddContactAnimation`, `AddRandomAnimation`,
`AddIndexedAnimation` and `AddIgnoredObject`.

Model and motion calls use the shared declarations listed above; complete
caller and provider comparisons establish their retail destinations.

## Remaining uncertainty

RTTI establishes the class names cited in the evidence section. Semantic
method names and field names inferred from data flow remain provisional.
Field meanings beyond the offsets above are
inferred from the decoded data flow. Whether `+0x34` belongs to GraphicsTest
(the krusty2 tree gives GraphicsTest a `+0x34` field) is open. The X-axis
clip in `0x005329e0` reads the previous position's `y`; that is what retail
does, not a reconstruction error.

## Reproduce

```bash
python tools/compile.py --compiler vc6 --vc6-root "$VC6_ROOT" --profile vc6_o2_mt \
  src/krusty2/wrecker.cpp -o work/wrecker.obj --include src/krusty2
python tools/match.py --exe "$MCM2_EXE" --target-va 0x005301c0 --target-size 995 \
  --obj work/wrecker.obj \
  --symbol '?CreateBodies@Wrecker@@QAEXPAVD3DIMSoultreeCharacter@@PBD@Z' \
  --bindings src/krusty2/wrecker.bindings.json --json
```

## Bike and Wrecker connections

Bike's member at +0x604 now has the canonical `Wrecker*` type. The former
`BikeA604` storage view and `KbA604` method view are removed. `Bike.h` only
forward-declares Wrecker; the two production callers include its full header.
No adapter methods or additional Wrecker instances are introduced.

### Retail and ABI evidence

Bike slot 97 (`0x00409420`, 1516 bytes) allocates 0x53c bytes, calls the
Wrecker constructor `0x0052ff90` with 1, and calls `SetupWrecker`
`0x00530190` with its render context, rider character and `"rider.col"`.
Setup returns the Wrecker pointer, which the caller tests for nonnull before
appending its GameObject base. Retail RTTI places Wrecker's GraphicsTest,
GameObject and BaseObject bases at offset zero, all nonvirtual.

The caller's accessed Wrecker fields agree with the canonical declaration:

| Offset | Field |
|---|---|
| +0x34 | character |
| +0x38 | collisionModel |
| +0x44 | wreckState |
| +0xac | hadContact |
| +0xd8 / +0xdc | anyProbeHit / hitCenter |
| +0x11c | particles |
| +0x52c | skipProbeEffects |

KrustyBike slot 97 (`0x004912d0`, 624 bytes) registers four random, five
contact and six indexed animations, both wheels, and the rider's push box.
The canonical append APIs retain their existing integer storage for motion
handles. The explicit pointer-to-int casts preserve the x86 pointer bits;
they are not numeric conversions of animation indices. `AddIndexedAnimation`
returns an index that this caller ignores. Both old ignore-list overloads
join the same `AddIgnoredObject(CollisionObject*)` provider. The wheels are
the complete Tire objects selected from Vehicle's wheel list; retail Tire
RTTI places CollisionObject at offset zero.

Bike still uses explicit subordinate views for the rider's model at +0x1a0
and collision-model fields +0x64/+0xe4. This change does not establish their
complete declarations. The Vec3/Vector3 boundary retains the verified
12-byte, three-float layout: AddProbe and SetPushBox construct the canonical
argument type directly; the crash test reads hitCenter through its existing
Vec3 reference interface without copying or changing its bits.

### Validation and remaining scope

The connection removes 12 provisional missing names by joining 11 existing
providers: constructor, SetupWrecker, AddProbe, SetPushBox, three animation
appends, AddIgnoredObject, EndWreck, StartAnimatedWreck and StartTumble.
`tests/test_bike_connections.py` compiles the real Bike, KrustyBike
and Wrecker translation units with VC6 SP3. It checks imports against actual
provider definitions, all 11 complete provider bodies with resolved
relocations, the complete Bike/KrustyBike setup bodies and Bike's 1374-byte
crash test. A native fixture checks the accessed offsets, size, return types
and zero-offset GameObject conversion against the retail evidence.

The focused production and affected near-miss run retains all 127 previously
strict production cases; its combined result is 129/147 strict, with no
required failures. Existing partial samples remain partial. This establishes
these source connections, not complete wreck simulation or working racing.
