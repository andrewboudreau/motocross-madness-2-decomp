# Game tick and profiling calibration

`Game::Tick` (0x004685d0, 683 retail bytes) is in `src/krusty2/Game.cpp`
and `HiResMeter::SetRenderContext` (0x00488440, 196 retail bytes) in
`src/krusty2/GUIManager.cpp`, each at its retail position. Both moved in
from the former `samples/game/GameTick.cpp` with their bytes unchanged. Both
are strict exact under authentic VC6 SP3 `vc6_o2_mt`, with the retail RDTSC
reads as inline assembly.

## Evidence and behavior

The complete decoded bodies establish the timer stride (0x48), raw low/high
counter words, signed 64-bit counter subtraction, and the scale at meter +0x30:
**milliseconds per counter tick**, calculated as 1000 divided by the signed
counter difference. The old float stamp declarations and inverse scale name
were incorrect. The corrected declarations are in the narrow `HiResMeter.h`;
GUIManager retains that include at the original declaration position. All 101
GUIManager calibration cases remain strict.

Tick registers `Game::Tick` once, reuses an existing timer or appends a name with
the retail 31-byte copy, and falls back to timer 49 when full without changing
the selected-timer field. The one-time registration is VC6's expansion of a
function-local static with a dynamic initialiser: a guard byte whose bit 0 is
tested and then or-ed in, and the timer index. Game.cpp writes the two out as
the file statics `gameTickTimerRegistered` and `gameTickTimer`, which compile
to the same code, so that the fixture can reset them between scenarios. It
accumulates profiling statistics and starts the
next measurement. Gameplay time comes independently from `ReadClock`, including
its unsigned 32-bit subtraction. It stores unclamped `frameTime`, overwrites the
timer peak with that frame duration, and clamps only the callback argument to
0.2 seconds. The existing opaque integer input/network parameters receive the
float's bits; they do not receive a numeric integer conversion.

Input is dispatched before testing suspension. An active tick times network,
root update, render and present, then releases detached objects and advances the
render target. It reloads callback-mutated pointers and flags at the observed
boundaries. Finally it updates the previous timestamp and handles single-frame
stepping. Calibration sets the base render context before testing QPF success,
waits for a signed accumulated QPC interval of at least one frequency unit, and
stores the scale from the two profiling-counter readings.

## Inline assembly and validation

All four retail RDTSC instructions occur in these two bodies. VC6 has no RDTSC
intrinsic, so the original source read the counter with inline assembly
([INLINE_ASM.md](INLINE_ASM.md)). The candidate does the same with four
`__asm { rdtsc }` blocks that store eax/edx into a 64-bit local. In Tick they
sit in two inline helpers, `StopHiResTimer` and `StartHiResTimer` (provisional
names). VC6 evaluates their arguments before the body, which reproduces
retail's early loads of the meter pointer and timer index. Both bodies are
strict exact: Tick 683/683, SetRenderContext 196/196.

`tests/test_game_tick_behavior.py` compiles the two units and a native fixture
that includes the same bodies, extracted from the units with
`tools/unit_source.py`. It checks that each compiled body has two
RDTSC instructions, at retail's offsets in the standalone candidate. The
fixture scripts only dependency calls, QPC/QPF, and the eight RDTSC sites, four
in retail and four in the candidate. A vectored breakpoint handler supplies
the same deterministic counter words to both, without replacing their
surrounding arithmetic. No reference instructions or dependency substitutes
enter the production game. The test also compares the entire emitted Tick body
and relocation destinations between standalone compilation and fixture
inclusion, so exposing its private cache to the fixture cannot silently change
the code being tested.

39,376 scenarios compare full Game and two HiResMeter byte states, timer-cache
state, phase durations, counter reads, results and ordered calls. A second-stamp
snapshot checks profiling updates before gameplay overwrites the peak; every
dependency event also captures phase counters and frame timestamps. Cases include
empty/full/found/cached timer registration, negative/wrapped 64-bit profiling
differences, zero/negative/NaN scale, unsigned gameplay-clock wrap, clamp
boundaries, first-tick reset, absent input/network, suspension and step flags,
callback pointer replacement, QPF failure, ignored QPC status, backward QPC
steps, carry/overshoot, zero/negative frequency and zero/negative calibration
delta. These finite scenarios do not prove all possible inputs or a functioning
game. Failed-QPC-status scenarios still supply written counter values; they test
ignored status, not behavior with uninitialized API output.

The emu case `game_tick` agrees with retail on 400 runs at control words
0x027f and 0x007f. Unicorn's RDTSC returns host time, so the case leaves the
counter-derived words out of the comparison.

Reproduce on Windows with private inputs:

```powershell
$env:PYTHONPATH='.'
$env:VC6_ROOT=(Resolve-Path work/vc6sp3-disc).Path
$env:MCM2_EXE=(Resolve-Path work/game/mcm2.exe).Path
python -m unittest discover -s tests -p test_game_tick_behavior.py -v
python tools/match_one.py src/krusty2/Game.cpp 0x4685d0 683 Tick@Game -q
python tools/match_one.py src/krusty2/GUIManager.cpp 0x488440 196 SetRenderContext@HiResMeter -q
python tools/emu_diff.py game_tick --compile -n 400 --fpcw 0x27f
python tools/build_game.py -j6
```
