# Grid1 (DrawableGridNodeSharedTextures)

Unit: [`src/reconstructed/Grid1.cpp`](../src/reconstructed/Grid1.cpp)
(`D:\aardvark\VC\krusty2\Grid1.cpp`, `__FILE__` `0x0056c0a0`). The extent,
RTTI and the exact functions are in [CARPROCEDURAL.md](CARPROCEDURAL.md).
The node texture fill `BuildNodeTexture` (`0x0047d470`) is exact (below).
Slot 3 `SelectTexture` (`0x0047caa0`) and the block texture fill
`BuildBlockTexture` (`0x0047d780`) sit in the unit in retail order with
`// Not exact` status comments. Both keep retail's control flow and calls and
differ in register allocation. Scores are matching bytes under `vc6_o2_mt`
with relocations resolved (213 of 1728, 227 of 1010). Emu cases:
`grid_select_texture`, `grid_build_node_texture`, `grid_build_block_texture`.

## BuildNodeTexture (0x0047d470, exact)

783 bytes, a calibration case since 2026-12-07 (before: 313 of 786; the 786
ran past the body into the alignment nop and two bytes of BuildBlockTexture).
Three forms, inferred from the bytes:

- A newly locked tile goes through its own variable (`locked`, stored to
  `tileBits[count]` and then copied to `tile`). Retail keeps the row
  (`y & 15`) in eax, the head length in edx and the run line pointer in ebx
  with a 0x834 frame; assigning the lock result to `tile` directly makes VC6
  spill the line pointer (frame 0x838). Alone 456 of 789; it is the
  copy-back lever of [VC6_MATCHING.md](VC6_MATCHING.md#source-shape-levers).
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

## Near misses: forms tried

Slot 3 (0x0047caa0, 1728 bytes; ~104 positions of 1740, aligned instruction
ratio 0.58): control flow, the jump table, the case fall-through chain, the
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
reversed fourth compare and a local holding 3 (s15 reference diff: the missing
g*4.0f loads and `test ah, 1` are this compare).

0x0047d780 (977 bytes; 227 of 1010): the per-block variant (4 x 4 pixel cells,
width / 4 tiles, four rows per run, a dead `done` accumulator that retail
keeps). Retail computes the head source pointer before the `x & mask` test and
reuses row * tileStride for the line pointer; texture in edi and tileSize in
esi (swapped here); its inner row copies keep the destination in
ebp/[esp+0x14]. Retail has 339 instructions to 325 here. The head source
pointer (with or without a `column` local) computed before the test is worse
(144-154); `rest` before `line` gains only two bytes (retail computes `line`
first here). A declaration-order sweep found `dst` before `src` in the head
copy and `done` before `tileStride`: strict 216 -> 227, differing instructions
176 -> 158. 2026-11-28: both head pointers (source and destination)
computed before the `x & mask` test give 983 bytes and 253 of 1010 strict,
but 240 differing instructions (registers reshuffled throughout), so
the gain is not structural and was not kept; the source pointer alone
there gives 979 bytes and 139.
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
k-scan (s22): compiled behind 0..63 prepended typedefs,
0x0047caa0, 0x0047d470, 0x0047d780 have the same code at every count, so their
differences are not a declaration-count effect (docs/VC6_OPERAND_ORDER.md
section 2).
