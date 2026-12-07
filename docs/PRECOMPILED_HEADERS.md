# Precompiled headers and the retail unit layout

Measured 2026-12-07. The experiments and scripts are scratch in `work/pch/`
(ignored, not tracked).
Tiers follow AGENTS.md: **confirmed** = observed VC6 SP3 output, reproducible
with the commands below; **strong inference**; **provisional**.

## Conclusion

**Strong inference:** the retail units that carry a kVec3 set were compiled as
precompiled-header *creators*, `/YX` (the VC6 default for a Win32 project) or
`/Yc`. The two give byte-identical objects. In such a compile the vectors come
from a header in the unit's own precompiled include prefix. The evidence:

1. **Drip placement.**
   - Only a PCH compile, creator or user, places the initializers of header
     statics among the unit's functions.
   - Without a PCH the `$E` pairs sit at the definition point, whatever the
     header size (exp12).
   - Retail has sets in the middle and at the end of units, and split sets.
2. **One parameter reproduces three split sets exactly.** That parameter is
   the amount of header code before the vectors.
   - EcoSystem (`calib.py`, 320 pad functions): `Create | $E Zero, X | PlaceStoredObjects | $E Y, Z`.
   - GameUi (348 pad functions): `0x46e860 | Zero | 0x46e8c0 | X, Y | 0x46e9a0 | Z`.
   - SceneManager (237 pad functions): `OpenResourceFiles | Zero, X | ReadStadium | Y, Z`.
3. **Complete sets in one `.bss` order.**
   - All 72 retail sets are complete, the reader-less ones included, and all
     are laid out ZAxis, Zero, XAxis, YAxis, with the unit's own statics in
     between.
   - A `/Yu` user emits only the vectors its text references, in reverse
     registration order. The B variants of AuralScape and EcoSystem emit
     Zero alone.
   - Creators and no-PCH compiles emit all four, in an order fixed by the
     identifiers.
4. **Inline copies drip too.** Creators also drip the out-of-line copies of
   header inline functions. This fits the inline COMDATs that follow sets in
   retail (VehicleCamera, CarProcedural, Tire, Bike).

No set-bearing unit behaves like a `/Yu` user. A user would give partial sets
and a reference-dependent vector order.

**What this means for the matching work:**
- The `.bss` order of a creator equals the no-PCH order for the same names.
  A PCH does not explain or fix any `.bss` difference: the identifiers decide
  it.
- What a PCH moves is the placement of `$E` sets and of inline copies.
- It also moves declaration-count tie-breaks (see Census).

## Rules (VC6 SP3 /O2, measured)

Confirmed unless marked otherwise:

1. **`$E` without a PCH.** Dynamic initializers are emitted at their
   definition point. A big header before the vectors (`Math3D.h`, 200 inline
   functions, `windows.h`) does not move them (exp12).
2. **What a creator emits.** A creator (`/Yc"pch.h"`, or `/YX`) emits every
   header static with a dynamic initializer, with the numbering of a plain
   compile. Its `$E` pairs are emitted in declaration order and *dripped*:
   - they come out in chunks between the TU's functions;
   - the first chunk comes later the more header material precedes the
     vectors (exp6, exp13, `calib.py`):
     - vectors first: after F4..F7;
     - `windows.h` first: after F16;
     - `Math3D.h`: after F18;
     - 200 inline functions first: after F72 of 200 three-statement functions;
   - once the header outweighs the TU, the set comes last;
   - no run put the set before the TU's first function.
3. **What a user emits.** A user (`/Yu`) emits a PCH static only when the TU
   registers it, and keeps the `$E` numbering of the PCH. It drips like a
   creator (exp1-exp7). A non-inline function defined in the PCH header is
   emitted only by the creator.
4. **`.bss` order.**
   - **No PCH and creators:** a function of the identifiers only. Neither
     declaration order, nor reference order, nor type moves it (exp9, exp13,
     exp14, exp15).
   - **Users:** the reverse of registration order. The list is prepended, and
     names do not matter (exp2, exp7, exp9, exp11).
5. **Registration in a user.**
   - File statics register at their definition.
   - PCH statics register at the first reference in the TU's text. Dead code
     counts, and so does `&x`; `sizeof` does not.
   - Inline functions parsed after the PCH register even if never called
     (exp8).
   - PCH inline functions register only when used, in reverse walk order
     (`Y+X+Zero+Z` registers Z, Zero, X, Y).
   - An inline virtual of a PCH class with an inline constructor registers in
     every TU, at the end of the TU, after all of its statics (exp11). Without
     a constructor it does not.
   - Function-local statics register when their function is compiled, with
     the guard before the static.
   - A static whose initializer reads PCH statics registers them first. How
     it orders against plain statics referenced before or after it is open
     (exp3, cases s2-s7).
   - The drip itself registers nothing (exp7, `mixed`).
6. **Placement of other functions.**
   - Out-of-line copies of header inline functions (including inline
     virtuals and `??_H`) move with the drip. In the `/YX` build, 57 objects
     change `.text` order. 34 objects move their set; others, such as UiInfo
     and FollowRacer, have no set at all.
   - Static helpers follow their first user in every mode.
7. **Function bodies.**
   - In the realunit variants the bodies are identical across no-PCH, `/Yu`
     and creator: 11 units, 793 functions, after normalising `$E`/`$L`
     numbering and string-literal names.
   - A blanket `/YX` build does change 4 bodies. All four are
     declaration-count sentinels (Census): a PCH boundary shifts those
     tie-breaks.
8. **The `.bss` hash** (open). Short identifiers order like an ascending
   base-4 polynomial of their characters; ties go to the later declaration.
   Longer ones do not fit a simple modulus (`hashfit.py`).

## Real units (Q2)

The transformation: the unit's own includes, plus the four kVec3 lines moved
to the end of them, become `pch.h`. Blank lines and `#line` keep the line
numbers and `__FILE__`. The variants:

- **A** - the original source without a PCH;
- **B** - `/Yu` user;
- **D** - the unit as its own creator.

The table gives the function each `$E` follows. "first" means before every
function.

| Unit | Retail | A (no PCH) | B (`/Yu`) | D (creator) | Bodies A=B=D |
|---|---|---|---|---|---|
| AuralScape | all after 0x403bc0 | first | Zero only, after 0x402c40 | Zero, X after 0x402c40; Y after 0x402c70; Z after 0x402cb0 | 67 |
| EcoSystem | Zero, X after 0x4594d0; Y, Z after 0x4598d0 | first | Zero only | split 1+3 after 0x457000/0x4570a0; pad 320 = retail | 42 |
| SceneManager | Zero, X after 0x4eca20; Y, Z after 0x4ecc10 | no set (uses Motion.h) | none | all after 0x4eaec0; pad 237-238 = retail | 50 |
| GameUi | Zero after 0x46e860; X, Y after 0x46e8c0; Z after 0x46e9a0 | all after 0x46e860 (defined mid-file) | none | all after 0x46a920; pad 348 = retail | 343 |
| Terrain | all after 0x5087b0 | all after 0x507bb0 (mid-file) | Y only | all after Render3D | 26 |
| BikeAI | all after 0x413190 | first | none | Zero, X after 0x40e370; Y, Z after 0x40e510 | 18 |
| VisibilityQuadTree | last, after 0x52fac0 | after 0x4624d0 | none | split 1+2+1, 0x52e450.. | 27 |
| DlgProcs | all after 0x453b20 | first | Zero, Y | all after ??1TrackRecordDlg | 147 |
| CubeDraw | all after 0x43e850 | first | none | all after 0x43e9b0 | 14 |
| OptionProcs | all after 0x4a30c0 | first | none | all after 0x4b3aa0 | 46 |
| RaceStatus | all after 0x4e6a50 | after `??_H` | none | last | 13 |

Notes:
- **`.bss`:** A and D are identical in every unit. B lists its own statics in
  reverse declaration order. Without the original names none equals retail.
- **ProjectedShadow:** not run. Its stand-in vector type is declared in the
  .cpp after the includes.
- **Unpadded D:** it drips earlier than retail in every unit. Retail's prefix
  before the vectors was larger than our include lists.

## Census and layout (Q4)

The prototype build adds `-YX -Fp<obj>.pch` to every unit, so each unit
creates its own PCH. The patch is `work/pch/build_game_yx.patch`; it was
reverted and not committed.

| Measure | Baseline | All-units `/YX` |
|---|---|---|
| Strict census | 2672 / 2839 exact, 860,049 B | 2670 exact, 855,957 B (**-4,092**) |
| Regressions | | FillFileList 1.000 to 0.998, ManagedTextureGroup::DrawSelection 1.000 to 0.997 |
| Other changed bodies | | Terrain::Render3D, BikeRace::CreateRacers (scores unchanged) |
| `tools/sentinels.py` | 6/6 unchanged | not applicable: the sentinels compile without a PCH; 4 of the 6 sentinel functions compile differently under `/YX` |
| `.CRT$XCU` entries | 398 | 398 (retail 351) |
| Objects with `.bss` equal to retail | 7 of 97 | 7 (no object's `.bss` changed) |
| Object `$E` block first/last/mid/only | 75/5/9/4 | 49/22/17/5 (retail 21/29/22/6) |
| `$E` block position agreeing with retail | 10 of 78 | 14 of 78 |
| Objects whose `.text` order changed | | 57 (34 of them through `$E` moves) |

The `$E` block counts come from `unitorder.py`. They classify each object's
whole `$E` block, own-static initializers included.

**Verdict:** the census regresses, so the build stays unchanged and no
fixture pin moves.

- Our current declaration-count calibration was made without a PCH.
- A faithful PCH build would need the vectors moved into a header inside
  each prefix, and the regressed tie-breaks recalibrated.

## PCH contents and non-PCH units (Q3)

- **Strong inference:** there is no single shared PCH. Only 72 of the
  roughly 220 units carry a set, and every creator emits all header statics
  of its prefix. The "PCH" is therefore each unit's own include prefix, as
  `/YX` builds it.
- **Strong inference:** the header holding the vectors comes after
  substantial headers. The calibrated pads are 237-348 inline functions on
  top of our current include lists.
- **The `.bss` order question dissolves.** Nothing has to reference Y, X,
  Zero, Z in that order: a creator's `.bss` order is the hash order of the
  identifiers.
  - **Provisional:** retail's ZAxis, Zero, XAxis, YAxis is a property of the
    original names. `kVec3*` gives Zero, ZAxis, XAxis, YAxis.
- **Non-PCH units: not established.**
  - Under the creator model a set never opens its unit. A set before its
    unit's first function would mean the vectors were compiled as TU code,
    i.e. included after the `/YX` header stop or compiled without `/YX`.
  - `set_owner.py` lists 10 sets bound to the unit that follows them: XCU
    28, 36, 99, 155, 167, 171, 198, 212, 283 and 332.
  - Binding adjacency is confounded by shared inline COMDATs. XCU 99 is
    EcoSystem's mid-unit set, yet an inline copy bound elsewhere precedes it.
    So those 10 are candidates only.

## Reader-less sets (Q5)

The creator model gives a constraint, not an owner.

- **Ambiguity:** a dripped set follows at least one function of its own
  object. A set compiled as TU code may open its object.
- **XCU 6 and 10** (`0x00404e80` and `0x00404fe0`).
  - They are separated only by the inline copy at `0x00404fc0`, FollowCamera
    slot 75 (docs/FOLLOW_CAMERA.md).
  - Creators drip inline copies together with the sets, so that copy is drip
    output of the object that owns set 6 or set 10.
  - The model therefore fits both sets being dripped. Set 6 would close
    BackgroundImage.cpp; set 10 would belong to a following object whose
    dripped copy precedes its set, or would open BaseObject.cpp.
  - No owner follows from this.
- **XCU 109, 147, 179** (and 132): the previous unit, if dripped; the next
  unit, if compiled as TU code.
  - XCU 132 cannot be GameUi's: GameUi owns XCU 128, and each object has one
    set.
  - **Provisional:** the drip model favours the preceding unit, because most
    retail `$E` blocks are mid-unit or last (51 of 78 objects). That is a
    prior, not evidence.
- **`.bss` does not decide.**
  - In XCU 6, 10, 109, 147 and 179 no other static sits inside the four
    vectors.
  - In XCU 132 the set's `.bss` is preceded by GameUi's globals and followed
    by Grid1's.
  - Hash order puts a set at either end of its object's block.

## Reproduction

```bash
export PYTHONPATH=. MSYS_NO_PATHCONV=1
python work/pch/run_cases.py work/pch/exp13.py          # creator vs /YX drip, .bss
python work/pch/run_cases.py work/pch/exp11.py          # /Yu registration timing
python work/pch/realunit.py src/reconstructed/EcoSystem.cpp   # A/B/C/D variants
python work/pch/calib.py src/reconstructed/EcoSystem.cpp 320  # retail split
python work/pch/calib.py src/reconstructed/gameui.cpp 348
python work/pch/calib.py src/reconstructed/SceneManager.cpp 238
git apply work/pch/build_game_yx.patch && MCM2_PCH_EXPERIMENT=yx python tools/build_game.py -j 3
python work/pch/compare_builds.py work/game-build/<base> work/game-build/<yx>
python tools/linked_accuracy.py --retail "$MCM2_EXE" --build work/game-build/<yx> --strict --out work/pch/la-yx
python work/pch/unitorder.py work/game-build/<yx>
```

## Open questions

- **The hash.** What is VC6's `.bss` hash for long identifiers? With it,
  retail's `.bss` order would constrain the original names. Matching `.bss`
  needs those names, and choosing names only for the hash would be
  compiler gaming.
- **Calibration across units.** Calibrate the header prefix per unit, ideally
  as real headers rather than pad functions, and check that one consistent
  include structure reproduces many units.
- **Sentinel functions.** Which source shapes bring the four tie-break
  functions back to exact under a creator compile?
- **The `.bss` interleaving.** Check it against hash order once the hash is
  known: AuralScape, EcoSystem, Terrain, OptionProcs, BikeAI.
- **The `unitorder.py` noise.** Exclude `??_C@` string COMDATs from the
  `.bss` comparison, and classify the vector sets separately from the
  own-static `$E` pairs.
