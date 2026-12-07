# D3DIMSoultreeShadow.cpp

`src/krusty2/D3DIMSoultreeShadow.cpp` with `D3DIMSoultreeShadow.h`. The
unit's `__FILE__` evidence and bracket are in
[ORIGINAL_UNITS.md](ORIGINAL_UNITS.md#physics-unit-evidence), its RTTI and
binding evidence in
[PHYSICS_VALIDATION.md](PHYSICS_VALIDATION.md#d3dimsoultreeshadow-binding-evidence),
and the scene getters its visibility slots call in
[SHADOW_SCENE_GETTER_CONNECTIONS.md](SHADOW_SCENE_GETTER_CONNECTIONS.md).

The `//!` tags in the source point at the entries below. Scores are strict,
relocations resolved. Reproduce:

```bash
python tools/run_physics_samples.py --strict --source src/krusty2/D3DIMSoultreeShadow.cpp \
  --vc6-root "$VC6_ROOT" --exe "$MCM2_EXE"
```

## Functions

Only the tagged functions have an entry; the others are exact.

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

History (scores of slot 29): slot 27's helper with `b` read through `right` in
`_24` gave 724 (712 without); a camera local 730 (721 once `_22`/`_23` summed
as retail); the `host` local 739. That local is one more initialised local
before the product, and one or two more of any kind, dead ones included, gave
the same bytes, so the count and not the pointer is what the bytes show (leaves
are ranked by their definition index modulo 32,
[VC6_OPERAND_ORDER.md](VC6_OPERAND_ORDER.md)). Before the `_22`/`_23`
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
