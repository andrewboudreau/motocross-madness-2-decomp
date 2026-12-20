# FillTriangle.cpp

`src/krusty2/FillTriangle.cpp`: the shadow-map triangle fill that
ProjectedShadow.h declares, the edge constructor `0x00461d60` and the
rasteriser `0x00461e60`.

## Unit

Confirmed (bytes): both follow FileStream's code (`0x00460d10..0x00461d57`)
and run to `0x004624c4` with the fill's three jump tables. There is no
`__FILE__` literal and no RTTI, so the file name is ours and provisional
([FILESTREAM.md](FILESTREAM.md)).

Confirmed (bytes): `0x00461d60` holds two copies of one floor-division block
(`cmp esi, 0`, `xor edx, edx` before `idiv`), the inline-asm `FloorDivMod`
([INLINE_ASM.md](compiler/INLINE_ASM.md#shadowedgeshadowedge-0x00461d60)).
`0x00461e60` is compiled C: an esp frame, `test` zero checks and switch jump
tables.

Strong inference: the code follows Chris Hecker's integer-DDA triangle
filler ("Perspective Texture Mapping", Game Developer, 1995-96; recalled,
not checked against the published listing). The edge holds his fields in his
order and is built by a constructor; the fill sorts the corners with his
MiddleForCompare / BottomForCompare codes, picks MiddleIsLeft and runs his
two `while (Height--)` loops. A 16-bit span fill takes the place of
DrawScanLine. Names are ours (tier 3).

`ShadowEdge` is 0x1c bytes; the fill keeps three on its stack.

## Functions

### ShadowEdge constructor

`0x00461d60` (thiscall, `ret 0xc`), exact (251/251, re-measured 2026-12-07
with `tools/match_one.py`). It is a constructor: retail copies `this` to eax
on entry and returns it. The initial numerator is a named local; passed to
FloorDivMod as an expression, VC6 forms `&errorTerm` before the products
(223/251).

### ShadowFillTriangle

`0x00461e60`, 1636 bytes with the three jump tables. Near miss: strict 653
of 1636, 345 of 446 instructions aligned (re-measured 2026-12-07). The sort,
the corner plot, the edges and the loops agree; inside the three inlined span
fills (`FillSpan`, whose switch per block of sixteen pairs is the jump-table
dispatch retail has at every span) VC6 gives the cell pointer, the pair count
and the last index other registers than retail, and the inlined edge steps
(`ShadowEdge::Step`, inline at every row) follow. The doubled value `pair` is
computed after the y loads: before them it takes eax from y1 (627/1636).
Retail sets eax to 1 at both exits, though no caller reads the result.
Tried without effect: the span statement order, a reused pair count,
row/left/right or named-width signatures, reference parameters, and
ProjectedShadow's FillShortsUnrolled form (449).

Reproduce:

```bash
PYTHONPATH=. python tools/match_one.py src/krusty2/FillTriangle.cpp 0x461e60 1636 ShadowFillTriangle -q
PYTHONPATH=. python tools/match_one.py src/krusty2/FillTriangle.cpp 0x461d60 251 "??0ShadowEdge" -q
```

2026-12-20: shift-normalised 0.670 against the census 0.700 (29 of 43
jumps on target). Not a cross-jump case: the three span fills are inlined
copies that both builds keep apart; each differs only in which register
takes the block count's `lea`. No new form; stays.
