# PixelBlend.cpp

`src/krusty2/PixelBlend.cpp`: the four cdecl pixel helpers at
`0x0043b320..0x0043b7f9` that TextService.cpp's font drawing calls (declared
in TextService.h). Each is strict exact with relocations resolved
(`PixelBlend.bindings.json`).

## Unit

The owner unit is unknown. The helpers sit between CollisionPoint.cpp
(`0x0043a1e0..0x0043b320`, `__FILE__` xref `0x0043a347`) and
ConstraintMethodCollisionModel.cpp (its contact callback `0x0043b800`,
`__FILE__` xref `0x0043c7f9`), and no literal, initialiser or RTTI ties them
to either, so the file has a neutral name, not a retail path. Their roles are
decoded from their instructions (tier 1); the names are ours (tier 3).

Retail calls them from outside the unit: `0x0050b0bd` and `0x0050b0fb` call
ConvertColorToFormat, and `0x0050b338`, `0x0050b637` and `0x0050b937` the
three blends. Their constants are `0x005511e0` (1/15), `0x005511e4` (1/255)
and `0x005511e8` (31).

## Functions

### ConvertColorToFormat

`0x0043b660`, exact. Retail returns the packed value in ax, and its callers
push eax unextended (`0x0050b0d3`, `0x0050b111`) as DrawText4444's and
DrawText1555's 16-bit colour, so it returns an `unsigned short`. Alpha, red
and green share a 3-byte stack array (`[esp+8..0xa]`) while blue stays in a
register; the array reproduces that layout (tier 1). PixelBlend.cpp tags it
`//! codegen`.
