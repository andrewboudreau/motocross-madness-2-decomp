# LightEmitter.cpp, Quantize.cpp, MSZoneInterface.cpp

Names are provisional.

- `LightEmitter.cpp` (`src/krusty2/LightEmitter.cpp`; RTTI
  LightEmitter vtable `0x005550cc`, LightManager `0x00555144`; xrefs
  `0x0049e276..0x0049e4fc`): the per-file vector initializers, the emitter
  constructor/destructors, colour/range/position/direction setters, the
  initialiser `0x0049e230` ("sphere.slt", jump table in the extent), the
  manager constructor/destructors, add, change counter, find-by-type
  `0x004a0190` and the cdecl vector negation `0x0049f180`. 26 cases.
  The lighting routine `0x0049e4a0` (`LightManager::LightVertices`) and its three workers (`0x0049e6b0`
  to `0x0049f1be`, `0x0049f1c0` to `0x0049f8b5`, `0x0049f8d0` to
  `0x004a0150`) each have an ebp frame and round nine
  times with an inlined `__asm` helper (`fstp [tmp]; mov [p], eax; fld
  [tmp]; mov eax, [p]; fistp [eax]`, the value and the destination pointer
  homed in stack slots), which VC6 emits only for inline assembly. They are
  written in this unit (`src/krusty2/LightEmitter.cpp`) with the
  reconstructed helper `FloatToIntFistp` ([INLINE_ASM.md](compiler/INLINE_ASM.md#inline-asm-float-to-int-helper));
  LightVertices is strict exact (513/513, calibration case), and the workers are near misses. The shared bodies at slot 12
  (`0x00467ae0`) and slot 8 (`0x004452e0`) compile exact but are not
  counted, since the address alone does not prove ownership.
- `Quantize.cpp` (RTTI `ColorMapper : BaseObject`, vtable `0x00557658`;
  xrefs `0x004dde47..0x004de12e`): the table loader (raw or LZW), the
  555/565 table builder, constructor, destructors and three accessors.
  8 cases.
- `MSZoneInterface.cpp` (xrefs `0x004aa36c..0x004aa64d`, code
  `0x004aa010..0x004aa7e9`): the MSN Gaming Zone queries and score report
  of TrackGame+0x3410, the per-file vectors and the construction/atexit of
  the global TrackGame at `0x006851a0`. The definition of
  `LpGame` is placed here because `0x0056e26c` follows this
  file's strings in .data (strong inference). `SendDebugMessage` is
  declared variadic (retail calls `_vsnprintf`). 16 cases, including
  the lobby queries `0x004aa360` and `0x004aa4e0`
  ([The lobby queries](#the-lobby-queries)). The per-file vectors are
  `0x00685170`, `0x00685180`, `0x00685190` and `0x00685160`, initialised by
  `0x004aa010..0x004aa14b`. The soultree physics inlines inside this TU
  (`0x004aa150..0x004aa340`) are registered in `SoultreePhysicsMethods.cpp`;
  one of them reads this file's y axis
  ([UNITS.md](UNITS.md#unit-layout)). MSZoneInterface.cpp's `//!` tags point
  at the entries under
  [MSZoneInterface.cpp functions](#mszoneinterfacecpp-functions).

## Function names

Names given from each function's behaviour (string literals, D3D/DirectDraw
method slots and arguments, callers); the address-derived names they
replace are in Git history. Tier 3 unless the entry says otherwise.

- `0x0049e0f0` `SetRange`
- `0x0049e150` `SetPosition`
- `0x0049e1e0` `SetDirection`

## LightEmitter.cpp functions

### LightEmitter::Create

`0x0049e230`, exact (348/348, re-measured 2026-12-07). The switch lists types
0, 3, 6 and 7, which keep the current mode: they still occupy its jump table,
which spans 0..7 as retail's does. LightEmitter.cpp tags it `//! codegen`.

### LightManager::SetRenderContext

`0x004452e0`, a body several classes' slots share. It only passes the context
on to GameObject, but LightManager's slot points to it rather than to
GameObject's own function. LightEmitter.cpp tags it `//! retail-quirk`. It
compiles exact but is not counted, as the unit note above says.

### Vertex lighting

LightVertices lights the terrain's vertices (through Terrain `+0xc40`), the
particle renderer's and D3DIMSoulTree's. The three workers are private
LightManager members; nothing else calls them.
[UNITS.md](UNITS.md) holds the evidence that places them
in this unit. The emulator case `tools/emu_cases/grid_light_vertices.py`
drives LightVertices and the workers against retail and is clean for each.

Rounding: retail rounds light terms with its inline-asm fistp helper
(current rounding mode, round-to-nearest-even) and converts the light colours
with `_ftol` (truncation); the `- 0.5f` sites are retail's own. All four
functions call the helper (FloatToIntFistp.h,
[INLINE_ASM.md](compiler/INLINE_ASM.md#inline-asm-float-to-int-helper)), which also gives them
their EBP frames. The truncating light-colour casts go through
LightingColorByte, so every other float-to-int conversion in the block is a
fistp site.

Range: each term is a colour byte (a light colour times 255, truncated)
times a facing value, the dot product of a vertex normal with a unit light
vector (point and positional lights normalise it; a directional light uses
its direction rotated by the rigid inverse), or a per-vertex sum / 256 times
a colour byte. So the values stay far inside int for any light colour near
the 0..1 range (inference from the data flow; colours far outside it would
be needed to leave int).

### Helpers

The workers make retail's out-of-line calls (confirmed call targets):
`0x0040ae30` Vec3Dot, `0x00460c00` FastInvSqrt, `0x005015b0` Vec3ScaleCall,
`0x00404e60` Vector3's constructor, `0x0049f180` unary operator- and
`0x0042a450` Vec3TransformNormal. They matter to behaviour, not only to
shape: VC6 groups the three-term sums of an out-of-line body differently from
the same sums written inline (`0x0042a450` adds z*m31 + y*m21 first, the
inlined rotation in LightAmbientPlusOne adds x*m11 + z*m31 first), and each
grouping rounds differently in the last bit, which can move a colour by one.
LightEmitter.cpp declares the vector functions, and takes `Vector3Call` for
the constructor from Vector3Call.h
([BOUNDINGBOXTREE.md](BOUNDINGBOXTREE.md#vector3call));
`config/game_build.json` links each declaration to its definition.

LightEmitter.cpp tags the helpers below `//! codegen`; adjacent helpers kept
for one reason share a tag.

- `LightingDot` and `LightingTransformPointAny` are `__forceinline`: LightAny
  expands both at every site, but its later sites fall outside VC6's
  per-function inline budget ([INLINE_BUDGET.md](compiler/INLINE_BUDGET.md))
  and would otherwise be calls.
- `LightingBinary32`: retail's facing values outlive the inline-asm fistp
  blocks that follow them, so VC6 kept them in memory: `fst [facing]`
  compares the register value with 0, and every colour multiply reads the
  binary32 copy. Without the asm blocks VC6 keeps the unrounded register
  value instead, which moves exact ties such as 63 * 1.0000000477 - 0.5 by
  one (0.6f/0.8f axis normals under 53-bit precision). The memcpy makes VC6
  store and reload the value as binary32.
- `LightingColorByte` truncates as retail's `fld; fmul 255.0f; call __ftol`.
  Retail has no out-of-line copy: the cast is expanded in the three workers,
  and the inline form brings all three closer (aligned 565 -> 584, 397 -> 406,
  526 -> 544 instructions).
- `LightingInvertRigid` and `LightingInvertRigidOne`: the parentheses are
  retail's groupings, decoded from each worker's fadd order. VC6 /O2 regroups
  an unparenthesised three-term sum by its own register heuristics
  (`0x0042a450`'s source order x, y, z compiles to (z + y) + x), and the
  workers do not all agree: LightAny and LightAmbientPlusOne translate with
  (x*m11 + z*m31) + y*m21 and (z*m32 + y*m22) + x*m12, LightOne with
  (z*m31 + y*m21) + x*m11 and (y*m22 + x*m12) + z*m32. Each grouping rounds
  differently in the last bit, and at the 24-bit precision Direct3D sets that
  can move a colour by one, so they are spelled out.
- `LightingTransformPointAny` and `LightingTransformPoint`: retail copies the
  point first, as for a by-value argument. LightAny sums the second column as
  (y*m22 + z*m32) + x*m12, the other two workers as (y*m22 + x*m12) + z*m32.
- `LightingNormalizedByScaleCall` and `LightingNormalizedByConstructor`:
  retail has both forms, the first scaling through `0x005015b0`, the second
  through Vector3's out-of-line constructor.

### LightManager::LightVertices

`0x0049e4a0`, exact (513/513, a calibration case; re-measured 2026-12-07).
Audited against retail for the linked game (2026-11-11): the
`storeVertexColors` flag, the buffer growth (free and alloc lines
0x13c/0x143, capacity cleared on failure), the worker dispatch (LightOne for
one light, LightAmbientPlusOne for two with an ambient one, else LightAny,
each called out of line) and the modulation loop (no alpha) agree.

Shape: retail stores the flag with a branch (if/else, not a select), calls
the workers thiscall on `this` with the five leading arguments, converts the
colour bytes as unsigned (dead high-dword zero store, fimul) and scales
red/256 before the byte multiply. Unparenthesised, VC6 multiplies the byte
first; the result is exact either way since 1/256 is a power of two. The
parentheses raised match_one 58 -> 60 aligned, though the linked difflib
score, then dominated by the old X87FloatToInt emulation, read 0.458 against
0.477 without. Ruled out: `/ 256.0f`, `0.00390625f` (the same code as
`* (1.0f / 256.0f)`); a separate colour pointer local (worse). Retail reads
the colour per channel, with the colour array as the loop's pointer, and
rounds each channel into its variable with the inline-asm fistp helper
before the next. The helper also gives the function its EBP frame and keeps
the three colour loads apart: strict 513/513 (298/516 with the former /QIfist
cast and a frame pragma). LightEmitter.cpp tags it `//! codegen`.

### LightManager::LightAny

`0x0049e6b0`, near miss: strict 382 of 2764 bytes at the full extent with its
jump table, 584 of 867 instructions aligned, candidate 2752 bytes
(re-measured 2026-12-07). LightEmitter.cpp tags it `//! nonmatching`. Its
forced inlines, groupings and inline colour cast are under
[Helpers](#helpers). Its frame is 0x104 bytes against retail's 0xe8
(`sub esp`, the linked build of 2026-12-07). Besides the frame:

- At both normalise sites the candidate passes FastInvSqrt's result to
  Vec3ScaleCall in the slot it pushed (`fstp [esp]`, ours +0x575 and
  +0x7a0, then `add esp, 0xc`). Retail stores it to `[ebp - 4]` and pushes
  it again (`add esp, 0x10`).
- Retail keeps a value on the x87 stack (+0x72, +0xcb).
- Retail adds with a load, an add and a store, where the candidate writes
  `add [eax + esi*4], ebx` (ours +0x83a, +0x86c).

Which of the candidate's locals take the frame's extra 0x1c bytes is not
established.

2026-12-19 (`tools/mutation_search.py`, accessor kind): LightingPackOpaque
written in place at its uses raises the census score 0.553 to 0.569 but
lowers strict 382 to 374; not kept. The other accessors are flat.

2026-12-20, the point light: retail copies Vector3Call's result into a
frame vector before the normalise (`mov ecx, [eax]; mov [ebp - 0x30], ecx`
...). Written as the positional case in the same function already is,
`Vector3 direction = Vector3Call(...); direction =
LightingNormalizedByScaleCall(direction);` gives that copy: census 0.553 ->
0.647, 584 -> 667 of 867 instructions aligned; strict 382 -> 331, as the
frame grows to 0x114 against retail's 0xe8 (candidate 2820 bytes). Taken.
A separate `toLight` local for the call's result scores lower (0.639).
Probe, not kept: naming the inverse length in LightingNormalizedByScaleCall
(`float scale = FastInvSqrt(lengthSquared); return Vec3ScaleCall(v,
scale);`, the Constructor sibling's form) gives the first site retail's
store and push of the scale (`fstp [ebp - 4]; mov r, [ebp - 4]; push r`)
and LightAny 0.653 with the form above, but it lowers LightOne
([below](#lightmanagerlightone)).

### LightManager::LightOne

`0x0049f1c0`, near miss: strict 53 of 1808 bytes (code and a 6-entry jump
table), 406 of 590 instructions aligned (re-measured 2026-12-07). The
candidate is 1624 bytes, 184 short of retail (554 instructions against
581), a structural gap:

- Retail's frame is 0xb4 against the candidate's 0x98.
- Retail builds the rigid inverse inside its matrix copy, with more memory
  temporaries: it swaps m01/m10, m02/m20 and m12/m21 (+0x79..+0x9a) and
  writes the negated translation into row 3 (+0xed..+0xf8). The candidate
  parks m12 in the dead `[ebp + 8]` home and keeps the rest on the x87
  stack (6 fxch).
- At both normalise sites the candidate passes FastInvSqrt's result in its
  pushed slot (ours +0x1b1, +0x39b), where retail stores it and pushes it
  again.

LightEmitter.cpp tags it `//! nonmatching`. A retail quirk: a directional
light writes back-facing vertices with negative terms, unclamped.

2026-12-19 (`tools/mutation_search.py`, accessor kind): LightingPackOpaque
in place gives census 0.477 to 0.486 but strict 53 to 49; not kept.

2026-12-20: the named `scale` in LightingNormalizedByScaleCall (probe, see
[LightAny](#lightmanagerlightany)) makes both normalise sites store and push
the scale as retail does (ours +0x1b4/+0x1b7, +0x3a2/+0x3a5) and raises 406
-> 413 of 590 instructions aligned, but census falls 0.477 -> 0.472
(shift-normalised 0.413 -> 0.412) as the slot homes and ebp offsets move,
strict 53 unchanged; not kept, since the helper is shared. With the named
scale, the point site in LightAny's copy-then-normalise form or with a
separate `toLight` local gives 409 and 414 aligned against 413. The frame (0x98 against 0xb4) and the rigid
inverse kept on the x87 stack stay.

### LightManager::LightAmbientPlusOne

`0x0049f8d0`, near miss: strict 244 of 2235 bytes, 544 of 697 instructions
aligned, candidate 2232 bytes (re-measured 2026-12-07). LightEmitter.cpp tags
it `//! nonmatching`. Each light type has its own vertex loop, as in retail,
and `LightingOverAmbient` is `__forceinline` because retail expands it in
each of the three loops (tagged `//! codegen`). A retail quirk: without an
ambient light `other` and the colours stay unset, and retail reads an
unrelated stack value as the index; the caller rules that out. In the
directional case retail inlines the negation and the rotation, grouping the
components as (x*m11 + z*m31) + y*m21, (z*m32 + y*m22) + x*m12 and
(z*m33 + y*m23) + x*m13.

What differs:

- The directional rotation multiplies the negated light direction by the
  inverse's words in the load form in the candidate (`fld [frame];
  fmul st(N)`, ours +0xf4..+0x135, with two more `fstp st(0)`), where
  retail takes the dup form (`fld st(N); fmul [frame]`, +0xfe..+0x13f).
  A candidate cause, not confirmed: the named x/y/z locals and the inverse
  written through the LightingInvertRigid reference
  ([PATTERN_CORPUS.md](compiler/PATTERN_CORPUS.md) section 6, rules 3, 4
  and 6).
- Retail stores one more inverted-translation component before the
  light-type switch (`fstp [ebp - 0x3c]`, +0xac). The candidate keeps it on
  the x87 stack, so it adds from the stack (ours +0x3d6, +0x655) and pops
  one more value per case.
- The frame is 0xa8 against retail's 0xac: 4 bytes, the size of that
  store's slot (inferred, not traced slot by slot).

2026-12-20: its point site written as LightAny's now is (`Vector3
toLight = Vector3(...); toLight = LightingNormalizedByConstructor(toLight);`)
gives 544 -> 551 of 697 aligned but strict 244 -> 231 and 2279 bytes
against 2232 (retail 2235); through Vector3Call 536 aligned. Not kept. The
named `scale` of the ScaleCall helper ([Helpers](#helpers)) does not
reach this worker, which normalises through the constructor helper.

## MSZoneInterface.cpp functions

### The lobby queries

GetLobbyPreset `0x004aa360` and GetLobbyRank `0x004aa4e0`, exact (384/384
and 393/393, re-measured 2026-12-07). Their
response checks are separate `if (...) goto failed;` tests with the shared
free/return 0 block under the last test: that places the failure block right
after the last test, falling through from it as in retail. One `||`
condition sinks the block to the end
([OPERAND_ORDER.md](compiler/OPERAND_ORDER.md)). MSZoneInterface.cpp tags
both `//! codegen`. The lobby names they send and test (`DPLMSG_STANDARD`,
`DPLSYS_GETPROPERTY`, `DPLSYS_GETPROPERTYRESPONSE`) come from
`src/sdk/SdkCompat.h`.

### The TrackGame instance

`g_TrackGameInstance` (`0x006851a0`) and `LpGame`, the pointer to it at
`0x0056e26c` ([MSZONEINTERFACE.md](MSZONEINTERFACE.md); why the pointer is
defined here is in the MSZoneInterface.cpp bullet above). The dynamic
initializer `0x004aa7b0..0x004aa7e9` follows the file's functions, so both
are defined after them (tagged `//! codegen`).

## EcoSystem light lookup connection

`EcoSystem::LightingChanged` uses the existing source-defined
`LightManager::FindLightOfType` at `0x4a0190` (52 bytes). Its three calls request
light types 6, 4 and 2. The existing EcoSystem declaration now returns
`LightEmitter*`, and LightingChanged now reads the result as LightEmitter
(`ambientRGBA`, `lightDirection`) through `LightEmitter.h`; the former
`EcoLightEmitterView` prefix view and EcoSystem.h's partial `LightManager` are retired.

The single decorated-name correction is
`?FindLightOfType@LightManager@@QAEPAVEcoLightEmitterView@@H@Z` to
`?FindLightOfType@LightManager@@QAEPAVLightEmitter@@H@Z`. Both production and
aggregate bindings use the canonical name. There is no new provider, storage,
calibration target or candidate admission. This connects an existing complete
strict implementation; it does not assert that the two class declarations are
interchangeable complete types or recover their original translation units.

### Receiver and returned-pointer evidence

The Quarry loader allocates 0x11c bytes at `0x4deee0`/`0x4deee5`, passes the
allocation in ECX to the manager constructor at `0x4def05`, and stores the
returned pointer in the event's +0x7c field at `0x4def11`. At `0x4df963` and
`0x4df966` that field supplies the fourth argument to `EcoSystem::Create`.
The complete strict 859-byte Create body stores it at EcoSystem +0x4c.
These selected Quarry instructions establish the producer chain; the large
Quarry loader is not newly classified as a complete strict body.

The manager's raw primary table `0x555144` points to COL `0x55d6e0`, with
object offset zero and literal type name `.?AVLightManager@@`. Its complete
78-byte constructor writes that primary vptr and returns the same receiver.
The unchanged 300-byte LightingChanged body calls the lookup at `0x45a9ab`,
`0x45a9ea` and `0x45a9f8`, using that manager pointer.

The strict 1,040-byte `Scene::Load` body constructs a LightEmitter, stores its
returned primary pointer in the scene's array, reloads it and passes it to
`LightManager::AddLight` at `0x4efe72`. The emitter's primary table `0x5550cc`
points to COL `0x55d690`, offset zero and literal `.?AVLightEmitter@@`.
Its complete 227-byte constructor and 348-byte Create method are strict.
The 23-byte AddLight body stores the supplied pointer in manager +0x30,
indexed by count +0x2c, sets the light's owner at +0xa4, then increments the
count. The 52-byte lookup compares each stored light's type at +0x2c and
returns the stored pointer unchanged in EAX, or zero; it ends in RET 4.

LightingChanged reads only the returned ambient fields +0x54/+0x58/+0x5c
and direction fields +0x70/+0x78. Separate compilations of the genuine headers
check this prefix against LightEmitter. They also check EcoSystem's manager
field at +0x4c. The byte proof of the retype is name-only for EcoSystem.cpp.

### Preservation

The retained regression checks 75 complete strict comparisons, all three
lookup calls and 13 complete canonical/aggregate objects. The published-base
same-path comparison preserves 1,196 nondebug sections and 6,093 relocations
under only the one method-name mapping. Payload bytes, section flags, addends
and relocation destinations are preserved, including partial bodies; the
private comparison excludes no filenames. Portable retained object pins
normalize only their explicitly enumerated source filenames and the exact
`src/krusty2/ContainerList.h` filename. The latter repairs a private-to-
checkout path difference in the SceneManager pin: all thirteen old private
pins were reproduced first, then all complete object rows agreed across the
two roots under that one additional filename spelling. No code, arbitrary
string, relocation target or region is discarded.

The objects include the direct EcoSystem.h source consumer EcoSystem.cpp
(EcoSystemNearMisses.cpp and VegetationCollisionObject.cpp, separate consumers
when this was written, have since been folded into it), plus
ten related light, scene, rendering and Quarry sources. A common declaration
header extraction was tested and rejected because it changed the complete
strict Scene::ReadLight body. This change keeps the existing declaration
boundaries and corrects only the evidenced method return type.

The four older whole-object fixtures for FilePrintf, clipper globals, Eco
QuadTree and vegetation each had their published canonical EcoSystem pin
independently reproduced before applying this one name mapping. Only that
132-section/720-relocation record and its explanatory note change. The sample
records and other objects retain their previous pins. No partial score or
function extent is relaxed.

### Native validation

The fixture executes the actual source lookup and AddLight bodies extracted
unchanged from LightEmitter.cpp. Both extracted bodies are checked against
their complete canonical COFF bodies and retail extents, with no imported
helpers or relocations. The reference executes the hash-pinned retail bodies
without patches. The fixture compiles against the actual LightEmitter header;
its separate Eco layout probe avoids combining the existing distinct class
views in one translation unit.

There are 4,480 scenarios: 1,024 lookup cases, 3,200 append cases and 256
boundary cases. Lookup covers signed extreme/negative/zero counts, first,
middle, last and absent matches. Appends cover indices 0 through 49 and four
pointer arrangements, including owner writes aliasing the count or the append
slot. An independent byte-level oracle follows the ordered writes and reloads
the count after the owner write. Reference and source are each compared with
that oracle, including the complete 16 KiB observable prepared memory.

The boundary cases include null receivers, inaccessible type/slot addresses,
zero counts that skip invalid slots, first matches that skip later invalid
pointers, first-write faults, owner-write faults after a successful append,
and final count-write faults after both earlier writes. All 192 access
violations have independently modeled access kind, address and partial stores.
The fault accesses are aligned DWORD operations; split-access fault behavior
is not claimed. Non-fault cases must complete and match the independent result.

The objects are prepared raw storage, not constructed game lifetimes. These
finite method-level cases do not execute complete LightingChanged, scene
loading, shading or a game session. Floating-point prefix fields are opaque
storage here; the tested methods perform pointer/integer operations. No
platform-portable meaning is assigned to invalid pointer arithmetic.

Reproduce with authentic VC6 SP3 and the verified retail image:

```powershell
$env:VC6_ROOT=(Resolve-Path work/vc6sp3-disc).Path
$env:MCM2_EXE=(Resolve-Path work/game/mcm2.exe).Path
$env:PYTHONPATH='.;tests'
python -m unittest test_ecosystem_connections -v
```

### Source-build verification

The actual-checkout focused tests pass after reproducing all old portable pins
and explicitly normalizing the observed ContainerList.h filename. The same-path
13-object proof preserves all 1,196 sections and 6,093 relocations under only
the lookup name; it excludes no filenames.

Real build `build-jwoie6g6` compiles all 266 translation units and removes
exactly the obsolete lookup import: **209 -> 208**, with no new unresolved
names. All 266 prior production objects retain 10,715 nondebug sections and
45,819 relocations under that one name, without filename exclusions. Source,
header, configuration, compiler-profile and per-source flag hashes are checked.
Every old calibration and physics row retains its full extent and resolved
matching-position count.

The method fixtures do not establish startup, integrated menus or racing.

## Palette lookup-table getter connections

Pixtrans now calls the existing `ColorMapper::GetIndexFrom555` and
`ColorMapper::GetIndexFrom565` providers through the verified primary pointer.
The palette parameters are now `ColorMapper*` themselves (the former
`TextureColorMapperView` prefix view is retired; see the last section). No
wrapper, alias, duplicate provider, storage or compiler flag was added.

| Existing provider | Retail extent | Result |
| --- | --- | --- |
| `ColorMapper::GetIndexFrom555` | `0x004de280`, 7 bytes | Receiver + `0x710` |
| `ColorMapper::GetIndexFrom565` | `0x004de290`, 7 bytes | Receiver + `0x8710` |

Both complete functions in `Quantize.cpp` are strict VC6 matches. Their shared
accessor shape is insufficient evidence of receiver identity by itself.

### Receiver and argument evidence

The raw `ColorMapper` primary vtable `0x557658` points to COL `0x55eaf0`, with
object offset zero and literal type name `.?AVColorMapper@@`. `Palette8` has
primary vtable `0x555aa4`, COL `0x55ded0`, offset zero and its own literal type
name. Their base metadata places `BaseObject` at zero; the actual allocation
and propagation chain establishes which pointer reaches these calls:

* Strict `ColorMapper::LoadShared` (`0x4dddd0`, 201 bytes) allocates `0x18b10`
  bytes and calls the strict 689-byte constructor at `0x4ddf40`. The constructor
  writes the primary vptr `0x557658`.
* Strict `Palette8` construction (`0x4b6c00`, 630 bytes) stores the unchanged
  result of `LoadShared` at receiver `+0x708`.
* Strict `TerrainLoadTexture` (`0x50a590`, 1,442 bytes) loads that same field
  into its local pointer and passes it as argument eight to texture virtual
  slots four and five. The receiver and palette pointer receive no adjustment.
* The primary `PCTextureMap` table routes those slots to `CreateSurface` and
  `LoadSurface`. Retail `CreateSurface` stores argument eight at receiver
  `+0x2c`; its admitted implementation remains reviewed nonexact. This raw
  store observation is separate from the strict claims.
* Strict `PCTextureMap::LoadSurface` (`0x4c6080`, 2,129 bytes) forwards the
  incoming palette as argument ten to `ConvertPixels`. Its pending
  `PixelFormatBytesPerPixel` cdecl argument explains the stack offset and
  52-byte cleanup; it is not another palette field or a base adjustment.
* Strict `ConvertPixels` (`0x4d1d20`, 1,964 bytes) forwards that argument as
  argument eight to each indexed converter. The converter loads it directly
  into ECX before calling the getter.

The retained test checks these raw instructions, complete strict bodies,
primary COL/type bytes and the actual header layouts. `ColorMapper` has the
full `0x18b10` allocation, including both lookup tables. The chain above is
the only producer of the palette argument found, so the converters, the
`PCTextureMap` loaders, `TextureMap+0x2c` and `Cube`'s texture loaders now take
`ColorMapper*` directly.

### Complete caller preservation

| Caller | Retail getter calls |
| --- | --- |
| `Convert24To8`, `0x4d0aa0` / 232 bytes | `0x4d0afa`, 555 |
| `Convert565To8`, `0x4d0b90` / 171 bytes | `0x4d0be4`, 565 |
| `Convert555To8`, `0x4d0c40` / 242 bytes | `0x4d0cac`, `0x4d0ce1`, 555 |
| Sample `Halve8`, `0x4cee30` | `0x4cee54`, 555 |
| Sample `DitherConvert`, `0x4cf2a0` | `0x4cf2c2`, 555 |

The three canonical callers remain complete strict matches. The sample
receivers come from their unchanged seventh and eleventh arguments. All four
sample function bodies remain nonexact and unadmitted; their complete emitted
extents, contents and relocation destinations are protected by the whole-object
pin rather than selected matching windows.

Before and after compilation at the same private source paths preserves all
**56 nondebug sections and 153 relocations** across the canonical and sample
objects under exactly two external-name substitutions:

```
?GetIndexFrom555@TextureColorMapperView@@QAEPAEXZ
    -> ?GetIndexFrom555@ColorMapper@@QAEPAEXZ
?GetIndexFrom565@TextureColorMapperView@@QAEPAEXZ
    -> ?GetIndexFrom565@ColorMapper@@QAEPAEXZ
```

That proof has no filename exclusions. The retained portable pins normalize
only the two enumerated source filename literals and their relocation names,
so the same proof runs in another checkout. All other bytes, section flags,
external names and defined relocation section/offset destinations remain exact.
The include is confined to the two implementation files, after `TextureMap.h`.

The isolated real build compiles **254/254** translation units and reduces
unresolved names **243 to 241**, removing only the two obsolete getter names.
All 254 prior game objects preserve **10,671 sections and 45,720 relocations**
under those substitutions, with no filename exclusions.

### Native validation

`tests/test_terrain_connections.py` passes **104 strict checks**, both
whole-object pins, all six call sites and **8,139 native cases**, including
**22 access-fault comparisons**.

The test extracts the unchanged text of the actual two getters and scalar
`Convert24To8` / `Convert565To8` functions into a temporary native TU. Every
complete body is independently strict and identical in bytes and named
relocations to its actual canonical TU. The extracted object has no storage or
dynamic initializer. Its only unresolved game dependency, `DitherConvert`, is
an explicit test-only fail-fast boundary; every exercised call uses dither zero.
No missing converter is replaced with a successful stub.

Native execution compares these source bodies with the corresponding complete
functions and getters in a hash-pinned private retail mapping. The reference
instructions and call destinations are not patched. The matrix contains:

* 13 getter checks: both table offsets at six raw receiver bit patterns,
  including null and address wrap, plus prepared-storage pointer checks.
* 8,064 scalar cases: eight deterministic byte seeds, both formats, seven
  widths, four heights, three positive/zero/negative stride choices and six
  output placements. Placements include source overlap in both directions and
  writable lookup-table overlap. An independent sequential byte/index oracle
  checks the whole prepared arena, return value and absence of exceptions.
* 60 guard cases: ten invalid or partially accessible source, destination and
  table placements for each format, with positive size, zero width and zero
  height. Source/reference outcomes compare the access kind/address and all
  accessible memory, including writes before a fault.
* Two additional fault oracles: exactly one output byte is written before the
  next byte reaches a guard page, and simultaneous invalid operands fault on
  the source read first.

The independent oracle uses byte arithmetic, not a call to either tested
converter. The complete source arena and guard-page prefix are compared, so
unexpected input/table writes are visible. Only access violations are caught;
ordinary cases must complete and return one. These functions use integer
operations, not floating-point conversion or rounding helpers.

Raw getter bit patterns test the observed VC6 ABI and wrapping address
calculation; they do not establish legal C++ object lifetimes. Native storage is
prepared directly without constructors. The finite matrix does not exercise
resource loading, real texture backends, dither behavior, arbitrary malformed
sizes or full startup/racing. `Convert555To8Fast` remains a genuine missing
dependency; neither that path nor the partial halver/ditherer is presented as a
working native implementation by this regression.

```powershell
$env:PYTHONPATH='.;tests'
$env:VC6_ROOT=(Resolve-Path work/vc6sp3-disc).Path
$env:MCM2_EXE=(Resolve-Path work/game/mcm2.exe).Path
python -m unittest test_terrain_connections -v
```

### View retirement

The `TextureColorMapperView` prefix view (TextureMap.h) and its bring-up
`GetColors` definition (src/bringup/Group2_TexturePalette.cpp) are retired:
`ColorMapper::GetColors` in Quantize.cpp is the one body at `0x004de270`.
Mangled names change from `PAUTextureColorMapperView@@` to
`PAVColorMapper@@`; the proof compiles every unit whose include closure reached
the view before and after and finds no code change besides the mapped names.
