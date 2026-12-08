# Far near-miss triage

Read-only triage of the rows of [NEAR_MISS_INDEX.md](NEAR_MISS_INDEX.md) whose
score is more than 256 bytes short of the retail extent (92 functions, taken
on 2026-11-15). No source was changed. The purpose is a worklist: which of
these are worth another matching attempt, and whether any of them computes
something different from retail.

## Result

- **No behavioural difference was found.** Class counts: B 0, S 31, R 61, U 0.
  Every difference that looked behavioural in the feature comparison (call
  targets, stored immediates, compare constants, x87 operation counts) was
  read in the disassembly and turned out to be an equivalent encoding. This is
  confirmed for the instructions read and a strong inference for the rest of
  each function: the larger R rows were skimmed by hunk, not read end to end.
- All 92 are linked by the current game build. `tools/linked_accuracy.py`
  reports no unexpected or missing call for the 88 it scores; the four it does
  not score are in `Bike.obj` (0x00405190, 0x00406ae0, 0x00407440, 0x0040c000).
- 14 of the 92 have no differential emulation case (19 at triage time) (listed at the end). The
  cases that exist were not run in this pass.
- Seven rows are now within 256 bytes and so no longer far misses:
  `0x0050dad0` (4913/5020), `0x004e6f80` (2100/2148), `0x0052a940` (3229/3254),
  `0x0051c720` (strict exact since 2026-12-07), `0x00509aa0` (1781/1788),
  `0x004cb330` (561/629, 2026-12-07), `0x00406ae0` (2381/2396).
  Row 40, `0x0052d610` (VisibilityQuadTreeNode::Traverse), is now strict exact in
  `src/krusty2/VisibilityQuadTree.cpp`; its sample is gone. Row 38,
  `0x00448560` (GetDXVersion), is now strict exact in
  `src/krusty2/DirectXVersion.cpp`; its sample is gone too. Row 48,
  `0x004a2560` (MediaControl::Open), is now strict exact in its unit. Row 74,
  `0x0047d470` (BuildNodeTexture), is now strict exact in its unit too. The
  score column and the index were re-measured together on 2026-11-28 (full
  extent, strict); a cell still reading "masked" could not be linked by
  match_one. Source cells give the current definition line.

## Linked-build census (2026-11-29)

Gameplay first, bytes second: every linked nonexact body of the HEAD build
(`tools/build_game.py`, then `tools/linked_accuracy.py --retail`, masked and
`--strict`) was compared feature by feature with retail: call targets mapped
to retail VAs, absolute float constants, immediates, conditional jumps and
x87 operation counts. Of 159 bodies, 20 differ in a call target or a
constant; `linked_accuracy` reports no unexpected or missing call. Each of
the 20 was read in the disassembly.

- **No behavioural difference was found.** Differential runs
  (`--compile -n 400 --fpcw 0x27f,0x7f`, 800 runs each, 0 mismatches):
  kb_ai_racing_line, grid_light_vertices, particle_render3d,
  car_procedural_tick, shadow_fill_triangle, collision_vec3_normalize,
  button_contains_point, multistate_contains_point, grid_walk_visibility,
  pcvideocard_create_mode_surfaces, tree_tree_query (1010 runs),
  projected_shadow_present, projected_shadow_render, halve565, halve555,
  grid_viewer_detail, collision_set_transform, bikerace_next_camera_target,
  follow_camera_load_file, visual_cue_tick, pcvideocard_probe_partial_uploads,
  gui_copy_screen_to_texture, grid_build_block_texture, texture_has_color,
  sound_set_primary_format, grid_vertex_cache_get_vertex,
  terrain_query_ground, resource_add_archive, texture_copy_rect_to,
  texture_create_surface, pcvideocard_probe_nonlocal,
  pcgame_profile_displays, and the new `tools/emu_cases/ui_edit_box_draw.py`
  (UIEditBox::Draw 0x004738a0, row 63: DrawImage and Blit arms, every
  alignment arm, the caret clamp and the IME path; a planted caret-limit
  change, `width - 1` to `width - 2`, is caught in 1 of 100 runs).
- **The five uncovered bodies now have cases, and all agree** (800 runs each,
  0 mismatches, 0 retail faults, every probe reached; each caught a planted
  change, then reverted):
  - `background_get_dc.py`, BackgroundImage::GetDc 0x004049d0: 11 probes;
    plant caught in 30 of 800 runs.
  - `main_dlg_handle_event.py`, MainDlg::HandleEvent 0x0044b200 (replay
    mode): the init, command, kind-9, close and other-kind arms, 18 probes
    (multi connections, IPX, TCP/IP, modem, zone, the profile rows). The
    virtual calls go through fake vtables that carry their callee pops; a
    sink-only version lost 4 bytes of ESP per SetEnabled and diverged in one
    MenuMulti run, a harness artefact. Plant (Enduro's `series = 5` to 4)
    caught in 8 of 800.
  - `quarry_prepare_geometry.py`, BaseQuarryEvent::PrepareGeometry
    0x004e14a0 (the "Atmosphere" debug page): 18 probes, every row and clamp
    arm and the three fog kinds; plant (SetParameters arguments swapped)
    caught in 258 of 800. Not covered: a fog of another kind leaves the
    atmosphere text unset, so both builds would print uninitialised stack.
  - `texture_group_repack_whole.py`, ManagedTextureGroup::RepackWholePages
    0x0050c960: 13 probes; plant (`level = 5` to 6) caught in 634 of 800.
  - `texture_group_repack_partial.py`, RepackWithPartialBlits 0x0050dad0:
    14 probes; plant (`>= 5` to `>= 6`) caught in 198 of 800. Not covered:
    the OnOutOfPageSpace call 0x0050e775 (an empty retail body) is not
    reached by these inputs, even with large kept plans.
- **0x00517340 Track::PlaceNear:** track_place_near has 2 mismatches in 800
  runs, both retail faults. In both the links input is [[1],[2,2],[]] with
  `fail_at=8`; the two bodies fault with the same status, calls and writes,
  and only EAX and ESP at the fault differ, by 4 each, which is the
  candidate's 0x24-byte frame against retail's 0x20. A frame-layout artefact
  of an input-induced fault, not a behaviour difference.
- **0x00507c10 Terrain::QueryGround** (physics; 970 instructions built
  against 970): terrain_query_ground agrees (800/800 at 0x27f and 0x7f).
  Terrain.bindings.json binds the helpers the unit leaves unresolved, each
  read in retail: `??D@YA?AUVec3@@ABU0@M@Z` 0x005015b0 (cdecl
  `(out, &v, s)`, s * each component), `??K` 0x0043c890 (1/s, then the
  scale), `??H` 0x00421cb0 (component sum), TerrainNormalize 0x005087b0 and
  TerrainDotInline 0x0040ae30; other units bind their Vec3 forms to the same
  addresses. Source shapes singled out by retail's bytes took match_one from
  strict 319/3085 (aligned 822/970) through 1634/3063 (aligned 909/970) to
  strict 2934/2963 (candidate 2963 B, all 970 instructions aligned, 0
  instruction diffs):
  one GetCellCorners call per arm (`if (normal) Get(.., n, ..); else
  Get(.., 0, ..);` gives retail's in-place `je; lea edx; push edx; jmp;
  push 0`, and frees ebx for pos and the dead `pos` slot for ix);
  each height scaled just before its vertex is built (retail's interleaved
  heights/v[] stores at 0x00507cfd..0x00507dc8); one function-scope `face`
  (all four TriangleNormal outputs are ebp-0x18 in retail);
  in every branch `if (flatShaded) { TriangleNormal(..); if (dot < 0)
  face = -face; *normal = face; } else *normal = TerrainNormalize(..);`
  (retail's dead face.x/face.y stores at 0x005086e3, its edx/eax/ecx copy
  registers and its cross-jumps: the (1, 3, 2) and (0, 1, 3) op* tails into
  the (0, 1, 2) copy-out at 0x0050808c, the (0, 1, 3) flip into the
  (0, 3, 2) constructor call at 0x005086db); and in TerrainNormalize |v|^2
  through an inline `TerrainLengthSq(v)` that returns `TerrainDotInline(v,
  v)`, a named `float inv = FastInvSqrt(lenSq);` (spilled to lenSq's slot
  ebp+0x10 before each out-of-line operator*) and a named result `Vec3 r =
  v * inv; return r;`. The extra inline level makes every expansion call
  0x0040ae30, as retail does; the named result costs enough budget that the
  last smooth blend calls operator/ three times (docs/VC6_INLINE_BUDGET.md).
  TerrainDotInline's grouping `(a.x * b.x + a.y * b.y) + a.z * b.z` is
  0x0040ae30's own body, and TerrainNormalize compiled out of line is
  0x005087b0 byte for byte (150/150).
  The three choices only work together. Each tried alone was ruled out at
  the earlier step: the if/else flip with a direct dot (1046), the dot
  inlined directly in TerrainNormalize (832; it then expands in the first
  two blends), and TerrainLengthSq without the if/else flip (no change).
  Other forms ruled out: `normal ? n : 0` as the argument (457), the ternary
  flip (815), block-scope faces (819), a `return` after the flat copy or
  `*normal = face = -face;` in the new shape (both move all three
  cross-jumps), and `return v * inv;` (1641).
  Left (29 bytes): v and heights trade frame slots (retail heights
  ebp-0xf0, v ebp-0xe0; the build has them the other way round). As a
  diagnostic only, two more address uses of v give retail's order. No
  source form tried moves it without changing the code: one call with a
  selected normals argument, member stores, separate vertices, v[k].y
  reads, `v + k` arguments.
  Caveat: TerrainDotInline is a file-static inline, so the linked game
  carries its own 29-byte copy next to VectorCalls.cpp's Vec3DotCall.
  Retail has one function at 0x0040ae30. That points to a shared
  header-inline dot in the original source; folding the two is a
  shared-header change and has not been done.
  audit_bindings: 0 findings.
- **LightManager workers** (LightAny 0x0049e6b0, LightOne 0x0049f1c0,
  LightAmbientPlusOne 0x0049f8d0, src/krusty2/LightEmitter.cpp): retail inlines `fld; fmul 255.0; call __ftol` where
  the build called LightingColorByte. grid_light_vertices agrees. Resolved
  2026-12-07: the helper is inline again, and the workers are registered at
  their full extents ([LIGHTEMITTER.md](LIGHTEMITTER.md#helpers)).
- **Equivalent encodings:** GUIUser::SetPointerDevice
  0x00488120 tests `owner != 0` before comparing it with `this`, the build
  the other way round, equal because `this` is not null
  (docs/GUI_POINTER_HELPERS.md lists the forms tried); the call-target
  differences of ReadDialogResource, MainDlg and CreateRacers are folded
  identical functions; UpdateRiderPose's are the documented tail-merge
  duplication and SelectTexture's the documented dead compare.
- **No byte change was kept.** ResourceManager::AddArchive (row 26) was
  rechecked against docs/RESOURCEMANAGER.md: every form suggested in step 14
  below is already recorded there as unchanged.

## Method

1. Rows extracted from the index; each function compiled once with authentic
   VC6 SP3, one compile at a time.
2. `tools/rank_near_misses.py` gave the aligned instruction diff (raw, frame-
   and register-masked, mnemonic-only).
3. A register-independent feature comparison was computed per function:
   size, instruction count, frame size, conditional jump count, and multiset
   differences of call targets, stored immediates, compare constants and x87
   mnemonics.
4. Any function with a feature difference was opened at the differing hunks.
5. `tools/linked_accuracy.py` on the latest build gave the linked source and
   the linked masked score.
6. Scores in the table come from `tools/match_one.py -q` run on 2026-11-15.

Reproduce one row (source, VA and extent from the table):

```bash
export VC6_ROOT="$(pwd -W)/work/vc6sp3-disc" MCM2_EXE="$(pwd -W)/work/game/mcm2.exe" PYTHONPATH=.
python tools/match_one.py src/krusty2/KrustyBike.cpp 0x492ad0 2315 -q
python tools/rank_near_misses.py --help
```

Classes:

- **B** behavioural: a different call target, constant, branch condition,
  missing or extra store, or operand order that changes the value.
- **S** structural: same behaviour, different shape (inline boundary, block
  layout, tail merging, frame size, an inline-asm helper in retail).
- **R** register, scheduling or frame-slot noise: same instructions in the
  same order up to register choice, slot offsets and local reordering.
- **U** not determined.

EV (expected value) is the byte gap times my estimate that another attempt
recovers most of it without breaking the compiler-gaming rule; it orders the
table. The estimate is provisional. Diagnoses that begin "Header:" repeat what
the source comment records and were not re-derived. Risk is gameplay risk if
the function were wrong, not a finding that it is.

## Ranked table

| # | VA | Function | Source | Score (strict) | Class | Risk | Linked by game build | EV | Diagnosis |
|---|---|---|---|---|---|---|---|---|---|
| 1 | `0x00493660` | KrustyBike::InterpolateNetworkState | src/krusty2/KrustyBike.cpp | 2351/8558 (2026-12-07; was 2349) | R | low | yes, same file (0.989) | 625 | 2260/2260 insns, frame and slots exact, same 53 calls and 235 stores; 44 masked diffs (`c` widened through its stack home, `(len+50)^2` store order, fld/fmul order). Round 7: the fld/fmul order was the wheel roll's squared speed, fixed by a z*z + (x*x + y*y) |v| helper (aligned 2203, 70 differing); the `(len+50)^2` store already precedes the test. |
| 2 | `0x00492ad0` | KrustyBike::SendStateDelta | src/krusty2/KrustyBike.cpp | 192/2315 | R | low | yes, same file (0.992) | 531 | 640/642 insns, frame 0x34 exact, 5 hunks: the record-interval test is `je end` where retail has `jne deltas ; push 0 ; jmp end+1`, and the push order of the final call. |
| 3 | `0x004e14a0` | BaseQuarryEvent::PrepareGeometry | src/krusty2/QuarryStuntEvent.cpp | 1760/1760 EXACT (was 166/1756) | R | low, emu case quarry_prepare_geometry agrees | yes, same file | 0 | Done 2026-12-04: the guard reads `TrackGame* game = g_TrackGame;`. Calibration case added at 1760 bytes (the 1756 extent dropped the jump table's last entry). |
| 4 | `0x0040eca0` | SimulateLookAhead | src/krusty2/BikeAI.cpp | 1751/17585 (2026-12-07, was 1763; aligned 3658 of 3966; sample form 1542, emu-divergent) | S | med | yes, same file (0.957) | 481 | 17480 B compiled, frame 0x954 vs 0x93c, 132 calls as in retail; since the lean's scaled acceleration is a named step (2026-12-07) all are retail's, in retail's order, but the end site `contact = sideF * frontS + front` (calls 0x5015b0/0x421cb0 where retail inlines it with two ctor calls). The loop-head drag is `accR -= vR * drag` with `float drag = 0.0f` (retail's unfolded zero subtractions at 0x40f5fb) and `up` is set up in the `!side` arm. Left: retail loads up.x/up.z from a copy of the zero temporary (folded in the candidate), a few temporary/store orders, the frame. |
| 5 | `0x00417ed0` | BikeRace::Create | src/krusty2/bikerace.cpp | 6758/6768 strict (was 2805/6756) | R | low, emu 0/800 differ | yes, the unit | 5 | 1818/1819 insns, frame 0x4e8 equal; the two vector-length spills are retail's. Left: one store (girlOffset.z at +0x98d) scheduled after the box offset's fadd where retail has it before. |
| 6 | `0x004db0d0` | ProjectedShadow::ComputeBounds | src/krusty2/ProjectedShadow.cpp:395 | 227/2020 | R | low, emu 0/800 differ | yes, same file (0.996) | 452 | Same instruction sequence except the frame size (0xa8 against 0xc0) and one load schedule; the products are now a float[3][3] at retail's homes (131/189 frame accesses at retail's offsets, was 24). Left: retail splits the extent copy by field over three 12-byte regions and gives `hi` and the mode-3 eye their own slots. |
| 7 | `0x004de590` | BaseQuarryEvent::LoadEventObjects | src/krusty2/QuarryStuntEvent.cpp | 6140/7952 strict (2026-12-07; was 5876, first 2044) | R | low, emu 0/1600 differ | yes, the unit | 138 | 2160 of 2209 insns align, 7947 bytes, frame 0x650 and spill homes equal; identical up to the car arm's inner loop except one register in the `needed` sum. Left: register allocation (that loop's entry pointer against retail's full-path shape, registers after the animation loop). Round 7 (2026-12-07): 11 forms (`needed` sum spellings, initialised estimates, entry pointer and table locals) inert or worse (QUARRYSTUNTEVENT.md). |
| 8 | `0x00463a30` | FollowCamera::ProcessCameraInput | src/krusty2/FollowCam.cpp | 4058/4058 exact (2026-12-04; was 927/4058) | R | low, emu 0/800 differ (`follow_camera_process_input`, fpcw 0x27f and 0x7f) | yes, same file | 0 | Solved: the eight extra instructions were per-arm `return moved` epilogues (inline `xor al, al` / `mov al, bl` copies) against retail's three joystick reloads. The pov `x`/`y` are declared inside each joystick block, which gives retail's reload after the null test; the arms fall through to one `return moved` and the joystick early exits `goto done`; the override arm restates `moved = false`, without which `moved` loses ebx to the 1.55 clamp constant (status comment). |
| 9 | `0x00413200` | KrustyBike::SimulateAIFrame | src/krusty2/BikeAI.cpp | 4073/4112 (was 2044; 2153 before the frame-layout pass) | R | low, emu kb_ai_step/kb_simulate_frame 0 mismatches | yes, same file (0.991) | 207 | 1121/1120 insns (1115 aligned), frame and slots equal, same size, 6 instruction diffs: ground lean clamp kept on the x87 stack (0x488), scalar-first loads of the angular-velocity cross's y/z scale (0x5a9), the rear lever's x row operand order (0x6e0). |
| 10 | `0x00425900` | BoxCapsuleOverlap | src/krusty2/BoundingBoxTreeQuery.cpp:239 | 2450/4321 | R | low | yes, same file (0.995) | 187 | 1301/1300 insns, 8 masked diffs: retail calls DotProduct (0x40ae30) in the seventh normalisation where the candidate expands it (26 vs 27 calls), two fxch, and a permuted frame that accounts for most of the byte gap. Round 7 (2026-12-07): the inline budget; retail spent at least about ten never-taken statements' worth more before the seventh normalisation. A named-result projection dot reproduces the calls with all 1300 instructions aligned (2448) but breaks PointSegmentDistance in the shared QueryDot; not kept. |
| 11 | `0x00459ce0` | EcoSystem::GenerateObjects | src/krusty2/EcoSystem.cpp:1363 | 524/3257 (2026-12-07; was 521, 366 before; aligned 648 -> 742 -> 745 of 904) | R | low, emu 0/1200 differ | yes, src/krusty2/EcoSystem.cpp (0.914) | 179 | Fixed: the cluster test branches in place in every TGA format (72 conditional jumps as retail; `EcoTgaIsSet` returns 1 inside each branch). Left: 3266 vs 3257 B, scalar slot order and register choice, VC6 threading the `mode` arms past the `if (mode)` test retail repeats, the cluster loop entered without retail's rotation. |
| 12 | `0x00514550` | UpdateSuspensionProbe | src/krusty2/Tire.cpp:839 | 2566/4258 | R | med | yes, same file (Vehicle.cpp calls it directly) | 169 | 1215/1215 insns, frame 0xc0 equal, same calls and stores; 16 masked diffs: four call/ctor temporaries in `rolled`'s slot, the owner branch's late pointer load, lateral cross load order. |
| 13 | `0x00414370` | KrustyBike::UpdateAIRacingLine | src/krusty2/BikeAI.cpp | 792/4802 (2026-12-07; was 782, 645 before) | S | low | yes, same file (0.951) | 166 | Unit body (the former bring-up's) 1294/1302 insns, 53 masked hunks: retail reloads `statusNode->nextGate` at 0x4149e2 where VC6 keeps it in edi, and schedules the vector copies and setup stores in another order. Stores and calls agree. Round 7: roam target stored x, z, y and a direct count store in the run-up arm (aligned 1190 -> 1192 of 1302, match_one); the first size difference is VC6's terrain reload after the roam x store, a whole-function register-pressure effect (docs/BIKEAI.md). |
| 14 | `0x0046a920` | UIDialog::ReadDialogResource | src/krusty2/gameui.cpp | 1615/16130 (the sample form, without the Set_Default FontName fix, was 1627) | S | low | yes, same file (0.967) | 145 | True extent is 16120 B (the index row says 2323). 4415/4418 insns, same 417 calls; frame 0x9bf4 vs 0x9c74. Header: retail has an unreferenced 0x80-byte local no source form reproduces, and keeps the control in ebx. |
| 15 | `0x00440f30` | D3DIMSoultreeObject::DrawCurrentLod | src/krusty2/D3DIMSoulTree.cpp | 2288/7856 (was 753) | S | low | yes, src/krusty2/D3DIMSoulTree.cpp | 143 | 1728/1897 insns aligned, 171 diffs, frame 0x9d8 vs 0x9e8. `this` in esi fixed: Vector3 struct copies (mode 5 ring/lines, mode 2 vertex position) were lea esi/edi block moves; per-component copies give retail's allocation. Left: mode 2 facing keeps worldNormal on the x87 stack (no dot spelling reproduces it), mode 8 rereads localVertices, mode 4 `dec edi`, 0x10 bytes of temporaries. Ruled-out forms in the status comment. |
| 16 | `0x004a3c80` | MorphBastardModifier::ControllerAngles | src/krusty2/MorphBastardModifier.cpp:326 | 3137/3878 (was 570) | S | low, emu morph_controller_angles 0/800 differ | yes, src/krusty2/MorphBastardModifier.cpp (0.914) | 133 | Same size, frame 0x1fc and call sequence as retail, 879/896 insns aligned, 17 instruction diffs. Fixed: the product as MatrixMultiply's by-value text (retail's rep movsd), the x block through inline row/cross helpers built member-wise, the axis-angle body in AxisAngleMatrix's store order with `a * (t * b)` products, separate per-block angles. Left (scheduling/tie-breaks): term order of four product sums ((1,0), (1,1), (3,1), (3,2)), two cross-product copies scheduled differently, the x block's t*y/t*z kept with `fst` where retail stores and reloads, one `add esp` before `fcomp`. Round 7 (2026-12-07): named t*y/t*z locals (555..1535) and uniform groupings of the inline multiply's sums (2543..2963) are worse; the four sums are a declaration-count tie-break ([MORPHBASTARDMODIFIER](MORPHBASTARDMODIFIER.md#controllerangles)). |
| 17 | `0x0044b200` | MainDlg::HandleEvent | src/krusty2/dlgprocs.cpp:171 | 962/5292 | S | low, emu case main_dlg_handle_event agrees | merged into the unit (0.992) | 130 | 1381/1382 insns and only 14 masked diffs, but frame 0xc64 vs 0x6c4: retail shares one slot between the two ConnectionInfoType[5] arrays. [DIALOGPROCS.md](DIALOGPROCS.md#maindlghandleevent): about 30 source shapes and 16 flags tried; only /GX- shares the slot. |
| 18 | `0x004210f0` | BikeRace::WriteRelativePositions | src/krusty2/bikerace.cpp | 466/2960 strict | S | low, emu 0/600 differ | yes, the unit (0.981) | 126 | Call sequence equal to retail's (the out-of-line Vector3 constructor, dot, scale and operator+/- helpers); register choice and scheduling differ. |
| 19 | `0x004e4d10` | RaceSound::RefillStream | src/krusty2/racesnd.cpp | 806/2038 | R | low | yes, in its unit (0.978) | 123 | 605/603 insns: one `field_0x18 = rest` store cross-jumped in retail, and the looping path's half kept in ebp. |
| 20 | `0x0048b100` | VisualCue::Tick | src/krusty2/Krusty3DObjects.cpp:292 | 268/2816 | S | low | yes, same file (0.932) | 121 | 2026-12-01: register allocation only. VC6 caches 0 in ebx to test `hasFinished` as `cmp byte, bl`; retail caches it in edi, tests through cl and uses ebp for the PointAt copy. With that test replaced by `== 2` (diagnostic) the body gives 2735/2796 with retail's three hide epilogues and tail merges (HEAD's source with the same diagnostic: 235). Every byte-test spelling tried keeps ebx ([KRUSTY3DOBJECTS](KRUSTY3DOBJECTS.md#visualcuetick)). |
| 21 | `0x004c69c0` | PCTextureMap::CreateSurface | src/krusty2/PCTexMap.cpp:293 | 455/2033 (2026-12-07; was 518, positional: the non-mip chain is 3 bytes longer) | R | low, emu 0/1600 differ (`texture_create_surface`, fpcw 0x27f and 0x7f) | yes, then the sample samples/render/TextureSurfaceCreate.cpp (0.957); now the unit | 121 | 557/579 insns aligned (was 555), same 32 calls and 34 stores. A format list per fallback case gives retail's mip chain; left: the non-mip chain's cross-jump keeps the 4444 case where retail keeps the 565 case ([PCTEXTUREMAP.md](PCTEXTUREMAP.md#createsurface)). |
| 22 | `0x004a70c0` | Character::AdvanceMotionInterpolated | src/krusty2/Motnctrl.cpp:699 | 160/3432 (2026-12-07; was 307/3333; aligned 765 of 958) | S | low | yes, src/krusty2/Motnctrl.cpp (0.905) | 121 | Frame 0x2d0 vs 0x2dc. Since the blend sums go into a pose, every call is retail's but the extrapolation's `delta * ffps`, which retail calls `operator*` 0x005015b0 for (+0x54c); `this` in edi vs esi, the motionStopped compare and the angle sequence ([MOTNCTRL.md](MOTNCTRL.md#advancemotioninterpolated)). |
| 23 | `0x0048eea0` | KrustyBike::UpdateRiderPose | src/krusty2/KrustyBike.cpp | 609/2952 (was 608; aligned 732 -> 740 of 753) | S | low, emu 0/1200 differ | yes, same file (0.971) | 117 | Frame 0x50 exact. Tail merging of the head-turn arms differs (the candidate duplicates the +0x1554/+0x1558 stores retail shares), switch compare polarity. The crash clamp spill is fixed: Bike's min(max(t, 0.25), 0.75) idiom. |
| 24 | `0x0042fd80` | CarProcedural::Tick | src/krusty2/CarProcedural.cpp:304 | 2840/2909 (was 604) | R | med, emu 0/800 differ | yes, src/krusty2/CarProcedural.cpp (0.941) | 116 | 2909/2909 B, 771/782 insns aligned, frame 0xdc and slots equal. Fixed (docs/CARPROCEDURAL.md): min(max()) steering clamp, one look/up axis pair shared by the body and the wheels, the sensor frame written out as ObjectPlacement writes it (operator[] cross), `target` per component. Left: 11 positional insns, x87 operand order in the `back` normalisation/blend and the flat-axis dot, two copy stores scheduled early. Round 7 (2026-12-07): about 30 forms, none kept; the dot's x order flips with unrelated edits (2842), so no form is singled out. |
| 25 | `0x004e7d60` | VCRInterface::Tick | src/krusty2/recorder.cpp:446 | 276/2448 | R | low | yes, same file (0.960) | 109 | 799/792 insns, same 62 calls and 24 stores; 54 masked diffs, slot order. |
| 26 | `0x004e9030` | ResourceManager::AddArchive | src/krusty2/ResourceManager.cpp:110 | 120/804 | R | low (resource_add_archive agrees) | yes, same file (0.991) | 103 | 265/266 insns, 5 diffs, all from retail homing `archive` in the `new` temporary's slot. |
| 27 | `0x004da7b0` | ProjectedShadow::Init | src/krusty2/ProjectedShadow.cpp:91 | 153/778 masked (link error in match_one); index 153/777 (masked) | R | low | yes, same file (0.992) | 94 | 239/239 insns, 4 masked diffs: register choice in the sprintf/QueryFlag set-up. |
| 28 | `0x00405190` | ApplyCollisionEvent @Bike | src/krusty2/Bike.cpp | 1758/2874 | R | low: `bike_apply_collision_event` agrees (1200 runs, 0 differ) | yes, Bike.obj (not scored) | 89 | Frame 0xac equal; the 68-insn count gap is the trailing jump and byte tables in the retail extent. Left: slot offsets of velA, blend and the 0x3ea temporary. Collision response with locals left uninitialised on purpose (provisional) and no differential case when triaged; `tools/emu_cases/bike_apply_collision_event.py` now covers every kind (0 of 1200 differ). |
| 29 | `0x004cf2a0` | DitherConvert | src/krusty2/Pixtrans.cpp:660 | 276/1759 | R | low | yes, same file (0.973) | 89 | 562/566 insns; ebp push placement and y-loop pointer set-up order. 2026-12-07: retail carries `output565 - output555` in edx across the y back edge, VC6 the next source row; about 100 forms (pointer orders, test placement, named and stepped row pointers) none closer (PIXTRANS.md). |
| 30 | `0x00426be0` | BoxTriangleQuery | src/krusty2/BoundingBoxTreeQuery.cpp:388 | 1542/2576 | R | low | yes, same file (1.000) | 83 | Linked masked score 1.000 (626/626). Min/max of the projections stay on the x87 stack in retail; frame slot offsets. |
| 31 | `0x004c3100` | PCJoystickDevice::ReadBufferedState | src/krusty2/PCInputDeviceType.cpp:309 ([JOYSTICK_BUFFERED_STATE](JOYSTICK_BUFFERED_STATE.md#identity-and-complete-extent)) | 699/1528 (1657 B with the tables, retail size; was 120/1641); index 699/1528 | R | low | yes, same file (0.915) | 76 | Counts equal since FilterAxisSpike returns the spike value from inside the `joystickFilter` test (`return (... ) ? current : value;`) instead of assigning `value` (emu joystick_read_buffered_state 0/800; the behaviour test's 4520 records match). Left: in axis cases 0/1 the `mov reg,[edi]` load sits before the fld where retail loads after it, and the unfiltered arm re-reads `[edi]`. |
| 32 | `0x004f2340` | MultiPlayerDlg::SendStartMessage | src/krusty2/SelectGamePicProcs.cpp:374 | 942/2148 (was 934) | R | low | yes, src/krusty2/SelectGamePicProcs.cpp (0.964) | 73 | 582/580 insns, same calls and stores. The random grid draw now takes its key before reading the id, as retail does (the id load follows the rand() call), which closes that loop. Left: register allocation of the start block. Retail gives the racer total esi, bikes edi, riders ebx and names ebp, keeps bikes/riders across the loops and compares the total from its home `[esp+0x1c]` at the end; VC6 here gives the total ebp for the whole function (reloads after each loop), riders esi, names edi, bikes ebx. Copies, scope, NULL-initialised arrays, a separate count local and operand orders all coalesce to the same code. |
| 33 | `0x00517340` | Track::PlaceNear | src/krusty2/Track.cpp:597 | 102/1533 | S | med | yes, BikeAI.cpp (0.842) | 72 | 501/489 insns, frame 0x24 vs 0x20: VC6 gives the candidate list a frame slot and other registers; the out-of-memory exit sits inside the walk loop. Header: a differential run already found and fixed one argument-order bug here. |
| 34 | `0x004280e0` | TreeTreeQueryNodes | src/krusty2/BoundingBoxTreeQuery.cpp:653 | 450/2228 | S | low | yes, same file (0.929) | 71 | One constructor still expanded (43 calls vs 42) and the recursion tails are cross-jumped differently. |
| 35 | `0x004513a0` | MPRaceInfoDlg::HandleEvent | src/krusty2/dlgprocs.cpp:1925 | 2012/2012 exact (2026-12-07; was 595, scored against 2004 bytes; the extent runs to 0x451b7c) | R | low, emu 0/1600 differ (`mp_race_info_handle_event`, fpcw 0x27f and 0x7f) | merged into the unit | 0 | Solved: `time` and `best` are declared in the block of racers still in the race. An array declared in a block makes VC6 reload eventManager for the position read through the address it keeps from the loop test; declared at function scope, the loaded pointer is reused. |
| 36 | `0x0042a640` | SegmentSegmentDistance | src/krusty2/BoundingBoxTreeQuery.cpp:1091 | 73/1471 | R | low | yes, same file (0.948) | 70 | 462/468 insns, same 31 calls; retail homes floats in the dead d0/d1 argument slots (frame 0x60 vs 0x80). |
| 37 | `0x004a4c60` | MorphBastardModifier::ModifyMesh | src/krusty2/MorphBastardModifier.cpp | 1571/1571 exact (2026-12-07; was 185/1571) | R | low, emu 0/800 differ (`morph_modify_mesh`, fpcw 0x27f and 0x7f) | yes, same file | 0 | Solved: both delta loops read the vertex index before the `lastWeights[d]` store (retail loads it first) and the upper loop forms the delta before it; the weight block is nested in `if (lo != -1)` so the lo test jumps to the upper test as in retail; one counter serves the channel and vertex loops ([MORPHBASTARDMODIFIER](MORPHBASTARDMODIFIER.md#modifymesh)). |
| 38 | `0x00448560` | GetDXVersion | src/krusty2/DirectXVersion.cpp (now exact) | 170/1011 | R | low, no emu case | yes, same file (0.914) | 67 | 344/345 insns; zero register ebp vs edi, frame 0x11c vs 0x118, and the build-number test as `cmp word ptr` where retail loads, masks with 0xffff and compares. Now exact (1011/1011) in the DirectX SDK sample's shape: the DirectDraw7 test as the sample's two early returns and `dwBuildNumber & 0xffff` ([PUBLISHED_SOURCES](PUBLISHED_SOURCES.md)); the sample is gone. |
| 39 | `0x00457480` | EcoSystem::ReadEst | src/krusty2/EcoSystem.cpp:644 | 561/2629 | R | low | yes, src/krusty2/EcoSystem.cpp (0.989) | 62 | 13 diffs, all the constant 1 held in edi (VC6 zero/one-register over-cache, docs/VC6_ZERO_REGISTER.md). A fix would be compiler-only. |
| 40 | `0x0052d610` | VisibilityQuadTreeNode::Traverse | src/krusty2/VisibilityQuadTree.cpp (now exact) | 2265/3027 | R | low | yes, same file (0.988) | 61 | 1056/1056 insns: VC6 cross-jumps a different pair of call tails (direct 32 vs 33, slot-2 indirect 15 vs 14). |
| 41 | `0x004a5e40` | MotionManager::LoadVue | src/krusty2/Motnctrl.cpp:205 | 505/1090 | R | low | yes, src/krusty2/Motnctrl.cpp (0.990) | 58 | 301/301 insns, 5 masked diffs: a register permutation (ebx/ebp, esi/edi). |
| 42 | `0x00447a00` | DebugOverlay::LoadFont | src/krusty2/DebugOverlay.cpp:65 | 980/980 exact (2026-11-28; was 463/980) | S | low, emu 0/600 differ | yes, same file | 0 | Solved: the GetDC/ReleaseDC `failed` label inside the CreateTextureSurface failure arm, before `return 1`, keeps the CreateFontIndirect failure apart and puts the shared epilogue after the success return (docs/DEBUGOVERLAY.md). |
| 43 | `0x004507a0` | SPRaceInfoDlg::HandleEvent | src/krusty2/dlgprocs.cpp:1680 | 1668/1668 exact (2026-12-07; was 589/1668) | R | low, emu 0/1600 differ (`sp_race_info_handle_event`, fpcw 0x27f and 0x7f) | merged into the unit | 0 | Solved: the race-time loop declares its `time` and `best` buffers in its body, which makes VC6 reload eventManager at the body top through the `lea [TrackGame+0x570]` address it keeps from the loop test, as retail does. |
| 44 | `0x004cdf10` | Halve8888 | src/krusty2/Pixtrans.cpp:41 | 101/628; index 110/636 (candidate 628) | R | low | yes, same file (0.954) | 53 | 194/196 insns, 12 masked diffs: the lower-row pointer is `top + stride` where retail biases it to the alpha byte. 2026-12-07: 18 more forms (lower-row pointers, block read orders, alpha locals), none closer (PIXTRANS.md). |
| 45 | `0x004fb8c0` | SetMatrixIn | src/krusty2/soultree.cpp:221 | 1075/1096; index 1075/1096 | R | low, emu 0/800 | yes, same file (0.971) | 2 | Same size, frame, calls and slots since delta is built with the Vec3 constructor (both transposes call 0x4fefb0); one `lea ecx,[esp+0x50] ; push ecx` scheduled two x87 instructions before retail's. |
| 46 | `0x00508bc0` | TerrainShadow::IsShadowVisible | src/krusty2/TerrainShadow.cpp:166 | 2749/3092 | R | low | yes, src/krusty2/TerrainShadow.cpp (0.984) | 51 | 823/824 insns, frame and slots match; 14 masked diffs: mode 1 right/up copy scheduling and push order around ProjectVertices. |
| 47 | `0x00481de0` | DrawableGridNode::WalkVisibilityQuadrants | src/krusty2/Griddraw.cpp:1556 | 73/1750 | S | low | yes, same file (0.733) | 50 | 499/500 insns but 248 masked diffs and the lowest linked score of the set (0.733): the depth switch and the size-16 path are laid out in another order; `coarse` in ebx in retail ([GRIDDRAW](GRIDDRAW.md#drawablegridnodewalkvisibilityquadrants)). |
| 48 | `0x004a2560` | MediaControl::Open | src/krusty2/MediaControl.cpp (now exact) | 53/656 | R | low, no emu case | yes, same file (0.944) | 48 | 214/218 insns, same calls and stores; retail saves ebp and orders slots differently. Now exact (646/646): every result kept in `hr` as in the DirectShow SDK samples, and the width stored before the height ([PUBLISHED_SOURCES](PUBLISHED_SOURCES.md)). |
| 49 | `0x004dbd30` | ProjectedShadow::Present | src/krusty2/ProjectedShadow.cpp:592 | 282/1432 | S | low | yes, same file (0.837) | 46 | Per-format row loops match in shape; register assignment of the clip fields differs and retail uses byte operations on field_0x94 for the format-9 constants. 2026-12-07: 8 forms of the constant block (key types, a `sumKey` local, result types), none closer ([PHYSICS_VALIDATION.md](PHYSICS_VALIDATION.md#collisionpoint-and-projectedshadow)). |
| 50 | `0x004d8c40` | PCLastRaceDlg::PayOutRace | src/krusty2/ProCircuitProcs.cpp | 883/883 exact (2026-12-07; was 427/886) | R | low, emu 0/800 differ (`pay_out_race`, fpcw 0x27f and 0x7f) | yes, same file | 0 | Solved: the per-racer net reads winnings, stunt, repairs and medical into locals after `paid += winnings`; retail keeps stunt and repairs in registers and reloads medical (docs/PROCIRCUIT.md). |
| 51 | `0x0051c720` | RadarOverlay::DrawTrackOutline | src/krusty2/TrackOverlay.cpp:1673 | 1016/1016 exact (2026-12-07; was 927/1016) | R | low, emu 0/1600 differ (`radar_draw_track_outline`, fpcw 0x27f and 0x7f) | yes, same file | 0 | Solved: the clip points are `float[3]` like the circle, which gives retail's 0x8c frame, and the entering clip stores start then end. The child-link loop's reload of the node comes from reading `current->node` through a pointer to the list entry; a `TrackNode*& node` reference reuses the loop test's load. |
| 52 | `0x0047caa0` | DrawableGridNodeSharedTextures::SelectTexture | src/krusty2/Grid1.cpp:92 | 213/1712; index 213/1728 | R | low | yes, same file (0.981) | 45 | Retail keeps a fourth ladder compare (`g * 4.0f` against detail at 0x47cb50) whose result nothing reads; the source's version folds. Reproducing it needs a no-op form ([GRID1](GRID1.md#selecttexture)). |
| 53 | `0x004f8220` | MPBikeRiderDlg::FillBikeRiderLists | src/krusty2/SelectGamePicProcs.cpp:2102 | 110/840 | R | low | yes, src/krusty2/SelectGamePicProcs.cpp (0.932) | 44 | 258/257 insns; zero register ebp vs edi, and `flags & 4` kept in a slot in retail. Web priority: retail ranks the bike index above `flags` and KrustyUI, VC6 here below both; neither `byModel` nor the zero web demotes it (diagnostics); 12 more forms flat or worse (2026-12-07, docs/SELECTGAMEPICPROCS.md). |
| 54 | `0x00427c10` | SegmentTriangleQuery | src/krusty2/BoundingBoxTreeQuery.cpp:559 | 943/1101; index 943/1101 | R | low | yes, same file (0.959 at 424 strict) | 41 | 352/352 insns; shared `return 1` and a `found` flag gave retail's ebp constant; only the entry copy of segment[1] is scheduled differently. |
| 55 | `0x004815e0` | DrawableGridNode::ComputeViewerDetail | src/krusty2/Griddraw.cpp:1347 | 64/1083 | R | low | yes, same file (0.887) | 41 | 308/314 insns; retail keeps both axis deltas on the x87 stack across the near/far branch ([GRIDDRAW](GRIDDRAW.md#drawablegridnodecomputeviewerdetail)). |
| 56 | `0x00435830` | CollisionObject::SetTransform | src/krusty2/CollisionObject.cpp:1168 | 890/1684 | S | med | yes, same file (0.833) | 40 | Hull case's inline 4x4 product: per-element term order differs from retail (131 masked diffs, 513/523 insns). 2026-11-28: the natural `a[i][k]*b[k][j]` spellings (flat sum, or the 3-term sum plus the fourth) give 658 and 574, either factor order. The source parenthesises each sum; `collision_set_transform` agrees bit for bit at 0x27f, 0x7f, 0x37f and 0xe7f (1200 runs, no ulp tolerance), so the difference is load order, not association. |
| 57 | `0x004bdc00` | SoundMemoryManager::LoaderThreadProc | src/krusty2/PCAudio.cpp:1152 | 91/483 | R | low | yes, same file (0.871) | 39 | Same calls, stores and branches (155/155 insns). Retail keeps audio in ebp and `&cs` in ebx; the candidate caches an import pointer in a register (2 `call reg` against 0). |
| 58 | `0x00483d40` | GridNode::IntersectSegment | src/krusty2/GridNode.cpp:177 | 626/4140 (was 165) | S | low | yes, same file (0.916) | 38 | Retail has an ebp frame and four bare `fistp [eax]` from the inline-asm helper `FloatToIntFistp` ([INLINE_ASM_FLOATTOINT](INLINE_ASM_FLOATTOINT.md)). Aligned 1218 -> 1296/1387 from four forms read off the bytes: `while ((x += step) <= p1->x)` crossing loops, member-by-member copies of *p0/*p1, `children[index]` read at each use (FindLeaf's idiom), `cross[k] - Vec3(ix * cellSize, iy * cellSize, 0.0f)`. First difference is allocation: retail keeps nx/ny in ebx/edi and p1 in edx per region, here p1 gets edi (see [GRIDDRAW](GRIDDRAW.md#gridnodeintersectsegment)). Emu 0/800. |
| 59 | `0x005059d0` | Terrain::Load | src/krusty2/Terrain.cpp:132 | 894/2117 | R | low | yes, same file (0.985) | 37 | 627/628 insns; VC6 caches 3 in ebx where retail caches -1 after the palette branch. Header: about 80 forms tried. |
| 60 | `0x0050b080` | TextService::DrawTextInto | src/krusty2/TextService.cpp:119 | 530/890 | R | low | yes, same file (0.975) | 36 | 255/256 insns, 9 masked diffs: w and v trade esi and a stack slot. |
| 61 | `0x0050b400` | TextService::DrawText4444 | src/krusty2/TextService.cpp:176 | 398/758 | R | low | yes, same file (0.970) | 36 | 217/218 insns, 9 masked diffs: w and v trade esi and a stack slot. |
| 62 | `0x0050b700` | TextService::DrawText1555 | src/krusty2/TextService.cpp:228 | 398/758 | R | low | yes, same file (0.970) | 36 | Same shape and same difference as 0x0050b400. |
| 63 | `0x004738a0` | UIEditBox::Draw | src/krusty2/gameui.cpp:3587 | 76/973 | R | low (ui_edit_box_draw agrees) | yes, src/krusty2/gameui.cpp (0.877) | 36 | 306/310 insns, frame 0x38 vs 0x40; retail keeps the width and the redraw count in memory. |
| 64 | `0x00512990` | WriteTga | src/krusty2/Tgafile.cpp:742 | 581/1074 (was 418/1083) | R | low, emu tga_write 0/600 differ (fpcw 0x27f and 0x7f) | yes, same file (0.951) | 33 | same 22 calls, 1073/1074 bytes; the depths share one close-and-return tail as in retail, and the byte `descriptor` frees its slot for the pixels as in retail; left: the 24-bit and 565 column counters take ebx where retail keeps `file` there, so the file slot and the row offsets differ ([TGAFILE.md](TGAFILE.md#writetga)). |
| 65 | `0x00430b10` | CarProcedural::PositionAtTime | src/krusty2/CarProcedural.cpp:488 | 671/843 (2026-12-07; was 299/843) | R | low, emu 0/800 differ (`car_position_at_time`, fpcw 0x27f and 0x7f) | yes, src/krusty2/CarProcedural.cpp (0.934) | 33 | 257/266 insns aligned. The chord reads the positions through references and the second tangent indexes `pathKeys[next + 1]` (retail's addressing; `this` back in esi). Left: the last sum's operand order and the pop placement, both from `operator+`'s named form; the constructor form is exact with a slightly larger caller (inline budget, docs/CARPROCEDURAL.md). |
| 66 | `0x0050dad0` | ManagedTextureGroup::RepackWithPartialBlits | src/krusty2/TextureCache.cpp:509 | 4913/5020 | R | low, emu case texture_group_repack_partial agrees | yes, src/krusty2/TextureCache.cpp | 32 | 1597/1597 insns, equal size, 10 hunks: one `[esp+0x28] = ebx` store 17 instructions later than retail, two `mov ecx` / `fmul` pairs swapped, one push/load order ([TEXTUREMAPMANAGER.md](TEXTUREMAPMANAGER.md#repackwithpartialblits)). |
| 67 | `0x00519a20` | StatsOverlay::DrawStandings | src/krusty2/TrackOverlay.cpp:619 | 605/1004 | R | low | yes, same file (0.965) | 32 | 342/342 insns, same calls; 16 masked diffs. 2026-12-07: `this` and the view swap edi/ebp because the after-loop compare (retail has none) ranks `row` above `this`; every compare-free form (goto, flag, `diff` after the loop) gives 540/1012 with `this` held through the loop (docs/TRACKOVERLAY.md). |
| 68 | `0x004079c0` | LoadBike @Bike | src/krusty2/Bike.cpp | 6428/6745 | R | low | yes, Bike.cpp's own body (the Group1_KbBikeLoader forwarder linked at 0.987 until it was retired) | 32 | 1633/1633 insns, equal size, same 108 calls and 168 stores; spill homes and store scheduling of the string tables and Vec3 constants. |
| 69 | `0x0047d780` | DrawableGridNodeSharedTextures::BuildBlockTexture | src/krusty2/Grid1.cpp:484 | 228/1010 | R | low | yes, same file (0.871) | 31 | 322/319 insns, same calls; 71 masked diffs, slot order. 2026-12-07: retail forms the head source pointer before the `x & mask` test; written so, VC6 reshuffles the callee-saved registers (139-154), and the node fill's copy-back lever does not carry over (22 forms, [GRID1](GRID1.md#buildblocktexture)). |
| 70 | `0x00491d10` | FindPlacement @KrustyBike | src/krusty2/KrustyBike.cpp | 548/1296 | S | low | yes, same file (0.947) | 31 | 1264 vs 1296 B: the mode 2/3 normalise join and the case 0/4 call sit in different arms; 101 masked diffs. 2026-11-28: the raceMode test split into its own copy-and-return (retail's separate `lea ecx,[esi+0x10c]` block) 256; with a call per normalise arm 279; a call per arm alone 342 ([KRUSTYBIKE.md](KRUSTYBIKE.md#findplacement): 341). |
| 71 | `0x00486170` | GUIManager::CopyScreenToTexture | src/krusty2/GUIManager.cpp:537 | 284/896 | R | low, no emu case | yes, then the sample samples/ui/GuiScreenTexture.cpp (0.867); now the unit | 31 | 284/286 insns, frame 0xa4 vs 0xb0, zero-register placement. |
| 72 | `0x004cb330` | MeanTextureChannelDifference | src/krusty2/PCVideoCard.cpp:853 | 561/629 (2026-12-07; was 35/629) | R | low, emu 0/800 differ (`texture_channel_difference`, fpcw 0x27f and 0x7f) | yes (0.923) | 30 | 205/205 insns, equal size, same frame; only the set-up block's and the row latch's register colouring differ. The sums written as `total += (float)fabs((b * k) - (a * k))`, untyped lock results walked by typed pointers and `textureWidth` read in place (DISPLAY_SURFACE_HELPERS.md) ([PCVIDEOCARD](PCVIDEOCARD.md#meantexturechanneldifference)). |
| 73 | `0x004650e0` | FollowCamera::LoadCameraFile | src/krusty2/FollowCam.cpp:778 | 483/1014 | S | low | yes, same file (0.842) | 29 | Inline boundary: retail expands both side cross products (12 fmul, components in memory temporaries), the candidate expands one and calls for the other (19 calls against 18, 6 fmul); the frame is retail's 0x18c since the up vector is normalised in place (2026-12-07). docs/FOLLOW_CAMERA_LOAD_FILE.md: every inline spelling tried. |
| 74 | `0x0047d470` | DrawableGridNodeSharedTextures::BuildNodeTexture | src/krusty2/Grid1.cpp:402 | 783/783 exact (2026-12-07; was 313, scored against 786 bytes; the body is 783) | R | low, emu 0/1600 differ (`grid_build_node_texture`, fpcw 0x27f and 0x7f) | yes, same file | 0 | Solved: a newly locked tile goes through its own variable (`locked`, then `tile = locked`), which gives retail's 0x834 frame and keeps the run line pointer in ebx; `line` is formed before `rest`, and y is cleared before x (retail's store order). |
| 75 | `0x004cab00` | PCVideoCard::ProbePartialTextureUploads | src/krusty2/PCVideoCard.cpp:652 | 425/1129 (2026-11-28; was 423) | S | low, emu 0/600 differ (`pcvideocard_probe_partial_uploads`) | yes, same file (0.826) | 28 | 353/352 insns but 117 masked diffs: `this`/texture slots swapped, first texture cached in ebx, CreateTextureSurface success arm after the `ret` ([PCVIDEOCARD](PCVIDEOCARD.md#pcvideocardprobepartialtextureuploads)). |
| 76 | `0x004e5d00` | BuildStatusList | src/krusty2/RaceStatus.cpp | 519/519 exact (2026-11-28; was 168/519) | S | low, emu 0/1000 differ (`build_status_list`) | yes, same file | 0 | Solved: the local racer's node stores the literal 1 as its creation order and `index = 1` comes after that node is linked, just before the loops; VC6 then keeps the index in ebx and reuses it for the later constant 1s (docs/RACESTATUS.md). |
| 77 | `0x00478570` | UIMultiState::Draw | src/krusty2/gameui.cpp | 672/672 exact (2026-11-28; was 139/672) | R | low, actual-helper differential (`test_multi_state_draw.py`) | yes, src/krusty2/gameui.cpp | 0 | Solved: the text rectangle adds the frame width and the margin as two `+=` statements and adjusts the fields in CameraRect order (left, top, right, bottom); `dc` and `more` are function-scope locals as in UIListBox::Draw (docs/MULTI_STATE_DRAW.md). |
| 78 | `0x004ca5a0` | PCVideoCard::ProbeNonLocalTextureMemory | src/krusty2/PCVideoCard.cpp:473 | 66/490; index 66/486 (candidate 490) | R | low, no emu case | yes (0.932) | 25 | 146/148 insns; retail holds 480 in ebp ([PCVIDEOCARD](PCVIDEOCARD.md#pcvideocardprobenonlocaltexturememory)). |
| 79 | `0x00406ae0` | SelectRiderPose @Bike | src/krusty2/Bike.cpp | 2381/2396 (was 107/2436) | S | med, emu case bike_select_rider_pose (clean for in-table steer) | yes, Bike.obj (not scored) | 23 | Retail has an ebp frame and three inline-asm `fistp`, and repeats each clamp per branch (59 vs 68 jcc, 2 vs 5 calls, +0x65c stores 16 vs 20). Now rounds with the inline-asm helper `FloatToIntFistp` ([INLINE_ASM_FLOATTOINT](INLINE_ASM_FLOATTOINT.md)): 827/2396, aligned 405/607; linked 0.712 / 0.694. Since then 2381/2396, the repeated clamps included ([BIKE.md](BIKE.md#selectriderpose)). |
| 80 | `0x0041f1d0` | BikeRace::NextCameraTarget | src/krusty2/bikerace.cpp | 313/887 strict | S | low, emu 0/600 differ | yes, the unit (0.829) | 23 | Retail has three expanded copies of the 0x0041eb20 call path (4 calls vs 3) and keeps 0 in edx from the first instruction. |
| 81 | `0x004570a0` | Vegetation::GetCollisionObject | src/krusty2/EcoSystem.cpp | 103/386 | R | low | yes, same file (0.896) | 23 | 120/121 insns, same calls and stores; retail reloads the definition-table entry into edi after the object lookup, VC6 merges the two lookups in every spelling tried (13 more on 2026-12-07, docs/VEGETATION_COLLISION_OBJECT.md). |
| 82 | `0x004049d0` | BackgroundImage::GetDc | src/krusty2/BackgroundImage.cpp:393 | 115/678 | R | low, emu case background_get_dc agrees | yes, same file (0.943) | 23 | 222/219 insns; VC6 caches 0 in edi where retail stores immediates (docs/VC6_ZERO_REGISTER.md). |
| 83 | `0x004c7b40` | PCTextureMap::CopyRectTo | src/krusty2/PCTexMap.cpp:786 | 402/750 (2026-12-07; was 364 with volatile reads) | R | low, emu 0/1600 differ (`texture_copy_rect_to`, fpcw 0x27f and 0x7f); native 72,899 scenarios match | yes, then the sample samples/render/TextureRectCopy.cpp (0.887); now the unit | 21 | 199/232 insns aligned, 746 B, frame 0x10c as retail. A walking source pointer gives retail's 16-bit loop (destination WORD first, no volatile) and a `from - left` row pointer its 8-bit setup. Left: `top`/`bottom` registers swapped, and the 8-bit loop spills `left - to` where retail spills the row pointer ([TEXTURE_RECT_COPY.md](TEXTURE_RECT_COPY.md#source-form-and-access-order)). |
| 84 | `0x004e6f80` | RecorderWorkerThread | src/krusty2/recorder.cpp:28 | 2100/2148 | R | low | yes, same file (0.996) | 18 | 619/619 insns, 4 masked diffs around 0x4e719b (one load and one `lea` scheduled differently); case 2's suffix cross-jump. |
| 85 | `0x00446f40` | D3DIMSoultreeShadow::BuildShadowVertices | src/krusty2/D3DIMSoultreeShadow.cpp | 1524/1524 exact (2026-11-29; was 147/1524) | S | low, emu 0/800 differ (`d3dim_shadow_slot30`, fpcw 0x27f and 0x7f) | yes, same file | 0 | Solved: rounds with the inline-asm helper `FloatToIntFistp` ([INLINE_ASM_FLOATTOINT](INLINE_ASM_FLOATTOINT.md)); the outcode loop is indexed (`outcodes[n]`, `points[n]`) so VC6 sets its induction pointers up after the loop guard as retail, the corners and vertex components are read in place (`(unsigned short)corner[c]`, `mesh->vertices[idx].position.x`) where cached `i0..i2`/`src` locals reversed registers and spilled the mesh, and the fill loop is `k <= count - 3`. |
| 86 | `0x004b6710` | Overlay::RestoreRect | src/krusty2/overlay.cpp:274 | 105/365 | R | low, emu case overlay_restore_rect (clean) | yes, same file (0.838) | 13 | 132/133 insns; retail keeps `whole` and the byte count on the stack, the destination in ebp. |
| 87 | `0x00407440` | UpdateRiderPose @Bike | src/krusty2/Bike.cpp | 188/485 | R | low, emu case bike_update_rider_pose (clean) | yes, Bike.obj (not scored) | 12 | 133/135 insns; retail keeps a dead `cnt += 2` store that VC6 drops from the source, and swaps the idx/next/step/cnt registers. Reproducing the dead store would be compiler-only. |
| 88 | `0x00509aa0` | TerrainShadow::BuildShadowVertices | src/krusty2/TerrainShadow.cpp:327 | 1781/1788 (2026-12-02; was 296) | S | low, emu 0/800 differ (`terrain_shadow_slot30`, fpcw 0x27f and 0x7f) | yes, src/krusty2/TerrainShadow.cpp | 3 | Rounds with the inline-asm helper `FloatToIntFistp` ([INLINE_ASM_FLOATTOINT](INLINE_ASM_FLOATTOINT.md)). Takes the exact D3DIM twin's shape (indexed outcode loop, corners used in place, `k <= count - 3`) plus two forms read off retail. The vertex-buffer test wraps the cell body instead of `continue`, so an empty cell reaches retail's `vertexCount == 0x300` check. The test and the transform's count go through a `GridNodeDrawData* data` local while the vertex argument reads `cell->data->vertexBuffer`: retail compares `[eax + 0x134]` with edi in place, keeps data in eax for the count and reloads `[eax + 0x134]` in each arm. Read through one path (or with the local for the test only, test + vertices, or all three), VC6 keeps the pointer in ecx from the test, 10 bytes short. Left: retail pairs outcodes[c1] & outcodes[c2] and tests c0, the build pairs c0 & c1 and tests c2; no operand order, grouping, `vertexBase + c`, unsigned types, `!= 0` or i0..i2 locals (830-837 strict) moves it. 515/518 insns aligned, same size. |
| 89 | `0x004db8c0` | ProjectedShadow::RenderShadow | src/krusty2/ProjectedShadow.cpp:509 | 35/1204 | S | low | yes, same file (0.738) | 11 | Inline-asm `fistp` and ebp frame in retail (2 fistp, 6 direct calls vs 8). Now rounds with the inline-asm helper `FloatToIntFistp` ([INLINE_ASM_FLOATTOINT](INLINE_ASM_FLOATTOINT.md)): 159/1136, aligned 197/375; linked 0.814 / 0.447. |
| 90 | `0x0040c000` | ComputeSlideAngle @Bike | src/krusty2/Bike.cpp | 152/1075 | S | med, emu case bike_compute_slide_angle (24-bit clean) | yes, Bike.obj (not scored) | 9 | Retail has an ebp frame and one bare `fistp` (inline asm); 31 vs 34 conditional jumps, 2 vs 3 calls. Now rounds with the inline-asm helper `FloatToIntFistp` ([INLINE_ASM_FLOATTOINT](INLINE_ASM_FLOATTOINT.md)): 404/1075, aligned 253/292; linked 0.934 / 0.934. Now exact 1015/1015 (2026-11-29): a Bike* decay helper that decrements first, plus four head forms (see docs/INLINE_ASM_FLOATTOINT.md). |
| 91 | `0x004dc2b0` | ProjectedShadow::TintCasterVertices | src/krusty2/ProjectedShadow.cpp:681 | 101/403 | S | low | yes, same file (0.774) | 3 | Inline-asm `fistp` and ebp frame in retail; 143 vs 121 insns. Now rounds with the inline-asm helper `FloatToIntFistp` ([INLINE_ASM_FLOATTOINT](INLINE_ASM_FLOATTOINT.md)): 350/352, aligned 119/121; linked 1.000 / 0.983. |
| 92 | `0x0052a940` | SimulateFrame @Vehicle | src/krusty2/Vehicle.cpp | 3229/3254 | R | low | yes, same file (0.998) | 2 | 948/948 insns, equal size, 8 diffs: the lift tilt-axis arm sits after the Rotate(k) arm in retail, and prevSpeed loads before the wheel-count store. [VEHICLE.md](VEHICLE.md#simulateframe): 30 control-flow forms tried. |

The number after the linked source is the linked masked score from `linked_accuracy.py`.

## Top 15: next steps

Selection: the twelve highest expected values after leaving out the documented
dead ends (0x0046a920, 0x00440f30, 0x0044b200) and the block-layout case
0x00414370, plus three picked for other reasons: 0x00405190 for gameplay risk,
0x004e9030 and 0x004da7b0 because the remaining difference is one decision
each. None of these steps was tried in this pass; every one is a proposal to
test, and each must stay within the compiler-gaming rule (a form a person
would plausibly write, singled out by the bytes).

1. **0x00493660 KrustyBike::InterpolateNetworkState** (2349/8558; 2305 at triage).
   Confirmed: 2260/2260 instructions, frame and slots exact, same 53 calls and
   235 stores. The 44 masked diffs cluster in three places: `c` widened through
   its stack home, the `(len + 50)^2` store order, and fld/fmul operand order.
   Next: take the three clusters one at a time, starting with the operand
   order (swap the factors of the affected products to retail's load order).
   Each early fix re-aligns everything behind it, so the strict score should
   move in large steps. Strong inference that the statement order is already
   right, since stores agree one for one.
   Tried since (2305 -> 2349, aligned 2183 -> 2197, 76 differing): a local
   `VehicleSmoother* axis` with the frame time read first in the poseBlend
   smoothing, and the race clock read in each replay-mode arm instead of a
   `float clock` local. Still open, and register allocation or scheduling
   rather than statement order: the first size difference is the
   AllowWarping load (`cmp [g], ebp` for retail's `mov eax, [g] ... cmp eax,
   ebp`, 1 byte), then `to` widened through its stack home in the two
   byte-local lerps (6 bytes each). Dropping a `to` local gives retail's
   widening but moves the 1/0 constant registers (aligned 2090-2178).
   [KRUSTYBIKE.md](KRUSTYBIKE.md#interpolatenetworkstate) lists the forms
   measured.
   Round 7 (2026-12-07, 2349 -> 2351, aligned 2197 -> 2203, 70 differing):
   the wheel roll computes |v| through `KbMagnitude`, which sums the squares
   z*z + (x*x + y*y) as Vec3Normalize `0x005087b0` does; retail then loads y,
   x, z (inferred from the bytes; `z*z + (y*y + x*x)` is the same code,
   `y*y + (x*x + z*z)` 2201 and `x*x + (y*y + z*z)` 2202 aligned). Written
   inline instead of through a reference helper, all twelve shapes and the
   accumulated form lose 130 instructions (206 differing). Restating `to` at
   the top of one arm of each byte lerp (VC6_MATCHING's bool-in-bl lever,
   64 combinations) is inert in the latch arm and worse in the others
   (2111-2198 aligned). The `(len + 50)^2` store already precedes the
   AllowWarping test (KbWithinWarpBandOf); what is left there is where VC6
   schedules the compare. Emu `kb_net_interpolate` 0/400 differ.

2. **0x00492ad0 KrustyBike::SendStateDelta** (192/2315).
   Confirmed: frame 0x34 exact, 5 hunks. Retail's record-interval test is
   `jne deltas ; push 0 ; jmp end+1`; the candidate has `je end`. That is the
   shape of a full-packet send whose first argument push is shared with the
   common exit, so retail's source most likely reaches the full send by
   falling through from the interval test, not by the record arm's
   `goto sendFull` (provisional).
   Next: restructure the record arm so the delta block is the `else` of the
   interval test, and check the final call's argument order against retail's
   pushes. [KRUSTYBIKE.md](KRUSTYBIKE.md#sendstatedelta) records the forms
   tried; read it first.
   Tried since (no change, 192): a `full` flag from either interval test with
   the delta code as the `else`, or tested before the deltas (2339-2358 B).
   Every form either inverts the record test or makes the record copy the
   merged home instead of the end block; the cause is still open.
   2026-12-07, also leaving the home in the record branch: `&recordState` or
   `&netState` for `state` in the copies, the fits test as an inline helper,
   a label or an else, scope or return structure around the end block.
   Probes: VC6 keeps the end block at the end (retail's `jne deltas; jmp end`
   and `push 0; jmp end+1`) only when it has a real fall-through predecessor;
   one the optimizer removes (a goto to the next statement, dead code or
   stores, an else arm) does not keep it there.

3. **0x004e14a0 BaseQuarryEvent::PrepareGeometry**: done, strict exact
   (1760/1760; was 166/1756). The proposed game-pointer local was the fix:
   `TrackGame* game = g_TrackGame;` read only by the `testKey &&
   debugOverlay` guard, with `g_TrackGame->` everywhere else. That one
   change also gives retail's `mov edi, eax` placement after the first
   ControlInterface call. A local used for the page block too is inert
   (166). Its 1760 bytes include the last jump-table entry, which the
   1756-byte extent dropped; it now has a calibration case.
   quarry_prepare_geometry agrees (0 of 800).

4. **0x0040eca0 SimulateLookAhead** (1751/17585 in the unit, medium risk; 1763 before
   the named lean step of 2026-12-07, 1742 before the 2026-11-30 TerrainVec3 fold).
   2026-11-29: the loop-head zero subtractions at 0x0040f5fb are reproduced by
   `accR -= vR * drag` with a `float drag = 0.0f` local (1479 -> 1511), and
   `up` set up in the `!side` arm gives retail's call order up to the end
   site (1742). 2026-12-07: the lean's scaled acceleration as a named step gives
   retail's calls up to the end site and retail's count, 132 (1751, aligned
   3658; frame 0x954 against 0x93c). Next: the end site again (its forms
   were tried before the lean step), the start-up up.x/up.z loads
   (retail copies the Vec3(0, 0, 0) temporary by integer moves at
   0x0040edf1..0x0040ee42) and the 12-byte frame excess; BIKEAI.md lists the
   forms tried. Most of the byte gap is frame fallout, so recovery is still
   all-or-nothing.

5. **0x00417ed0 BikeRace::Create** (6758/6768; 2805/6756 before).
   Done (2026-12-04): the length helper names the three squares and the
   x + y partial sum (`float xy = xx + yy; float lengthSquared = xy + zz;`).
   With the squares on the x87 stack and the sum in one expression, VC6
   reassociates it as (y*y + z*z) + x*x (`fadd st(1); faddp st(2)`) or uses
   fxch; the named partial pins (x*x + y*y) + z*z, and VC6 then spills z*z,
   which is retail's `fstp [t]; faddp; fadd [t]` in angle's dead slot. The
   size difference (12 bytes) was the shift behind the ~3950 missing bytes.
   A shared `float length` local in the girl block keeps CreateRacers at
   13400 (the helper's three new locals moved it to 13394; docs/BIKERACE.md).
   The extent is 6768 with the 5-entry jump table at 0x0041992c (code 6745,
   3 bytes of padding); against the old 6756 the score is 6746.
   Left (10 bytes): the girlOffset.z copy store at +0x98d. Box offset
   spellings (operand order, member-wise, from named scalars, from
   girlOffset +/- a constant vector), statement orders around atan2, the 720
   declaration orders of the girl block's vectors and 0..12 prepended
   typedefs leave it unchanged or worse.
   The podium's lengths (EventManager 0x0045d480) have the same retail
   pattern with the components CSE'd into registers; there the helper
   shape with x*x held in a double is exact (EVENTMANAGER.md), and here
   it gives the same code as the float form.

6. **0x004db0d0 ProjectedShadow::ComputeBounds** (227/2020; 211 at triage).
   Done: `tools/frame_layout.py` plus an aligned slot map showed retail
   homes the eight spilled row products at 0x68..0x84 in computation order
   with a[0][0] never stored, the layout of a `float a[3][3]` at 0x64 over
   the block-scoped projection; the array puts all of them there (the
   earlier note that it stores a[0][0] was wrong). The mode-1 diagonal is one
   chained assignment (retail stores m[1][1] first). Emu 0/800 differ.
   Left (confirmed from the slot map): retail splits the three-float extent
   copy by field (x at 0xb4, y at 0xa8 inside the eye, z at 0x18 inside the
   second temporary) and gives `hi` (0x58) and the mode-3 eye (0xa4) their
   own slots; here the copy is one contiguous temporary, `hi` shares the
   sum temporary and the eye shares the centre copy, so the frame is 24
   bytes short. About 120 variants (scope of every named local, lo/hi and
   copy spellings, helper shapes, mode-1 forms) leave that allocation
   unchanged or change the instructions; [PROJECTEDSHADOW.md](PROJECTEDSHADOW.md#computebounds) lists them. Next:
   find what makes VC6 split a struct temporary by field (a probe outside
   this function), before more source forms here.

7. **0x004de590 BaseQuarryEvent::LoadEventObjects** (6140/7952 strict, was
   5876 and first 2044; every relocation resolved). Done 2026-12-04: the 2-instruction gap was
   two places. The free-memory computation reads `((PCRenderTarget*)
   renderContext)->` for each field, as KrustyUI's exact 0x00498cf0 does, so
   retail's `mov eax, esi` CSE copy appears. The sky test reads
   `environment->cubeFile` twice, not through a local, so retail's explicit
   `test eax, eax` appears. Also: the race estimate is called inside the
   `needed` sum, the margin minimum is scaled in the test (`* 1024`, retail's
   late `shl`), and the texture-context chain stores the model record first.
   Done 2026-12-07: the key-framed arm declares its racer iterator at its
   top. An address-taken local declared in the arm makes VC6 reload the
   entry table at the top of each pass and enter the loop with a jmp, as
   retail does, which also gives retail's spill homes and esi/edi there.
   Left, all register allocation: one register in the `needed` sum, the car
   arm's inner loop (full paths give retail's shape there but disturb the
   code after it) and registers after the animation loop. The loop forms
   tried are in docs/QUARRYSTUNTEVENT.md. Emu 0 of 1600 differ.
   Round 7 (2026-12-07): the `needed` sum is canonicalised (every spelling
   and split gives 6140); initialised estimate locals and the car arm's
   entry pointer at its top are inert, a table local is worse (5760).

8. **0x00463a30 FollowCamera::ProcessCameraInput** (4058/4058 exact,
   2026-12-04; was 927).
   Confirmed: the first divergence was the joystick test (0x2cd): retail tests
   a copy (`mov edx, [ecx+0xc]`) and reloads the pointer for the call
   (`mov edx, ecx; mov ecx, [edx+0xc]`), two more instructions at each of
   three sites. The build's eight extra instructions net came from two inline
   epilogues for the `return moved` inside the state-5 and orbit joystick
   blocks (retail jumps to the shared exit 0x004649fe) and the arms' own
   `return moved`, which also folded the final return to `xor al, al`.
   Inferred forms, each required (ablation): `float x, y` declared inside each
   joystick block (a wider scope lets VC6 reuse the tested register; inline
   wrappers, locals, casts and reassigned pointers all CSE); the arms fall
   through to one `return moved` and the nonzero-axis exits `goto done` (a
   `return` in the override arm folds to `xor al, al`); and `moved = false`
   restated at the top of the override arm. Without that second definition
   `moved` loses ebx to the 1.55 clamp constant and spills to two frame slots
   (198-250); placed after the first key query it gives 236, at the end of
   the arm 1345. This is a no-op assignment kept because the bytes require a
   second definition there; it is flagged in the status comment.

9. **0x00413200 KrustyBike::SimulateAIFrame** (4073/4112; 2044 at triage).
   Done: every frame slot now matches (the lean as the y of a zeroed Vec3
   copied into steer, a named ShockVec3 for the suspension scale, the placement
   vectors in the hit block, `ClampSubStepsOnCrash` in both non-crashed arms for
   the scalar order; inferred from the bytes, see the status comment). Swapping
   the operands inside the cross products is inert (256 + 64 variants).
   Left (6 instruction diffs, same size): the ground lean clamp keeps the value
   on the x87 stack where retail reloads it; the angular-velocity sum loads the
   cross's y/z before the scale; the rear lever's x row operand order. Next:
   the clamp (every if-chain/helper spelling tried is equal or worse).

10. **0x00425900 BoxCapsuleOverlap** (2450/4321).
    Confirmed: retail calls DotProduct (0x0040ae30) in the seventh
    normalisation; the candidate expands it there (26 calls against 27). Next:
    find what distinguishes the seventh site in the source (argument types, a
    temporary operand, or the inline budget running out by that point). The
    permuted frame, which accounts for most of the gap, may follow from it.
    Round 7 (2026-12-07): it is the budget. With one normalise helper at all
    seven sites, about ten never-taken statements' worth of extra budget gives
    retail's calls; a named result in the projection dot does it naturally
    (every retail instruction aligned, 2448 strict) but cannot go into the
    shared QueryDot (PointSegmentDistance loses its exact match). Next: an
    original-looking difference in this function's helpers or body of that size.

11. **0x00459ce0 EcoSystem::GenerateObjects** (524/3257, was 521 and 366).
    Done: `EcoTgaIsSet` returns 1 from inside each TGA format branch, so VC6
    branches in place on every format (72 conditional jumps, as retail) instead
    of materialising `!= 0` / `& 0x3e0` as 0/1; the placement loop tests
    `clusterCount != 1` first (retail lays out the cluster copy first). Emu
    0/1200 differ. 2026-12-07: a named `offset = spacing * 2.0f` in the mode-5
    third arm gives retail's x87 and its shared `fstp` tail (524, 3255 bytes);
    `while` and guarded do-while cluster loops are the same code as the `for`.
    Next: the scalar slot grouping and VC6 threading the `mode == 5/6` arms
    past the `if (mode)` test retail repeats (sequential ifs are inert).

12. **0x00514550 UpdateSuspensionProbe** (2566/4258, medium risk).
    Confirmed: 1215/1215 instructions, frame 0xc0 equal, 16 masked diffs: four
    call/constructor temporaries land in `rolled`'s slot, the owner branch
    loads its pointer late, and the lateral cross product loads in another
    order. Next: narrow the scope of `rolled` so its slot is free for the
    temporaries, as retail's sharing implies. Vehicle.cpp's PlaceWheels calls
    the Tire.cpp body directly, so a fix there is what the game links.

13. **0x00405190 Bike::ApplyCollisionEvent** (1758/2874; risk now low).
    Not a matching priority: the remaining difference is slot offsets. It was
    listed for gameplay risk (collision response, locals left uninitialised on
    purpose, not scored by `linked_accuracy`). Done since the triage:
    `tools/emu_cases/bike_apply_collision_event.py` runs every event kind with
    stubbed solvers that log the values behind each pointer argument; retail
    and the source build agree in 1200 of 1200 runs at three control words,
    and a planted 0.6f -> 0.61f change is caught.

14. **0x004e9030 ResourceManager::AddArchive** (120/804).
    Confirmed: 5 diffs, all from retail homing `archive` in the slot of the
    `new` temporary. `tools/emu_cases/resource_add_archive.py` agrees (800 of
    800 runs, 2026-11-29). The direct and indirect `new` assignments this
    step used to suggest are recorded in
    [RESOURCEMANAGER.md](RESOURCEMANAGER.md#addarchive) as unchanged; no
    untried natural form is known.

15. **0x004da7b0 ProjectedShadow::Init** (153/778 masked).
    Confirmed: 239/239 instructions, 4 masked diffs in the sprintf/QueryFlag
    set-up. Next: resolve the `SetRenderContext` symbol `match_one` reports,
    then reorder the two argument evaluations to retail's.

## Not worth another attempt under the current rules

- Zero/one-register over-caching (docs/VC6_ZERO_REGISTER.md): 0x00457480,
  0x005059d0, 0x004049d0. A fix would be a compiler-only form.
- Retail keeps dead code the optimiser removes from the source: 0x00407440
  (dead `cnt += 2`), 0x0047caa0 (unread fourth compare).
- Documented dead ends: 0x0044b200 (array slot sharing only under /GX-),
  0x0046a920 (unreferenced 0x80-byte local).

## Coverage gaps

Every linked nonexact body is now mentioned by a differential emulation case (2026-11-29; the last five are listed in the census above). 0x00448560, 0x004a2560 and 0x00478570 have no case but are exact in the linked build.

`match_one.py` could not link 0x004db8c0, 0x004dc2b0 and 0x00483d40 (unresolved
rounding helper; they now use `FloatToIntFistp`), nor 0x004da7b0 (one unresolved
symbol); their table scores are masked.
