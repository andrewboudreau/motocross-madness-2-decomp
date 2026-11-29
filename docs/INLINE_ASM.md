# Inline assembly in the original source

Retail's bytes show hand-written assembly in a few functions. AGENTS.md admits
inline `__asm` there and only there. This page records the evidence for each
site, its current state and how to reproduce it. The rounding helper that 25
functions share is documented separately in
[INLINE_ASM_FLOATTOINT.md](INLINE_ASM_FLOATTOINT.md).

## Markers

These shapes come from the assembler, not from VC6 SP3 /O2:

- `cmp reg, 0`. VC6 tests a register against zero with `test reg, reg`.
- `xor edx, edx` before a signed `idiv`. VC6 extends with `cdq`.
- `rdtsc` and `bswap`. VC6 has no intrinsic for either.
- Parameters homed in their stack slots and reloaded into fixed registers.
  So is a value that the compiled code then reads back from a local.
- An ebp frame in a function that has no other reason for one. An `__asm`
  block forces the frame, and VC6 then saves ebx, esi and edi when the block
  uses them.

A frame alone proves nothing. Every site below also has at least one of the
instruction markers.

## Sites

| VA | Function | Source | State | Evidence |
|---|---|---|---|---|
| `0x004a1b00` | `TransformPoints` | src/reconstructed/MatrixUtil.cpp | strict 196/196 | `cmp edx, 0` loop test; negative byte offsets counting up to zero; hand-paired `fxch` |
| `0x00423ef0` | `GR_BitString::ReadBits` | src/reconstructed/GR_BitString.cpp | strict 125/125 | `bswap`; `cmp eax, 0`; result stored to a local that the compiled return reloads; `this` never read |
| `0x004685d0` | `Game::Tick` | samples/game/GameTick.cpp | strict 683/683 | two `rdtsc`; their stamps go through `[ebp-0xc]`/`[ebp-8]` |
| `0x00488440` | `HiResMeter::SetRenderContext` | samples/game/GameTick.cpp | strict 196/196 | two `rdtsc` around the QPC calibration wait |
| `0x00461d60` | `Group5ShadowEdge::SetUp` | src/bringup/Group5_ShadowBridges.cpp | near miss, masked 21/251, aligned 83/102 | four `cmp reg, 0`; `xor edx, edx` before `idiv`; two homed copies of one floor-division block |

### TransformPoints `0x004a1b00`

**Confirmed (bytes):** the body has an ebp frame and saves ebx, esi and edi.
It reloads every parameter from its home slot into a fixed register. Both
pointers are advanced to the end of their arrays; the byte offsets are negated
and counted up to zero (`add ecx, targetStride; add edx, sourceStride;
cmp edx, 0; jne`). The x87 sequence pairs every `fxch` with its neighbour.

**Inferred:** the loop is one `__asm` block. Two early tests are compiled C
around it (`count == 0` returns; a zero `sourceStride` takes `targetStride`).
So is a copy of `matrix` into a local, which VC6 places in the dead `count`
slot. Without that copy the score drops to 35/196.

**Emu:** `transform_points --compile -n 400` gives 0 mismatches at fpcw 0x27f,
0x7f, 0x67f and 0xe7f.

### GR_BitString::ReadBits `0x00423ef0`

**Confirmed (bytes):** the body has `bswap edx` and `cmp eax, 0`. Its ebp frame
saves ebx, esi and edi. It reads and writes the three reader globals
(`g_BitReaderWord`, `g_BitReaderBitsUsed`, `g_BitReaderCursor`) and the
low-bit mask table directly. The result is stored to `[ebp-4]` and then
reloaded into eax. `this` (ecx) is never read.

**Inferred:** the whole body is one `__asm` block that ends with
`mov result, esi`, followed by a compiled `return result;`. The
[reader notes](BITSTRING_READ.md) attributed it to assembly before this
conversion; the exact match supports that.

**Emu:** `bitstring_read --compile -n 400` gives 0 of 400 at 0x27f. The body is
integer-only.

### Game::Tick `0x004685d0` and HiResMeter::SetRenderContext `0x00488440`

**Confirmed (bytes):** these are the only four `rdtsc` instructions in `.text`.
Each is followed by stores of eax and edx to two stack words. Both functions
have ebp frames. In Tick, the meter pointer and the timer index load before each
`rdtsc`.

**Inferred:** Tick inlines two helpers, each with an `__asm` block. One stops
the profiling timer: elapsed is a float, stamp minus start times the scale. The
other restarts it with a single 64-bit store. VC6 evaluates an inline
function's arguments before its body, which explains the early loads. The
calibration has two `__asm` blocks in the function itself. The 39376-scenario
native differential (`tests/test_game_tick_behavior.py`) scripts each
`rdtsc`, retail's and the candidate's, through a breakpoint handler.

**Provisional:** the helper names `StopHiResTimer` and `StartHiResTimer`, and
their placement as file statics. Retail inlines both, so it gives no name or
home for them.

**Emu:** `game_tick --compile -n 400` gives 0 mismatches at 0x27f and 0x7f. The
emulator's RDTSC is host time, so the counter-derived words stay out of the
comparison. SetRenderContext has no emu case; the native differential covers it.

### Group5ShadowEdge::SetUp `0x00461d60`

**Confirmed (bytes):** the body has two identical floor-division blocks. Each
reloads dividend and divisor from homed slots into esi and edi, tests
`cmp esi, 0` and clears edx with `xor edx, edx` before `idiv`. The negative
branch negates the quotient, decrements it when `cmp edx, 0` finds a
remainder, and stores `divisor - remainder`.

**Inferred:** `FloorDivMod` is an inline function whose body is `__asm`, used
twice. The parameters are `int*` here; `int&` gives the same bytes.

**Remaining gap:** the compiled set-up keeps `this` in ecx where retail first
copies it to eax. That changes the registers of the two products and of the
pointer stores. Neither reordering the loads nor copying `this` into a local
moved it.

**Emu:** `shadow_fill_triangle --compile -n 400` gives 0 mismatches at 0x27f and
0x7f. The case drives SetUp through the fill.

## Survey

The scan covered every retail `.text` function outside the CRT
(0x00534426..0x00548b50) for the markers above, plus `pushfd`, `lahf`,
`jecxz`, `loop`, `xlatb`, `rcr`/`rol`, `std`/`cld` and MMX opcodes.

The sites above are the ones the bytes support. The rest fall into four groups:

- **Data decoded as code.** The rare-opcode hits inside large functions are
  jump tables or inline data. Examples: `jecxz` at 0x004ae340..0x004ae3d0,
  MMX at 0x004ad5a0, 0x00426be0 and 0x00449380, `pushfd`/`lahf` in the
  shadow fill 0x00461e60, and `xlatb`/`rol` single hits. The shadow fill was
  listed as inline assembly from docs alone. It has an esp frame, `test`
  zero checks and three switch jump tables, so it is compiled C (strong
  inference). The MMX and `cld` hit at 0x0051f600 (TrackRecordDlg slot 29) is
  unverified and probably data.
- **The FloatToIntFistp helper.** It accounts for 83 sites in 25 functions,
  including `LightManager::LightVertices` 0x0049e4a0 and its workers
  ([LIGHTEMITTER.md](LIGHTEMITTER.md)). LightVertices has no other asm; its
  remaining body is compiled C.
- **Compiler x87.** Functions heavy in `fxch` or `fop st(N)`, such as
  0x00425900 BoxCapsuleOverlap and the D3DIM transforms 0x004468f0 and
  0x00446c30, have no assembler markers. They are documented as compiler near
  misses. FastMath's `InitFastInvSqrtTable` 0x00460bb0 and `FastInvSqrt`
  0x00460c00 are compiled C and already strict
  ([CHARACTER_MOTION_BLEND.md](CHARACTER_MOTION_BLEND.md)). The Pixtrans
  blitters (0x004cdf10, 0x004cf2a0, ...) are register and ordering near misses.
- **A separate assembler module.** The perspective span loops at 0x00548b60
  and 0x00549038 lie after the CRT and have no caller in the game. They come
  from a MASM object, not an `__asm` block, and are out of scope.

Ranked for the remaining work:

1. `0x00461d60` set-up: the compiled-register gap above. Small, but no form
   found so far.
2. `0x0045ff80` RecordExceptionInfo (samples/game/RecordExceptionInfo.cpp)
   reads the stack base with `mov eax, fs:[4]` and stores it to a local
   (0x004602ef). VC6's x86 WINNT.H declares `NtCurrentTeb` as an ntdll
   function and has no FS intrinsic, so this is an `__asm` block (strong
   inference). Swapping the sample's
   `ReadCurrentThreadStackBase()` call for `__asm { mov eax, fs:[4] / mov
   top, eax }` moves it from masked 146/998 to 157/1002 (1280 of 1290
   bytes). It is not adopted yet: the rest of the 1290-byte body has 51
   instruction differences, and the change would retire the ThreadStackBase
   backend and its tests. Large effort.
3. The 25 FloatToIntFistp functions, through the shared helper
   ([INLINE_ASM_FLOATTOINT.md](INLINE_ASM_FLOATTOINT.md)). That work is
   separate from this page.

## Reproduce

```bash
PYTHONPATH=. python tools/match_one.py src/reconstructed/MatrixUtil.cpp 0x4a1b00 196 TransformPoints -q
PYTHONPATH=. python tools/match_one.py src/reconstructed/GR_BitString.cpp 0x423ef0 125 ReadBits -q
PYTHONPATH=. python tools/match_one.py samples/game/GameTick.cpp 0x4685d0 683 Tick@Game -q
PYTHONPATH=. python tools/match_one.py samples/game/GameTick.cpp 0x488440 196 SetRenderContext@HiResMeter -q
PYTHONPATH=. python tools/emu_diff.py transform_points --compile -n 400 --fpcw 0x27f
PYTHONPATH=. python tools/emu_diff.py game_tick --compile -n 400 --fpcw 0x27f
PYTHONPATH=. python tools/emu_diff.py shadow_fill_triangle --compile -n 400 --fpcw 0x27f
python -m unittest tests.test_game_tick_behavior -v
```
