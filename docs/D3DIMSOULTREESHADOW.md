# D3DIMSoultreeShadow.cpp

`src/krusty2/D3DIMSoultreeShadow.cpp` with `D3DIMSoultreeShadow.h`: the
receiver that puts a ProjectedShadow on a soultree model. The unit's
`__FILE__` evidence is in
[UNITS.md](UNITS.md#physics-unit-evidence): slot 30
`0x00446f40` pushes the string `0x00568cac`, and the other methods are
contiguous members of the same class, inside the bracket from
D3DIMSoultreeMotnctrl.cpp's last xref `0x00445feb` to DebugOverlay.cpp's first,
`0x00447a67`. Its RTTI and binding evidence are in
[MATCHING.md](MATCHING.md#d3dimsoultreeshadow-binding-evidence),
and the scene getters its visibility slots call in
[SOULTREE.md](SOULTREE.md#shadow-scene-getter-connections).
TerrainShadow ([TERRAINSHADOW.md](TERRAINSHADOW.md)) is the same receiver for
the terrain.

The `//!` tags in the source point at the entries below. Scores are strict,
relocations resolved. Reproduce:

```bash
python tools/run_physics_samples.py --strict --source src/krusty2/D3DIMSoultreeShadow.cpp \
  --vc6-root "$VC6_ROOT" --exe "$MCM2_EXE"
```

## Class

`D3DIMSoultreeShadow : ShadowReceiver : GameObject` (RTTI, tier 1): vtable
`0x0055156c`, 31 slots at object offset 0; ShadowReceiver's is `0x005515ec`.
The constructor `0x00446840` (`ret 4`) forwards its one argument to the
GameObject constructor `0x00468ca0`, installs the vtable and zeroes the seven
members at +0x2c..+0x44 (tier 2 extent). Overrides (vtable_overrides.json):
slot 0 `0x00446890` (the deleting destructor, over the empty destructor
`0x00508b70`, which tears down ShadowReceiver), Render3D (slot
14, `0x00447540`), IsShadowVisible (27, `0x004468f0`), UpdateTexelSize (28,
`0x00446bf0`), NeedsShadowRender (29, `0x00446c30`) and BuildShadowVertices
(30, `0x00446f40`); slot 8 is ShadowReceiver's `0x00447780`. Attach
`0x004468b0` calls ProjectedShadow::AddReceiver `0x004daba0` with `this`.
IsShadowVisible reads the caster's +0x14c and calls `0x004fe850` on it for
its bounds. The member names are tier 3.

## Data

- `g_d3dimShadowIndexTable` (`0x005995b8..0x0059ad28`, 3000 shorts): the
  constructor fills it with 0..2999 (the loop is quoted in
  MATCHING.md#physics-reconstruction-and-verification), and Render3D passes it as the index list of its
  DrawIndexedPrimitive.
- `g_d3dimShadowVertices` (`0x00581eb8..0x005995b8`): 3000 32-byte lit
  vertices (FVF 0x1e2, the D3DLVERTEX layout) that Render3D draws with the
  index table (tier 2: the draw call, and the extent up to the index table).
  D3DIMShadowVertex's empty constructor (D3DIMSoultreeShadow.h; d3dtypes.h
  gives D3DLVERTEX one under D3D_OVERLOADS) makes the array dynamically
  initialized: `.CRT$XCU` entry 94, after the unit's vector set, is the thunk
  `0x00446820` to the bare `ret` body `0x00446830`
  ([UNITS.md](UNITS.md#dynamic-initializers-e-and-unit-attribution)). That is a strong inference: the
  entry follows the set with no gap, and the array is the only class-typed
  static left in the file.
- BuildShadowVertices' scratch (tier 2 from the code): `s_shadowPoints`, the
  light-space positions of the current mesh, grows on demand (DebugFree at
  line 0xaa, DebugMalloc at line 0xad) with `s_shadowPointCapacity`;
  `g_d3dimShadowOutcodes` (`0x0057efd4`) holds one clip outcode per vertex.
  The outcode array's size is inferred: no retail instruction or data word
  refers to `0x0057efd8..0x00581eb4`, so it runs up to the vertex array
  (0x2ee4 bytes), and 3000 entries (the vertex limit) plus 4 bytes of
  alignment is the best guess. Retail does not bound the per-vertex loop
  either, so a mesh of more than 3000 vertices would overrun it.

## Functions

Only the tagged definitions have an entry; the others are exact.

### The vector constants

`kVec3Zero`, `kVec3XAxis`, `kVec3YAxis` and `kVec3ZAxis` (tier 2):
`0x004477d0..0x004478d0` are the four VC6 dynamic initializers (`.CRT$XCU`
90-93) that many retail units have, as ProjectedShadow.cpp does. The `jmp`
thunks `$E2`, `$E5`, `$E8` and `$E11` lead to the bodies `$E1`, `$E4`, `$E7`
and `$E10`, which build (0,0,0), (1,0,0), (0,1,0) and (0,0,1) in a temporary
and copy it into the unit's own globals (their addresses are in
MATCHING.md#physics-reconstruction-and-verification). The unit never reads them: they come from Math3D.h,
whose copy-initialised `static const Vec3` constants give each unit that
includes it this set ([MECHANICS.md](MECHANICS.md#the-vector-constants)).
The include leaves the object as the unit's own four constants did (objproof
IDENTICAL).

### D3DIMShadowMatrixProduct

IsShadowVisible's product (slot 27, exact): the model's matrix times the
light camera's `screenMatrix[0]`. Reading `b` through a second name (`right`)
in `_24` only makes VC6 order the row-2 sums as retail does in slot 27: the
alias gives b's row-2 column leaves a different age
([OPERAND_ORDER.md](compiler/OPERAND_ORDER.md#12-the-leaf-age-rule)). The
other forms measured for slot 27 are under NeedsShadowRender.

### D3DIMCameraMatrixProduct

NeedsShadowRender's product: the model's matrix times the view camera's
`screenMatrix[0]`. It has the same sums and the same `right` alias as
D3DIMShadowMatrixProduct, except `_22` and `_23`, which are bracketed in
retail's sum order (`0x00446d43..0x00446d8f` in slot 29). The flat sums give
VC6's own order, which rounds differently at 24-bit precision
(`tools/emu_cases/d3dim_shadow_slot29.py`). Bracketing the other elements
costs more code shape than it fixes: their flat orders differ from retail only
by commuting one addition. Slot 27 is exact only with the flat form, so the two
products are separate inlines; retail has no out-of-line copy of either.

### NeedsShadowRender

Slot 29 `0x00446c30` (771 bytes). Not exact: 739/771.

Slot 29 is the visibility test of slot 27 (`0x004468f0`, exact) with the
render target's camera: the caster's matrix (`0x004fca80` with a null frame)
times the camera matrix at camera+0xec, written out as 16 four-term sums into a
local, then the visibility clipper's box test (`0x0052f570`) with the caster's
bounds (`0x004fe850`). Everything but the x87 operand order of the product
matches retail: in `_21` and `_24` retail multiplies `a._22` first
(`a._22 * b._21 + a._21 * b._11 + ...`, ours `a._21` first), and in `_41`
retail issues the third product before the box test's first pushes, ours after
them. VC6 orders each four-term sum by leaf age, and retail's term orders
differ between slots 27 and 29 (for `_11` slot 27 sums 12,14,13,11 and slot 29
11,12,14,13), so slot 29 has its own inline, `D3DIMCameraMatrixProduct`, which
brackets `_22`/`_23` in retail's sum order. The flat sums round differently at
24-bit precision (`tools/emu_cases/d3dim_shadow_slot29.py`).

Not taken (2026-12-19, the same one-bracket sweep): one product in
parentheses in each of `_21` (`(a._22 * b._21)`), `_24`
(`(a._22 * right._24)`) and `_41` (`(a._41 * b._11)`) gives 758 of 771
(census 0.970 -> 0.987); left is where the box test's two `push 0` fall.
The three brackets sit at different terms of their sums, which is no
pattern a person follows, and the function stays nonexact, so they are
recorded and not applied.

History (scores of slot 29): slot 27's helper with `b` read through `right` in
`_24` gave 724 (712 without); a camera local 730 (721 once `_22`/`_23` summed
as retail); the `host` local 739. That local is one more initialised local
before the product, and one or two more of any kind, dead ones included, gave
the same bytes, so the count and not the pointer is what the bytes show (leaves
are ranked by their definition index modulo 32,
[OPERAND_ORDER.md](compiler/OPERAND_ORDER.md)). Before the `_22`/`_23`
bracketing, 1, 2, 9, 10, 18, 25 or 26 extra top-of-slot locals gave 748, and the
slot was exact only with 25 top locals plus 6 inside the then shared helper
before `out->_21` (or 26 + 5), which broke slot 27. No per-element or per-term
alias of `a` or `b` (128 toggles from slot 27's form) helped without breaking
slot 27; aliases of the view (pointer, host local, inline argument) stayed at
724..730; `right` declared before row 2, a `left` alias for row 2, no alias, the
camera folded into the view reference and a per-row inline helper were all
worse. For slot 27 (elements in retail's term order, of 16): `float m[4][4]`
everywhere 8, named `_11.._44` destination 11, union destination and camera 12,
the helper without the alias 13; local declaration order, `b * a` operand
order, soultree.cpp's MatrixProduct argument convention and dummy declarations
before the types change nothing. A by-value helper copies `view` (84/938); only
`local` by value reads it in place.

2026-12-07 (slot 27 stays exact in every form; its helper is separate): `a`'s
row values read into named floats before row 2 739, before every row 725, all
sixteen up front 725, rows 1 and 2 739, row 1 before `right` 739; with 1, 2, 9,
10, 18, 25 or 26 dead top locals added to each of these (a diagnostic, not a
form to adopt) nothing passes 739, so the 748 windows are gone; the product
written in the function body without a helper 703 (with or without a `right`
alias), 719 with row 2 named; no `host` local 721 (685..693 in the body forms);
`_21` bracketed in retail's sum order 723..727, `_24` bracketed 739 (no change),
both 708..711.

2026-12-20: a typedef-prefix scan (k = 0..63 typedefs ahead of the unit,
`tools/sweep_variants.py`, 64 compiles) is flat at 739/771; shift score equals
the census (0.970). The two reversed sums are operand order; nothing new.

### BuildShadowVertices

Slot 30 `0x00446f40` (1524 bytes). Exact since 2026-11-29 (was 147/1524);
`tools/emu_cases/d3dim_shadow_slot30.py` checks it (0/800 differ).
TerrainShadow's BuildShadowVertices is its terrain twin.

The shape follows retail's loads:
- The outcode loop indexes `g_d3dimShadowOutcodes[n]` and `s_shadowPoints[n]`:
  VC6 strength-reduces both after the loop guard, as retail does; walking
  pointers set them up before it.
- The corners are read as `mesh->indices[t * 3 + c]` and used in place as
  `(unsigned short)corner[c]`; named `i0..i2` locals reverse the index
  registers.
- Each vertex component re-reads `mesh->vertices[idx]`, as retail reloads
  the vertex pointer three times; a `src` pointer spilled the mesh.
- The fill loop runs `k <= count - 3`, retail's `lea eax, [edx - 3]; jl` with
  the trip count plus one.

Retail rounds the clipped points with the inline-asm helper of
FloatToIntFistp.h (float temporaries at ebp-8 and ebp-0x14, the pointer at
ebp-0x10, `fld; mov eax, [ptr]; fistp [eax]`), which also gives the function
its ebp frame ([INLINE_ASM.md](compiler/INLINE_ASM.md#inline-asm-float-to-int-helper)); the unit
needs neither /QIfist nor a frame pragma with it. The same frame explains the
two `s_shadowPoints` loads: with ebp taken, retail reloads the pointer for
each triangle's copy, and so does VC6 here.
