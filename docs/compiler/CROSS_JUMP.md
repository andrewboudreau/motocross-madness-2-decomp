# VC6 SP3 cross-jumping

VC6 `/O2` merges identical instruction sequences that end at the same place
(the same join block, or a return). This is cross-jumping, or tail merging.
One copy survives. Each other copy is cut down to the part that differs and
ends in a `jmp` into the survivor. A cut copy can still hold its own `lea`
or `push`. Which copy survives decides the block layout. It can also decide
the scheduling: in a cut copy the stores cannot sink past the shared
pushes.

The rules below were measured on 2026-12-19 with `vc6_o2_mt`
(`tools/compile.py --profile vc6_o2_mt`) on about 100 synthetic functions,
disassembled from the objects. In the probes, `h(k)` marks arm k and the
duplicated tail is `g(7)` or `u(g, 4)`. Ten of them are in
[tests/fixtures/vc6_cross_jump.cpp](../../tests/fixtures/vc6_cross_jump.cpp).
`tests/test_vc6_cross_jump.py` compiles that file with VC6 and checks
which copy survives in each one. The other probes were scratch units and
are not committed; their letters are listed in the table so that the
shapes can be told apart.

## The rule

| Source shape | Copy that survives | Probes |
|---|---|---|
| Early `return` arms whose tail (`g(7); return -1;`) is also the function's last return: the same value, or a void function | none; every arm keeps its own copy and epilogue | SameValueReturns (A, B, C, C2, C3, H, L, V2) |
| A bare `if (x) return v;` with v the function's final return value | none; it becomes a conditional jump to the final return | Y1, Y3 |
| The same with v another value | each keeps its own inline return | Y2, Y4 |
| Early returns of a value other than the final one, or arms that `goto` a label that nothing falls into | the last copy in source order; the earlier copies keep their differing head (`push 1`) and jump forward | OtherValueReturns (D, E, F, G, M, P, Q, Cn, KN, RG, V3, W4) |
| if / else-if / else arms ending in the same statements before a join | the last arm's copy; arms that match only each other, and not the last arm, are not merged (a small join is then copied into each of them) | AllArmsAlike, LastArmDiffers (J, K, KG, N, O, Dv, K3) |
| Identical whole return blocks reached by fall-through (an if-then, outside a loop) | both; they are kept apart | W1, W2 |
| Identical whole blocks reached by a branch (a loop exit, a `jne` target) | the copy written last in the source, wherever it is laid out | LoopExitSkipFirst, LoopExitEndFirst (Sa, Sb, Sc, W3, L1, L2, R3, X1, X2, RA) |
| An else-if chain of cases `{ head; if (!call(...)) goto failed; }` that meets at a block with code | the first case; the later cases jump back into it | ChainMeetsCode, ChainNoJump (CG, CN, G1, G2, H1-H3, I1, I2, I4-I7, I9, I12-I17, I19-I24, I26, J1-J5, K1-K3) |
| The same chain where the cases meet at an explicit jump: a `goto join;` after the chain, inside its block | the last case; the earlier cases jump forward | ChainMeetsJump (I18) |
| The same chain with `return 0` for `goto failed` | the last case, but each case keeps its own failure exit (`jne ok; ret`) | ChainReturns (CR, G4) |
| The same chain with success written `if (call(...)) goto ok;` and a closing `goto failed;` | the last case, each with its own failure epilogue | G3 |
| The chain as the then-arm of an if with a non-empty else, or followed by a test that VC6 folds on the chain's paths (`int s = 0; ... if (s) h(13);`) | the last case | I3, I8, I10, I11, I25, J6, J7, J8 |

Layout and survivor are decided separately. `if (o == 0 || o == 1) { S }
else if (o == 2) { E }` and `if (o != 0 && o != 1) { if (o == 2) { E } }
else { S }` give the same layout (E's block first). But the loop in S
leaves to E's `return -1` in the first form and to S's own copy in the
second: the copy written last survives (LoopExitSkipFirst,
LoopExitEndFirst). In a plain if/else the layout follows the source order
too (RA against RB, RC and RD).

An inline helper can change the if-conversion (`lea` against `je`) in one
copy. The copies then differ and are not merged (V8, V9).

What is inferred, not measured: the chain rows look like one rule. When
the arms meet at an empty jump block (the trailing `goto join;`, an else
arm's jump, a `return 0` epilogue), VC6 keeps the last arm's copy. When
they meet at a block with code, it keeps the first. Nothing here shows the
compiler's internal order.

## Using it

Before trying spellings, read which copy retail keeps and where it is laid
out, find the row that gives that copy, and look for the source form the
row names. The rows only say which copy survives. A form that the row
names still needs the bytes to single it out
([MATCHING.md](../MATCHING.md)).

- PCTextureMap::CreateSurface `0x004c69c0`, near miss. Its non-mip
  format chain keeps the last case's call and its mip chain the first.
  Ending the non-mip chain in `goto created;` with the label on the next
  statement (the "explicit jump" row) gives all 2033 bytes, and no other
  measured form keeps retail's shared `failed` block. That jump goes to
  the next statement, a no-op a person would not plausibly write, so it is
  recorded, not applied ([PCTEXTUREMAP.md](../PCTEXTUREMAP.md#createsurface)).
- PCVideoCard::ProbeNonLocalTextureMemory `0x004ca5a0`, exact. The failed
  arm has its own copy of the failure tail instead of a `goto` to the
  closing copy. This fits the first row: an early copy of the final return
  is kept apart ([PCVIDEOCARD.md](../PCVIDEOCARD.md#pcvideocardprobenonlocaltexturememory)).
- FileStream::Seek `0x00461340`, near miss. The loop's failed read joins
  a `return -1` copy (the branch-target row). Retail joins the skip
  block's own copy. By the row, its source had the SEEK_END block before
  the skip block (inferred). With
  `if (origin != SEEK_SET && origin != SEEK_CUR) { if (origin == SEEK_END) ... } else { skip }`
  the jump is retail's (645 of 702, from 644), but the origin/offset
  register swap stays. That form is harder to read, so it is recorded but
  not applied ([FILESTREAM.md](../FILESTREAM.md#seek)).
- FileStream::Read `0x00461640`, near miss. The two decoded reads end in
  identical return blocks, and VC6 keeps the one written last.
  Retail keeps the buffered read's copy, which comes first. The forms
  that move the buffered read after the other one keep VC6's choice
  or change the layout (50 of 678)
  ([FILESTREAM.md](../FILESTREAM.md#read)).
- UIDialog::ReadDialogResource `0x0046a920`, near miss. Its frame differs
  first. The three sound load sites follow none of the rows; a synthetic
  copy of the sites is not merged at all
  ([GAMEUI.md](../GAMEUI.md#uidialogreaddialogresource)).
- TreeTreeQueryNodes `0x004280e0`, near miss. Its leaf arms join the box
  arm's recursion tail in retail. Writing the leaf arms first gives the
  same code; one shared `hit` is worse
  ([BOUNDINGBOXTREE.md](../BOUNDINGBOXTREE.md#treetreequerynodes)).
- KrustyBike::UpdateRiderPose `0x0048eea0`, near miss, 609 -> 1396 of
  2920. Retail's trick-chain cases each end `je skip; jmp call` into one
  StartAltTrick call after the last case: the "last arm's copy" row, so
  each case had its own call. Those calls, with the two advance calls
  written in both arms of the pending-trick test, give retail's polarity
  and its else block after the advance; the shared inline predicate does
  not. The head-turn arms still merge the other way
  ([KRUSTYBIKE.md](../KRUSTYBIKE.md#updateriderpose)).
- KrustyBike::SendStateDelta `0x00492ad0`, near miss. The record and
  network tests meet at the delta code, a block with code, so the rule
  keeps the first full-send copy, as VC6 does with per-arm copies; retail
  keeps the end block. The rows that keep the last copy need a jump block
  or a folded test after the arms, which this code does not have
  ([KRUSTYBIKE.md](../KRUSTYBIKE.md#sendstatedelta)).
- KrustyBike::FindPlacement `0x00491d10`, near miss. Both builds home the
  shared query-call tail in the tag case; the nationals call joins another
  copy because its pushes are scheduled differently, not because another
  copy survives ([KRUSTYBIKE.md](../KRUSTYBIKE.md#findplacement)).
- RaceSound::RefillStream `0x004e4d10`, near miss. The un-merged
  `sampleOffset = rest` store is a register choice: the two copies differ,
  so there is no survivor to choose
  ([RACESOUND.md](../RACESOUND.md#forms-tried)).
- VisualCue::Tick `0x0048b100`, near miss. Retail's hides follow the first
  row (each early `return 1` keeps its epilogue); the merges in the build
  follow from the zero register
  ([KRUSTY3DOBJECTS.md](../KRUSTY3DOBJECTS.md#visualcuetick)).
- CacheTexture::CopyMipLevels `0x005102d0`, near miss. The one `return 0`
  is reached only by branches; the rule names no layout for it, and every
  placement has been compiled
  ([TEXTURECACHEPAGE.md](../TEXTURECACHEPAGE.md#forms-tried)).

## Reproduce

```bash
export VC6_ROOT="$(pwd -W)/work/vc6sp3-disc"
PYTHONPATH=. python tools/compile.py tests/fixtures/vc6_cross_jump.cpp -o work/cross_jump.obj --profile vc6_o2_mt
PYTHONPATH=".;tests" python -m unittest discover -s tests -p test_vc6_cross_jump.py -v
```
