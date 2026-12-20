# Grid1 (DrawableGridNodeSharedTextures)

Unit: [`src/krusty2/Grid1.cpp`](../src/krusty2/Grid1.cpp)
(`D:\aardvark\VC\krusty2\Grid1.cpp`, `__FILE__` `0x0056c0a0`), terrain nodes
that share their textures with their parents and build their own from tile
runs. The extent and the exact functions are in
[CARPROCEDURAL.md](CARPROCEDURAL.md). The node texture fill
[BuildNodeTexture](#buildnodetexture) (`0x0047d470`) is exact. Slot 3
[SelectTexture](#selecttexture) (`0x0047caa0`) and the block texture fill
[BuildBlockTexture](#buildblocktexture) (`0x0047d780`) sit in the unit in
retail order, tagged `//! nonmatching`. Both keep retail's calls. Beyond
register allocation, SelectTexture lacks retail's dead fourth stage-ladder
compare, which VC6 folds out of the source, and BuildBlockTexture forms the
head source pointer inside the arm, where retail forms it before the
`x & mask` test. Scores are matching bytes under
`vc6_o2_mt` with relocations resolved (213 of 1728, 228 of 1010; re-measured
2026-12-07). Emu cases: `grid_select_texture`, `grid_build_node_texture`,
`grid_build_block_texture`.

## Class

Confirmed (tier 1): RTTI `.?AVDrawableGridNodeSharedTextures@@` (type
descriptor `0x0056c078`, in Grid1.cpp's `.data` just before its `__FILE__`
string), vtable `0x00553e54` (9 slots), single base DrawableGridNode. The
constructor `0x0047c880` writes the vptr at `0x0047c90e`. It overrides slots
0 (`0x0047c930`), 2 (`0x0047c960`), 3 (`0x0047caa0`), 4 (`0x0047d160`), 6
(`0x0047d310`), 7 (`0x0047d370`) and 8 (`0x0047d420`); slot 5 is the shared
stub `0x00464e80`. Slot 2 allocates 0x5c bytes, so the class adds no fields.
Member, method and type names are provisional (tier 3).

## Data

Grid1.cpp's `.data` opens with the row tables, as each Grid*.cpp unit's does
([GRIDDRAW.md](GRIDDRAW.md#the-vector-constants)): `g_gridRow16` at
`0x0056bfa8` and `g_gridRow17` at `0x0056bfec`, which Grid1.cpp does not
read. Then come the detail unit `g_grid1DetailDistance` (`0x0056c034`,
256.0f), the type descriptors and the `__FILE__` string.

The texture use table: retail places the sizes at `0x0065b65c` and the
textures at `0x0066047c`, 0x4e20 bytes apart. 5000 entries each (strong
inference from the layout): the sizes table fills its 0x4e20-byte gap
exactly, and 5000 texture pointers end at `0x0066529c`
(`g_grid1OwnTextureCount`). Retail never bounds-checks the count.
BuildNodeTexture's staging buffer pointer `g_grid1TextureBuffer`
(`0x006652a0`) ends Grid1.cpp's `.bss`, just before Gridbase.cpp's tables.

## Header

Grid1.h's views of the shared node and terrain types:

- `Grid1BlockTexture`, the 0x2c-byte block records at
  `GridNodeExtra::blockRecords` (Griddraw.h's GridBlockRecord): +0 packs the
  texture reference (bit 0: the texture at +4, else Terrain's table; bits
  1..15: the table index, -1 for none), +4 the texture, +8 its AgeManager
  entry (slot 7 `0x0047d370` passes record+8 and tests record+0x18, the
  entry's size). Slot 4 `0x0047d160` writes `detail`.
- `Grid1NodeExtra`, GridNodeExtra (DrawableGridNode+0x3c): the node-wide
  texture at +0x08 with its packed reference at +0x0c, the node's own texture
  at +0x10, its AgeManager entry at +0x14 and the texture flags at +0x3c
  (bit 16: whole node, bit n: block n). EvictNodeTexture `0x0047ca00` hands
  the own texture back.
- `Grid1Terrain`, Terrain (src/krusty2/Terrain.h): the texture table at
  +0x544 is Terrain's `ownedObjects[]`; `0x005057d0` (ret 4) is
  `RetireOwnedObject` and `0x00505600` `AcquireOwnedObject`, Terrain.h's
  names.
- The renderer at Terrain+0x18 is the terrain's `RenderTarget`
  (`renderContext`); slot 3 caps the stage at 2 for a root node while its
  current camera's lastMoveDistance (+0x200) exceeds 0.5.

## Functions

In retail order. Compiled behind 0..63 prepended typedefs, `0x0047caa0`,
`0x0047d470` and `0x0047d780` have the same code at every count, so their
differences are not a declaration-count effect
(docs/compiler/OPERAND_ORDER.md section 2).

### SelectTexture

Slot 3 `0x0047caa0`, 1728 bytes. Near miss: strict 213 of 1728, 1708 bytes
compiled, 438 of 486 instructions aligned (re-measured 2026-12-07). Retail
keeps a zero in ebp coalesced with `block` and an unbranched fourth stage
compare; VC6 spills `block` and folds the compare. Grid1.cpp tags it
`//! nonmatching`.

Forms tried: control flow, the jump table, the case fall-through chain, the
per-block loop (nested ifs, else paths out of line), all calls and the x87
`scale` kept on the FPU stack to the final divide match. Differences: retail
keeps a zero constant in ebp that is coalesced with `block` (re-zeroed by `xor
ebp,ebp` at the loop exit and the in-loop retry), `stage` in ebx and the CSE'd
extra pointer in edx; VC6 here spills `block` (one extra frame slot, 0x14) and
caches the extra pointer in ebp. Declaring `block` without an initializer and
the loop as `for (; block < 16; block++)` produces retail's zero/ebp
coalescing (ratio 0.71) but reads an uninitialised variable, so it is not
used. The stage ladder's fourth compare (retail keeps `fcomp g*4` with no
branch after a speculative `stage = 3`) is folded away here. Reading the
terrain through the `(Grid1Terrain*)terrain` cast everywhere, and the node's
extra through `(Grid1NodeExtra*)extra` in the two texture build blocks,
instead of the Terrain()/Extra() accessors, gives retail's shrink-wrapped
pushes and most of its register choice (257 -> 63 differing instructions, 104
-> 213 strict positions; found by a greedy per-call accessor/cast search).
Casting the other Extra() uses makes it worse. The folded fourth compare comes
back (stage store hoisted above the fcomp, as retail) only with a second store
in one arm: `else { stage = 3; keep = 0; }` gives 287 strict but leaves that
store; equal arms through locals, casts, a static const, dead locals or dead
parameter stores fold. Retail's arm is empty after `stage = 3` (the `test ah,
1` falls into the join), so the branch went late while the x87 compare stayed.
Also kept with a leftover store or branch: `stage = 3; if (g*4 >= detail)
stage = 3;` (264), `if (g*4 < detail) detail = 10000.0f;` (267); folded
entirely: an empty `if`, `?:` with equal arms, a clamp of a stage 4, `block =
0`, an inline helper returning the stage (with or without the final else), a
reversed fourth compare and a local holding 3 (the reference diff: the missing
g*4.0f loads and `test ah, 1` are this compare).

Tried on 2026-12-07, none taken (strict positions against the 213 in place):

- `int stage = 3;` (or `stage = 3;`) before the chain, the chain ending in
  `else if (g*4 >= detail) stage = 3;`: 142. VC6 sets ebx to 3 at the top,
  stores ebp for stage 0 and keeps the fourth branch with a second store.
- `else { stage = 3; if (g*4 >= detail) stage = 3; }`, or with `< detail`:
  260. The compare stays but so do its `jne` and a second store, and the 3
  goes through ecx.
- The same with a stage 4 and a clamp: 260.
- `else { stage = 3; if (g*4 >= detail) keep = 0; }`, and the old `else {
  stage = 3; keep = 0; }`: 283 each, with the leftover `keep` store.
- Folded entirely (213): the conditional store written before the
  unconditional `stage = 3`, an empty body, a null statement, a goto to the
  next statement, a dead `tooFar` flag (plain or `?:`), `stage = stage`, a
  nested `?:` chain for the whole ladder, `int stage = 0;` or `int stage =
  3;` over the present chain, the compare written `detail <= g*4.0f`, a
  stage 4 before the compare and the chain ending in `else stage = 4;` with a
  clamp.
- A `do { ... } while (0)` that stores each stage before its compare and
  breaks: 149.

None reproduces retail's single store of 3 above a compare that has no
branch, so the ladder keeps the folded form. tools/decl_shift_scan.py on
the current form gives 213 at every k = 0..63, so neither the ladder nor
the spilled `block` is the symbol-arena tie-break.

2026-12-20: shift-normalised 0.886 against the census 0.910 (50 of 53
jumps on target). The gap is retail's fourth stage compare that nothing
reads; no readable source keeps a compare VC6 folds, so stays.

### BindBlockTexture

Slot 7 `0x0047d370`, exact. The record's index and own bits share one word,
read once through `extra->blocks[block]`: retail's single load (`test dl, 1`)
and its esi/edi/ebp assignment ([CARPROCEDURAL.md](CARPROCEDURAL.md)).
Grid1.cpp tags it `//! codegen`.

### BuildNodeTexture

`0x0047d470`, exact: 783 bytes, a calibration case since 2026-12-07 (before:
313 of 786; the 786 ran past the body into the alignment nop and two bytes of
BuildBlockTexture). Grid1.cpp tags it `//! codegen`. Three forms, inferred
from the bytes:

- A newly locked tile goes through its own variable (`locked`, stored to
  `tileBits[count]` and then copied to `tile`). Retail keeps the row
  (`y & 15`) in eax, the head length in edx and the run line pointer in ebx
  with a 0x834 frame; assigning the lock result to `tile` directly makes VC6
  spill the line pointer (frame 0x838). Alone 456 of 789; it is the
  copy-back lever of [MATCHING.md](MATCHING.md#source-shape-levers).
- `line` is formed before `rest` (`line = tile + row * tileStride;` then
  `rest = length - first;`). With the copy-back the two give 781 of 783;
  alone it is worse (309).
- `y` is cleared before `x`: retail stores y (`[esp + 0x1c]`, 0x0047d487)
  before x (`[esp + 0x18]`, 0x0047d48b). BuildBlockTexture stores y first
  too (0x0047d793, 0x0047d799); its source keeps x first because the order
  changes none of its bytes yet.

The tile-span test stays a subtraction (`last - first == 0`), which gives
retail's `sub ecx, edx`; the equality form becomes xor/test. Emu
`grid_build_node_texture`: 1600 runs at fpcw 0x27f and 0x7f, 0
mismatches, 0 retail faults.

### BuildBlockTexture

`0x0047d780`, 977 bytes. Near miss: strict 228 of 1010, 1010 bytes compiled,
223 of 339 instructions aligned (re-measured 2026-12-07). Retail computes the
head source pointer before the `x & mask` test and swaps the texture and
tile-size registers. Grid1.cpp tags it `//! nonmatching`.

The per-block variant (4 x 4 pixel cells, width / 4 tiles, four rows per run,
a dead `done` accumulator that retail keeps). Retail computes the head source
pointer before the `x & mask` test and reuses row * tileStride for the line
pointer; texture in edi and tileSize in esi (swapped here); its inner row
copies keep the destination in ebp/[esp+0x14]. Retail has 339 instructions to
325 here. The head source pointer (with or without a `column` local) computed
before the test is worse (144-154); `rest` before `line` gains only two bytes
(retail computes `line` first here). A declaration-order sweep found `dst`
before `src` in the head copy and `done` before `tileStride`: strict 216 ->
227, differing instructions 176 -> 158. 2026-11-28: both head pointers (source
and destination) computed before the `x & mask` test give 983 bytes and 253
of 1010 strict, but 240 differing instructions (registers reshuffled
throughout), so the gain is not structural and was not kept; the source
pointer alone there gives 979 bytes and 139.
2026-12-07 (strict of 1010 / aligned of 339; base 228/223, 1010 bytes
compiled): retail's else arm forms `column * bpp + row * tileStride + tile`
before `test edx, edx` (0x0047d960..0x0047d97a), spills the row offset
(0x0047d97c) and adds the tile to it after the head copy for `line`
(0x0047d9d8..0x0047d9e6). The forms with that dataflow all reshuffle the
callee-saved registers (texture to ebp, `out` spilled): the source pointer
named before the test 139/146, spelled `&tile[...]` in either term order or
with the sums grouped 139/146, with a named `offset` 105/154, with `line`
named before it 108/149. Forms that name the row pointer before the test
score higher but put `line` (not the source) before the test, against
retail's order, so none is kept: `line` first with the source as
`line + column * bpp` 244/279 (963 bytes; the same with the one-span arm's
sum reordered), the same with a `column` local 257/278, a named `offset`
used for both 255/274, `line` first from `offset` 238/278, `line` shared by
both arms 233/250. The node fill's levers do not carry over: the locked
tile in its own variable 224/208, with `rest` first 219/212, with `line`
first 258/263, with y cleared before x as well 260/263; y before x alone
changes nothing (retail stores y first here too). The source pointer named
before the test plus the copy-back 141/153 in all three spellings, 141/153
with y first.

2026-12-20: shift-normalised 0.445 against the census 0.524 (10 of 21
jumps on target). The head pointer placed before the test is the
code-placement difference measured above (4 jmps against 3); no new form.
Stays.
