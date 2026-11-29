# Character motion start and its inline-asm conversion

`samples/physics/motion/CharacterMotionStart.cpp` reconstructs the complete
`Character::ApplyMotionAtPhase(int, float)` body at `0x004a8bf0`. The retail
extent is **81 bytes**, ending with `ret 8` at `0x4a8c3e`; fifteen NOPs separate
it from the next method at `0x4a8c50`. The method name remains provisional.
The source is **strict exact**: authentic VC6 SP3 emits all 81 bytes and
relocations of retail. It needs no extra compiler flag. Its conversion is retail's inline-asm `fistp`
helper `FloatToIntFistp` ([INLINE_ASM_FLOATTOINT](INLINE_ASM_FLOATTOINT.md)).

## Behavior and receiver

The method treats the integer handle as a Motion pointer. It reads
`frameCount` at `+0xa8`, subtracts one, multiplies by the phase argument,
subtracts `0.5f`, and stores/reloads the intermediate as binary32. Retail then
converts that value with signed-32 `FISTP` under the current rounding mode.
There is no clamping or null validation.

It stores the Motion pointer to `Character::currentMotion` (`+0x18`) before
reading the Motion frame-array pointer (`+0xa4`). The selected frame is a
12-byte MotionPoseList. It stores that pointer in `currentFrame` (`+0x1c`)
and invokes the existing `ApplyPoseList` at `0x4a8a80` with mask zero.
The complete 59-byte helper walks the list and calls virtual slot 4 for each
pose. Callback changes to the list can affect subsequent iterations.

The retained test reads the primary D3DIMSoultreeCharacter COL/type descriptor
and its Character base PMD directly from the pinned retail image. Character is
at offset zero; the virtual GameObject base is distinct. The native fixture
uses the actual source declarations on prepared raw storage. It does not run
constructors or establish complete object lifetime. The separate BikeA5C4 and
KbA5C4 call views retain their declarations. Their five motion-start calls now
use explicit primary Character conversions, with independent receiver-production
and complete-caller evidence in [RIDER_MOTION_START.md](RIDER_MOTION_START.md).

## The conversion

Retail's `fld dword ptr [ebp+0xc]; mov eax, dword ptr [ebp-4]; fistp dword
ptr [eax]` is the expansion of the developers' inline-asm helper, written here
as `FloatToIntFistp((motion->frameCount - 1) * phase - 0.5f, &frame)`. The helper
is shared with 24 other retail functions; its evidence and the measurements are in
[INLINE_ASM_FLOATTOINT](INLINE_ASM_FLOATTOINT.md).

The position is the helper's argument expression and `frame` is only its
destination, so VC6 takes `&frame` (retail's `lea eax, [ebp + 8]`) before it
loads the count. That this was the original spelling is inferred from the
bytes. A named `frame = count - 1` rounded in place (the blend sibling's form)
and a `phase = ...` assignment both stay at 65 of 81; a float position local
gives 59 and storing `currentMotion` first 45.

The candidate's conversion is retail's instruction, so its behavior follows
from the x87 semantics directly. It rounds a binary32 value under the current
control word. A signed-32 overflow or NaN raises invalid. Masked, it stores
the integer indefinite `0x80000000`; unmasked, **it does not store its
destination**. Retail's `frameCount-1` temporary shares that destination's
slot, so the old value survives an unmasked invalid conversion, and the
pending exception can let later integer stores and helper calls run before it
is delivered. The native comparison below covers all of these.

An ordinary cast would not do: VC6 sends it through `__ftol`, which truncates
and switches the control word temporarily. `/QIfist` would emit a 64-bit
integer store instead. The earlier candidate used a 368-byte local
conversion helper compiled with `/QIfist` to reproduce the 32-bit behavior; it
was replaced by `FloatToIntFistp`.

## Native and object evidence

`tests/test_character_motion_start.py` executes the actual standalone candidate
object. It extracts the unchanged ApplyPoseList source solely to link a
small native executable, then requires both that extracted body and the full
canonical Motnctrl TU's body to match all 59 retail bytes and relocations.
The only scripted game dependency is virtual slot 4; no source math or frame
selection helper is mocked.

The fixture maps the hash-pinned private retail image only for comparison and
redirects its sole verified direct call to that same strict pose-list helper.
No copied code or retail dispatch is used in production. A second compilation
through the actual game builder's source-compilation path, include inventory
and configured command must preserve **every nondebug section byte and relocation
identity** of the tested object, including the ordinary header-emitted vector
initializers. Those private initializers do not establish retail TU ownership.
The candidate imports only the existing pose-list helper and the ordinary CRT
floating-point marker, and its one `fistp` is retail's `dword ptr [eax]`.

**320,999 native scenarios** compare the guarded Character storage, Motion,
frame lists and their complete committed page, pose storage, ordered callback
payloads and callback-visible state, final floating-point status/control,
exception code, and access-violation kind/address:

- 34,560 combinations cover 18 frame counts, 20 phase bit patterns, all four
  rounding modes and three precision modes, and eight callback behaviors.
- 276,480 cases cover every combination of the six floating-point exception
  masks, the same rounding/precision modes, counts and phase patterns.
- 1,440 cases add negative counts, INT_MIN, INT_MAX and binary32 integer-precision
  boundaries. The emitted subtraction wraps as retail's DEC does.
- 8,192 deterministic finite raw phase cases broaden exponent/significand input.
- 320 cases exercise null and invalid Motion, frame-array and receiver pointers.
- Seven independent outcomes check nearest-even versus upward selection,
  actual pose order, callback list mutation and thrown exceptions, unmasked
  invalid destination retention, and before/after-write null faults.

The frame array resides in a committed page within a 64MB reserved guard
region. An arbitrary invalid index can nevertheless land on unrelated readable
memory elsewhere in the process. If the actual pose walker reaches the callback
with such a frame, the callback records only its arguments, receiver and frame
pointer, then raises a labeled scripted exception **before** dereferencing or
mutating that foreign frame. A separate callback cap raises after eight events.
These are bounded callback comparisons, not claims about real invalid-memory
gameplay behavior. The range check uses unsigned subtraction, with direct tests
for null, a wrapping high pointer, and both valid page boundaries.

The fixture resets the x87 state between scenarios because an unmasked fault
may leave stack entries unpopped. At a floating-point fault it compares the
control word and all status bits **except TOP**, the transient x87 register-stack
index. Floating-register contents, tags, instruction/data pointers, arbitrary
incoming x87 stacks and exception-resume behavior are not compared. Faults are
caught and execution is not resumed inside either body. These finite checks do
not establish universal exception-context or whole-game equivalence.

## Functional build review

The complete method is strict exact; the limits above still apply to the
native checks. Existing source
bodies, headers and matching targets are unchanged by its extraction. The later
rider connections preserve complete caller bytes under the two documented
symbol substitutions. The blend
method at `0x4a8c50` ([CHARACTER_MOTION_BLEND](CHARACTER_MOTION_BLEND.md)) and
the four-pose method at `0x4a9050`
([GAME_BUILD](GAME_BUILD.md#four-pose-motion-blend)) are separate candidates. Linking,
startup, full animation and racing remain separate validation gates.

```powershell
$env:PYTHONPATH='.;tests'
$env:VC6_ROOT=(Resolve-Path work/vc6sp3-disc).Path
$env:MCM2_EXE=(Resolve-Path work/game/mcm2.exe).Path
python -m unittest discover -s tests -p test_character_motion_start.py -v
```
