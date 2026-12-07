# Motocross Madness 2 decompilation

Reconstruct readable C++ that reproduces the retail x86 executable under VC6 SP3.
The source compiles and links into a Windows `mcm2.exe`. Functions making up
about 72% of its game-code bytes are byte-for-byte equal to retail; 169
functions still differ.

[Where things stand](docs/HANDOFF.md) · [Finish plan](docs/ROADMAP.md) ·
[Decompilation progress](docs/DECOMPILATION_PROGRESS.md) ·
[Matching guide](docs/VC6_MATCHING.md) ·
[Setup](docs/TOOLCHAIN.md) · [Codex Cloud](docs/TOOLCHAIN.md#codex-cloud) ·
[Agent workflow](AGENTS.md) ·
[Zero to Hero slides](https://andrewboudreau.github.io/motocross-madness-2-decomp/presentations/zero-to-hero/)

## Status (2026-12-07)

| Measure | Value |
|---|---|
| Source build | 224/224 translation units compile and link: 190 in `src/reconstructed`, 31 in `src/krusty2`, 2 bring-up units and 1 sample |
| Linked census | 2669 of 2838 bound functions of 32 bytes or more are strict exact: 855,211 of 1,184,520 bytes (72.2%); 169 differ |
| Calibration | 3053 of 3055 selected targets strict exact, in 3106 cases |
| Live runs | A source build last ran on 2026-11-05: boot, menus, a race on the Donner Pass stunt quarry (rider, standings, radar and speedometer drawn), back to the menu, exit (640x480x16, hardware Direct3D under the runtime shim). The current build has not been run live since, and gameplay beyond that run is unverified. |

Calibration counts selected targets, not the whole game; the linked census is
the whole-game figure. [HANDOFF.md](docs/HANDOFF.md) gives the current gates
and how to reproduce them, and [ROADMAP.md](docs/ROADMAP.md) what is left.

## Play the demo on Windows 11

1. Put your copy of the Motocross Madness 2 trial (the folder with
   `mcm2.exe`) in `work/game/MCM2demov2`.
2. Install VC6 ([TOOLCHAIN.md](docs/TOOLCHAIN.md)).
3. Run `python runtime/build.py --stage work/run/demo`
4. Run `work/run/demo/mcm2.exe`. Accept the license, then click OK.

Details: [runtime/README.md](runtime/README.md).

## Project layout

| Directory | Purpose |
|---|---|
| `src/reconstructed/` | Matched class source and retail address bindings |
| `src/krusty2/` | Units promoted under their retail file names |
| `src/bringup/` | Bring-up code: stand-ins for the shadow edge set-up and fill (0x461d60, 0x461e60) and the auto-race test hook |
| `samples/` | Unfinished candidates and compiler/behavior probes |
| `mcm2tool/`, `tools/` | Binary analysis, compiler invocation and matching |
| `config/` | Reviewed ranges, hashes and compiler profiles |
| `tests/` | Parsing, matching and candidate-behavior regressions |
| `runtime/` | New DLLs that let the retail demo run on Windows 11 |
| `port/` | Planning for Windows rebuilds and Linux/Steam Deck ports |
| `docs/` | Current findings and usage |
| `analysis/`, `generated/`, `work/` | Ignored evidence, filename skeletons and build output |

Start with [BaseObject.cpp](src/reconstructed/BaseObject.cpp). All six emitted
bodies match VC6 SP3 `/O2` without `/G6`, with relocations resolved. Unproven
semantic names and original source ownership remain explicit.

## Build the reconstructed C++

```powershell
python tools/build_game.py --vc6-root work/vc6sp3-disc
```

This compiles every `src/**/*.cpp` plus explicitly reviewed candidates listed
in `config/game_build.json`, using authentic VC6 SP3, and links a Windows
executable. `--compile-only` checks compilation separately. GNU Make users can
run `make game` or `make game-compile`.

Each run keeps its objects, compiler logs, import libraries and linker log in
a fresh `work/game-build/build-*` directory. `work/game-build/latest.json`
records the last result. The build uses no retail code and no address bindings
to resolve symbols. To run the executable, stage it next to the demo's data
with the runtime shim. [Source build](docs/GAME_BUILD.md) says how, what is
still missing, and what has been verified live.

## Run matching checks

Install private inputs using [TOOLCHAIN.md](docs/TOOLCHAIN.md), then:

```bash
python3 tools/with_private_env.py -- make analyze
python3 tools/with_private_env.py -- make vc6-gate
python3 tools/with_private_env.py -- make status
make static-check test
```

An owned installer is an alternative: `make bootstrap INSTALLER=/path/to/MCM2PCG.exe`.
The private bundle already contains the EXE; it does not need the full installer.
Native Windows commands are in the setup guide. VC6 is the matching authority;
clang checks exercise ABI/tooling only. Public CI runs input-free tests.

## Reconstruction guides

- [Class/layout evidence](docs/CLASS_MODEL.md)
- [FollowCamera](docs/FOLLOW_CAMERA.md)
- [Code and library ownership](docs/PROVENANCE.md)
- [CRT identity and address atlas](docs/VC6_CRT_ATLAS.md)
- [Allocation accounting](docs/ALLOCATION.md)
- [Category/source navigation](docs/CATEGORIES.md)
- [Terrain cleanup and category lifetimes](docs/CATEGORY_PILOTS.md)
- [EcoSystem](docs/ECOSYSTEM.md)
- [External references](docs/REFERENCES.md)

Do not commit game data, Microsoft toolchain files, generated objects, private
bundle URLs or tokens. Keep private inputs in ignored directories or an external
cache. Git history holds superseded reports; current docs describe what is known,
what remains unresolved, and how to reproduce it.
