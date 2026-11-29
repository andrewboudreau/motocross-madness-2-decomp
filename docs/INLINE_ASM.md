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
- An `fs:` load other than the SEH frame's `fs:[0]`. VC6 has no FS-segment
  intrinsic.
- Parameters homed in their stack slots and reloaded into fixed registers.
  So is a value that the compiled code then reads back from a local.
- An ebp frame in a function that has no other reason for one. An `__asm`
  block forces the frame, and VC6 then saves ebx, esi and edi when the block
  uses them.
- `mov reg, 0` (imm32) and a dead register clear. VC6 clears with `xor`.
- `push ebp` inside the body with ebp then used as a counter.
- A local accumulated in memory (`mov dword ptr [ebp+N], 0; add [ebp+N], reg`)
  or counted down in memory (`dec dword ptr [ebp+N]`) inside a hot loop.

A frame alone proves nothing. Every site below also has at least one of the
instruction markers.

## Sites

| VA | Function | Source | State | Evidence |
|---|---|---|---|---|
| `0x004a1b00` | `TransformPoints` | src/reconstructed/MatrixUtil.cpp | strict 196/196 | `cmp edx, 0` loop test; negative byte offsets counting up to zero; hand-paired `fxch` |
| `0x00423ef0` | `GR_BitString::ReadBits` | src/reconstructed/GR_BitString.cpp | strict 125/125 | `bswap`; `cmp eax, 0`; result stored to a local that the compiled return reloads; `this` never read |
| `0x004685d0` | `Game::Tick` | src/reconstructed/Game.cpp | strict 683/683 | two `rdtsc`; their stamps go through `[ebp-0xc]`/`[ebp-8]` |
| `0x00488440` | `HiResMeter::SetRenderContext` | src/reconstructed/GUIManager.cpp | strict 196/196 | two `rdtsc` around the QPC calibration wait |
| `0x0045ff80` | `RecordExceptionInfo` | src/reconstructed/ExceptionHandler.cpp | strict 1290/1290 | `mov eax, fs:[4]` stored to a local (0x004602ef); VC6 has no FS intrinsic |
| `0x004d0d40` | `Convert555To8Fast` | src/reconstructed/Pixtrans.cpp | strict 242/242 | dead `mov eax, 0` / `mov ecx, 0`; `push ebp; mov ebp, eax` as the group counter; locals in dead argument slots |
| `0x004ce5f0` | `Halve555` | src/reconstructed/Pixtrans.cpp | near miss, strict 364/1055 | packed loop sums into `[ebp+0x1c]` in memory and counts `dec dword ptr [ebp+0x24]`; the only ebp frames among the halvers |
| `0x004cea10` | `Halve565` | src/reconstructed/Pixtrans.cpp | near miss, strict 367/1055 | the same loop as Halve555 with the 565 masks |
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

### RecordExceptionInfo `0x0045ff80`

**Confirmed (bytes):** inside the stack-dump `__try` the body loads
`mov eax, dword ptr fs:[4]` (0x004602ef, `64 a1 04 00 00 00`) and stores eax
straight to a local (`[ebp-0x754]`), which the compiled clamp then reads back.
That is the TIB's stack top. The function has an SEH frame anyway, so the
frame is not a marker here.

**Inferred:** a two-instruction `__asm` block, `mov eax, fs:[4]` and
`mov pStackTop, eax`. VC6's x86 WINNT.H declares `NtCurrentTeb` as an ntdll
function and has no FS-segment intrinsic, so compiled C cannot emit the load
(strong inference). Bruce Dawson's published ExceptionHandler.cpp, which the
unit's literals follow, reads the stack top with this block (external
context). Rewritten in that listing's shape, the whole body matches strictly:
`GetModuleFileName(...) <= 0` gives the unsigned `ja`, the stack-dump
`safetyzone` and `nearend` locals are spilled as retail spills them, and the
row break is `++Count % StackColumns`. One retail difference from the
listing is confirmed: the one-shot guard (0x0059af58) is a DWORD store, so it
is an `int`, not a `bool`.

**Emu:** `record_exception_info --compile -n 400` gives 0 of 400 at 0x27f,
with every probe reached (failed open, access violation, the 2048-word clamp,
row addresses, buffer flush). The case points FS at a block whose `+4` is the
scenario's stack top. `tests/test_exception_report_behavior.py` runs the
canonical object against retail in 13838 native scenarios, both faulting
SEH regions included, with each body's `fs:[4]` turned into the same
breakpoint. `tests/test_exception_report_io.py` runs the real load on the
host thread and checks the dumped words.

### Convert555To8Fast `0x004d0d40`

**Confirmed (bytes):** an ebp frame with one local and ebx/esi/edi saved; a
compiled `width / 8` (`cdq; and edx, 7; add eax, edx; sar eax, 3`) stored to
`[ebp-4]`; then `mov eax, 0` and `mov ecx, 0` in imm32 form, both dead, and a
row loop whose group loop runs between `push ebp; mov ebp, eax` and `pop ebp`
with `dec ebp; jne`. Each step reads source dwords, looks the low 15 bits up
in the table with `bl`/`bh` and stores two index dwords.

**Inferred:** the prologue is C (`groups`, `row`, `count`) and the rest is one
`__asm` block written line for line from retail. VC6 places `row` in width's
dead slot `[ebp+0x14]` and `count` in destination's `[ebp+0xc]`. The block keeps
retail's behaviour: no zero-count guard, and the next step's preload reads
bytes 4..7 past the end of the source on the last step. The C versions peaked
at 2/242 strict.

**Emu:** `convert555_to8 --compile -n 400` gives 0 mismatches at 0x27f and 0x7f.

### Halve555 `0x004ce5f0` and Halve565 `0x004cea10`

**Confirmed (bytes):** an ebp frame (`sub esp, 0x10`) in both, unlike the other
halvers. The filter-bit-0 pixel loop zeroes `[ebp+0x1c]` per pixel, adds four
masked terms of each row's dword into it (`add [ebp+0x1c], reg`), adds the
lower row's terms in ebx, averages and stores a word, and counts with
`dec dword ptr [ebp+0x24]; jne`. The loop moves esi down a row with
`add esi, [ebp+0x20]` and back with `sub esi, [ebp+0x20]`.

**Inferred:** that loop is an `__asm` block; the row setup and advance and the
keyed and plain paths are compiled C. With the block in place the setup and
row advance match byte for byte (43 and 42 strict before, 364 and 367 after).

**Inferred (bytes), the keyed and plain paths are compiled C, not asm:** the
keyed path divides with `cdq; idiv ecx` three times behind `cmp ecx, 1; jl`
(`count >= 1`), folds the first `count++` to `mov ecx, 1`, reloads the key with
`mov bx, [ebp+0x24]` after every branch, spills the two lower pixels as words
and reloads them as dwords masked with `and edx, 0xffff`, and advances its rows
with strength-reduced `lea` into dead argument slots. The plain path sums with
`lea esi, [edi+esi+2]` and `lea eax, [eax*8+2]` and spills a pixel into the dead
key slot. Its `mov r16` loads masked later with `and r, 0xffff` are what VC6
emits for `unsigned short` locals (the candidate's keyed path shows the same),
so retail's plain pixels were probably `unsigned short`. Halve565 has the same
markers: three `idiv`, `cmp ecx, 1`, the key reloads and four `and r, 0xffff`
in the plain path.

**Remaining gap:** VC6 homes `sum` in the key slot `[ebp+0x24]` and `count` in
sourceStride's `[ebp+0x1c]`, the reverse of retail (8 bytes). These do not move
them: declaring them at the function top, the branch top, in the row loop,
around `from`/`to` or in a block around the asm, `int` against `unsigned int`,
and the asm's use count. Declaring `count` in the asm's own block loses 28
bytes. The keyed path keeps `from` in eax where retail uses edx and loads the
key as a dword. In the plain path, `unsigned short` pixels give retail's word
loads but make the candidate 5 bytes longer (360/1060): VC6 still folds
`(((red >> 5) << 5) | (green >> 5)) << 5` into masked shifts, where retail
shifts step by step. These forms did not help either: the key as `int` or
`short`, `from`/`to` at function scope, row pointers computed from `y`, `from`
advanced in the `for` header, else blocks, and inline pack helpers. Splitting
the pack as `int out = (red >> 5 << 5 | green >> 5) << 5; ... out | blue >> 5`
scores 373, but it is not plausible source, so it is not kept.

**Emu:** `halve555` and `halve565 --compile -n 400` give 0 mismatches at 0x27f
and 0x7f; both cases cover all three filter paths.

### Group5ShadowEdge::SetUp `0x00461d60`

**Confirmed (bytes):** the body has two identical floor-division blocks. Each
reloads dividend and divisor from homed slots into esi and edi, tests
`cmp esi, 0` and clears edx with `xor edx, edx` before `idiv`. The negative
branch negates the quotient, decrements it when `cmp edx, 0` finds a
remainder, and stores `divisor - remainder`.

**Inferred:** `FloorDivMod` is an inline function whose body is `__asm`, used
twice. The parameters are `int*` here; `int&` gives the same bytes.

**Remaining gap:** the compiled set-up keeps `this` in ecx where retail first
copies it to eax (`mov eax, ecx`, then `mov [ebp-4], eax` after the first
load). That changes the registers of the two products and of the pointer
stores. The set-up is compiled C, not more asm: its loads are scheduled
between the pushes, and the registers they fill feed the following
instructions. The strict-exact HiResMeter::SetRenderContext
(src/reconstructed/GUIManager.cpp) has the same copy-then-home of `this`
(`mov ebx, ecx; ... mov [ebp-4], ebx`), but there a call comes before the asm.

Forms tried, masked 15..28 of 251 or 252:
- reordered loads, or `dy` or `errorAdjDown` first;
- a `y` local, `count == 0`, if-blocks, declarations at the top;
- a member or non-static inline, `this->`, a point struct, a start pointer;
- a full edge local;
- the asm written out twice in SetUp, with C locals (20/252) or members (23/255);
- assignment-in-test forms.

`count = points[end * 2 + 1] - points[start * 2 + 1]` scores 195/251 masked,
but only because the lengths line up: the candidate still homes ecx and
subtracts a reload where retail subtracts the register, and aligned falls to
82/102. It is not kept.

**Emu:** `shadow_fill_triangle --compile -n 400` gives 0 mismatches at 0x27f and
0x7f. The case drives SetUp through the fill.

## Survey

The scan covered every retail `.text` function outside the CRT
(0x00534426..0x00548b50) for the markers above, plus `pushfd`, `lahf`,
`jecxz`, `loop`, `xlatb`, `rcr`/`rol`, `std`/`cld` and MMX opcodes.
A byte scan of `.text` before the CRT for `fs:`-prefixed moves and pushes
with a nonzero offset finds only 0x004602ef. The twelve other hits decode
as a `0x64` operand byte of the instruction before them (`[esi+0x64]`,
`push 0x56a364`, ...).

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
  remaining body is compiled C. Written with the helper alone it is strict exact
  (513/513), so all 25 now use it.
- **Compiler x87.** Functions heavy in `fxch` or `fop st(N)`, such as
  0x00425900 BoxCapsuleOverlap and the D3DIM transforms 0x004468f0 and
  0x00446c30, have no assembler markers. They are documented as compiler near
  misses. FastMath's `InitFastInvSqrtTable` 0x00460bb0 and `FastInvSqrt`
  0x00460c00 are compiled C and already strict
  ([CHARACTER_MOTION_BLEND.md](CHARACTER_MOTION_BLEND.md)). The Pixtrans
  blitters (0x004cdf10, 0x004cf2a0, ...) are register and ordering near misses;
  only Halve555, Halve565 and Convert555To8Fast (sites above) have asm markers.
- **A separate assembler module.** The perspective span loops at 0x00548b60
  and 0x00549038 lie after the CRT and have no caller in the game. They come
  from a MASM object, not an `__asm` block, and are out of scope.

Ranked for the remaining work:

1. `0x00461d60` set-up: the compiled-register gap above. Small, but no form
   found so far.
2. The 25 FloatToIntFistp functions, through the shared helper
   ([INLINE_ASM_FLOATTOINT.md](INLINE_ASM_FLOATTOINT.md)). That work is
   separate from this page.

## Reproduce

```bash
PYTHONPATH=. python tools/match_one.py src/reconstructed/MatrixUtil.cpp 0x4a1b00 196 TransformPoints -q
PYTHONPATH=. python tools/match_one.py src/reconstructed/GR_BitString.cpp 0x423ef0 125 ReadBits -q
PYTHONPATH=. python tools/match_one.py src/reconstructed/Game.cpp 0x4685d0 683 Tick@Game -q
PYTHONPATH=. python tools/match_one.py src/reconstructed/GUIManager.cpp 0x488440 196 SetRenderContext@HiResMeter -q
PYTHONPATH=. python tools/match_one.py src/reconstructed/ExceptionHandler.cpp 0x45ff80 1290 '?RecordExceptionInfo@@YAHPAU_EXCEPTION_POINTERS@@PBD@Z' -q
PYTHONPATH=. python tools/emu_diff.py transform_points --compile -n 400 --fpcw 0x27f
PYTHONPATH=. python tools/emu_diff.py record_exception_info --compile -n 400
PYTHONPATH=. python tools/emu_diff.py game_tick --compile -n 400 --fpcw 0x27f
PYTHONPATH=. python tools/emu_diff.py shadow_fill_triangle --compile -n 400 --fpcw 0x27f
python -m unittest tests.test_game_tick_behavior -v
python -m unittest discover -s tests -p 'test_exception_report*.py' -v
```
