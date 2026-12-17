# CollisionPoint.cpp

`src/krusty2/CollisionPoint.cpp`: CollisionPoint, a contact point of a
physics body, and the functions that keep a body's points: adding and
removing them, placing them on the ground under their owners, merging the
touching ones into one push, and each point's friction.
`src/krusty2/CollisionPointCtor.h` holds the inline constructor that
AddCollisionPoint and Tire expand. The `//!` tags in the source point at the
entries under [Data](#data) and [Functions](#functions).

## Unit evidence

[ORIGINAL_UNITS.md](ORIGINAL_UNITS.md) has the confirmed `__FILE__` string,
the RTTI and the extent, `0x0043a1e0..0x0043b320`: CollisionObject.cpp
precedes it and the pixel blend helpers at `0x0043b320` follow. The two
sphere tests that open the extent are exact in
`src/krusty2/CollisionOverlap.cpp`; whether they belong to this unit is open.
The `.CRT$XCU` entries 62-65 are the file's vector constants
([INITIALIZERS.md](INITIALIZERS.md)).

## Status

Every function of the file is exact under `vc6_o2_ml`
([PHYSICS_VALIDATION.md](PHYSICS_VALIDATION.md#collisionpoint-and-projectedshadow),
which also gives the command). Each target's note in
`src/krusty2/targets.json` lists the source shapes it needs and the scores of
the forms that missed.

## Class

- RTTI `CollisionPoint`, no bases. Its vtable `0x005511d8` has two slots:
  the deleting destructor `0x0043b300`, with the empty destructor inline,
  and ComputeFrictionForce `0x0043b240`. Slot 1 has a name of its own, not
  QuadTreeObject's ComputeQuadTreeCode, so that Tire, which derives from
  both, can override this one alone.
- Size 0xc4, from AddCollisionPoint's `new(0xc4, __FILE__, 27)`.
- The member names are tier 3;
  [NAMING.md](NAMING.md#name-evidence-from-source-comments) has the evidence.
  frictionCoefficient and normalForce hold each other's roles (see there).
- CollisionContactOwner, the type of `ownerNode`, stands for the scene node:
  the points use one method of it, `0x004fd660` (thiscall, `ret 8`), which
  SoultreeObject has as LocalToWorldPoint, and Bike passes its model nodes to
  AddCollisionPoint. The functions here call SoultreeObject's
  LocalToWorldPoint through a cast. Name tier 3.

## Data

### The vector constants

The zero vector and the three unit axes, `.CRT$XCU` entries 62-65: each
thunk (`0x0043b050`, `0x0043b0a0`, `0x0043b0f0`, `0x0043b140`) jumps to a
60-byte body that builds the value in a stack temporary and copies it out,
which copy-initialization from a constructor call gives (as for
ConstraintMethodCollisionModel.cpp's `0x00579830`). CollisionVec3's
three-float constructor is the out-of-line `0x00404e60`, so the constants
are CollisionPointConstVec3s, whose constructor is inline; the type stands
for the vector of a header that is not recovered. The zero vector
(`0x005797f0`) and the y axis (`0x00579810`) have external linkage, so the
constructor in `CollisionPointCtor.h` reads this storage from other files
(CollisionTypes.h declares them); the x and z axes are file-local and unread.

The file declares Math3D.h's Vec3DotCall itself: including Math3D.h would add
that header's vector constants to the file's initializers.

## Functions

### UpdateRelativeMotion

The five helpers above it have the shapes of the header inlines the original
used (Math3D.h has the same operators): results returned through the
three-float constructor, the cross product with bracketed products, and a dot
product grouped `z + (x + (y))`, the term and operand order retail emits at
both expanded dot sites. The function exhausts VC6's inline budget
([VC6_INLINE_BUDGET.md](VC6_INLINE_BUDGET.md)), so retail calls the
out-of-line constructor `0x00404e60` inside the expanded operators
(CollisionVec3's declared-only constructor stands for it), and the
out-of-line dot `0x0040ae30`, length `0x00435ec0` and division `0x0043c890`
at the later sites: Vec3DotCall, CollisionLength and CollisionDivide. The
semantics are tier 3.

### Helpers

- CollisionPointVec3 derives from CollisionVec3 to give the rest of the file
  an inline three-float constructor. The original vector type's constructor
  and operators are inline in a header, and retail calls their out-of-line
  copies only where a function exhausts the inline budget; CollisionTypes.h
  declares CollisionVec3's constructor out of line for those sites.
- ScaleVec3 returns `v * s` through that constructor, as Math3D.h's
  `operator*`: retail builds the three products in a stack temporary, then
  copies it out (ComputeFrictionForce).
- ClampNonNegative, InlineSum and InlineDifference, SoultreeMergeContacts'
  helpers, have the same header-inline shapes. ComponentProduct takes `a` by
  value: retail copies `*scaleB` to a stack temporary before the product (the
  output may alias it). GroupedCross is CollisionCross with each product
  bracketed, retail's operand order for the merge's angular term; the shared
  helper's bare form schedules the products differently. Their names are
  tier 3.

### SoultreeMergeContacts

The signature is provisional and the semantics tier 3. The deepest
penetration is kept in the dead `points` argument slot and the normal's
squared length in the `normal` slot, as in retail. The first-contact clamp is
by value (the value stays on the x87 stack across the compare), the loop
loads the penetration once, the normal's squared length is accumulated y,
then x, then z (retail squares y in place), and the angular term crosses
through GroupedCross.

The loop adds the contact's y into the sum through a pointer to it. sum.y is
then never stored directly, so in `sum * (1/merged)` VC6 multiplies it
component-first (`fld sum.y; fmul st(1)`) while x and z, stored directly, are
scalar-first, as in retail ([VC6_PATTERN_CORPUS.md](VC6_PATTERN_CORPUS.md),
section 6). Accumulating all three through the pointer gives the
component-first form for all three; direct accumulation, every scale helper
shape and CollisionObject's mean idiom give it for none.

### SoultreeRefreshContacts

The signature is provisional. CollisionRefreshContact is the code retail
repeats in both paths, the grip store and return included. The two paths are
an if/else with one trailing `return 1`: with a return inside the
single-contact path VC6 pushes ebx/ebp/esi/edi at entry; with a single exit
after the return for a null `enabled` it delays them past that return, as
retail does. The loop walks a pointer local `pp` copied from points after an
`if (count > 0)` guard: then VC6 loads points before terrain and keeps the
loop counter in points' dead argument slot, as retail does. The single
contact's position is summed through InlineSum (the sum returned through the
three-float constructor): with the member-store `operator+` VC6 stores its y
before the `fstp` of z, retail after. The owner's transform is
SoultreeObject's LocalToWorldPoint with its returned temporary bound to a
const reference, so both copies read the result through the returned
pointer, as in retail.

### CollisionRejectFrom

Retail emits the dot product's y term first, with b's component loaded
first; the bracketed middle product gives that order
([VC6_OPERAND_ORDER.md](VC6_OPERAND_ORDER.md#3-redundant-parentheses-around-a-product)).

## Collision-point consumers

The physics-step and vehicle callers now use the existing CollisionPoint
implementations at three verified call boundaries. No new algorithm, wrapper,
linker alias or replacement object layout is introduced.

| Caller | Retail call site | Existing provider | Complete provider bytes |
| --- | --- | --- | --- |
| SoultreePhysicsBaseObject slot 31 | `0x501e70` | CollisionPoint::UpdateRelativeMotion, `0x43a640` | 1003 |
| SoultreePhysicsBaseObject::RunSteps | `0x5030d6` | UpdateCollisionPointWorldPositions, `0x43aff0` | 88 |
| Vehicle slot 49 | `0x52ae13` | UpdateCollisionPointWorldPositions, `0x43aff0` | 88 |

Both providers already exist in `src/krusty2/CollisionPoint.cpp` and
remain complete strict matches. `CollisionPoint.h` now declares the existing
free function. The two callers include that header after their existing
includes. Source ownership is unchanged. The reduced SoultreeContact and
VehicleContact views remain provisional; these joins do not identify every
field or establish complete class equivalence.

### Point-relative receivers and array producers

The physics base holds a point-pointer array at `+0x12c` and a count at
`+0x130`. Slot 31 loads each stored pointer directly into ECX, checks owner
`+4` and penetration `+0x98`, and updates contact state `+0xb4`. Its call at
`0x501e70` passes four 12-byte xyz vector pointers and a float, returning void
with `ret 20`. The explicit casts preserve the same receiver and all argument
addresses. In particular, the fourth argument aliases the point's `+0x38`
relative-position field. UpdateRelativeMotion writes that field before reading
the fourth vector; no temporary vector copy is introduced.

Retail Bike::LoadBike calls AddCollisionPoint at `0x4089c2`, `0x4089fb` and
`0x408a38`, using this same array and count. The complete 565-byte producer at
`0x43a330` allocates `0xc4` bytes, initializes the CollisionPoint vptr to
`0x5511d8`, stores the returned primary pointer into `points[*count]` at
`0x43a51c`, assigns owner `+4` at `0x43a550`, and increments the count at
`0x43a55d`. These allocation and storage instructions establish receiver
identity independently of shared function addresses.

The array also accepts secondary CollisionPoint subobjects. Retail Vehicle's
160-byte AddWheel adds `0xb8` to a nonnull wheel at `0x525d7d`, then passes
that adjusted pointer and the same array/count to AddExistingCollisionPoint
at `0x525da1`. The 109-byte producer at `0x43a570` stores that pointer and
clears its owner field. No additional adjustment belongs at the consumers.

Raw Tire RTTI supplies independent multiple-inheritance evidence: the secondary
CollisionPoint table `0x5584fc` has COL `0x55f530`, literal type name
`.?AVTire@@`, and object offset 184. The CollisionPoint base descriptor
`0x55f560` has PMD `(184, -1, 0)`. Tire's constructor writes CollisionPoint's
base vptr at `[this+0xb8]` at `0x512f66`, then Tire's derived secondary vptr
there at `0x513135`. Its primary CollisionObject and secondary GameObject
views are separate. Thus the array can contain both standalone primary points
and already-adjusted secondary point pointers.

UpdateCollisionPointWorldPositions takes the original array address and count
without copying or advancing them in the caller. It skips points without an
owner or active contact, then updates world position through the existing
scene transform. Slot 31 similarly skips ownerless wheel points and clears
their contact state. This scope does not reconstruct the separate Tire path.

### Complete object preservation

The only imported-name substitutions are:

```text
?UpdateRelativeMotion@SoultreeContact@@QAEXPAUVec3@@000M@Z
  -> ?UpdateRelativeMotion@CollisionPoint@@QAEXPBUCollisionVec3@@000M@Z
?SoultreeResetContacts@@YAXHPAPAVSoultreeContact@@@Z
  -> ?UpdateCollisionPointWorldPositions@@YAXHPAPAVCollisionPoint@@@Z
?VehContactsC@@YAXHPAPAUVehicleContact@@@Z
  -> ?UpdateCollisionPointWorldPositions@@YAXHPAPAVCollisionPoint@@@Z
```

A same-path private trial first preserved eight complete caller/provider/header
consumer objects. After applying the changes, canonical-path compilation was
compared against the actual published baseline `build-6bsh80s7`: **828 nondebug
sections and 4,016 relocations** remain unchanged across SoulTreePhysics,
Vehicle, CollisionPoint, CollisionObject, Bike, ConstraintMethodCollisionModel,
CollisionCharacter and BoundingBoxTreeQuery. Comparison includes section
characteristics, every raw byte and relocation addend, relocation type/site,
and destination identity. Defined local destinations use section plus offset;
only the three external names above are substituted. Debug records are excluded.
No raw-byte or filename exception is used in the canonical-path comparison.

The complete 127-byte slot 31 and 1,921-byte RunSteps callers remain strict.
Vehicle slot 49 remains a nonexact 3,254-byte body with 3,229 matching positions;
its full bytes and relocation destinations are unchanged. No partial body is
trimmed, rescored or repinned to hide a difference.

The gearbox regression also fingerprints external symbol names. Its slot 49
expectation is updated for the approved world-position provider name at the
REL32 relocation at body offset 1,236. Independent comparison preserves all
3,254 raw bytes and all 56 relocation records under that single substitution;
the resolved fingerprint, extent and matching score are unchanged. The private
`gearbox-fingerprint-review.json` records both raw-name digests and the sole
renamed relocation.

Before the game linked, the integrated real build `build-3jal2tv5` compiled
all **235** source units and reduced unresolved names **307 to 304**, removing
precisely those three imports and adding none. Its complete old-object
comparison preserved **10,582 nondebug sections and 45,548 relocations** under
the same three substitutions. That is source/link evidence, not runtime
evidence.

Private reproducible evidence resides in `work/contact-connections38/`:
`renames.json`, `objects.json`, `live-objects.json`, `focused-functions.json`,
`prove_live_objects.py`, `check_functions.py`, and the retail producer/RTTI
instruction reports. Native boundary validation is recorded separately by the
focused collision-point-consumer regression. Its small native executable uses
an explicit validation-only mapping for the existing CollisionVec3 normalization
call view. The zero/Y-axis constants now use ordinary source linkage to the
actual existing CollisionPoint objects and their original CRT initializers; see
[shared contact storage](#shared-collisionpoint-vector-storage). The normalizer mapping is
not a production connection. Strict matching of the complete providers does not
establish closure of every remaining dependency.

### Native validation

`tests/test_collision_point_consumers.py` compiles the real source objects with
authentic VC6 SP3. The native executable uses the complete CollisionPoint object,
an unchanged extraction of slot 31, and the actual math and scene helpers.
The extracted slot 31, CollisionLength, UpdateWorldMatrix and LocalToWorldPoint
bodies are checked against both their full production objects and retail.
There are **26 complete strict checks**, including the two contact producers,
the zero/Y-axis initializer bodies and thunks, and the complete strict callers.
The full nonexact Vehicle slot 49 retains its baseline resolved fingerprint.

The fixture compares **39,557** finite scenarios:

| Cases | Scope |
| --- | --- |
| 32,768 | Slot 31 and world-position refresh: 64 input seeds, counts -1 through 6, 16 owner/contact/cache modes, and duplicate-entry variants |
| 6,144 | Direct relative-motion calls: 64 input seeds, eight argument-alias arrangements, four rounding modes and three x87 precision modes |
| 640 | Invalid receiver, list, point, owner and vector addresses, including progressively readable contact prefixes ending at a protected page |
| 5 | Independent expected outcomes: active/state-2/ownerless handling and recomputed lever arm, empty-list early exit, null-point access fault, inactive-point preservation, and a known translated world position/cache update |

Point arrays mix standalone prepared storage with pointers at `+0xb8` into
Tire-sized prepared storage. A separately compiled native layout probe using
the actual Tire declaration confirms that static conversion to CollisionPoint
adds `0xb8`; raw retail RTTI, constructor writes and array-producer instructions
provide independent identity evidence. No Tire or physics-object constructor,
destructor, virtual-base lifetime or complete provisional-view equivalence is
claimed. Odd-index secondary points are also exercised with prepared nonnull
owners to test the generic pointer boundary; that does not claim the normal
wheel producer initializes owners that way.

Both runs use the same deterministic addresses. Comparisons include the entire
physics receiver, point and scene-node storage with surrounding guards, pointer
array, vector arguments, writable guard-page prefix, post-call floating-point
status/control, and access-fault kind/address plus the six x87 exception-status
bits at the fault. The fourth slot-31 argument aliases the relative-position
field that the provider first overwrites. Direct provider cases additionally
alias all four inputs with normal, position, direction and slip fields. All
floating-point exceptions remain masked; unmasked FP faults, complete saved
register contexts and execution resumed after faults are outside this test.

The private retail image is hash-pinned. Its slot-31 call still executes the
complete retail relative-motion body; neither tested provider is replaced.
Only decoded direct calls from the two retail providers are redirected to the
verified source helpers: vector construction, rejection, normalization, dot,
length/division, FastSqrt/FastInvSqrt, and LocalToWorldPoint. Actual strict table
initializers run before the matrix. Scene helpers perform their actual cache and
matrix operations, with no scripted math or virtual callbacks.

The native link has one explicit validation-only accommodation. The existing
CollisionVec3 normalization import is bound to the actual 150-byte Vec3 provider,
whose hidden-output pointer and source pointer occupy the same cdecl stack words
and whose return register is the same output pointer. That change affects only
private COFF symbol metadata; every section payload and instruction byte remains
unchanged. The zero/Y-axis constants use actual exported source storage with no
private relocation editing or fixture definitions. The test checks their storage
destinations, all three destination addends, strict initializer bodies/thunks and
`.CRT$XCU` links. The normalizer remains an unresolved production dependency.
Allocation entry points are fail-fast and
unreached here; the existing bike-contact suite covers real source allocation
and removal, and the existing scene-contact suite covers the larger independent
transform/cache matrix. Full RunSteps and Vehicle-frame execution is not part
of this native fixture.

Reproduce the focused test and the complementary existing provider suites:

```powershell
$env:PYTHONPATH = '.'
$env:VC6_ROOT = (Resolve-Path work/vc6sp3-disc).Path
$env:MCM2_EXE = (Resolve-Path work/game/mcm2.exe).Path
python -m unittest discover -s tests -p test_collision_point_consumers.py -v
python -m unittest discover -s tests -p test_collision_point_scene_connections.py -v
python -m unittest discover -s tests -p test_bike_contact_connections.py -v
```

### Remaining scope

The old provisional collaborator declarations are retained to preserve compiler
input order; no implementation is supplied for those old names. No shared
vector class identity is inferred from compatible xyz layouts. The adjacent
VehAddContact join remains deferred: its provisional integer threshold and the
canonical float parameter require an independently proved bit-preserving call
boundary, not a numeric cast. Integrated contact scheduling and racing remain
unverified.

## Shared CollisionPoint vector storage

CollisionPoint's zero and Y-axis reads now refer directly to its existing
initialized objects. Two obsolete external names no longer leave unresolved
references. The source defines no additional vectors and adds no initializer,
translation unit, wrapper or linker alias. The separate normalization call-view
import remains unresolved.

### Source and identity

`src/krusty2/CollisionPoint.cpp` already defined four constructor-bearing
vector constants. The zero object at retail `0x005797f0` and Y object at
`0x00579810` now have external const linkage, declared through the incomplete
`CollisionPointConstVec3` type in `CollisionTypes.h`. The full type and unchanged
copy-initialization expressions remain in their existing source file. The X/Z
objects remain local.

The point methods, shared inline constructor and three near-miss sample reads
use explicit `const CollisionVec3` views of those same 12-byte xyz objects. This
connects observed storage; it does not establish the original header vector type
or make all reconstructed vector classes interchangeable. Source-file attribution
and the initializer grouping retain the evidence recorded in CollisionPoint.cpp.

| Existing object | Retail VA | Emitted BSS offset | Initial value | Initializer thunk / body |
|---|---:|---:|---|---|
| `kCollisionPointZero` | `0x005797f0` | 32 | `(0,0,0)` | `0x0043b050` / `0x0043b060` |
| `kCollisionPointXAxis` | `0x00579800` | 48 | `(1,0,0)` | `0x0043b0a0` / `0x0043b0b0` |
| `kCollisionPointYAxis` | `0x00579810` | 0 | `(0,1,0)` | `0x0043b0f0` / `0x0043b100` |
| `kCollisionPointZAxis` | `0x005797e0` | 16 | `(0,0,1)` | `0x0043b140` / `0x0043b150` |

The table's BSS offsets describe the compiled source object, not retail absolute
addresses. All four offsets are unchanged. The complete BSS section remains
60 bytes, unbacked, with characteristics `0xc0400080` (writable uninitialized
data). The retail zero/Y addresses are also writable, unbacked storage before
CRT startup. C++ const linkage does not change that initialization phase.

All eight initializer functions remain strict: each 5-byte thunk reaches its
existing 60-byte body. The single 16-byte `.CRT$XCU` section retains flags
`0xc0300040`, zero addends and its original ordered entries
`_$E2`, `_$E5`, `_$E8`, `_$E11`. Each body still writes three DWORDs at offsets
0, 4 and 8 of the same object. In particular, the Y-axis is initialized to one
in its middle component during startup; it is not replaced by loader-zero data.

### Complete preservation

`tests/test_collision_point_storage.py` checks all 17 registered strict functions
in both the canonical and aggregate objects: **34 strict comparisons**. It also
pins both complete objects, including the remaining near-miss function, all data
and CRT sections, section flags, and every relocation location/type/addend/destination:
**63 nondebug sections and 252 relocations** (62 and 239 before the contact merge
`0x43aa30` became exact and moved into the canonical object). No partial body is shortened or
rescored to accept this connection.

Changing the variables' linkage changes COFF section placement and public names.
The comparison identifies sections by their defined symbols and exact offsets,
including static initializer names; anonymous sections retain kind and order.
Only the two old external storage references join the already-existing BSS
objects. No arbitrary targets are collapsed. Complete recognized `__FILE__`
literals are checkout-relative in the retained regression; actual same-checkout
before/after comparisons need no filename exclusion.

A private include-closure trial also compiled 55 affected production sources and
the point sample before and after: all **2,739 sections and 11,129 relocations**
were preserved under those two joins. Shadow checkout filename prefixes were
explicitly normalized for that private comparison. Its scope is recorded in
`work/contact-connections41/implementation/sources.json` and
`whole-object-proof.json`; it is separate from the parent's final composed game
object comparison.

### Actual source validation

The existing consumer fixture no longer rewrites zero/Y COFF relocations. Both
older bike-contact and scene-contact fixtures also removed their substitute
storage definitions and manual assignments. Their native startup checks read the
actual exported objects after the real source CRT initializers have run and
require all six expected float values.

The focused suites pass:

- `test_collision_point_consumers.py`: 26 strict checks and **39,557** actual
  source contact, mixed-array, alias, FP and fault comparisons.
- `test_bike_contact_connections.py`: 68 strict checks, seven unchanged complete
  partial fingerprints and **13,056** native allocation/contact cases.
- `test_collision_point_scene_connections.py`: 41 strict checks, one unchanged
  complete partial fingerprint and **19,541** native allocation/cache/transform
  cases.

These suites retain their documented finite domains and scripted boundaries.
The normalizer's validation-only ABI binding remains explicit in the consumer
fixture; this storage change neither supplies that production import nor expands
native coverage to an entire physics frame or game session.

Before the game linked, the final combined source build
`work/game-build/build-jduiaxj0` compiled all 240 units and reduced unresolved
names from 284 to 282 for this isolated storage step. This does not establish
startup, menus or racing.

### Reproduce

```powershell
$env:PYTHONPATH='.'
$env:VC6_ROOT=(Resolve-Path work/vc6sp3-disc).Path
$env:MCM2_EXE=(Resolve-Path work/game/mcm2.exe).Path
python -m unittest discover -s tests -p test_collision_point_storage.py -v
python -m unittest discover -s tests -p test_collision_point_consumers.py -v
python -m unittest discover -s tests -p test_bike_contact_connections.py -v
python -m unittest discover -s tests -p test_collision_point_scene_connections.py -v
```

Private `work/contact-connections41/object_view.py` provides the complete-object
view for actual before/after build comparison. It performs no filename
normalization by default and reports every requested filename exception.
Private evidence is not required to run the retained tests.

## Bike contact-list connections

`Bike::LoadBike` and `Bike::~Bike` now call the existing `AddCollisionPoint`
and `RemoveCollisionPoint` providers directly. The retired local function
names described the same decoded allocation/list boundaries with provisional
pointer types. Explicit casts preserve those addresses without wrappers or
new method implementations.

| Provider | Retail VA | Complete strict extent | Bike calls |
| --- | --- | --- | --- |
| `AddCollisionPoint` | `0x0043a330` | 565 bytes | Three in the loader |
| `RemoveCollisionPoint` | `0x0043a5e0` | 85 bytes | Two in the destructor |

The allocation helper's source attribution is anchored by retail's
`CollisionPoint.cpp` string at `0x00568730`. Its complete body inlines the
constructor, allocates `0xc4` bytes, stores the new primary pointer into the
list, copies the local position, records owner/threshold/load parameters,
and increments the count. Its final integer parameter retains the 32-bit
track/surface-owner address. Bike stores the three results directly as
`CollisionPoint*` (`leftBarContact` +0x5f8, `rightBarContact` +0x5fc,
`tailContact` +0x600). Native layout checks establish those Bike offsets,
CollisionPoint's `contactState` at `0xb4`, and the three 12-byte vector
components that let the steer-torque code read `worldPosition` and
`surfaceNormal` as `Vec3`.

The wheel contact is a **secondary** subobject. Retail Tire RTTI reached
through vtable `0x005584fc` gives object offset `0xb8` and the nonvirtual
CollisionPoint PMD `(0xb8, -1, 0)`. The destructor passes the existing
`wheel + 0xb8` address unchanged. Removal shifts the tail of the pointer list,
clears its vacated slot, and stops after the first match; it does not delete
the embedded contact. The shared header now declares this already-defined
helper alongside `AddCollisionPoint`.

### Verification

`tests/test_bike_contact_connections.py` verifies the private image hash,
RTTI, all five direct caller destinations, provider COFF imports, the two
complete strict providers, and native layouts. It preserves 68 strict
provider/caller cases and all seven complete Bike partial fingerprints,
including the 6,745-byte loader candidate (6,428 matching positions). No
partial body is admitted or relabeled exact by this connection.

The native fixture links the actual complete production `CollisionPoint.obj`.
It executes both helpers against the private retail bodies in 13,056 cases:
capacity rejection, successful allocations, null allocation, allocator
exceptions, pointer identity, initialized object storage, duplicate/null/list
entries, missing removals, and vacated-slot clearing. Floating-point inputs
include signed zero, finite values, infinities, and NaNs. Independent expected
outcomes cover ordinary construction, first-match removal, and both failure
paths. A null allocation preserves retail's write fault at address `8` rather
than adding a guard.

Only retail's verified debug-allocation call at `0x0043a350` is redirected.
The fixture supplies the known zero/y-axis global values and normalizes the
single stored vtable address after checking the expected retail/production
identity. All other allocation/list bytes, returned pointer, call parameters,
exception details, and x87 status/control are compared. Unused dependencies
needed to link the full object fail fast. Floating-point exceptions are
masked; each run resets the x87 stack as an allocation fault may interrupt
the function with live stack values. This is a helper-boundary test, not a
complete motorcycle simulation.

The isolated real build compiled 209/209 translation units and changed
458 unresolved names to 456: exactly the two retired Bike names disappeared,
with none added. All 209 pre-existing objects preserved their complete
10,427 nondebug sections and 45,122 relocations under those two name
substitutions. Comparison includes raw bytes, padding, relocation addends,
types, and destinations; compiler-local targets use destination-section
identity and offset. Private reports are under
`work/game-build/contact-round22/`.

With private `VC6_ROOT` and `MCM2_EXE` configured:

```powershell
python -m unittest discover -s tests -p test_bike_contact_connections.py -v
```

## Contact scene and dot-provider connections

`CollisionPoint::UpdateRelativeMotion` now calls the existing canonical
`Vec3DotCall` at its three out-of-line dot sites.
`UpdateCollisionPointWorldPositions` calls the existing
`SoultreeObject::LocalToWorldPoint` provider through the contact's primary
scene-node address. These are declaration/call-boundary connections; no
provider body, vector arithmetic, class layout or storage was added.

| Existing source provider | Retail VA | Complete strict extent | Connected production calls |
| --- | --- | --- | --- |
| `Vec3DotCall(const Vec3*, const Vec3*)` | `0x0040ae30` | 29 bytes | 3 |
| `SoultreeObject::LocalToWorldPoint(const Vec3&)` | `0x004fd660` | 168 bytes | 1 |

The dot provider in `VectorCalls.cpp` preserves retail's `(y*y + x*x) + z*z`
product ordering at these self-dot sites. The shared inline `DotProduct` is
not substituted. The pointer casts preserve the same three consecutive
float components and the same input addresses, including the self-alias.
`CollisionPoint.cpp` includes the narrow vector, matrix and scene declarations;
it repeats the canonical dot prototype to avoid importing `Math3D.h`'s
per-unit vector initializers.

### Receiver and result-buffer evidence

Bike's contact producer supplies real primary scene-node addresses. Its loader
calls the constructor at `0x004a23a0` for the handlebars component. That
constructor calls `SoultreeObject::FindByName` at `0x004fdae0` and stores its
returned pointer unchanged at component offset `0x40`. The contact-allocation
calls at `0x004089c2` and `0x004089fb` pass this pointer; the third call at
`0x00408a38` passes Bike's model pointer from `+0x3bc`. The existing
`AddCollisionPoint` body stores the owner argument unchanged at contact `+4`.
The source already declares those node/model inputs as `SoultreeObject*`.

SoultreeObject RTTI reached through primary vtable `0x00557c18` records the
primary offset as zero and the GameObject base at `+12`. The transform helper
uses the primary node's world matrix at `+0xf8`, after calling its real
`UpdateWorldMatrix`. No GameObject adjustment is appropriate here. This
establishes the accessed boundary, not equivalence of every provisional
`CollisionContactOwner` use or every larger owner type.

The old call view explicitly supplied a temporary output pointer and a point
pointer. The canonical method returns a 12-byte `Vec3` through VC6's hidden
first stack argument; the input reference is the second pointer, ECX is the
unchanged node, EAX returns the output pointer, and `ret 8` pops both arguments.
Assigning through the canonical vector view preserves the entire 88-byte
consumer, including its temporary result buffer and subsequent contact copy.
The input is contact `+8`; the final world position is contact `+0x14`.

### Preservation and native validation

A private same-path baseline/current compilation compared both complete
`CollisionPoint.cpp` and the aggregate `CollisionPointNearMisses.cpp`:
62 nondebug sections and 239 relocations remain identical under the two
explicit external-name substitutions. Raw bytes, section properties,
relocation kinds/addends and resolved local section/offset destinations are
preserved. The aggregate's two complete partial bodies remain 845 bytes with
820 matching positions and 615 bytes with 604 matching positions, with their
previous resolved-byte hashes unchanged. (Since then the 845-byte contact merge
`0x43aa30` and the 615-byte refresh `0x43ad80` have become strict exact and
moved into `CollisionPoint.cpp`; the aggregate sample is gone.)

The isolated authentic build compiled all 216 sources and reduced unresolved
symbols from 375 to 373, removing exactly these two names and adding none.
Its complete comparison against the preceding build preserved all 216 old
objects: 10,468 nondebug sections and 45,323 relocation records under the
same two substitutions. Ignored evidence is in `work/game-build/contact28/`.

`tests/test_collision_point_scene_connections.py` verifies 41 complete strict
comparisons, the refresh's partial hash, provider imports, decoded producer/callee
instructions, RTTI and native layouts. Its native executable links the actual
complete `CollisionPoint.obj` and `VectorCalls.obj`. The scene cache and point
transform are unchanged source extractions; both emitted methods must match
retail and the full production object at their complete 858- and 168-byte
extents before execution. Their matrix product and recursive parent-cache
updates are actual source, not scripted helpers.

The 19,541 native cases exercise allocation-to-owner storage, zero/negative
counts, inactive and null-owner contacts, duplicate list entries, cached and
stale matrices, roots and parent chains, transformed positions, vector
self-aliasing and dot results. Whole guarded contact/node storage and the
pointer list are compared against an independent finite integer-valued
matrix/vector oracle. A null contact entry preserves the decoded read fault
at address 4. Only allocation is scripted on the exercised contact path;
unexercised dependencies terminate the fixture if accidentally called.
This is bounded native evidence, not universal floating-point, arbitrary
scene-hierarchy or full collision-system validation.

The existing bike-contact test still passes 68 strict checks, seven complete
partial hashes and 13,056 native allocation/removal cases. Its unreachable
link guards now use the canonical signatures. The vector-constructor suite
also retains 355 strict checks, 28 complete partial hashes and 72,240 native
raw-bit cases.

### Deferred boundaries

The `Vec3Normalize` explicit-output call remains unresolved: a private
canonical return-value trial changed the strict 1,003-byte caller's operand
order; a named-result form grew it to 1,005 bytes. No arithmetic or baseline
was changed to accommodate that trial.

`SoultreeRefreshContacts` (`0x43ad80`) now calls the canonical
`SoultreeObject::LocalToWorldPoint` too. Its returned temporary is bound to a
`const CollisionVec3&`, so both contact copies read through the returned
pointer as in retail. Copying the call into a `const Vec3&` and casting it at
each copy changed the 615-byte body to 627 bytes. The production object imports
the canonical method twice and the old explicit-output view not at all. The
old declaration and its binding key remain in `CollisionPoint.h` and the
binding files, but no compiled object uses them.

Reproduce with native private inputs configured:

```powershell
$env:PYTHONPATH='.;tests'
python -m unittest test_collision_point_scene_connections test_bike_contact_connections test_vector_constructors
```
