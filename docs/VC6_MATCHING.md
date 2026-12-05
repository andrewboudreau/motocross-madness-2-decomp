# Current matching status

Target `mcm2.exe` SHA-256:
`31fde4cc686a5ee89ef9095b90235325b195596867ecacefe511263e1509b874`.
The 2026-10-21 native Windows VC6 SP3 gate passes its toolchain identity,
manual smoke and generated-probe checks. Calibration has 3,023 strict-exact
rows among 3,034 comparisons: 3,007 distinct source/address/extent cases.
It covers 165 source files, 162 with at least one strict case. The separate
physics matrix has 1,086 strict-exact targets among 1,162 comparisons.
All prior strict cases are retained in the current connection composition.
Every old matrix row retains its full extent and resolved matching-position
count. The previously corrected nonexact SetTransform retains its complete
1,684-byte source extent and 890 matching positions against 1,676 retail bytes.
Strict results are complete function checks with relocations resolved;
they do not establish complete translation units or a working game.

## Readability validation

The earlier private-input download failure is resolved. The current authentic
VC6 checks include the PC-layer readability declarations and bindings, shared
implementation connections, and the complete display-probe extractions.
Clang consistency checks are supplementary evidence, not the compiler oracle.
The [source-built game](GAME_BUILD.md) still fails at the real link, so startup,
menus and racing remain unverified.

The [terrain quality storage](TERRAIN_QUALITY_STORAGE.md) supplies two writable
ten-row tables with all 320 initial bytes checked against retail `.data`.
Original translation-unit ownership and hardware/software names remain
provisional. The existing Terrain selector and setter consume the actual
shared tables; the new provider adds no functions, relocations or initializer.

The isolated real link removes exactly two globals: **180 -> 178**, none
added. All 273 previous objects retain their complete 10,866 nondebug sections
and 46,268 relocations with no symbol mappings or filename exclusions.
The retained test passes 24 full strict checks and 5,130 native cases,
including eight independently modeled access faults. Literal and deliberately
mutated writable table values cover valid indices 0..9 and complete prepared
receiver state. Full Terrain lifetimes and the nonexact loader remain untested.

The [race detail connection](RACE_DETAIL_CONNECTION.md) joins both detail-key
calls to the existing `BikeRace::SetDetailLevel` provider. The complete retail
loader, constructor, primary RTTI offset and call instructions establish the
receiver and argument boundary. No class layout or provider body changes.

The next real link removes exactly one provisional method spelling:
**178 -> 177**, none added. All 274 objects preserve 10,868 nondebug sections
and 46,268 relocations under that one name, with no filename exclusions.
The prior Eco light object pin was independently reproduced before this
name transition. All six race-event partial fingerprints remain unchanged.

The retained race-detail test passes 35 strict checks and 4,520 native cases,
including 200 independently modeled write faults. Actual source detail and
model helpers execute with the real preset tables against independent state
and fault oracles. These are finite prepared-storage cases with masked nearest,
64-bit x87 settings, not full event handling or constructed race lifetimes.
The existing Eco light and race-event tests also pass at the actual source paths.

Evidence: `work/game-build/round64-terrain-link-proof.json`,
`round64-race-link-proof.json`, `round64-terrain-retained.log` and
`round64-race-retained.log`.

Calibration retains **3,023/3,034** strict rows (3,007 distinct source/address/
extent cases). Physics retains **1,086/1,162** strict comparisons. Every old
score, full extent and strict result remains unchanged after each slice.
Evidence: `work/game-build/connections-round64-terrain-preservation.json`
and `connections-round64-preservation.json`.
The game still does not link; startup, integrated menus and racing are unverified.

```powershell
python tools/vc6_gate.py --vc6-root work/vc6sp3-disc --out work/vc6-gate.json
python tools/run_physics_samples.py --compiler vc6 --vc6-root work/vc6sp3-disc --profile vc6_o2_mt --strict
python tools/build_game.py -j6
```

## Compiler profiles

The historical profile experiment below predates the current inventory and
strict binding improvements. Its calibration column includes relocation-masked
passes; use the current strict results above for acceptance. Alternative-profile
subsets are compiler-shape evidence, not validation of the current source tree.

| Profiles | Strict generated | Manual | Calibration |
|---|---:|---:|---:|
| `vc6_o2_mt` (default) | 39/39 | 19/19 | 2658/2658 |
| `vc6_o2_ml` | 39/39 | 19/19 | 52/52 (first 52 cases) |
| `vc6_o2_mt_g6` | 39/39 | 19/19 | 27/61 (first 61 cases) |
| `vc6_o2_ml_g6` | 39/39 | 19/19 | 25/52 (first 52 cases) |
| `vc6_o1_ml`, `vc6_o1_mt` | 31/39 | 13/19 | 8/17 (camera cases not rerun) |

Passing manual samples mask no bytes. Generated probes resolve both global-load
addresses. Summaries prefer strict results when available.

The default is `vc6_o2_mt`: `/O2` without `/G6` is the only tested family that
matched the historical calibration set, and no target in that experiment preferred `/G6`. The 34 `/G6`
misses (BaseObject Release, UIControl 61/62, FollowCamera 68/69/72, Camera
13/18/30–32, `~Camera`, PCCamera 13 and 21 [GameObject](GAMEOBJECT.md) functions) differ only in
instruction selection and scheduling; explicit `/G5` behaves like VC6's default. `/ML` and
`/MT` emit identical code for every tested target; `/MT` follows the
[runtime identity](VC6_CRT_ATLAS.md). This is the best-supported working
hypothesis, not proof of original per-file flags; test others with `--profile`.
The physics samples (`tools/run_physics_samples.py`) independently show the
same split: 139/194 targets match without `/G6` versus 76/194 with it, and none
match only under `/G6`.

### Per-unit optimisation flags

No per-unit `/Oa`, `/Ow` or `/Op` is supported (2026-11-11). `/Oa` or `/Ow` cut
the aligned instruction diffs of three near misses, but every flag set that helps
breaks exact functions of the same unit. `tools/unit_flag_matrix.py` scores every
calibration, targets.json and bindings-only function of a source under each flag
set. Cells give normalised instruction diffs and strict bytes for the near miss,
and exact functions kept for the canonical unit:

| Unit (exact under `vc6_o2_mt`) | Near miss | base | `/Oa` | `/Ow` | `/Op` |
|---|---|---|---|---|---|
| GR_BitString.cpp (9) | `0x00423b70` | 41/387, 9/9 | 10/204, 5/9 | 10/204, 5/9 | 41/387, 9/9 |
| FileStream.cpp (13) | Seek `0x00461340` | 57/343, 13/13 | 15/265, 8/13 | 57/343, 11/13 | 57/343, 13/13 |
| wrecker.cpp (31) | `0x005329e0` | 1/1200, 31/31 | 37/95, 17/31 | 1/1200, 22/31 | 94/55, 18/31 |

The mirror shift `0x004239c0` goes from 21 to 85 diffs under `/Oa` or `/Ow`.
Wrecker's lead gain (189 -> 161) is in the unmasked frame-displacement count of
`tools/rank_near_misses.py`; normalised, the function goes from 1 diff to 37.
Combining `/Oa` or `/Ow` with `/QIfist`, `/Op`, `/Ob1`, `/Ob2`, `/Ox`, `/G6` or `/Gy`,
or replacing `/O2` with `/Ox`, kept no unit whole. `/Oa /Ow` always scored as `/Ow`.

The retail bytes rule out the alias flags directly. `0x00423c45` reloads
`g_WordHighBitMasks[count]` after the store through `dst` at `0x00423c43`.
`/Oa` and `/Ow` both drop that reload. Seek reloads the handle at `[esi + 0x14]`
(`0x00461448`) after the call at `0x00461436`, which `/Oa` keeps in a register.
These are confirmed instruction facts; that they rule out the flag is a strong
inference, since VC6 does not rematerialise a load it may keep. The other
differences are register allocation, so they are source-shape work.

Whole-tree checks, with the flag appended to `vc6_o2_mt` (temporary profiles for
the two runners):

| Flag | calibration exact pairs | physics strict | units losing an exact function | functions gaining exact |
|---|---:|---:|---:|---:|
| none | 3000/3009 | 1084/1152 | - | - |
| `/Oa` | 2137 | 798 | 159 of 226 | 0 |
| `/Ow` | 2433 | 883 | 143 of 226 | 0 |
| `/Op` | 2539 | 738 | 136 of 226 | 0 |

The near-miss scan (`MCM2_EXTRA_FLAGS` of `rank_near_misses.py`, 192 rows) closed
no row. `/Oa`: 8 better, 144 worse; `/Ow`: 3 better, 115 worse; `/Op`: 6 better,
116 worse. The gains do not cluster by address. Each improved row has worse rows
or lost exact functions in its own range. Terrain and MorphBastardModifier counts
below are the scan's unmasked diffs; the others are normalised:

- `/Oa`: 0x00423b70 (0x004239c0 worse), Seek (0x00460db0, 0x00461640 and 0x004618e0 worse).
- `/Oa`: Terrain QueryGround 0x00507c10, 1340 -> 946 at 3544 bytes against retail's 2963
  (0x005059d0 15 -> 180, 0x00508bc0 18 -> 379).
- `/Oa`: SoultreeMatrix 0x004fb8c0 28 -> 18, inside soultree.cpp, which loses 23 of 65.
- `/Oa` and `/Ow`: the four-pose blend 0x004a9050 254 -> 237, in Motnctrl.cpp's range,
  which loses 21 (`/Oa`) and 12 (`/Ow`) of 42.
- `/Ow`: ProjectedShadow 0x004dc2b0 79 -> 57 (0x004dbd30 256 -> 393; ProjectedShadow.cpp loses one).
- `/Op`: MorphBastardModifier 0x004a3c80 946 -> 776 (0x004a33b0 76 -> 440).

Only units with no flag-sensitive exact function stay open (67 for `/Oa`), and
nothing there favours a flag. Ruling a flag out assumes each exact function's
source is the original shape. That is strong, not proof.

Other single flags on top of `vc6_o2_mt` closed no near miss either. Over
about 57 rows with gaps up to 15 bytes (2026-11-11): `/Z7` dropped or replaced
by `/Zi`/`/Zd`, `/J`, `/Zp1`-`/Zp16`, `/Gy`, `/GF`, `/Gf`, `/Oy-`, `/Op`, `/Oa`,
`/Ow`, `/GB`, `/G4`-`/G6`, `/Gs`, `/GZ`, `/Za`, `/Ob1`, `/Ob2`, `/Oi-`, `/QIfist`,
`/Ge`, `/Ox`, `/Ot`, `/Os`, `/MD`, `/ML`, `/GX-`, `/GR-`, `/Gi`, `/Gm`, `/Gd`,
`/O1`, `/Og-`. A few rows gained a few bytes (ResourceManager `0x004e9030`
`/Oa`, EcoSystem `0x00457480` `/Ow`, Terrain `0x005059d0` `/G6`, GR_BitString
`0x00423b70` `/Ge`), but none closed and nothing else supports those flags for
their units. A later scan (s21, `MCM2_EXTRA_FLAGS`) left EcoSystem `0x00456890`
and `0x00457ed0`, Griddraw `0x0047e600`, CacheTexture `0x005102d0`,
ResourceManager `0x004e9030`, TextService `0x0050ba00` and the FollowCamera
constructor `0x00462ee0` (then all near misses) unchanged with `/G3`, `/G4`,
`/G5`, `/Ox` or `/Ob2`, unchanged or worse with `/Oy-`, `/Op`, `/QIfist`, `/Oa` or
`/Ow`, and worse with `/G6` (`0x00456890` 356 -> 260). In Git Bash set
`MSYS_NO_PATHCONV=1`, or the `/` flags are rewritten into paths and silently
ignored.

```bash
export MSYS_NO_PATHCONV=1   # Git Bash: keep / flags
python tools/unit_flag_matrix.py src/reconstructed/FileStream.cpp --flags "/Oa" --flags "/Ow"
python tools/unit_flag_matrix.py --all --json work/unit-flags.json
MCM2_EXTRA_FLAGS=/Oa python tools/rank_near_misses.py --json work/rank-oa.json --work work/rank-oa
```

## BaseObject

Canonical source is `src/reconstructed/BaseObject.cpp` and `.h`. All six bodies
match under `vc6_o2_ml`, with zero ignored bytes:

| Body | Retail VA | Bytes | Relocations |
|---|---|---:|---|
| Constructor | `0x00405120` | 16 | Vptr to `0x005507c0` |
| Scalar deleting destructor | `0x00405130` | 30 | Calls `0x00405150`, `0x004a30c0` |
| Destructor core | `0x00405150` | 7 | Vptr to `0x005507c0` |
| AddRef | `0x00405160` | 8 | None |
| Release | `0x00405170` | 32 | None; profile without `/G6` |
| GetRefCount | `0x00401940` | 4 | None |

RTTI confirms the class and primary table at object offset zero. The 32-bit field
at +4 begins at 1. A constructor-body assignment preserves vptr-before-field
store order. Release saves the decremented result across virtual deletion and
returns zero for an already-zero count. Semantic names, signedness and original
translation-unit ownership remain provisional.

`src/reconstructed/BaseObject.bindings.json` records destinations supported by
RTTI, decoded vptr writes and deleting-wrapper evidence. `0x004a30c0` includes
[application allocation accounting](ALLOCATION.md). Wrong bindings fail comparison.

The exception is a binding that sends a `__real@` constant or a `??_C@` string
literal to the wrong address. An instruction's bytes do not include the value it
loads, so if the binding points at retail's own literal, the comparison passes
even when the source literal is wrong.
`python tools/check_literal_bindings.py --exe "$MCM2_EXE"` decodes every such key
in the tracked `*.bindings.json` files. It checks that the retail bytes at the
bound address hold the named float or double, or a NUL-terminated string with the
key's length and leading bytes. `__FILE__` keys are skipped, because they name the
build machine's path and are bound to retail's own `D:\aardvark\...` string.

## Validated slices

The seven emitted fixed-size `BlockAllocator` bodies are now exact under the
default profile, including the five-byte destructor tail jump and the two
fully resolved `BlockAllocator.cpp` debug-allocation calls. See
[allocation evidence](ALLOCATION.md#fixed-size-block-allocator).

All 17 calibration targets match the default profile, including
[FollowCamera](FOLLOW_CAMERA.md) slots 68 (`0x00466d50`, x87 distance/clamp,
every relocation resolved), 69 (`0x00466a80`, source shape) and 71
(`0x00466e50`, 192-byte extent including its jump table). Every FollowCamera
slot 63–72 now has an exact candidate. Fifteen Camera/PCCamera bodies, including their destructors and the PCCamera
constructor,
(`src/reconstructed/Camera.cpp`, `PCCamera.cpp`) also match strictly with every
call bound;
see [FollowCamera](FOLLOW_CAMERA.md#camera-and-pccamera).

Every function of `Lzw.cpp` (11 bodies, `0x004a01d0..0x004a05da`) matches
strictly; see [LZW](LZW.md).

`Parameterblocks.cpp` matches strictly in 26 of its 27 functions; see
[PARAMETERBLOCKS](PARAMETERBLOCKS.md).

`Parser.cpp` matches strictly in 13 of its 14 functions; see [PARSER](PARSER.md).

Track.cpp (tokenizer, node/segment walks, lap-time formatting): see [Track](TRACK.md).

TrackRecord.cpp (the high-score table): see [TrackRecord](TRACKRECORD.md).

TrackOverlay.cpp (the in-race overlays) matches strictly in 79 functions;
see [TrackOverlay](TRACKOVERLAY.md).

PCAudio.cpp matches strictly in 65 functions (PCSoundInterface, Sound and
their helpers); see [PCAudio](PCAUDIO.md).

RaceStatus.cpp (the per-racer status list): see [RaceStatus](RACESTATUS.md).

VCR.cpp and VCRfile.cpp (the replay recorder and its file) match strictly
in all 36 functions; see [VCR](VCR.md).

Gridbase.cpp (2 functions) and Griddraw.cpp (51 functions: the terrain grid
nodes, their walks and the file's initializers) match strictly; see
[GRIDDRAW](GRIDDRAW.md).

BackgroundImage.cpp matches strictly in 13 functions; see
[BackgroundImage](BACKGROUNDIMAGE.md).

wrecker.cpp (the Wrecker crash simulation) matches strictly in 26 functions;
see [WRECKER](WRECKER.md).

Net.cpp (DirectPlay sessions, players and messages) matches strictly in 81
functions; see [NET](NET.md).

SceneManager.cpp (Scene, its section readers and the track scene-file
helpers) matches strictly in 42 functions; see [SCENEMANAGER](SCENEMANAGER.md).

racesnd.cpp (RaceSound, the engine, crowd and position sounds) matches
strictly in 26 functions; see [RACESOUND](RACESOUND.md).

bmpfile.cpp (4), Palette8.cpp (4), FontTexture.cpp (17) and
FontTextureManager.cpp (7) match strictly; see [FONTS AND BITMAPS](FONTTEXTURE.md).

LightEmitter.cpp (26), Quantize.cpp (8) and MSZoneInterface.cpp (16) match
strictly; see [LIGHTS, QUANTIZE AND ZONE](LIGHTEMITTER.md).

dirlist.cpp (the drive list, DirectoryList and CombinedDirectoryList)
matches strictly in 25 functions; see [DIRLIST](DIRLIST.md).

ResourceManager.cpp (ResourceItem and the resource manager) matches
strictly in 19 functions; see [RESOURCEMANAGER](RESOURCEMANAGER.md).

GUIManager.cpp (GUIManager, GUIUser, GUIInputDevice, ToolTip, GUICursor,
UIDlgContainer and HiResMeter) matches strictly in 96 functions; see
[GUIMANAGER](GUIMANAGER.md).

TypeRegistry.cpp (the type-name registry krusty2's CollisionObject uses)
matches strictly in all 14 functions (`src/reconstructed/TypeRegistry.cpp`).

recorder.cpp (VCRInterface, the threaded replay recorder) matches strictly
in 12 functions; see [RECORDER](RECORDER.md).

TextService.cpp (the bitmap-font text renderer Overlay uses) matches
strictly in 6 functions; see [TEXTSERVICE](TEXTSERVICE.md).

PCVideoCard.cpp (22) and VideoCard.cpp (6), the DirectDraw display
object, match strictly; see [PCVIDEOCARD](PCVIDEOCARD.md).

ObjectPicker.cpp (the camera pick ray) matches strictly in all 14 functions;
see [OBJECTPICKER](OBJECTPICKER.md).

AgeManager.cpp, ArcadeObject.cpp and Arrow.cpp, the first three units of
the image, match strictly in all 24 functions; see
[ARCADEOBJECT](ARCADEOBJECT.md).

cursor.cpp (GameCursor) matches strictly in 7 functions; see
[GAMECURSOR](GAMECURSOR.md).

NetThread.cpp (the DirectPlay receive thread) matches strictly in 3
functions; see [NETTHREAD](NETTHREAD.md).

AuralScape.cpp (SoundGroup, SoundInterface, the sound emitters and the
listener scheduler) matches strictly in 71 functions; see
[AURALSCAPE](AURALSCAPE.md).

cube.cpp (16) and cubedraw.cpp (22, DrawableCube) match strictly; see
[CUBE](CUBE.md).

D3DIMSoultreeModifier.cpp (7) and DebugOverlay.cpp (12) match strictly; see
[DEBUGOVERLAY](DEBUGOVERLAY.md).

CarProcedural.cpp (15) and Grid1.cpp (9) match strictly; see
[CARPROCEDURAL](CARPROCEDURAL.md).

SoultreeMaterial.cpp matches strictly in 10 functions; see
[SOULTREEMATERIAL](SOULTREEMATERIAL.md).

overlay.cpp (10) and the remaining Camera.cpp functions (11) match
strictly; see [OVERLAY](OVERLAY.md).

InGameProcs.cpp (6) and NetProcs.cpp (10), the dialog procedures, match
strictly; see [DIALOGPROCS](DIALOGPROCS.md).

OptionProcs.cpp (the option pages) matches strictly in 34 functions; see
[DIALOGPROCS](DIALOGPROCS.md).

MorphBastardModifier.cpp (the rider morph) matches strictly in 15
functions; see [MORPHBASTARDMODIFIER](MORPHBASTARDMODIFIER.md).

SelectGamePicProcs.cpp (the multiplayer lobby dialogs) matches strictly
in 51 functions; see [SELECTGAMEPICPROCS](SELECTGAMEPICPROCS.md).

ProCircuit.cpp (17) and ProCircuitProcs.cpp (33), the pro circuit career
and its dialogs, match strictly; see [PROCIRCUIT](PROCIRCUIT.md).

The unnamed gearbox unit before ProCircuit.cpp (GearRatios.cpp, 4 functions
and 8 `$E`) and Point2D's inline methods (5) match strictly; see
[PROCIRCUIT](PROCIRCUIT.md).

dlgprocs.cpp (the front-end dialogs) matches strictly in 89 functions;
see [DIALOGPROCS](DIALOGPROCS.md).

A coverage round-out adds PCRenderTarget.cpp (+12), gameobj.cpp (+14,
including GameObjectIterator and the int-returning unlink 0x4691f0),
Pixtrans.cpp's seven downsamplers and keyed 24-bit converter (+8), PCAudio.cpp's two deleting destructors,
the BikeCamera/VehicleCamera/KrustyBikeCamera init chain (+3) and
BikeCamera.cpp's vector set (+8); see [RENDER_TARGET](RENDER_TARGET.md)
and [GAMEOBJECT](GAMEOBJECT.md). In krusty2, Bike.cpp, CollisionObject.cpp,
VisibilityQuadTree.cpp, SoultreeQuadTreeRenderer.cpp and the promoted
SteeringControl.cpp gain 59 strict physics targets.

EcoSystem.cpp (EcoSystem, Vegetation and the vegetation definitions)
matches strictly in 37 functions, including the .esb reader and writer and
slot 12's classification pass; see [ECOSYSTEM](ECOSYSTEM.md).

The CarProcedural..CollisionCharacter gap holds two units without RTTI or
`__FILE__`: CDAudio (9, TrackGame+0x3340's MCI player) and ClipRectangle
(10, the shadow clipper with its static instance and `$E` set) both match
strictly; see [CDAUDIO_CLIPRECT](CDAUDIO_CLIPRECT.md).

Three more units without RTTI or `__FILE__` match strictly:
- the crash reporter (8 of 8; [EXCEPTIONHANDLER](EXCEPTIONHANDLER.md));
- the TrackGame+0x33fc control layout (19; [DEVICESETUP](DEVICESETUP.md)),
  with its GetDXVersion probe (the DirectX SDK sample;
  [PUBLISHED_SOURCES](PUBLISHED_SOURCES.md));
- WinMain with the main window and its window procedure (5; [MAIN](MAIN.md)).

PickDevice.cpp, the display and controller choosers (8, including the two
builders; [PICKDEVICE](PICKDEVICE.md)), and the serial address helpers
between Net.cpp and NetProcs.cpp (5, src/reconstructed/SerialAddress.cpp; owner
unknown) match strictly. In physics targets KrustyBike gains slot 10 and the
message 1 builder, and TerrainShadow its slot 14 ([PHYSICS_VALIDATION](PHYSICS_VALIDATION.md)).

From the unattributed-code map ([UNATTRIBUTED](UNATTRIBUTED.md)):
NationalRace.cpp (8, `__FILE__` 0x56e338 and RTTI NationalRace :
BaseQuarryEvent), Rectangle2D (5) and SkyCube (5) match strictly; the last
two are named from RTTI, their file names are unattested. Further units from
that map: TransparencyMod (4), GhostMod1 (6), Fog/FogOff/FogOn (14),
MediaControl (15), GridNode (3), MatrixUtil's vector set with the reflect,
line/plane and MatrixInverse helpers (11; [MATRIX_UTIL](MATRIX_UTIL.md)), the
allocation-accounting unit (22, in samples: no RTTI or `__FILE__`), file
stream helpers (10, samples; [FILESTREAM](FILESTREAM.md)), KrustyVCR (6,
[KRUSTYVCR](KRUSTYVCR.md)), VehicleCamera (+12) and KrustyBikeCamera's
vector set (8). In physics targets: GraphicsTest (17), ObjectPlacement's
set (8), Motnctrl.cpp promoted to src/krusty2/motion (40), FastMath (3),
KrustyBike (+11, and its 56 exact targets now bound strictly) and Tire (+13).

krustyui.cpp (KrustyUI) matches strictly in 43 functions, including the
3114-byte garage scene and the 2432-byte open-menu routine; see
[KRUSTYUI](KRUSTYUI.md).

QuarryStuntEvent.cpp (BaseQuarryEvent) matches strictly in 25 functions;
see [QUARRYSTUNTEVENT](QUARRYSTUNTEVENT.md).

gameui.cpp (the UI controls) matches strictly in 312 functions, 305 of
them registered; see [GAMEUI](GAMEUI.md).

bikerace.cpp (BikeRace) matches strictly in 41 functions; see
[BIKERACE](BIKERACE.md).

vfwdeco.cpp is one function, the video decoder destructor, and it matches
strictly; see [VFWDECO](VFWDECO.md).

uiinfo.cpp (TrackGameMode) matches strictly in 35 functions; see
[UIINFO](UIINFO.md).

Texmap.cpp is fully matched (13 functions); see [TEXMAP](TEXMAP.md).

BoundingBoxTreeBuild.cpp (27) and GR_BitString (8) match strictly; see
[BOUNDINGBOXTREE](BOUNDINGBOXTREE.md).

D3DIMSoulTree.CPP (D3DIMSoultreeObject) matches strictly in 43 functions;
see [D3DIMSOULTREE](D3DIMSOULTREE.md).

FollowCam.cpp gains 14 more strict functions (slots 23, 38 and 49, three
helpers including the 0x463140 initializer, and its eight `$E`); see
[FollowCamera](FOLLOW_CAMERA.md). EventManager.cpp's own vector set
(`0x0045fe40..0x0045ff7b`) adds eight `$E`; see
[EVENTMANAGER](EVENTMANAGER.md).

Krusty3DObjects.cpp (RunwayLights, VisualCue and the number/bonus object
managers) matches strictly in 36 functions; see
[KRUSTY3DOBJECTS](KRUSTY3DOBJECTS.md).

TrackOverlay.cpp gains 11 more strict functions (the StatsOverlay panels,
the chat input and its history, and the radar gate line 0x51cb20) and TrackRecord.cpp gains the
TrackRecordDlg procedure; see [TrackOverlay](TRACKOVERLAY.md).

SceneManager.cpp (+9, the section readers and scene loader), Griddraw.cpp
(+1), PCTexMap.cpp (+2, including the DirectDraw error reporter) and
Tgafile.cpp (+1) gain strict functions; see [SceneManager](SCENEMANAGER.md).

The legacy function manifest and queue consume clang reports, not the VC6 profile
matrix. Use actual VC6 reports for current matching status; queue validation
labels do not yet reflect these results.

## Next matching campaign

For the state at the last pause (gates, ranked shift-recoverable targets and
hazards), start with [HANDOFF.md](HANDOFF.md).

The next set should improve both the number of exact bodies and the reliability
of the progress view. The targets below are a shortlist, not assignments: open
pull requests may already contain newer candidates than the checked-out branch.
Use the following order only after the coordination check; do not start with the
largest unreconstructed UI or event routines merely because their VAs are
already known.

### 0. Exclude work already in flight

Fetch the target branch and inspect every open pull request before selecting a
VA. Do not rely only on PR titles: review changed paths and search each diff for
the candidate VA, class, slot and symbol. Also check overlapping shared headers,
bindings and calibration-list edits, since two PRs can conflict even when they
match different functions.

```bash
git fetch --all --prune
gh pr list --state open --limit 100 \
  --json number,title,headRefName,baseRefName,url
gh pr diff <number> --name-only
gh pr diff <number> | rg -i '0x004c16f0|PCGame|UnknownVirtualSlot'
```

Record the reviewed PR numbers and claimed VAs in the work notes. If the GitHub
remote or credentials are unavailable, do not interpret an empty local branch
list as evidence that no work is in flight; restore access or coordinate with a
maintainer before taking a target. Rebase the shortlist on the fetched target
branch, then choose the highest-ranked unclaimed slice. Repeat this check before
starting another slice, not merely once per long-running branch.

**Exit criterion:** the selected target and the shared files it needs do not
overlap any open PR, or the PR authors have explicitly agreed how the work will
be divided.

### 1. Make VC6 results visible in the inventory

Extend the manifest/queue pipeline to ingest strict results from the canonical
VC6 calibration run. The current `make status` result of zero validated targets
contradicts the 480/480 matrix because it only reads the legacy clang reports.
The importer must key records by target VA, extent, candidate symbol and source,
retain relocation/binding status, and avoid counting aliases or repeated profile
runs as new retail functions. Add regression fixtures before changing the status
totals.

**Exit criterion:** regenerating the manifest, dossiers and queue reports the
same strict targets as the default-profile calibration, while the existing
clang-only data remains distinguishable rather than being promoted to VC6
evidence.

### 2. Close the smallest, best-constrained unclaimed near misses

[NEAR_MISS_INDEX.md](NEAR_MISS_INDEX.md) lists every near miss with its score
and whether it differs only in frame slots (class a), in slots and code (b)
or in code alone (c).

Use one candidate per commit and run the full calibration after any shared-header
change, because seemingly harmless declarations have already changed VC6 register
allocation in other translation units.

Subject to the open-PR check, prefer:

1. `PCGame` profile loader `0x004c16f0`: exact in `PCGame.cpp`. The copy
   loop's SIB base/index order follows the index expression: a count-down
   loop with a `count - remaining` index puts the induction register first;
   ascending `i`, pointer walks, `i[table]` and byte offsets do not.
2. `ControlInterface` update `0x0043cf00`: exact in `ControlInterface.cpp`.
   Retail reuses the null keyboard pointer as the zero modifier state, which
   only an int local that holds the pointer, is tested, and then receives
   the field reproduces; every zero-constant spelling emits `xor eax, eax`.
3. Event progress callback `0x0045cb20`: exact in `EventManager.cpp` since the
   Game pointer is re-read at each use (a KrustyUI local swapped the two
   registers of the final add; no flag or `+=` spelling moved it).

For each body, first confirm its VA/extent and direct bindings against the current
retail image, keep experiments in the existing `samples/` near-miss file, and
promote only a readable strict match into `src/reconstructed/`.

**Exit criterion:** every promoted body has equal candidate/retail extents, zero
ignored bytes, and all external relocations resolved under `vc6_o2_mt`; nearby
calibration cases still pass.

### 3. Take bounded helpers before large orchestrators

After the quick wins, close EcoSystem's record helper `0x00456890` (356/369:
its thirteen-byte scheduling block is invariant under every data-flow-equivalent
spelling and every helper boundary tried, and `/G6` scores lower, so it needs
new evidence rather than another spelling), a reconstructed near miss in
`src/reconstructed/EcoSystem.cpp` (see [ECOSYSTEM](ECOSYSTEM.md)).
`0x00456a10` is exact: its remaining differences were the colour and ambient
locals (six scalars, not two `Vector3`s, interleave with the other slots),
the planar length as `x*x` then `+= z*z`, the x coordinate through a float
local and the sums as `z + (x + y)`. In parallel
conceptually—but as separate commits—trace Terrain construction/acquisition sites
before attempting its cleanup, so member types and lifetime order are supported
independently.

Then revisit the `ViewMatrix` helper at `0x004a14f0`: its math and complete extent
are known, but store scheduling and floating-point term order remain open. Keep it
in `samples/` until the full 744 bytes match; do not inline already-established
retail helper calls to force a local resemblance.

**Exit criterion:** each helper is either promoted with a strict VC6 result or
left as a documented near miss with the exact differing instruction ranges and
an evidence-preserving next experiment.

### 4. Expand one subsystem at a time

PCTextureMap slot 9 is exact; slot 6 differs only in its callee-saved
register assignment. Functions that call Vector3 helpers out of line are
limited by VC6's per-function inline budget, not by flags; see
[VC6_INLINE_BUDGET](VC6_INLINE_BUDGET.md) before attempting them. A missing
or extra `xor reg, reg` zero register follows the number of zero stores; see
[VC6_ZERO_REGISTER](VC6_ZERO_REGISTER.md). Callee-saved pushes ahead of an
early guard follow the number of exits; see [VC6_SHRINK_WRAP](VC6_SHRINK_WRAP.md).
Retail shapes looked up in exact functions (zero compares, loop bottoms,
`sub esp` placement, by-value push order, x87 operand forms) are in
[VC6_PATTERN_CORPUS](VC6_PATTERN_CORPUS.md). Defer
large routines until their callees, member layouts and smaller
surrounding methods are represented. This keeps a
failed large match from conflating ABI, register allocation, control flow and
unknown type errors.

At the end of every slice, regenerate analysis artifacts, run the static/native
tests and the authoritative gate, then update this section with exact counts and
remaining uncertainty. Generated `analysis/` and `work/` reports stay untracked.

## Source-shape levers

Shapes that closed near misses, by the symptom they fixed. Each reproduced
retail's bytes in the function named; that the original source was written
that way is inferred from the bytes, not confirmed. The linked unit docs and
status comments hold the details and the forms that did not work; the general
rules are in [VC6_FRAME_LAYOUT](VC6_FRAME_LAYOUT.md) (slots),
[VC6_OPERAND_ORDER](VC6_OPERAND_ORDER.md) (operand order, register rotation,
definition counts), [VC6_PATTERN_CORPUS](VC6_PATTERN_CORPUS.md) (x87 forms),
[VC6_ZERO_REGISTER](VC6_ZERO_REGISTER.md) and [VC6_SHRINK_WRAP](VC6_SHRINK_WRAP.md).
Current near misses are listed in [NEAR_MISS_INDEX](NEAR_MISS_INDEX.md).

Before changing the source:
- Check which variable retail's instruction addresses before adding the uses
  `tools/frame_layout.py` proposes. In Game::CreateObjects `0x00467b70` the
  proposed use-count change was `type` read where the candidate read `size`
  ([GAME](GAME.md)).
- Measure inside the canonical unit, not only with the headers
  ([NEAR_MISS_INDEX](NEAR_MISS_INDEX.md#measuring-inside-the-canonical-unit)).
- Extra flags and dead initialised locals closed no row in broad scans
  ([per-unit optimisation flags](#per-unit-optimisation-flags),
  [VC6_OPERAND_ORDER](VC6_OPERAND_ORDER.md) 2.4).
- Look for hand-asm markers (`fld`/`fistp` rounding, `cmp reg, 0`) before
  fighting the compiler ([INLINE_ASM](INLINE_ASM.md)), and for code that
  follows a published listing; its shape can decide register allocation
  ([PUBLISHED_SOURCES](PUBLISHED_SOURCES.md)).
- Find a sibling that does the same job and copy its order. DropTextOverlay::Setup
  `0x0051af00` clears its LOGFONT in StatsOverlay::LoadPanel's field order
  ([TRACKOVERLAY](TRACKOVERLAY.md)).

Frame slots:
- Class (a) slot differences were homes in dead argument slots, which VC6
  hands out in the order of the arguments' first use in the source (Cube
  `0x0043d230`, GUIManager::SetUp `0x004853b0`, SphereInFrustum `0x0052fbb0`;
  VC6_FRAME_LAYOUT fact 9).
- A slot order the scan calls "differs" can come from a reference VC6
  duplicates into branches: the LOGFONT face-name address written in both
  branches raises its uses per byte (TrackOverlay loader `0x005194b0`,
  [TRACKOVERLAY](TRACKOVERLAY.md)).
- Two named vectors with disjoint lives in one retail slot, and the
  temporaries apart: one reused variable (SoultreeObject::SetAxesIn
  `0x004fc050`, [SOULTREE_TRANSFORMS](SOULTREE_TRANSFORMS.md)). A named local
  that VC6 packs into a dead argument slot while retail has it in a frame slot
  is the same sign (BikeAI `0x0040e510`, [BIKEAI](BIKEAI.md)).
- Three float scalars with disjoint lives in one retail slot: one scratch
  float reused for the normal's scale, the discriminant and its root
  (RadarOverlay::IntersectLineCircle `0x0051c4f0`, [TRACKOVERLAY](TRACKOVERLAY.md)).
- A frame larger than the candidate's with 2D points: retail declared them
  `float[3]` like a neighbouring 3-float array (RadarOverlay::DrawTrackOutline
  `0x0051c720`, 0x74 to 0x8c, [TRACKOVERLAY](TRACKOVERLAY.md)).
- Only displacement sizes differ: read the `/FAs` symbol table for which
  sibling-block locals share a slot, then move one block's output to the
  enclosing scope (RunSteps `0x00502f60`,
  [PHYSICS_VALIDATION](PHYSICS_VALIDATION.md); VC6_FRAME_LAYOUT fact 4).

x87 operand and term order:
- Retail loads the newer leaf first. Local pointers to the point (MoveBox
  `0x00428db0`, Track::IsInsideStrip `0x00516ef0`), scalar copies taken just
  before the product (TireBuildFrame `0x00515880`, DrawableGridNode::ReadNode
  `0x0047e600`) and an early assignment of the younger integer local at the
  top of the function (Scene::ReadStaticModels `0x004ecd60`,
  GatherModelTriangles `0x0042c260`) set the age (VC6_OPERAND_ORDER 1.2).
- Optimised-away code still ages leaves. When retail needs an operand to be
  older, look for the computation a sibling performs and discards
  (WorldToLocalDirection `0x004fd710` inverts with its sibling's InvertRigid).
- Three squares on the x87 stack and the last one stored to a temporary
  before the adds (`fstp [t]; faddp; fadd [t]`): name the squares and the
  partial sum (`float xy = xx + yy; float s = xy + zz;`). Summed in one
  expression, VC6 reassociates the stacked values instead of spilling
  (BikeRace::Create `0x00417ed0`, 2805 -> 6758/6768, [BIKERACE](BIKERACE.md)).
- Equal-cost sum terms: sweep the twelve shapes (orders x groupings) per row;
  grouping all rows alike can miss (SoultreeObject::GetWorldBounds
  `0x004fe8a0`).
- One component of a stack aggregate in the other x87 form: look for how
  that component alone was stored (SoultreeMergeContacts `0x0043aa30`,
  VC6_PATTERN_CORPUS rule 6). A copy's y stored after the z `fstp`: sum
  through a helper that returns through the three-float constructor
  (SoultreeRefreshContacts `0x0043ad80`, src/krusty2/collision/README.md).
- A term order that follows a count of local definitions: name values the
  function really uses before the expression (PoseRotation `0x004a7fd0`,
  VC6_OPERAND_ORDER 2.4). Locals of an inline helper and of the caller body do
  not count alike; when a count lever works only as dead locals, try the
  helper forms the codebase already uses (Wrecker slot 10 `0x005306e0` reads
  the translation into scalars as soultree.cpp's InvertRigid does,
  [WRECKER](WRECKER.md)).

Scheduling:
- VC6 does not move a load above an earlier store. When retail loads before
  a store, the load must come first in the source: name the value before the
  store (BonusObjectManager::Tick `0x0048ccc0`,
  [KRUSTY3DOBJECTS](KRUSTY3DOBJECTS.md); slot 6 `0x0040b410` through a named
  temporary, [SOULTREE_DRAG](SOULTREE_DRAG.md)). For a compare retail places
  after a store, store into the member and test the member (Vehicle
  DeflectVelocity `0x005281b0`, [PHYSICS_VALIDATION](PHYSICS_VALIDATION.md)).
- A scheduling-only difference that a dead-store ruler sizes at k IL units
  (k dead stores to an extern int array): look for no-op casts and
  conversions first, then for accessors the original probably called.
  `(float)` casts closed Camera::UpdateMatrices `0x0042ee30`
  ([CAMERA_UPDATE](CAMERA_UPDATE.md)), PCCentralBikeRiderDlg::Tick
  `0x004d72c0` ([PROCIRCUIT](PROCIRCUIT.md)), DlgProcs `0x0044fae0` and
  SelectGamePicProcs `0x004f8820`; `RectWidth(cell)` closed
  TextService::LayoutText `0x0050ba00` ([TEXTSERVICE](TEXTSERVICE.md)).
- No source lever found yet: VC6 SP3 issues `fcom m32` straight after the
  `fld m32` it compares, in every spelling tried. The integer work goes between
  them only when the compare waits on a second x87 op. Retail's `fld; mov; mov;
  fcom` in the shared smoother reset (BikeA644::Reset, Bike/KrustyBike
  SelectRiderPose `0x00406ae0`/`0x0048e3e0`) did not move with member helpers,
  /G3-/G6 or dead-store rulers. The forms are in Bike.cpp's status comment.
- The load delay of a struct copy is filled with stores a fixed number of
  statements before the end of the block in KrustyBike's constructor
  `0x0048fa60`, but not in Vehicle's `0x005257a0`; measure before relying on
  the count ([PHYSICS_VALIDATION](PHYSICS_VALIDATION.md)).
- An inline accessor in an argument list is loaded ahead of the other
  arguments; a member read gives the natural right-to-left interleaving
  (ChatOverlay::CollectRacers `0x0051d730`, [TRACKOVERLAY](TRACKOVERLAY.md)).
- Retail issues `fisub [i]` straight after the `fmul` of `a * b - i`, where VC6
  slots a following integer test or store between them: parenthesise the
  product, `(a * b) - i` (the habit `(t * -0.25f) + 1.0f` already shows in the
  same functions). Bike::SelectRiderPose `0x00406ae0` 2367 -> 2381/2396,
  KrustyBike::SelectRiderPose `0x0048e3e0` 2715 -> 2729/2744.
- A load retail places after a store, hoisted above it in the candidate by an
  inline helper with a reference parameter and no retail body: write the
  helper out at each use with member reads (BonusObjectManager::ShowValue
  `0x0048d1e0`, [KRUSTY3DOBJECTS](KRUSTY3DOBJECTS.md)). The same function's
  vector difference goes through the unit's inline `operator-`, not per-field
  subtraction, and its zero case copies the global `kVec3Zero`.
- Retail takes the destination address of the inline-asm fistp helper
  (`lea eax, [ebp + N]; mov [ebp - 4], eax`) before it loads the value: write
  the value as the helper's argument expression and leave the destination
  uninitialised, only the out-target. A named value or a destination that
  holds the operand first loads it first (Character::ApplyMotionAtPhase
  `0x004a8bf0`, 65 to 81 of 81, [CHARACTER_MOTION_START](CHARACTER_MOTION_START.md)).
- A `c ? &a : &b` argument is evaluated whole ahead of the pushes; retail's
  in-place `lea/jne/lea` comes from one call per arm
  (Vehicle::ApplyBodyContactImpulse `0x005265d0`).
- `x += a + b` forms the sum first, and VC6 may hoist `b`'s load ahead of
  earlier code; retail adding `a` and then `b` to `x` is two `+=` statements.
  The rest of UIMultiState::Draw `0x00478570` closed with the rectangle's
  fields adjusted in declaration order and `dc`/`more` at function scope as
  in its sibling UIListBox::Draw ([MULTI_STATE_DRAW](MULTI_STATE_DRAW.md)).

Register choice:
- VC6 hands expression temporaries eax, ecx and edx in turn, in source
  order. A member read into a named local and passed on takes no turn
  (FileStream::Write `0x004618e0` and CheckHeader `0x00460db0`,
  [FILESTREAM](FILESTREAM.md); ToolTip::ShowControlToolTip `0x00486b10`;
  HandleReceivedMessage `0x004afa90`, [NETTHREAD](NETTHREAD.md)), and so does
  an inline setter (EventManager::LeaveRaceForMenu `0x0045e710`,
  [EVENTMANAGER](EVENTMANAGER.md)).
- Every register after an if/else one rotation step off: change which arm
  comes last (ChatOverlay::DrawNameTag `0x0051e3f0`, an arm ending in its own
  `SelectObject(dc, font); return;`).
- An arm one step off with nothing in it moving: check the statement order
  of an inline expanded in the arm before it, even if that arm already
  matches (BikeRace::AimCamera `0x0041eb20`, [BIKERACE](BIKERACE.md)).
- Register roles that follow the expression form: write counts as a sibling
  does (`ranges[block].end - ranges[block - 1].end`,
  DrawableGridNode::DrawVisibleBlock `0x00480ad0`, [GRIDDRAW](GRIDDRAW.md));
  compare with the zero register through a flag local the loop condition reads
  again (TrackRecordDlg::ListHighScoreTracks `0x0051ffe0`,
  [TRACKRECORD](TRACKRECORD.md)).
- Index arithmetic: a named row offset keeps `i + j` grouped (`int j = row *
  16;`, DrawableGridNode::WalkSlot4Block `0x00481300`); when two mirrored
  induction-variable spills swap, name one and negate it for the other
  (BuildFaceGeometry `0x0043dc60`, [CUBE](CUBE.md)); a running cell index
  gives retail's row-exit pointer (LoadTexturesAndCoords `0x0043e0b0`).
- A by-value copy of an operand and one inline helper for every use change
  leaf age and the register base together (CollisionObject::HullVsHull
  `0x00436720`, VC6_OPERAND_ORDER).
- esi/edi swapped around a pointer the loop reassigns: keep the new value in
  its own variable and copy it back (`picked`, then `entry = picked`), the
  register priority split of VC6_OPERAND_ORDER. In Scene::Tick `0x004eab00`
  ([SCENEMANAGER](SCENEMANAGER.md)) it closed the function together with one
  function-scope counter shared by two loops, which gives retail's single
  counter slot; neither alone was enough.
- Induction pointers retail sets up after the loop guard (`test; jle` and
  then the `lea`s): write the loop indexed (`outcodes[n]`, `points[n]`) and
  VC6 strength-reduces it as retail; walking pointers are set up before the
  guard. Where retail re-reads `mesh->indices` or `mesh->vertices` per use,
  read in place: cached `i0..i2` index locals reverse the index registers and
  a `src` element pointer spills the mesh. `k <= count - 3` gives retail's
  `lea eax, [edx - 3]; jl` and trip count + 1 (D3DIMSoultreeShadow::
  BuildShadowVertices `0x00446f40`, 147 -> 1524/1524; its TerrainShadow
  twin `0x00509aa0` takes the same shape, 296 -> 1781/1788).
- Retail tests a field in place (`cmp dword ptr [eax + 0x134], edi`) and
  reloads it in each arm after, while the base stays in eax: test it through
  a local that a second use keeps alive (`data->vertexBuffer`, and the count
  argument `data->vertexCount`) and read the field itself through the member
  path (`cell->data->vertexBuffer`). Read through one path, VC6 keeps the
  field in a register from the test; a local with only the test as its use
  is folded back into the path (TerrainShadow slot 30 `0x00509aa0`,
  [FAR_MISS_TRIAGE](FAR_MISS_TRIAGE.md) row 88).
- Retail tests a pointer member through a copy and reloads it for the call
  (`mov edx, [ecx+0xc]; test edx, edx; je; mov edx, ecx; mov ecx, [edx+0xc]`):
  declare the call's out-parameter locals inside the tested block. With the
  locals in an outer scope VC6 keeps the tested register; wrappers, locals,
  casts and reassigned pointers all CSE (FollowCamera::ProcessCameraInput
  `0x00463a30`, 927 -> 4058/4058, [FOLLOW_CAMERA](FOLLOW_CAMERA.md)).
- A bool result VC6 spills where retail keeps it in bl: restate its value at
  the top of the long arm that never changes it. The second definition raises
  its priority over a constant web (the same function's `moved = false` in
  the override arm; without it the 1.55 clamp constant takes ebx). It is a
  no-op; use it only where the bytes require it.
- A pointer retail tests and then reloads, where VC6 keeps the test's value
  in a register for the next use: read the guard through a local of the
  global (`TrackGame* game = g_TrackGame; if (game->testKey &&
  game->debugOverlay)`) and keep the global path everywhere else. That made
  BaseQuarryEvent::PrepareGeometry `0x004e14a0` exact (166 -> 1760/1760,
  [QUARRYSTUNTEVENT](QUARRYSTUNTEVENT.md)).
- Retail copies a pointer register to another before the first field read
  (`mov eax, esi; mov ecx, [eax + 0x28]`): the source repeats the cast member
  path (`((PCRenderTarget*)renderContext)->field`), and VC6 keeps that CSE in
  a callee-saved register across the call between reads. A named local gives
  `mov eax, [esi + 0x28]` (KrustyUI `0x00498cf0`; the quarry loader
  `0x004de590`, 2044 -> 5876). A `test eax, eax` that retail keeps after an
  `add` producing the pointer has the same cause: the condition repeats the
  member path where a local let VC6 reuse the add's flags.

Control flow:
- Retail repeats a tail that VC6 merges across branches: declare the locals
  (here the message buffers) in the branches (FileStream open `0x00460f50`).
  Retail repeats identical clamp arms that VC6 cross-jumps: pass each
  expression straight to the inline helper (its parameter copy is per
  expansion), not through one shared named local (KrustyBike::SelectRiderPose
  `0x0048e3e0`, 173 -> 2715/2744; Bike::SelectRiderPose `0x00406ae0`, 827 ->
  2367/2396 with the same shape, [INLINE_ASM_FLOATTOINT](INLINE_ASM_FLOATTOINT.md)).
- Retail loops where a sibling recursion was eliminated: write the
  recursive form with the sibling's spelling (GridNode::FindLeaf
  `0x00484d70`, [GRIDDRAW](GRIDDRAW.md)).
- An early return ahead of a split gives VC6 retail's flow graph before jump
  threading (MultiPlayerDlg::AddChatLine `0x004f3720`,
  [SELECTGAMEPICPROCS](SELECTGAMEPICPROCS.md)).
- Retail's shared epilogue follows the success return and an early failure
  has its own `xor`: put the `goto` target inside the final failure arm
  (DebugOverlay::LoadFont `0x00447a00`, [DEBUGOVERLAY](DEBUGOVERLAY.md)).
- Retail has one failure epilogue where the candidate copies it per exit (an
  up-front `if (row < 0) return 0;` or a `goto fail` does that): nest the body,
  `if (row >= 0) { ...; return 1; } return 0;` (KrustyBike::PickTrick
  `0x0048d780`, [PHYSICS_VALIDATION](PHYSICS_VALIDATION.md)).
- A block retail places after the first return: test the value just chosen
  by a conditional (`places = points < 10000 ? 4 : 5; if (places < 5) ...`).
  VC6 threads the known test away and the block lands where retail has it
  (ShowValue `0x0048d1e0`).
- Retail has one copy of a call that both branches make: write it in each
  branch and VC6 merges it (the face-name `strcpy` of DropTextOverlay::Setup
  `0x0051af00`).
- Every exit of a bool function returns the result register (`mov al, bl`)
  and jumps to one shared exit: let the arms fall through to one
  `return result` and route mid-arm exits through `goto done`. A `return`
  where the value is a known constant folds to `xor al, al` with its own
  epilogue (FollowCamera::ProcessCameraInput `0x00463a30`).

## Match contract

Candidate lengths come from COFF function auxiliary `TotalSize` or legacy VC6
CodeView procedure lengths. CodeView association requires paired i386
SECREL/SECTION relocations to one exact function symbol with zero address addends.
Conflicting, zero, truncated or out-of-bounds metadata fails. Unsupported metadata
retains the symbol/section extent. Target sizes and NOPs never determine lengths.

`/Z7` supplies measurement metadata, including the deleting wrapper's length;
paired compilations preserve code sections and relocations. It is not a claimed
original flag. Format references: [PE/COFF](https://learn.microsoft.com/en-us/windows/win32/debug/pe-format#auxiliary-format-1-function-definitions)
and [CodeView](https://github.com/microsoft/microsoft-pdb/blob/master/include/cvinfo.h).

Same-section relocations are inferred only when their final symbol-plus-addend
destination is inside the independently measured function extent. This includes
section-symbol references into jump tables; an internal label plus an escaping
addend still needs an explicit binding. Inference is per relocation, so a local
reference cannot authorize another reference outside the function.

`tools/match.py --bindings` applies DIR32/REL32 relocations and compares every byte.
Bindings require independent address evidence. Without bindings the tool masks
relocation fields; that is strict only when no bytes were masked. Unsupported or
unresolved relocations fail strict matching.

## Reproduce

After [setup](TOOLCHAIN.md), in PowerShell:

```powershell
python tools/compile.py src/reconstructed/BaseObject.cpp -o work/base.obj --vc6-root $env:VC6_ROOT --profile vc6_o2_ml
python tools/match.py --exe $env:MCM2_EXE --target-va 0x00405130 --target-size 30 --obj work/base.obj --symbol '??_GBaseObject' --bindings src/reconstructed/BaseObject.bindings.json --json
python tools/match.py --exe $env:MCM2_EXE --target-va 0x00405170 --target-size 32 --obj work/base.obj --symbol 'Release@BaseObject' --bindings src/reconstructed/BaseObject.bindings.json --json
python tools/vc6_profile_matrix.py --exe $env:MCM2_EXE --vc6-root $env:VC6_ROOT
```

`make vc6-gate` enforces executed SP3 identity and manual/generated matches;
calibration failures remain diagnostic. `make vc6-profile-matrix` compares all
profiles. Detailed reports belong in ignored `analysis/` and `work/`.

For store-order, alias and zeroing-form near misses, copy the source to an
ignored template under `work/sweep/`, mark the choice points (`//@perm`,
`//@alt`, `//@opt` blocks or inline `{@a@|b@}`; see the docstring of
`tools/sweep_variants.py`) and let `tools/sweep_variants.py` compile every
combination with VC6 and rank them by strict bytes and aligned instructions:

```powershell
python tools/sweep_variants.py work/sweep/t.cpp --target 0x00472e30:82 --bindings src/reconstructed/GameUi.bindings.json --exe $env:MCM2_EXE --vc6-root $env:VC6_ROOT --jobs 12
```

A function with `new` expressions, destructible locals or try blocks under
`/GX` starts with `push -1 ; push handler`, and the handler's `mov eax,
funcinfo` names a FuncInfo whose unwind-state count and try-block map record
how many of each the source had. `tools/eh_funcinfo.py` parses it from the
retail image and from a candidate object and compares the two; `--scan` takes
the JSON of `tools/rank_near_misses.py` and checks every EH-bearing row. On
2026-10-20 all 27 such near misses had retail's state and try-block shape, so
none of them is missing or adding a try block or a destructible local:

```powershell
python tools/eh_funcinfo.py 0x004e9030 --obj X.obj --symbol '?AddArchive@ResourceManager@@QAEPAVFileStream@@PBDH@Z'
python tools/eh_funcinfo.py --scan work/rank.json
```

Scheduling and register allocation move references but do not add or remove
them. `tools/reference_diff.py` compiles each index row's candidate as the
ranker does and compares, as multisets, the call targets, the absolute data
and string addresses (unbound candidate symbols matched by string text,
float value or import name), the non-zero immediates and the jump-table
entry counts. It ranks rows by what retail has and the candidate lacks: a
missing call, string, global or switch case means missing source, not
scheduling (the DirectInput reporter `0x004bf6a0` lacked `case 2`). Both
sides stop decoding at the function's first jump or byte index table. A
candidate source that does not compile is listed under "compile failures"
with its first error line, and the tool then exits with status 1:

```powershell
python tools/reference_diff.py --lane shell --json work/ref.json --md work/ref.md
```

The gates guard strict-exact entries only; a near miss can lose positional
strict bytes, or its source can stop compiling, without failing them.
`tools/near_miss_drops.py` compares two calibration or physics outputs per
target VA and exits with status 1 when any row lost bytes or went missing:

```powershell
python tools/near_miss_drops.py work/base-phys.json work/phys.json
```
