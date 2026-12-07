# Inline-asm float-to-int helper

Status: adopted 2026-11-28. AGENTS.md now allows inline assembly where retail's
bytes show the original source had it. This page records the evidence for the
original developers' single fld/fistp helper and what reconstructing it does
for the functions that expand it.

## Evidence

**Confirmed (retail bytes):**

- `.text` has 83 sites of `fld dword ptr [ebp+t]; mov eax, dword ptr [ebp+o];
  fistp dword ptr [eax]`. They lie in 25 functions and always use `eax`.
- 74 of the 83 sites follow `fstp dword ptr [ebp+t]` to the same slot directly.
  In the other 9, a scheduled store (the pointer's home) sits between, or the
  value was homed earlier.
- Every containing function has an ebp frame (`push ebp; mov ebp, esp`), which
  the sequence's `[ebp+...]` operands require.
- No function in retail has this body out of line. Every copy is expanded in
  place.
- The only other `fistp [reg]` sites (4: 0x4765e4, 0x4b7251, 0x4d0821,
  0x5489dd) use other registers and other shapes. They are not this helper.

**Inferred:**

- The source was an inline function whose body is the three-instruction asm
  block, taking a float by value and an int destination pointer.
- Under VC6 SP3 /O2 that form expands to exactly the retail sequences:
  - both parameters get frame homes, because the asm names them;
  - the float is rounded to binary32 by the `fstp`;
  - the asm block forces the caller's ebp frame.
- One helper explains all 83 sites. A macro taking an lvalue would need the
  pointer homing to come from somewhere else.

**Strong inference: parameter order `(float value, int* result)`.**

- In retail the pointer's home is written before the float's. VC6 homes the
  arguments of an inlined call right to left, so the pointer is the last
  parameter.
- The pilot first used `(int* result, float value)`. Swapping the order raised
  `Bike::SelectRiderPose` from strict 664 to 827 of 2396 (aligned 394 to
  405 of 607) and left the other six pilot functions unchanged. Every score
  below was measured with `(value, result)`.

**Provisional:**

- The name `FloatToIntFistp`.
- The parameter names. The destination was first called `out`, which VC6 warns
  is a reserved word inside `__asm` (C4405); `result` gives identical bytes.
- The header `src/krusty2/FloatToIntFistp.h`.

No symbol, string or `__FILE__` reference names either of them.

```cpp
inline void FloatToIntFistp(float value, int* result)
{
    __asm fld value
    __asm mov eax, result
    __asm fistp dword ptr [eax]
}
```

The 25 functions:

| Function | VA | Sites |
|---|---|---|
| `Bike::SelectRiderPose` | 0x00406ae0 | 3 |
| `Bike::ComputeSlideAngle` | 0x0040c000 | 1 |
| `D3DIMSoultreeShadow::BuildShadowVertices` | 0x00446f40 | 6 |
| `GridNode::IntersectSegment` | 0x00483d40 | 4 |
| `BonusObjectManager::ShowValue` | 0x0048d1e0 | 2 |
| `KrustyBike::PickTrick` | 0x0048d780 | 1 |
| `KrustyBike::SelectRiderPose` | 0x0048e3e0 | 3 |
| `LightManager::LightVertices` | 0x0049e4a0 | 3 |
| LightAny (unbound) | 0x0049e6b0 | 9 |
| LightOne (unbound) | 0x0049f1c0 | 9 |
| LightAmbientPlusOne (unbound) | 0x0049f8d0 | 9 |
| `Character::ApplyMotionAtPhase` | 0x004a8bf0 | 1 |
| `Character::ApplyMotionBlendAtPhase` | 0x004a8c50 | 2 |
| `Character::ApplyFourMotionBlendAtPhase` | 0x004a9050 | 4 |
| `ParticleManager::Render3D` | 0x004bac60 | 2 |
| `ProjectedShadow::RenderShadow` | 0x004db8c0 | 2 |
| `ProjectedShadow::TintCasterVertices` | 0x004dc2b0 | 2 |
| `Scene::Tick` | 0x004eab00 | 1 |
| `Terrain::PrepareGeometry` | 0x00507610 | 1 |
| `Terrain::QueryGround` | 0x00507c10 | 2 |
| `TerrainShadow::BuildShadowVertices` | 0x00509aa0 | 6 |
| `NameOverlay::Tick` | 0x00518f30 | 1 |
| `DropTextOverlay::Setup` | 0x0051af00 | 2 |
| `DropTextOverlay::Tick` | 0x0051b070 | 1 |
| `VisibilityClipper::TestBox` | 0x0052f570 | 6 |

## What was changed

- **New header:** `src/krusty2/FloatToIntFistp.h`.
- **Seven target functions converted.** Each now calls the helper, replacing
  its stand-in:
  - `BikeFloatToInt`: a software round-to-nearest-even;
  - `FistpFloatToInt`: an `__int64` cast under `/QIfist`;
  - `ProjectedShadowFloatToInt`: a range-checked `__int64` cast under `/QIfist`;
  - `GridRoundToInt`: a call to the X87FloatToInt body.

  Each stand-in has been removed from its file.
  `samples/common/FistpFloatToInt.h` stayed while other samples still used it.
  It was deleted with the last conversion ([Third round](#third-round-lightvertices)).
- **`ComputeSlideAngle`, two further source changes.** Both are inferred from
  the bytes, and both pay off only once the helper is in place:
  - The decay block is written as a static inline helper that is called on
    each decay path. Retail has two identical copies; the old version used a
    `bool decay` flag and one shared copy.
  - `driveSlideAngle` is stored by an if/else instead of a ternary.
- **`ComputeSlideAngle` exact (2026-11-29).** 1015/1015, emu case
  `bike_compute_slide_angle` clean at 0x27f and 0x7f. Each change is
  inferred from the bytes and each is required (dropping any one loses the
  match):
  - The decay helper takes the `Bike*` and reads the members in place. It
    decrements `driveSlideStepsLeft` before the sign test and adds the step
    in each arm; VC6 hoists the shared add. The reference-parameter helper
    keeps the old angle on the stack. Forms that decrement inside the arms
    schedule `dec eax` between `test ah, 1` and its `jne`, which clobbers the
    flags (a VC6 miscompile, rejected).
  - The slip-axis cross products are parenthesised as in Math3D
    `CrossProduct`, and the square magnitude has `QuerySquareMagnitude`'s
    `z*z + (x*x + y*y)` shape.
  - `result = sign; result *= clamped;` gives retail's `fxch; fmul st(1)`.
    Twelve other spellings tried do not.
  - `|leanAngle|` comes from a copy (`lean < 0.0f ? -lean : lean`), so the
    home is stored after the `fchs` as in retail.
- **Frame pragmas removed.** The `#pragma optimize("y", off)` regions are gone
  from `D3DIMSoultreeShadow` slot 30, `TerrainShadow` slot 30,
  `TintCasterVertices` and `IntersectSegment`. The asm block gives the frame
  by itself.
- **`/QIfist` dropped.** It is removed from the three shadow samples'
  `config/game_build.json` entries, whose objects are byte-identical without
  it (see Side effects).

## Results

Scores come from `tools/match_one.py`, as strict bytes and normalized aligned
instructions, each with its unit's configured flags. Linked scores come from
`tools/linked_accuracy.py` as masked / strict, before and after.

| Function | VA | match_one before | match_one after | Linked masked | Linked strict | Workarounds dropped |
|---|---|---|---|---|---|---|
| `Bike::SelectRiderPose` | 0x00406ae0 | 107/2396 | 664/2396, aligned 394/607; later strict 2381/2396 | 0.566 -> 0.706 | 0.563 -> 0.681 | `BikeFloatToInt` |
| `Bike::ComputeSlideAngle` | 0x0040c000 | 152/1075 | 404/1028, aligned 253/272 (255 with the helper alone) | 0.760 -> 0.934 | 0.706 -> 0.934 | `BikeFloatToInt`, the `decay` flag |
| `D3DIMSoultreeShadow::BuildShadowVertices` | 0x00446f40 | 122/1533 | 147/1524, aligned 375/468; later exact 1524/1524 | 0.891 -> 0.955 (later 1.000) | 0.665 -> 0.678 (later 1.000) | frame pragma, `/QIfist` |
| `GridNode::IntersectSegment` | 0x00483d40 | masked 178/3984 (call to `GridRoundToInt`) | 165/4140, aligned 1218/1387 (was 1188) | 0.916 -> 0.938 | 0.520 -> 0.528 | frame pragma, `GridRoundToInt` |
| `ProjectedShadow::RenderShadow` | 0x004db8c0 | masked 31/1096 (`__ftol` unresolved) | 159/1136, aligned 197/375 | 0.738 -> 0.814 | 0.452 -> 0.447 | `/QIfist`, `ProjectedShadowFloatToInt` |
| `ProjectedShadow::TintCasterVertices` | 0x004dc2b0 | masked 88/375 (`__ftol` unresolved) | 350/352, aligned 119/121 | 0.774 -> **1.000** | 0.346 -> 0.983 | frame pragma, `/QIfist` |
| `TerrainShadow::BuildShadowVertices` | 0x00509aa0 | 660/1788, aligned 425/518 | 296/1788, aligned 445/518 | 0.875 -> 0.952 | 0.702 -> 0.855 | frame pragma, `/QIfist` |

The match_one "after" column is from the pilot's `(result, value)` order. With
`(value, result)` the pilot scores are: `Bike::SelectRiderPose` strict 827/2396,
aligned 405/607 (candidate 2168); `Bike::ComputeSlideAngle` 404/1075, aligned
253/292; D3DIM slot 30 147/1533, aligned 375/477; `IntersectSegment`
165/4140, aligned 1218/1387; `RenderShadow` 159/1136, aligned 197/375;
`TintCasterVertices` 350/352, aligned 119/121; TerrainShadow slot 30
296/1788, aligned 445/518.

The "before" match_one runs for the shadow samples and `GridNode` scored the
unit's own stand-in. Where that stand-in left a call or an `__ftol`, only a
masked score was available. The linked columns compare the
whole-game builds before and after (`tools/linked_accuracy.py`, and with `--strict`).

Notes:

- **Workarounds:**
  - **`/QIfist`:** no converted function needs it. Scores are identical with
    and without it.
  - **Frame pragma:** no converted function needs it. The strict and aligned
    scores are identical with and without the pragma, for every function that
    had one.
- **ComputeSlideAngle parentheses:** still needed. Without them the drive
  slide differs from retail by an ulp at 24-bit precision: 64 of 1000 runs at
  0x7f, with the helper in place. The asm does not change VC6's
  reassociation.
- **ComputeSlideAngle 53-bit residual:** fixed by the if/else store, and only
  once the helper is in place.
  - Without the helper, the if/else still differs at 53-bit (54 of 1000 runs).
  - With the helper but with the ternary, it also differs: the ternary keeps
    the 80-bit value for the step.
  - Another decay-helper form scored close. It was rejected: it differs
    from retail in 99 of 1000 emulated runs (it looked like VC6 reusing
    stale flags; this was not investigated further).
- **TintCasterVertices:** 2 bytes are left, the commutative base/index
  register order of `vertexBuffer[totalVertices + i]`: `fld [edx+eax]` where
  retail has `fld [eax+edx]` (buffer base first). None of these forms moves it:
  - `[i + totalVertices]`;
  - a named index;
  - pointer arithmetic;
  - index-first subscripting.

  A pointer to the element costs 207 bytes.
- **TerrainShadow slot 30:** positional strict drops from 660 to 296, while
  aligned instructions rise from 425 to 445.
  - With the frame, VC6 now computes one common subexpression earlier than
    before, which shifts the rest of the body by a few bytes.
  - The linked masked score is the fairer view here.
  - Later (2026-12-02) 1781/1788 with the D3DIM twin's shape and a `data`
    local for the vertex-buffer test ([FAR_MISS_TRIAGE](FAR_MISS_TRIAGE.md)
    row 88).
- **IntersectSegment:** keeps its four truncating `(int)` casts, which are
  retail `__ftol` calls. It never had `/QIfist`.

## Emulation

`tools/emu_diff.py -n 1000` counts the runs that differ from retail at each
control word. Each case is compiled with the configured flags:

- 0x27f: 53-bit precision, round to nearest;
- 0x7f: 24-bit precision, round to nearest;
- 0x67f: round down;
- 0xe7f: chop.

| Case | Before: 0x27f / 0x7f / 0x67f / 0xe7f | After: 0x27f / 0x7f / 0x67f / 0xe7f |
|---|---|---|
| `bike_select_rider_pose` | 0 / 0 / 382 / 267 | 0 / 0 / 0 / 0 |
| wide steer values for SelectRiderPose (scratch case, see below) | 322 / 317 / - / - | 0 / 0 / - / - |
| `bike_compute_slide_angle` | 84 / 0 / 91 / 87 | 0 / 0 / 0 / 0 |
| `d3dim_shadow_slot30` | 0 / 0 / 0 / 0 | 0 / 0 / 0 / 0 |
| `terrain_shadow_slot30` | 0 / 0 / 0 / 0 | 0 / 0 / 0 / 0 |
| `projected_shadow_render` | 0 / 0 / 0 / 0 | 0 / 0 / 0 / 0 |
| `projected_shadow_tint` | 0 / 0 / 0 / 0 | 0 / 0 / 0 / 0 |
| `gridnode_intersect_segment` | 0 / 0 / 279 / 250 | 0 / 0 / 58 / 29 |

Each figure is the number of runs out of 1000 that differ from retail.

- **Wide steer values.** The scratch case re-runs `bike_select_rider_pose`
  with steer values outside the pose table. They range from +-10 to 1e6, and
  from 1e9 to 1e12, where fistp stores the integer indefinite 0x80000000. They
  also include the values at the 600 tie points around the table. `BikeFloatToInt` had
  rounded those far values on its own.
- **Directed rounding.** At 0x67f and 0xe7f the stand-ins only imitated
  round-to-nearest. The helper follows the control word, as retail does.
- **GridNode under directed rounding.**
  - The case's own docstring says: "under round down or chop the midpoint
    fistp can round a cell index out of range, and both bodies fault".
  - Retail faults in 529 of those 2000 runs.
  - The old body differs in all 529 runs, and the helper body in 87.
  - The mismatches were not separated run by run, so the 87 are not proven
    to be a subset of the faulting runs.
  - The case compares round-to-nearest by default, and there both versions
    are 0 of 1000.

## Side effects

- **Whole-game build:** `tools/build_game.py` compiles 250/250 units and links.
- **Objects:** `objcmp --norm` against the baseline build differs in exactly 5
  objects:
  - `Bike.obj`;
  - `GridNode.obj`;
  - `D3DIMSoultreeShadowNearMisses.obj`;
  - `ProjectedShadowNearMisses.obj`;
  - `TerrainShadow.obj`.
- **Functions:** per-function `percmp` shows only the 7 target COMDATs changed,
  plus two `GridNode.obj` sections:
  - the removed `GridRoundToInt`;
  - its `??_H` vector constructor iterator, which had been compiled inside
    the old frame pragma region and is now the ordinary frameless form.

  `??_H` is not in the linked map. In the linked comparison, only the 7
  target functions change score:
  - The masked bytes at score 1.000 rise from 873574 to 873926 (+352, which
    is `TintCasterVertices`).
  - The strict bytes stay at 837499.
  - The "bodies call a bound function retail's body does not call" count
    falls from 2 to 0. Those were the `__ftol` and `GridRoundToInt` calls.
- **`/QIfist`:** the three shadow sample objects are byte-identical with and
  without it, so the flag is removed from their `config/game_build.json`
  entries. Their `reason` texts are updated.
- **Exact-function gate (`win4.sh`):** strict 3173/3173, 2258/2258, 756/756,
  13400/13428 and 2102/2102, all unchanged.
- **Bindings:** `tools/audit_bindings.py` reports 244 files, 14506 bindings
  and 0 findings.
- **Clang:** no clang-cl is installed, so `make *-clang` was not run.
  - zig's clang 0.16, with `-target x86-windows-msvc` and `-O2`, accepts the
    header. It needs no extra flag, and also accepts `-fms-extensions
    -fasm-blocks`.
  - It inlines the helper with the same `fld; mov eax, [ptr]; fistp [eax]`
    shape in an ebp frame.
  - So the header does not break the Clang ABI check. Clang's float code
    around the helper (SSE `movss`) differs, as it always does.
- **Tests:**
  - The score pins of the two Bike targets were updated by hand, in 5 test
    files and 2 fixtures:
    - SelectRiderPose: extent 2436 -> 2176, strict 107 -> 664;
    - ComputeSlideAngle: extent 1075 -> 1028, strict 152 -> 404.
  - The SHA pins were repinned with `repinloop.py`.
  - The rest were updated by hand:
    - the `test_shadow_getter_connections` pin for D3DIM slot 30;
    - the object relocation counts (`Bike.obj` 1104 -> 1087,
      `D3DIMSoultreeShadowNearMisses.obj` 53 -> 47, the clipper-global
      total 4597 -> 4591).
  - All 64 tests in the 50 files that name a touched unit, header or config
    pass.
- **Static check:** `tools/static_check.py` passes after
  `tools/decompilation_progress.py`, which counts the new header.

## Second round: the other 18 functions

After the helper was approved, 17 of the remaining 18 functions were converted
the same way. LightVertices (0x0049e4a0) was left to separate work
([Third round](#third-round-lightvertices)).

- **Stand-ins removed:**
  - `FistpFloatToInt` under `/QIfist`, in every converted sample;
  - the static behavior-repair `FloatToInt` in `Terrain.cpp`;
  - `X87FloatToInt` in `TrackOverlay.cpp`.
- **Frame pragmas removed** from every converted function. In
  `LightManagerLighting.cpp` the region now covers LightVertices alone.
- **`/QIfist` dropped** from twelve `config/game_build.json` entries. It stays
  for `LightManagerLighting.cpp`, for LightVertices. `/Op` was dropped from
  `CharacterMotionFourPose.cpp` as well: the helper's float parameter is the
  binary32 slot that `/Op` stood in for.

Scores are measured the same way as above. match_one runs with the unit's
configured flags before and after, masked where an unbound call or global
is left. The linked columns give masked / strict, before -> after.

| Function | VA | match_one before | match_one after | Linked masked | Linked strict |
|---|---|---|---|---|---|
| `BonusObjectManager::ShowValue` | 0x0048d1e0 | masked 47, aligned 168/257 | masked 54/772, aligned 243/257; later **strict 864/864** | 0.867 -> 0.967 | 0.608 -> 0.955 |
| `KrustyBike::PickTrick` | 0x0048d780 | - | masked 49/256, aligned 85/97; later **strict 291/291** | 0.804 -> 0.874 | 0.776 -> 0.874 |
| `KrustyBike::SelectRiderPose` | 0x0048e3e0 | strict 166/2744, aligned 504/718 | strict 173/2744, aligned 543/718; later strict 2729/2744 | 0.789 -> 0.842 | 0.744 -> 0.827 |
| LightAny | 0x0049e6b0 | masked 155, aligned 512/892 | masked 137, aligned 565/892; bound 2026-12-07 with the colour cast inline: strict 382/2764, aligned 584/867 | unbound | unbound |
| LightOne | 0x0049f1c0 | aligned 368/590 | aligned 397/590; bound 2026-12-07: strict 53/1808, aligned 406/590 | unbound | unbound |
| LightAmbientPlusOne | 0x0049f8d0 | aligned 405/681 | aligned 517/681; bound 2026-12-07: strict 244/2235, aligned 544/697 | unbound | unbound |
| `Character::ApplyMotionAtPhase` | 0x004a8bf0 | - | strict 65/81, aligned 26/28; later **strict 81/81** | 0.667 -> 0.929 | 0.381 -> 0.929 |
| `Character::ApplyMotionBlendAtPhase` | 0x004a8c50 | - | masked 95/891, aligned 296/341 | 0.879 -> 0.948 | 0.618 -> 0.772 |
| `Character::ApplyFourMotionBlendAtPhase` | 0x004a9050 | - | strict 146/2138, aligned 472/677 | 0.758 -> 0.890 | 0.414 -> 0.411 |
| `ParticleManager::Render3D` | 0x004bac60 | masked 174, aligned 446/773 | masked 191/2347, aligned 455/773 | 0.712 -> 0.731 | 0.446 -> 0.435 |
| `Scene::Tick` | 0x004eab00 | masked 655, aligned 252/306 | masked 856/910, aligned 278/306; later **strict 958/958** | 0.941 -> **1.000** | 0.725 -> 0.833 |
| `Terrain::PrepareGeometry` | 0x00507610 | masked 388/591, aligned 207/219 | masked 450/587, aligned 189/219; bound 2026-12-07: strict 586/783, aligned 193/219 | unbound | unbound |
| `Terrain::QueryGround` | 0x00507c10 | masked 48/3224, aligned 458/970 | masked 287/2765, aligned 814/970 | 0.899 -> 0.902 | 0.222 -> 0.429 |
| `NameOverlay::Tick` | 0x00518f30 | masked 4/408 | **strict 205/205** | - -> **1.000** | - -> **1.000** |
| `DropTextOverlay::Setup` | 0x0051af00 | masked 127/325, aligned 104/126 | strict 230/361, aligned 119/126; later **strict 361/361** | 0.853 -> 0.972 | 0.701 -> 0.964 |
| `DropTextOverlay::Tick` | 0x0051b070 | masked 30/130 | **strict 123/123** | - -> **1.000** | - -> **1.000** |
| `VisibilityClipper::TestBox` | 0x0052f570 | masked 705/1388, aligned 325/464 | masked 912/1258, aligned 380/464 | 0.796 -> 0.892 | 0.669 -> 0.816 |

A "-" in the before column means only the linked score was taken. "unbound" means
the function has no symbol binding in the linked map. `NameOverlay::Tick` and
`DropTextOverlay::Tick` had no linked row before, because their old bodies
were not bound.

Whole game, linked (`tools/linked_accuracy.py`, 2832 -> 2834 entries):

- masked: byte-weighted score 1161312 -> 1162566, exact functions 2661 -> 2664;
- strict: 1115840 -> 1117932, exact functions 2647 -> 2649.

Only the converted functions change score, and `Bike::SelectRiderPose`
changes too, from the parameter-order swap (masked 0.706 -> 0.712, strict
0.681 -> 0.694). LightVertices is unchanged (0.754 / 0.677).

**Emulation** (`tools/emu_diff.py`, the same four control words, configured
flags). The only differences from the previous bodies:

- `terrain_prepare_geometry`: 28 / 28 / 28 / 28 -> 0 / 0 / 0 / 0.
- `scene_tick`: 0 / 0 / 61 / 0 -> 0 / 0 / 0 / 0. Retail faults in those
  61 runs at 0x67f, and the new body now matches it there.
- `motion_blend` (396 at 0x67f) and `four_pose` (907 at 0x67f) are
  unchanged. Every mismatch is a run in which retail faults.

`motion_start`, `krusty_trick_pick`, `drop_text_setup`, `drop_text_tick`,
`scoreboard_show_value`, `kb_select_rider_pose`, `particle_render3d`,
`terrain_query_ground`, `visibility_testbox` and `grid_light_vertices` stay
at 0 everywhere. `four_pose` stays at 0 at 0x27f and 0x7f without `/Op`.

**The helper's argument copy (open).** Some sites in retail copy the
argument into the float home through the FPU (`fld; fstp [ebp+t]`), and
others with an integer move. Both occur in the same function: TestBox has an
integer copy at +0x3bf and an FPU copy at +0x43d. Two other definitions were
tried:

- B, `float t = value; __asm fld t`;
- C, a `double` parameter with `float t = (float)value`.

Both make PrepareGeometry masked-exact (587/587, aligned 215/219), but cost
more elsewhere. Linked whole game, B against A:

- masked 1162566 -> 1162498: ShowValue 0.967 -> 0.955, Blend 0.948 ->
  0.939, FourPose 0.890 -> 0.866, TestBox 0.892 -> 0.894;
- strict 1117932 -> 1117957.

The plain form stays. The copy is decided by context at each call site,
not by the helper's definition alone.

**Remaining per-function differences** (none of them is a different asm
sequence; no other hand-written asm was found in these bodies):

- KrustyBike::SelectRiderPose (strict 2729/2744, in `KrustyBike.cpp`; the
  extent matches) and Bike::SelectRiderPose (strict 2381/2396, in
  `Bike.cpp`; was 827, candidate 2168 bytes, now the extent matches). Retail
  repeats identical clamp arms. Three source changes stop VC6 merging them:
  - each clamp takes its expression straight
    (`poseParam = KbRange(EXPR, lo, hi)`), not a shared named `x`;
  - one function-scope `idx`;
  - the steer lead `0.75f - smoothedValue` is named before the pose stores,
    as retail reloads it.

  Bike also needed KrustyBike's earlier clamp forms (BikeAtLeast as
  `x > lo ? x : lo`, the smoother step through BikeAtMost, `(t * -0.25f) +
  1.0f`, crossover case 1 storing poseParam first). In both, `(lead * 3.99f)
  - idx` then closes two of the three one-instruction scheduling slips: retail
  issues `fisub [idx]` straight after the fmul. The third is the same in both:
  retail loads the smoother pointer and 1.0f between `fld poseSmoothTime` and
  `fcom FLT_MAX` in the smoother reset. [BIKE.md](BIKE.md#selectriderpose) lists the
  reset forms tried. Emu `kb_select_rider_pose` and `bike_select_rider_pose`
  each give 0 of 800 at 0x27f/0x7f and 0 of 800 at 0x67f/0xe7f, with 0 retail
  faults.
- Character::ApplyMotionBlendAtPhase (masked 95/891; frame 0x184 vs retail
  0x224, a gap of 0xa0 = 2 x 0x2c + 6 x 0xc). Retail calls CharacterPose's
  out-of-line constructor 0x004a8930 (`mov eax, ecx; ret`) twice inside
  BlendFirst's expansion (0x004a8dc7, 0x004a8dd2, on ebp-0x1f8 and
  ebp-0x224). It also gives the three unused weighted sums distinct
  temporaries (ebp-0x100..-0x1cc in steps of 0xc), where the sample reuses
  `wa, wb, sum`. A scratch copy with both changes did two things:
  - two pose locals of a type with a declared, non-inline constructor;
  - nine sum temporaries.

  That copy gave retail's frame exactly (0x224, every retail slot offset
  present), 1010 of 1011 bytes and 82 diff lines (131 before). It was not
  kept: the sample is another agent's, and CharacterPose would need a
  declared constructor defined in Motnctrl.cpp (0x004a8930 lies in its
  extent). That is strong inference, not yet checked against the other
  callers.
- Character::ApplyFourMotionBlendAtPhase (strict 146/2138; frame 0x314 vs
  0x4d8). The same cause applies. Retail makes seven 0x004a8930 calls
  (three in the first BlendFirst expansion, four in the second; 57 calls
  in all against 50). With an out-of-line constructor on all four pose
  locals and nine distinct sum temporaries, the scratch copy overshoots by
  exactly one pose (frame 0x504, 58 calls, 2212 bytes against 2138). The
  first expansion's missing constructor call is still unexplained; the
  sample's comment has the inlined-first-constructor hypothesis. The other
  callers of 0x004a8930 are 0x004a71ef/0x004a71fb (two) and
  0x004a77f1..0x004a7815 (four).
- VisibilityClipper::TestBox (strict 1000/1358): in the screen-rectangle loop
  retail copies each corner value into the helper's argument through the FPU
  (`fld; fstp`) where VC6 gives an integer move.
  [VISIBILITYQUADTREE.md](VISIBILITYQUADTREE.md#visibilityclippertestbox)
  lists the forms tried.

**Where `Terrain.cpp` includes the helper (open).** `PrepareGeometry` and
`QueryGround` use the helper. The include sits after `Render3D` and
`CastSegment`, just before PrepareGeometry, not with the other includes at
the top; a second include before QueryGround, where it stood while
QueryGround was the only user, is empty under the include guard. With the
include at the top (measured then), the header's one extra declaration
shifts VC6's declaration-count tie-break
([VC6_OPERAND_ORDER](VC6_OPERAND_ORDER.md)) for `Terrain::Render3D`
(0x00506220), which drops from strict exact to 3171/3173. That is a
compiler-state effect, not evidence of where the original included the
header. Where the original declared the helper, and whether its
`Terrain.cpp` had a different declaration count before `Render3D`, is not
known.

## Third round: LightVertices

`LightManager::LightVertices` 0x0049e4a0 (then `samples/render/LightManagerLighting.cpp`,
now `src/krusty2/LightEmitter.cpp`) was the last of the 25. Its three colour
channels now call the helper the way the three workers in that file do. All 25 functions now use `FloatToIntFistp`.

```cpp
FloatToIntFistp(((float)manager->vertexRed[i] * (1.0f / 256.0f)) *
                    (float)((*LightingVertexDiffuse(colors, i) >> 16) & 0xff) - 0.5f, &r);
```

- **Removed:**
  - `FistpFloatToInt`, the `/QIfist` stand-in;
  - the `#pragma optimize("y", off)` region around LightVertices, the last frame pragma
    a fistp function had;
  - `/QIfist` from the unit's `config/game_build.json` entry. No game-build entry
    takes `/QIfist` now.
  - `samples/common/FistpFloatToInt.h` itself, which had no caller left.
- **No lever was needed.** The bytes match with the helper alone. In retail, the
  pointer homes of `&r`, `&g` and `&b` are hoisted out of the loop, and the three
  values sit in the dead parameter slots. VC6 produces the same layout from the plain
  helper calls.

| | match_one strict | aligned | candidate bytes |
|---|---|---|---|
| Before (`FistpFloatToInt`, `/QIfist`, frame pragma) | 298/516 | 114/167 | 516 |
| After (`FloatToIntFistp`, no flag or pragma) | **513/513** | 167/167 | 513 |

Both rows were scored with a scratch bindings file that maps the `__FILE__`
string, `DebugFree`/`DebugMalloc`, the three workers and the two float constants.
Without it, match_one reports masked 268/464 before and 461/461 after.

Linked (`tools/linked_accuracy.py`, before -> after; the totals are the sum of
retail bytes x score over its 2834 rows, and exact means score 1.000):

- LightVertices: masked 0.754 -> **1.000**, strict 0.677 -> **1.000**;
- whole game masked: 1163677 -> 1163803, exact functions 2674 -> 2675;
- whole game strict: 1120439 -> 1120605, exact functions 2659 -> 2660.

**Emulation:** `grid_light_vertices` (`-n 400`, the four control words) gives
0 / 0 / 0 / 0 before and after, with 0 retail faults.

**Side effects:**

- `objcmp --norm` against the baseline build differs only in
  `LightManagerLighting.obj`.
- `percmp` shows that only the LightVertices COMDAT changed. The three workers
  are byte-identical without `/QIfist`.
- The `win4.sh` gate is unchanged.

**Open:** `LightingColorByte` (the workers' truncating colour cast, once
`samples/render/LightColorByte.cpp`, now an out-of-line helper in
`src/krusty2/LightEmitter.cpp`) was split out only so that it could stay without
`/QIfist`. Retail inlines that cast. Moving it back inline would change the
workers' bytes. Tried 2026-11-29 as a `static inline` body
(`return (int)(channel * 255.0f);`); the casts written in place give the same
bytes. Each cast site then matches retail's `fld; fmul 255.0; call __ftol`,
but with no cdecl call left the loop count moves into edi (`lea edx, [edi-1]`
where retail has `dec edx`). match_one, masked and aligned, before -> after:

- LightAny: 137/2296 -> 144/2272, but aligned 565 -> 545/867;
- LightOne: masked 55/1680 -> 47/1668, but aligned 397 -> 404/590;
- LightAmbientPlusOne: masked 188/2167 -> 244/2143, aligned 526 -> 544/697.

LightVertices stays exact. Not kept, because two workers lose on one
measure. LightAny is also far off for another reason (frame 0x104 against
retail's 0xe8).

## AGENTS.md rule

Adopted 2026-11-28 in a broader form (AGENTS.md work loop, step 5): inline
assembly where retail's bytes show the original had it, as readable `__asm`
mnemonics with the evidence recorded and emulator agreement checked; never
`_emit`, byte arrays or asm for ordinary compiler output.
