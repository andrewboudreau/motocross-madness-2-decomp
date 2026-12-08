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
  reconstructed helper `FloatToIntFistp` ([INLINE_ASM_FLOATTOINT.md](INLINE_ASM_FLOATTOINT.md));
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
  `g_TrackGame` is placed here because `0x0056e26c` follows this
  file's strings in .data (strong inference). `SendDebugMessage` is
  declared variadic (retail calls `_vsnprintf`). 16 cases, including
  the lobby queries `0x004aa360` and `0x004aa4e0`
  ([The lobby queries](#the-lobby-queries)). The per-file vectors are
  `0x00685170`, `0x00685180`, `0x00685190` and `0x00685160`, initialised by
  `0x004aa010..0x004aa14b`. The soultree physics inlines inside this TU
  (`0x004aa150..0x004aa340`) are registered in `SoultreePhysicsMethods.cpp`;
  one of them reads this file's y axis
  ([UNIT_LAYOUT.md](UNIT_LAYOUT.md)). MSZoneInterface.cpp's `//!` tags point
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
[ORIGINAL_UNITS.md](ORIGINAL_UNITS.md) holds the evidence that places them
in this unit. The emulator case `tools/emu_cases/grid_light_vertices.py`
drives LightVertices and the workers against retail and is clean for each.

Rounding: retail rounds light terms with its inline-asm fistp helper
(current rounding mode, round-to-nearest-even) and converts the light colours
with `_ftol` (truncation); the `- 0.5f` sites are retail's own. All four
functions call the helper (FloatToIntFistp.h,
[INLINE_ASM_FLOATTOINT.md](INLINE_ASM_FLOATTOINT.md)), which also gives them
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
([VECTOR_CONSTRUCTORS.md](VECTOR_CONSTRUCTORS.md#vector3call));
`config/game_build.json` links each declaration to its definition.

LightEmitter.cpp tags the helpers below `//! codegen`; adjacent helpers kept
for one reason share a tag.

- `LightingDot` and `LightingTransformPointAny` are `__forceinline`: LightAny
  expands both at every site, but its later sites fall outside VC6's
  per-function inline budget ([VC6_INLINE_BUDGET.md](VC6_INLINE_BUDGET.md))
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
  ([VC6_PATTERN_CORPUS.md](VC6_PATTERN_CORPUS.md) section 6, rules 3, 4
  and 6).
- Retail stores one more inverted-translation component before the
  light-type switch (`fstp [ebp - 0x3c]`, +0xac). The candidate keeps it on
  the x87 stack, so it adds from the stack (ours +0x3d6, +0x655) and pops
  one more value per case.
- The frame is 0xa8 against retail's 0xac: 4 bytes, the size of that
  store's slot (inferred, not traced slot by slot).

## MSZoneInterface.cpp functions

### The lobby queries

GetLobbyPreset `0x004aa360` and GetLobbyRank `0x004aa4e0`, exact (384/384
and 393/393, re-measured 2026-12-07). Their
response checks are separate `if (...) goto failed;` tests with the shared
free/return 0 block under the last test: that places the failure block right
after the last test, falling through from it as in retail. One `||`
condition sinks the block to the end
([VC6_OPERAND_ORDER.md](VC6_OPERAND_ORDER.md)). MSZoneInterface.cpp tags
both `//! codegen`. The lobby names they send and test (`DPLMSG_STANDARD`,
`DPLSYS_GETPROPERTY`, `DPLSYS_GETPROPERTYRESPONSE`) come from
`src/sdk/SdkCompat.h`.

### The TrackGame instance

`g_TrackGameInstance` (`0x006851a0`) and `g_TrackGame`, the pointer to it at
`0x0056e26c` ([TRACKGAME_GLOBAL.md](TRACKGAME_GLOBAL.md); why the pointer is
defined here is in the MSZoneInterface.cpp bullet above). The dynamic
initializer `0x004aa7b0..0x004aa7e9` follows the file's functions, so both
are defined after them (tagged `//! codegen`).
