# Handoff (2026-12-18)

How to pick the work up. The plan, the definition of done and what is left
are in [ROADMAP.md](ROADMAP.md); the standing rules in [AGENTS.md](../AGENTS.md);
the numbers on the [progress page](STATUS.md); every nonexact function, with
its accepted reason, on [NONEXACT.md](NONEXACT.md); what to try next on a near
miss in [MATCHING.md](MATCHING.md#next-targets). Git history holds the
chronology. Replace this file when the state changes; don't append to it.

## Resuming

1. Install the private inputs ([BUILDING.md](BUILDING.md)) and export the
   environment below (Reproduce).
2. `make status`, then `python tools/build_game.py` and the gates in the table
   below. Every one should read as it does there.
3. Take the next open ROADMAP item. Waiting on the user: the live runs of a
   source build (W2; a console session, as RDP breaks DirectDraw), the
   `D:\aardvark\VC\krusty2\` build path for retail's `__FILE__` strings, and
   the release tag.
4. Before each push, the routine under Reproduce; read the Hazards first.

## Where things stand

| Gate | Value |
|---|---|
| Calibration (`config/decompilation_progress.json`) | On the [progress page](STATUS.md#current-indicators); the one nonexact pair is SetFollowedRacer 0x4a9e80. |
| Linked census `python tools/linked_accuracy.py --strict` | On the [progress page](STATUS.md#current-indicators), at 32 bytes and at every size (`--min-size 0`); `tools/decompilation_progress.py --census REPORT` copies a strict report into the config, and `tools/accuracy_diff.py` compares two reports. |
| Function registry `python tools/function_registry.py --check` | 187 rows in `config/functions.json`: the 161 nonexact linked bodies, each citing its doc, and 26 doc-quoted extents. static_check checks the rows and their doc citations; prepush compares the measured fields with the census. Each nonexact row carries the census's measured shape and a diagnosis (R 57, S 104), and `--check` holds every R to its shape ([BUILDING.md](BUILDING.md#diagnoses-and-the-measured-shape)). Its page is [NONEXACT.md](NONEXACT.md) ([BUILDING.md](BUILDING.md#function-registry)) |
| Physics runner `python tools/run_physics_samples.py --strict` | On the [progress page](STATUS.md#current-indicators) |
| Game build `python tools/build_game.py` | Every unit compiles and links ([progress page](STATUS.md#current-indicators)); no sample or bring-up code is linked. Last live run 2026-11-05; see ROADMAP W2. |
| `tools/audit_bindings.py` | 206 files, 14339 bindings, 0 findings; `tools/stale_bindings.py` finds no key that no built object names |
| Data comparer `python tools/linked_data_accuracy.py` | Every bound data symbol equals retail: game 734, string literals 2,146, `__real` 340, GUIDs 234, RTTI records 1,266, EH tables 791, all bound (104 bytes unknown: funclet pointers in 5 nonexact functions), vtables and COL words 545 (24 bytes in 6 slots differ; none unknown). Unbound: 33 `.bss` header-static copies, 110 `__FILE__` paths, 20 GUIDs. 124 retail data runs no bound symbol covers, each with a class ([REBUILD_GAPS](REBUILD_GAPS.md#linked-data-accuracy)) |
| Full pytest suite (with private inputs) | 1231 passed, 11 skipped (2026-12-18, 14 min; `test_emu_diff` runs its cases across processes, `MCM2_TEST_JOBS`); it needs a game build in the checkout, or `vehicle_simulate_frame` faults on the retail side |
| `make test` (no private inputs) | 1217 tests OK, 229 skipped |
| Pin registry `python tools/pins.py --check` | 340 pins in 60 groups in `tests/pins.json`, all current. Candidate sizes, strict scores, case counts and relocation inventories of our build live there too: `tools/pins.py --update --for UNIT` repins them after a matching change ([BUILDING.md](BUILDING.md)) |
| Nonexact behaviour proof `python tools/nonexact_proof.py` | All 161 nonexact rows proven, 316,889 of 316,889 bytes: no difference from retail at fpcw 0x27f and 0x7f, every probe reached, every planted mutation caught. 151 rows on d02ab4cb (build-vpacsd87, 71 min at `-j 4`); the six rows W7 round 7 changed again on its build (build-34ybsfi6, 212 s at `-j 4`), the four round 8 changed on its build (build-796nbtaw, 241 s at `-j 4`), and ParticleManager::Render3D 0x4bac60 after its 2026-12-09 form (0.435 to 0.774) on build-c2crv6pj. ReadAnimations runs without retail's own sltPath overflow ([MATCHING.md](MATCHING.md#writelisting-and-readanimations)). |
| Doc lint `python tools/doc_lint.py --summary` | No dead path or anchor in the 157 tracked docs; static_check fails on any rise above `config/doc_lint_baseline.json` ([BUILDING.md](BUILDING.md#doc-lint)) |
| Style lint `python tools/style_lint.py --summary` | 1,445 flagged lines in 434 files; static_check fails on any rise above `config/style_baseline.json` ([SOURCE_STYLE.md](SOURCE_STYLE.md#style-lint-and-its-ratchet)) |

Every nonexact body has a differential emulation case in `tools/emu_cases/`,
and [MATCHING.md](MATCHING.md#nonexact-behaviour-proof) proves each of them: 800 inputs at
both control words, every probe reached, a planted mutation caught. No case
differs from retail. Five rows agree only through a named harness artefact (a
fault at another frame depth, or both runs stopping at the instruction limit
with the same calls), and Scene::ReadAnimations only once retail's own
sltPath overflow is left out of its inputs. The remaining misses are
therefore scheduling, register-allocation or layout differences, not
gameplay bugs. The registry diagnoses the 161 rows from the census's measured
shape: 57 are R (registers, frame slots, spills or scheduling only, every
operand reading the value retail's reads), and 104 are S with a structural
reason cited from the aligned listing (ROADMAP W7).

## Reproduce

Run from the repo root in Git Bash. VC6 SP3 and the retail exe are private
inputs (see [BUILDING.md](BUILDING.md)).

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

`make prepush` (`PYTHONPATH=. python tools/prepush.py`) runs steps 1 to 7 in
order and stops at the first failure ([BUILDING.md](BUILDING.md)). A fresh
worktree needs `work/vc6-crt-atlas/atlas.json` copied in first, or the audit
reports false data mismatches, and a game build (`build_game.py`) before the
pytest suite, or `test_emu_diff` fails on retail-side faults.

1. `PYTHONPATH=. python tools/static_check.py` (the style and doc lints and the function
   registry's check). Without PYTHONPATH it errors, and a pipe can hide the error.
2. `tools/decompilation_progress.py --check`: the progress page and the README's status are current.
3. `build_game.py` prints `Linked`.
4. The strict linked census of that build (`tools/linked_accuracy.py --strict`, written to
   `work/linked-accuracy/`), and `tools/function_registry.py --check-census` on it: the
   registry's measured fields equal the census. A matching change runs `--update` first.
5. `audit_bindings` reports 0 findings.
6. `PYTHONPATH=. python tools/sentinels.py` exits 0: Terrain::Render3D,
   FillFileList, PCStartupDlg::AddCircuitRow, BikeRace::CreateRacers
   (13400/13428), Scene::ReadLight and ManagedTextureGroup::DrawSelection keep
   their strict scores. Each guards a declaration-count or layout window; the
   table, with the window each one guards, is `config/sentinels.json`.
7. `env -u MCM2_EXE -u VC6_ROOT PYTHONPATH=. python -m unittest discover -s tests`.
   This is what CI runs. It catches a test that only skips correctly when the
   private inputs are present.
8. Commit. Run the full pytest suite with the environment exported:
   `python -m pytest -q -p no:cacheprovider -rf tests`.
9. Fetch, check `git log main..origin/main`, push, then check `gh run list`.

For an edit meant to change no code (renames, comments, header tidying):

- `PYTHONPATH=. python tools/token_equiv.py` proves that the C/C++ files
  changed since HEAD differ only in comments and whitespace; it names the first
  differing token otherwise (`--values` equates 0x1c9 with 457).
- `PYTHONPATH=. python tools/objproof.py` compiles every unit the change
  reaches, at HEAD and in the working tree, and classifies each object
  IDENTICAL, NAME-ONLY (with `--map OLD_TO_NEW.json` or `--infer-map`),
  BSS-ORDER, COMDAT-ORDER or CHANGED (needs VC6_ROOT; trees, objects and
  report in `work/objproof/`).
- `PYTHONPATH=. python tools/tests_for.py --why` lists the tests the change can
  reach, through includes, fixture pins and helper imports too, for a quick run
  before step 5.

## Hazards

- **Declaration-count windows.** A header edit changes how many declarations
  each includer sees, and VC6 breaks some ties by that count: register and
  load order in the seven sentinel functions (`tools/sentinels.py`; Render3D's
  two global loads follow the count modulo 64) and the order of `.rdata$r`
  RTTI COMDATs in some objects (NAMING.md). VC6 also lays out `.bss` statics
  by name, so renaming a static can move it; those stay placeholders.
  The held edits (2026-12-14, [UNITS](UNITS.md#header-arrangement)):
  TextureMapManager::Render3D on branch `w3f-held-overrides` (its other
  overrides landed with U6), the inline BaseObject::GetRefCount, GameObject::Step
  and RenderTarget alpha hooks on `icf-held-inline`, and Game's inline
  OpenResources and CreateGameObjects on `game-held-inline`. Together they add
  13 typedef-equivalents ahead of every sentinel, which FillFileList,
  CreateRacers and DrawSelection do not take. `tools/decl_windows.py map`
  gives each sentinel's window for a tree, `shift` a variant's move and
  `solve` the sets of edits that keep them all; prove the chosen set with
  objproof over every unit.
- **DDRAW.H.** VC98's DDRAW.H declares IDirectDrawClipper and
  IDirectDrawPalette as `RenderInterfaces.h` does, so DetectDirectX.cpp and
  the `device_setup_compare` fixture, which include DDRAW.H, must never
  include `RenderInterfaces.h`.
- **Pins that hash label names.** objproof IDENTICAL compares bytes and
  relocation targets, but a pin that hashes `$L` label names (Terrain::Load's
  in `test_terrain_connections`) moves when a header changes the declaration
  count. After a header change, run `tools/pins.py --check --for` with the
  changed paths.
- **Member renames.** `tools/rename_members.py` rewrites a member access per
  line, so a line that also reads another struct's member of the same name
  gets that one renamed too; VC6 then names the other struct, and the line
  needs a hand. Units it cannot compile at /O2 (three test fixtures that the
  tests build at /Od) it skips, and it never sees a unit that reaches the
  header only through a file its test writes (`game_tick_compare.cpp`
  includes the generated `GameTickCandidates.cpp`): grep for the old name.
- **Decorators.** Never put code between `@unittest.skipUnless` and its class.
  A helper placed there broke CI once (fixed in 006a19ac).
- **Line endings.** Tracked sources are CRLF. `sed -i` and
  `tools/decompilation_progress.py` can leave LF behind, so check
  `git diff --stat` for whole-file churn.
- **Agent worktrees.** Agents work in `.claude/worktrees/` and commit on their
  own branches. Cherry-pick their commits with `merge.conflictStyle=diff3`;
  regenerate `docs/STATUS.md` and the two lint baselines
  (`--update`) instead of merging them, and check that every picked source file
  equals the agent's branch. One worktree ended up with two headers reverted to
  old placeholder names from an unknown source, so check `git status` before
  taking work.
- **Macros a unit must see.** `NULL`, `min` and `max` come from the SDK
  headers (`min` and `max` from WINDEF.H through windows.h; STDLIB.H defines
  them for C only). A file that uses one before anything it includes defines
  it fails with C2065, which objproof reports; such files keep `0` and the
  ternary. `src/sdk/SdkCompat.h` goes after `<windows.h>`: its Win32 groups
  sit behind windows.h's own guards. A test that compiles extracted bodies
  behind a reduced prelude defines them as macros (NULL as 0, WINDEF.H's
  `min`), which adds no declaration.
- **Git Bash and `//`.** MSYS rewrites a command-line argument that starts
  with `//` or `/c/` as a path: a source comment passed to a tool that way
  gained a slash. Pass such text through a file, or set `MSYS_NO_PATHCONV=1`.
- **Ignored helpers.** The sentinel, test-selection and object-proof scripts
  under `work/tmp-audit/` and `work/naming/` are superseded by the tracked
  tools above. The wave rename and repin scripts in `work/naming/` are still
  untracked.
