# TerrainShadow.cpp

`src/krusty2/TerrainShadow.cpp`, with the class in `TerrainShadow.h`: the
ShadowReceiver that puts a ProjectedShadow on the terrain, the terrain twin of
[D3DIMSoultreeShadow](D3DIMSOULTREESHADOW.md). RTTI, vtable and slots:
`python3 tools/find_class.py TerrainShadow`. The semantics in the source
comments are tier 3.

## Unit

No `__FILE__` xref lies in `0x00508ae0..0x0050a58f`: Terrain.cpp's last is
`0x00507b38` and Texmap.cpp's first `0x0050a6bc`. The vector set at
`0x005089a0` just before the code closes Terrain.cpp
([UNITS.md](UNITS.md#dynamic-initializers-e-and-unit-attribution)), so this code starts a unit of its own or
continues Terrain.cpp (tier 3). The file therefore has the class's name, not a
retail path; the unit manifest lists it as unnamed
([UNITS.md](UNITS.md#status)). It holds every function of
the extent in retail order: the constructor, the empty destructor
(`0x00508b70`), Attach, slots 27 to 30 and Render3D (slot 14), and the
TerrainShadow vtable. The destructor is out of line, and so is
D3DIMSoultreeShadow's, which folds into it (strong inference): the inline
`~ShadowReceiver` is the same 11 bytes at `0x004477c0`, and LINK folds an
inline body only with inline ones
([REBUILD_GAPS](REBUILD_GAPS.md#linked-data-accuracy)). The two classes'
deleting destructors fold at `0x00446890` too. Our link keeps
D3DIMSoultreeShadow.obj's copy of the destructor rather than this unit's;
which copy LINK keeps is open ([UNITS](UNITS.md#unit-layout)).

IsShadowVisible reads two local views (tier 2 from the call sites; the
canonical declarations are in VisibilityQuadTree.h and Terrain.h):
`TerrainShadowCamera` is the light camera behind `ProjectedShadow::camera`,
with its eye, look and up vectors and Camera's `focalLength`, and
`TerrainShadowCaster` is the terrain's segment cast `0x00506e90` (ret 0x18),
whose fourth argument receives the hit cell.

The `//!` tags in the source point at the entries below. Scores are strict,
relocations resolved (`tools/match_one.py`, 2026-12-07). Reproduce:

```bash
python tools/run_physics_samples.py --strict --source src/krusty2/TerrainShadow.cpp \
  --vc6-root "$VC6_ROOT" --exe "$MCM2_EXE"
```

## Functions

Only the tagged definitions have an entry; the others are exact.

### TerrainShadowVecCall

`TerrainShadowVec` has D3DVECTOR's constructors (d3dvec.inl); ProjectedShadow.h's
`ShadowVec3` has none. IsShadowVisible's expanded operators build their
results through the three-argument constructor, and where retail calls instead
of expanding (the inline budget, [INLINE_BUDGET.md](compiler/INLINE_BUDGET.md))
it calls the COMDAT copies of that constructor (`0x00404e60`), the sum
(`0x00421cb0`) and the difference (`0x00421d00`). Mode 2's far corners are
built with those calls: `TerrainShadowVecCall`, `TerrainShadowSum` and
`TerrainShadowDifference` are declared only and bound to the retail copies, and
the inline `TerrainShadowSubtractCtorCall` and `TerrainShadowAddCtorCall` build
their results through the constructor call. The sum and difference return by
value: their results are statement temporaries, which VC6 lays over the loop's
hit slots, and that gives retail's 0xd0 frame (named result locals add 0xc).

### TerrainShadowCross

The cross product parenthesises the x term's second product and both y
products, the best of its 64 groupings at both call sites: IsShadowVisible
went from 1563/3099 to 2749/3092, and its aligned instructions from 791 to 810
of 824. Only the bytes support the grouping. The 16 operand orders of the x and
y terms compile the same.

### IsShadowVisible

Slot 27 `0x00508bc0` (3087 bytes). Not exact: 2749/3092, 810 of 824
instructions aligned, 14 differing; the frame and its slots match. MATCHING.md#far-near-miss-triage
row 46 has the triage.

The shape:
- `hit`, `cell`, `right` and `up` are declared once at function scope and both
  modes assign `right` and `up`, which gives retail's temporary-then-copy
  stores and its `add ecx, 0x188` for up. Mode 2 reads lensScale once into a
  local, as mode 1 does its half size, so the scale stays on the x87 stack.
- The light camera is read through the shadow at each use
  (`TERRAIN_SHADOW_CAMERA`), as retail reloads it.
- The accumulation and the final test are macros, not inline functions: the
  two modes repeat that text, and its size is what gives the function the
  expansion budget retail shows; as inline functions the budget is used up
  before the first corner. One footprint test after the if/else shrinks the
  function to 2938 bytes (496): the inline budget needs both copies. Both
  copies fall through to one shared exit that drops the cell list and the
  vertices. The accumulation is several statements, so it is braced under
  each CastSegment test.
- Retail's frame, from the call arguments (offsets from esp after the
  prologue): screen 0xc, the mode 2 step 0x18, hit 0x24, eye 0x30, cell 0x3c,
  up 0x40, right 0x4c, code 0x58, the corners 0x5c, the near corners 0x94; the
  mode 2 sum and difference results sit at 0 and 0xc4, and 8 bytes of select
  temporaries at 0x8c. The build has all of them.

Left (the mode 1 right/up copies, the corner loads and the push order around
ProjectVertices are retail's, and the `add eax, 0x170` row pointer is gone):

- Five cross products multiply in the other operand order (+0xd7, +0xe3,
  +0xfd, +0x565, +0x573), and the mode 2 sums add in the other order
  (+0x207, +0x217).
- Retail forms the look vector's address once (`add eax, 0x17c` +0xacd, then
  `[eax + 8]`, `[eax + 4]`, `[eax]`), where the candidate reads each
  component through the full offset (+0x184, +0x180, +0x17c).

Retail's `add eax, 0x17c` before the mode 2 step is a reference
to look: a scale helper taking `const TerrainShadowVec&` gives it (3094 bytes,
51 differing instructions) but scored 1557 before the cross grouping.

2026-12-20 (census 0.979, shift-normalised 0.971): no merged tail in the
listing, so [CROSS_JUMP.md](compiler/CROSS_JUMP.md#the-rule) names no form.
The loop-close scan (a `jcc` out of a loop then a `jmp` back, PlaceNear's
do-while shape) finds retail's loop bottoms in ours (3 backward branches
each). The cross-product operand orders and the look-vector address stay as
recorded above.

### UpdateTexelSize

Slot 28 `0x005097d0` (486 bytes), exact; a calibration case. The two-mode
matrix build is ProjectedShadow::ComputeBounds'.

- Each branch owns its matrix: with one shared `projection`, VC6 cross-jumps
  the whole Multiply argument copy, where retail merges only from the final
  push. The chained stores give retail's `fst` order.
- The larger extent is an if/else over two named extents: retail's else arm
  copies extentZ into extent through edx (`mov edx, [S]; fstp st0; mov [S],
  edx`, both at [esp+0xc]) and reloads texture. An inline max(extentX,
  extentZ) by value matches too. One variable updated in place
  (`if (extentX > extent) extent = extentX;`, 121/486),
  `extent = extentZ; if (extentX > extentZ) extent = extentX;` (113) and max()
  over the two unnamed differences (104) drop the copy.
- The orthographic arm scales by the larger extent: retail's
  `fmul [esp+0x4c]` at `0x00509949` sits under the identity call's pushed
  destination and the 0x3c-byte argument block (0x40), so it reads [esp+0xc],
  the extent stored at `0x0050981b`. A reading that counted only the 0x3c took
  it for fov's home 0x10 and gave `* fov`, unset on this path; VC6 then gave
  fov extent's slot, so that body behaved the same by accident, and `extent`
  moves fov to retail's 0x10 (`tools/emu_cases/terrain_shadow_slot28.py`:
  0/600 either way; `extentX` there differs in 8/200).
- TerrainMatrixIdentityInto and TerrainMatrixMultiplyInto are the
  explicit-destination forms of `0x004a1410` and `0x004a1860` (cdecl; the
  destination is the first argument and is returned), as Math3D.h's
  `MatrixMultiply(Matrix4* out, a, b)` declares them.

### BuildShadowVertices

Slot 30 `0x00509aa0` (1788 bytes). Not exact: 1781/1788; 7 of its 518
instructions differ in the strict census, all in the two places under Left
below (515 of 518 aligned on 2026-12-02, was 296). Masked they look like
retail's, but their operands read other values (7 misreads), so the census
measures it structural. Behaviour:
`tools/emu_cases/terrain_shadow_slot30.py`, 0/800 differ; MATCHING.md#far-near-miss-triage
row 88 has the triage.

Checked against retail and equal apart from the rounding helper: the
clip-rectangle doubling, the outcode tests, the cull sign, the minDepth test,
the 0x300 vertex limit, the colour constants and the MarkUsed address (mesh +
0x144). The section records are reached through the mesh's pointer at +0x17c
(retail `mov edx, [mesh + 0x17c]; movsx edx, word ptr [edx + 2]`). Retail
rounds with the inline-asm helper of FloatToIntFistp.h, which also gives it its
ebp frame ([INLINE_ASM.md](compiler/INLINE_ASM.md#inline-asm-float-to-int-helper)).

The shape is the exact D3DIM twin's
([D3DIMSOULTREESHADOW.md](D3DIMSOULTREESHADOW.md#buildshadowvertices)): an
indexed outcode loop, so the induction pointers form after the guard (retail's
point pointer sits at .y), the corners used in place as
`(unsigned short)corner[c] + vertexBase`, and `k <= count - 3`. Retail's own
forms:
- The vertex-buffer test wraps the cell's body (no `continue`): a cell without
  vertices still reaches the `vertexCount == 0x300` check (retail's
  `je 0x0050a153`).
- The test and the transform's count go through a `data` local while the
  vertex argument reads `cell->data->vertexBuffer`. Retail compares
  [data + 0x134] in place (`cmp dword ptr [eax + 0x134], edi`), keeps data in
  eax for the count, and reloads [eax + 0x134] in each arm. Read through one
  path, VC6 keeps the pointer in a register from the test (10 bytes shorter);
  a local used only by the test is folded back into that path; the local for
  the test and the vertex argument, or for all three, does the same.
- The other reload levers: `shadow->` instead of a `projected` local,
  `vertices[vertexCount].field` instead of an out pointer,
  `indices[indexStart + triStart + n]` (retail's strength-reduced
  `lea ecx, [ecx+ecx+2]` base), the empty case after the body, and
  `(tri[2].y - tri[0].y)` as the first cross-product factor.

Left: the trivially-rejected test pairs outcodes[c1] & outcodes[c2] and tests
c0 in retail; the build pairs c0 & c1 and tests c2 (+0x31e..+0x32c). Writing
the operands in any order or grouping, `vertexBase + c`, unsigned corner or
outcode types, `!= 0`, or named i0..i2 locals (830 to 837 strict) does not
move it. One product also computes its two differences in the other order
(+0x3a6..+0x3b2). Those are the 7 differing instructions: 3 in the test and
4 in the product.

Not taken (W7 check, 2026-12-08): the product's four turn to retail's
(1785/1788; 3 differ, all in the test, and none with registers masked)
with any one of four unrelated edits from the mutation sweep: the cull
test's second product with its factors commuted, a named `outcodes[...]`
element in the reject test, or a named `sec - 1` at either of its uses.
The bytes single out none of them.

2026-12-20 (census 0.990, shift-normalised 0.983): no merged tail, so
[CROSS_JUMP.md](compiler/CROSS_JUMP.md#the-rule) does not apply. The
loop-close scan (a `jcc` out of a loop then a `jmp` back, PlaceNear's
do-while shape) finds retail's loop bottoms in ours (6 each). The reject
test's operand order stays. The four single edits above still fix only the
product, and the bytes single out none of them.
