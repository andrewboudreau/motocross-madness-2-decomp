# ConstraintMethodCollisionModel.cpp

`src/krusty2/ConstraintMethodCollisionModel.cpp` with
`ConstraintMethodCollisionModel.h`: the collision model that keeps a physics
body out of the terrain and out of other collision objects. The unit's
`__FILE__` evidence, extent, vtables and size are in
[UNITS.md](UNITS.md#physics-unit-evidence); the definitions
follow retail order. Its scene-node calls are in
[SOULTREE.md](SOULTREE.md#constraint-scene-connections).

The `//!` tags in the source point at the entries below. Reproduce:

```bash
python tools/run_physics_samples.py --strict \
  --source src/krusty2/ConstraintMethodCollisionModel.cpp \
  --vc6-root "$VC6_ROOT" --exe "$MCM2_EXE"
```

## The solver

The description at the top of the source, and the steps above
ApplyContactImpulse, are decoded from the instructions (tier 1); the names in
them are ours (tier 3). Three details of Step's probe loop:

- The point kept for the deepest hit is the surface point the terrain query
  returned, not the probe's position (`0x0043bc19`).
- A hit probe records the best normal found so far, not its own; a missed
  probe only clears its hit flag.
- The push out of the surface after the impulse (`0x0043bd23`) is 1.005 times
  the offset, like the push out of an overlap.

## Functions

All exact except ApplyContactImpulse.

### Out-of-line operators

ApplyContactImpulse expands its early vector operations and calls the late
ones out of line, as the inline budget allows
([INLINE_BUDGET.md](compiler/INLINE_BUDGET.md)). The unit does not include
Math3D.h, which defines the operators inline: it declares them, so the late
calls stay calls, and the bindings map them to retail's copies.

Two of those copies are the unit's own: `operator/` (`0x0043c890`) and the
rotation (`0x0043ca20`) lie after Render3D (`0x0043c880..0x0043c884`), on
either side of the unit's vector initialisers (`0x0043c8e0..0x0043ca1f`,
`.CRT$XCU` 66 to 69), and ControlInterface.cpp follows at `0x0043caa0`
([UNITS.md](UNITS.md#physics-unit-evidence)).
CollisionObject.cpp and CollisionPoint.cpp, linked earlier, call the divide
too (`0x00437581`, `0x004376b2`, `0x0043aa1e`). Had they emitted their own
copies of a header inline, LINK would have kept the first one in link order
([INLINE_BUDGET.md](compiler/INLINE_BUDGET.md)), so the code here is this
unit's, whether it was the header's inline or a plain definition (strong
inference). The file defines both last, as CollisionDivide and
CollisionRotateVector: the pointer forms the collision code calls, which the
game build's link aliases join to `operator/` and `RotateVector`
([BUILDING.md](BUILDING.md#building-the-game-from-c)). They came from `CollisionVectorHelpers.cpp`,
merged in on 2026-12-07 (U3); every named section of the two objects is
unchanged, and the merged file drops the other unit's copy of the Math3D
vector set (four initialisers retail does not have). Retail emits the vector
set's code between the two; the file defines the set at the top, before its
user, so its initialisers come first in the object.

### Vector constants

The zero vector and the three axes (`.CRT$XCU` entries 66 to 69,
[UNITS.md](UNITS.md#dynamic-initializers-e-and-unit-attribution)) are copy-initialised from a constructor
call. VC6 then builds each value in a stack temporary and copies it out, as
retail's 60-byte initialiser bodies do; direct initialisation stores the
floats straight into the global. Only the zero vector is read:
ApplyContactImpulse copies it as a whole Vec3 (three dword moves).

### Constructor

`0x0043b8d0`. The member stores are independent. Their order in the source
was found by a placement search against retail's store schedule and means
nothing else.

### Step

`0x0043ba70`. The shapes that give retail's code:

- The refresh and the push out of an overlap are two separate `if`
  statements; one block keeps the CollisionObject base pointer in `ebx`
  across both.
- surfacePoint, probeY and surfaceNormal are declared in the terrain block,
  not in the loop body. In the loop body they share frame slots with the
  push-out's locals, which gives a different frame.
- The offset products carry redundant parentheses
  ([OPERAND_ORDER.md](compiler/OPERAND_ORDER.md#3-redundant-parentheses-around-a-product));
  without them VC6 schedules the argument copies of the ApplyContactImpulse
  call differently.
- 1.005f is a literal: retail's constant-pool operand order (`fld v; fmul k`)
  only comes with a literal.

### ApplyContactImpulse helpers

Retail expands these at ApplyContactImpulse's early sites; the late sites call
the Vec3 constructor and the operators out of line
([Out-of-line operators](#out-of-line-operators)).

- ConSub builds a named result with no constructor call: retail keeps
  vel - prev on the x87 stack.
- ConAdd, ConDiff and ConScale return through Vec3Call (Vec3Call.h), as retail
  calls the constructor there. Vec3Call is the call view of Vec3's
  out-of-line constructor `0x00404e60` (thiscall, `ret 0xc`): declared only,
  and bound to it.
- ConCross and ConRotate are CrossProduct and the rotation `0x0043ca20`
  written inline.
- ConDotGroupedY (the y product parenthesised) makes VC6 sum termB's dot in
  the register of the cross product's y, and ConCrossParen (every product
  parenthesised, d3dvec's CrossProduct spelling) at wA x rA moves the copy of
  rl ahead of the cross's subtractions
  ([OPERAND_ORDER.md](compiler/OPERAND_ORDER.md#levers-from-session-14)). That
  copy is the WorldToLocalDirection result, and it moves ahead of the vLin add
  as well, as retail schedules vA = vLin + wA x rA; the form with the z row's
  second product bare gives the same bytes.
- At rl x nl, ConCrossParen moves the `test edi, edi` of `if (other)` up into
  termA's rotation, three instructions from retail's position (2499 to 2515).
  There every form with four or six parenthesised products gives these bytes;
  none, one, two, three or five give 2495 to 2511.

### ApplyContactImpulse

`0x0043bdb0` (`ret 0x2c`). Not exact: 2515 of 2619 bytes in place, size exact,
11 differing runs. The frame (0xb8) and its slot order match, as do the call
sequence and every operand. What still differs:

- the copy of the LocalToWorldPoint result is interleaved differently with
  the point + offset adds (`0x0043beb4..0x0043bf02`);
- the last two dwords of the rl copy and one `fsubp` of the wA x rA cross
  (`0x0043bff5`);
- one dword move against an `fld` in the `other` path (`0x0043c1ce`);
- the `test edi, edi` of `if (other)`: retail issues it inside termA's
  rotation, three instructions before the candidate (eight before rl x nl
  went through ConCrossParen);
- two products of termB's cross. Retail forms the second in the dup form,
  `fld st(1); fmul [esp + 0x20]` (+0x63e, `0x0043c3ee`), where VC6 here
  loads, `fld [esp + 0x20]; fmul st(2)`. The product before it takes its
  two frame operands the other way round (+0x636, `0x0043c3e6`).

Kept because the bytes need them: point = point + offset (offset's
components load first), vn = normal . vRel, and the zero vector copied as a
whole struct (component copies put vB in the wrong frame slot).

The forms tried are in
[MATCHING.md](MATCHING.md#applycontactimpulse-0x0043bdb0-forms-tried).

2026-12-19, not taken: one product or partial sum of the function or its
helpers put in parentheses at a time (35 sites) gains at most 14 (2529,
ConDot's `(a.x * b.x)`, census 0.976 -> 0.973). Every product bracketed in
ConDot and ConTransform together gives 2533 (census 0.979), but ConTransform
alone changes nothing, ConDot alone lowers the census, and with ConRotate
as well it is 2511, so the bytes single out no spelling; a further single
bracket on top (27 sites) is flat. mutation_search's `float mass =
body->mass` (2518, census unchanged) is not taken either.

2026-12-20: a typedef-prefix scan (k = 0..63 typedefs ahead of the unit,
`tools/sweep_variants.py`, 64 compiles) is flat at 2515/2619; shift score
0.972 (census 0.976). termB's dup form is x87 operand form; nothing new.

### CollisionRotateVector

`0x0043ca20`. It returns `out`: both calls (`0x0043c524`, `0x0043c75b`) are
followed by a read of `eax` (`mov ecx, [eax]`, `push eax`). The form without
a return value is 113 bytes, without the copy of the result pointer
(`mov ecx, eax`), and matches 61 of the 115.

## Wrecker constraint-model connections

Wrecker's ragdoll setup and probe append now call the existing
`ConstraintMethodCollisionModel` constructor, `SetBody`, and `AddProbePoint`.
The complete providers at `0x43b8d0`, `0x43b9e0`, and `0x43c7f0` are respectively
121, 85, and 139 bytes and match retail under authentic VC6 SP3. This removes
three provisional external spellings without adding an implementation, wrapper,
linker alias, or changing a class declaration. Original source ownership is not
inferred from this connection.

The setup caller at `0x5301c0` is a complete strict 995-byte body. It allocates
`0x10c` bytes, calls the constructor with argument 1, and stores the primary
pointer at Wrecker `+0x38`. Retail RTTI and constructor stores distinguish the
primary CollisionObject/QuadTreeObject subobject from the GameObject subobject
at `+0xc`. The latter adjustment remains at virtual dispatch and `AppendChild`;
the constructor and the two nonvirtual methods receive the primary pointer.
The allocated canonical object is viewed through the existing Wrecker field
declaration for the remaining accesses. This does not unify every provisional
type used by Wrecker.

`SetBody` receives the separate `0x2a8`-byte PhysicsRigidBody allocation stored
at Wrecker `+0x40`. Its constructor writes the primary `0x556ec0` vtable. Slot
28 stores the rider's model node at body `+0x234`, which the complete `SetBody`
provider reads. `SetBody` takes that `PhysicsBody` base directly (vtable
`0x556e0c` slot 43 and every field offset the solver reads agree with
`PhysicsBody.h`).

The full 210-byte `Wrecker::AddProbe` caller passes a 12-byte vector by value
followed by a 32-bit node pointer. Its older `int bone` parameter carries the
unaltered result of `SoultreeObject::FindByName`: all fifteen calls in the full
1,516-byte Bike slot 97 preserve the return pointer before forwarding it.
The provider stores the pointer at probe record `+0xc`, the three coordinate
words at `+0/+4/+8`, and clears the hit word at `+0x10`. Records have a 32-byte
stride. The retained declarations and explicit casts preserve these bits;
`bone` is not treated as an integer index.

### Preservation

The canonical Wrecker object retains all 67 nondebug sections and 237
relocations; its aggregate retains all 72 sections and 277 relocations. Every
payload byte, section flag, relocation type/addend, and resolved local
destination remains unchanged under exactly the three method-name mappings.
Same-path comparisons exclude no regions or filenames. Portable retained pins
normalize only the explicitly enumerated canonical and sample filenames.

The retained test checks complete strict bodies, including every Wrecker
calibration body (30 since `SprayContactParticles` became exact) in both
objects, all 19 constraint providers, the Bike and PhysicsRigidBody producer
bodies, the node setter and finder, and the actual native helper extractions.
The unfinished `PushProbesOutOfBox` retains its complete resolved fingerprint
and its 1,200/1,312 score; it is not promoted or rebaselined.

### Native boundary

The fixture executes the unchanged source `Wrecker::AddProbe`, the actual
`ConstraintMethodCollisionModel::AddProbePoint`, and real `MemTag.cpp`
allocation/accounting and copy code. Both extracted append functions retain
all instruction bytes and relocation targets from their complete source
objects, apart from the explicitly identified extraction filename. Retail
equivalence is established by their full strict comparisons, not by executing
a mapped retail image in this fixture.

There are 2,560 ordinary cases: five initial counts (0, 1, 7, 15, 31), 128
deterministic raw coordinate/node patterns, two argument-storage choices,
and two allocator-accounting routes. The nonempty aliased cases read the
by-value point from an old probe that the real allocator subsequently frees.
Independent oracles check all old array bytes, the complete new probe record,
new zero position/hit entries, the full prepared receiver/model state and
guards, allocation sizes/free ownership, and accounting changes. The new
allocation's otherwise uninitialized bytes are filled with a known sentinel
at the instrumented CRT boundary, allowing the untouched normal field to be
checked rather than ignored.

Eight additional cases independently check the first access fault's kind,
address, and read/write direction, completed allocations, exact partial
stores, and accounting. These cover short receiver/model storage and each of
the three allocation failures. Failed allocations use initial count zero;
the fixture does not pretend that realloc fallback into an undersized old
block is safe. The complete allocator object is unchanged under only the
`malloc`, `free`, and `_msize` instrumented CRT names. Successful operations
use the real VC6 CRT; explicit NULL injection and sentinel filling are fixture
contracts, not claims about all heap failures or arbitrary allocator behavior.

Native receivers and accounting records are prepared raw storage. The
constructor and `SetBody` have strict, raw producer, layout, and call-ABI
evidence, but their complete lifetime/shape-loading graph is not executed
here. The finite integer-copy checks do not establish a running ragdoll,
solver behavior, arbitrary invalid-pointer semantics, or portable C++ object
lifetime and aliasing guarantees.

Reproduce with `VC6_ROOT` and `MCM2_EXE` set to the verified private inputs:

```powershell
$env:PYTHONPATH='.;tests'
python -m unittest test_bike_connections -v
```

### Actual game integration

Before the game linked, build `work/game-build/build-taq3kk_h` compiled 273/273
translation units and removed exactly these three unresolved symbols:
**183 -> 180**, none added. Every old production object preserved its complete
bytes and relocation destinations under those three names: 10,866 nondebug
sections and 46,268 relocations, with no filename exclusions.
The shared header resolves its collision include relative to its own directory.
Both Wrecker units also compile without project include paths in the retained
test, preserving the standalone calibration route. This include-path repair
preserves all production objects without symbol mappings or exclusions. Build
configuration and compiler flags remain unchanged. The retained test passes at
the actual source path. This does not establish startup, integrated menus or
racing.

## Collision hit-by default callback

`CollisionEmptyCallback` now supplies the missing default collision callback
with ordinary empty C++. Authentic VC6 emits the complete one-byte `RET` at
retail `0x00464e90`. The following fifteen bytes are alignment NOPs; the
preceding function at `0x00464e80` instead returns with four-byte stack cleanup.
This is not a placeholder for missing behavior.

The identity evidence is the installation and invocation chain, not the shared
tiny address alone. The complete strict 59-byte
`ConstraintMethodCollisionModel::SetRenderContext` receives the secondary
GraphicsTest subobject at primary `+0xc`, obtains the primary pointer, and
installs `0x00464e90` at secondary `+0x80`, hence primary `+0x8c`.
The existing contact callback is separately installed at primary `+0x88`.

The complete strict 1,102-byte `CollisionObject::QueryCollisions` invokes the
hit-by callback in three paths, at `0x00438fe5`, `0x00439112` and `0x0043927d`.
Each loads the hit object's `+0x8c` pointer, checks it for null, pushes the
querying object followed by the hit object, calls indirectly, and adds eight
to ESP. Thus the existing two-pointer cdecl callback declaration is supported
by the actual call sites. The callback result is unused. Semantic names and
the original translation unit remain provisional; other methods sharing the
same retail address retain their separate identities and calling conventions.

ConstraintMethodCollisionModel.cpp defines it before SetRenderContext, the one
function that names it (`CollisionCallbacks.cpp` until W4 U5; provisional, its
only user: the body is a fold that places no owner). There it is one 16-byte
executable COMDAT (one return plus alignment) with no relocation, and the
unit gains only that section. No shared header, existing caller or compiler
flag changes. The calibration runner includes the full callback extent.

`tests/test_collision_empty_callback.py` checks the hash-pinned retail image,
all three complete strict bodies, the callback's complete section contents and
flags, the secondary-pointer installation, all three argument/cleanup sequences,
and the actual compiled member offsets and callback type. It does not claim
native execution of the broad-phase query or integrated collision gameplay.

```powershell
$env:PYTHONPATH = '.;tests'
python tests/test_collision_empty_callback.py -v
```

Set `VC6_ROOT` and `MCM2_EXE` to the verified private inputs. Before the game
linked, the isolated real build `build-4h522ikm` compiled 260/260 translation
units and reduced unresolved symbols from 224 to 223, removing only this
callback with no additions. All 259 preceding production objects preserved
10,691 nondebug sections and 45,776 relocations under the separately verified
two UIAnim call-name changes, without filename exclusions. This does not
establish startup, menus or racing.

## Collision query and vector providers

`src/krusty2/CollisionOverlap.cpp` and
`src/krusty2/ConstraintMethodCollisionModel.cpp` (the vector helpers, defined
at its end) supply four complete functions
previously kept in samples. All four remain strict exact under VC6 SP3
`/O2 /GR /GX /MT /Z7`, with complete compiler-reported extents and every
relocation resolved. Function bodies, calling conventions and caller
declarations were preserved.

| Function | Retail VA | Bytes | Verified direct call sites |
|---|---:|---:|---|
| `SphereContainsPointXZ` | `0x0043a1e0` | 134 | QueryCollisions `0x00439055` |
| `BoundingSpheresOverlap` | `0x0043a270` | 183 | QueryCollisions `0x00438f45` |
| `CollisionDivide` | `0x0043c890` | 71 | HullVsModel `0x00437581`, `0x004376b2`; UpdateRelativeMotion `0x0043aa1e` |
| `CollisionRotateVector` | `0x0043ca20` | 115 | ApplyContactImpulse `0x0043c524`, `0x0043c75b` |

The query functions read the center at `+0x40` and radius at `+0x4c` of the
caller's object. Their header declares a provisional bounds view, preserving
the existing caller signatures. The point query uses only x and z; the sphere
query uses all three components. Both reject per-axis separation first and
then compare squared distance against the squared sum of radii, including
equality as an overlap. Conditional negation, floating-point comparisons and
operand order remain as decoded; no numerical edge-case rewrite was made.
The vector helpers preserve destination-pointer returns, reciprocal
multiplication for division, and row-vector rotation without translation.

Three exact-name unresolved symbols are supplied to the current production
callers. ApplyContactImpulse, a near miss in the same unit, calls the divide
and the rotation as `operator/` and `RotateVector`, which the game build's
link aliases join to the two definitions. The CollisionOverlap object has
only the VC6 `__fltused` marker undefined; it introduces no missing
game-code dependency.

Original TU identity remains separate from these body and caller proofs. No
literal assigns the sphere queries to either neighboring CollisionObject.cpp
or CollisionPoint.cpp. The divide and rotation bodies flank the vector
initializer set adjacent to ConstraintMethodCollisionModel.cpp, and its
ApplyContactImpulse calls them; header-inline COMDAT emission with that unit
is a strong inference, and that file defines them
([CONSTRAINTMETHODCOLLISIONMODEL.md](#out-of-line-operators)).
The reconstruction filenames and semantic names are
ours. CollisionOverlap.cpp also emits the existing Math3D header's four local vector
constants and initializer entries. Their storage is private to the object;
no original retail ownership or linked initializer ordering is assigned to
these additional copies. Four exact bodies do not mean whole-unit identity.

The existing physics target manifest routes the four checks to canonical
source. `tests/test_collision_helper_providers.py` checks the verified retail
hash and seven decoded direct-call instructions, recompiles both providers
and the two real canonical caller units, checks strict bytes, verifies exact
import names and the two link aliases, and checks dependency and initializer
scope.

```powershell
$env:VC6_ROOT = (Resolve-Path work/vc6sp3-disc).Path
$env:MCM2_EXE = (Resolve-Path work/game/mcm2.exe).Path
python -m unittest discover -s tests -p test_collision_helper_providers.py -v
```
