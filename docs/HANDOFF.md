# Handoff (2026-11-29)

This is where matching and readability work stood when the 2026-11-27..29
session stopped. It gives the current gates, how to reproduce them, what is
worth trying next and what has already been ruled out. The standing rules are
in [AGENTS.md](../AGENTS.md). Status per function is in
[NEAR_MISS_INDEX.md](NEAR_MISS_INDEX.md), [FAR_MISS_TRIAGE.md](FAR_MISS_TRIAGE.md)
and [REBUILD_GAPS.md](REBUILD_GAPS.md). Source-shape levers are in
[VC6_MATCHING.md](VC6_MATCHING.md#source-shape-levers). Git history holds the
chronology. Replace this file when the state changes; don't append to it.

## Where things stand

| Gate | Value |
|---|---|
| Calibration (`config/decompilation_progress.json`) | 3051/3053 exact pairs, 3104 cases, 3097 strict rows, 3081 distinct. The two nonexact pairs are FollowRacer 0x4a9d20 and 0x4a9e80. |
| Physics runner `python tools/run_physics_samples.py --strict` | 1095/1154 strict exact |
| Game build `python tools/build_game.py` | 224/224 TUs compile and link. Gameplay is unverified by this gate. |
| `tools/audit_bindings.py` | 228 files, 14435 bindings, 0 findings |
| Full pytest suite (with private inputs) | 688 passed, 11 skipped, about 30 min |
| `make test` (no private inputs) | 699 tests OK, 213 skipped |

Every linked nonexact body now has a differential emulation case in
`tools/emu_cases/` (224 case modules). The linked-build census in FAR_MISS_TRIAGE.md
found no behavioural difference in any of them, so the remaining misses are
scheduling, register-allocation or layout differences, not gameplay bugs.

Naming and readability are close to saturation. About 185 `field_0x` members
remain (last count), most of them write-only, and those stay placeholders under
the evidence rules. The view headers are mostly retired, and one raw offset
cast remains. The only samples left are kept on purpose: `Vec3SetXcu*`,
`VectorOps`, `BikeVec3Ops` and FollowRacer have position-only ownership
evidence, so they stay in `samples/`.

## Last stretch (newest first)

| Commit | Change |
|---|---|
| 88eed16b, 5891643e | The gearbox views VehicleSpeedState and TireAux are folded into EngineGearbox, and its destructor is the shared 0x464e90. VehicleWheelAux stays a view, because dropping its forward declaration costs CreateRacers 6 bytes. SoultreePhysicsBaseObject +0xfc is a Vec3. KbSink loses its phantom slots. Terrain +0xbe8 is 3 in all 51 retail tracks. See NAMING.md. |
| 4b957d0c, d8b4e20e | TerrainVec3 is folded into Vec3. The free operators are in `math/Vec3Ops.h`, and Terrain.cpp emits `Vec3::operator*=` itself. SimulateLookAhead goes 1742 -> 1763. CollisionVec3 is not a name-only fold: its constructor is declared only. See NAMING.md. |
| (measured, not committed) | Folding CollisionVec3 into Vec3 costs 14 functions and gains none (whole-build `linked_accuracy`, 885820 -> 868067 exact bytes). Both its out-of-line constructor and its member-store operators are needed. See NAMING.md "CollisionVec3 fold measured". |
| Vehicle shock views retired | Bike/Vehicle use Suspension.h's InlineShock/RotatingShock; VehicleWheel `inlineShock`/`rotatingShock`. AddWheel keeps int parameters and ApplyShockForces a plain-struct view (both measured). The ShockVec3 -> Vec3 fold is blocked by the declaration window. See NAMING.md "Vehicle shock views retired". |
| dc7096ff | D3DIMSoultreeShadow::BuildShadowVertices 0x446f40 is exact, 147 -> 1524/1524. It uses an indexed loop so the induction pointers are formed after the guard, reads mesh fields in place, and tests `k <= count - 3`. |
| fe5a943b | Terrain::QueryGround 0x507c10 goes 319 -> 1634/2963. Changes: one GetCellCorners call per arm, one function-scope `face`, the flip stored back into `face`, and a named inverse. |
| c64f21da | Five emu cases close the far-miss coverage gap. TerrainVec3 operator*, operator/, operator+ and TerrainNormalize are bound (0x5015b0, 0x43c890, 0x421cb0, 0x5087b0), which makes QueryGround measurable. |
| fb919820, 2eaa1eef, b8dc610a | Exact matches: Bike::ComputeSlideAngle and Scene::Tick. AccumulateContactForces improves with a named zero vector. |
| e95ce235, 0975ee36, 15bc4613 | Naming passes. Lighting and terrain-shadow samples moved into their units. |

## Reproduce

Run from the repo root in Git Bash. VC6 SP3 and the retail exe are private
inputs (see [TOOLCHAIN.md](TOOLCHAIN.md)).

```bash
export VC6_ROOT="$(pwd -W)/work/vc6sp3-disc" MCM2_EXE="$(pwd -W)/work/game/mcm2.exe" PYTHONPATH="$(pwd -W);$(pwd -W)/tests"
python tools/match_one.py SRC VA SIZE SYMBOL_SUBSTRING [-q]   # one function; without -q prints the instruction diff
python tools/build_game.py                                    # whole game
python tools/linked_accuracy.py --retail "$MCM2_EXE" [--strict]
python tools/emu_diff.py CASE --compile -n 400 --fpcw 0x27f,0x7f
python tools/run_physics_samples.py --strict
PYTHONPATH=. python tools/audit_bindings.py --retail "$MCM2_EXE" --vc6-root "$VC6_ROOT"
```

Pass a symbol substring that includes the class to `match_one.py`. For example,
`BuildShadowVertices` alone matches ShadowReceiver's 1-byte stub first;
`BuildShadowVertices@D3DIMSoultreeShadow` is unambiguous.

### Pre-push routine

1. `PYTHONPATH=. python tools/static_check.py`. Without PYTHONPATH it errors,
   and a pipe can hide the error.
2. `build_game.py` prints `Linked`.
3. `audit_bindings` reports 0 findings.
4. Sentinel functions are unchanged. Each one guards a known
   declaration-count or layout window:

   | Function | Source | VA | Size |
   |---|---|---|---|
   | Terrain::Render3D | `src/krusty2/broadphase/Terrain.cpp` | 0x00506220 | 3173/3173 |
   | FillFileList | `src/reconstructed/SelectGamePicProcs.cpp` | 0x004f17a0 | 2258/2258 |
   | PCStartupDlg::AddCircuitRow | `src/reconstructed/ProCircuitProcs.cpp` | 0x004d59a0 | 756/756 |
   | BikeRace::CreateRacers | `src/reconstructed/BikeRace.cpp` | 0x00419970 | 13400/13428 |
   | Scene::ReadLight | `src/reconstructed/SceneManager.cpp` | 0x004eb570 | 2102/2102 |
   | ManagedTextureGroup::DrawSelection | `src/reconstructed/ManagedTextureGroup.cpp` | 0x0050ef70 | 1834/1834 |

5. `env -u MCM2_EXE -u VC6_ROOT PYTHONPATH=. python -m unittest discover -s tests`.
   This is what CI runs. It catches a test that only skips correctly when the
   private inputs are present.
6. Commit. Run the full pytest suite with the environment exported:
   `python -m pytest -q -p no:cacheprovider -rf tests`.
7. Fetch, check `git log main..origin/main`, push, then check `gh run list`.

## Next targets

The shift-recoverable ranking below is aligned or masked bytes minus strict
bytes from `linked_accuracy.py`. Bodies with a large gap often have one early
divergence that shifts every byte after it. QueryGround and BuildShadowVertices
were both of this kind. For each one, read the full `match_one` diff and fix
the first divergence.

| Function | Shift-recoverable | Strict | Notes |
|---|---|---|---|
| DrawCurrentLod | 2645 | 2288/7856 | Was 751. Per-component vector copies put `this` back in esi. Left: mode 2's facing keeps worldNormal on the x87 stack, mode 8 rereads localVertices, 0x10 bytes of temporaries. See FAR_MISS_TRIAGE row 15. |
| IntersectSegment | 1831 | 626/4140 | Was 165. Now allocation: retail keeps nx/ny in ebx/edi and p1 in edx per region, the build gives p1 edi. See GRIDDRAW.md. |
| VisualCue::Tick | 1783 | 268/2816 | Register allocation only: the build caches 0 in ebx (`cmp byte, bl` for `hasFinished`), retail in edi (tests through cl) with ebp for the PointAt copy. With that one test replaced by `== 2` as a diagnostic the source gives 2735/2796, retail's epilogues and tail merges. See KRUSTY3DOBJECTS.md. |
| CarProcedural::Tick | 1582 | 2840/2909 | Was 604. 771/782 insns; left: x87 operand order in the `back` normalisation and blend, two copy stores scheduled early. See CARPROCEDURAL.md. |
| SimulateAIFrame | 1442 | 4073/4112 | Was 2153. Frame slots now retail's; left: the ground clamp kept on the x87 stack, cross-row operand order in the angular-velocity sum and the rear lever. See FAR_MISS_TRIAGE item 9. |
| ComputeBounds | 1088 | 227/2020 | Was 211. 131/189 frame accesses at retail offsets (was 24). Open: retail splits the extent copy by field over three 12-byte regions; frame 0xa8 against 0xc0. See FAR_MISS_TRIAGE item 6. |
| ControllerAngles | 1007 | 3137/3878 | Was 570. Frame, size and calls now retail's; left: term order of four product sums, two cross-copy schedules, the x block's t*y/t*z reloads. See FAR_MISS_TRIAGE row 16. |
| SendStartMessage | | 942/2148 | Was 933. The grid draw takes its key before the id (retail reads the id after rand()). Left: start-block allocation, the build keeps the racer total in ebp for the whole function where retail gives it esi up to MakeRandomNames and then compares its home. See FAR_MISS_TRIAGE row 32. |
| TerrainShadow::BuildShadowVertices 0x509aa0 | | 1781/1788 | Was 296. The D3DIM twin's shape plus a wrapped vertex-buffer test and a `data` local for the test and count (the vertex argument reads `cell->data`), so retail's per-arm reload follows. Left: the outcode AND pairs c1 & c2 in retail, c0 & c1 here (3 insns); source order does not move it. See FAR_MISS_TRIAGE row 88. |
| Terrain::QueryGround 0x507c10 | | 2934/2963 | Was 1634. All 970 instructions aligned, 0 instruction diffs. Left: the v and heights arrays trade frame slots (retail heights ebp-0xf0, v ebp-0xe0). See FAR_MISS_TRIAGE. |
| BaseQuarryEvent::LoadEventObjects 0x4de590 | | 5876/7952 | Was 2044; same size now, identical up to the animation loop but for slot homes. Left: register allocation in the animation loop (retail reloads the entry table for both arms and enters the rotated loop with a jmp), esi/edi in the key-framed arm, spilled-scalar homes below 0x1c. See QUARRYSTUNTEVENT.md. |

### Worked recently; little left without a new idea

- FollowRacer pair
- SelectRiderPose (fld/mov/mov/fcom scheduling)
- Motion blends
- TestBox
- TintCasterVertices 350/352
- QuadTree Insert and Remove
- Scene::ReadAnimations 5289/5335
- AccumulateContactForces 460/483
- DistributeContactForce (SIB order)
- Physics rows close to exact: Scale, the Vehicle constructor, CollisionRelativeFrame, the HullVsHull family, ApplyWheelDriveAndFriction, ResolveContactImpulse, RotatePose, SetMatrixIn and UpdateLeanFromNormal

FAR_MISS_TRIAGE.md "Not worth another attempt" lists rows whose exhaustive
sweeps ended in a register-allocation diagnosis.

## Hazards

- **Declaration-count windows.** A header edit can move `.rdata$r` COMDAT
  order through VC6's declaration-count tie-break. Render3D is the known
  sentinel. VC6 also lays out `.bss` statics by name, so renaming a static can
  move it; those stay placeholders.
- **Path-dependent pin.** The SceneManager pin in
  `tests/fixtures/soultree_attachment_emitters_objects.json` fails in a git
  worktree. Never repin it from a worktree.
- **Decorators.** Never put code between `@unittest.skipUnless` and its class.
  A helper placed there broke CI once (fixed in 006a19ac).
- **Line endings.** Tracked sources are CRLF. `sed -i` and
  `tools/decompilation_progress.py` can leave LF behind, so check
  `git diff --stat` for whole-file churn.
- **Agent worktrees.** Agents work in `.claude/worktrees/` and deliver
  `git diff HEAD` patches. Apply each one with `git apply -3`, then regenerate
  `docs/DECOMPILATION_PROGRESS.md` instead of merging it. One worktree ended up
  with two headers reverted to old placeholder names from an unknown source, so
  check `git status` before taking a patch.
- **Ignored helpers.** `work/tmp-audit/` holds untracked convenience scripts:
  `win4.sh` runs the sentinel table above, `tests-for.sh` lists the tests that
  touch a regex, and `objcmp.py`/`percmp.py` diff objects per COMDAT. They are
  not part of the repo. The commands above are the tracked equivalents.
