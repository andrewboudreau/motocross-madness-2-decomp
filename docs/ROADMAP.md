# Finish plan

What is left before the MCM2 reconstruction counts as finished, how each part is
checked, and in what order to do it. The numbers come from a nine-way audit on
2026-12-07 at `848543b1` (build `build-scxy4ya3`). [HANDOFF.md](HANDOFF.md)
holds the day-to-day gates and hazards; this file holds the destination. Replace
rows as they close; Git history keeps the chronology.

## The finish line

The project is finished when all five claims hold. Each one has its own check
and is reported separately (AGENTS.md: readiness, byte matching, source quality
and library identity are separate claims).

| # | Claim | Check |
|---|---|---|
| 1 | **Complete.** Every retail game function and game data object has canonical source in its original unit. Nothing links from `samples/` or a bring-up folder, and there are no link aliases. | `rebuild_coverage` unattributed 0; `config/game_build.json` has no `candidate_sources`, bring-up units or `link_aliases`; `.CRT$XCU` 352 entries in retail order; `.rsrc` built; bound data 0 differing bytes |
| 2 | **Faithful.** Every function is strict-exact or an *accepted near miss* (defined below). | linked census: every nonexact body has a registry row with diagnosis R or S, a search record and a passing behaviour proof; calibration, physics, audit and sentinels green |
| 3 | **Working.** The source-built game plays like retail. | both trial tracks as close to retail under the fixed clock (`runtime/d3drm/replay.c`) as retail is to itself; 20 race-to-menu round trips without a fault; #36 closed |
| 4 | **Reads like the original.** One flat `krusty2` folder of retail-named units in retail link order, period C++ in the developers' voice, names from evidence. | style lint baseline 0; unit manifest checks (exact names, link order, function order); no view types or vector puns except rows the bytes block, each with a `//! codegen` tag and a doc row |
| 5 | **Honest and maintainable.** Docs state current facts, status pages are generated, one function registry, one pin registry. | doc lint (no dead paths, no stale numbers); `make prepush` green; CI green; README agrees with the latest build |

### Accepted near miss

A nonexact body is accepted when it sits in its canonical unit in retail order
and has all of these:

1. A registry row with the current strict score, size and first divergence.
2. A diagnosis. **R**: the strict census measures the body R-shaped
   (identical, frame-only, reg-only, frame+reg, scheduling or spill): it
   makes retail's calls in retail's order, each jump enters the same block,
   and once registers and frame offsets are masked each basic block holds
   retail's instructions, its x87 instructions in retail's order, differing
   only in the order of the others or in the dword moves, callee-saved
   pushes and pops and reload jumps of another register allocation, every
   paired operand reading the value retail's reads (no misread);
   `function_registry.py --check` holds each R row to it
   ([BUILDING.md](BUILDING.md#diagnoses-and-the-measured-shape)).
   **S**: a named structural reason cited from the aligned listing, such as
   retail dead code that VC6 removes, or an inline boundary.
3. A search record: the levers and sweeps tried, and why each surviving form
   fails the no-compiler-gaming test (both questions in AGENTS.md and the
   vc6-match skill). The stopping rule is a bounded plausible-form search plus
   the frame, register and lever reports, all without a natural exact form.
4. A behaviour proof: its emu case passes at fpcw 0x27f and 0x7f with at least
   800 cases, every probe address is reached, and a planted mutation is caught.

## Where things stand (2026-12-07)

The game build, the linked census, calibration and the physics runner are
measured on the [progress page](STATUS.md#current-indicators), generated from `config/decompilation_progress.json`.
The rest of this table is the plan's starting point.

| Measure | Value |
|---|---|
| `audit_bindings` | 222 files, 14351 bindings, 0 findings; `stale_bindings` 0 keys that no built object names |
| Vtable audit | 7315/7317 slots ok, 2 informational |
| Whole-image coverage | every byte of 0x401000..0x533040 attributed but 0x463a30 (now registered); no game code from retail bytes; nothing stubbed |
| Live runs | last source-build run 2026-12-22, beside retail ([status](BUILDING.md#source-built-run-status)) |
| Source | 467 files, 136,275 lines; 74% of comment lines are decompilation artifacts (addresses, offsets, match status) |
| Units | 103 of the 107 confirmed unit entries carry their retail name in exact case (U1; the other four are U3 merges); 3220/3244 functions in retail order; 118/174 units identical in layout |
| Placeholders | 325 `field_0x`, 134 padding members, 8 `UnknownVirtualSlotN`, 678 `reinterpret_cast`s, 76 link aliases |
| Docs | 301 tracked Markdown files, no dead path or anchor (`tools/doc_lint.py`); the notes saying the game does not link were rewritten as history (2026-12-07) |

## Workstreams

Effort is agent time: S under a day, M days, L weeks. "Proof" names the check
each batch must pass before it is pushed.

### W0. Truth and registration (S, first)

- Done 2026-12-07:
  - Calibration snapshot and progress page refreshed; ProcessCameraInput
    0x463a30 has its calibration case.
  - Terrain::PrepareGeometry 0x507610 is registered at 783 bytes and fully
    bound (strict 586/783). Its per-frame reset now clears Grid1's own-texture
    count 0x66529c, as retail does, instead of a private static (a behaviour fix).
  - The LightManager workers are registered at their full extents in
    `src/krusty2/targets.json` (LightAny 2764, LightOne 1808,
    LightAmbientPlusOne 2235) and strictly measured. The light-colour cast is
    inline as in retail, which removes a build-only function.
  - The VCRInterface::Tick extent (2412, with its jump table) is registered.
  - SceneManager's `_$E2/5/8/11` stubs are rebound from Griddraw's copies
    (identical `jmp +0x10` bytes) to its own 0x4ecb70/0x4ecbc0/0x4eccc0/0x4ecd10.
- The public false claims are fixed (README, VC6_MATCHING intro, GAME_BUILD
  "Current gaps", BUILD_TO_RACE, UNIT_LAYOUT figures, HANDOFF gates, and 89
  slice docs that said the game does not link).
- The shadow edge set-up 0x461d60 and fill 0x461e60 left the bring-up folder with W3.
- Proof: calibration, `audit_bindings`, `progress --check`, `make test`.

### W1. Safety tooling (M, before the bulk refactors)

Promote the untracked helpers the last month relied on and add what the
refactors need. Each tool gets tests.

| Tool | Replaces or adds |
|---|---|
| `tools/sentinels.py` | `work/tmp-audit/win4.sh`; all seven declaration-window sentinels |
| `tools/tests_for.py` | `tests-for.sh`; test selection that also finds fixture pins |
| `tools/objproof.py` | `objcmp.py`, `percmp.py`, the rename proof scripts; verdicts IDENTICAL, NAME-ONLY, COMDAT-ORDER, BSS-ORDER, CHANGED, with an old-to-new name map |
| `tools/token_equiv.py` | proves comment and whitespace edits change no code token (`--values` for numeric respellings) |
| `tools/style_lint.py` | artifact and style rules with a ratchet baseline in `config/`, run by static_check |
| pin registry | one file for every object and function hash, `--update` to repin, instead of 30 fixture files |
| `tools/nonexact_proof.py` | runs every nonexact body's emu case at both control words, checks probes and a planted mutation |
| `make prepush` | static_check, progress check, build-and-link, audit, sentinels, input-free tests in one command |

Status 2026-12-07: all eight are in. The pin registry holds 224 pins in
`tests/pins.json`; `tools/pins.py --check` recomputes them and `--update`
repins at two roots ([BUILDING.md](BUILDING.md#pin-registry)).
`tools/nonexact_proof.py` ([MATCHING.md](MATCHING.md#nonexact-behaviour-proof)) proves
every nonexact row: on 9a5d84447 (build-zquicnml, 2026-12-22) all 157 rows, 307,026
bytes, none differing from retail. Scene::ReadAnimations proves once
retail's own sltPath overflow is left out of its inputs
([MATCHING.md](MATCHING.md#writelisting-and-readanimations)). The
style lint stands at 12,959 flagged lines (`docs/SOURCE_STYLE.md#style-lint-and-its-ratchet`).

### W2. Live validation and #36 (M, needs the user's console session)

**#36, static findings.** The fault is retail's own unguarded read at
ReadDialogResource 0x46a920 + 0x38 (`mov edx, [ecx+0x28]` through
`LpGame->renderTarget`); the dumps' bytes at EIP equal retail's.
`PCGame::SwitchDisplayMode` 0x4c04a0 deletes the render target and stores 0
before switching. `PCRenderTarget::InitializeRenderTarget` 0x4c4f80 deletes
itself and returns 0 when a Z-buffer, AddAttachedSurface, CreateDevice, GetCaps
or texture-format step fails. All three callers (0x453900, 0x45e810, 0x499ca7)
ignore the result. The 12 functions on this path match retail instruction for
instruction (addresses masked). So the null comes from a failed mode switch under
the runtime shim, not from the reconstruction. Ranked causes:

1. A switch to a large user-chosen mode (f68b4045 saw 3840x2160).
2. A saved mode index past the end of a shorter mode list.
3. The switch back to 640x480 when leaving a race.

The four matching crashes are all from 10/30 and share one stack pointer.

1. Run today's build with `MCM2_AUTORACE` on both trial tracks.
2. Instrument the shim: Z-buffer attach and format results, the mode table,
   the first frame `renderTarget` is null. Reproduce with retail first (hardware
   renderer, 3840x2160); if retail fails the same way, the cause is
   environmental. Fix in `runtime/`: cap or remap large modes, release the
   emulated back buffer and Z-buffer with the primary, keep the mode list
   stable between sessions. All three are in the shim (7d2d43fc; the fixed
   mode table, [runtime/README.md](../runtime/README.md#display-emulation));
   the live check is open.
3. Retail against retail with the fixed clock must give identical state logs;
   then retail against the source build, with opponents and scripted input.
4. Race-to-menu soak, 20 round trips.

Live steps need an active console session (RDP breaks DirectDraw), and the user
accepts the demo EULA.

Status 2026-12-22: all four steps ran, and
[Source-built run status](BUILDING.md#source-built-run-status) has the results.
Step 3's condition was wrong: retail does not repeat itself under the fixed
clock, so the test is whether the source build agrees with retail for as long
as retail agrees with itself, and in these few runs it does. #36 did not recur at 1920x1080 or 2048x1536, and is closed.
On 2026-12-25 a person finished a solo race on the source build, through the
podium to the menu. Left: a mouse that was dead on that day's first launch and
worked after a restart, cause unknown.

### W3. Completeness (M)

- Shadow fill: done 2026-12-07. `src/krusty2/FillTriangle.cpp` holds the
  edge constructor 0x461d60 (strict exact: a constructor around the inline-asm
  FloorDivMod) and the rasteriser 0x461e60 (compiled C, near miss 653/1636).
  `X87FloatToInt.h` is deleted, and AutoRaceTick left the game for the
  runtime's port, so the bring-up folder is gone.
- FollowRacer pair: done 2026-12-07. PickFollowedRacer matched and moved into
  MPFollow.cpp (then FollowRacer.cpp) with SetFollowedRacer; `candidate_sources` is empty and no
  sample is linked.
- The four reader-less `kVec3` initializer sets (32 functions, 1,040 B):
  attribute them from initializer-table and `.bss` order. The
  precompiled-header model ([PRECOMPILED_HEADERS](compiler/PRECOMPILED_HEADERS.md):
  retail's set-bearing units were `/YX` creators) narrows each set to its two
  neighbours but decides none, and `.bss` does not decide either. A blanket
  `/YX` build costs 2 exact functions, so the build stays without one.
- Static initializers: 358 entries against retail's 352 (378 before
  2026-12-19, 390 before U5's first part; `tools/static_initializers.py`).
  CollisionCharacter, CollisionOverlap, BoxTransform, CrossProduct and
  OrientationAngles no longer include `Math3D.h`: retail's table and `.bss`
  have no set where they sort, and only their 20 `$E` entries and vectors
  changed. Left: 22 entries retail lacks (BikeRaceDebugState's six debug
  lines, which wait for W6; the Math3D.h sets of SoultreeDrag,
  SoultreePhysicsMethods, VehicleReset and VehicleWheelAttachment, header
  inlines or W6 merges), and the build lacks the reader-less sets' 16
  ([UNITS](UNITS.md#count-against-retail)).
- Resources: done 2026-12-07. `src/krusty2/mcm2.rc` (the icon group and the
  version block; retail has no dialogs) is built with VC6 RC, and the icon comes
  from the user's game copy at build time (never committed). The linked `.rsrc`
  equals retail's 12,288 bytes once its six data-entry RVAs are taken relative
  to the section; it sits one page lower because `.data` is 0x800 bytes short
  ([BUILDING](BUILDING.md#resources)).
- Data: the comparer covers vtables, RTTI and EH tables since 2026-12-07
  (every EH table bound and equal since 2026-12-08), and
  each of the 124 retail data runs no bound symbol covers has a class (108 `__FILE__` paths, 10 unreferenced values, 3 library or assembly data, 2 table ends and 1 string tail;
  [REBUILD_GAPS](REBUILD_GAPS.md#linked-data-accuracy)). Compiled
  through retail's `D:\aardvark\VC\krusty2\` path, 110 of retail's 111
  `__FILE__` strings match ([BUILDING](BUILDING.md#retails-source-path), 2026-12-25). Left: the 13 `.bss`
  header-static copies (the four Math3D.h files above; W4); the 3 differing vtable slots (2 name Game's
  CreateGameObjects, inline in retail but held on branch `game-held-inline`,
  and TextureMapManager's slot 14 waits on branch `w3f-held-overrides`: both
  move declaration-count windows, as do the inline bodies on branch
  `icf-held-inline`; [UNITS](UNITS.md#header-arrangement)); the 20 AMSTRMID
  GUIDs, whose library is not VC6's.
- Library identity: done 2026-12-07. The CRT atlas is regenerated with span
  attribution ([CRT_ATLAS](compiler/CRT_ATLAS.md#span-attribution)). The x87
  span loops 0x548b60/0x549038 are the one Masm613 object the Rich header
  counts beyond the 35 linked LIBCMT ones, a game assembly module (strong
  inference; its provider is unknown).

### W4. Original units (L, about 20 sessions)

Retail compiled 107 named units (plus about 90 unnamed) from one flat folder,
`D:\aardvark\VC\krusty2\`, linked in case-insensitive alphabetical order.

| Batch | Work | Main risk |
|---|---|---|
| U0 | Done 2026-12-07: `tools/move_unit.py` (dry run by default; rewrites cases, targets, tests, fixtures, docs, config, includes and `__FILE__:` binding keys, and reports what it will not rewrite) and `config/units.json` from `tools/unit_manifest.py` (222 units, all 107 retail names; link-order ratchet 35 today, 30 planned). [UNITS](UNITS.md#moving-units) has the recipe. The U1 dry run plans 2,114 edits in 221 files, 74 findings for a person (68 stems that are also class names) and 19 pins to re-run | none |
| U1 | Done 2026-12-07: 13 renames to retail names; every confirmed unit name is now spelled as retail spells it except the four U3 merges | objproof 99 units IDENTICAL, the 10 case-only renames differ only in their `__FILE__` literal and the 3 respelt units compile IDENTICAL under their old names; 21 pins repinned (digests only); census unchanged, `accuracy_diff` 0 regressions |
| U2 | Done 2026-12-07: every unit and header in one flat `src/krusty2` (683 files, 14,566 references rewritten), SDK stand-ins in `src/sdk`, one physics manifest `src/krusty2/targets.json`, the READMEs folded into the docs. Not taken: one DebugAlloc.h. Dropping `core/`'s forwarding headers changes AddCircuitRow, CreateRacers and three fixtures, because the number of included files is a compiler input | token_equiv 659 files; objproof 212 IDENTICAL and 10 COMDAT-ORDER (RTTI record order) with each folder as its own root; calibration, physics and census unchanged; full suite 977 passed |
| U3 | Merges with strong evidence. Round 1 done 2026-12-07: PCKeyboardDevice and PCMouseDevice into PCJoystickDevice, renamed PCInputDeviceType (confirmed); Vehicle slots 78 and 79 into KrustyBike.cpp; RenderTarget into Griddraw rejected (its only evidence was an identical-code fold). Round 2 done 2026-12-07: VehicleMethods' other ten bodies into Bike.cpp, TerrainDrawState into Terrain.cpp, CollisionVectorHelpers into ConstraintMethodCollisionModel.cpp, UIDialogTick into gameui.cpp, and the manifest's fold rule; VectorCalls stays its own file (its only anchor is a pick-any copy). Done 2026-12-14 on the user's word, raising the style lint's per-file cast counts (Terrain.cpp 38 to 41, Shock.cpp 0 to 2): TerrainSupport into Terrain.cpp and InlineShockAxis into Shock.cpp, which waited on branch `u3r2-held`. TextureCache's gather (CacheTexture, ManagedTexture), CollisionQueries and FollowRacer went to U4 as renames (TextureCachePage, TextureManaged, CollisionOverlap, MPFollow); KrustyBikeState and BikeClassData into KrustyBike.cpp later | two sentinels sit in merge targets; one merge per commit, `accuracy_diff` 0 regressions |
| U4 | Done 2026-12-07: 21 units renamed so that their names sort where retail links them: BitString, BoundingBoxTree, BoxTransform, ColorBlend, CollisionOverlap, DetectDirectX, FillTriangle, KeyboardMouse, KrustyZone, Mechanics, Mechanism, MPFollow, NetComPort, ParticleEmitterSteam, Physics, Powertrain, ProjectedCamera, TaskSwitch, TextureCachePage, TextureManaged and WinIme ([UNITS](UNITS.md) gives each name's evidence; a name chosen only to fit its bracket is provisional). Math3D merged into Mechanics.cpp and MoveBox moved to BoundingBoxTree.cpp, where retail links it. Link-order ratchet 31 to 5 today, 29 to 4 planned. Left: PlacementQueries into ObjectPlacement.cpp needs four reinterpret casts (the user's decision, or W6's views) | objproof: the renames IDENTICAL, the merges gain only the moved definitions |
| U5 | Fold the files with no unit evidence into their owners. Part A done 2026-12-07, 15 files: the data of VisibilityControlState, SoultreeState and TextureSurfaceState by the `.data`/`.bss` range that holds it; the folds CharacterDefaults, UIControlDefaults, UIEditBoxEvents, StatsOverlayDefaults, CollisionObjectTick, StartupListConstructors, GroundFogableObject, GUIManagerHooks, BackgroundImageHooks and ZoneInterfaceLifetime by class; the fragments VehicleDefaults and SoultreePositionValue by caller. Part B done 2026-12-08, 202 units to 196 with every code byte unchanged: QuatState into Mechanics.cpp, KrustyBikeState into KrustyBike.cpp, SceneCallbacks and SceneArchiveFinderLifetime into SceneManager.cpp, GameplayDefaults split into Mechanism.cpp, Powertrain.cpp and racesnd.cpp, CollisionCallbacks into ConstraintMethodCollisionModel.cpp, and 8 of GraphicsState's 12 globals and 6 of BikeRaceDebugState's 12 into the units that read them. The files that stay are in [UNITS](UNITS.md#files-without-an-owning-unit) with their owners: the vector helpers and SoultreePhysicsMethods go with their headers (U6), VehicleWheelAttachment and BikeRaceDebugState's debug lines wait for declarations (W6), BikeClassData for its record at `0x0056cb80`, DeviceSetupState looks like an object of its own between DeviceSetup.obj and dirlist.obj, and Rectangle2DState has adjacency only. Elsewhere: HiResMeterStorage and D3DIMPositionValue need a cast or a view (W6), SoultreeDrag and VehicleReset are header inlines (U6), and DirectXGuids and NetworkGuids went into PCVideoCard.cpp with T2's GUID block (2026-12-13) | which object emits each body; a data move needs the data comparer |
| U6 | Done 2026-12-14 as far as the windows allow ([UNITS](UNITS.md#header-arrangement)): four narrow `*Core.h` class headers merged into their full ones (GhostMod, MorphBastardModifier, D3DIMSoultreeModifier, BikeNumberPainter), `core/GameObject.h` and `core/DebugAlloc.h` gone, DebugAlloc.h and GameObject.h guarded, and so RaceSound's Disable and Enable and ProjectedShadow's Render3D, held since 2026-12-08, are written (vtable slots differing 6 to 3). `tools/decl_windows.py` maps the sentinels' windows and solves which edits can land together; QuerySegmentObstacles is the seventh sentinel. Stay, each with its measured reason: `core/MemTag.h`; the Core headers of KrustyBike, Bike, Vehicle and the two physics bases (a second `kVec3Zero`, the blocked vector views), BikeRace (BikeAI's own debug line) and GUIManager (windows.h against two units' own prototypes); the held TextureMapManager override and inline bodies (13 more typedef-equivalents everywhere, which FillFileList, CreateRacers and DrawSelection do not take); the pick-any vector helpers | declaration counts in every includer |
| U7 | Function order inside units. By the manifest's line order, done 2026-12-08: every unit defines its bound functions in retail order but three documented declare-before-use exceptions (Camera's `Enable` and `OnActivate` moved after its destructor, objproof COMDAT-ORDER) | per unit |

### W5. Source in the developers' voice (L)

Evidence moves out of the source into sidecars; the source keeps at most one
tag per definition:

```
//! nonmatching|asm|retail-quirk|codegen|order[: note] [-> DOC.md#anchor]
```

| Information | Moves to |
|---|---|
| Function and data addresses | `*.bindings.json` (89% already there) |
| Member offsets, vtable slots | generated by `tools/layout_report.py` from the compiler's debug types |
| Match status, scores, forms tried | the function registry and the unit doc |
| Naming evidence | NAMING.md |

| Batch | Work | Proof |
|---|---|---|
| S1 | Done 2026-12-07: address comments where a binding or calibration case holds the address (4,940 comments in 340 files) | token_equiv; objproof 222 IDENTICAL |
| S2 | Done 2026-12-07: offset, slot and size annotations the compiler's layout confirms (4,003 comments in 185 files) | token_equiv 185 files; objproof 198 units IDENTICAL; kept-text check |
| S3 | Prose to unit docs, file headers rewritten, tags added, worst files first. Pilot done 2026-12-07: TrackGame.h and CollisionObject (736 flagged lines to 170; 52 `//!` tags; the evidence in TRACKGAME.md, UIINFO.md, NAMING.md and the new COLLISIONOBJECT.md); the rules are [SOURCE_STYLE.md](SOURCE_STYLE.md). Done 2026-12-07, ten batches, 70 files, 5,151 flagged lines to 2, 482 tags: Vehicle, Bike, Motnctrl, the D3DIM character pair, Terrain, FollowCam, BikeRace.h, gameui; the physics bodies, Tire, BikeAI; the shadows, D3DIMSoulTree, SceneManager.h, Camera.h, SceneCallbacks.cpp; SoulTreePhysics, soultree and the SoultreePhysics headers; the UI and dialog units; the engine core; KrustyBike; Griddraw, SoultreeObject.h, CollisionPoint, the input devices and RenderTarget. The long tail done 2026-12-07: nine themed batches, 337 files, 3,673 address, offset and status comments to 44, 412 tags; SOURCE_STYLE.md now states the rules the batches settled. The sweep of what the batches reported done 2026-12-07: twenty findings, order tags on 32 folds, doc lint 113 to 39 | token_equiv per commit; objproof IDENTICAL |
| S4 | Done 2026-12-07: function braces on their own line (2,043 in 118 files) and `#ifndef NAME_H` guards (174 added, 31 respelt), by `tools/brace_own_line.py` and `tools/include_guards.py`; U3 round 2's sources had none left. MemTag.h keeps `#pragma once` while its `core/` twin exists; DebugAlloc.h and GameObject.h are guarded since U6 (2026-12-14) | token_equiv on every brace; objproof 204 IDENTICAL, 6 COMDAT-ORDER (RTTI record order only); `cl /E` of 14 units differs only in guard lines |
| S5 | Done 2026-12-07: decimal line numbers (430 literals in 34 files, `tools/decimal_line_numbers.py`), `NULL` (2,954 in 129 files, found by clang-tidy, `tools/null_pointer_constants.py`), `min`/`max` (72 ternaries in 15 files, `tools/min_max_macros.py`; a unit without windows.h keeps its ternaries, a swapped form stays only where objproof finds the unit IDENTICAL) and the SDK names in one stand-in, `src/sdk/SdkCompat.h` (178 names from 8 units; [SOURCE_STYLE.md](SOURCE_STYLE.md#spellings)). The second SDK pass, done 2026-12-07, took the files the first left to the S3 batches, PCTexMap.cpp's 110 `DDERR_*` names among them; bikerace.cpp's 13 `DIK_*` defines stay, because including DIKeyCodes.h changes CreateRacers. U3 round 2's files took them when it landed (118 line numbers, 313 `NULL`s, 19 `min`/`max`), all but the SDK names; Terrain.cpp's RGBA macros, GraphicsTest.cpp's RGBA_MAKE and DeviceSetup.cpp's key-code enum are left ([UNITS.md](UNITS.md#sdk-names)) | token_equiv `--values`, then objproof IDENTICAL |
| S6 | Done 2026-12-07: NetThread.cpp's two error messages are the only retail strings that spell identifiers of the game's code. The game pointer is `LpGame` (4,451 uses in 286 files), and `Game::LpNetworkInterface` and `NetworkInterface::LpDirectPlayX` name the members those strings spell ([NAMING](NAMING.md#names-from-retail-strings-2026-12-07)). The DDERR names came with S5's second SDK pass | objproof 72 units NAME-ONLY, 16 IDENTICAL, 3 COMDAT-ORDER (RTTI records); sentinels unchanged |
| S7 | Layout asserts done 2026-12-15: the 74 size and offset checks in ten headers and CollisionCharacter.cpp (61 Vehicle offsets through `VEH_CHECK_OFFSET`) moved to `tests/fixtures/layout_asserts.cpp`, which `tests/test_layout_asserts.py` compiles with VC6 (a copy with one offset changed must fail); Vehicle.h and VehicleCore.h no longer include `<stddef.h>`. The removals shift the declaration windows (each typedef counts two), and `tools/decl_windows.py` found every subset holding; objproof 62 units IDENTICAL, 2 COMDAT-ORDER. Constructor views done 2026-12-15: the per-unit views of the out-of-line constructor `0x00404e60` (BikeVec3Call, BikeAIVec3Call, CollisionVec3Call, ConstraintVec3Call, VehVec3Call, SoultreeOolVec3; CameraVec3Call, WreckerVec3Call) are the shared `Vec3Call` (new Vec3Call.h) and `Vector3Call`, and four duplicate bodies go ([BOUNDINGBOXTREE](BOUNDINGBOXTREE.md#vec3call)); ShadowVec3Call and TerrainShadowVecCall stay with their blocked types. `volatile` kept by the user's decision (2026-12-15): in the FollowCamera constructor, LoadCameraFile and Overlay::RestoreRect it keeps retail's access order on a faulting pointer, which their native tests check; the plain forms would score 0.904, 0.586 and 0.568 against 0.913, 0.594 and 0.475. Done as far as the types allow: the remaining `*Call` names declare retail's out-of-line operator copies, each bound to its own address, and the per-unit helpers left (Wrecker's, the shadows', bikerace's) take the vector types W6 T6 measured blocked | `accuracy_diff` 0 regressions, emu cases; keep with `//! codegen` where a sentinel flips |

S1 (done 2026-12-07). First, the 11 tests that found code by comment text
were anchored on code (`tools/unit_source.py`), and a copy of the tree with
every comment stripped passes them. Of the 335 comment/address pairs, only
three data addresses reached `linked_data_accuracy` through a comment; they
are bound (GR_BitString's mask tables). Then `tools/strip_address_comments.py`
removed the address from 4,940 comments whose address a `*.bindings.json` or
a calibration case maps to the definition or declaration the comment sits
on: 1,494 whole lines went, 1,614 leading addresses and 709 trailing ones
lost the address but kept their text, and 1,123 trailing addresses went.
`token_equiv` finds 340 files equivalent and `objproof` 222 units IDENTICAL.
The style lint's `addr-comment` count fell from 9,573 lines to 4,723: prose
that mentions an address, annotations such as `(ret 4)`, and 842 distinct
code addresses that no bindings file or calibration case holds (ranges, call
sites, instruction addresses and functions without a binding). S3 moves the
prose; a function's address leaves the source once a binding holds it.

S2 (done 2026-12-07). `tools/layout_report.py` compiles every unit with /Z7
and reads VC6's own CodeView types: 908 class records, and 7,769 vtable slots
that all agree with the `??_7` tables the objects define. `--check` compares
the 4,498 annotations in 4,240 comments with those layouts: 4,300 agree, 20
disagree and 178 cannot be verified. `tools/strip_offset_comments.py` removed
an annotation only where every annotation in its comment agrees, and kept the
descriptive text (a word-by-word check): 3,435 comments lost the annotation,
566 went entirely and 2 whole lines went. `token_equiv` finds the 185 files
equivalent and `objproof` the 198 affected units IDENTICAL. The
`offset-comment` count fell from 6,445 lines to 3,370; most of the rest are
offsets inside sentences, which S3 rewords. The 20 disagreements
are comments about another object (18 message fields that name their source's
offsets, one in FollowCamera.h and one in Recorder.h); S3 rewrites them.

### W6. Types and names (L; done 2026-12-13)

| Batch | Work |
|---|---|
| T0 | Done 2026-12-07: `tools/type_census.py` counts all 252 RTTI descriptors (247 defined in `src/`, the 5 CRT classes not) and sorts the 534 other type names by shape and evidence: 41 views (37 tied to 25 RTTI classes), 31 COM, 42 vector, 9 matrix, 411 plain ([EVIDENCE.md](EVIDENCE.md#type-census)). `tools/stale_bindings.py` classified 51 stale keys: 55 entries removed, 1 rekeyed, none left |
| T1 | Done 2026-12-07: one definition per type (`tools/type_census.py`: 534 names, 534 definitions), every object IDENTICAL. 2026-12-13, the leftovers: MorphBastardModifier uses Vector3Call.h (its `MbVector3Call` and link alias go) and `CollisionObject::ignoreList` is a `void**` (both IDENTICAL or COMDAT-ORDER). `QuadTreeObject::objectTypeId` stays a `char`: as `unsigned char` it changes CollisionObject::QueryCollisions, EcoSystem::PrepareGeometry and SoultreeQuadTreeRenderer::PrepareGeometry, so retail compares it signed there and BikeAI's `(unsigned char)` casts are the source's. ProjectedShadow.cpp's constants stay ShadowConstVec3 ([NAMING](NAMING.md#vector-folds)). |
| T2 | Done 2026-12-13. 2026-12-08: each of the game's 22 DirectX 7 and DirectShow interfaces has one declaration under its SDK name, with the SDK's slot order and method names, in the headers of the units that call them ([UNITS](UNITS.md#directx-interfaces)), and SceneItem, MorphBastardNode, CollisionFileStream, TerrainPeakHold and VehicleSteerState give way to the classes they named. Seven unit copies and three aliases (CarProceduralCollision and KrustyUI's two) stay with `codegen` tags: removing one moves the declaration count of an includer whose code depends on it (CreateRacers, AddCircuitRow, FillFileList, DrawSelection or a fixture), and a `src/sdk` header for the interfaces is one more included file, which does the same. 2026-12-13, the GUID block: PCVideoCard.cpp defines retail's 219 GUIDs (`0x00556040..0x00556def`, equal byte for byte) through `src/sdk/SdkGuids.h` under `INITGUID`, so DirectXGuids.cpp, NetworkGuids.cpp and DXGUID.LIB go and no GUID run is uncovered; the EAX set is EAX 1.0's `DSPROPSETID_EAX_ReverbProperties` ([PCVIDEOCARD](PCVIDEOCARD.md#the-guid-block)). Done, but for the seven unit copies and three aliases the declaration counts hold. |
| T3 | Done 2026-12-13: `GameObject::renderContext` is a `RenderTarget*`, and so is every parameter that carries it: SetRenderContext, AttachRenderContext and their overrides, the factories and loaders that pass it on, the `int` contexts of the character, physics, vehicle, shadow, particle, visibility and terrain set-ups, and the `void*` of the grid draw walk and ModelObject's Load (a probe build, a member whose conversion to `void*` is private, found every `void*` it still met). Casts to RenderTarget or PCRenderTarget fell from 329 to 133 (the rest are downcasts to PCRenderTarget), `(int)` casts of the context from 17 to 0. Tire's constructor takes the part name and model node typed; the 63 `modelNode` downcasts to D3DIMSoultreeObject are `static_cast`s. Every object IDENTICAL, NAME-ONLY or COMDAT-ORDER; 72 function symbols rekeyed (54, 13, 4 and 1 per step). Left for T4: the unit views of the render target (TerrainRenderTarget, GraphicsTestRenderer, ParticleRenderContext, CollisionDebugDevice, TerrainHost) and the 18 casts to the ModelObject view |
| T4 | Done 2026-12-13: 14 views give way to the classes they stood for, 41 to 27 (every object IDENTICAL, NAME-ONLY or COMDAT-ORDER; [EVIDENCE](EVIDENCE.md#type-census)). RenderTarget's draw calls take `void*` vertices and `unsigned short*` indices (39 `(int)` casts gone), so the render target views of GraphicsTest, CollisionObject, Griddraw, Grid1, Terrain (with TerrainHost) and the particles go; ModelObject is D3DIMSoultreeObject; the vehicle's input views and KbPad are ControlInterface, JoystickDevice and KeyboardDevice; KbSink and VehicleTicker are Shocks; ParticleTexture is TextureMap; CollisionVegetation is Vegetation. Every header that bikerace.cpp includes is a hazard: dropping a declaration there moves BikeRace::CreateRacers, so VehicleInputMap stays a codegen typedef and GravityBody and SceneTextureRecord stay views. Then ShadowSettings (Game's GetRegistryFlag), TireVehicle (Vehicle; slot 47 takes the Tire its caller passes) and SceneTextureRecord (SoultreeMaterial) go, 27 views to 22, and BikeBodyObj and GravityBody take their classes' slot names for their 53 filler slots. Each of the 22 left carries a tag and a row with its measured cost or reason ([NAMING](NAMING.md#remaining-views-w6-t4)): the CreateRacers, ReadLight and QuerySegmentObstacles windows, the blocked vector types, conflicting member types, a by-value return, and HitOwner, VehicleImpactSink and RaceGateEvent, which stand for no single retail class. 2026-12-13: KbNetBike is KrustyBike, and the bounds overlap tests take CollisionObjects (CollisionBoundingSphere goes); KbRecorder stays a view, since retiring it needs both a stand-in typedef and a no-op cast in BikeRace::Create ([KRUSTYBIKE](KRUSTYBIKE.md)). |
| T5 | Done 2026-12-13. 2026-12-09: the collision shape types are `CollisionShapeType` ([NAMING](NAMING.md#collision-shape-types)). 2026-12-13: ParticleManager::Render3D's render states take their SDK names; Terrain::Render3D's stay numbers, because including D3DConstants.h anywhere before it turns its two tick loads around ([TERRAIN](TERRAIN.md#render3d)). 2026-12-13: pixel formats spelled as their decimal layout codes ([NAMING](NAMING.md#pixel-formats)). 2026-12-13: owner tags are `CollisionOwnerType` (CollisionOwnerType.h, decimal 100-106, 1000-1002, 10001; nothing in retail sets 102 or 1002), in a header of its own because CollisionObject.h reaches bikerace.cpp, whose two course-object literals stay numbers ([COLLISIONOBJECT](COLLISIONOBJECT.md#owner-types)). Done. |
| T6 | Done 2026-12-13. Matrices: D3DIMShadowMatrix4, SoultreeD3DMatrix, VisibilityMatrix, ShadowMatrix and TreeMatrix4 are Matrix4; CollisionMatrix4 (Matrix4's empty constructor costs Tire::UpdateSuspensionProbe 8 bytes) and TerrainMatrix (with ShadowMatrix folded it moves BikeRace::CreateRacers) stay ([NAMING](NAMING.md#matrix-folds)). Vectors: VisibilityBoxVec and the constant vectors of Lzw, Griddraw, Net, Spheres and the emitters are Vec3, and ShadowMatrixIdentity is IdentityMatrix; TerrainShadowVec, ShadowVec3, ShadowConstVec3, ParticleVec3, ShockVec3, CollisionVec3 and Vector3 stay, each with a `//! codegen` row and its measured cost ([NAMING](NAMING.md#vector-folds)). Vector3 as Vec3, with 24 duplicate operators and SoultreeObject's paired spellings removed, still changes VehicleCamera::LookAtTargetPoint, DrawCurrentLod and VisualCue::Tick. Every fold applied is IDENTICAL, NAME-ONLY or COMDAT-ORDER. |
| T7 | Done 2026-12-13. The 19 `UNKNOWN_*` helper macros take names from their bodies (objects IDENTICAL or COMDAT-ORDER), and KrustyUI::BuildGarageScene's six offset-named statics take their roles (a `.bss`-only reorder, same size; the data comparer holds). Nothing else has a use that fixes a meaning: of 179 `field_0x` names, 151 are only declared or stored, and the other 28 are freed-only pointers, an ignored argument, unwritten tie-breakers and unread file fields; the `Unknown*` types and slots keep the reasons earlier waves recorded ([NAMING](NAMING.md#placeholder-pass-w6-t7)). |

Each batch: predict the declaration shift at the sentinels, prove with
objproof, rekey bindings, aliases and fixtures, then build, census, vtable audit,
`audit_bindings`, `check_signatures`.

### W7. Matching (L, runs alongside; done 2026-12-14)

170 nonexact rows on 2026-12-07 (the 168 linked bodies then, plus 0x461d60 and 0x507610): 48
closable with a known lever, 96 register or scheduling only, 21 needing a
re-read of the bytes, 5 unmeasured. The order:

1. Done 2026-12-07: PickFollowedRacer 0x4a9d20 (the retry counter in the
   random-pick branch) and CreatePodiumScene 0x45d480 (x*x held in a double)
   are exact.
2. Probed 2026-12-07 without a match: SetFollowedRacer 0x4a9e80 (216
   spellings), the ProCircuit dialogs 0x4d8fc0 and 0x4d9860 (25 kind/fee
   forms; retail keeps the TrackGame temporary in eax across the kind load)
   and the camera ticks 0x497e20 and 0x465c20. The forms are in FOLLOWRACER.md,
   the ProCircuit unit doc and the camera docs; each needs a new idea.
3. Done 2026-12-07: RadarOverlay::DrawTrackOutline 0x51c720 and the SP and MP
   race-info `HandleEvent` 0x4507a0 and 0x4513a0 are exact (block-scoped
   buffers make VC6 reload through the address kept from the loop test).
   LoadEventObjects rose from 5876 to 6140 of 7952 (the racer iterator at the
   key-framed arm's top). IsSpeedGainBelowLimit stays at 151/230; its forms
   are in [KRUSTYBIKE.md](KRUSTYBIKE.md#isspeedgainbelowlimit).
4. Probed 2026-12-07 without a change: CopyMipLevels (466/558; forms in
   TEXTURECACHEPAGE.md) and SendStateDelta (192/2315; FAR_MISS_TRIAGE has
   the end-block probes).
5. 2026-12-07: WriteTga rose from 418 to 570 of 1074 (one shared close and
   `return 1`); SimulateAIFrame stays at 4073/4112 (16 lean-clamp forms).
   SegmentSegmentDistance rose from 73 to 613 of 1471 on a branch that is
   not merged yet: it moves expected values in two test files. ProjectPoints
   and the ContainsPoint pair were not re-attempted; their docs already list
   the forms, and there is no new idea.
6. Round 6, 2026-12-07: BuildNodeTexture 0x47d470, ModifyMesh 0x4a4c60 and
   PayOutRace 0x4d8c40 are exact. PositionAtTime rose from 299 to 671 of
   843, DrawCircle from 836 to 885 of 917 and CopyRectTo from 364 to 402 of
   750; TextureHasColor's row loop is retail's (75 of 84 instructions
   aligned, from 49) and CreateSurface keeps retail's format list per
   fallback case (557 of 579 aligned). Eight rows have their new forms
   recorded in their unit docs. ReadAnimations 0x4edfe0 lays out its frame
   differently: retail puts vuePath after sltPath.
7. Round 7, 2026-12-07: MeanTextureChannelDifference 0x4cb330 rose from 35
   to 561 of 629 (the channel sums straight into the total, the lock
   results kept `void*`), WriteTga 0x512990 from 570 to 581 of 1074 (the
   descriptor parameter is the byte it fills), GenerateObjects 0x459ce0
   from 521 to 524, EcoSystem::Render3D 0x45b060 from 3714 to 3728,
   UpdateAIRacingLine 0x414370 from 782 to 792 and InterpolateNetworkState
   0x493660 from 2349 to 2351. DitherConvert, NeedsShadowRender,
   CarProcedural::Tick, ControllerAngles, LoadEventObjects and
   BoxCapsuleOverlap record their forms without a change. A named result in
   BoxCapsuleOverlap's projection dot gives retail's calls and all 1300
   instructions aligned, but in the shared QueryDot it turns the exact
   PointSegmentDistance into 89/289, and a second dot helper for one
   function is not plausible source, so it is not taken.
8. The large structural rows (SimulateLookAhead, DrawCurrentLod,
   IntersectSegment, the motion blends, ParticleManager::Render3D,
   WalkVisibilityQuadrants): the mutation search swept each at 48 variants
   on 2026-12-07 with no gain that holds at retail's bytes
   (WalkVisibilityQuadrants' 0.376 -> 0.516 only pairs other blocks,
   GRIDDRAW.md). On 2026-12-08 SimulateLookAhead and ReadDialogResource
   had 200 variants each: none keeps SimulateLookAhead's strict bytes and
   raises its score (BIKEAI.md), and ReadDialogResource has one supported
   swap for gameui.cpp's holder. Their hundreds of sites still need
   budgets steered by the lever scan.
9. Diagnosis, 2026-12-07: `tools/linked_accuracy.py --strict` records each
   nonexact body's shape (masked differences, calls, blocks and the operands
   that read other values than retail's; [BUILDING.md](BUILDING.md#diagnoses-and-the-measured-shape)),
   and the registry diagnoses all 161 rows from it (round 2, 2026-12-07,
   added the spill kind and the ebp-frame rule). 57 are R: 40 scheduling
   inside retail's blocks with the x87 order kept, 6 spills, 5 registers
   only, 3 frame slots only and 3 both; `function_registry.py --fill-r`
   writes them and `--check` holds each to its shape. 104 are S, each with
   a structural reason cited from the aligned listing (block layout,
   operand order, code placement, expression shape, x87 operand form,
   frame, instruction selection, inline boundary, constant registers and
   dead code). FAR_MISS_TRIAGE's class column disagreed with the
   measurement on 44 of the 76 rows still nonexact, and 16 of its rows were
   exact: the registry cut-over retired the column and those rows.
10. Round 8, 2026-12-07: LoadCameraFile 0x4650e0 rose from 429 to 483 of
    1014 (retail's frame). AdvanceMotionInterpolated 0x4a70c0 (census
    score 0.532 to 0.593), ApplyFourMotionBlendAtPhase 0x4a9050 (0.411 to
    0.439) and SimulateLookAhead 0x40eca0 (0.522 to 0.532) moved on the
    census score and the aligned instructions while their strict bytes in
    place fell with their lengths: the motion blends now make retail's
    pose constructor calls but for ApplyFourMotionBlendAtPhase's seven, and
    SimulateLookAhead retail's 132 calls but for the end site's two. Nine
    rows record their forms without a change.
11. Round 9, 2026-12-08: the order and shape checks, then the first
    sweep's leads at retail's bytes. Track::PlaceNear 0x517340 links a
    candidate after filling it (0.626 to 0.630, strict kept); the others
    are recorded in their unit docs as not taken. ProbeNonLocal 0x4ca5a0
    stays open: no spelling has both the `for` loop's bottom and the
    do-while's registers (PCVIDEOCARD.md).

Tools: done 2026-12-07, the whitelisted plausible-mutation search
(`tools/mutation_search.py`, on `sweep_variants.py`) and the
lever-propagation scanner (`tools/lever_scan.py`); two of the first sweep's
eight gains held at retail's bytes (HANDOFF). Done 2026-12-08: the order
check (a variant's stores, loads and calls in retail's order) and the loop
and branch shape check (`tools/variant_checks.py`), which rank the mutation
search's variants. Done 2026-12-14: the frame-slot inverse search
(`tools/frame_search.py`, on `frame_layout.py`), the register-web diagnosis
from /Z7 debug records (`tools/register_web.py`) and the shift-normalised
score (`tools/shift_score.py`); [BUILDING](BUILDING.md#frame-search-register-webs-and-the-shift-normalised-score)
has their results, which change no diagnosis. Every one of the 161 rows has
a diagnosis, a search record and a passing behaviour proof, so W7's
remaining matching is opportunistic: a row closes when a new idea or a
tool lead holds at retail's bytes.

### W8. Docs, tests and the finish (L)

- One function registry: calibration cases, `targets.json`, near-miss rows and
  doc-quoted extents become data under `config/`; no tool parses docs. Slice 1
  done 2026-12-07: `config/functions.json` holds the near-miss rows and the
  quoted extents, `tools/function_registry.py` checks it in static_check and
  against the census in prepush, and [NONEXACT.md](NONEXACT.md) is its page.
  The cut-over is done 2026-12-07: the registry and NONEXACT.md are the one
  list of the nonexact functions, NEAR_MISS_INDEX.md is gone, and
  FAR_MISS_TRIAGE keeps only its ranking and next steps. Slice 2, the
  calibration cases, done 2026-12-16: the 3,113 cases are
  `config/calibration_cases.json` (one canonical layout, checked by
  `tests/test_calibration_cases.py`), read through `mcm2tool/calibration.py`;
  `tools/run_calibration.py` is only the runner, and the five tools that
  parsed its Python now load the file. `targets.json` stays where it is: it
  is already data, its sources are relative to its folder as in each sample's
  and per-unit manifest, and it sits beside the units as the bindings do.
  Doc parsers, done 2026-12-08:
  `unit_manifest.py` no longer reads ORIGINAL_UNITS' status rows (no unit
  was named by them alone; its test still checks the rows against the
  manifest, and now reads their retail strings, which its old pattern never
  matched); `--import-legacy` lost its NEAR_MISS_INDEX branch; and
  `rebuild_coverage.py` takes its inline-asm evidence from the `__asm`
  blocks in source, placed through the bindings (the same 30 rows; Halve555
  and Halve565, which only docs carried, now rest on their source). Extents,
  done 2026-12-19: the registry is their source; `--import-legacy` no longer
  reads them, and `--check` fails when an extent a doc quotes is not a row's.
- Tests: the pin registry, no hard-coded count asserts (done 2026-12-07: 120
  measurements of our build in 87 modules moved into the registry), the 66
  connection modules folded into about 12 per-subsystem retail-fact tests.
  The fold, done 2026-12-18: `tests/object_views.py` holds the helpers the
  modules borrowed from one another (whole_object with the file names as an
  argument, where fifteen modules had patched the EcoSystem module's global;
  function_text, ten copies; extract), then the 63 modules became ten, one
  per subsystem (bike, camera, collision, ecosystem, garage, race, scene,
  terrain, ui, vehicle), one section per former module; a module-level name
  two sections define differently takes the section's name as a prefix. The
  same 65 tests run; the 22 pin keys that named a module now name
  `tests/test_<subsystem>_connections.py:<section>`, and every pinned value is
  unchanged.
  Speed, done 2026-12-16: two emulator tests took 1,144 of the suite's 1,665
  seconds (226 and 28 independent cases, about 34 ms an emulated run, most of
  it building a fresh unicorn per run); `tests/test_emu_diff.py` now runs the
  cases across processes (`MCM2_TEST_JOBS`, default the cores up to 16; 1 runs
  them in-process), 213 seconds for the two, every assertion unchanged. A
  shared compile cache was built and dropped: warm it saved 15 seconds of
  28 minutes, and VC6 writes the output object's own path into `.debug$S`, so
  a cached object is byte-exact only for the path it was compiled to.
- Docs: from 257 files to about 110: README, BUILDING, STATUS and NONEXACT
  (generated), MATCHING, UNITS, EVIDENCE, NAMING, a compiler folder, and one doc
  per original unit. The doc lint is in static_check (2026-12-07); its
  baseline is 0 since U3 round 2 landed. `tools/merge_doc.py` folds a doc into
  another as its last section (headings one level down, the destination's
  anchors unchanged) and rewrites every reference in tracked files, anchors
  mapped. Batch 1, 2026-12-16: 44 single-function docs went into their unit
  docs (300 -> 256), among them the four FollowCamera function docs, the six
  gameui widget docs and the three PCVideoCard helper docs. Batch 2: nine
  topic docs that were their unit's only doc took its name (the tool's rename
  mode: `git mv`, anchors kept), eight more folded in (256 -> 249). Batch 3:
  the 53 `*_CONNECTIONS` docs each folded into the doc of the unit that owns
  the provider they connect callers to, or of the one caller unit when the
  providers are spread over several (249 -> 196). Batch 4: eight more took
  their unit's name and 17 folded in, the input-device and vehicle topic docs
  among them (196 -> 179). Batch 5, the project docs, 2026-12-18 (179 -> 150):
  ORIGINAL_UNITS became UNITS (with UNIT_LAYOUT, MOVING_UNITS, UNATTRIBUTED
  and INITIALIZERS), CLASS_MODEL became EVIDENCE (with CATEGORIES,
  CATEGORY_PILOTS, PROVENANCE, PUBLISHED_SOURCES and REFERENCES), VC6_MATCHING
  became MATCHING (with FAR_MISS_TRIAGE, NONEXACT_PROOF and
  PHYSICS_VALIDATION), TOOLCHAIN became BUILDING (with GAME_BUILD and
  BUILD_TO_RACE), DECOMPILATION_PROGRESS became STATUS, STYLE_LINT went into
  SOURCE_STYLE, and the seven VC6_* docs, INLINE_ASM (with its float-to-int
  helper doc) and PRECOMPILED_HEADERS moved to `docs/compiler/` (the merge
  tool's rename now crosses folders; the pages site, the lever scan and the
  registry's extent scan read the folder). The multi-unit topic docs went to
  their units: ALLOCATION became MEMTAG, PHYSICS_MATH MECHANICS,
  GRAPHICS_STATE GRAPHICSSTATE, VECTOR_CALLS VECTORCALLS, TRACKGAME_GLOBAL
  MSZONEINTERFACE, and six folded in. REBUILD_GAPS stays apart (its extents
  are a snapshot the registry does not read), as does CDAUDIO_CLIPRECT, the
  doc of two adjacent units that share its extent account. The rest are unit
  docs (some named for their class, such as FOLLOW_CAMERA for FollowCam.cpp),
  so the count rests near 150, not 110: one doc per unit was the measure.
  The connection test modules are folded (Tests, above).
- Finish: generated status, the frozen nonexact list with each row's accepted
  reason, HANDOFF reduced to "how to resume", a tagged release. Status, done:
  STATUS.md and the README's status are generated (`make progress`) and
  static_check and prepush fail when either is stale. The nonexact list, done:
  NONEXACT.md is generated from the registry, all 157 rows carry a diagnosis,
  a reason, a search record and a behaviour proof, and `--check-census` holds
  every census near miss to its row (a new one, or a row the census finds
  exact, fails prepush). HANDOFF, done 2026-12-18: how to resume, the gates,
  the reproduction and pre-push routine and the hazards; its next targets went
  to [MATCHING](MATCHING.md#next-targets), its dated log to Git history. Left:
  nothing; `v0.1.0` was tagged on 2026-12-25 (`c53c1d1c2`).

## Order

```
W0 ─► W1 ─┬─► W5 S1–S2 ─► W4 U0–U3 ─► W5 S3–S5 ─► W6 ─► W4 U4–U7 ─► W5 S6–S7 ─► W8
          ├─► W2 (whenever the console is free)
          ├─► W3
          └─► W7 (continuous; pause per unit while it is being moved)
```

S1 and S2 come first because they change no code token and make every later
diff smaller. Unit moves come before the header, type and naming work, because
they change which declarations each unit sees. Matching continues throughout,
but not in a unit while it is being moved.

## Decisions

These defaults are taken unless the user decides otherwise:

| Decision | Default |
|---|---|
| Evidence policy | Source in the developers' voice, evidence in sidecars, `//!` tags. AGENTS.md and UNITS.md change from "status comment" to "tag plus registry row" in W5 S3. |
| Brace and guard style | Function braces on their own line; `#ifndef NAME_H` guards. |
| Tree | One flat `src/krusty2`; units with guessed names live there too, listed as provisional in the unit manifest. |
| File-name case | Retail spelling (`bikerace.cpp`, `gameui.cpp`), but `.cpp` rather than retail's `D3DIMSoulTree.CPP`, so tools that glob `*.cpp` still find it. |
| `.bss` order | A rename that only reorders `.bss` is accepted when the object is otherwise NAME-ONLY and `linked_data_accuracy` holds. |
| Names spelled by retail strings | Adopted through objproof-checked waves (`LpGame` becomes `LpGame`). |
| Local clutter | The nested `motocross-madness-2-decomp/` clone and the local `ccr-979a41df-z21cbt` branch are left alone until the user decides; static_check scans tracked files only. |
