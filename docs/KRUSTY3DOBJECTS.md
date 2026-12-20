# Krusty3DObjects.cpp (RunwayLights, VisualCue, NumberObjectManager, BonusObjectManager)

The race's 3D markers: the runway lights that lead an off-track racer back,
the cue arrow, the count-down digits and the bonus counter.
`src/krusty2/Krusty3DObjects.h` / `Krusty3DObjects.cpp` /
`Krusty3DObjects.bindings.json` reconstruct
`D:\aardvark\VC\krusty2\Krusty3DObjects.cpp`: 38 of the unit's 39
functions (31 bound bodies and the eight vector initializers) are strict
exact under `vc6_o2_mt` (VC6 SP3 `/O2 /GR /GX /MT`), with every relocation
resolved by the bindings; the linked census, which scores bodies of 32 bytes
or more, counts 19 of 20. The near miss [VisualCue::Tick](#visualcuetick)
(`0x0048b100`) sits in the unit in retail order, tagged `//! nonmatching`.

## Unit

- Confirmed: the `__FILE__` literal `D:\aardvark\VC\krusty2\Krusty3DObjects.cpp`
  is at `0x0056c98c`. Its code references are `0x0048a688` (line 0x40),
  `0x0048be18`/`0x0048beb2` (lines 0x23d, 0x240), `0x0048c39d`..`0x0048c7b2`
  (lines 0x2d3..0x312), `0x0048c8bf` (line 0x326) and EH funclets at
  `0x0054bb33`..`0x0054bc56`.
- Confirmed RTTI, all single inheritance at offset 0:

  | Class | Bases | Vtable | COL | Own slots |
  |---|---|---|---|---|
  | RunwayLights | GameObject | `0x0055429c` | `0x0055cee0` | 0 `0x0048bce0`, 10 `0x0048a760` |
  | VisualCue | ArcadeObject, GameObject | `0x00554320` | `0x0055cf38` | 0 `0x0048adc0`, 10 `0x0048b100`, 14 `0x0048bc10`, 23 `0x0048afa0` |
  | NumberObjectManager | GameObject | `0x00554390` | `0x0055cf88` | 0 `0x0048bce0`, 10 `0x0048bfc0`, 14 `0x0048c290` |
  | BonusObjectManager | GameObject | `0x00554400` | `0x0055cfd8` | 0 `0x0048c300`, 10 `0x0048ccc0`, 14 `0x0048d620` |

  The constructors write the vptrs (`0x0048a5bf`, `0x0048ad7b`, `0x0048bcb1`,
  `0x0048c2bf`); only BonusObjectManager's destructor (`0x0048c320`, deleting
  wrapper `0x0048c300`) does, so only it declares one. `0x0048bce0` is the
  scalar deleting destructor RunwayLights, NumberObjectManager, FogOn and
  FogOff share (identical code folding); it calls `0x0048a5f0`, the folded
  compiler-generated destructor (`jmp 0x00468d60`). It is bound as
  RunwayLights'.
- Strong inference (extent `0x0048a5b0..0x0048d77b`): the unit starts after
  MouseDevice (`0x0048a550`, docs/INPUT_DEVICES.md) with the RunwayLights
  constructor and ends with its four per-file vector initializers
  `0x0048d640..0x0048d77b` (`.CRT$XCU` `0x00566260..0x0056626c`, right after
  the InputDevice set), which build the zero vector and the x, y and z axes.
  Only this unit reads those vectors: the zero vector `0x0067c308` from
  `0x0048a986`, `0x0048b837`, `0x0048c97e`, `0x0048d48e` and the y axis
  `0x0067c328` from `0x0048b3d7`..`0x0048cf9b`. KrustyBike.cpp starts at
  `0x0048d780` (its table `0x0056cca0`).
- `.data`: the bonus animation keys at `0x0056c820` (seven 0x30-byte keys:
  frame, time, scale, position, axis, angle) directly precede RunwayLights'
  type descriptor.
- Callers: NationalRace.cpp builds RunwayLights (`0x004aa8cd`, 0x4c bytes,
  `0x0048a600`, `0x0048ad50`); QuarryStuntEvent.cpp builds VisualCue
  (`0x004e06cd`, 0xfc bytes) and calls `0x0048af20`, `0x0048bc30`,
  `0x0048bc80`; `0x00418dda`/`0x004183c9` build the two managers.
  KrustyBike.cpp reaches the bonus counter through BikeRace::scoreBoard
  (BikeRace+0xbc).

## Header

QuarryEvent.h keeps QuarryStuntEvent.cpp's own partial view of VisualCue:
it reads the cue's screen fractions (+0x48/+0x4c) as floats. The two headers
are never included together.

`VisualCue::PlaceCue` is declared and never defined: Tick expands the
placement block as a macro (see [VisualCue::Tick](#visualcuetick)).

## Fields

- RunwayLights (0x4c): `+0x2c` blink timer, `+0x30` racer (set by
  `0x0048ad50`), `+0x34` terrain, `+0x38` five "pointer.slt" ArcadeObjects.
- VisualCue (0xfc): ArcadeObject to `+0xa8`; `+0xa8` view, `+0xac` terrain,
  `+0xb0..+0xb8` field of view and screen offsets, `+0xbc` toggle,
  `+0xc0`/`+0xc4`/`+0xc8` racer indices, `+0xcc` eleven racers, `+0xf8` count.
- NumberObjectManager: `+0x2c` racer, `+0x30` visible, `+0x34` camera,
  `+0x38` the five digit models ("one.slt" .. "five.slt").
- BonusObjectManager: `+0x2c` racer, `+0x30` key, `+0x34` time, `+0x38`
  camera, `+0x3c` "Base Bonus Frame" node, `+0x40` digit models `[10][5]`
  (places 0 and 1 only for digit 0), `+0x108` shown digits, `+0x11c` "x",
  `+0x120` decimal point, `+0x124` fraction digits `[10][2]`, `+0x174` shown
  fraction digits, `+0x17c..+0x1d0` the current key and its deltas,
  `+0x1dc..+0x1f0` the size factor state.

The unit also uses SoultreeObject's `+0x14c` flag, its bounds at
`+0x170..+0x180`, and `0x004fc690`, `0x004fd090`, `0x004fd910` and
`0x004fd990` (D3DIMSoulTree.h). ArcadeObject's `0x00401310` takes its two
screen fractions (`c`, `d`) as floats; those are stored at +0x48/+0x4c,
which are float. `0x00401520` and D3DIMSoultreeObject's `0x004fbd70` take
two axes by pointer, then two ints. Each function has a single declaration.

## Functions

In retail order.

### RunwayLights::SetupLights

`0x0048a600`: `int i = 0;` before the zero position (the counter is stored
first).

### RunwayLights::Tick

Slot 10 `0x0048a760` normalizes with `z*z + (x*x + y*y)` and a free
`operator*=(Vector3&, float)`.

### VisualCue::Tick

`0x0048b100` (slot 10), 2796 bytes; the event type (TrackGame `+0x2d74`)
picks the mode through the jump table `0x0048bbec`. Near miss: strict 268 of
2816 bytes (to padding), 2800 compiled, 699 of 759 instructions aligned
(re-measured 2026-12-07, unchanged). Krusty3DObjects.cpp tags it
`//! nonmatching`. Not register allocation only: the linked build has 739
instructions against retail's 752 (census of 2026-12-07). Retail gives the
first hide, case 2/3's onTrack hide and case 4's hide their own `return 1`
epilogues (+0x58..+0x63, +0x9e..+0xa9, +0xa5d..+0xa68); VC6 merges them
into one block after the final epilogue (ours +0xac4, after +0xab3). VC6
caches 0 in ebx so it can test `hasFinished` with `cmp byte ptr [..], bl`
(ours +0x57), where retail caches 0 in edi and tests through cl (+0x4b);
retail copies PointAt's by-value argument through ebp (+0x27a), VC6
through edi; and VC6 caches 1 in edi from ours +0x568 where retail uses
immediates. Diagnostic: with that one test replaced by `== 2` VC6 caches 0
in edi like retail and the body gives 2735 of 2796 bytes, with retail's
three hide epilogues and its tail merges (below).
The data flow is decoded in `tools/emu_cases/visual_cue_tick.py`.

The placement block, `PLACE_CUE` (tagged `//! codegen`): retail
expands it and all its Vector3 operators in the four modes, and a macro
reproduces that (retail's 16 calls in order, 604 of 748 instructions
aligned); an inline member function leaves the constructor and `operator*`
out of line. It writes the caller's function-scope `direction` and
`position` (retail keeps `position` in the frame slot below `direction`).
The scalar-first `viewDistance * direction` and `screenOffsetY * up` and the
direct screenX/screenY reads are read off the x87 operand order (`fld t.y;
fadd pos.y`, `faddp`, `fld 0.5; fsub`). Every hide path written as an
explicit `isVisible = 0; return 1;` makes VC6 cache 0 in a register like
retail (strict 172 -> 254 of 2820), in ebx rather than retail's edi. One
function-scope `direction`, filled by the block and overwritten by each
mode, gives retail's integer-move copy of the third camera column (254 ->
401).

Forms tried. Retail expands the placement block and every Vector3 operator
in it in all four modes (its 16 calls are the ones below, in the same order).
An inline member function for the block makes VC6 call the Vector3
constructor and operator* (0x00404e60, 0x005015b0) out of line; the block
written as a macro (PLACE_CUE) expands everything as retail does
(aligned instructions 299 -> 604 of 748). Retail copies the camera's third
matrix column with integer moves into a stack vector: one function-scope
`direction` that the placement block fills and each mode then overwrites
with the direction to its target gives that copy (254 -> 401 of 2820);
a separate local per block keeps two components on the x87 stack
(member-wise copies in either order, a by-value column helper: same).
Every hide path is written as an explicit `isVisible = 0; return 1;`:
VC6 then caches 0 in a register as retail does (172 -> 254), but picks
ebx (the `finished` byte test becomes `cmp byte, bl`, retail loads cl
and keeps 0 in edi, pushing ebp) and still merges the hide blocks into
one return where retail gives the two early ones their own epilogues.
Retail's layout: the first hide, case 2/3's onTrack hide and case 4's
hide fall through into their own epilogues, and only the raceTrack and
case 0 hides jump into case 4's; VC6 here moves one merged hide after the
final epilogue. Still 401: `return isVisible = 0, 1;` for the early
hides, `finished` tested as `*(bool*)&`, `!= 0` or `(unsigned char)`, and
`scale` initialised (0, 1 or modelScale) before the switch.
Retail computes `0.5f - screenY` as `fld 0.5; fsub [esi+0x4c]`; reading
the field directly (not through ScreenYFraction) gives that order but
changes the `position +=` x87 sequence (fxch/fadd/fstp), 401 -> 383; a
screenY local: 401. The half field of view goes through a macro: as an
inline function, VC6 folded `* 0.5f * 0.01745329f` into one 0.0087266f
multiply, where retail keeps both (fmul 0x005507f4, fmul 0x00550480); the
macro restores retail's two constants (candidate 2784 -> 2808 bytes of
2796, same-mnemonic alignment 653 -> 657 of 752 instructions).

Also 401 (2026-11-28): the first hide written as one `if (!cycleCues && (...))`,
or as an empty then-arm with the hide in `else`; case 2/3's onTrack hide as an
`else` arm around the placement, with one `return 1` after it.

2026-12-01, 401 -> 268 strict; the register VC6 picks for 0 decides the
rest. The diagnostic that settles it: replacing `cueView->localRacer->hasFinished` in the first hide test
by `hasFinished == 2` (not retail's behaviour) makes VC6 cache 0 in edi like
retail. On HEAD's source that gives 235; on the current source 2735 of 2796
bytes, with retail's three hide epilogues, the raceTrack and stunt hides merged
into case 4's, and the only differences left are the byte test itself, the
eax/ecx rotation it shifts (retail's `mov cl` takes a turn) and ebx where retail
uses ebp for the PointAt copy. With the real test VC6 puts the zero in ebx so
it can write `cmp byte ptr [eax+0x7a4], bl`; the merges then fall elsewhere and
strict drops, while the register-masked structure rises (697 -> 720 of 752).
Source changes, each confirmed under the diagnostic:
- the racer position in case 0 copied member by member (retail's integer moves;
  the `*(Vector3*)&` struct copy: 1859 instead of 2735);
- case 2/3 as `if (cueView->raceTrack) { onTrack hide; ...; return 1; }` then
  the hide (the early `if (!raceTrack)` hide splits retail's merge);
- `position` at function scope beside `direction` (retail's frame slot order);
- `viewDistance * direction`, `right * screenOffsetX`, `screenOffsetY * up`
  (x87 leaf order: `fld t.y; fadd pos.y` and `faddp`; three other operand
  spellings give the same bytes, all others 630 or 2715);
- `screenX - 0.5f` and `0.5f - screenY` read directly, not through
  ScreenXFraction/ScreenYFraction (`fld 0.5; fsub`; either accessor: 612-621).
Rejected along the way: `if (ArcadeObject::Tick(frameTime)) { ... }` around the
body (closer under ebx, but with the diagnostic it splits the epilogues: 418);
a `float offsetX` copy (same bytes as the operand order, not needed).
Byte-test spellings that all keep 0 in ebx: `!= 0`, `!= '\0'`, `!= false`,
`> 0`, `!= 0L/0u`, `+ 0`, `<< 0`, `(int)`, `(bool)`, `(short)`,
`(unsigned char)`, `!!`, `& 0xff`, `?1:0`, `*&`, static inline helpers returning
char/int/bool, a nested `if`, a `goto` to a shared hide, a `visible` flag, the
whole test as one `isVisible = ...` store, a `KrustyBike* racer` local (adds
ebp too). `>= 1` and `-x` move 0 to edi but change the test instructions; a
volatile read loads cl but keeps ebx. Flags: /G4 /G5 /Gf /Gy /Ob1 /Ob2 /QIfist
same, /G6 647 (a different scheduler), /Op and /Oi- far off. A 0..32 extern-store
probe before the switch and a 0..63 typedef prefix: flat. A linear scan of
retail found no other function with 0 in a non-byte register, a load/test
byte check and ebx unused, so there is no calibrated precedent for the form.


2026-12-19, by the [cross-jump rule](compiler/CROSS_JUMP.md#the-rule): retail's
hides follow its first row. They are early `return 1` arms of the function's
final value, and each early one keeps its own epilogue. That is what the
`== 2` diagnostic gives as well, so the hide merges follow from the zero
register, and no spelling of the hides is left to try.

2026-12-20: shift-normalised 0.936, equal to the census (18 of 25 jumps
on target). The 2026-12-19 cross-jump record stands: the hides' merges
follow the zero register, which no spelling of the hides moves. Stays.
### NumberObjectManager::SetupDigits

`0x0048bd00`: the local name table is declared after slot 8 and the racer
store, in the order "one.slt" .. "five.slt".

### NumberObjectManager::Tick

Slot 10: the camera test wraps the body
(`if (currentCamera == digitCamera) { ... }`); the two branches repeat the
placement, and VC6 merges only their last call.

### BonusObjectManager::LoadDigitModels

`0x0048c330`: the "x" and decimal point positions are assigned before their
`sprintf`.

### BonusObjectManager::NextKey

`0x0048cad0`: each next-key vector is built before the current one is stored.

### BonusObjectManager::Tick

Slot 10 `0x0048ccc0`, exact. The size numerator is named before the length
is stored (`float width = distance * targetScreenWidth; cameraDistance =
distance; sizeFactor = width / (CameraZoom(camera) * frameWidth);`). VC6
does not move a load above an earlier store, so this is the only tried shape
that loads the camera (`mov edx, [esi+0x38]`) before `fst [esi+0x1ec]` as
retail does. The by-value `CameraZoom` accessor (tagged `//! codegen`) gives
retail's `fld [camera+0x198]; fmul [this+0x1e4]`; a plain
`camera->focalLength` loads `+0x1e4` first. Krusty3DObjects.cpp tags Tick
`//! codegen`.

### BonusObjectManager::ShowValue

`0x0048d1e0`, 864 bytes to padding, strict exact (864/864; calibration
target), in the unit before HideDigits `0x0048d540`. Krusty3DObjects.cpp tags
it `//! codegen`.

Retail rounds with its inline-asm fistp helper at `0x0048d221` and
`0x0048d33a`, written as `FloatToIntFistp`
([INLINE_ASM.md](compiler/INLINE_ASM.md#inline-asm-float-to-int-helper)), which also gives
ShowValue its ebp frame. Audited against the retail disassembly on
2026-11-11: no behavioural difference (places, the -1 sentinels, the hundred
rounding, the digit-model indexing, the 1.05 threshold, the multiplier*10
conversion, the fraction digits, NextKey, the eye distance through FastSqrt
and the scaling). Differentially tested with
`tools/emu_cases/scoreboard_show_value.py` under 53- and 24-bit precision.

Range (inference from the callers): `points` is one trick sequence's score,
which the caller (KrustyBike `0x00495ff0`) converts to int itself after
multiplying it by the multiplier (>= 1), and the multiplier is a trick count
plus 0.5, so both results stay inside int.

The shapes, inferred from the bytes:
- Retail stores the -1 for the fifth place only on the four-place path, and
  its five-place block (after the zero-vector return) jumps past that store:
  a `places < 5` test on the chosen count, which VC6 threads away. The block
  is `int places = points < 10000 ? 4 : 5; if (places < 5) shownDigits[4] = -1;`;
  a conditional -1 store inside an if/else, or an unconditional one, keeps
  the five-place block in line.
- Each model is shown through member reads at every use (retail computes the
  slot address once and reloads the model after each call). For the two zero
  places retail loads the model before the shownDigits store; an inline
  helper taking the model by reference (the old `ShowBonusModel`) schedules
  the store first.
- eyeToFrame is assigned `position - camera->eyePosition` through the unit's
  inline `operator-` (retail forms &eyePosition once, stores the three
  differences and copies them), then squared in Normalize's order
  `z*z + (x*x + y*y)`; the zero case copies kVec3Zero as Normalize does.
- `resize` is declared at NextKey (retail zeroes ebx there).

## Remaining uncertainty

All member and method names are provisional. Methods named from their
recorded behaviour: NumberObjectManager `0x0048bd00` `SetupDigits`;
BonusObjectManager `0x0048c330` `LoadDigitModels`, `0x0048c8a0`
`CreateFrameNode` and `0x0048ca60` `SetupCounter`; RunwayLights `0x0048a600`
`SetupLights` and VisualCue `0x0048adf0` `LoadVisualCue` (NationalRace.cpp and
QuarryStuntEvent.cpp keep their own address-named declarations).
The racer, race, camera and event view structs are retired. VisualCue's race
is `BikeRace*` (+0xa8) and its racers `KrustyBike*`; RunwayLights tracks a
`KrustyBike*` (its respawnPosition/respawnHeading at +0x10c/+0x118 are the
track point the lights fall back to); the bonus counter reads its race's
localRacer's crashState, modelNode (+0x3bc, SoultreeObject::GetPosition
0x004fc970) and rear Tire's rollDirection. VisualCue::Tick reads the gate
event (TrackGame+0x560) as TrackGameViewOwner for its race and as
RaceGateEvent for the gate centers, and the tag event (+0x568) as
TrackGameViewOwner (its KrustyBikeCamera, followed racer and ball). The
game's event type (+0x2d74) is read as `mode.raceSettings.eventType`, and the bonus key's `frame`, `time` and
`rotationAngle` keep their names. QuarryEvent.h keeps its own partial
VisualCue view.

## Reproduce

```bash
python tools/compile.py --compiler vc6 --vc6-root "$VC6_ROOT" --profile vc6_o2_mt \
  src/krusty2/Krusty3DObjects.cpp -o work/k3d.obj
python tools/match.py --exe "$MCM2_EXE" --target-va 0x0048c330 --target-size 1385 \
  --obj work/k3d.obj --symbol '?LoadDigitModels@BonusObjectManager@@QAEHPAXHH@Z' \
  --bindings src/krusty2/Krusty3DObjects.bindings.json --json
PYTHONPATH=. python tools/match_one.py src/krusty2/Krusty3DObjects.cpp 0x0048b100 2816 "Tick@VisualCue" -q
```
