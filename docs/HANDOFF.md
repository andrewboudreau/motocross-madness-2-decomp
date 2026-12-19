# Handoff (2026-12-13)

This is where matching and readability work stands. It gives the current gates,
how to reproduce them and the hazards. The destination, the definition of done
and the ordered workstreams are in [ROADMAP.md](ROADMAP.md). The standing rules
are in [AGENTS.md](../AGENTS.md). Status per function is in
[NONEXACT.md](NONEXACT.md) (the function registry's page), [MATCHING.md](MATCHING.md#far-near-miss-triage)
and [REBUILD_GAPS.md](REBUILD_GAPS.md). Source-shape levers are in
[MATCHING.md](MATCHING.md#source-shape-levers). Git history holds the
chronology. Replace this file when the state changes; don't append to it.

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
| Full pytest suite (with private inputs) | 1206 passed, 11 skipped (2026-12-13 at 7892a5f6, after W6 T5-T7; serial, 30 min); `test_emu_diff` needs a game build in the checkout, or `vehicle_simulate_frame` faults on the retail side |
| `make test` (no private inputs) | 1217 tests OK, 229 skipped |
| Pin registry `python tools/pins.py --check` | 340 pins in 60 groups in `tests/pins.json`, all current. Candidate sizes, strict scores, case counts and relocation inventories of our build live there too: `tools/pins.py --update --for UNIT` repins them after a matching change ([BUILDING.md](BUILDING.md)) |
| Nonexact behaviour proof `python tools/nonexact_proof.py` | All 161 nonexact rows proven, 316,889 of 316,889 bytes: no difference from retail at fpcw 0x27f and 0x7f, every probe reached, every planted mutation caught. 151 rows on d02ab4cb (build-vpacsd87, 71 min at `-j 4`); the six rows W7 round 7 changed again on its build (build-34ybsfi6, 212 s at `-j 4`), the four round 8 changed on its build (build-796nbtaw, 241 s at `-j 4`), and ParticleManager::Render3D 0x4bac60 after its 2026-12-09 form (0.435 to 0.774) on build-c2crv6pj. ReadAnimations runs without retail's own sltPath overflow ([MATCHING.md](MATCHING.md#writelisting-and-readanimations)). |
| Doc lint `python tools/doc_lint.py --summary` | No dead path or anchor in the 301 tracked docs; static_check fails on any rise above `config/doc_lint_baseline.json` ([BUILDING.md](BUILDING.md#doc-lint)) |
| Style lint `python tools/style_lint.py --summary` | 1,484 flagged lines in 204 of 442 files; static_check fails on any rise above `config/style_baseline.json` ([SOURCE_STYLE.md](SOURCE_STYLE.md#style-lint-and-its-ratchet)) |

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

## Last stretch (newest first)

| Commit | Change |
|---|---|
| (this) | W8 tests: `tests/object_views.py` holds the shared object view and source extracts; the 63 connection modules fold into ten per-subsystem modules (65 tests, every pin value unchanged, 22 pin keys renamed). |
| ed4c5772 | W8 docs batch 5: the project docs became the roadmap's set (BUILDING, STATUS, MATCHING, UNITS, EVIDENCE, `docs/compiler/`), the multi-unit topic docs went to their units (179 -> 150 docs); the merge tool renames across folders. |
| d214af72 | W8 docs batch 4: eight topic docs took their unit's name, 17 folded into unit docs (196 -> 179). |
| 8f503ed4 | W8 docs batch 3: the 53 connection docs folded into the unit docs of their providers (249 -> 196 docs); references rewritten, the doc lint and registry pass. |
| fc1f0e95 | W8 docs batch 2: the merge tool's rename mode; nine topic docs took their unit's name, eight folded in (256 -> 249). |
| 06bdac42, a448ddf8 | W8 docs batch 1 and test speed: `tools/merge_doc.py` folded 44 single-function docs into their unit docs (300 -> 256 docs; every reference in docs, source comments, `config/functions.json` and `targets.json` rewritten, anchors mapped; the doc lint and registry pass). The two slow emulator tests run their independent cases across processes: 1,144 -> 213 seconds. A compile cache was measured and dropped (15 s of 28 min, and objects embed their output path). |
| f98a2902 | W8 registry slice 2: the 3,113 calibration cases moved from `tools/run_calibration.py` (27,868 lines of Python) to `config/calibration_cases.json`, read through `mcm2tool/calibration.py`, which refuses a case with a repeated key. The census, stale-bindings, address-comment, vtable-audit and coverage tools load the file instead of parsing the runner's AST; the census is identical to the one before. |
| 180fb794, 60179d03 | W5 S7, first two parts: the 74 layout asserts moved from ten headers and CollisionCharacter.cpp to `tests/fixtures/layout_asserts.cpp`, compiled by `tests/test_layout_asserts.py` (180fb794; every subset of the removals holds the sentinels' windows; objproof 62 IDENTICAL, 2 COMDAT-ORDER); the per-unit views of the out-of-line constructor `0x00404e60` folded onto the shared `Vec3Call` (new Vec3Call.h) and `Vector3Call`, four duplicate bodies gone (objproof: only the removed copies and renamed call targets differ; 30 pins repinned). The `volatile` views of three near misses stay by the user's decision: they keep retail's faulting access order (the plain forms score 0.904, 0.586 and 0.568 against 0.913, 0.594 and 0.475). S7 is done as far as the vector types allow. |
| 384e1600, a5738398 | W4 U3's last two merges, held on `u3r2-held` since 2026-12-07 and landed on the user's word (redone on current main; the held commits conflicted): TerrainSupport.cpp into Terrain.cpp (the file statics and AcquireOwnedObject open the unit, GetHeightRange follows OnControlPress; Terrain's eight vector initializers renamed `_$E36`..`_$E46`; every named section unchanged, the initializers identical by content) and InlineShockAxis.cpp written into Shock.cpp (object IDENTICAL; `included_sources` now empty). The style lint's per-file reinterpret-cast counts rise: Terrain.cpp 38 to 41, Shock.cpp 0 to 2. Sentinels unchanged; registry 161 rows equal; 6 pins repinned for the merged Terrain object. W4 is done but for U6's blocked header arrangements. |
| d345964e | W4 U6 as far as the windows allow ([UNITS](UNITS.md#header-arrangement)): GhostModCore.h, MorphBastardModifierCore.h, D3DIMSoultreeModifierCore.h and BikeNumberPainterCore.h merged into their full headers; `core/GameObject.h` and `core/DebugAlloc.h` gone (their includers name the canonical headers, now guarded); RaceSound's Disable and Enable and ProjectedShadow's Render3D, held on `w3f-held-overrides` since 2026-12-08, written and bound (vtable slots differing 6 to 3). Each edit's shift was measured per sentinel, shifts add, and the set was solved and then proved together: every object IDENTICAL or COMDAT-ORDER but racesnd.cpp's and ProjectedShadow.cpp's new functions; registry 161 rows equal; sentinels unchanged (QuerySegmentObstacles added as the seventh, 6063/6112); pins race_sound_refill (two sections) and Terrain::Load's label-name hash repinned. New `tools/decl_windows.py` (map, windows, shift, solve). |
| 02ccd7e8..26f91334 | W7 done: tools/frame_search.py (VC6's slot rule run backwards, with a calibration of the disassembly's counts), tools/register_web.py (point and web register swaps, S_REGISTER names) and tools/shift_score.py (aligned bytes, jumps by target). Over the R rows and all 161 rows they change no diagnosis: QuadTree::Insert's one frame lead is a form its doc already measured worse, every reg-only row is point swaps, and no row is hidden by a code shift ([BUILDING](BUILDING.md#frame-search-register-webs-and-the-shift-normalised-score)) |
| bff70d2b..75b05cc9 | W6 done. T1 leftovers and T2: PCVideoCard.cpp defines retail's whole GUID block (219 GUIDs, `0x00556040..0x00556def`, through src/sdk/SdkGuids.h under INITGUID); DirectXGuids.cpp, NetworkGuids.cpp and DXGUID.LIB go, and every GUID is bound and equal. T4: ShadowSettings, TireVehicle and SceneTextureRecord retire (Vehicle slot 47 takes the Tire its caller passes); the 22 views left each carry a tag and a NAMING row with the measured cost (CreateRacers, ReadLight and QuerySegmentObstacles windows, blocked vector types, conflicting member types, a by-value return) or the reason (no single retail class). 106 units IDENTICAL, NAME-ONLY or COMDAT-ORDER; 3 symbols rekeyed; 21 pins digest-only |
| ae67e7f5..7892a5f6 | W6 finished but for T4's tail. T4: KbNetBike is KrustyBike and the bounds overlap tests take CollisionObjects (KbRecorder stays a view). T5: collision owner tags are `CollisionOwnerType` (its own header, because CollisionObject.h reaches bikerace.cpp). T6: five matrix types are Matrix4, and VisibilityBoxVec and five units' constant vectors are Vec3; CollisionMatrix4, TerrainMatrix and seven vector types stay with measured `//! codegen` rows ([NAMING](NAMING.md#vector-folds)); Vector3 as Vec3 still changes three functions once its duplicate operators go. T7: the 19 `UNKNOWN_*` macros and KrustyUI's garage statics are named; the remaining placeholders have no use that fixes a meaning ([NAMING](NAMING.md#placeholder-pass-w6-t7)). Every object IDENTICAL, NAME-ONLY or COMDAT-ORDER except krustyui.obj's same-size `.bss` reorder; the data comparer, registry, sentinels and vtable audit hold; 49 pins repinned (sha only). |
| ac61a4da..e85af0f1 | W6 T4 (part) and T5: RenderTarget's draw calls take vertex and index pointers; 14 views give way to their classes (the render target views of six units, ModelObject, the vehicle's input views and KbPad, KbSink, VehicleTicker, ParticleTexture, CollisionVegetation), 41 views to 27; pixel formats in decimal. Every object IDENTICAL, NAME-ONLY or COMDAT-ORDER; 8 symbols rekeyed; sentinels hold. Hazard: dropping a declaration from any header bikerace.cpp includes moves BikeRace::CreateRacers (VehicleInputMap kept as a codegen typedef; GravityBody and SceneTextureRecord kept) |
| 79c0cb27..c2ae2f8b | W6 T3: `GameObject::renderContext` is a `RenderTarget*`, and so is every parameter that carries it (the first T3 attempt's uncommitted retype, ported by a 3-way apply; the `int` contexts of the character, physics, vehicle, shadow, particle, visibility and terrain set-ups; the grid draw walk's and ModelObject::Load's `void*`). A probe build found the last `void*` sites: give the member a type whose conversion to `void*` is private, plus conversions to each cast target, and VC6 reports C2248 wherever the context meets a `void*` parameter. Casts to RenderTarget or PCRenderTarget 329 to 133, `(int)` casts of the context 17 to 0; Tire's constructor takes the part name and model node typed; the 63 `modelNode` downcasts are `static_cast`s. 72 function symbols rekeyed; three emu cases and a test spell symbols across string literals and were fixed by hand, and the full suite found two sites no build compiles: the `garage_shadow_routes` fixture's fake host pointers and test_emu_diff's pre-fix Terrain::Load shape (now `(int)host`). W6 T5 filler: ParticleManager::Render3D's render states by their SDK names; Terrain::Render3D's stay numbers ([TERRAIN](TERRAIN.md#render3d)). Every object IDENTICAL, NAME-ONLY or COMDAT-ORDER; the registry's 161 rows equal the census; sentinels unchanged; 132 pins repinned (digests, and LoadBike's relocation-name fingerprint). |
| c1097508a..d50f47851 | W3: SoultreePhysicsBaseObject's two steam-effect tests (slots 24 and 25 of the three SoultreePhysics tables) and ConstraintMethodCollisionModel's empty slot 2 are inline in their headers, as retail selects them: 6 vtable slots differ, not 9 (24 bytes). Sentinels unchanged, every other unit IDENTICAL or COMDAT-ORDER. Game's OpenResources and CreateGameObjects, inline as retail has them, move DrawSelection through TextureCache.cpp's declaration count and wait on branch `game-held-inline`. |
| 63a3a7596..896a6a022 | W6 T2: each of the game's 22 DirectX 7 and DirectShow interfaces has one declaration under its SDK name, with the SDK's slot order and method names, in the headers of the units that call them, and five typedef aliases give way to the classes they named ([NAMING](NAMING.md#directx-interfaces-under-their-sdk-names-2026-12-08)). Seven unit copies and three aliases stay, each tagged `codegen` with the declaration-count shift that blocks it ([UNITS](UNITS.md#directx-interfaces)). Every object IDENTICAL, NAME-ONLY or COMDAT-ORDER; 14 functions bind under their new mangled names; census 0 regressions, sentinels unchanged; Terrain::Load's pin follows an EH label renumbering. ReadDialogResource writes the font flags bold first, which VC6 stores in retail's order ([GAMEUI](GAMEUI.md#uidialogreaddialogresource)). Left: the DirectX GUID block. |
| 80492c193..a6078ad1a | W4 U5 part B: six files fold into their units and two give up part of their data, 202 units to 196, every code byte unchanged (objproof per move; census 0 regressions; the data comparer finds the moved rows equal). Strong: KrustyBikeState's words lie inside KrustyBike.obj's `.data`/`.bss`, BikeRaceDebugState's hit flags among BikeAI.obj's statics and its LOD row before bikerace.obj's GraphicsTest descriptor, the near and far planes right before Camera's vtable. Provisional, by class or only reader: QuatState, SceneCallbacks, SceneArchiveFinderLifetime, GameplayDefaults' three bodies (folds that name no owner), CollisionCallbacks and the rest of GraphicsState's. VC6 puts an object's plain `.data`/`.rdata` ahead of its COMDATs ([GRAPHICSSTATE](GRAPHICSSTATE.md#owners)). Findings left for U4/U6: ReportDirectDrawError 0x4c86e0 and the DDERR strings head PCVideoCard.obj's code (the repo keeps them at PCTexMap.cpp's end), PickDevice.cpp and DeviceSetup.cpp are each likely two objects, and bikerace.obj's `.data` opens with grid row-table copies bikerace.cpp does not define. The files that stay: [UNITS](UNITS.md#files-without-an-owning-unit). |
| 04da1118..fa9c718f | W7 round 9: `tools/variant_checks.py` checks a variant at retail's bytes, the order of its stores, loads and calls (each owned by the statement whose source expects it, else by its /Z7 line) and its loops' guard, back edge and counter and its branches' arm order; `mutation_search` ranks a contradicted variant below the sound ones (`--try`, `--no-checks`), and `x87_slips` counts /Z7 lines from the opening brace. Track::PlaceNear 0x517340 links a candidate after filling it (0.626 to 0.630, strict kept; the order check supports it). The first sweep's other leads and the 200-variant sweeps of SimulateLookAhead and ReadDialogResource are recorded as not taken in BIKEAI, CARPROCEDURAL, TERRAINSHADOW and PCVIDEOCARD. `accuracy_diff` 1 better, 0 regressions; sentinels unchanged. |
| f300633e, 4c860770 | W3: the census and the data comparer bind every registered function: both calibration blocks (`CASES +=` was skipped), case symbols that are part of a name (found in the case's unit, as calibration finds them), the `<Unit>.targets.json` manifests and fragments unique only in their unit. The census scores 17 more bodies of 32 bytes or more (2,164 B), all strict exact; the 161 nonexact rows are unchanged. With `__purecall` bound by content, no vtable slot is unknown (630 before) and 9 differ ([REBUILD_GAPS](REBUILD_GAPS.md#linked-data-accuracy)). W8: the progress page and the README's status are generated from `config/decompilation_progress.json` (`tools/decompilation_progress.py --census` copies a strict census in) and the tree; static_check and CI fail when either is stale, and VC6_MATCHING, GAME_BUILD, BUILD_TO_RACE, ROADMAP and this file point at the page instead of repeating numbers that had drifted. `accuracy_diff` 0 regressions (17 gained), registry equal, sentinels unchanged. |
| 871f3c85..e8e002fd | W3, the COMDAT selections: VC6 LINK folds identical code only within one selection, so retail keeps each trivial virtual body twice, an inline copy and an out-of-line one, and the copy it calls directly is the out-of-line one ([REBUILD_GAPS](REBUILD_GAPS.md#linked-data-accuracy)). ShadowCamera's three trivial overrides are inline, PCKeyboardDevice::DetectSubtype is out of line, DrawableGridNodeSharedTextures has its own empty ReadExtraData, and the TerrainShadow and D3DIMSoultreeShadow destructors are out of line: 20 differing vtable slots to 12. `tools/comdat_selection.py` checks the eight retail pairs and lists the nine functions whose selection still differs; four of them, in BaseObject.h, GameObject.h and RenderTarget.h, wait on branch `icf-held-inline` for the declaration windows. U7: Camera's Enable and OnActivate in retail order (line order 5 to 3, the documented exceptions). W8: `unit_manifest.py` reads no doc, `--import-legacy` loses its near-miss-index branch, and `rebuild_coverage.py` takes its inline-asm evidence from the source's `__asm` blocks (the same 30 rows); every EH table is bound and equal (222 unbound before), because `eh_funcinfo.py` and the data comparer take VC6's scheduled EH prologues, as the census does, and a function bound only through its handler stub binds through it. Census unchanged, `accuracy_diff` 0 regressions, sentinels unchanged. |
| d051ad0e..0900aeaa | W4 U4: 21 units renamed so that their names sort where retail links them (BitString, KrustyZone, MPFollow, TextureCachePage, FillTriangle, ...; a name chosen only to fit its bracket is provisional), Math3D merged into Mechanics.cpp and MoveBox moved to BoundingBoxTree.cpp; link-order ratchet 31 to 5. W4 U5 part A: 15 files with no unit evidence merged into their owners, so the build has 202 units (was 218) and 378 static initializers (was 390; retail 352). W5 S6: the game pointer `LpGame`, `Game::LpNetworkInterface` and `NetworkInterface::LpDirectPlayX` take the names NetThread.cpp's error strings spell ([NAMING](NAMING.md#names-from-retail-strings-2026-12-07)). objproof: renames IDENTICAL, merges add only the moved definitions, S6 NAME-ONLY (three objects reorder their RTTI records); census unchanged (116 bodies moved object, 0 regressions); the data comparer finds nothing different or unplaced and binds 17 more symbols (`LpGame`, and the copies of `Math3D.h`'s four vectors that retail has in BoundingBoxTree, Mechanics, Physics and Powertrain); 92 pins repinned at two roots (digests, and one strict case count up by one: MoveBox joined a unit the test reads). |
| deecb833..a43dc8f0 | W7 tools: `tools/mutation_search.py` sweeps a nonexact body over whitelisted edits a developer plausibly writes either way (commuted operands, independent statement order, a temporary introduced or folded, loop and branch forms, compound assignment, increment and null-test spellings, declaration placement) and ranks any variant whose frame- or register-masked structure gets worse below the sound ones; `tools/lever_scan.py` matches the open S rows against 282 closed cases from the near-miss history, each a first-divergence signature with the lever that closed it ([BUILDING.md](BUILDING.md#mutation-search)). The first sweep, over the 83 S rows no agent held, raised eight census scores. Two forms are taken: MainDlg::HandleEvent 0x44b200 0.956 to 0.984 (the profile-delete buffers in their own block give retail's 0x6c4 frame) and ProbeNonLocalTextureMemory 0x4ca5a0 0.646 to 0.770 (a guarded do-while, the only plausible loop form with retail's prologue). The other six do their work in another order than retail and are recorded as leads not taken in their unit docs; BUILDING.md says how to check a lead at the bytes. |
| d92f93a4..ffd4c398 | W3 follow-ups: Bike::UpdateRiderPose divides the lean by 32.2, so it reads retail's reciprocal constant at 0x00550790 (fmul at 0x0040754f; VehicleCamera reads it at 0x0052bd27), and its row's note loses that difference (score unchanged: the operand lies past the first divergence). PCKeyboardDevice::DetectSubtype and ConstraintMethodCollisionModel's slot 2 trade their crossed trivial bindings (retail's vtable words 0x00464e90 and 0x0044d710). MorphBastardModifier gets the Render3D override that only calls GameObject's, as retail's slot 14 stub 0x004de400 shows (strong inference). RaceSound's Disable and Enable and the Render3D of ProjectedShadow and TextureMapManager are held on branch `w3f-held-overrides`: their header declarations move declaration-count windows (Hazards). objproof: Bike.cpp gains the constant and one relocation, MorphBastardModifier.cpp the function and its slot. |
| ff9da8cd..2d258100 | W8, the registry cut-over: `config/functions.json` and its page [NONEXACT.md](NONEXACT.md) are the one list of the 161 nonexact functions, every row with its doc and reason (two new extent rows, 187 in all). NEAR_MISS_INDEX.md is gone: its frame-scan method moved to VC6_FRAME_LAYOUT and its measuring commands to VC6_MATCHING, and the unit docs link NONEXACT.md. FAR_MISS_TRIAGE keeps its ranking, risks and next steps without the class column (it contradicted the census on 44 of the 76 rows still nonexact) and without its 16 exact rows. Sentences the aligned listings contradict are corrected (PushProbesOutOfBox, VisualCue::Tick's three merged epilogues, RepackWholePages, IntersectSegment's compare, IsSpeedGainBelowLimit, InterpolateNetworkState's bound constants, UpdateModelBounds, the KrustyBike strict counts and seven FAR_MISS_TRIAGE cells). No source changed. |
| 5b55caee..90353406 | W3, the data pass: `tools/linked_data_accuracy.py` compares vtables with their COL words (23 slots in 16 vtables differ: 18 point to another identical copy of a trivial body, 5 to stubs that only jump to the base method our vtable names), RTTI records (all equal) and EH tables (all equal but 4 funclets whose code differs), and gives every retail data run no bound symbol covers a class: 483 runs before, 148 now. Six units divide where retail reads a reciprocal's `__real` (VC6 /O2 names the constant of `x / c` after the unrounded reciprocal, so it never shares the literal's name; objproof NAME-ONLY), and Grid1's row tables and ParticleManager's 127.5f are bound. The CRT atlas is regenerated with span attribution. The x87 span loops are the one Masm613 object beyond LIBCMT's 35, a game assembly module, and retail's five AMSTRMID GUIDs came from a library that links them one by one (both strong inference). |
| e7e92f60..ea1b1daa | W6 T1: every type has one definition (`tools/type_census.py`: 534 names, 534 definitions, and each RTTI class once). PlacementQueries.cpp reads CollisionVec3 and CollisionObject from their headers (its two type compares are `unsigned char`, as BikeAI's are), SoultreeQuadTreeRenderer.cpp the real SoultreeObject and D3DIMSoultreeObject, and D3DIMSoulTree.cpp VisibilityClipper.h; `Vector3Call.h` replaces three copies of the constructor-call view and `src/sdk/MemoryStatus.h` two MEMORYSTATUS records, and D3DIMSoultreeShadow.cpp takes its four constants from Math3D.h. objproof IDENTICAL for all nine units; census, sentinels and the vtable audit unchanged. |
| 57f51ec8..613a0e6c | W4 U3 round 2: Vehicle's ten inline virtuals from VehicleMethods.cpp into Bike.cpp (VC6 emits a class's inline virtuals right after the first function that stores its table, and retail has them there), TerrainDrawState.cpp's twelve counters into Terrain.cpp (they lie in the unit's own .data and .bss), CollisionVectorHelpers.cpp into ConstraintMethodCollisionModel.cpp and UIDialogTick.cpp written into gameui.cpp: 220 units to 218. VectorCalls.cpp stays its own file, because its only anchor is a pick-any copy of a header inline, and the unit manifest gives an identical-code fold no owner. Two merges wait on branch `u3r2-held`, each adding casts the style lint's ratchet holds: TerrainSupport.cpp into Terrain.cpp (reinterpret casts 38 to 41) and InlineShockAxis.cpp into Shock.cpp (0 to 2); they land on the user's word or once W6 retires the views behind the casts. The round's files took S5 (118 decimal line numbers, 313 `NULL`s, 19 `min`/`max`) and the sweep's file openings and doc history, so the doc lint falls from 39 to 0. objproof IDENTICAL, or exactly the moved sections; census unchanged, `accuracy_diff` 0 regressions (12 functions moved object, 7 with the merged code and 5 identical copies the linker now takes from another object; 2 identical copies renamed). |
| 320b7f7b..419e2964 | W7 round 8: LoadCameraFile 0x4650e0 rose from 429 to 483 of 1014 (the up vector normalised in place gives retail's frame, 0x18c). Three motion and bike rows moved on the census score while their strict bytes in place fell with their lengths: AdvanceMotionInterpolated 0x4a70c0 0.532 to 0.593 (the blend sums go into a pose, which gives retail's six CharacterPose constructor calls; every call is retail's but `delta * ffps`), ApplyFourMotionBlendAtPhase 0x4a9050 0.411 to 0.439 (a temporary for each product and sum, as in retail's two expansions) and SimulateLookAhead 0x40eca0 0.522 to 0.532 (the lean's scaled acceleration a named step: retail's 132 calls, in retail's order but the end site's two). Nine rows record their forms without a change; LoadEventObjects' full-path form gains 459 strict bytes but loses 48 aligned instructions, so it is not taken, and MainDlg::HandleEvent's constant register is in the MenuSingle branch. Census unchanged at 2678/2839, `accuracy_diff` 0 regressions and 4 better; the four changed rows' behaviour proof holds. |
| 6c14e716..d47f859e | W5 S5, the second SDK pass: the files the first pass left to the S3 batches take their SDK names from `src/sdk/SdkCompat.h` (WaitForMultipleObjects results as `WAIT_OBJECT_0 + n`, `MAX_PATH`, the IME pair, winuser.h, wingdi.h and winnls.h groups; trkgame.cpp's anonymous enum of SDK values is gone), and PCTexMap.cpp's 110 error cases are `DDERR_*` names, each fixed by its own error string. bikerace.cpp keeps its 13 `DIK_*` defines: including DIKeyCodes.h changes CreateRacers at +538 ([BIKERACE.md](BIKERACE.md#key-codes)). objproof IDENTICAL over 20 units. W7 diagnosis round 2: the census's shape gains a spill kind and reads `[ebp + N]` as a frame slot only in an ebp frame; all 161 rows are diagnosed (R 57: scheduling 40, spill 6, registers 5, frame slots 3, both 3; S 104); `rank_near_misses` takes its kinds from the census; 27 search records come from their tags, and 17 unit-doc entries say what still differs. |
| 5b683699..67c7862b | W5 S3, the sweep: the twenty findings the S3 batches reported but could not fix in files others held (stale comments and doc history, call-like comment text, file openings, two retail quirks no comment had claimed, session labels and dead paths), order tags on 32 identical-code folds, the line quotes the sweep and SDK round 1 moved, and the SDK homes in NAMING's constant tables. [SOURCE_STYLE.md](SOURCE_STYLE.md) states the sweep's rules; `tools/tests_for.py` finds the tests that build a unit's path from a quoted stem. Doc lint 113 to 39 dead references, all in docs U3 round 2 edits; token_equiv on 79 sources; census unchanged. |
| 02a3558d..711a4b2d | W5 S5: line numbers passed beside a file name are decimal (430 literals in 34 files), null pointers are `NULL` (2,954 in 129 files; 15 files keep `0`, used before anything they include defines NULL), hand-expanded minimums and maximums are `min`/`max` (72 ternaries in 15 files; units without windows.h keep theirs), and the SDK names the units defined themselves come from one stand-in, `src/sdk/SdkCompat.h` (178 names from 8 units), with numbers passed to SDK calls written as the names the API fixes. objproof IDENTICAL for every pass; [SOURCE_STYLE.md](SOURCE_STYLE.md#spellings) gives the rules. W7: the strict census records each nonexact body's shape, `function_registry.py --check` holds diagnoses to it, and 142 of the 161 rows are diagnosed (R 50, S 92). |
| a683def8..bab97c14 | W5 S3, the long tail: nine themed batches (race and events; the other vehicles; UI and shell; textures; 3D objects; ecosystem, cameras and scene; physics and collision; net, recorder, audio and input; game shell and system) rewrite the comments of 337 source files in the developers' voice. Address, offset and status comments go from 3,673 to 44 (31 in the files U3 round 2 merges, 11 in the SDK stand-ins, 2 elsewhere), `//!` tags from 535 to 947, and the evidence moves to 11 new unit docs and the existing ones; [SOURCE_STYLE.md](SOURCE_STYLE.md) states the rules the batches settled. token_equiv on every file; census unchanged. W8: the function registry (`config/functions.json`, `tools/function_registry.py`, [NONEXACT.md](NONEXACT.md)) holds the nonexact rows and the quoted extents; static_check checks it and prepush compares it with the census. S5's rewriting tools (`tools/decimal_line_numbers.py`, `tools/null_pointer_constants.py`, `tools/min_max_macros.py`) are in; they run after the SDK pass. |
| b8d0b4a4..3a28a501 | W5 S4: function braces on their own line and `#ifndef NAME_H` include guards, done by two tools that can run again on files other work holds (`tools/brace_own_line.py`, `tools/include_guards.py`, 43 tests). 2,043 braces in 118 files, 174 guards added and 31 respelt; U3 round 2's 11 sources follow when it lands. DebugAlloc.h, MemTag.h and GameObject.h keep `#pragma once`: their `core/` twins would share the guard. token_equiv on every brace; objproof 204 IDENTICAL, 6 COMDAT-ORDER: the COMDAT-ORDER units differ only in the order of their RTTI records, which follows the source text ([OPERAND_ORDER.md](compiler/OPERAND_ORDER.md)); `cl /E` of 14 units differs only in the guard lines. |
| 33f210f9..5eb87460 | W5 S3, four batches: 34 files read like the developers' source. The UI and dialog units (EventManager, DlgProcs.h, SelectGamePicProcs, TrackOverlay, OptionProcs.h, Game.h), the engine core (GameObject.h, Math3D.h, FileStream.cpp, the two particle headers, LightEmitter.cpp, VisibilityQuadTree, BoundingBoxTreeQuery), KrustyBike (KrustyBike.cpp, KrustyBikeCore.h, KrustyBikeTypes.h), and Griddraw, SoultreeObject.h, CollisionPoint, the input devices and RenderTarget. 1,932 flagged comment lines go (two false positives stay in KrustyBikeTypes.h), 171 `//!` tags come in, and the evidence moves to four new unit docs (PARTICLES, VISIBILITYQUADTREE, KRUSTYBIKE, COLLISIONPOINT) and the existing ones. Comments the code contradicts were corrected (KbBikeDeltaMessage's pose bytes scale by 255, Math3D's product is b * a, CompareRankings' order is time, laps, gates, distance). The BoxTriangleQuery index row and the light colour-cast notes are current. token_equiv on every file; census unchanged. |
| d0796d75..f12bb03b | W4 U3 round 1: PCKeyboardDevice.cpp and PCMouseDevice.cpp merged into PCJoystickDevice.cpp, renamed to retail's PCInputDeviceType.cpp (confirmed: one `__FILE__` string, three contiguous spans); Vehicle slots 78 and 79 moved from VehicleMethods.cpp into KrustyBike.cpp (strong: between KrustyBike.cpp's `__FILE__` loads); the planned RenderTarget-into-Griddraw merge rejected, as its only evidence was an identical-code fold ([UNITS.md](UNITS.md#moving-units)). Census unchanged, accuracy_diff 0 regressions, 220 TUs. W5 S3: SoulTreePhysics.cpp, soultree.cpp and the three SoultreePhysics headers read like the developers' source (520 flagged lines to 0, 34 tags; the new SOULTREEPHYSICS.md and SOULTREE.md). |
| b345da89..e9693052 | W5 S3, five batches: 31 files read like the developers' source. Round 1: Vehicle, Bike, Motnctrl, the D3DIM character pair, Terrain, FollowCam, BikeRace.h and gameui; then the physics bodies, Tire and BikeAI, and the shadows, D3DIMSoulTree, SceneManager.h, Camera.h and SceneCallbacks.cpp. 2,699 flagged comment lines go, 277 `//!` tags come in, and the evidence moves to 11 new unit docs (VEHICLE, BIKE, MOTNCTRL, D3DIMSOULTREEMOTNCTRL, TERRAIN, PHYSICSBODY, CONSTRAINTMETHODCOLLISIONMODEL, TIRE, TERRAINSHADOW, PROJECTEDSHADOW, CAMERA), the existing ones and 85 NAMING.md rows; [SOURCE_STYLE.md](SOURCE_STYLE.md) records the batches' decisions. token_equiv on every file; census unchanged. W8 (f49c809e..33a0434a): 120 hard-coded measurements of our build in 87 test modules move into the pin registry (344 pins), so a matching round repins instead of editing tests. |
| 5593b45a, cc16710a..b0d879c4 | W7 round 7: MeanTextureChannelDifference 0x4cb330 rose from 35 to 561 of 629 (retail's x87 sequence and frame), WriteTga 0x512990 from 570 to 581 (the descriptor is a byte), and GenerateObjects, EcoSystem::Render3D, UpdateAIRacingLine and InterpolateNetworkState are closer. Six rows record their forms; BoxCapsuleOverlap's named-result dot product (retail's calls, all 1300 instructions aligned) is not taken, because in the shared helper it turns the exact PointSegmentDistance into 89/289. Census unchanged at 2678/2839, `accuracy_diff` 0 regressions. NeedsShadowRender's record is in the new [D3DIMSOULTREESHADOW.md](D3DIMSOULTREESHADOW.md). The TrackGame options take their dialog controls' names (`showOverview`, `waypointChime`, `forceFeedback`; [NAMING.md](NAMING.md)); objproof 85 units IDENTICAL, 1 COMDAT-ORDER. |
| a7a54130..2ef8e9c4 | W4 U2: every unit and header in one flat `src/krusty2` (683 files moved with `tools/move_unit.py --batch`, 14,566 references rewritten), the SDK stand-ins in `src/sdk`, one physics manifest `src/krusty2/targets.json`, the READMEs folded into the docs. token_equiv 659 files; objproof 212 IDENTICAL and 10 COMDAT-ORDER with each folder as its own root; calibration, physics, census and pins unchanged but for object digests. `core/`'s three forwarding headers stay: the number of included files is a compiler input. |
| 5e250387..6ed336cf, b6a79bc9, fb1577bc | W7 round 6: BuildNodeTexture, ModifyMesh and PayOutRace exact; PositionAtTime, DrawCircle, CopyRectTo and TextureHasColor closer (census 2678/2839, `accuracy_diff` 0 regressions). W1: emulation cases for WriteListing and ReadAnimations; ReadAnimations differs only through retail's own sltPath overflow. |
| 77fb46f2..682996e9 | W5 S3 pilot: TrackGame.h and CollisionObject rewritten in the developers' voice, with `//!` tags and the evidence moved to unit docs; the rules are [SOURCE_STYLE.md](SOURCE_STYLE.md). token_equiv, and objproof 105 units IDENTICAL. |
| 82c38d5a, 4fe607e4 | W8: `tools/doc_lint.py` checks every path and anchor a tracked doc cites, with a ratchet in static_check; 11 dead references fixed (143 to 132). |
| cd4dd8a7, 0f794b97 | W6 T0: `tools/type_census.py` sorts every type by shape and evidence ([EVIDENCE.md](EVIDENCE.md#type-census)); `tools/stale_bindings.py` removed 55 binding entries no built object names and rekeyed one (census rows, data accuracy and the vtable audit unchanged). |
| b9e8aecb | W4 U1: 13 units take their retail names (`bikerace.cpp`, `FollowCam.cpp`, `PCTexMap.cpp`, `TextureCache.cpp`, ...). objproof 99 units IDENTICAL, the renamed ones differ only in their `__FILE__` literal; census unchanged; TextureCache now links in retail order. |
| 7a2237d6..a0e3f0fd | W1: `tools/nonexact_proof.py` proves the 165 nonexact rows that have an emulation case ([MATCHING.md](MATCHING.md#nonexact-behaviour-proof)); the pin registry moves 228 pins from 47 fixtures and 25 modules into `tests/pins.json` (`tools/pins.py`). |
| a1ad8872 | W5 S2: 4,003 offset, slot and size annotations that VC6's own layout confirms are gone (`tools/layout_report.py`, `tools/strip_offset_comments.py`; token_equiv 185 files, objproof 198 IDENTICAL). |
| 4d95c41e | W3: `mcm2.rc`, built with VC6 RC; the linked `.rsrc` equals retail's but for its section address. |
| 13c1823a..1bdc7549 | W7: RadarOverlay::DrawTrackOutline 0x51c720 and the SP and MP race-info `HandleEvent` 0x4507a0 and 0x4513a0 are exact (block-scoped buffers make VC6 reload through the address kept from the loop test; both extents are now registered in full). LoadEventObjects 0x4de590 rose from 5876 to 6140 of 7952 and WriteTga 0x512990 from 418 to 570 of 1074 ([TGAFILE](TGAFILE.md) records that its census score fell). [PRECOMPILED_HEADERS](compiler/PRECOMPILED_HEADERS.md): retail's set-bearing units were `/YX` creators; a blanket PCH build costs 2 exact functions, so the build has none. SegmentSegmentDistance 73 -> 613/1471 is on a branch, not merged: it moves expected values in two test files. |
| 510fc421, 31bc7b94 | W5 S1: 4,940 address comments that a binding or calibration case holds are gone (`tools/strip_address_comments.py`; token_equiv 340 files, objproof 222 IDENTICAL). Kept text is capitalised as a sentence unless it starts with a code word. The style lint has a ratchet baseline and `make prepush` runs the pre-push checks. |
| (W3 shadow slice) | The shadow fill left the bring-up folder for `src/krusty2/FillTriangle.cpp`. The edge set-up 0x461d60 is a constructor (retail returns `this` in eax) and strict exact with a named initial numerator; the rasteriser 0x461e60 follows Hecker's TextureMapTriangle, returns 1 and is 653/1636. `X87FloatToInt.h` is deleted and AutoRaceTick left the game for the runtime's port, so no bring-up code is linked. |
| f9939d5d, f7a2a536, 5275cb2e | PickFollowedRacer 0x4a9d20 (the retry counter declared in the random-pick branch) and CreatePodiumScene 0x45d480 (x*x held in a double) are exact; the picker moved into MPFollow.cpp (then FollowRacer.cpp) and no sample is linked. |
| 88eed16b, 5891643e | The gearbox views VehicleSpeedState and TireAux are folded into EngineGearbox, and its destructor is the shared 0x464e90. VehicleWheelAux stays a view, because dropping its forward declaration costs CreateRacers 6 bytes. SoultreePhysicsBaseObject +0xfc is a Vec3. KbSink loses its phantom slots. Terrain +0xbe8 is 3 in all 51 retail tracks. See NAMING.md. |
| 4b957d0c, d8b4e20e | TerrainVec3 is folded into Vec3. The free operators are in `src/krusty2/Vec3Ops.h`, and Terrain.cpp emits `Vec3::operator*=` itself. SimulateLookAhead goes 1742 -> 1763. CollisionVec3 is not a name-only fold: its constructor is declared only. See NAMING.md. |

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

## Next targets

ROADMAP W7 gives the order. The registry's diagnoses say where attempts can
pay: an S row's reason names the structure to change, and an R row
(registers, frame slots or scheduling only) needs no more attempts. Start an
S row with `tools/lever_scan.py --va VA` and `tools/mutation_search.py VA`
([BUILDING.md](BUILDING.md#mutation-search)). The search checks each
variant at retail's bytes (`tools/variant_checks.py`, 2026-12-08): a
statement swap, fold or introduce must put retail's stores, loads and calls
in the new order, and a loop or branch form must give retail's guard, back
edge, counter and arm order; a contradicted variant ranks below the sound
ones. `--try NAME[=K],...` prints one assignment's evidence and
`variant_checks.py VA` a unit's loops and branches against retail. A gain is
also a coincidence when its frame- or register-masked count rises, and no
evidence for one form when unrelated edits give the same bytes. Of the first
sweep's leads, Track::PlaceNear 0x517340 is taken (the order check supports
its swap, 0.626 to 0.630); TerrainShadow 0x509aa0 and CarProcedural::Tick
0x42fd80 are tie-breaks the bytes do not single out; SimulateLookAhead
0x40eca0's edits lose strict bytes and have no anchor in retail, and its
200-variant sweep found no keeper. ReadDialogResource 0x46a920's
200-variant sweep found one supported swap, now taken: the dialog font's
flags are written bold first, which VC6 stores in retail's order
([GAMEUI](GAMEUI.md#uidialogreaddialogresource)). Levers the whitelist cannot express: one shared return
(0x4ca520), bool exits through the result register (0x47b490, 0x4734c0),
zero-register caching (0x4049d0, 0x5329e0).
PickFollowedRacer 0x4a9d20 and CreatePodiumScene
0x45d480 became exact on 2026-12-07; SetFollowedRacer 0x4a9e80, the ProCircuit
dialogs 0x4d8fc0/0x4d9860 and the camera ticks 0x497e20/0x465c20 were probed
the same day without a match. Next come the reload and guard-local levers
(ROADMAP W7 item 3). For each target, read the full `match_one` diff and fix the first divergence. The largest
shift-recoverable gaps in the 2026-12-07 census (masked minus strict, difflib
ratios times bytes; `match_one` byte counts are lower) are:

| Function | Gap | Strict-equivalent / bytes |
|---|---:|---|
| SimulateLookAhead 0x40eca0 | 7508 | 9173/17585 |
| DrawCurrentLod 0x440f30 | 2645 | 4903/7851 |
| ReadDialogResource 0x46a920 | 2087 | 13493/16120 |
| LightAmbientPlusOne 0x49f8d0 | 1257 | 635/2235 |
| AdvanceMotionInterpolated 0x4a70c0 | 1239 | 1771/3327 |
| IntersectSegment 0x483d40 | 1165 | 2863/4140 |
| GenerateObjects 0x459ce0 | 1058 | 2062/3257 |
| ApplyFourMotionBlendAtPhase 0x4a9050 | 1022 | 880/2138 |
| BoxCapsuleOverlap 0x425900 | 1018 | 3274/4314 |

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

MATCHING.md#far-near-miss-triage "Not worth another attempt" lists seven rows whose
exhaustive sweeps found no plausible form; the registry diagnoses all seven
S: constant register 0x457480 and 0x5059d0, zero register 0x4049d0, dead
code 0x407440 and 0x47caa0, frame 0x44b200 and 0x46a920.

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
