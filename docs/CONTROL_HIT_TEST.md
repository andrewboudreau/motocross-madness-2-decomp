# Menu control pixel hit tests

## Identity and complete bodies

`UIButton::ContainsPoint(POINT,int)` and
`UIMultiState::ContainsPoint(POINT,int)` supply primary virtual slot 28 of
retail tables `0x00552ce0` and `0x00553210`, respectively. RTTI binds both
primary tables to offset zero. The canonical GameUi object demands both named
providers. The existing strict `UIControl::HitTest` at `0x004709f0` (122 bytes)
invokes slot 28 at `0x00470a50`; its whole source body remains strict.
The method names and original translation-unit ownership remain reconstructed.

The complete UIButton body is `0x004734c0..0x00473621` (**354 bytes**), including
three `ret 12` instructions at `0x004735ff`, `0x0047360e` and `0x0047361f`.
Fourteen NOPs follow. UIMultiState spans `0x00478e10..0x00478f58` (**329 bytes**),
with returns at `0x00478f36`, `0x00478f45` and `0x00478f56`, followed by seven
NOPs. All decoded branch destinations remain inside their respective complete
bodies. Neither body registers an EH frame or allocates memory. Earlier sample
headlines used the candidate sizes as denominators; those did not describe the
complete retail extents.

Both bodies cache the global target's pixel format, perform the Windows
rectangle test, scale local coordinates, obtain state texture -1, lock the
system surface, compare its pixel with the descriptor color key, then unlock.
Only a zero Lock result succeeds. The state argument is unused. UIButton copies
the rectangle before the API call; UIMultiState passes its member rectangle and
reloads its origin afterward. The latter distinction matters under mutation.
The descriptor's size is the only initialized field supplied to Lock.

The 8-bit branch reads one byte and compares the low key byte. **Every non-8
format reads a WORD**, even formats whose byte-count helper returns three or
four. Signed pitch arithmetic uses the original integer division. Unknown
formats can produce a divide-by-zero fault after a successful lock. Unlock's
result does not change the computed opacity; a fault or thrown callback does
not introduce cleanup absent in retail. The texture's surface is reloaded for
Unlock, so a callback can change the release receiver.

## Functional build review

`src/krusty2/gameui.cpp` contains the two unchanged complete readable
candidates, at their retail positions and tagged `//! nonmatching` (until 2026-11-28 in `samples/ui/`, included by the aggregate `samples/ui/GameUiNearMisses.cpp`; the move kept every score and resolved digest). VC6 SP3 `/O2 /GR /GX /MT` emits **328 bytes with 256 matching
positions** for UIButton and **303 bytes with 231 matching positions** for
UIMultiState, against the full 354/329-byte retail bodies. Neither is strict.
Register allocation and return-block placement differ. Their gameui.cpp
ownership is strong inference (both lie inside the contiguous run between
gameui.cpp `__FILE__` loads; neither loads the name itself); this is bounded
functional evidence, not a claim of byte identity.

When the bodies were still samples, the aggregate `GameUiNearMisses.cpp`
included the same source rather than maintaining duplicate bodies. A private before/after VC6 proof against
`7156bd98` preserves all **350 emitted functions and 732 nondebug sections**,
including data, initializers, EH information, complete bytes and named
relocations. The sole excluded storage is the independently checked
`__FILE__` string for the private baseline filename versus the original
aggregate filename. Neither extracted body uses that string. Local compiler
label spellings are normalized to section identity plus offset. Reproduction
and the exact report are retained in ignored
`work/ui-hit33/check_extraction.py` and `extraction-proof.json`.
An independent same-path comparison with the saved pre-extraction audit object
also preserves **all 733 nondebug sections and 3,912 relocations**, with no
filename exception: `work/ui-hit33/review_same_path.py` and
`same-path-preservation.json`. Defined relocation destinations are compared by
section identity and offset.

The standalone's only external requirements are the existing
`PixelFormatBytesPerPixel`, `g_TrackGame`, USER32 `PtInRect`, and CRT `__ftol` /
`__fltused`. There are no constructors, EH funclets, or initialization sections
in this object. The retained test compiles and proves these complete canonical
helpers strict, then executes source-derived copies in the native fixture:

| Helper | Retail VA | Complete bytes |
| --- | --- | ---: |
| UIControl::GetStateTexture | `0x00471fa0` | 36 |
| UIMultiState::GetStateTexture | `0x00478810` | 66 |
| UIAnim::GetCurrentTexture | `0x00472f90` | 20 |
| PixelFormatBytesPerPixel | `0x00511970` | 78 |

The first two copies have private nonvirtual names to isolate their existing
bodies; each copy independently passes the same strict full-body comparison.
The fixture also verifies all 39 bytes of the linked authentic CRT `__ftol`
against retail before using that implementation. This proves conversion code
identity rather than replacing it with host-language casts.

## Native evidence and limits

`tests/test_control_hit_test_behavior.py` builds the actual standalone candidate
as a separate object and compares it with the hash-pinned retail image in
**2,780 native scenarios**. It checks both complete CFGs, all six direct calls,
eight indirect call sites, primary-vtable roles, the complete caller, source
layouts, provider/import closure, and unchanged candidate/aggregate output.

The fixture observes PtInRect through a private executable IAT hook while
calling the real Windows API. The mapped retail IAT uses the same observer.
The six retail direct call sites are validated before private replacement:
four execute the identical authentic CRT converter, and two execute an observer
that calls the real strict pixel-format helper. Virtual GetStateTexture uses
an observer around the actual strict texture/animation helper chain. COM Lock
and Unlock are scripted ABI boundaries; only initialized descriptor input is
observed. Retail mapping and all instrumentation are validation-only.

Each boundary and final result compare whole control, dialog, game, target,
texture, animation, frame, state-table, pixel-buffer and surface storage, global
pointer identity, callback order/arguments/results, initialized descriptors,
floating-point status and exception information. Cases include rectangle edges,
transparent/opaque pixels, distinct byte/WORD keys, seven formats, nine signed
pitches, source/control-storage aliasing, nonuniform pixels with independent
coordinate/stride oracles, scale/rounding combinations, zero/infinite/NaN scales,
Lock/Unlock status values, null dependencies, sound frames, selected/focused
state, callback mutations and throws at every reached boundary. Independent
assertions cover successful opacity, rectangle rejection, lock failure,
ignored unlock failure, invalid pixel reads and divide-by-zero while a lock
remains held.

These are finite scripted surfaces and source-helper integration tests. They
do not exercise a real DirectDraw surface, actual GUI lifetime, concurrent
mutation, complete menu navigation or physical display/input behavior. No
cleanup or bounds validation is added to production to make these cases pass.

Before the game linked, the isolated real link `work/game-build/build-rl5ao1p1`
compiled all 227 translation units and removed exactly these two missing names:
337 to 335, with no added unresolved symbols. Source, header and configuration
hashes bind the report to this composition.

```powershell
$env:VC6_ROOT = (Resolve-Path work/vc6sp3-disc).Path
$env:MCM2_EXE = (Resolve-Path work/game/mcm2.exe).Path
$env:PYTHONPATH = '.'
python -m unittest discover -s tests -p test_control_hit_test_behavior.py -v
```

## Forms tried

Retail keeps the 8-bit result in edi and the 16-bit one in memory, tests
Unlock's result and returns separately when Lock fails. UIMultiState tests
its own area in place, without UIButton's RECT copy, which gives retail's
0x84 frame and head; the rest of its differences are UIButton's. Scores are
UIButton's strict positions (of 354) unless they name UIMultiState (of 329).

- Ternary, separate-result and goto forms keep the result in memory; an
  early return on Lock failure, an empty `if (Unlock)` and an inline
  unlock-and-return helper compile the same, and an Unlock and return in
  each format branch (cross-jumped) puts the result in ebp (76/323). A
  `result = opaque` copy before Unlock (returned once or from both arms of
  the Unlock test, or as `Unlock ? opaque : opaque`) is propagated away.
- 256 or worse in a 20-form sweep: an explicit `else opaque = 0` in the 8-bit
  test (246), `opaque = byte != key`, `else if` and `format == 8 &&` chains,
  crossed with a `result` copy, an ignored Unlock result and an
  `Unlock(0) != 0` test. Also 256: a shared `goto failed` for Lock and
  Unlock, an `int result = opaque` copy, Unlock without the if,
  `Unlock() == 0` with two returns, `if (!Unlock) return`,
  `return Unlock ? opaque : opaque`, a `format == 8 &&` pair, an empty
  then-arm and a second `if (format != 8)` test instead of the else (the same
  code). The inverted `format != 8` test and a switch on format give 245, a
  ternary condition 249 and Unlock and return inside the 8-bit arm 219; none
  gives retail's two result homes. Neither does an inline pixel-test helper
  taking `opaque` by reference or by pointer (256, the same code: the
  Lock-failure return still folds to 0). A further 28 tail forms (result
  copies, every if-Unlock variant, an else-if body) all compile to the same
  256-position object.
- `result = 1` and a jump to the unlock in the 8-bit branch (`goto unlock`;
  the 16-bit branch keeps `opaque = 1` and falls into `result = opaque;`)
  give retail's prologue and `mov edi, 1; jmp` (266/354, 332 bytes; 240/303
  at 307 bytes for UIMultiState), but VC6 still sets edi for the 16-bit hit
  instead of writing the memory result, drops retail's dead `test eax, eax`
  after Unlock and folds the Lock-failure return into `xor eax, eax`: retail
  never treats `opaque` as a known constant. Not kept (a goto for a partial
  gain).

Measured on UIMultiState (231 before):

- What keeps the copy in edi is a conversion between `opaque` and the
  returned value, which VC6 does not copy-propagate.
  `unsigned char result = opaque;` before
  `if (Unlock(0)) return result; return result;` gives retail's whole body:
  `mov edi, 1; jmp` for the 8-bit hit, the memory store and
  `mov edi, [esp + 0x10]` for the 16-bit one and the dead `test eax, eax`
  (288/329, 7 instruction diffs), leaving an `and eax, 0xff` at the return
  and the Lock-failure return folded into `xor eax, eax`. `short opaque`
  with `int result = opaque; if (Unlock(0)) return opaque; return result;`
  gives the same body with `movsx eax, di` (284). No 4-byte pair blocks the
  propagation: unsigned, long, unsigned long, an enum, void*/char* with
  casts, `(short)opaque` and `bool result = opaque != 0` stay at 231-235.
  Not kept: the type is unproven and the match is partial. The
  `unsigned char result` form scores 288 unchanged with PtInRect as an early
  return, as an if/else, or with the Lock-failure return first.
- An inline pixel test taking `int& opaque` that returns 1 for the 8-bit hit
  and sets `opaque` for the 16-bit one gives `mov edi, 1; jmp` too (241);
  with `if (!Unlock(0)) return result;` falling into the outer
  `return opaque` it keeps the memory store, the test and the separate
  Lock-failure return (286/331), but branches on the test and returns the
  memory copy when Unlock fails, which retail does not (edi). By value the
  helper loses the 0x84 frame (54-59). Early returns for PtInRect or Lock
  (72-96) and a single `return opaque` exit (241-250) are worse.
- VC6 scalarises `opaque` whether it is an `int[1]`, a member of a one- or
  two-field local struct, written through an `int*` or bound to an `int&`
  (all 231, the same object as the plain int, with every tail form). Only an
  aggregate that also holds the surface description keeps it in memory:
  `struct { int opaque; DDSurfaceDesc2 desc; }` gives retail's unfolded
  `mov eax, [opaque]` for the Lock failure and a real `result` copy in edi,
  but puts the pair after `format` in the frame, stores 1 for the 8-bit hit
  too (no `mov edi, 1`), drops the dead test and orders the two failure
  returns the other way (200-220/329); with `format` in the aggregate as well
  134. `volatile` gives 190.

### The exposed flag

Retail's `opaque` is a lone int whose address escapes. Two probes reproduce
all 354 bytes of UIButton::ContainsPoint; neither is applied, because both
need a statement with no evidence behind it:

- (a) `int opaque; RECT rect; if (0) PtInRect((RECT*)&opaque, point);` (any
  never-executed call that is handed `&opaque`; `(void)&opaque`, an unused
  `int* p = &opaque` and an empty inline function taking the flag's address
  or a reference do not expose it), or
- (b) `struct { int opaque; RECT rect; } s;` (the PtInRect argument exposes
  the whole aggregate),

each with this body, the opaque flag cleared after the rect copy:

```cpp
rect = *(RECT*)screenArea;
opaque = 0;
if (PtInRect(&rect, point)) {
    ...
    if (!texture->systemSurface->Lock(0, &desc, 1, 0)) {
        int offset = ...;
        int result;
        if (format == 8) {
            if (<8-bit pixel differs>) result = 1; else result = opaque;
        } else {
            if (<16-bit pixel differs>) opaque = 1;
            result = opaque;
        }
        if (texture->systemSurface->Unlock(0))
            return result;
        opaque = result;
    }
} else
    opaque = 0;
return opaque;
```

What each part buys (struct form, strict of 354): the exposed flag alone
with the old body 221; the separate `result` with the 8-bit hit assigned
directly (or a `goto unlock` past `result = opaque`) 280: the memory store
for the 16-bit hit only, `mov edi, 1; jmp` for the 8-bit one and the
unfolded `mov eax, [opaque]` when Lock fails; the clear after the rect copy
315 (before it the store is scheduled first);
`if (Unlock(0)) return result; opaque = result;` falling into the shared
`return opaque` 331 (the dead `test eax, eax`; `return result` twice, a
ternary, an empty if or a plain call all fold it away); `else opaque = 0;`
with one final `return opaque` 354 (`return 0` after the block or in an else
puts the Lock-failure return ahead of the zero return). Early returns on
PtInRect 62-97. The else store is redundant (the flag is already 0) and
nothing shows what took the flag's address, so the source keeps the plain
form.

UIMultiState::ContainsPoint with form (a) and
`int format = ...; int opaque = 0;` reaches 318/329, one difference: retail
stores the flag's 0 and then the spilled format (`[esp + 0x1c]`,
`[esp + 0x20]`); the flag first in the source schedules the 0 store ahead of
the renderTarget load (301), and a TrackGame* local or the probe between the
two declarations changes nothing. Its frame (the flag at 0, the format spill
at 4, the description at 8) rules out an aggregate there:
`struct { int opaque; DDSurfaceDesc2 desc; }` puts the spill below the pair
(315), and with `format` as a member VC6 reloads it through eax (173-174, or
250-284 with the local read before the Lock). A union, a one-member struct,
a constructor-initialised wrapper and `volatile` (148-151) do not expose it.
