# Pixtrans.cpp pixel converters

`src/krusty2/Pixtrans.h` / `Pixtrans.cpp`: cdecl helpers after
PCVideoCard.cpp's code (literal `0x004d06e9`). PCTextureMap and
ManagedTextureGroup call them. Strides are in pixels; names are
provisional.

Extent: `0x004cde20..0x004d28af` (strong inference; no `$E`). The code
before it is window code called from PCGame, with its own bss.

Exact: 36 calibration cases, plus eight more in `Pixtrans.cpp` (strict
exact, not yet calibration cases): the seven per-format downsamplers
`0x004cfaf0` (24-bit), `0x004cfc40` (8888), `0x004d0020` (4444),
`0x004d0170` (1555), `0x004d02c0` (565), `0x004d0440` (555) and
`0x004d05c0` (palette), and the keyed 24-bit to 8888 converter
`0x004cfda0`. Calibration cases include:
- The three ditherer row readers `0x004cf980`, `0x004cf9c0` and
  `0x004cfa10`.
- 565 to 24-bit `0x004cfa60`.
- The keyed 24-bit downsampler `0x004cfe70`.
- The 24-bit, 565 and 555 to palette-index converters `0x004d0aa0`,
  `0x004d0b90` and `0x004d0c40`. These call the palette's thiscall table
  getters `0x004de280`/`0x004de290`, which TextureMap.h declares.
- The format-pair dispatcher `0x004d1d20`, which returns int. Its new key is
  in the PCTextureMap and ManagedTextureGroup bindings.

Earlier cases:

| VA | Size | Role |
|---|---:|---|
| `0x004cde20` | 234 | halves 24-bit pixels (2x2 average) |
| `0x004ce190` | 641 | halves 4444 pixels (rounded 2x2 average per channel) |
| `0x004d0870` | 134 | 4444 to 8888 |
| `0x004d0900` | 204 | 24-bit to 565, dithered through `0x004cf2a0` when asked |
| `0x004d09d0` | 204 | 24-bit to 555, dithered through `0x004cf2a0` when asked |
| `0x004d0e40` | 200 | 555 to 8888; the key becomes opaque magenta |
| `0x004d0f10` | 156 | 555 to 24-bit; 555 magenta (0x7c1f) stays magenta |
| `0x004d0fb0` | 114 | 555 to 565 |
| `0x004d1030` | 114 | 565 to 555 |
| `0x004d10b0` | 150 | palette indices to 24-bit RGB (+0x10 entries) |
| `0x004d1150` | 109 | palette indices to 565 through `entries565` (+0x510); the dispatch's 8 to 565 case |
| `0x004d11c0` | 109 | palette indices to 555 through `entries555` (+0x310); the dispatch's 8 to 555 case |
| `0x004d1230` | 152 | 8888 to 4444 |
| `0x004d12d0` | 157 | 8888 to 1555, opaque at or above an alpha threshold |
| `0x004d1370` | 208 | 24-bit to 1555; the 0xRRGGBB key becomes 0 |
| `0x004d1440` | 227 | 4444 to 555; alpha below the threshold becomes a colour |
| `0x004d1530` | 187 | 4444 to 1555; alpha below the threshold becomes 0 |
| `0x004d15f0` | 228 | 4444 to 565; alpha below the threshold becomes a colour |
| `0x004d16e0` | 151 | 555 to 1555, transparent where the pixel is the key |
| `0x004d1780` | 142 | 1555 to 555; transparent pixels become the key |
| `0x004d1810` | 170 | 565 to 1555, transparent where the pixel is the key |
| `0x004d18c0` | 172 | 1555 to 565; transparent pixels become the key |
| `0x004d1b90` | 389 | dispatches downsampling by pixel format |
| `0x004d1970` | 161 | replaces 32-bit `from` pixels with `to` |
| `0x004d1a20` | 147 | replaces 24-bit `from` pixels with `to` |
| `0x004d1ac0` | 115 | replaces 16-bit `from` pixels with `to` |
| `0x004d1b40` | 74 | replaces 8-bit `from` indices with `to` |

The replacers take `from` and `to` by value (4- and 3-byte pixel structs for
32 and 24 bits) and return 1. Except in 8-bit, a pixel already equal to
`to` is first nudged off it so the colour key stays unique: the blue byte
moves up (255 moves down), a 16-bit pixel moves one step (down when its low
five bits are set). The 16-bit nudge is an if/else; a ternary makes VC6 mask
`to ± 1` to 16 bits.

The converters take `(destination, source, width, height,
destinationStride, sourceStride[, extra])`, loop rows then pixels and
return 1. What reproduces retail:

- separate row and pixel pointers, with the source row declared,
  initialised and advanced first (0x004d1230 and the 16-bit-only converters
  vary the order per function; see the source);
- channel packing written as `(c >> 4) << 12 | ...` and `(c >> 3) << 10 |
  ...`, which VC6 turns into retail's masks and factored shifts;
- `*to++` in each branch where retail keeps the two pointers apart;
- the alpha threshold reassigned in place as `(t >> 4) << 12` (it lives in
  its argument slot), and the 24-bit key's red/green bytes as locals
  declared just before the row loop;
- keys from `Pack555`/`Pack565`, now shared through `Pixtrans.h`.

0x004d1780 (Convert1555To555) copies nothing for opaque pixels: it only
clears the alpha bit of what is already in `destination` (retail
behaviour; Pixtrans.cpp tags it `//! retail-quirk`).

The palette's +0x310 and +0x510 regions are 256-entry 16-bit tables.

The downsampler `0x004d1b90` hands `levels` (the number of halvings) to a
per-format helper: palette `0x004d05c0` (with the palette), 555
`0x004d0440` and 565 `0x004d02c0` (with a filter flag), 24-bit
`0x004cfaf0`, 1555 `0x004d0170`, 4444 `0x004d0020`, 8888 `0x004cfc40`.
Each copies rows for 0 levels, halves once through a per-format halver
(24-bit: `0x004cde20`, which indexes the lower row as
`top[sourceStride]`) for 1, and otherwise halves through a temporary of the
first level's size (Pixtrans.cpp lines 1329/1350 in the 24-bit one).

The downsamplers' plain-copy paths address each row from the row index, as
[Convert24To8888](#convert24to8888) does. The downsamplers' halvers are
declared in `Pixtrans.h` and bound. 4444 `0x004ce190` is exact
([Halve4444](#halve4444)). 555 `0x004ce5f0` and 565 `0x004cea10` take a
filter flag, then the magenta key 0x7c1f/0xf81f; their packed path is inline
assembly ([Halve555](#halve555)). 1555 `0x004ce420` and palette
`0x004cee30` are near misses. The `DebugMalloc`/`delete` line numbers of the downsamplers
run from 1329 (24-bit) to 1840 (palette).

`0x004d0700` (565 to 8888, keyed) and `0x004d07d0` (1555 to 8888) are
exact. `0x004d0700` takes the row pointers from the arguments before
`Pack565(key)` (VC6 hands the dead argument slots to the locals in the
order of the arguments' first use, so the y counter lands in the key's
slot as in retail) and stores alpha 0xff in both arms; `0x004d07d0` writes
alpha with an if/else (a `?:` changes the base offset of the
strength-reduced pixel pointer).

The average colour `0x004d24d0` is exact ([AverageColor](#averagecolor)).
Near misses, in the unit in retail order and tagged `//! nonmatching`:
[Halve8888](#halve8888), [Halve1555](#halve1555), [Halve555](#halve555),
[Halve565](#halve565), [Halve8](#halve8) and
[DitherConvert](#ditherconvert). Their entries under
[Functions](#functions) hold the scores, diagnoses and forms tried.
Compiled behind 0..63 prepended typedefs, Halve8888, Halve1555, Halve8 and
DitherConvert have the same code at every count, so their differences are
not a declaration-count effect (docs/compiler/OPERAND_ORDER.md section 2).

`0x004d0d40` `Convert555To8Fast` is inline assembly (frame pointer, dead `mov eax, 0`,
`push ebp` inside the loop, `ebp` used as the loop counter) and is exact, 242/242, as a
compiled `groups = width / 8` prologue and one `__asm` block
([INLINE_ASM.md](compiler/INLINE_ASM.md#convert555to8fast-0x004d0d40); Pixtrans.cpp
tags it `//! asm`). The palette-index
converters `0x004d0aa0`/`0x004d0b90`/`0x004d0c40` (24-bit, 565, 555) dither
through `0x004cf2a0` when asked and otherwise map through the 555-to-index
and 565-to-index tables `0x004de280`/`0x004de290`.

The table getters
`0x004de280`/`0x004de290` are exact in `src/krusty2/Quantize.cpp`.
`0x004cf162` and `0x004d0000` are not function
starts: the first is mid-instruction inside the palette halver
`0x004cee30` (which runs to `0x004cf29c`), the second inside `0x004cfe70`.

## Function names

Names given from each function's behaviour (string literals, D3D/DirectDraw
method slots and arguments, callers); the address-derived names they
replace are in Git history. Tier 3 unless the entry says otherwise.

- `0x004cde20` `Halve24`
- `0x004cdf10` `Halve8888`
- `0x004ce190` `Halve4444`
- `0x004ce420` `Halve1555`
- `0x004ce5f0` `Halve555` (inline assembly)
- `0x004cea10` `Halve565` (inline assembly)
- `0x004cee30` `Halve8`
- `0x004cf2a0` `DitherConvert`
- `0x004cf980` `ReadRow24`
- `0x004cf9c0` `ReadRow565`
- `0x004cfa10` `ReadRow555`
- `0x004cfa60` `Convert565To24`
- `0x004cfaf0` `Downsample24`
- `0x004cfc40` `Downsample8888`
- `0x004cfda0` `Convert24To8888`
- `0x004d0020` `Downsample4444`
- `0x004d0170` `Downsample1555`
- `0x004d02c0` `Downsample565`
- `0x004d0440` `Downsample555`
- `0x004d05c0` `Downsample8`
- `0x004d0700` `Convert565To8888`
- `0x004d07d0` `Convert1555To8888`
- `0x004d0870` `Convert4444To8888`
- `0x004d0900` `Convert24To565`
- `0x004d09d0` `Convert24To555`
- `0x004d0aa0` `Convert24To8`
- `0x004d0b90` `Convert565To8`
- `0x004d0c40` `Convert555To8`
- `0x004d0d40` `Convert555To8Fast` (inline assembly)
- `0x004d0e40` `Convert555To8888`
- `0x004d0f10` `Convert555To24`
- `0x004d0fb0` `Convert555To565`
- `0x004d1030` `Convert565To555`
- `0x004d10b0` `Convert8To24`
- `0x004d1230` `Convert8888To4444`
- `0x004d12d0` `Convert8888To1555`
- `0x004d1370` `Convert24To1555`
- `0x004d1440` `Convert4444To555`
- `0x004d1530` `Convert4444To1555`
- `0x004d15f0` `Convert4444To565`
- `0x004d16e0` `Convert555To1555`
- `0x004d1780` `Convert1555To555`
- `0x004d1810` `Convert565To1555`
- `0x004d18c0` `Convert1555To565`
- `0x004d1970` `ReplaceColor32`
- `0x004d1a20` `ReplaceColor24`
- `0x004d1ac0` `ReplaceColor16`
- `0x004cfe70` `Downsample24To8888`
- `0x004d1d20` `ConvertPixels`
- `0x004d24d0` `AverageColor`
- `0x004d1b40` `ReplaceColor8`
- `0x004ddec0` `Build16BitTables`

Texture formats are written as their decimal bit layouts (8, 555, 565, 888,
1555, 4444, 8888); retail's 0x22b, 0x235, 0x378, 0x613, 0x115c and 0x22b8
are exactly those numbers.

## Header

### Pack555 and Pack565

Pack a 0xRRGGBB colour into a 555 or 565 pixel; the converters' keys come
from them. Each is written blue term first and casts the whole sum to
`unsigned short`, which keeps retail's per-component shifts in every
converter that inlines it. Pixtrans.h tags them `//! codegen`.

## Functions

Scores are matching bytes under `vc6_o2_mt` with relocations resolved.

### Halve8888

`0x004cdf10`, near miss: 110 of 636 bytes strict (636 with its jump table),
628 compiled; 182 of 203 instructions aligned, 0.925 masked. Pixtrans.cpp
tags it `//! nonmatching`. The 8888 halver averages colour over the 2x2
pixels with alpha set; the fourth pixel adds the third one's alpha, as in
retail.

Control flow, the count switch and the retail alpha quirk line up. Retail derives the block
pointer from x (`sourceRow + x * 2` inside the x loop) and reads the lower
pixels as `top[sourceStride]`: separate `top`/`bottom` pointers stepped by 2
in the for increment kept the upper pointer on the stack and most registers
differed (82 of 203 aligned). Retail reads the first alpha twice rather than
through a local; an `alpha0` local cost 0.23 masked. Still differs: VC6
strength-reduces the lower row to `top + sourceStride` (lea edx, [ecx+ebp*4])
where retail biases it to the alpha byte (+3) and spills it; the order of the
green/blue reads moves the upper pointer's bias (+1 green first, +2 blue
first) but not the lower one. After the last block retail increments the
count in eax (`mov eax, [esp + 0x34]; inc eax`, +0x154) and jumps past the
switch's reload to its `cmp eax, 4` (`jmp` +0x159), where VC6 increments it
in memory (`inc dword ptr [esp + 0x34]`, ours +0x14e) and falls into the
reload. Ruled out: accumulator declaration orders,
dropping the alpha1/alpha2 locals (same code), fully indexed `sourceRow[x * 2
+ k]` and `sourceRow[i + k]` forms, `bottom` declared in the loop, a
count-down x loop.
2026-12-07 (strict of 636 / aligned of 203; the canonical form is 110/182):
a local for the fourth alpha, a `!= 0` test, the third alpha through a byte
pointer and `top` at function scope give the same code. A `bottom` pointer
(`top + sourceStride`) declared with `top` or after the upper pair, or `top
+= sourceStride` before the lower pair, 61/71-78 (648 bytes); a lower-row
pointer per row (`lowerRow + x * 2`) 74/74; alpha added first in the
lower-left block 112/180. The lower-left block's reads as green, red, blue
157/138; blue, red, green 122/136; blue, green, red 372/178: 636 bytes, as
retail, but it reads blue and green before red where retail reads red,
green, blue, so the gain is positional. The lower-right block as green, red,
blue 102/145. A diagnostic that reads red and the next alpha through a
pointer to the lower-left alpha byte (`lowerAlpha[-3]`, `lowerAlpha[4]`,
which is retail's addressing) gives 207/169; nobody would write it.

2026-12-20: `tools/decl_shift_scan.py` 110 at every k = 0..63;
`tools/shift_score.py` 0.885 (8 of 14 jumps kept). Stays.

### Halve4444

`0x004ce190`, exact. Bit 0 of its last argument (always 0 from the
downsamplers) selects a packed path. As in retail, that path counts pixels
with `height` through an unsigned `!=` loop and never steps along the source
row, so each pixel of a row reads the same 2x2 block; Pixtrans.cpp tags it
`//! retail-quirk`. The path loads the four pixels as `unsigned int` in one
multi-declarator declaration; separate declarations reorder the loads.

### Halve1555

`0x004ce420`, near miss: 280 of 456 bytes strict, 458 compiled. Pixtrans.cpp
tags it `//! nonmatching`. The 1555 halver behind 0x004d0170.

The arithmetic, the >= 2 test and the packing match. Retail
reads the lower pair into locals before the first test and keeps them in frame
slots (0x10 frame), and reuses one `pixel` variable for the upper pair (read
in place, both in dx): declaring the lower pair and the reused pixel after the
accumulators gives that (55 -> 246), and `*to++ =` in both arms instead of
`to++` in the x loop increment gives retail's shared `add eax, 2` tail (280).
Still differs: VC6 here loads `source` into ebp at entry (so ebp is pushed
before the height guard and popped last) and computes the next source row in
ebp, where retail uses eax and copies it to ebp at the row head; the first
opaque pixel's zero-extended value is formed in ecx (retail: in blue's edi).
All 24 accumulator orders, the row/pointer declaration orders, char/int row
pointers, for-init pointers, count-down loops, the first arm's statement
orders (48), pixel types and 1..33 dead locals leave it at 280 or worse;
earlier: every pixel declaration order, a lower-row pointer, a 1555 bitfield
struct and an inline AddPixel1555 helper. 2026-11-28: the first arm as plain
assignments (`red = ...; count = 1;`) is unchanged (280); the block pointer
derived from x inside the loop (`top = sourceRow + x * 2`, as the 8888
halver does) gives 38/503.
2026-12-07 (strict / aligned of 143; the canonical form is 280/110): the next
source row in its own variable at the row end, `top` at function scope and a
count-down y loop give the same code; the row pointers declared in the other
order 274/110. Advancing the source row at the row head (`top = sourceRow;
sourceRow += sourceStride * 2;`, with or without a `nextRow` variable) gives
retail's 456 bytes but 75/115: VC6 then forms the next row at the row head,
retail at the row end. Both rows advanced at the head 16/115; both rows
indexed from y 27/114; the source row indexed from y (`source + y *
sourceStride * 2`) 269/117, with the next row formed by `shl ecx, 2; add ebp,
ecx` where retail has `lea eax, [eax + esi*4]`.

2026-12-20: `tools/decl_shift_scan.py` 280 at every k = 0..63;
`tools/register_web.py --all-r` web swaps on eax, ecx, edx and ebp, the spill
allocation the reason quotes; `tools/shift_score.py` 0.713. Stays R.

### Halve555

`0x004ce5f0`, near miss: 364 of 1055 bytes strict, 1033 compiled.
Pixtrans.cpp tags it `//! nonmatching`. The packed (filter & 1) pixel loop
is an `__asm` block: these are the only `push ebp; mov ebp, esp` frames among
the unit's halvers, and the loop accumulates into a zeroed local in memory
(`mov [ebp+0x1c], 0; add [ebp+0x1c], ebx; ...`), counts down with
`dec [ebp+0x24]` and moves the source pointer down a row and back with a
balanced add/sub, none of which VC6 `/O2` emits for C locals. The asm forces
the ebp frame for the whole body. The row setup and advance around it are
compiled C and match. The keyed and plain paths are compiled C too (three
`cdq; idiv`, folded `count` constants, key reloads, `unsigned short`
masking). Left: VC6 gives `sum` and `count` each other's dead argument slot
(8 bytes; declaration order and scope do not move them), and the keyed and
plain paths allocate registers differently (keyed: retail keeps `from` in
edx and reloads the key as a word; plain: retail's 16-bit loads of the four
pixels). The C packed loop scored 43. The evidence, the forms tried and the
emulation runs are in
[INLINE_ASM.md](compiler/INLINE_ASM.md#halve555-0x004ce5f0-and-halve565-0x004cea10).

2026-12-19: the plain pixels as `unsigned short` 0.499 (census was 0.569).
`tools/mutation_search.py` (all kinds) raises nothing for Halve555 or
Halve565.

2026-12-20: `tools/decl_shift_scan.py` 364 at every k = 0..63;
`tools/shift_score.py` 0.529. Stays: the asm loop's frame and the 16-bit loads
above.

### Halve565

`0x004cea10`, near miss: 367 of 1055 bytes strict, 1033 compiled.
Pixtrans.cpp tags it `//! nonmatching`. The same inline-assembly packed loop
as [Halve555](#halve555) with the 565 masks, and the same remaining
differences; the C packed loop scored 42.

2026-12-20: `tools/decl_shift_scan.py` 367 at every k = 0..63;
`tools/shift_score.py` 0.529, as for Halve555. Stays.

### Halve8

`0x004cee30`, near miss: 1129 of 1133 bytes strict. Pixtrans.cpp tags it
`//! nonmatching`. The only difference: after the keyed x loop retail
reloads the source stride before the width.

The palette-index halver. It has none of the asm markers of
Halve555/Halve565: it uses an esp frame (`sub esp, 0x48`, no
`push ebp; mov ebp, esp`), and it has no accumulators in memory and no
`dec dword ptr` counter. The search for the magenta
entry, both block loops, the key test and the >= 2 rule match, and nested ifs
reproduce retail's single `return 0` block. The keyed and plain loops are an
if/else with one `return 1` after it: with a `return 1` after the keyed loop
VC6 pushes ebp in the prologue, as an if/else it pushes ebp after the three
checks as retail does (docs/compiler/SHRINK_WRAP.md). Declaring the keyed block's
accumulators first in the x loop body gives retail's frame (0x48) and
registers; declared after the four entry copies, VC6 homed `sourceRow` in
`source`'s slot (frame 0x44) and every slot moved. The plain loop ORs the blue
term before the green one as retail does. The four 3-byte entry copies are
declared once at the top of the entries block, shared by both loops: declared
in each x loop body (in any order) they took their slots in the reverse order.
Declaring the accumulators count, red, blue, green orders the two zero stores
as retail's. Still differs: after the keyed x loop retail reloads the source
stride before the width. Updating `row` before `sourceRow`, the row steps or
`to++` in the for increments, declaring `to` before `from`, a `below` row
pointer, counting x or y down and hoisting the loop counters, pointers or
entry indices are the same or worse. So are (40 forms, all 1129) `width > x`,
the x increments swapped, `1 + sourceStride` and five spellings of the source
row step. Parentheses (all 1129): `(sourceStride * 2)` in the keyed
row step, `(count * 4)` in the three averages, a fully bracketed index
expression, `from[(sourceStride + 1)]`, `(from + sourceStride)[1]` and `*(from
+ sourceStride)`. The two differing loads are the reloads of sourceStride
(eax) and width (edx) at the keyed x loop's exit, both carried into the y
loop's head. A `stride` copy of sourceStride for the keyed branch
is propagated back to the argument (1129); an end-pointer x loop (`to < end`)
loses retail's width down-counter (225). With
`ColorMapper::GetColors` 0x004de270 bound in Pixtrans.bindings.json, the
score is 1129 of 1133 strict (it was 1121 of 1125 masked); all strict: the other
declaration orders of count/red/green/blue (1127-1129), `from += 2` in the
for step or at the end of the body, swapping `from`/`to` or the latch
statements, `count > 1` for `count >= 2` (1129), the four entry copies
declared in the y loop (1089), the four entry indices declared together
(224), the `key == -1` arm written first (152).
2026-11-28 ruler (work/tmp-audit/ruler.py, dead `g_probe[i] = n;` stores,
scored with the probe stores stripped): one to three stores at the head of
the keyed branch, at the top of the keyed y body or after its row steps,
and one at the top of the function, give retail's reload order (no other
difference); four or more there, and any number inside the keyed x loop
(after the accumulator declarations or the fourth entry copy), in the plain
loop or just before the key test do not. Retail has no store in that
region, so the lever is a memory definition in the keyed y body that no
code-neutral source supplies. Also 1129: the source row step split into two
`+= sourceStride`, both steps as `p = p + n`, `&row[n]`, `2 * sourceStride`
or through `(unsigned char*)` casts, a `keyIndex` local (unsigned char or
int) for the key store, and that store without its cast; stepping the
`source`/`destination` parameters in place of the row locals is far worse
(84 both branches, 163 keyed only).

2026-12-20: `tools/decl_shift_scan.py` 1129 at every k = 0..63;
`tools/frame_search.py` (budget 6) again finds the mapped locals in retail's
order (the gaps at 0xc and 0x2b differ); `tools/register_web.py` point swaps
only. Stays R.

### DitherConvert

`0x004cf2a0`, near miss: 276 of 1759 bytes strict, 1745 compiled; 534 of
566 instructions aligned, 0.954 masked. Pixtrans.cpp tags it
`//! nonmatching`. The inline `QuantizeChannel` rounds each channel and
hands its level back through an out-parameter, which gives retail's store of
each level as soon as it is formed (returned by value, VC6 kept the level in a
register); Pixtrans.cpp tags that helper `//! codegen`.

The Floyd-Steinberg ditherer behind the dithered
converters. Two 16.16 error rows (grown on demand,
0x00689a6c/0x00689a70/0x00689a74), each pixel rounded to the nearest 5-bit
level per channel and, with a palette, to the palette entry when it is exactly
that colour; errors spread 7/16 right, 5/16 below, 3/16 below left and the
remainder below right (retail forms that as e - 7e/16 - 5e/16 - 3e/16 with the
last term negated first, which is the same value). Checked against retail:
free/malloc lines 0x429/0x42c, width * 24 bytes, formats 0x22b/0x235 select
the 555/565 readers, the 555 palette lookup and the output packings. Shape:
retail uses the CRT abs() intrinsic (cdq/xor/sub; a ternary gave jns/neg),
stores each quantized level to its slot at once (the out-parameter
QuantizeChannel), loads the palette entry as colors[index * 3 + k] and derives
the four output row pointers and the next source row from y (`base + y *
stride`), which VC6 strength-reduces into retail's shared induction variables;
stepping separate row pointers at the end of the y loop gave 385 of 566
aligned. Still differs: where ebp is pushed, the order of the y loop's pointer
setup and its rotated loop entry jump.
2026-12-07 (strict of 1759 / aligned of 566; the canonical form is 276/534):
the difference is which value VC6 carries in edx across the y back edge.
Retail keeps `output565 - output555` there (reloaded at the loop top, hence
the rotated entry) and homes the next source row at [esp+0x14], below every
named local, reloading it in each ReadRow arm; VC6 carries the source row in
edx, so its home ranks after `y` and every other slot moves by 4. ebp is
pushed after the height test in both; only its place in the preheader
differs, so the delayed-push lever (compiler/SHRINK_WRAP.md) does not apply.
Forms, none adopted: the four row pointers in all 24 orders with
`current`/`next` before or after them and the ReadRow test before or after
them (72): the test first 73-83, the pointers in another order at most
302/527 (positional); the ReadRow dispatch written out per arm, a named
next-row local before the test or inside it, `sourceStride * bytesPerPixel`
and `y + 1 != height` 276; a hoisted `rowBytes` 267. A named row pointer
stepped at the end of the y body (`nextRow += bytesPerPixel *
sourceStride;`) is the only form that gives retail's slot for it and the
per-arm reloads (330/526), but VC6 then initialises it before the height
test (retail: after it, in the preheader) and keeps the height in edx; as a
for-clause or `while` loop 330, after an early `if (height <= 0) return 1;`
or inside `if (height > 0)` 292 (1762 bytes, a second test). Stepped at the
top of the body 1422-1424 strict but 516 aligned (the x loop lands on
retail's offsets), inside the test 143, passed as `nextRow + rowBytes` 120.

2026-12-20: a declaration-count scan (k = 0..63, each object scored with
`sweep_variants.score_target`; `tools/decl_shift_scan.py` cannot resolve its
relocations) gives 212 matching positions and 529 aligned at every k;
`tools/shift_score.py` 0.837. Stays.

### Convert24To8888

`0x004cfda0`, exact. It addresses each row from the row index
(`(unsigned char*)source + y * sourceStride * 3`), as the downsamplers'
plain-copy paths do (`(RgbaPixel*)source + y * sourceStride`); VC6 then
strength-reduces the row offsets and keeps the hoisted steps in the dead
argument slots exactly as retail does. Walking row pointers advanced by the
stride put the steps in other slots. Pixtrans.cpp tags it `//! codegen`.

### AverageColor

`0x004d24d0`, exact, with `default: return 0;`. The palette and 24-bit cases
return the same expression each: VC6 cross-jumps the 24-bit copy into the
palette case's, which is retail's layout; a shared return after the switch
lands after the 24-bit loop instead. Pixtrans.cpp tags it `//! codegen`.
