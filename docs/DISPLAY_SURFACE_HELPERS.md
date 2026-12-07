# Display surface setup and pixel comparison

Two complete, nonexact helpers are in
[PCVideoCard.cpp](../src/reconstructed/PCVideoCard.cpp) (retail
`PCVideoCard.cpp`) in retail order, each with a `// Not exact` status comment.
Their tests link a validation unit named `PCVideoCard.cpp` holding only the
tested definition. Semantic names remain provisional.

| Function | Retail address | Full retail / VC6 bytes | Matching positions |
|---|---|---:|---:|
| `PCVideoCard::CreateModeSurfaces` | `0x004ca520` | 116 / 124 | 26 |
| `MeanTextureChannelDifference` | `0x004cb330` | 629 / 620 | 35 |

The channel comparison's old 628-byte range ended inside a jump. Its complete
reachable CFG includes `fstp st(0)` at `0x004cb5a1` and the two-byte jump at
`0x004cb5a3` back to the unlock sequence. Eleven alignment bytes separate it
from the next function at `0x004cb5b0`. The native test proves coverage of every
byte in the corrected extent. No candidate extent is trimmed to match retail.

## Functional build review

Mode-surface creation uses the selected display mode's dimensions, depth and
buffer count. Full-screen setup compares the signed frame-chain cost with the
video-memory budget minus two 16-bit frames, then calls `CreateFlipChain`.
Windowed setup calls `CreateSystemRenderSurface`. Both receive buffer count
minus one, and any nonzero success becomes return value 1. The existing
canonical providers supply both dependencies.

`tests/test_mode_surfaces_behavior.py` compiles the actual standalone source
with VC6 SP3 and compares it against hash-pinned retail in 200,448 scenarios.
It checks full display/mode storage, callback arguments and mutations, signed
arithmetic edges and overflow behavior emitted by this compiler, ordinary
display sizes, exact budget boundaries and their neighbors, both branches and
zero/positive/negative callback results. These tests use valid mode storage;
they do not establish equivalent fault timing for malformed pointers or
partially readable objects. The candidate differs in load scheduling and
register allocation.

The channel helper locks two textures through slots 13 and 14, expands 16-bit
555 pixels when the first format is `0x22b` and 565 otherwise, and computes
the mean absolute RGB difference in units of 1/256. Dimensions and format are
read after both locks. A failed first lock returns -1 without unlocking;
a failed second lock unlocks the second texture, as retail does. Successful
calls unlock first then second. Zero dimensions retain the retail NaN result.
The candidate differs in register allocation and x87 scheduling.

`tests/test_texture_channel_difference_behavior.py` compares 144,944 native
scenarios. These cover every 16-bit first-pixel value with a distinct partner,
both expansions, nonstandard formats, zero dimensions, padded and odd byte
pitches, identical objects, both lock failures, and callbacks that change
dimensions/format or return negative unlock results. Larger 256-, 512- and
1024-square images exercise accumulation and the actual probe's image size.
The test compares result bits and ordered callbacks, complete texture object
storage, and independently verifies that pixels and surrounding guards remain
unchanged. Negative dimensions and invalid image pointers are outside this
finite validation. There are no external call dependencies; float constants
and complete function bytes are checked with resolved relocations.

Both fixtures script dependencies and map retail only inside private test
executables. They do not test actual DirectDraw surfaces, rendered images or
the source-built game's startup. Functional admission does not claim strict
byte matching.

```powershell
$env:VC6_ROOT = (Resolve-Path work/vc6sp3-disc).Path
$env:MCM2_EXE = (Resolve-Path work/game/mcm2.exe).Path
python -m unittest discover -s tests -p test_mode_surfaces_behavior.py -v
python -m unittest discover -s tests -p test_texture_channel_difference_behavior.py -v
```

## Forms tried

`CreateModeSurfaces` Session 19 (26 of 116 kept; retail keeps every mode field and the budget
load in the entry block, VC6 sinks the single-use locals): `if (!..) return
0; return 1` 21, a goto to a failure return 22, an `ok` result local 22 or
14, a budget local (first or top), split declarations, a mode pointer and
extra parentheses 26, a w * h local 6, the sum form 16. Retail has one shared
`return 1` epilogue (the system-surface test jumps back to it); a `return cond ? 1 : 0`
form gives 22 or 21 and does not share it either.
2026-12-07 (strict of 124 / aligned of 51; the canonical form is 26/29): retail
multiplies `width * height` first and keeps it (`mov edi, eax` after the first
`imul`) for the budget term; VC6 multiplies `bitDepth * height * width`, so the
budget term recomputes `width * height`, and it loads `bitDepth` and the budget
after the `hardware` test. A by-value copy of the mode record (with or without
field locals, or with the budget read first) is a block copy, 2/26 (160 bytes);
`if (!CreateFlipChain(..)) return 0; return 1;` with the system path after the
`if` 21/18 (118 bytes); a `required` local beside a budget local is unchanged.
