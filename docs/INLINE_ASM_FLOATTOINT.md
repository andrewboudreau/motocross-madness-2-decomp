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

**Provisional:**

- The name `FloatToIntFistp`.
- The parameter order `(int* out, float value)`, chosen to match the
  repository's existing call shape.
- The header `src/krusty2/math/FloatToIntFistp.h`.

No symbol, string or `__FILE__` reference names any of them.

```cpp
inline void FloatToIntFistp(int* out, float value)
{
    __asm fld value
    __asm mov eax, out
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
| PrepareGeometry (unbound) | 0x00507610 | 1 |
| `Terrain::QueryGround` | 0x00507c10 | 2 |
| `TerrainShadow::BuildShadowVertices` | 0x00509aa0 | 6 |
| (unbound) | 0x00518f30 | 1 |
| `DropTextOverlay::Setup` | 0x0051af00 | 2 |
| DropTextOverlay::Tick (unbound) | 0x0051b070 | 1 |
| `VisibilityClipper::TestBox` | 0x0052f570 | 6 |

## What was changed

- **New header:** `src/krusty2/math/FloatToIntFistp.h`.
- **Seven target functions converted.** Each now calls the helper, replacing
  its stand-in:
  - `BikeFloatToInt`: a software round-to-nearest-even;
  - `FistpFloatToInt`: an `__int64` cast under `/QIfist`;
  - `ProjectedShadowFloatToInt`: a range-checked `__int64` cast under `/QIfist`;
  - `GridRoundToInt`: a call to the X87FloatToInt body.

  Each stand-in has been removed from its file.
  `samples/common/FistpFloatToInt.h` stays, because other samples still use it.
- **`ComputeSlideAngle`, two further source changes.** Both are inferred from
  the bytes, and both pay off only once the helper is in place:
  - The decay block is written as a static inline helper that is called on
    each decay path. Retail has two identical copies; the old version used a
    `bool decay` flag and one shared copy.
  - `driveSlideAngle` is stored by an if/else instead of a ternary.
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
| `Bike::SelectRiderPose` | 0x00406ae0 | 107/2396 | 664/2396, aligned 394/607 | 0.566 -> 0.706 | 0.563 -> 0.681 | `BikeFloatToInt` |
| `Bike::ComputeSlideAngle` | 0x0040c000 | 152/1075 | 404/1028, aligned 253/272 (255 with the helper alone) | 0.760 -> 0.934 | 0.706 -> 0.934 | `BikeFloatToInt`, the `decay` flag |
| `D3DIMSoultreeShadow::BuildShadowVertices` | 0x00446f40 | 122/1533 | 147/1524, aligned 375/468 | 0.891 -> 0.955 | 0.665 -> 0.678 | frame pragma, `/QIfist` |
| `GridNode::IntersectSegment` | 0x00483d40 | masked 178/3984 (call to `GridRoundToInt`) | 165/4140, aligned 1218/1387 (was 1188) | 0.916 -> 0.938 | 0.520 -> 0.528 | frame pragma, `GridRoundToInt` |
| `ProjectedShadow::RenderShadow` | 0x004db8c0 | masked 31/1096 (`__ftol` unresolved) | 159/1136, aligned 197/375 | 0.738 -> 0.814 | 0.452 -> 0.447 | `/QIfist`, `ProjectedShadowFloatToInt` |
| `ProjectedShadow::TintCasterVertices` | 0x004dc2b0 | masked 88/375 (`__ftol` unresolved) | 350/352, aligned 119/121 | 0.774 -> **1.000** | 0.346 -> 0.983 | frame pragma, `/QIfist` |
| `TerrainShadow::BuildShadowVertices` | 0x00509aa0 | 660/1788, aligned 425/518 | 296/1788, aligned 445/518 | 0.875 -> 0.952 | 0.702 -> 0.855 | frame pragma, `/QIfist` |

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
  register order of `vertexBuffer[totalVertices + i]`: `fld [eax+edx]` where
  retail has `fld [edx+eax]`. None of these forms moves it:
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

## Not converted

The other 18 functions in the table also show the helper. Most of them are
samples that currently use `FistpFloatToInt` under `/QIfist`, with a frame
pragma (the table in
[GAME_BUILD.md](GAME_BUILD.md#frame-pointer-units)). They were left alone in
this experiment.

If the exception is approved:

- convert those 18 functions the same way;
- drop the frame pragmas that only stand in for the asm;
- drop `/QIfist` wherever the helper was the unit's only float-to-int
  conversion;
- update the docs that describe the old stand-ins:
  - [REBUILD_GAPS.md](REBUILD_GAPS.md) (the inline-asm table);
  - [GAME_BUILD.md](GAME_BUILD.md) (`ProjectedShadowFloatToInt`, `GridRoundToInt` and the frame-pointer table);
  - [GRIDDRAW.md](GRIDDRAW.md);
  - `src/krusty2/shadow/README.md`.

## AGENTS.md rule

Adopted 2026-11-28 in a broader form (AGENTS.md work loop, step 5): inline
assembly where retail's bytes show the original had it, as readable `__asm`
mnemonics with the evidence recorded and emulator agreement checked; never
`_emit`, byte arrays or asm for ordinary compiler output.
