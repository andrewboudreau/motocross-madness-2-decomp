# EcoSystem

Source: `D:\aardvark\VC\krusty2\EcoSystem.cpp` (literal `0x0056a130`; 35
`.text` xrefs `0x00455ee6..0x0045c509` and nine in the unit's EH funclets
`0x0054a880..0x0054aa32`). Canonical reconstruction:
`src/krusty2/EcoSystem.h` / `Vegetation.h` / `EcoSystem.cpp` /
`EcoSystem.bindings.json`. The near misses sit in the unit in retail order,
each tagged `//! nonmatching` (`0x004570a0`
`Vegetation::GetCollisionObject` included). Names are provisional unless a
literal names them (the .est keys: `NumberOfLOD`, `MeanHeight`, ... ).

## Extent

`0x00455da0..0x0045c823` (strong inference). It opens with the `$E`
pairs of its two `PeakHold(5000)` statics (`.CRT$XCU` 103/104,
`0x0059aef0` and `0x0059aec8`; the vector set 99-102 sits mid-file at
`0x00459830..0x00459b3b`, as in bikerace.cpp), and its last function is the
xor reader `0x0045c7b0`; EventManager.cpp's constructor follows at
`0x0045c830`. The unit's `.bss` is `0x0059ae90..0x0059af18` (the four
vectors, the EcoSystem instance pointer `0x0059aebc`, the two peak holds,
timings, counters, the view matrix pointer and the detail-band pointer);
`0x0059af18` on belongs to EventManager. Its `.data` statics are
`0x0056a128` (-1) and `0x0056a12c` (1, the drawing switch slot 23 toggles),
right before the string literals, and the two detail-band tables
`0x0056a600` (1555) / `0x0056a740` (4444).

Linear function-start lists show 52 starts in the extent; three are not
functions: `0x004584d0` is inside the "CollisionObject%i" reader
`0x00458360..0x004587ac` (1101 bytes), `0x00458ae0` inside the .esb writer
`0x004587b0..0x00458d99` (1513 bytes), and `0x0045b136` falls in the middle
of an instruction of slot 14, which is one 3967-byte function
`0x0045b060..0x0045bfdf` (the billboard pass is not a separate routine).
That leaves 49 functions.

## Classes

- `EcoSystem : GameObject (+0), GroundFogableObject (+0x2c)` (RTTI, vtable
  `0x00552508`, overrides 0/12/14/23); 0x5c4 bytes (QuarryStuntEvent
  `0x004df908` allocates it and calls `0x00457250` then the creator
  `0x004594d0`). Layout from the constructor and the loaders: method (+0x30),
  object count (+0x34), the `Vegetation` array (+0x38), two draw lists
  (+0x3c billboards, +0x40 geometry; counts +0x5a0/+0x5a4, capacities
  +0x5b0/+0x5b4), terrain / texture manager / lights (+0x44..+0x4c), the
  billboard vertex and index buffers (+0x50/+0x54, 120 billboards of six
  vertices), 256 definition pointers (+0x58), NorthAngle (+0x458),
  PlacementBmp / ProbabilityTga names (+0x45c/+0x4dc), light colours and
  direction (+0x564..+0x584), the .esb stream (+0x590, owned unless +0x594),
  the Vegetation type id (+0x599), the AgeManager (+0x59c), the coordinate
  scale and its inverse (+0x5a8/+0x5ac), depth scales (+0x5b8/+0x5bc) and the
  detail level (+0x5c0).
- `Vegetation : QuadTreeObject` (RTTI, vtable `0x005524f8`), 0x1c bytes
  (`0x00459656` allocates count * 0x1c): three 16-bit coordinates (+0x0c, in
  +0x5a8 units), definition index (+0x12), fade (+0x13), height / radius
  parameters (+0x14/+0x15), the billboard bit (+0x16, a bitfield: the stores
  compile to VC6's xor/and/xor sequence) and the geometry block (+0x18).
- The definition (`VegetationDefinition`, no RTTI): 0x210 bytes
  (`operator new` at `0x00457771` and `0x0045908b`), constructor
  `0x00455de0`: name / BillboardName / ProbabilityTga (0x80 each), the
  height and radius triples, the Auto-method statistics, the billboard
  texture rectangle, model scales, NumberOfLOD (at most 1; the per-LOD arrays
  have one entry), key colour, two textures, model vertices / indices /
  counts, UsePlanarLighting, BlendLODs, PercentBias and the collision
  definitions (0x24 bytes each) with their CollisionObjects.
- Detail levels (`EcoDetailLevel`, 0x20 bytes, ten per table): the
  3D and fade distances, model flags, billboard range and limit, and three
  render-state switches (`stageLighting`, `gouraudShading` for
  D3DRENDERSTATE_SHADEMODE and `texturePerspective` for
  D3DRENDERSTATE_TEXTUREPERSPECTIVE).

## Exact (45 calibration cases)

Small: the two peak-hold `$E` pairs and the four vector `$E` pairs; the
definition constructor / destructor and its four parameter helpers
(`0x00455f50` random byte, `0x00455f60` random parameter for a height,
`0x00455f90` / `0x00455ff0` height / radius for a parameter byte); the
Vegetation constructor, slot 0 (view depth as a 16-bit sort key), slot 1
(QuadTree cell code from the radius), the quantised placement
`0x004567a0` and the world-position placement `0x004567e0`, the AgeManager eviction callback `0x00456850`, the
collision-count and radius getters `0x00457080` / `0x00457230`; the
EcoSystem constructor, destructor and deleting destructor, the detail-level
setter `0x004594c0`, the geometry draw `0x00457000`, slot 23, the
PlacementBmp placement `0x00459b40` and the two xor stream helpers
`0x0045c6a0` / `0x0045c7b0` (the .esb's fwrite / fread through a running
one-byte key).

Medium and large: the definition load `0x00456050` (1522 bytes: the
billboard texture, the `.slt` model's LOD vertex / face sections through a
parameter block, the x / y extents into the height and radius scales); the
geometry build `0x00456a10` (1512 bytes: the
AgeManager-registered vertex block, rotation from the camera's horizontal
direction, the planar and model-normal lighting paths); the lighting update
`0x0045a9a0`; slot 12 `0x0045aad0`
(the classification pass: AgeManager trim, view matrix publication, the
sorted QuadTree query, the fade helper, the frustum test and the two draw
lists with their 100/20-entry growth); the render-state setter
`0x0045ade0`; the "CollisionObject%i" reader `0x00458360` (1101 bytes);
the .esb writer `0x004587b0` (1513 bytes); the .esb reader
`0x00458f70` (1351 bytes); the creator `0x004594d0` (859 bytes: table
selection, scale from the QuadTree extents, load, textures, collisions,
object array, buffers, placement by method, .esb write); the .esb
placement `0x004598d0`; the texture
preload `0x0045c040` (1619 bytes: the `.est` to `.esb` probe, the archive
entry or a new owned stream, the 256-entry index skim, the per-name
billboard and `.slt` texture loads with the "KeyColorTrees" format).

The source forms that mattered are under [Functions](#functions).

## Near misses

Scores are matching / compared bytes with every relocation bound (the
unit's bindings file; `$ehhandler` keys for the EH prologues). All seven are
compiled inside `EcoSystem.cpp`, so the game build links the same bodies
these scores describe. Each entry under [Functions](#functions) holds the
diagnosis and the forms tried.

| VA | Function | Score | What differs |
|---|---|---|---|
| `0x00456890` | [`Vegetation::TestDistance`](#vegetationtestdistance), fade / distance band | 356/369 | retail schedules the camera pointer load and the z store before the first `fmul` |
| `0x004570a0` | [`Vegetation::GetCollisionObject`](#vegetationgetcollisionobject), collision object placement | 103/386 | retail keeps the definition-table entry in `edi`; the shape stores' registers follow |
| `0x00457480` | [`EcoSystem::ReadEst`](#ecosystemreadest), .est reader (2629 bytes) | 561/2629 | VC6 keeps the constant 1 of `method = 1` and `i = 1` in `edi` |
| `0x00457ed0` | [`EcoSystem::BuildCollisionObjects`](#ecosystembuildcollisionobjects), collision objects (1150 bytes) | 1105/1153 | retail loads the cylinder height before the cosine |
| `0x00458da0` | [`EcoSystem::WriteListing`](#ecosystemwritelisting), .txt listing | 457/461 | four SIB operands `[esi + eax]` for retail's `[eax + esi]` |
| `0x00459ce0` | [`EcoSystem::GenerateObjects`](#ecosystemgenerateobjects), Auto-method generator (3257 bytes) | 524/3257 | the scalar frame slots, the repeated `if (mode)` test, the cluster loop rotation, the random placement's product order, 1 and 0 in edi/ebp |
| `0x0045b060` | [`EcoSystem::Render3D`](#ecosystemrender3d), slot 14, the draw (3967 bytes) | 3728/3967 | the frame slots, the first loop guard, x87 scheduling in the lit-face block |

With the three large functions decoded there are no unattempted functions
left in the unit. Compiled behind 0..63 prepended typedefs, all seven have
the same code at every count, so their differences are not a
declaration-count effect (docs/compiler/OPERAND_ORDER.md section 2).

## Functions

In retail order. The forms tried of the near misses come from the list kept
with them while they lived in a separate sample (Git history has the file)
and from later rounds.

### Helpers

The file-local inline helpers are there for the code they give; which header
retail's came from is not known. EcoSystem.cpp tags each `//! codegen`. Those
that serve one function link its entry: VectorX, VectorY and VectorZ
([Place](#vegetationplace)); EcoSetIdentity, EcoComponentZ and EcoSum
([BuildCollisionObjects](#ecosystembuildcollisionobjects)); EcoRandomUnit,
SampleEcoProbabilityTga and EcoTgaIsSet
([GenerateObjects](#ecosystemgenerateobjects)); EcoNormalizeXZ, EcoMinOne
and EcoLitColor, EcoScaleXZ, EcoLean and EcoLightIntensity
([Render3D](#ecosystemrender3d)).

- `EcoSquareMagnitude`: the squared length as `z*z + (x*x + y*y)`, the only
  grouping VC6 compiles to retail's load sequence. SetBillboard's 3D length
  and LightingChanged's light direction use it.

### VegetationDefinition::LoadModel

`0x00456050`, exact (1522 bytes). The path buffer must not shadow the `name`
member (the shadowing local was the 163/1513 near miss); the extremes are
initialised in the order maxX, minX, maxY, minY; every vertex field is
addressed as `modelVertices[lod][i].field` (retail re-reads the LOD pointer
per access); and the three face ints are declared at the LOD-loop scope, not
inside the face loop. At face-loop scope VC6 hoists the three 16-bit loads
above the first `*index++` store; at LOD-loop scope it keeps retail's load /
store / load / add order (the address-taken ints then outlive the stores, so
the stores are treated as possible aliases). The manifest's 1513 bytes stop
before the `add esp; ret 8` epilogue; the function is 1522 bytes.

### Vegetation::Place

`0x004567e0`, exact. It loads each position component before the scale
(`fld [position]; fmul [scale]`) only when the components are read through
by-value accessors (`VectorX(*position)`); with `position->x` VC6 loads the
scale first in either written order. EcoSystem.cpp tags the three accessors
`//! codegen`. KrustyBikeCamera and BikeCamera slot 34 need the same accessor
for one dot-product term
([FOLLOW_CAMERA](FOLLOW_CAMERA.md#vectorx-bikecameradot-and-krustycameradot)).

### Vegetation::TestDistance

`0x00456890`, near miss: 356 of 369 bytes (13 differ). EcoSystem.cpp tags it
`//! nonmatching`. Retail schedules the camera pointer load and the z store
before the first `fmul`: its `fmul [eax+0x5a8]` comes after the camera-chain
loads and the z spill.

The block is scheduling-invariant. Eighteen data-flow-equivalent spellings
(locals before or after the camera load, no camera local, the view in a
local, one declaration per statement, a position reference, the products
computed before the camera, `-=`, int locals and casts, a `Vector3`
position, z first, a delta vector) give the same bytes, and every statement
reordering scores lower; all 40 valid orders of the definition, camera, dx,
dz and `*billboard = 0` statements, a render-target local, `-(q * u) + eye`
and `this->` reads stay at 356 or below. Helper boundaries do not move it
either: inline and static accessors for the eye and the scaled coordinate,
pointer, reference and by-value helpers, a struct copy and the difference as
a `Vector3` all give the identical 356 or less, and `/G6` scores 267. Both
products' operand orders, a `(float)` cast and `-(product) + camera`
differences (36 forms), redundant parentheses on the differences, the
products and the detail-band casts (225 combinations) and 1..33 prepended
typedefs give 356 as well. Block-length ruler (2026-11-28): 1..16 dead
`g_probe[i] = i;` stores after the definition load all make it worse (14
differing instructions after normalisation against 2), so retail's block is
not longer there. No form tried on 2026-11-28 moved it. 2026-12-19: the
scale as a named local gives 16, and each of the five products bracketed
alone gives 356.

2026-12-20: a typedef-prefix scan (k = 0..63 typedefs ahead of the unit,
`tools/sweep_variants.py`, 64 compiles) is flat at 356/369;
`tools/register_web.py` every register on its own partner. Stays R.

### Vegetation::SetBillboard

`0x00456a10`, exact (1512 bytes). It computes the minimum and maximum x of
the vertices it builds and never uses them, as retail does; EcoSystem.cpp
tags it `//! retail-quirk`. Its shapes:

- The light colour and ambient are six float locals: two `Vector3`s are
  placed as aggregates at the top of the frame, while retail interleaves
  their components with the other scalar slots.
- The planar length is `x*x` then `+= z*z`; the quantized x goes through a
  float local (that is what orders the zero register before the global
  reload); the 3D length is `EcoSquareMagnitude` and the light dot product
  sums as `z + (x + y)`.
- The output vertex is indexed off the `geometryBlock` member (the `VERTEX`
  macro), re-read before every store as in retail, because the void* member
  aliases the stores. A walking `EcoLitVertex*` local compiles a different
  loop with a 0x4c frame.
- The planar branch sets `unlit = 0` explicitly, which gives retail's branch
  bodies.

### Vegetation::GetCollisionObject

`0x004570a0`, near miss: 103 of 386 bytes, 384 compiled. EcoSystem.cpp tags
it `//! nonmatching`. Retail loads the definition-table entry into `edi`
(again after the object lookup, `mov edi, [eax + ecx*4 + 0x58]`) and keeps
it across the position conversions, and picks other registers for the three
shape store blocks; VC6 merges the two lookups in every spelling tried.
Writing the shape stores through per-statement casts of `object->shape`
(`ECO_SPHERE->...`) reproduces retail's re-read of the shape pointer for
every store, and the hull copy stores y before x.
[ECOSYSTEM.md](#vegetation-collision-object-placement) has the
extraction, the SetTransform repair and the forms tried since 2026-11-29
([Forms tried](#forms-tried)).

Forms tried in the sample: retail reloads the index byte for the definition
while keeping the global in eax, where VC6 reuses the first table entry. A
`table` local, direct reads, `(int)` casts, a `first` definition local and
an inline definition accessor for either read (12 forms) all compile to one
load.

2026-12-19 (census 0.62, strict 103/386): x, y and z as one `Vec3 position`
local scores 101, 384 bytes as before; the two definition lookups still merge
into one load. `tools/mutation_search.py` (all kinds, 300 variants) raises
nothing.

2026-12-20: a typedef-prefix scan (k = 0..63 typedefs ahead of the unit,
`tools/sweep_variants.py`, 64 compiles) is flat at 103/386; shift score 0.528
(census 0.581). Retail re-reads the index byte for the second
`definitionTable[definitionIndex]` with no store or call between the two
lookups (`mov al, [esi + 0x12]` at `0x004570aa`, `mov cl, [esi + 0x12]` at
`0x004570eb`, only the position conversions between them), so nothing in the
visible code kills VC6's common subexpression; the lookup stays merged.

### EcoSystem::ReadEst

`0x00457480`, near miss: 561 of 2629 bytes in the unit, 2626 compiled
(587/2648 in the sample, whose out-of-unit definition constructor adds an EH
state the unit does not need). EcoSystem.cpp tags it
`//! nonmatching`. Three instructions short of exact: VC6 keeps the constant
1 of `method = 1` and `i = 1` in `edi` where retail stores both immediates
([MATCHING](MATCHING.md#far-near-miss-triage) row 39: VC6's zero/one-register
over-cache, [ZERO_REGISTER.md](compiler/ZERO_REGISTER.md); a fix would be
compiler-only). The manifest's 2646 bytes include eleven `nop`s of padding.

What the current form keeps: the probe stream lives in `esi` as well as its
EH slot only with a plain `delete probe;` (the `if (probe)` guard keeps it in
memory), which also puts `total`, `i` and the loop pointer in retail's
slots. The "VTop" key is read into the field the constructor and `WriteEsb`
call `uCenter` and "UCenter" into `vTop`, as retail crosses them (the source
says so where it reads them).

Forms that leave the constant register: `total` / `i` at function or block
scope, `i = 1` before or after `total = 0.0f`, `for (int i = 1 ...)`,
`float total = 0.0f` at the declaration, an `if / else { }` method chain,
`? 1 : 0` flag conversions, nested `if`s and named temporaries for the
`strstr` / `_stricmp` / open results; also `unsigned int method` in the
class, `long i` / `unsigned int i`, `method = true`, an
`else { if (...) return 0; method = 2; }` chain, a separate `int j` for the
first loop, `for (i = 0; ++i < 256;)` and a `while` loop (all 561/2629 with
the same three instructions; the `j` loop scores lower). The constant's
registerization is not driven by the variables' types or the statement
shape.

2026-12-20: a typedef-prefix scan (k = 0..63 typedefs ahead of the unit,
`tools/sweep_variants.py`, 64 compiles) is flat at 561/2629 bytes in place
(790 of 792 instructions aligned); shift score 0.979 (census 0.997). The cached 1 in edi is the
ZERO_REGISTER threshold; nothing new.

### EcoSystem::BuildCollisionObjects

`0x00457ed0`, near miss: 1105 of 1153 bytes. EcoSystem.cpp tags it
`//! nonmatching`. One scheduled load in the vertex loop: retail reads the
cylinder height (`mov edx, [edi+0x20]`) right after the `fild` of the angle,
before the `j` spill store and before the cosine, `fmul`s the step constant
after the `cmp ecx, 0x10`, holds the height in edx from the top of the body
and stores it through that integer register after the sine and the x/z
stores; here the load sits right before its store.

What the current form keeps: the offset is `operator+` shaped
(`Vector3(a.x + b.x, ...)`, `EcoSum(shape->start, vertices[j])`; the
named-result form scores less), and its z component is summed vertex-first
as in retail (`fld [vertex.z]; fadd [start.z]`) only when the vertex's z is
read through a by-value accessor (EcoComponentZ, the same lever as
[Place](#vegetationplace)). The identity matrices are stored by the inline
EcoSetIdentity: retail does not call the out-of-line IdentityMatrix
(`0x004a1410`). EcoSystem.cpp tags the three helpers `//! codegen`.

Forms tried:

- Local-array store order follows statement order: the `.y` store first
  (816/1156), `vertices[j + 16].y = 0.0f` first (817/1156), between x and z
  (1103/1153), and a `float height = shape->height` local (840/1163, through
  the FPU) all score lower; every placement of the `.y` store scores lower.
- Parentheses on the angle, the cos/sin casts and products and the height
  (216 combinations), a `(float)j`, every order of the five loop statements
  and split cos/sin locals give 1105 or (mostly much) worse.
- A float local read at the top of the body (block or function scope,
  register, const, a one-member struct, a Vector3 member or a one-element
  array) is carried on the x87 stack instead (`fld` before the fild, `fstp`
  for the store; same size); read after the angle it spills the angle (10
  bytes longer). Inline helpers do the same or worse: a y setter (reference
  or pointer), a top/bottom y setter, a rim helper taking the angle, the
  radius or the shape and the height by value in every parameter order (48
  forms), one taking x, y and z by value in every order (24 forms; the height
  then goes through an integer register and a frame slot, 10 to 22 bytes
  longer), Vector3 constructor forms (62 bytes longer) and a height accessor.
- An int-typed carrier (evidence only) reproduces this loop but flips
  `start.x + vertices[j].x` in the next loop, so the two loops are coupled
  through the age of their leaves. 2026-11-14: that flip is a
  local-definition count. The int carrier (`int h = *(int*)&shape->height;`
  first in the body, `*(int*)&vertices[j].y = h;` for the store) with k more
  dead initialised int locals at function scope is byte exact for k = 2..7
  and has the flipped x sum for k = 0, 1 and 8; the spelling of the sum
  (EcoSum either way round, a plain constructor sum in four operand orders)
  does not matter under the carrier. So retail's body has the height in an
  integer temporary before the angle and at least two more local definitions
  than this source. Evidence only, not applied: no readable form gives the
  integer temporary.
- Also measured: the y store written first or second (the store is not sunk
  and the induction pointer changes base, 3 bytes longer), a `const float&`
  height, a Vector3 local's y, a double angle with a float height (x87 carry
  again), two Vector3 locals copied out (46 bytes longer). Stores placed
  before the loop do not move the schedule (the loop body is its own block),
  so this is not the scheduling-window effect of the CollisionObject family.
- 2026-11-28: an inline ring helper taking the height as a float parameter
  gets the early load (1123) but through fld/fstp rather than an integer
  register, and it flips the EcoSum loop order; pointer or reference
  parameters give 840, computing the angle inside the helper 841. Without the
  sum loop 830, a hand-written sum 846, a pointer loop with an inline sum
  1105.

2026-12-20: a typedef-prefix scan (k = 0..63 typedefs ahead of the unit,
`tools/sweep_variants.py`, 64 compiles) is flat at 1105/1153;
`tools/register_web.py` every register on its own partner. Stays R.

### EcoSystem::ReadCollisionObjects

`0x00458360`, exact (1101 bytes plus three `nop`s of padding). The loop is
zero-based with `i + 1` in every `sprintf`: retail keeps a separate `i + 1`
induction register next to the index. EcoSystem.cpp tags it `//! codegen`.
The five `GetPrivateProfileString` defaults inside the loop are the shared
`""` literal `0x00577738`, not the "NONE" the .est reader uses (binding
`??_C@_00A@?$AA@`).

### EcoSystem::WriteEsb

`0x004587b0`, exact (1513 bytes): `strlen` once into a local and
`n > 0x103 ? 0x103 : n`; the per-object definition byte goes through a local
before `fwrite`.

### EcoSystem::WriteListing

`0x00458da0`, near miss: 457 of 461 bytes. EcoSystem.cpp tags it
`//! nonmatching`. Four SIB operands are `[esi + eax]` instead of retail's
`[eax + esi]` (array base / induction order). No source form found yet:
`i[vegetation]`, an `int index = i` copy and `(vegetation + i)->` compile to
the same bytes; a `Vegetation* object = &vegetation[i]` local scores 145/461.

Forms tried:

- Unchanged: inline helpers for the terminator, the clamped copy, the length
  clamp or the extension; the name head in its own block; `file` and `i`
  declared at the top or at first use (a single reassigned `length` local
  gives 442).
- The `name[length] = 0` byte store decides it: without it (or without the
  whole name head) the loop gets retail's `[veg + i]` order, and each further
  byte store at a variable index toggles it back (parity-like; int/short/float
  stores, constant-index stores and loads do not).
- No code-neutral form moved it (about 60 tried): loop shapes (for/while,
  pre-increment, unsigned i: 455), `this->`, dead/top/loop-scope locals,
  parentheses on the coordinate products (27 combinations) and on the zero
  store's index, array and value, `'\0'`/`(char)0`/`*(name + length)`/
  `length[name]`/end-pointer spellings, clamp spellings (if/ternary, <, <=,
  >=), `sizeof`, pointer arithmetic, a reference, split file/strrchr forms,
  and 0..40 prepended typedefs (no arena window). Also unchanged: a `char*`
  alias of `name` in any subset of the four head uses and
  `(vegetation + i)->`; an element pointer/reference (180), a vegetation base
  local (205) and index or byte-offset element helpers (257) are far worse.
  Also 457: the discarded RadiusForParameter call (or both discarded calls)
  as a bare statement instead of a named local, and `i` declared in the for
  statement.
- The toggle is per function, not per TU (one to three variable-index byte
  stores in a function placed before this one: 457). A variable-index byte
  read that is used (`if (name[length]) return;`) flips the order like a
  store; discarded reads (`(void)name[length]`, a dead char local,
  `if (0) name[length] = 1;`) are optimized away and stay 457, as do an
  `unsigned char`/`signed char` cast on the store, an unsigned `length`, a
  dead `name[length] = 1;` before the store and an end-pointer spelling.
  `name[0x103] = 0;` after the extension copy (73-129) and memcpy for strncpy
  (41) lose.
- The toggle is not the byte access. Any test of a non-const local holding a
  known value, written before the loop, gives retail's 461/461: VC6 folds it
  late (constant propagation in the optimiser) and emits the same
  instructions with the address sums the other way round.
  `if (name[length]) return;` after the store is one such test (store
  forwarded, test folded). Others, all 461: `int flag = 1; if (!flag) return;`
  at the top, after the name head, after the fopen guard or after the count
  line; `if (!file || !flag) return;`; `if (flag) FilePrintf(count)`;
  `fopen(name, flag ? "a" : "w")` with flag 0; `i = 0; if (i == 0)
  FilePrintf(count)`; an error flag set from `!file`. None is applied: each
  is dead code with no evidence for its wording, so the row stays 457 until
  retail's actual test is identified. Tests the front end folds do not flip
  (457): literal `if (1)`, const or enum flags at file or function scope, a
  constant argument of an inline head helper (`if (size <= 0) return;`), an
  inline helper returning 1, a repeated `if (!file)`, `if (file)` wrappers,
  `do {} while (0)`, empty ifs, a `max` local in the clamp. A folded test
  inside or after the loop does not flip either, and one that emits code
  (`if (!path) return;`, `if (placedCount > 0)` around the loop: 452) flips
  the order but changes bytes. Also 457: `i = 0` or `file = 0` early (five
  places each), a `type` local for the definition index, `while`/`do` loops;
  `int length = 0x103; if (pathLength <= length) ..` is 47.

2026-12-20: a typedef-prefix scan (k = 0..63 typedefs ahead of the unit,
`tools/sweep_variants.py`, 64 compiles) is flat at 457/461;
`tools/register_web.py` point swaps of esi at four sites. Stays R.

### EcoSystem::ReadEsb

`0x00458f70`, exact (1351 bytes): the stream selection is `if (!stream) { if
(!entry) new + open else entry stream, flag } else flag`.

### EcoSystem::Create

`0x004594d0`, exact (859 bytes): the band table is a conditional
expression; the index buffer is filled through a running index;
`unitsPerCoordinate = size * (1.0f / 65536.0f)`.

### EcoSystem::PlaceStoredObjects

`0x004598d0`, exact. The definition byte is widened to `int` right after its
read (`int definition = definitionByte;` hoists the zero-extension into a
register and spills the loop counter as retail does); EcoSystem.cpp tags it
`//! codegen`. The `ComputeCode` arguments carry redundant parentheses
(`ComputeCode((x - radius), (z - radius), (x + radius), (z + radius))`): with
at least three of the four parenthesised (any three, or all four) VC6 issues
the `mov ecx, [g_collisionQuadTree]` between the last argument's `fsub` and
`fstp`; with none, one or two it comes before the `fsub` (445/455). A `tree`
local for the QuadTree scores 373/455.

### EcoSystem::PlaceAuthoredObjects

`0x00459b40`, exact. `float cellX = extent; cellX /= bitmap->infoHeader.width;`
gives retail's `fld [extent]; fidiv [slot]` (the `a / b` spelling converts
first and emits `fild; fdivr`); both conversions share one slot that the row
counter then reuses. The pixel pointer is read before the divisions, and both
loop bounds re-read the bitmap header (a local copy would be spilled to its
own slot). EcoSystem.cpp tags it `//! codegen`.

### EcoSystem::GenerateObjects

`0x00459ce0`, near miss: 524 of 3257 bytes in the unit (aligned 745 of 904
instructions, 3255 bytes compiled; was 521/742 at 3266 bytes, 366 and 648
before that; emu `eco_generate_objects` 0/600, and
`tools/emu_cases/eco_generate_objects.py`: 0 of 1200 differ). EcoSystem.cpp
tags it `//! nonmatching`. The calls match; the frame (0xe14) is the same
size and the arrays (`tgas`, `cumulative`, the rings) sit at retail's
offsets, but the scalar slots differ, and so do:

- the block layout: VC6 threads the mode 5 and 6 arms past the `if (mode)`
  test that retail repeats (ours `jmp` +0x154 and +0x176; retail's arms
  reach `test ebx, ebx` at +0x176), and retail enters the cluster loop
  rotated (`jmp` +0x949) where ours falls in;
- the random placement's products: ours multiplies each random coordinate
  by its range before the 1/32768 (ours +0x47c, +0x49a), retail after it
  (retail +0x46d, +0x4a2);
- the constants before the placement test: ours holds 1 in edi and 0 in
  ebp (+0x465..+0x478), retail forms them in eax and ecx and stores one
  zero as an immediate.

Audited against retail (2026-11-11): the rings, the cluster pick, the
ComputeCode argument order, the threshold, the TGA clamps, the slope and
altitude terms and the placement and free loops agree.

The definition's own TGA is weighted in retail's order, `(channel *
probability) * 1/255` inside each format branch
(SampleEcoProbabilityTgaWeighted); the earlier source did `(channel * 1/255)
* probability`, and the sample form with that order scored 323/3300. At
53-bit precision the first product is exact either way (an 8-bit channel
times a 24-bit float), so both round the same exact triple product once and
give identical floats. At 24-bit precision each product rounds: 20333 of the
65025 channel/probability pairs then differ by one ulp (an exhaustive check,
the third emu_diff sweep); whether that ever flips a placement draw is open.
Retail's order costs a little linked score (VC6 reallocates ebx/ebp across
the body): behaviour over code shape.

Source forms that matter:

- The cluster test's EcoTgaIsSet returns 1 from inside each format branch
  (`if (bits[...]) return 1; ... return 0;`): returning `bits[...] != 0` made
  VC6 materialise each format's result as 0/1 (`setne`, `neg/sbb/neg` for the
  16-bit mask) and test it after the join, 68 conditional jumps against
  retail's 72; now every format branches in place as in retail
  (`test dl, dl ; je`, `test word ptr [..], 0x3e0 ; je`).
  `if (!x) return 0; ... return 1;` gives the same branches (aligned 748 but
  strict 307: the scalar slots move).
- SampleEcoProbabilityTga is inline, so the three format branches are
  expanded at every sample site.
- The two `rand()` scales stay separate only through a named local
  (`random = EcoRandomUnit(); threshold = random * 3.0f`); EcoRandomUnit's
  own boundary keeps VC6 from folding its scale into the generator's other
  constants. The draw is `rand() * (100.0f / 32767.0f)` (RAND_MAX), the
  position `rand() * (1 / 32768.0f) * range`.
- The TGA sampler divides by a local copy of the QuadTree extent
  (`x / worldX * width` gives retail's `fld; fdivr`).
- The ring tables are `Vector3(i * spacing, 0, (mode - 1) * spacing)`
  constructor temporaries; `tga = 0` precedes the `memset`; the registry query
  is Game slot 20, not slot 22.
- The placement loop tests `clusterCount != 1` first, as retail lays out the
  cluster copy before the `probe = position` copy (+3).
- `attempt = 0` is declared before the GetHeightRange call (508 -> 521
  strict, aligned 741 -> 742).
- The mode-5 third arm adds a named `offset = spacing * 2.0f` to both
  coordinates, which gives retail's `fld st(0); fadd [x]` and lets its
  `fstp [z]` share the mode-6 arms' tail (2026-12-07, 3255 bytes).

What differs: unchanged by sequential `mode == 5` / `mode == 6` ifs, VC6
still threads both arms past the `if (mode)` test that retail repeats.
Retail's slot order by use count is reproduced except for how VC6's slot
sharing groups the temporaries: retail shares the int-to-float conversion
temporaries (`fild [esp+0x10]`) with the first loops' 256 count-down and the
placement loop's `j` (34 uses at `[esp+0x10]`), `i` of the ring loops with
`probability` (28 uses at `+0x14`), and the `fimul` products with their
`(int)` results (`+0x28`, 12 uses); here the conversion temporaries share
with the `fimul` products (36 uses), `i` with `clusterCount` (27) and
`probability` stands alone (11), so `tga`, `heightParameter`, `radius` /
`threshold` and the four-use scalars shift by one or two slots.

Forms tried in the sample: the frame slots were the same size, with the
locals and temporaries assigned in a different order (323/3300); retail
keeps the first sample's TGA in ebx and reloads g_collisionQuadTree after its
first __ftol, where VC6 there cached the tree in ebx (the reference diff's
missing load). A big-gap pass then took the first divergences in order (not
applied at the time: the object is pinned by six fixtures and the gains were
small; the first one has since been applied, above):

- `0xaa`: retail zeroes `attempt` (frame slot 0x6c, the loop's `inc edi`)
  between the argument pushes of GetHeightRange, so `attempt = 0` precedes
  that call in the source; moved there the store is retail's (331 strict, 696
  aligned; `failures` moved instead scores the same but is slot 0x54, zeroed
  after the call in retail; total first 267).
- `0x173`: retail's mode 5 block ends `jmp` to the `test ebx, ebx` of
  `if (mode)` and the mode 6 block falls into it; VC6 threads both past the
  test (one extra jmp, so the equal size is a coincidence). A switch
  (sub/dec dispatch, 888 strict only by position), two separate ifs, `!= 0`,
  `> 0`, a goto around the ring block, k declared or zeroed earlier and kept
  zeroed inside do not stop it; `int k = 0` hoisted out of the if does (712
  aligned, 366 strict, 3298 bytes) but emits its xor before the test, where
  retail has it after.
- `0x3ef`: retail keeps attempt in edi and clusterCount in eax across the
  draw; here both live in the frame. Six orders of the
  clusterCount/cluster/position.y initialisations: 310-381 strict, 684-696
  aligned.

2026-12-07 (strict / aligned of 904; was 521/742): at `0x4e0`, the mode-5
third arm with a named `float offset = spacing * 2.0f;` added to x and z is
retail's (`fld st(0); fadd [x]; fstp [x]; fadd [z]`, the final store shared
with the mode-6 arms), 524/745 and 3255 bytes; `spacing * 2.0f + x`, `+=`,
`x + 2s`, `s + s`, `2.0f * s`, either parenthesised, the stores after the
sums or interleaved all compile to the old code (521). The cluster loop as
`while` or as `if (j < clusterCount) do .. while (++j < clusterCount)` is
the same code as the `for` (no rotation).

2026-12-20: a typedef-prefix scan (k = 0..63 typedefs ahead of the unit,
`tools/sweep_variants.py`, 64 compiles) is flat at 524/3257. By the
[CROSS_JUMP](compiler/CROSS_JUMP.md) reading this is jump threading, not a
merged tail: retail's mode 5 arm jumps to the repeated `test ebx, ebx`
(`0x00459e34` -> `0x00459e56`) and the mode 6 arm falls into it. The ring
construction moved into an inline `BuildEcoRings(mode, spacing, outerRing,
innerRing)` helper keeps both arms threaded past the test and compiles the
Vector3 constructor out of line (unresolved, 3273 bytes), so it is worse and
not kept.

### EcoSystem::LightingChanged

`0x0045a9a0`, exact. The squared length of the light direction only compiles
to retail's load order as `z*z + (x*x + y*y)` (`EcoSquareMagnitude`,
[Helpers](#helpers)).

### EcoSystem::SetRenderStates

`0x0045ade0`, exact. With the stage lighting off, both arms of the
`format == 4444` test set the same alpha states, as retail does: the stage
states repeat the identical pair in both arms of the `if (format == 0x115c)`,
and the second arm is reached by jump threading from the format test that
follows. EcoSystem.cpp tags it `//! retail-quirk`. The alpha reference for
the colour-keyed format is `software ? 0 : 0xc0` (VC6 encodes
`and ecx, 0xffffff40` as `and cl, 0x40`).

### EcoSystem::Render3D

`0x0045b060`, slot 14, near miss: 3728 of 3967 bytes, same size and frame
size (1033/1045 instructions aligned; 3714/1024 before 2026-12-07).
EcoSystem.cpp tags it `//! nonmatching`. Left: the frame slots (141
instructions differ only in their `esp` displacement; retail homes the three
lights with `offset1` / `offset3` / `offset2` and gives `x` and `depth` slots
of their own), the first loop guard (`cmp ecx, edi` against the zero
register, with the offset stores after it), x87 scheduling in the lit-face
block (`+0x8d4`..`+0x931`) and the alpha / backColor load order of the
four-vertex arm at `+0xc1c`.

Logic fix: the billboard width scale is `(radius + radius) / (uRight -
uLeft)` (retail's `fdivp st(1), st` divides the doubled radius by the span);
the earlier sample divided the other way and drew near-zero-width billboards.

Shape levers:

- `vTop` / `uLeft` / `uRight` read into locals in that order (vertex count
  in `ebp`, `definition` in memory, `edi` / `ebp` / `ebx` popped before the
  overlay rows as retail does); the alpha test as `isBillboard >= lodCount`
  (0xff000000 first); `next++` in the for increment; the verticesBefore,
  camera, trianglesBefore declaration order; the page store through a local
  (`int page = overlay->nextPage++; s_debugPage = page;`).
- The lean is `EcoLean(&side, EcoScaleXZ(back, 0.1f))` per side, a returned
  vector passed by value, which reproduces retail's duplicated x product, the
  x product kept on the x87 stack, the z product spilled to a by-value
  temporary that is copied once more, and the 0xf0 frame (a named `Vector3`
  lean, `back * 0.1f`, float or reference helpers and `-=` keep the lean in
  registers). EcoSystem.cpp tags EcoScaleXZ and EcoLean `//! codegen`, and
  the other inline helpers of the draw (EcoNormalizeXZ, EcoMinOne and
  EcoLitColor, EcoLightIntensity) too.
- The clamps are conditional expressions, the intensities three floats, the
  dot products `z + (x + y)` (EcoLightIntensity, as
  [EcoSquareMagnitude](#helpers)).
- The batch latch advances `offset0` first and the batch's zero locals are
  declared `offset0`, `indexCount`, `vertexCount` (retail's add and `xor`
  orders, 2026-12-07).

Forms tried:

- The first loop guard compares `remaining` with the zero register before
  the offset stores (ours tests it after them): `i = 0` before or after the
  zero locals, `i = vertexCount`, a chained zeroing, `remaining > i` and
  `if (i >= 120) break` do not move it.
- Ruled out for the lean: float/reference helpers, a named Vector3 lean
  (with or without a copy), `back * 0.1f`, `-=`, `0.1f * x` and a double
  factor. Other permutations of the three field locals, dropping uRight or
  vTop and removing the offset1/2/3/5 locals are all worse.
- 2026-12-07 (strict / aligned of 1045): the latch as `offset0 += stride`
  first, the others in numeric order, is retail's add order (3726/1031; any
  order with offset0 first, e.g. 0,3,1,2,5, gives the same; offset0 last as
  before 3714/1024). The zero locals declared offset0, indexCount,
  vertexCount give retail's `xor edi; xor ebx; xor ebp` (3728/1033; the other
  five orders 3725/3726). Same code: the offset initialisations before the
  zero locals or in numeric order, `i = 0; while (i < remaining && i < 120)`,
  `if (i >= 120) break`, `i` scoped in the geometry block, the billboard
  block, the while body or the `for` (5 forms), `alpha` declared before or
  between the colour locals, and the four-vertex arm's colour as
  `backColor | alpha` or a named `color` (at the arm's top or before its
  store). Worse: the offsets in the for-init (aligned 1029/1030),
  `next++, i++` (3716), `i < 120 && i < remaining` (1911), per-billboard
  `offsetN = offset0 + k` locals (243) and every `VERTEX(offset0 + k)`
  through the named offsets (1965; VC6 does not merge the offset induction
  variables).
- Frame: retail's slots (frame offsets) are 0x0 uScale, z and the
  int-to-float temporaries, 0x4 rightLight and offset1, 0x8 leftLight and
  offset3, 0xc backLight and offset2, 0x10 backColor, 0x14 object and alpha,
  0x18 right, 0x24 left, 0x30 offset5, 0x34 back, 0x40 i, 0x44 x, 0x48
  depth, 0x4c uLeftWidth, then as ours. Ours shares the lights with x, z,
  depth and uScale and puts the offsets after i. A probe read of each offset
  moves them up but not into the lights' slots. Retail storing the offsets
  after the loop guard (in the pre-header) looks like the spill stores of
  register candidates, ours like stores at their definitions (inference);
  the lit-face x87 scheduling differences sit next to the reshuffled slots
  and may follow from them.

2026-12-20: a typedef-prefix scan (k = 0..63 typedefs ahead of the unit,
`tools/sweep_variants.py`, 64 compiles) is flat at 3728/3967; shift score
0.813 (census 0.851). The offset stores below the first loop guard and the
lights' slots are unchanged.

### PreloadEcosystem

`0x0045c040`, exact (1619 bytes). The index read (stream selection, the
256-entry skim, the texture loads) is a block of its own in which
`collisionCount` is declared; EcoSystem.cpp tags it `//! codegen`. VC6 gives
an address-taken local the lifetime of its scope, so a function-scope
`collisionCount` can share nothing, while the block keeps it dead in the
probe block (its slot then holds the probe `new`'s EH temporary,
`[esp+0x20]`) and live across the stream's `new` (whose temporary takes
`ownsStream`'s dead slot) and the second loop (whose induction spill gets
its own slot). Declaring it mid-function at function scope changes nothing:
only block scope shortens the lifetime.

### WriteXorEncoded

`0x0045c6a0`, exact. The block loop's bound is the expression
`block < total / 0x400` (the quotient stays in a frame slot), the body is a
pointer walk `c = *data++; c ^= *key; *key += c; *out++ = c;` (the data byte
is loaded before the key), and the tail loop counts down from the remainder.
EcoSystem.cpp tags it `//! codegen`.

### ReadXorDecoded

`0x0045c7b0`, exact. The decoded byte is computed into a temporary before
the key accumulates the encoded byte (`v = *data; x = *key ^ v; *key += v;
*data = x;`): that is what gives `mov cl, al; add al, dl; xor cl, dl` with
the key pointer in `ebx`. EcoSystem.cpp tags it `//! codegen`.

## Evidence notes

- Slot 14 reads the camera's +0x198 as the projection scale of the
  billboard size test (`radius * scale / depth > 2`), saves and restores
  render states 4 and 9 through the view's slots 9 / 8, and prints its rows
  with the overlay's `0x00447fa0` / `0x00447f40` on the page `0x0056a128`
  takes from the overlay's +0x26c0; the "Memory %d" row is
  `MemTagStack::GetBytes("EcoSystem")`.
- The generator weighs slope and altitude with the tabulated bell curve
  `0x0056ece0` (`NormalDistribution::Lookup(value, mean, sigma)`,
  `0x004b0070`; src/krusty2), reads the "EcoGen" registry integer
  through Game slot 20 (5 and 6 select the 5x5 / 6x6 rings), and samples
  the probability TGAs' green channel (bits 5..9 of a 16-bit pixel).

- `0x00456850` is registered with the AgeManager as the geometry's eviction
  callback; the AgeEntry lies after the vertices and the 4-byte-padded
  indices in the same block (`dwords * 4 + sizeof(AgeEntry)`).
- The Vegetation type id comes from `TypeRegistry::FindTypeId("Vegetation")`
  (`0x00459644`); slot 12 compares it with each QuadTree object's +0x08.
- The visibility test is `VisibilityClipper::SphereInFrustum`
  (`0x0052fbb0`, `g_visibilityClipper`) on the camera's +0xec matrix.
- `0x00511ad0(textureFormat)` seeds the generator; `0x0047b8a0` (gameui.cpp
  tail) is the float profile reader with a `double` default.

## Reproduce

```bash
python3 tools/compile.py --compiler vc6 --vc6-root "$VC6_ROOT" src/krusty2/EcoSystem.cpp -o work/EcoSystem.obj
python3 tools/run_calibration.py --exe "$MCM2_EXE" --compiler vc6 --vc6-root "$VC6_ROOT"
```

## Function names

Names given from each function's behaviour (string literals, D3D/DirectDraw
method slots and arguments, callers); the address-derived names they
replace are in Git history. Tier 3 unless the entry says otherwise.

- `0x00455f50` `RandomParameter`
- `0x00455f60` `ParameterForHeight`
- `0x00455f90` `HeightForParameter`
- `0x00455ff0` `RadiusForParameter`
- `0x00456050` `LoadModel`
- `0x004567a0` `PlaceQuantized`
- `0x004567e0` `Place`
- `0x00456850` `EvictGeometry`
- `0x00456890` `TestDistance`
- `0x00456a10` `SetBillboard`
- `0x00457000` `DrawGeometry`
- `0x00457080` `GetCollisionCount`
- `0x004570a0` `GetCollisionObject`
- `0x00457230` `GetRadius`
- `0x00457480` `ReadEst`
- `0x00457ed0` `BuildCollisionObjects`
- `0x00458360` `ReadCollisionObjects`
- `0x004587b0` `WriteEsb`
- `0x00458da0` `WriteListing`
- `0x00458f70` `ReadEsb`
- `0x004598d0` `PlaceStoredObjects`
- `0x00459b40` `PlaceAuthoredObjects`
- `0x00459ce0` `GenerateObjects`
- `0x0045ade0` `SetRenderStates`
- `0x0045b060` slot 14 (the draw; `Render3D`)
- `0x0045c040` `PreloadEcosystem` (the texture preload, cdecl)

## Vegetation collision-object placement

`Vegetation::GetCollisionObject` selects a definition-owned collision object and
places its sphere, capsule or hull shape at the quantized vegetation position.
The complete retail method is **0x4570a0, 386 bytes**. The unchanged readable
candidate emits **384 bytes with 103 resolved matching positions** and remains
in `src/krusty2/EcoSystem.cpp`, tagged `//! nonmatching`
([ECOSYSTEM.md](#vegetationgetcollisionobject)).
It lies between the unit's `__FILE__` loads at 0x456aa8 and 0x4573a8 (strong
inference of EcoSystem.cpp ownership). Original source types and semantic
field names are not established by this extraction.

### Identity and complete control flow

The full function has three `ret 4` instructions at 0x457189, 0x4571c7 and
0x45721f. The last ends at 0x457221; the fourteen following NOPs precede
`GetRadius` at 0x457230. No instruction, cold path or table is trimmed.
The three direct calls are RadiusForParameter at 0x455ff0,
HeightForParameter at 0x455f90, and CollisionObject::SetTransform at 0x435830.
There are no indirect calls or exception handlers in the placement method.

Raw Vegetation primary COL/type-name evidence identifies vtable 0x5524f8,
COL 0x55bef0 and object offset zero. Its QuadTreeObject base is also at zero.
The constructor writes that primary vptr; EcoSystem::PlaceStoredObjects obtains
receivers from the actual vegetation array and calls their quantized placement.
The strict 1,102-byte CollisionObject::QueryCollisions retrieves the same primary
pointer from the broad-phase iterator, checks the registered vegetation type,
and passes it unchanged to 0x4570a0 at 0x439079.

The private combined slice changes the provisional `CollisionVegetation::GetObject`
call to `Vegetation::GetCollisionObject` through the genuine narrow Vegetation
header and an explicit primary receiver cast. Its full 1,102-byte caller remains
strict, with the sole new call relocation at caller offset 522. Complete
canonical and aggregate objects remain identical under that one additional name
before the separately reviewed transform repair. No full class equivalence is
inferred from the shared endpoint.

### Transform arithmetic repair

The method's hull path invokes the existing, nonexact SetTransform provider.
Its complete retail extent is **1,676 bytes**, including its switch table;
the source emits **1,684 bytes**. A private native comparison found a real
finite arithmetic discrepancy in the expanded hull matrix product.

For the first output element, retail adds product terms 2 and 1, then term 0,
then term 3. VC6 reassociates the previous flat source expression into terms 0
and 2, then term 1, then term 3. On the retained deterministic seed 256,
24-bit x87 precision and round-to-nearest, the world matrix's first float is
`0xbfbfc9e7` in retail and `0xbfbfc9e6` in the old source. The failure also occurs
when SetTransform is invoked directly with the exact prepared prestate and matrix
that the outer placement call supplies; it is not attributed to the outer loader.

The repair parenthesizes all sixteen sums in their decoded addition order.
It uses ordinary scalar C++ and the existing compiler flags. It adds no stores,
assembly, machine-code payload, runtime retail dispatch or tolerances. An
instruction-level check independently verifies all sixteen emitted addition
chains, allowing exchange of the first two added operands within this finite
domain. This is reconstructed observable arithmetic, not a claim that the
original source used these parentheses.

SetTransform stays nonexact: its resolved matching positions change from
**902 to 890**, still against the full 1,676-byte target. The decrease is explicit
and justified by the failing behavior control. Every other nondebug section in
both canonical CollisionObject and its sample aggregate is preserved. The old
source is retained as a negative control, with its complete original function
bytes pinned, and must fail at the same seed and exact differing float bits under
the current harness. It stops early; it does not execute the entire matrix.

The compiler also reschedules a later 20-byte window at function offsets
`0x358..0x36b`: extent-y/z copies and argument setup move relative to one another.
Accounting for the two pushes, both versions use the same stack destinations,
source reads, final integer registers and call at `+0x36c`. The remaining suffix
bytes and all relocation records are unchanged. This is not a claim of identical
exception-register or stack context at every intervening instruction.

### Real helper closure

The fixture links the separately compiled, unpatched placement candidate and
actual source parameter helpers, each strict over all 95 bytes and equal to its
canonical emitted body and relocations. It executes a full extraction of the
privately corrected canonical SetTransform, equal over all bytes and relocation
destinations, including the switch table. Internal compiler labels are compared
by their actual destination offsets.

Reached hull dependencies execute actual source:

- CollisionRelativeTransform, 215 bytes, and CollisionMatrixMultiply, 532 bytes.
- MoveBox, 789 bytes, and Vec3DotCall, 29 bytes.
- FastSqrt, 85 bytes, with its actual 97-byte table initializer.

All six are strict against their complete retail extents. CollisionLength
(74 bytes) and Vec3TransformPoint (100 bytes) are also strict linked closure but
are not reached by these hull cases. Radius/height add two further strict helpers.
SetTransform's model-only GetMatrixIn and UpdateModelBounds are explicit
fail-fast, unreachable fixture boundaries. They do not fabricate successful
results. The placement method never calls SetTransform for shape types 1 or 2.

The retail functions and their reached helper graph are unpatched. The actual
source initializer prepares FastSqrt's table, and the same bytes are copied into
the mapped reference table before testing. This does not establish complete CRT
initialization identity. A validation-only copy of the existing `g_EcoSystem`
pointer declaration is supplied to the private executable; production retains
its single canonical definition. Both runs receive the same prepared global
pointer and object addresses. No runtime callback or game-helper mock participates
in the executed paths.

### Finite native matrix

The retained private test passes **39,936 cases**, including **3,048 access
faults**, across three x87 precision settings and four rounding modes with all
floating-point exceptions masked:

- 18,432 successful sphere/capsule cases cover every radius-parameter byte,
  complementary height bytes, unsigned coordinate boundaries and negative,
  zero and positive quarter-unit scales.
- 24 shape-type 1/2 cases require successful return and untouched storage.
- 2,256 progressive sphere/capsule destination guards check complete readable
  page prefixes independently, in addition to full differential observations.
- 24 shape-pointer alias cases overwrite object+0x54 with the known radius-scale
  bits `0x3f800000`; the next reloaded shape pointer must fault at the independently
  expected height-field address. The candidate must not cache the old pointer.
- 18,432 hull cases include a direct SetTransform call with a simple target
  matrix, a direct call with the outer method's exact prestate and matrix, and
  the complete outer method. Half use identity rotations and exact binary-fraction
  translations; half use deterministic moderate finite matrix components.
- 768 hull guards stop the previous-body matrix copy at every byte boundary.
  Independent oracles include the outer method's prior y/z writes, every completed
  copied DWORD, the full readable page, the fault address and unchanged object
  storage.

The fixture compares all prepared ecosystem, definition, vegetation, collision
object, shape, tree-bound and page bytes; return pointers; exception kind/access
and address; and captured x87 status/control. Ordinary cases require completion
without an exception. Independent oracles additionally check parameter scaling,
quantized translation, unchanged bytes, primary return identity, body-matrix
translation and previous-body propagation. No float tolerance is used.

The prepared definition index is seven and the collision-object array has two
valid entries. All radius bytes are tested, but this is not every possible mean,
minimum or maximum definition value. Wider hull matrix components are finite
arithmetic inputs, not a claim that every tested matrix is a physically valid
rigid transform. NaNs, infinities, overflow, subnormals, arbitrary raw float bits,
unmasked exceptions and complete exception-register state/resumption are outside
the contract. Float status is captured before `_fpreset`; resetting before each
run and after captured observations prevents an access fault's live x87 operands
from contaminating the next run or oracle. This isolation is not game behavior.

Prepared raw objects do not establish complete C++ construction, destruction,
concurrent mutation or an integrated collision/gameplay session. There is no
scripted callback mutation claim: the reached parameter helpers are actual
nonvirtual code, and shape reloads are tested through observable storage aliasing.

### Complete object preservation

Same-path candidate extraction preserves the entire EcoSystem sample aggregate:
**98 nondebug sections and 444 relocations**, without filename exceptions.
The standalone has only the compiler directive section and its 384-byte text
section with five relocations. Its no-project-include compile and actual game
compiler command produce identical complete objects.

The private canonical CollisionObject repair preserves 134 of 135 sections;
its aggregate preserves 135 of 136. Across their 722 and 732 relocations, only
the complete SetTransform section changes. All other method bodies, data,
initializers, CRT entries, flags, symbol offsets and relocation destinations are
unchanged under the one explicitly proven GetObject/GetCollisionObject name
connection. The combined four-object comparison covers 501 sections and 2,618
relocations; only the two complete SetTransform sections differ. Retained portable
pins normalize only independently enumerated checkout-local diagnostic filenames.

### Functional build review

The candidate was admitted as reviewed nonexact in `config/game_build.json`
while it lived in a sample; it now builds as part of `src/krusty2/EcoSystem.cpp`,
and the focused test extracts it from that unit. The history below describes the
sample-era build.
Real game build `build-9s7mr4ai` compiles all 264 translation units and removes
exactly the previously unresolved `CollisionVegetation::GetObject` name:
**214 -> 213**, with no additions. The caller uses the genuine Vegetation
declaration at the independently verified primary-pointer boundary.

All 263 prior production objects account for 10,707 nondebug sections and
45,813 relocations. Under that single call-name connection, only the complete
SetTransform section changes; its section flags and relocation records remain
identical. There are no filename exclusions. The four affected canonical and
aggregate objects account for all 501 sections and 2,618 relocations: only the
two SetTransform copies differ. Actual-path old fingerprints were reproduced
before applying the scoped retained-test updates.

The actual game-command candidate has two complete sections and five relocations,
and its complete body equals the extracted aggregate method. Five focused suites
pass at the actual paths: runtime 13 strict checks/39,936 cases/3,048 access faults;
getters 119 strict/65,807 native cases; existing zero storage 18 strict; query
193 strict/31 complete partial fingerprints/10,535 native cases; and vector
constructors 355 strict/28 complete partial fingerprints/72,240 native cases.

The full matrices retain every prior strict result. The only partial-score
decrease is the explicitly reviewed SetTransform correction, 902 to 890 resolved
positions in the canonical physics row. Retained tests separately pin the same
correction in both canonical and aggregate objects. It is not a strict match.
No compiler flags change. This does not establish startup, integrated menus or
racing.

Reproduce with authentic private inputs:

```powershell
$env:VC6_ROOT = '<repository>/work/vc6sp3-disc'
$env:MCM2_EXE = '<repository>/work/game/mcm2.exe'
$env:PYTHONPATH = '.;tests'
python -m unittest test_vegetation_collision_object test_ecosystem_connections test_collision_object_zero test_collision_connections test_vector_constructors -v
```

### Forms tried

2026-11-29 (far14): retail does not merge the two
`g_EcoSystem->definitionTable[definitionIndex]` loads. The object lookup
goes through `table` (`mov ecx, eax` after the byte load) into ecx. The
definition pointer is loaded again from a reloaded `definitionIndex`
into edi, while `g_EcoSystem` stays in eax. VC6 here merges them in
every spelling tried, so `definition` is in edi from the first
instruction (all 103): no `table` local, an `unsigned char` table, a
named owner pointer, a `collisionObjects` pointer local, the definition
read before the position conversions, and file-local inline
`DefinitionAt` / `CollisionObjectAt` helpers for either lookup. Taking
the definition from `definitionTable[table]` merges the other way. Every
instruction after 0x59 then matches (aligned 100/121), but the head is
7 bytes shorter, so strict is 10 (379 bytes). It is not kept.

2026-12-07 (W7), also merged (103): `table` as `unsigned int`,
`unsigned short`, `long`, `unsigned long` or `short`; the definition read
between the x and y or the y and z conversions; a `VegetationDefinition&`
definition; the radius and height divided in separate statements. The
height divided by `definition->meanHeight` gives 77/370. A `float scale =
g_EcoSystem->unitsPerCoordinate` local keeps the scale on the x87 stack
(`fmul st(1)` instead of retail's three `fmul [eax + 0x5a8]`, 33/377), yet
every instruction from the meanHeight reload on then matches (108/121
aligned): the shape stores' register choices follow the head, not the
stores themselves (inference). Not kept.

## Vegetation query connections

This slice connects the vegetation count and radius calls in
`CollisionObject::QueryCollisions` to existing strict implementations, and uses
the existing `g_EcoSystem` pointer storage. The later [placement slice](#vegetation-collision-object-placement) separately connects
the fourth GetObject call and admits its reviewed nonexact implementation; the
three existing-provider connections described here retain their original scope.

### Scope and declarations

| Old import | Existing provider | Retail extent |
|---|---|---|
| `CollisionVegetation::GetObjectCount()` | `Vegetation::GetCollisionCount()` | `0x457080`, 22 bytes |
| `CollisionVegetation::GetRadius()` | `Vegetation::GetRadius()` | `0x457230`, 24 bytes |
| `g_vegetationGrid` | `g_EcoSystem` | pointer cell `0x59aebc` |

`Vegetation::GetRadius` calls the complete strict 95-byte
`VegetationDefinition::RadiusForParameter` at `0x455ff0`. There is no new
implementation, forwarding method, linker alias, storage or initialization.

The existing quadtree object base (now the real `QuadTreeObject`), `EcoQuantizedPosition` and
`Vegetation` definitions move verbatim into narrow headers. `EcoSystem.h`
includes each at its previous declaration position. Pointer-only dependencies
are forward declared. `EcoSystemGlobal.h` exposes the existing canonical
pointer declaration. This avoids importing EcoSystem's separate collision and
lighting views into the physics caller. It is a dependency boundary, not a
claim about recovered original headers or complete provisional-type identity.

The collision code now reads that float as EcoSystem's own
`unitsPerCoordinate` (offset `0x5a8`) through the canonical global, and the
patch's cell through Vegetation's `quantizedPosition`; its
`CollisionVegetation` and `CollisionVegetationGrid` views are gone (W6 T4,
2026-12-13; CollisionObject.cpp IDENTICAL). The later placement slice connects
`GetObject` through the same genuine primary declaration.

### Receiver and storage evidence

Raw RTTI establishes Vegetation's primary vtable `0x5524f8`, COL `0x55bef0`,
object offset zero, and nonvirtual QuadTreeObject base at zero. EcoSystem's
primary vtable `0x552508` has COL `0x55bf60` at offset zero. These are actual
primary pointers; no secondary GameObject adjustment is applied.

The type-ID checks are tied to their producers. CollisionObject construction
passes literal `Vegetation` at `0x5678f8` to the shared registry and stores the
result at `0x568611`. EcoSystem::Create passes the same literal and stores its
result at EcoSystem `+0x599`. Vegetation construction copies that byte to its
primary prefix `+8`. Placement writes the six-byte quantized position at
`+0xc`, and actual primary array elements are supplied to QuadTree::Insert.

QueryCollisions obtains the raw primary pointer from NextObject, checks its
`+8` type ID, then zero-extends the X and Z words at `+0xc` and `+0x10`.
It reads the existing global and multiplies by `+0x5a8`. Both radius calls and
both count calls receive the same unchanged primary pointer. The first radius
result is deliberately discarded, matching retail. Count uses the definition
byte at `+0x12`, the global definition table at `+0x58`, and its count at
`+0x204`. Radius also reads the parameter byte at `+0x15`.

EcoSystem construction stores its actual primary pointer to `0x59aebc` and
initializes `+0x5a8` to 1.0; destruction clears the same pointer. No second
singleton or substitute global is introduced.

### Complete preservation

The private same-path trial preserves all **501 nondebug sections and 2,618
relocations** in four complete objects under exactly the three import names:

| Object | Sections | Relocations |
|---|---:|---:|
| CollisionObject | 135 | 722 |
| CollisionObject near-miss aggregate | 136 | 732 |
| EcoSystem | 132 | 720 |
| EcoSystem near-miss aggregate | 98 | 444 |

Every payload byte, section flag, relocation kind, raw addend and resolved
section/offset destination is retained. The same-path proof has no filename
exclusions. Portable retained pins normalize only the four explicitly listed
complete source filename prefixes. Both EcoSystem objects need no applicable
symbol mapping.

The retained test passes **120 full strict comparisons**, including the full
1,102-byte QueryCollisions caller, both primary constructors, placement and
global lifecycle producers, both getters and the actual radius helper. Three
of these checks independently compare the exact source-extracted native
getter/helper bodies to retail; they also match the complete canonical
provider object's bytes and named relocations. The native object imports only
`__fltused` and owns the original extracted four-byte zero-filled pointer
definition, with no CRT initializer. The ten joined relocation sites are
checked across the canonical and aggregate query bodies.

Eight previous whole-object pins were independently reproduced before any
update. Only the two CollisionObject zero-storage pins change, under precisely
the three new external names; all six EcoSystem pins in the existing tree,
FilePrintf and clipper suites remain unchanged. All **26** affected existing
collision resolved partial fingerprints retain their complete extents,
position counts and digests. No partial score is relaxed.

A quoted-include audit finds only canonical EcoSystem.cpp and its near-miss
aggregate including EcoSystem.h; no other header includes it. CollisionObject
and its aggregate newly consume the narrow declarations. Final all-game
object preservation, actual link delta and publication are still required
before tracked integration.

### Native validation and limits

The executable uses the unchanged source-extracted 22-byte count getter,
24-byte radius getter and 95-byte radius helper, with actual headers and the
actual source global definition. No game helper is scripted, no instructions
are patched, and no retail code is dispatched. Complete strict equality is the
retail authority; native checks provide independent behavioral oracles.

**65,807 native cases** comprise:

- 65,536 radius cases covering every definition index and every parameter byte.
  Definitions have distinct finite integer radius ranges. An independent
  integer numerator divided by 128 supplies the expected exactly representable
  binary float, including negative radii and the 127/128 split.
- 256 count cases cover every definition index and eight count bit patterns,
  including zero, negative values, INT_MIN and INT_MAX.
- 15 null/guarded read cases independently require the exact read address,
  access type, AV exception and incomplete result. They cover receiver,
  global, table-entry and count/radius-field boundaries, including a fault
  after a preceding successful x87 load.

Every invocation checks the complete three prepared pages, all 256 definition
records and the shared pointer for unexpected writes. Ordinary cases require
successful completion and the independent expected return bits. The pointer
is zero before setup, as required by its actual source definition.

This is finite native VC6 behavior on prepared raw storage, not construction
or lifetime validation. The matrix uses masked floating-point exceptions,
round-to-nearest and 53-bit precision with exact moderate binary results. It
does not establish arbitrary floating-point values, unmasked traps, resumed
faults, threading, full QueryCollisions behavior or GetObject/shape-provider
closure. After guarded read faults the fixture resets x87 state as test
cleanup; it does not claim the transient register stack is preserved.

### Reproduction and real-link result

From the repository root, with verified `VC6_ROOT` and `MCM2_EXE`:

```powershell
$env:PYTHONPATH = '.;tests'
python -m unittest test_ecosystem_connections -v
python -m unittest test_collision_object_zero -v
```

The same-path proof, eight old-pin reproductions, 26 unchanged partial digests
and frozen mirror hashes are in `work/connections55/vegetation`. The actual-path
retained checks pass. Real game build `build-q2_5u7lt` compiles all 262 translation
units and removes precisely the three joined imports: **219 -> 216**, with no
additions. All 262 prior production objects preserve 10,704 nondebug sections
and 45,813 relocations under exactly these three names, without filename
exclusions. The four affected canonical/aggregate objects independently retain
all 501 sections and 2,618 relocations at their actual source paths.

At this slice the source-built game was still unlinked (it has linked and raced since; see [BUILDING](BUILDING.md#building-the-game-from-c)); startup, integrated menus and racing
have not been tested. The separate placement slice now supplies GetObject; its nonexact behavior
evidence and transform correction are documented independently.
