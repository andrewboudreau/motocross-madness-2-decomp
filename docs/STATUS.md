# Decompilation progress

> Last reviewed: **2026-12-19** · Retail executable: `31fde4cc686a5ee89ef9095b90235325b195596867ecacefe511263e1509b874`

The source builds the whole game. In the linked build,
**2703 of 2860 bound functions of 32 bytes or more (74.1% of their bytes)**
are strict exact: every byte equals retail once relocations are resolved. A
function counts when a `*.bindings.json`, a calibration case or a manifest
entry names its retail address; library code is not scored.

The reviewed calibration suite, compiled with VC6 SP3, has
**3062 of 3063 selected function targets (100.0%)** strict exact
in **3114 cases**; repeated retail address/extent pairs
count once. That percentage measures the active target set,
**not 100.0% of MCM2**: targets are chosen because they are useful or
tractable.

## Current indicators

| Indicator | Current value | What it means |
|---|---:|---|
| Linked census, bodies of 32 bytes or more | **2703 / 2860 strict exact; 880,272 of 1,187,298 bytes (74.1%)** | Bound functions the build links, each compared with retail's body (2026-12-19, revision `25d753d4+dirty`) |
| Linked census, all sizes | **3401 / 3558; 893,755 of 1,200,781 bytes (74.4%)** | The same at every size; most small bodies are trivial virtual functions and forwarders |
| Nonexact linked functions | **157**: 102 structural, 38 scheduling, 6 spill, 5 reg-only, 3 frame+reg, 3 frame-only | The function registry's rows, each with its doc ([NONEXACT.md](NONEXACT.md)) |
| Translation units | **193** | Every `.cpp` under `src/krusty2/` but those another unit includes (`config/game_build.json`); no sample or bring-up code |
| Strict VC6 exact targets | **3062 / 3063 (100.0%)** | Unique retail address/extent pairs in the reviewed calibration run |
| Physics runner | **1095 / 1155** strict exact | `tools/run_physics_samples.py --strict`; not part of the calibration count |
| Canonical reconstructed implementation files | **193** | `.cpp` files under `src/krusty2/` |
| Canonical reconstructed headers | **234** | Layout and interface declarations, including support-only headers |
| Canonical C++ source lines | **131,017** | Physical lines in the canonical `.cpp` and `.h` files; not a completion percentage |
| Retail source-path strings | **111** | Navigation evidence; reconstructed files are not one-to-one with original TUs |
| Recovered RTTI types | **252** | Confirmed type descriptors, not necessarily reconstructed classes |
| Retail `.text` virtual size | **1,368,518 bytes (1.31 MiB)** | Broad code-section denominator; includes library code, thunks and padding |

## What the numbers cover

The linked census compares the bodies the game links with retail's, function
by function, with `tools/linked_accuracy.py --strict`. It leaves out library
code (LIBCMT and the SDK libraries, identified separately) and any function
no binding names, and a share of bytes is not a share of the work: the
functions that still differ are the hardest. Calibration and the physics
runner compile selected targets on their own, as regression suites; neither is
added to the census. Source lines compare readable C++ with optimized machine
code, so they measure size, not completion, and retail's `.text` includes the
CRT, thunks and padding.

“Exact” means all bytes in a defensible function extent match after independently
supported relocations are resolved. The calibration snapshot covers
the cases of `config/calibration_cases.json` under `vc6_o2_mt`. Relocation-masked
matches, near matches, clang-only checks and skeletons do not qualify.
See [the match contract](MATCHING.md#match-contract) for details.

## Updating this page

After a strict census, at 32 bytes and again with `--min-size 0`, copy its
counts into `config/decompilation_progress.json` and render:

```bash
python tools/linked_accuracy.py --strict
python tools/decompilation_progress.py --census work/linked-accuracy/report.json
make progress
make progress-check
```

After a reviewed strict calibration run or a physics run, edit their numbers
in the config and run `make progress`. The source inventory, the translation
units and the nonexact rows are computed from the tree, so a commit that adds,
removes or edits a canonical `.cpp`/`.h` file or a registry row must also
commit the output of `make progress`; that needs no compiler. `make
static-check` and the repository-check GitHub Action fail with a diff when
this page or the README's status is stale. The check uses no proprietary
executable or compiler; the measured numbers remain an explicit checked-in
snapshot.

Reproduce the calibration with the [private-input setup](BUILDING.md):

```bash
python3 tools/run_calibration.py --compiler vc6 --profile vc6_o2_mt --vc6-root "$VC6_ROOT" --exe "$MCM2_EXE"
```

Inspect every result: the runner reports nonmatches as data and its exit status
alone does not prove strict matching. Reviewed calibration revision:
`calibration rerun after W7 round 6 (BuildNodeTexture, ModifyMesh and PayOutRace exact), 2026-12-07`. Source inventory counts reflect the current tree
and do not imply every body in those files matches.

### Caveats recorded with the snapshot

3062 of 3063 unique retail address/extent pairs passed strict comparison in 3114 calibration cases using authentic VC6 SP3 (Windows, native CL.EXE). There are 3107 strict rows and 3099 distinct source/address/extent cases among them; multiple source definitions may share a retail address. Every strict comparison resolves all relocations or has no relocation bytes. The one nonexact pair is the MPFollow.cpp near miss SetFollowedRacer (0x4a9e80). The seven bindings-free CompilerShapeProbe rows have no strict comparison; they remain deliberate regression probes. RTTI/source-path and .text figures retain their hash-pinned executable provenance.
