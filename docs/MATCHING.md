# Matching

Target `mcm2.exe` SHA-256:
`31fde4cc686a5ee89ef9095b90235325b195596867ecacefe511263e1509b874`.

This page covers how functions are matched against retail: the compiler
profile, a worked example (BaseObject), the source-shape levers that closed
near misses, measuring inside the canonical unit, the match contract and the
commands. Current numbers and next
targets are on the [progress page](STATUS.md) and in
[HANDOFF.md](HANDOFF.md); [ROADMAP.md](ROADMAP.md) has the plan to finish.

The [progress page](STATUS.md#current-indicators) has the counts of calibration, the physics runner and the
linked census, generated from `config/decompilation_progress.json`;
[NONEXACT.md](NONEXACT.md) lists the linked functions that still differ, and
every translation unit compiles and links ([BUILDING.md](BUILDING.md#building-the-game-from-c)).
A strict result is a whole-function check
with every relocation resolved. Clang checks are supplementary, not the
compiler oracle. The legacy function manifest and work queue read clang
reports, not VC6 results; use the VC6 reports for status.

```powershell
python tools/vc6_gate.py --vc6-root work/vc6sp3-disc --out work/vc6-gate.json
python tools/run_physics_samples.py --compiler vc6 --vc6-root work/vc6sp3-disc --profile vc6_o2_mt --strict
python tools/build_game.py -j6
```

## Compiler profiles

The historical profile experiment below predates the current inventory and
strict binding improvements. Its calibration column includes relocation-masked
passes; use the current strict results for acceptance. Alternative-profile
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
[runtime identity](compiler/CRT_ATLAS.md). This is the best-supported working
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
| BitString.cpp (9) | `0x00423b70` | 41/387, 9/9 | 10/204, 5/9 | 10/204, 5/9 | 41/387, 9/9 |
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
python tools/unit_flag_matrix.py src/krusty2/FileStream.cpp --flags "/Oa" --flags "/Ow"
python tools/unit_flag_matrix.py --all --json work/unit-flags.json
MCM2_EXTRA_FLAGS=/Oa python tools/rank_near_misses.py --json work/rank-oa.json --work work/rank-oa
```

## BaseObject

Canonical source is `src/krusty2/BaseObject.cpp` and `.h`. All six bodies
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

`src/krusty2/BaseObject.bindings.json` records destinations supported by
RTTI, decoded vptr writes and deleting-wrapper evidence. `0x004a30c0` includes
[application allocation accounting](MEMTAG.md). Wrong bindings fail comparison.

The exception is a binding that sends a `__real@` constant or a `??_C@` string
literal to the wrong address. An instruction's bytes do not include the value it
loads, so if the binding points at retail's own literal, the comparison passes
even when the source literal is wrong.
`python tools/check_literal_bindings.py --exe "$MCM2_EXE"` decodes every such key
in the tracked `*.bindings.json` files. It checks that the retail bytes at the
bound address hold the named float or double, or a NUL-terminated string with the
key's length and leading bytes. `__FILE__` keys are skipped, because they name the
build machine's path and are bound to retail's own `D:\aardvark\...` string.

## Source-shape levers

Shapes that closed near misses, by the symptom they fixed. Each reproduced
retail's bytes in the function named; that the original source was written
that way is inferred from the bytes, not confirmed. The linked unit docs and
status comments hold the details and the forms that did not work; the general
rules are in [FRAME_LAYOUT](compiler/FRAME_LAYOUT.md) (slots),
[OPERAND_ORDER](compiler/OPERAND_ORDER.md) (operand order, register rotation,
definition counts), [PATTERN_CORPUS](compiler/PATTERN_CORPUS.md) (x87 forms),
[ZERO_REGISTER](compiler/ZERO_REGISTER.md), [SHRINK_WRAP](compiler/SHRINK_WRAP.md),
[CROSS_JUMP](compiler/CROSS_JUMP.md) (which copy of a merged tail survives),
[INLINE_BUDGET](compiler/INLINE_BUDGET.md) (when VC6 calls an inline helper
out of line), [DATA_ORDER](compiler/DATA_ORDER.md) (where a static sits in
`.bss` and `.data`, from its name) and [COMDAT_ORDER](compiler/COMDAT_ORDER.md)
(the order of an object's RTTI records, vtables and vtordisp thunks, and why
a member rename can move it). Current near misses are listed in
[NONEXACT](NONEXACT.md), with the linked census's diagnosis of each.

Before changing the source:
- Check which variable retail's instruction addresses before adding the uses
  `tools/frame_layout.py` proposes. In Game::CreateObjects `0x00467b70` the
  proposed use-count change was `type` read where the candidate read `size`
  ([GAME](GAME.md)).
- Measure inside the canonical unit, not only with the headers
  ([below](#measuring-inside-the-canonical-unit)).
- Extra flags and dead initialised locals closed no row in broad scans
  ([per-unit optimisation flags](#per-unit-optimisation-flags),
  [OPERAND_ORDER](compiler/OPERAND_ORDER.md) 2.4).
- Look for hand-asm markers (`fld`/`fistp` rounding, `cmp reg, 0`) before
  fighting the compiler ([INLINE_ASM](compiler/INLINE_ASM.md)), and for code that
  follows a published listing; its shape can decide register allocation
  ([EVIDENCE](EVIDENCE.md#published-sources)).
- Find a sibling that does the same job and copy its order. DropTextOverlay::Setup
  `0x0051af00` clears its LOGFONT in StatsOverlay::LoadPanel's field order
  ([TRACKOVERLAY](TRACKOVERLAY.md)).

Frame slots:
- Class (a) slot differences were homes in dead argument slots, which VC6
  hands out in the order of the arguments' first use in the source (Cube
  `0x0043d230`, GUIManager::SetUp `0x004853b0`, SphereInFrustum `0x0052fbb0`;
  compiler/FRAME_LAYOUT fact 9).
- A slot order the scan calls "differs" can come from a reference VC6
  duplicates into branches: the LOGFONT face-name address written in both
  branches raises its uses per byte (TrackOverlay loader `0x005194b0`,
  [TRACKOVERLAY](TRACKOVERLAY.md)).
- Two named vectors with disjoint lives in one retail slot, and the
  temporaries apart: one reused variable (SoultreeObject::SetAxesIn
  `0x004fc050`, [SOULTREE](SOULTREE.md#soultree-transform-candidates)). A named local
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
  [MATCHING](#physics-reconstruction-and-verification); compiler/FRAME_LAYOUT fact 4).

x87 operand and term order:
- Retail loads the newer leaf first. Local pointers to the point (MoveBox
  `0x00428db0`, Track::IsInsideStrip `0x00516ef0`), scalar copies taken just
  before the product (TireBuildFrame `0x00515880`, DrawableGridNode::ReadNode
  `0x0047e600`) and an early assignment of the younger integer local at the
  top of the function (Scene::ReadStaticModels `0x004ecd60`,
  GatherModelTriangles `0x0042c260`) set the age (compiler/OPERAND_ORDER 1.2).
- Optimised-away code still ages leaves. When retail needs an operand to be
  older, look for the computation a sibling performs and discards
  (WorldToLocalDirection `0x004fd710` inverts with its sibling's InvertRigid).
- Three squares on the x87 stack and the last one stored to a temporary
  before the adds (`fstp [t]; faddp; fadd [t]`): name the squares and the
  partial sum (`float xy = xx + yy; float s = xy + zz;`). Summed in one
  expression, VC6 reassociates the stacked values instead of spilling
  (BikeRace::Create `0x00417ed0`, 2805 -> 6758/6768, exact since,
  [BIKERACE](BIKERACE.md#create)).
  Where the components themselves sit on the x87 stack (`fld; fld st(0);
  fmulp`), the all-float form keeps y*y live across the x + y add (`fxch;
  fadd st(1); fxch; fstp st(0)` for retail's `faddp`); x*x held in a
  double, the other squares float, gives retail's code (EventManager::
  CreatePodiumScene `0x0045d480`, 4198 -> 4247/4247, [EVENTMANAGER](EVENTMANAGER.md)).
- Equal-cost sum terms: sweep the twelve shapes (orders x groupings) per row;
  grouping all rows alike can miss (SoultreeObject::GetWorldBounds
  `0x004fe8a0`).
- One component of a stack aggregate in the other x87 form: look for how
  that component alone was stored (SoultreeMergeContacts `0x0043aa30`,
  compiler/PATTERN_CORPUS rule 6). A copy's y stored after the z `fstp`: sum
  through a helper that returns through the three-float constructor
  (SoultreeRefreshContacts `0x0043ad80`,
  [MATCHING.md](#collisionpoint-and-projectedshadow-source-shapes)).
- A term order that follows a count of local definitions: name values the
  function really uses before the expression (PoseRotation `0x004a7fd0`,
  compiler/OPERAND_ORDER 2.4). Locals of an inline helper and of the caller body do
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
  DeflectVelocity `0x005281b0`, [MATCHING](#physics-reconstruction-and-verification)).
  Check this order first when registers differ through a whole loop nest:
  in MorphBastardModifier::ModifyMesh `0x004a4c60` (185 -> 1571/1571,
  [MORPHBASTARDMODIFIER](MORPHBASTARDMODIFIER.md)) every register of the
  object and channel loops followed from the delta loops reading the vertex
  index after the `lastWeights[d]` store where retail reads it before.
- A scheduling-only difference that a dead-store ruler sizes at k IL units
  (k dead stores to an extern int array): look for no-op casts and
  conversions first, then for accessors the original probably called.
  `(float)` casts closed Camera::UpdateMatrices `0x0042ee30`
  ([CAMERA](CAMERA.md#camera-matrix-update)), PCCentralBikeRiderDlg::Tick
  `0x004d72c0` ([PROCIRCUIT](PROCIRCUIT.md)), DlgProcs `0x0044fae0` and
  SelectGamePicProcs `0x004f8820`; `RectWidth(cell)` closed
  TextService::LayoutText `0x0050ba00` ([TEXTSERVICE](TEXTSERVICE.md)).
- No source lever found yet: VC6 SP3 issues `fcom m32` straight after the
  `fld m32` it compares, in every spelling tried. The integer work goes between
  them only when the compare waits on a second x87 op. Retail's `fld; mov; mov;
  fcom` in the shared smoother reset (BikeA644::Reset, Bike/KrustyBike
  SelectRiderPose `0x00406ae0`/`0x0048e3e0`) did not move with member helpers,
  /G3-/G6 or dead-store rulers. The forms are in [BIKE.md](BIKE.md#selectriderpose).
- The load delay of a struct copy is filled with stores a fixed number of
  statements before the end of the block in KrustyBike's constructor
  `0x0048fa60`, but not in Vehicle's `0x005257a0`; measure before relying on
  the count ([MATCHING](#physics-reconstruction-and-verification)).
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
  `0x004a8bf0`, 65 to 81 of 81, [MOTNCTRL](MOTNCTRL.md#character-motion-start-and-its-inline-asm-conversion)).
- A `c ? &a : &b` argument is evaluated whole ahead of the pushes; retail's
  in-place `lea/jne/lea` comes from one call per arm
  (Vehicle::ApplyBodyContactImpulse `0x005265d0`).
- `x += a + b` forms the sum first, and VC6 may hoist `b`'s load ahead of
  earlier code; retail adding `a` and then `b` to `x` is two `+=` statements.
  The rest of UIMultiState::Draw `0x00478570` closed with the rectangle's
  fields adjusted in declaration order and `dc`/`more` at function scope as
  in its sibling UIListBox::Draw ([GAMEUI](GAMEUI.md#multistate-menu-drawing)).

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
  16;`, DrawableGridNode::RequestBlockTextures `0x00481300`); when two mirrored
  induction-variable spills swap, name one and negate it for the other
  (BuildFaceGeometry `0x0043dc60`, [CUBE](CUBE.md)); a running cell index
  gives retail's row-exit pointer (LoadTexturesAndCoords `0x0043e0b0`).
- A by-value copy of an operand and one inline helper for every use change
  leaf age and the register base together (CollisionObject::HullVsHull
  `0x00436720`, compiler/OPERAND_ORDER).
- A local matrix whose elements retail loads before the vector in every row
  of a transform was written through the accessor (`basis(0, 0) = v.x;`):
  member and `m[r][c]` stores make the elements older leaves
  (GraphicsTest::DrawCircle `0x0047bd10`, 836 -> 885,
  [GRAPHICSTEST](GRAPHICSTEST.md)).
- Retail reads a struct member's later fields through one `lea` of its
  address (`fld [edi + edx + 4]`, `lea ecx, [edi + edx + 4]`, then
  `[ecx + 4]`): that is an inlined operator with reference parameters.
  Where VC6 cannot expand one more operator, a reference to the member
  (`const Vector3& to = key->position;`) gives the same code. Per component
  through `key->position.y` keeps the base plus index, whose extra uses can
  move `this` between esi and edi. An index retail rebuilds (`inc ebx; shl
  ebx, 4`) is `keys[next + 1]`, not `key[1]` (CarProcedural::PositionAtTime
  `0x00430b10`, 299 -> 671, [CARPROCEDURAL](CARPROCEDURAL.md)).
- Which member values VC6 keeps in registers across a reassociated integer
  sum, and which it reloads for a later `+=`, follows named locals and
  their order, not the order of the terms: PCLastRaceDlg::PayOutRace
  `0x004d8c40` reads winnings, stunt, repairs and medical into locals after
  `paid += winnings` (427 -> 883/883); the members in place, another
  declaration order or no `winnings`, `stunt` or `repairs` local keep a
  different value ([PROCIRCUIT](PROCIRCUIT.md)).
- esi/edi swapped around a pointer the loop reassigns: keep the new value in
  its own variable and copy it back (`picked`, then `entry = picked`), the
  register priority split of compiler/OPERAND_ORDER. In Scene::Tick `0x004eab00`
  ([SCENEMANAGER](SCENEMANAGER.md)) it closed the function together with one
  function-scope counter shared by two loops, which gives retail's single
  counter slot; neither alone was enough. It also applies when a loop-carried
  pointer is assigned a call result in one arm: BuildNodeTexture `0x0047d470`
  ([GRID1](GRID1.md)) stores the locked tile through a `locked` local and then
  `tile = locked`, which frees a frame slot (0x838 -> 0x834) and keeps the run
  line pointer in ebx (313 -> 456 alone, 783/783 with two more forms).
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
  [MATCHING](#far-near-miss-triage) row 88).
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
  global (`TrackGame* game = LpGame; if (game->testKey &&
  game->debugOverlay)`) and keep the global path everywhere else. That made
  BaseQuarryEvent::PrepareGeometry `0x004e14a0` exact (166 -> 1760/1760,
  [QUARRYSTUNTEVENT](QUARRYSTUNTEVENT.md)).
- A member pointer retail reloads at the top of each loop pass (`mov ecx,
  [edi]` with edi = the member's address), where VC6 reuses the loop test's
  load: read it through a pointer to the containing entry (`TrackListItem*
  current = list; ... current->node->links[i]`) instead of a reference to
  the member (`TrackNode*& node = list->node`). Both keep the member's
  address in a register; only the entry pointer gives the reload
  (RadarOverlay::DrawTrackOutline `0x0051c720`, 927 -> 1016/1016,
  [TRACKOVERLAY](TRACKOVERLAY.md)).
- A field retail reloads at the top of a loop body through the address it
  keeps from the loop test (`lea eax, [LpGame + 0x570]` in the test,
  `mov edx, [eax]` in the body), where VC6 reuses the test's load: declare a
  local array the body uses inside the body, or inside the block whose first
  read retail reloads. An array declared in a block makes VC6 reload the
  field there; the frame does not change. A scalar whose address is not
  taken, inline helpers and nested blocks do not; the out-parameter locals
  above are the same family (SPRaceInfoDlg/MPRaceInfoDlg::HandleEvent
  `0x004507a0`/`0x004513a0`, 589 -> 1668/1668 and 595 -> 2012/2012,
  [DIALOGPROCS](DIALOGPROCS.md)). An address-taken scalar does it too: the
  quarry loader's key-framed arm declares the racer iterator it passes to
  NextBike at the arm's top, and the entry table is reloaded at the top of
  each pass (`0x004de590`, 5876 -> 6140, [QUARRYSTUNTEVENT](QUARRYSTUNTEVENT.md)).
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
  2367/2396 with the same shape, [INLINE_ASM](compiler/INLINE_ASM.md#inline-asm-float-to-int-helper)).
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
  `0x0048d780`, [MATCHING](#physics-reconstruction-and-verification)).
- A block retail places after the first return: test the value just chosen
  by a conditional (`places = points < 10000 ? 4 : 5; if (places < 5) ...`).
  VC6 threads the known test away and the block lands where retail has it
  (ShowValue `0x0048d1e0`).
- Retail has one copy of a call that both branches make: write it in each
  branch and VC6 merges it (the face-name `strcpy` of DropTextOverlay::Setup
  `0x0051af00`).
- A skip test whose retail jump lands on a later test instead of the loop
  latch: nest the block it skips under the inverse test and leave the later
  block after it (`if (lo != -1) { ... }` before `if (upper != 0.0f)` for
  `if (lo == -1) continue;`, MorphBastardModifier::ModifyMesh `0x004a4c60`).
- Every exit of a bool function returns the result register (`mov al, bl`)
  and jumps to one shared exit: let the arms fall through to one
  `return result` and route mid-arm exits through `goto done`. A `return`
  where the value is a known constant folds to `xor al, al` with its own
  epilogue (FollowCamera::ProcessCameraInput `0x00463a30`).

## Measuring inside the canonical unit

A sample compiled with only the headers can differ from the same body
compiled inside its unit (`#include "../../src/krusty2/X.cpp"` at the top of
the sample); the cause is not isolated, the differences show in tail merging,
block placement and epilogue copies. Game `0x00467b70` (406 -> 761), Wrecker
`0x005329e0` (763 -> 1200, with the unit's own vector operators instead of
copies) and PCControlInterface slot 3 `0x004bf4f0` (43 -> 76 inside
ControlInterface.cpp) moved that way; all three now live in their units, the
first and last exact. A scan of every sample that did not include its unit
(2026-10-12, duplicate statics and helpers removed) changed no other
function's bytes except PCAudio `0x004bc6b0` (now exact in PCAudio.cpp),
EcoSystem `0x00457480` (now measured in its unit) and CarProcedural slot 10
`0x0042fd80` (221 -> 211, worse).

One function's strict score (relocations resolved), and the registry's
nonexact rows ranked by how much code differs:

```bash
PYTHONPATH=. python tools/match_one.py SRC 0xVA SIZE [SYMBOL_SUBSTRING]
python tools/rank_near_misses.py --json work/rank.json --md work/rank.md
```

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

After [setup](BUILDING.md), in PowerShell:

```powershell
python tools/compile.py src/krusty2/BaseObject.cpp -o work/base.obj --vc6-root $env:VC6_ROOT --profile vc6_o2_ml
python tools/match.py --exe $env:MCM2_EXE --target-va 0x00405130 --target-size 30 --obj work/base.obj --symbol '??_GBaseObject' --bindings src/krusty2/BaseObject.bindings.json --json
python tools/match.py --exe $env:MCM2_EXE --target-va 0x00405170 --target-size 32 --obj work/base.obj --symbol 'Release@BaseObject' --bindings src/krusty2/BaseObject.bindings.json --json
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
python tools/sweep_variants.py work/sweep/t.cpp --target 0x00472e30:82 --bindings src/krusty2/gameui.bindings.json --exe $env:MCM2_EXE --vc6-root $env:VC6_ROOT --jobs 12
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
them. `tools/reference_diff.py` compiles each registry row's candidate as the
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

## Far near-miss triage

Read-only triage of the near misses whose score was more than 256 bytes short
of the retail extent (92 functions, taken from the near-miss index on
2026-11-15). No source was changed. The purpose is a worklist: which of these
are worth another matching attempt, and whether any of them computes something
different from retail. Today's nonexact functions, with the linked census's
diagnosis (R or S) of each, are in the function registry's page
[NONEXACT.md](NONEXACT.md); this page keeps the ranking, the risk and the
triage notes.

### Result

- **No behavioural difference was found**: no row was class B (below).
  Every difference that looked behavioural in the feature comparison (call
  targets, stored immediates, compare constants, x87 operation counts) was
  read in the disassembly and turned out to be an equivalent encoding. This is
  confirmed for the instructions read and a strong inference for the rest of
  each function: the larger rows were skimmed by hunk, not read end to end.
- All 92 are linked by the current game build. The census of 2026-12-07
  (`tools/linked_accuracy.py --strict`) scores the 76 still nonexact,
  `Bike.obj`'s included, and finds no unexpected or missing callee in any;
  8 differ in the sequence of calls (rows 4, 10, 14, 22, 34, 47, 73 and 80: a
  call in another order, another helper at one site, or one call more or
  fewer).
- 14 of the 92 have no differential emulation case (19 at triage time) (listed at the end). The
  cases that exist were not run in this pass.
- Sixteen rows are strict exact today (the census of 2026-12-07 has no row
  for them): 3, 8, 35, 37, 38, 40, 42, 43, 48, 50, 51, 74, 76, 77, 85 and 90.
  The table drops them and keeps the other rows' numbers; the unit docs record
  the forms that closed them.
- Six more are within 256 bytes and so no longer far misses: `0x0050dad0`
  (4913/5020), `0x004e6f80` (2100/2148), `0x0052a940` (3229/3254),
  `0x00509aa0` (1781/1788), `0x004cb330` (561/629, 2026-12-07), `0x00406ae0`
  (2381/2396). The score column was re-measured on 2026-11-28 (full extent,
  strict); a cell still reading "masked" could not be linked by match_one.
  Source cells give the current definition line.
- The triage's class column (B, S, R, U) is retired: the registry holds the
  census-measured diagnosis, which contradicted the triage class on 44 of the
  76 rows still nonexact (42 the triage called R measure S, 2 it called S
  measure R).

### Linked-build census (2026-11-29)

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
  last smooth blend calls operator/ three times (docs/compiler/INLINE_BUDGET.md).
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
  (docs/GUIMANAGER.md#gui-pointer-helpers lists the forms tried); the call-target
  differences of ReadDialogResource, MainDlg and CreateRacers are folded
  identical functions; UpdateRiderPose's are the documented tail-merge
  duplication and SelectTexture's the documented dead compare.
- **No byte change was kept.** ResourceManager::AddArchive (row 26) was
  rechecked against docs/RESOURCEMANAGER.md: every form suggested in step 14
  below is already recorded there as unchanged.

### Method

1. Rows taken from the near-miss index of 2026-11-15; each function compiled
   once with authentic VC6 SP3, one compile at a time.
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

Each row was read for class **B**, behavioural: a different call target,
constant, branch condition, missing or extra store, or operand order that
changes the value. None was. The triage also classed the rest S (structural)
or R (register, scheduling or frame-slot noise) by eye; that column is retired
for the census-measured diagnosis in [NONEXACT.md](NONEXACT.md), whose R and S
[BUILDING.md](BUILDING.md#diagnoses-and-the-measured-shape) defines.

EV (expected value) is the byte gap times my estimate that another attempt
recovers most of it without breaking the compiler-gaming rule; it orders the
table. The estimate is provisional. Diagnoses that begin "Header:" repeat what
the source comment records and were not re-derived. Risk is gameplay risk if
the function were wrong, not a finding that it is.

### Ranked table

| # | VA | Function | Source | Score (strict) | Risk | Linked by game build | EV | Diagnosis |
|---|---|---|---|---|---|---|---|---|
| 1 | `0x00493660` | KrustyBike::InterpolateNetworkState | src/krusty2/KrustyBike.cpp | 2351/8558 (2026-12-07; was 2349) | low | yes, same file (0.989) | 625 | 2260/2260 insns, frame and slots exact, same 53 calls and 235 stores; 44 masked diffs (`c` widened through its stack home, `(len+50)^2` store order, fld/fmul order). Round 7: the fld/fmul order was the wheel roll's squared speed, fixed by a z*z + (x*x + y*y) \|v\| helper (aligned 2203, 70 differing); the `(len+50)^2` store already precedes the test. |
| 2 | `0x00492ad0` | KrustyBike::SendStateDelta | src/krusty2/KrustyBike.cpp | 192/2315 | low | yes, same file (0.992) | 531 | 640/642 insns, frame 0x34 exact, 5 hunks: the record-interval test is `je end` where retail has `jne deltas ; push 0 ; jmp end+1`, and the push order of the final call. |
| 4 | `0x0040eca0` | SimulateLookAhead | src/krusty2/BikeAI.cpp | 1751/17585 (2026-12-07, was 1763; aligned 3658 of 3966; sample form 1542, emu-divergent) | med | yes, same file (0.957) | 481 | 17480 B compiled, frame 0x954 vs 0x93c, 132 calls as in retail; since the lean's scaled acceleration is a named step (2026-12-07) all are retail's, in retail's order, but the end site `contact = sideF * frontS + front` (calls 0x5015b0/0x421cb0 where retail inlines it with two ctor calls). The loop-head drag is `accR -= vR * drag` with `float drag = 0.0f` (retail's unfolded zero subtractions at 0x40f5fb) and `up` is set up in the `!side` arm. Left: retail loads up.x/up.z from a copy of the zero temporary (folded in the candidate), a few temporary/store orders, the frame. |
| 5 | `0x00417ed0` | BikeRace::Create | src/krusty2/bikerace.cpp | exact (2026-12-19; was 6758/6768, 2805/6756 first) | low, emu 0/800 differ | yes, the unit | 0 | Done: the last store (girlOffset.z at +0x98d) followed the arch scale's bracketing, `(finishProbe.width / arch->modelWidth) * 1.111f` ([BIKERACE](BIKERACE.md#create)). |
| 6 | `0x004db0d0` | ProjectedShadow::ComputeBounds | src/krusty2/ProjectedShadow.cpp:395 | 227/2020 | low, emu 0/800 differ | yes, same file (0.996) | 452 | Same instruction sequence except the frame size (0xa8 against 0xc0) and one load schedule; the products are now a float[3][3] at retail's homes (131/189 frame accesses at retail's offsets, was 24). Left: retail splits the extent copy by field over three 12-byte regions and gives `hi` and the mode-3 eye their own slots. |
| 7 | `0x004de590` | BaseQuarryEvent::LoadEventObjects | src/krusty2/QuarryStuntEvent.cpp | 6140/7952 strict (2026-12-07; was 5876, first 2044) | low, emu 0/1600 differ | yes, the unit | 138 | 2160 of 2209 insns align, 7947 bytes, frame 0x650 and spill homes equal; identical up to the car arm's inner loop except one register in the `needed` sum. Left: register allocation (that loop's entry pointer against retail's full-path shape, registers after the animation loop). Round 7 (2026-12-07): 11 forms (`needed` sum spellings, initialised estimates, entry pointer and table locals) inert or worse (QUARRYSTUNTEVENT.md). |
| 9 | `0x00413200` | KrustyBike::SimulateAIFrame | src/krusty2/BikeAI.cpp | 4073/4112 (was 2044; 2153 before the frame-layout pass) | low, emu kb_ai_step/kb_simulate_frame 0 mismatches | yes, same file (0.991) | 207 | 1121/1120 insns (1115 aligned), frame and slots equal, same size, 6 instruction diffs: ground lean clamp kept on the x87 stack (0x488), scalar-first loads of the angular-velocity cross's y/z scale (0x5a9), the rear lever's x row operand order (0x6e0). |
| 10 | `0x00425900` | BoxCapsuleOverlap | src/krusty2/BoundingBoxTree.cpp:239 | 2450/4321 | low | yes, same file (0.995) | 187 | 1301/1300 insns, 8 masked diffs: retail calls DotProduct (0x40ae30) in the seventh normalisation where the candidate expands it (26 vs 27 calls), two fxch, and a permuted frame that accounts for most of the byte gap. Round 7 (2026-12-07): the inline budget; retail spent at least about ten never-taken statements' worth more before the seventh normalisation. A named-result projection dot reproduces the calls with all 1300 instructions aligned (2448) but breaks PointSegmentDistance in the shared QueryDot; not kept. |
| 11 | `0x00459ce0` | EcoSystem::GenerateObjects | src/krusty2/EcoSystem.cpp:1363 | 524/3257 (2026-12-07; was 521, 366 before; aligned 648 -> 742 -> 745 of 904) | low, emu 0/1200 differ | yes, src/krusty2/EcoSystem.cpp (0.914) | 179 | Fixed: the cluster test branches in place in every TGA format (72 conditional jumps as retail; `EcoTgaIsSet` returns 1 inside each branch). Left: 3266 vs 3257 B, scalar slot order and register choice, VC6 threading the `mode` arms past the `if (mode)` test retail repeats, the cluster loop entered without retail's rotation. |
| 12 | `0x00514550` | UpdateSuspensionProbe | src/krusty2/Tire.cpp:839 | 2566/4258 | med | yes, same file (Vehicle.cpp calls it directly) | 169 | 1215/1215 insns, frame 0xc0 equal, same calls and stores; 16 masked diffs: four call/ctor temporaries in `rolled`'s slot, the owner branch's late pointer load, lateral cross load order. |
| 13 | `0x00414370` | KrustyBike::UpdateAIRacingLine | src/krusty2/BikeAI.cpp | 792/4802 (2026-12-07; was 782, 645 before) | low | yes, same file (0.951) | 166 | Unit body (the former bring-up's) 1294/1302 insns, 53 masked hunks: retail reloads `statusNode->nextGate` at 0x4149e2 where VC6 keeps it in edi, and schedules the vector copies and setup stores in another order. Stores and calls agree. Round 7: roam target stored x, z, y and a direct count store in the run-up arm (aligned 1190 -> 1192 of 1302, match_one); the first size difference is VC6's terrain reload after the roam x store, a whole-function register-pressure effect (docs/BIKEAI.md). |
| 14 | `0x0046a920` | UIDialog::ReadDialogResource | src/krusty2/gameui.cpp | 1615/16130 (the sample form, without the Set_Default FontName fix, was 1627) | low | yes, same file (0.967) | 145 | True extent is 16120 B. 4418 of 4418 instructions and the same 417 calls, one pair in the other order (linked census, 2026-12-07); frame 0x9bf4 against retail's 0x9c74. Header: retail has an unreferenced 0x80-byte local no source form reproduces. The census also finds the three sound load sites cross-jumped the other way (retail's first site jumps forward into the second, +0x1419..+0x144c, the third back, +0x14cd), which swaps that call pair; the 10-entry loop counted up (ours +0xbd4) where retail counts a hidden copy down (+0xb99..+0xbe9); `fild; fadd st(1)` (ours +0xf14) for retail's `fiadd [ebp + 0xdc]` (+0xf2b); and 1 cached in ebx (ours +0x1e47, +0x2a0a) where retail pushes and stores immediates. |
| 15 | `0x00440f30` | D3DIMSoultreeObject::DrawCurrentLod | src/krusty2/D3DIMSoulTree.cpp | 2288/7856 (was 753) | low | yes, src/krusty2/D3DIMSoulTree.cpp | 143 | 1728/1897 insns aligned, 171 diffs, frame 0x9d8 vs 0x9e8. `this` in esi fixed: Vector3 struct copies (mode 5 ring/lines, mode 2 vertex position) were lea esi/edi block moves; per-component copies give retail's allocation. Left: mode 2 facing keeps worldNormal on the x87 stack (no dot spelling reproduces it), mode 8 rereads localVertices, mode 4 `dec edi`, 0x10 bytes of temporaries. Ruled-out forms in the status comment. |
| 16 | `0x004a3c80` | MorphBastardModifier::ControllerAngles | src/krusty2/MorphBastardModifier.cpp:326 | 3137/3878 (was 570) | low, emu morph_controller_angles 0/800 differ | yes, src/krusty2/MorphBastardModifier.cpp (0.914) | 133 | Same size, frame 0x1fc and call sequence as retail, 879/896 insns aligned, 17 instruction diffs. Fixed: the product as MatrixMultiply's by-value text (retail's rep movsd), the x block through inline row/cross helpers built member-wise, the axis-angle body in AxisAngleMatrix's store order with `a * (t * b)` products, separate per-block angles. Left (scheduling/tie-breaks): term order of four product sums ((1,0), (1,1), (3,1), (3,2)), two cross-product copies scheduled differently, the x block's t*y/t*z kept with `fst` where retail stores and reloads, one `add esp` before `fcomp`. Round 7 (2026-12-07): named t*y/t*z locals (555..1535) and uniform groupings of the inline multiply's sums (2543..2963) are worse; the four sums are a declaration-count tie-break ([MORPHBASTARDMODIFIER](MORPHBASTARDMODIFIER.md#controllerangles)). |
| 17 | `0x0044b200` | MainDlg::HandleEvent | src/krusty2/dlgprocs.cpp:171 | 972/5292 | low, emu case main_dlg_handle_event agrees | merged into the unit (0.992) | 130 | 1381/1381 insns, 11 masked diffs. The frame is retail's 0x6c4 since the profile-delete buffers moved into their block (2026-12-07); left: retail's `edi = 1` in the MenuSingle branch and one `repe cmpsd` test's operands ([DIALOGPROCS.md](DIALOGPROCS.md#maindlghandleevent)). |
| 18 | `0x004210f0` | BikeRace::WriteRelativePositions | src/krusty2/bikerace.cpp | 466/2960 strict | low, emu 0/600 differ | yes, the unit (0.981) | 126 | The same 35 calls as retail, in its order (the out-of-line Vector3 constructor, dot, scale and operator+/- helpers). Not register choice and scheduling (linked census, 2026-12-07: 875 instructions against 885): at the four Scale sites (retail +0x15a, +0x43a, +0x6ce, +0x9c3) ours passes the FastInvSqrt (0x460c00) result in that call's spent argument slot (`fstp [esp]`) where retail spills, reloads and pushes it, and retail keeps the quotient on the x87 stack for `fcomp st(1)` (+0x7d3). |
| 19 | `0x004e4d10` | RaceSound::RefillStream | src/krusty2/racesnd.cpp | 806/2038 | low | yes, in its unit (0.978) | 123 | 605/603 insns: one `field_0x18 = rest` store cross-jumped in retail, and the looping path's half kept in ebp. |
| 20 | `0x0048b100` | VisualCue::Tick | src/krusty2/Krusty3DObjects.cpp:292 | 268/2816 | low | yes, same file (0.932) | 121 | Not register allocation only (linked census, 2026-12-07: 739 instructions against 752, the same 16 calls): retail gives the first hide, case 2/3's onTrack hide and case 4's hide their own `return 1` epilogues (+0x58..+0x63, +0x9e..+0xa9, +0xa5d..+0xa68), which VC6 merges into one block after the final epilogue (ours +0xac4); VC6 caches 0 in ebx to test `hasFinished` as `cmp byte, bl` (ours +0x57) where retail caches it in edi and tests through cl (+0x4b), and caches 1 in edi from ours +0x568 where retail uses immediates. With that test replaced by `== 2` (diagnostic, 2026-12-01) the body gives 2735/2796 with retail's three hide epilogues and tail merges. Every byte-test spelling tried keeps ebx ([KRUSTY3DOBJECTS](KRUSTY3DOBJECTS.md#visualcuetick)). |
| 21 | `0x004c69c0` | PCTextureMap::CreateSurface | src/krusty2/PCTexMap.cpp:293 | 455/2033 (2026-12-07; was 518, positional: the non-mip chain is 3 bytes longer) | low, emu 0/1600 differ (`texture_create_surface`, fpcw 0x27f and 0x7f) | yes, then the sample samples/render/TextureSurfaceCreate.cpp (0.957); now the unit | 121 | 557/579 insns aligned (was 555), same 32 calls and 34 stores. A format list per fallback case gives retail's mip chain; left: the non-mip chain's cross-jump keeps the 4444 case where retail keeps the 565 case ([PCTEXTUREMAP.md](PCTEXTUREMAP.md#createsurface)). |
| 22 | `0x004a70c0` | Character::AdvanceMotionInterpolated | src/krusty2/Motnctrl.cpp:699 | 160/3432 (2026-12-07; was 307/3333; aligned 765 of 958) | low | yes, src/krusty2/Motnctrl.cpp (0.905) | 121 | Frame 0x2d0 vs 0x2dc. Since the blend sums go into a pose, every call is retail's but the extrapolation's `delta * ffps`, which retail calls `operator*` 0x005015b0 for (+0x54c); `this` in edi vs esi, the motionStopped compare and the angle sequence ([MOTNCTRL.md](MOTNCTRL.md#advancemotioninterpolated)). |
| 23 | `0x0048eea0` | KrustyBike::UpdateRiderPose | src/krusty2/KrustyBike.cpp | 1396/2920 (was 609; aligned 740 -> 749 of 753) | low, emu 0/1200 differ | yes, same file (0.971) | 117 | Frame 0x50 exact. Tail merging of the head-turn arms differs (retail keeps the - side's retarget copy and the + side's hold block). The trick-chain polarity and the pending-trick block are fixed: per-case StartAltTrick calls and the advance in both arms (2026-12-19). |
| 24 | `0x0042fd80` | CarProcedural::Tick | src/krusty2/CarProcedural.cpp:304 | 2840/2909 (was 604) | med, emu 0/800 differ | yes, src/krusty2/CarProcedural.cpp (0.941) | 116 | 2909/2909 B, 771/782 insns aligned, frame 0xdc and slots equal. Fixed (docs/CARPROCEDURAL.md): min(max()) steering clamp, one look/up axis pair shared by the body and the wheels, the sensor frame written out as ObjectPlacement writes it (operator[] cross), `target` per component. Left: 11 positional insns, x87 operand order in the `back` normalisation/blend and the flat-axis dot, two copy stores scheduled early. Round 7 (2026-12-07): about 30 forms, none kept; the dot's x order flips with unrelated edits (2842), so no form is singled out. |
| 25 | `0x004e7d60` | VCRInterface::Tick | src/krusty2/recorder.cpp:446 | 276/2448 | low | yes, same file (0.960) | 109 | 799/792 insns, same 62 calls and 24 stores; 54 masked diffs, slot order. |
| 26 | `0x004e9030` | ResourceManager::AddArchive | src/krusty2/ResourceManager.cpp:110 | 120/804 | low (resource_add_archive agrees) | yes, same file (0.991) | 103 | 265/266 insns, 5 diffs, all from retail homing `archive` in the `new` temporary's slot. |
| 27 | `0x004da7b0` | ProjectedShadow::Init (exact since 2026-12-19, [PROJECTEDSHADOW](PROJECTEDSHADOW.md#init)) | src/krusty2/ProjectedShadow.cpp:91 | 153/778 masked (link error in match_one); index 153/777 (masked) | low | yes, same file (0.992) | 94 | 239/239 insns, 4 masked diffs: register choice in the sprintf/QueryFlag set-up. |
| 28 | `0x00405190` | ApplyCollisionEvent @Bike | src/krusty2/Bike.cpp | 1771/2874 (2026-12-19; was 1758) | low: `bike_apply_collision_event` agrees (1200 runs, 0 differ) | yes, Bike.obj (not scored on 2026-11-29) | 89 | Frame 0xac equal; 673 against 676 instructions (strict census, 2026-12-07). Left: slot offsets, scheduling and the kind 0x3ea interpolation, where retail reads previousPoint again and copies it a second time and ours subtracts the copy formed once ([BIKE.md](BIKE.md#applycollisionevent)). Collision response with locals left uninitialised on purpose (provisional) and no differential case when triaged; `tools/emu_cases/bike_apply_collision_event.py` now covers every kind (0 of 1200 differ). |
| 29 | `0x004cf2a0` | DitherConvert | src/krusty2/Pixtrans.cpp:660 | 276/1759 | low | yes, same file (0.973) | 89 | 562/566 insns; ebp push placement and y-loop pointer set-up order. 2026-12-07: retail carries `output565 - output555` in edx across the y back edge, VC6 the next source row; about 100 forms (pointer orders, test placement, named and stepped row pointers) none closer (PIXTRANS.md). |
| 30 | `0x00426be0` | BoxTriangleQuery | src/krusty2/BoundingBoxTree.cpp:388 | 1542/2576 | low | yes, same file (1.000) | 83 | Linked masked score 1.000 (626/626). Min/max of the projections stay on the x87 stack in retail; frame slot offsets. |
| 31 | `0x004c3100` | PCJoystickDevice::ReadBufferedState | src/krusty2/PCInputDeviceType.cpp:309 ([INPUT_DEVICES](INPUT_DEVICES.md#identity-and-complete-extent-1)) | 699/1528 (1657 B with the tables, retail size; was 120/1641); index 699/1528 | low | yes, same file (0.915) | 76 | Counts equal since FilterAxisSpike returns the spike value from inside the `joystickFilter` test (`return (... ) ? current : value;`) instead of assigning `value` (emu joystick_read_buffered_state 0/800; the behaviour test's 4520 records match). Left: in axis cases 0/1 the `mov reg,[edi]` load sits before the fld where retail loads after it, and the unfiltered arm re-reads `[edi]`. |
| 32 | `0x004f2340` | MultiPlayerDlg::SendStartMessage | src/krusty2/SelectGamePicProcs.cpp:374 | 942/2148 (was 934) | low | yes, src/krusty2/SelectGamePicProcs.cpp (0.964) | 73 | 582/580 insns, same calls and stores. The random grid draw now takes its key before reading the id, as retail does (the id load follows the rand() call), which closes that loop. Left: register allocation of the start block. Retail gives the racer total esi, bikes edi, riders ebx and names ebp, keeps bikes/riders across the loops and compares the total from its home `[esp+0x1c]` at the end; VC6 here gives the total ebp for the whole function (reloads after each loop), riders esi, names edi, bikes ebx. Copies, scope, NULL-initialised arrays, a separate count local and operand orders all coalesce to the same code. |
| 33 | `0x00517340` | Track::PlaceNear | src/krusty2/Track.cpp:597 | 102/1533 | med | yes, BikeAI.cpp (0.842) | 72 | 501/489 insns, frame 0x24 vs 0x20: VC6 gives the candidate list a frame slot and other registers; the out-of-memory exit sits inside the walk loop. Header: a differential run already found and fixed one argument-order bug here. |
| 34 | `0x004280e0` | TreeTreeQueryNodes | src/krusty2/BoundingBoxTree.cpp:653 | 450/2228 | low | yes, same file (0.929) | 71 | One constructor still expanded (43 calls vs 42) and the recursion tails are cross-jumped differently. |
| 36 | `0x0042a640` | SegmentSegmentDistance | src/krusty2/BoundingBoxTree.cpp:1091 | 73/1471 | low | yes, same file (0.948) | 70 | 462/468 insns, same 31 calls; retail homes floats in the dead d0/d1 argument slots (frame 0x60 vs 0x80). |
| 39 | `0x00457480` | EcoSystem::ReadEst | src/krusty2/EcoSystem.cpp:644 | 561/2629 | low | yes, src/krusty2/EcoSystem.cpp (0.989) | 62 | 13 diffs, all the constant 1 held in edi (VC6 zero/one-register over-cache, docs/compiler/ZERO_REGISTER.md). A fix would be compiler-only. |
| 41 | `0x004a5e40` | MotionManager::LoadVue | src/krusty2/Motnctrl.cpp:205 | 505/1090 | low | yes, src/krusty2/Motnctrl.cpp (0.990) | 58 | 301/301 insns, 5 masked diffs: a register permutation (ebx/ebp, esi/edi). |
| 44 | `0x004cdf10` | Halve8888 | src/krusty2/Pixtrans.cpp:41 | 101/628; index 110/636 (candidate 628) | low | yes, same file (0.954) | 53 | 194/196 insns, 12 masked diffs: the lower-row pointer is `top + stride` where retail biases it to the alpha byte. 2026-12-07: 18 more forms (lower-row pointers, block read orders, alpha locals), none closer (PIXTRANS.md). |
| 45 | `0x004fb8c0` | SetMatrixIn | src/krusty2/soultree.cpp:221 | 1075/1096; index 1075/1096 | low, emu 0/800 | yes, same file (0.971) | 2 | Same size, frame, calls and slots since delta is built with the Vec3 constructor (both transposes call 0x4fefb0); one `lea ecx,[esp+0x50] ; push ecx` scheduled two x87 instructions before retail's. |
| 46 | `0x00508bc0` | TerrainShadow::IsShadowVisible | src/krusty2/TerrainShadow.cpp:166 | 2749/3092 | low | yes, src/krusty2/TerrainShadow.cpp (0.984) | 51 | 823/824 insns, frame and slots match; 14 masked diffs: mode 1 right/up copy scheduling and push order around ProjectVertices. |
| 47 | `0x00481de0` | DrawableGridNode::WalkVisibilityQuadrants | src/krusty2/Griddraw.cpp:1556 | 73/1750 | low | yes, same file (0.733) | 50 | 499/500 insns but 248 masked diffs and the lowest linked score of the set (0.733): the depth switch and the size-16 path are laid out in another order; `coarse` in ebx in retail ([GRIDDRAW](GRIDDRAW.md#drawablegridnodewalkvisibilityquadrants)). |
| 49 | `0x004dbd30` | ProjectedShadow::Present | src/krusty2/ProjectedShadow.cpp:592 | 282/1432 | low | yes, same file (0.837) | 46 | Per-format row loops match in shape; register assignment of the clip fields differs and retail uses byte operations on field_0x94 for the format-9 constants. 2026-12-07: 8 forms of the constant block (key types, a `sumKey` local, result types), none closer ([MATCHING.md](#collisionpoint-and-projectedshadow)). |
| 52 | `0x0047caa0` | DrawableGridNodeSharedTextures::SelectTexture | src/krusty2/Grid1.cpp:92 | 213/1712; index 213/1728 | low | yes, same file (0.981) | 45 | Retail keeps a fourth ladder compare (`g * 4.0f` against detail at 0x47cb50) whose result nothing reads; the source's version folds. Reproducing it needs a no-op form ([GRID1](GRID1.md#selecttexture)). |
| 53 | `0x004f8220` | MPBikeRiderDlg::FillBikeRiderLists | src/krusty2/SelectGamePicProcs.cpp:2102 | 110/840 | low | yes, src/krusty2/SelectGamePicProcs.cpp (0.932) | 44 | 258/257 insns; zero register ebp vs edi, and `flags & 4` kept in a slot in retail. Web priority: retail ranks the bike index above `flags` and KrustyUI, VC6 here below both; neither `byModel` nor the zero web demotes it (diagnostics); 12 more forms flat or worse (2026-12-07, docs/SELECTGAMEPICPROCS.md). |
| 54 | `0x00427c10` | SegmentTriangleQuery | src/krusty2/BoundingBoxTree.cpp:559 | 943/1101; index 943/1101 | low | yes, same file (0.959 at 424 strict) | 41 | 352/352 insns; shared `return 1` and a `found` flag gave retail's ebp constant; only the entry copy of segment[1] is scheduled differently. |
| 55 | `0x004815e0` | DrawableGridNode::ComputeViewerDetail | src/krusty2/Griddraw.cpp:1347 | 64/1083 | low | yes, same file (0.887) | 41 | 308/314 insns; retail keeps both axis deltas on the x87 stack across the near/far branch ([GRIDDRAW](GRIDDRAW.md#drawablegridnodecomputeviewerdetail)). |
| 56 | `0x00435830` | CollisionObject::SetTransform | src/krusty2/CollisionObject.cpp:1168 | 890/1684 | med | yes, same file (0.833) | 40 | Hull case's inline 4x4 product: per-element term order differs from retail (131 masked diffs, 513/523 insns). 2026-11-28: the natural `a[i][k]*b[k][j]` spellings (flat sum, or the 3-term sum plus the fourth) give 658 and 574, either factor order. The source parenthesises each sum; `collision_set_transform` agrees bit for bit at 0x27f, 0x7f, 0x37f and 0xe7f (1200 runs, no ulp tolerance), so the difference is load order, not association. |
| 57 | `0x004bdc00` | SoundMemoryManager::LoaderThreadProc | src/krusty2/PCAudio.cpp:1152 | 91/483 | low | yes, same file (0.871) | 39 | Same calls, stores and branches (155/155 insns). Retail keeps audio in ebp and `&cs` in ebx; the candidate caches an import pointer in a register (2 `call reg` against 0). |
| 58 | `0x00483d40` | GridNode::IntersectSegment | src/krusty2/GridNode.cpp:177 | 626/4140 (was 165) | low | yes, same file (0.916) | 38 | Both bodies round with the inline-asm helper `FloatToIntFistp` ([INLINE_ASM](compiler/INLINE_ASM.md#inline-asm-float-to-int-helper)), so the ebp frame and the four `fistp [eax]` no longer differ, and make the same 9 calls in order. Aligned 1218 -> 1296/1387 from four forms read off the bytes: `while ((x += step) <= p1->x)` crossing loops, member-by-member copies of *p0/*p1, `children[index]` read at each use (FindLeaf's idiom), `cross[k] - Vec3(ix * cellSize, iy * cellSize, 0.0f)`. Left (linked census, 2026-12-07): allocation (retail keeps nx/ny in ebx/edi and p1 in edx per region, here p1 gets edi) and each axis's first-crossing test, which ours compares with `fcom [edi]` (+0x109, +0x2d2) where retail reloads p1 and compares a copy (+0x105, +0x2ca), its compare path jumping over the next test's reload (+0x113, +0x2d9): 22 jmps against 21 ([GRIDDRAW](GRIDDRAW.md#gridnodeintersectsegment)). Emu 0/800. |
| 59 | `0x005059d0` | Terrain::Load | src/krusty2/Terrain.cpp:135 | 894/2117 | low | yes, same file (0.985) | 37 | 627/628 insns; VC6 caches 3 in ebx where retail caches -1 after the palette branch. Header: about 80 forms tried. |
| 60 | `0x0050b080` | TextService::DrawTextInto | src/krusty2/TextService.cpp:119 | 530/890 | low | yes, same file (0.975) | 36 | 255/256 insns, 9 masked diffs: w and v trade esi and a stack slot. |
| 61 | `0x0050b400` | TextService::DrawText4444 | src/krusty2/TextService.cpp:176 | 398/758 | low | yes, same file (0.970) | 36 | 217/218 insns, 9 masked diffs: w and v trade esi and a stack slot. |
| 62 | `0x0050b700` | TextService::DrawText1555 | src/krusty2/TextService.cpp:228 | 398/758 | low | yes, same file (0.970) | 36 | Same shape and same difference as 0x0050b400. |
| 63 | `0x004738a0` | UIEditBox::Draw | src/krusty2/gameui.cpp:3680 | 76/973 | low (ui_edit_box_draw agrees) | yes, src/krusty2/gameui.cpp (0.877) | 36 | 306/310 insns, frame 0x38 vs 0x40; retail keeps the width and the redraw count in memory. |
| 64 | `0x00512990` | WriteTga | src/krusty2/Tgafile.cpp:742 | 581/1074 (was 418/1083) | low, emu tga_write 0/600 differ (fpcw 0x27f and 0x7f) | yes, same file (0.951) | 33 | same 22 calls, 1073/1074 bytes; the depths share one close-and-return tail as in retail, and the byte `descriptor` frees its slot for the pixels as in retail; left: the 24-bit and 565 column counters take ebx where retail keeps `file` there, so the file slot and the row offsets differ ([TGAFILE.md](TGAFILE.md#writetga)). |
| 65 | `0x00430b10` | CarProcedural::PositionAtTime | src/krusty2/CarProcedural.cpp:488 | 671/843 (2026-12-07; was 299/843) | low, emu 0/800 differ (`car_position_at_time`, fpcw 0x27f and 0x7f) | yes, src/krusty2/CarProcedural.cpp (0.934) | 33 | 257/266 insns aligned. The chord reads the positions through references and the second tangent indexes `pathKeys[next + 1]` (retail's addressing; `this` back in esi). Left: the last sum's operand order and the pop placement, both from `operator+`'s named form; the constructor form is exact with a slightly larger caller (inline budget, docs/CARPROCEDURAL.md). |
| 66 | `0x0050dad0` | ManagedTextureGroup::RepackWithPartialBlits | src/krusty2/TextureCache.cpp:509 | 4913/5020 | low, emu case texture_group_repack_partial agrees | yes, src/krusty2/TextureCache.cpp | 32 | 1597/1597 insns, equal size, 10 hunks: one `[esp+0x28] = ebx` store 17 instructions later than retail, two `mov ecx` / `fmul` pairs swapped, one push/load order ([TEXTUREMAPMANAGER.md](TEXTUREMAPMANAGER.md#repackwithpartialblits)). |
| 67 | `0x00519a20` | StatsOverlay::DrawStandings | src/krusty2/TrackOverlay.cpp:619 | 605/1004 | low | yes, same file (0.965) | 32 | 342/342 insns, same calls; 16 masked diffs. 2026-12-07: `this` and the view swap edi/ebp because the after-loop compare (retail has none) ranks `row` above `this`; every compare-free form (goto, flag, `diff` after the loop) gives 540/1012 with `this` held through the loop (docs/TRACKOVERLAY.md). |
| 68 | `0x004079c0` | LoadBike @Bike | src/krusty2/Bike.cpp | 6428/6745 | low | yes, Bike.cpp's own body (the Group1_KbBikeLoader forwarder linked at 0.987 until it was retired) | 32 | 1633/1633 insns, equal size, same 108 calls and 168 stores; spill homes and store scheduling of the string tables and Vec3 constants. |
| 69 | `0x0047d780` | DrawableGridNodeSharedTextures::BuildBlockTexture | src/krusty2/Grid1.cpp:484 | 228/1010 | low | yes, same file (0.871) | 31 | 322/319 insns, same calls; 71 masked diffs, slot order. 2026-12-07: retail forms the head source pointer before the `x & mask` test; written so, VC6 reshuffles the callee-saved registers (139-154), and the node fill's copy-back lever does not carry over (22 forms, [GRID1](GRID1.md#buildblocktexture)). |
| 70 | `0x00491d10` | FindPlacement @KrustyBike | src/krusty2/KrustyBike.cpp | 548/1296 | low | yes, same file (0.947) | 31 | 1264 vs 1296 B: the mode 2/3 normalise join and the case 0/4 call sit in different arms; 101 masked diffs. 2026-11-28: the raceMode test split into its own copy-and-return (retail's separate `lea ecx,[esi+0x10c]` block) 256; with a call per normalise arm 279; a call per arm alone 342 ([KRUSTYBIKE.md](KRUSTYBIKE.md#findplacement): 341). |
| 71 | `0x00486170` | GUIManager::CopyScreenToTexture | src/krusty2/GUIManager.cpp:537 | 284/896 | low, no emu case | yes, then the sample samples/ui/GuiScreenTexture.cpp (0.867); now the unit | 31 | 284/286 insns, frame 0xa4 vs 0xb0, zero-register placement. |
| 72 | `0x004cb330` | MeanTextureChannelDifference | src/krusty2/PCVideoCard.cpp:857 | 561/629 (2026-12-07; was 35/629) | low, emu 0/800 differ (`texture_channel_difference`, fpcw 0x27f and 0x7f) | yes (0.923) | 30 | 205/205 insns, equal size, same frame; only the set-up block's and the row latch's register colouring differ. The sums written as `total += (float)fabs((b * k) - (a * k))`, untyped lock results walked by typed pointers and `textureWidth` read in place (PCVIDEOCARD.md#display-surface-setup-and-pixel-comparison) ([PCVIDEOCARD](PCVIDEOCARD.md#meantexturechanneldifference)). |
| 73 | `0x004650e0` | FollowCamera::LoadCameraFile | src/krusty2/FollowCam.cpp:778 | 483/1014 | low | yes, same file (0.842) | 29 | Inline boundary: retail expands both side cross products (12 fmul, components in memory temporaries), the candidate expands one and calls for the other (19 calls against 18, 6 fmul); the frame is retail's 0x18c since the up vector is normalised in place (2026-12-07). docs/FOLLOW_CAMERA.md#followcamera-camera-file-loader: every inline spelling tried. |
| 75 | `0x004cab00` | PCVideoCard::ProbePartialTextureUploads | src/krusty2/PCVideoCard.cpp:656 | 425/1129 (2026-11-28; was 423) | low, emu 0/600 differ (`pcvideocard_probe_partial_uploads`) | yes, same file (0.826) | 28 | 353/352 insns but 117 masked diffs: `this`/texture slots swapped, first texture cached in ebx, CreateTextureSurface success arm after the `ret` ([PCVIDEOCARD](PCVIDEOCARD.md#pcvideocardprobepartialtextureuploads)). |
| 79 | `0x00406ae0` | SelectRiderPose @Bike | src/krusty2/Bike.cpp | 2381/2396 (was 107/2436) | med, emu case bike_select_rider_pose (clean for in-table steer) | yes, Bike.obj (not scored on 2026-11-29) | 23 | Retail has an ebp frame and three inline-asm `fistp`, and repeats each clamp per branch (59 vs 68 jcc, 2 vs 5 calls, +0x65c stores 16 vs 20). Now rounds with the inline-asm helper `FloatToIntFistp` ([INLINE_ASM](compiler/INLINE_ASM.md#inline-asm-float-to-int-helper)): 827/2396, aligned 405/607; linked 0.712 / 0.694. Since then 2381/2396, the repeated clamps included ([BIKE.md](BIKE.md#selectriderpose)). |
| 80 | `0x0041f1d0` | BikeRace::NextCameraTarget | src/krusty2/bikerace.cpp | 313/887 strict | low, emu 0/600 differ | yes, the unit (0.829) | 23 | Retail has three expanded copies of the 0x0041eb20 call path (4 calls vs 3) and keeps 0 in edx from the first instruction. |
| 81 | `0x004570a0` | Vegetation::GetCollisionObject | src/krusty2/EcoSystem.cpp | 103/386 | low | yes, same file (0.896) | 23 | 120/121 insns, same calls and stores; retail reloads the definition-table entry into edi after the object lookup, VC6 merges the two lookups in every spelling tried (13 more on 2026-12-07, docs/ECOSYSTEM.md#vegetation-collision-object-placement). |
| 82 | `0x004049d0` | BackgroundImage::GetDc | src/krusty2/BackgroundImage.cpp:393 | 115/678 | low, emu case background_get_dc agrees | yes, same file (0.943) | 23 | 222/219 insns; VC6 caches 0 in edi where retail stores immediates (docs/compiler/ZERO_REGISTER.md). |
| 83 | `0x004c7b40` | PCTextureMap::CopyRectTo | src/krusty2/PCTexMap.cpp:786 | 402/750 (2026-12-07; was 364 with volatile reads) | low, emu 0/1600 differ (`texture_copy_rect_to`, fpcw 0x27f and 0x7f); native 72,899 scenarios match | yes, then the sample samples/render/TextureRectCopy.cpp (0.887); now the unit | 21 | 199/232 insns aligned, 746 B, frame 0x10c as retail. A walking source pointer gives retail's 16-bit loop (destination WORD first, no volatile) and a `from - left` row pointer its 8-bit setup. Left: `top`/`bottom` registers swapped, and the 8-bit loop spills `left - to` where retail spills the row pointer ([PCTEXTUREMAP.md](PCTEXTUREMAP.md#source-form-and-access-order)). |
| 84 | `0x004e6f80` | RecorderWorkerThread | src/krusty2/recorder.cpp:28 | 2100/2148 | low | yes, same file (0.996) | 18 | 618/618 instructions and the same calls; R, spills only (linked census, 2026-12-07): 4 instructions differ with registers and frame offsets masked, around 0x4e719b. `name` and `headerSize` trade frame slots and edi (ours reloads `name` at the join, +0x226), and ours forms the strcpy's destination before the `repne scasb` (+0x22f). Case 1's `goto opened` gives retail's jump into case 2's tail, so the cross-jump no longer differs. |
| 86 | `0x004b6710` | Overlay::RestoreRect | src/krusty2/overlay.cpp:274 | 105/365 | low, emu case overlay_restore_rect (clean) | yes, same file (0.838) | 13 | 132/133 insns; retail keeps `whole` and the byte count on the stack, the destination in ebp. |
| 87 | `0x00407440` | UpdateRiderPose @Bike | src/krusty2/Bike.cpp | 188/485 | low, emu case bike_update_rider_pose (clean) | yes, Bike.obj (not scored on 2026-11-29) | 12 | 133/135 insns; retail keeps a dead `cnt += 2` store that VC6 drops from the source, and swaps the idx/next/step/cnt registers. Reproducing the dead store would be compiler-only. |
| 88 | `0x00509aa0` | TerrainShadow::BuildShadowVertices | src/krusty2/TerrainShadow.cpp:327 | 1781/1788 (2026-12-02; was 296) | low, emu 0/800 differ (`terrain_shadow_slot30`, fpcw 0x27f and 0x7f) | yes, src/krusty2/TerrainShadow.cpp | 3 | Rounds with the inline-asm helper `FloatToIntFistp` ([INLINE_ASM](compiler/INLINE_ASM.md#inline-asm-float-to-int-helper)). Takes the exact D3DIM twin's shape (indexed outcode loop, corners used in place, `k <= count - 3`) plus two forms read off retail. The vertex-buffer test wraps the cell body instead of `continue`, so an empty cell reaches retail's `vertexCount == 0x300` check. The test and the transform's count go through a `GridNodeDrawData* data` local while the vertex argument reads `cell->data->vertexBuffer`: retail compares `[eax + 0x134]` with edi in place, keeps data in eax for the count and reloads `[eax + 0x134]` in each arm. Read through one path (or with the local for the test only, test + vertices, or all three), VC6 keeps the pointer in ecx from the test, 10 bytes short. Left: retail pairs outcodes[c1] & outcodes[c2] and tests c0, the build pairs c0 & c1 and tests c2; no operand order, grouping, `vertexBase + c`, unsigned types, `!= 0` or i0..i2 locals (830-837 strict) moves it. 515/518 insns aligned, same size. |
| 89 | `0x004db8c0` | ProjectedShadow::RenderShadow | src/krusty2/ProjectedShadow.cpp:509 | 159/1136 (2026-12-07; was 35/1204) | low | yes, same file (0.738) | 11 | Both bodies round with the inline-asm helper `FloatToIntFistp` ([INLINE_ASM](compiler/INLINE_ASM.md#inline-asm-float-to-int-helper)), so the ebp frame and the two `fistp [eax]` no longer differ, and make the same 8 calls (6 direct, 2 virtual) in order; aligned 197/375 (`match_one.py`). Left (linked census, 2026-12-07): retail re-evaluates the vertex address for the .y rounding after the asm block (+0x29e..+0x2b8) and forms the j loop's vertex after the four clipRect updates (+0x35e..+0x378), where ours names the vertex pointer once at the top of each loop (+0x2a3, +0x323..+0x33c); ours has 6 jmps, retail 4. |
| 91 | `0x004dc2b0` | ProjectedShadow::TintCasterVertices | src/krusty2/ProjectedShadow.cpp:681 | 101/403 | low | yes, same file (0.774) | 3 | Inline-asm `fistp` and ebp frame in retail; 143 vs 121 insns. Now rounds with the inline-asm helper `FloatToIntFistp` ([INLINE_ASM](compiler/INLINE_ASM.md#inline-asm-float-to-int-helper)): 350/352, aligned 119/121; linked 1.000 / 0.983. |
| 92 | `0x0052a940` | SimulateFrame @Vehicle | src/krusty2/Vehicle.cpp | 3229/3254 | low | yes, same file (0.998) | 2 | 948/948 insns, equal size, 8 diffs: the lift tilt-axis arm sits after the Rotate(k) arm in retail, and prevSpeed loads before the wheel-count store. [VEHICLE.md](VEHICLE.md#simulateframe): 30 control-flow forms tried. |

The number after the linked source is the linked masked score from `linked_accuracy.py`.

### Top 15: next steps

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
   the top of one arm of each byte lerp (MATCHING's bool-in-bl lever,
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
   `TrackGame* game = LpGame;` read only by the `testKey &&
   debugOverlay` guard, with `LpGame->` everywhere else. That one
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
   Exact since 2026-12-19: the last 10 bytes, the girlOffset.z copy store at
   +0x98d, follow the arch scale written `(finishProbe.width /
   arch->modelWidth) * 1.111f` (BIKERACE.md#create); box offset spellings,
   statement orders around atan2, the 720 declaration orders of the girl
   block's vectors and 0..12 prepended typedefs had left it in place.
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
    Not a matching priority: what remains is slot offsets, scheduling and the
    second previousPoint copy of the kind 0x3ea interpolation (row 28). It was
    listed for gameplay risk (collision response, locals left uninitialised on
    purpose, not scored by `linked_accuracy` on 2026-11-29). Done since the
    triage:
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

15. **0x004da7b0 ProjectedShadow::Init** (153/778 masked). Exact since
    2026-12-19 ([PROJECTEDSHADOW.md](PROJECTEDSHADOW.md#init)): the render
    target cast in place instead of an inline accessor, the saved fields in
    restore order and a goto to the shared failure tail.

### Not worth another attempt under the current rules

- Zero/one-register over-caching (docs/compiler/ZERO_REGISTER.md): 0x00457480,
  0x005059d0, 0x004049d0. A fix would be a compiler-only form.
- Retail keeps dead code the optimiser removes from the source: 0x00407440
  (dead `cnt += 2`), 0x0047caa0 (unread fourth compare).
- Documented dead ends: 0x0044b200 (array slot sharing only under /GX-),
  0x0046a920 (unreferenced 0x80-byte local; the cross-jump, loop-counter, x87
  and constant-register differences the census found on 2026-12-07 are row
  14's).

### Coverage gaps

Every linked nonexact body is now mentioned by a differential emulation case (2026-11-29; the last five are listed in the census above). 0x00448560, 0x004a2560 and 0x00478570 have no case but are exact in the linked build.

`match_one.py` could not link 0x004db8c0, 0x004dc2b0 and 0x00483d40 (unresolved
rounding helper; they now use `FloatToIntFistp`), nor 0x004da7b0 (one unresolved
symbol); their table scores are masked.

## Nonexact behaviour proof

`tools/nonexact_proof.py` checks the behaviour proof that an accepted near miss
needs ([ROADMAP.md](ROADMAP.md), "Accepted near miss", item 4): the body's emu
case passes at fpcw 0x27f and 0x7f with at least 800 cases, every probe
address is reached, and a planted mutation is caught. It runs every case that
covers a nonexact linked body with `tools/emu_diff.py`'s machinery and writes
`work/nonexact-proof/report.{json,md}` (ignored).

```bash
export VC6_ROOT=... MCM2_EXE=... PYTHONPATH=.      # Git Bash: also MSYS_NO_PATHCONV=1
python tools/build_game.py -j 3
python tools/linked_accuracy.py --retail "$MCM2_EXE" --build work/game-build/build-XXXX --strict --out work/la
python tools/nonexact_proof.py --report work/la/report.json --build work/game-build/build-XXXX -j 4
python tools/nonexact_proof.py --only 0x00461e60 -n 100 --min-cases 100   # one row, quick
```

Without `--report` the tool scores the build itself (`linked_accuracy`'s
`score_build`, strict). The candidates are always the build's objects
(`objects/<case SOURCE>.obj`), so the proof tests what the census scored. The
exit code is 0 only when every row with a case has a proof; rows without a
case fail the run unless `--allow-missing` is given. `--mutants 0` skips the
mutation step (the rows then fail that check).

### Rows

A row is a census body with a strict score below 1.0 and a retail extent of at
least `--min-size` bytes (32, as the census). The census names one linked
symbol per retail VA; when it followed a forwarder (`via`), the scored body is
the last `via` symbol.

### Which case covers a row

A case module in `tools/emu_cases` covers a row when:

1. **entry**: its `RETAIL_VA` is the row's VA. The candidate run starts in the
   body.
2. **callee**: the row's symbol, or another name the linker put at the same
   address (the map's aliases), is in its `PREFER_OBJECT`. The candidate run
   calls the object's copy of the body and the retail run calls retail's. The
   LightManager workers (0x0049e6b0, 0x0049f1c0, 0x0049f8d0) are covered this
   way by `grid_light_vertices`.
3. **override**: `config/nonexact_proof.json` lists it for the row.

A case whose `PROBES` name the body but which calls it through a binding does
not cover it: both runs execute retail's copy there (`character_slot7` probes
RotatePose 0x004a7dc0 that way; `rotate_pose` is RotatePose's case).

The optional config file holds row overrides and case attributes:

```json
{
  "rows": {"0x004a7dc0": {"cases": [{"case": "name", "symbol": "?Body@@...", "note": "why"}],
                          "exclude": ["stale_case"], "note": "why"}},
  "cases": {"segment_triangle_query": {"attributes": {"SET_FLAG": true}, "note": "why"}}
}
```

Attributes are set on the loaded module before it runs, as
`tests/test_emu_diff.py` does for its clean configurations; the report lists
them in the row's notes.

Before running, the tool checks that the case tests the census's body:

- the case's `SOURCE` object has the row's object name (the map's object for
  the scored symbol);
- the body symbol the case runs (`SYMBOL`, or the `PREFER_OBJECT` name) sits at
  the row's linked address in the build's map. BoxCapsuleOverlap's `Vec3` and
  `CollisionVec3` names are both linked at one address, so either name is the
  body;
- the symbol is placed from the object, not resolved to a retail VA through a
  binding (that would compare retail with retail);
- the candidate's copy of the body executes in the traced runs, and a callee
  row's retail entry is reached in a retail run.

### Runs

Each case runs as `emu_diff.run_diff` runs it: `cases(random.Random(seed), n)`,
per-run seed `(seed, index)`, the case's stubs, replay settings and
`FLOAT_ULPS` tolerance, at every control word the case declares (`FPCWS`,
default 0x27f and 0x7f; extra control words are run and must agree too).
`-n 800` is passed and at least `--min-cases` (800) cases are required at 0x27f
and 0x7f. The result reproduces with
`python tools/emu_diff.py CASE -n 800 --object OBJ`.

A case that leaves out 0x27f or 0x7f is respected and recorded. The gap passes
only when neither the retail body nor any code the candidate placed from its
object has an x87 instruction: retail callees run in both runs, so only the
body and the object's own helpers can make the control word matter. The
integer-only cases (`FPCWS = (0x027f,)   # integer only`) pass that way.

Every declared `PROBES` address must be reached by at least one retail run (all
control words together). Retail runs that fault or hit the instruction limit
are reported as notes: a fault that both bodies reproduce counts as agreement
in emu_diff, and usually means the inputs were incomplete.

**Faults at another frame depth.** When both bodies fault on an input, the
registers emu_diff records at the fault still depend on the frame layout: ESP,
and EAX or EDX when they hold an address in the frame, sit lower in the body
with more locals. If the entry prologues reserve different locals (`sub esp, N`
after an optional `push ebp; mov ebp, esp`, `mov eax, N; call __chkstk`, or
`push ecx` for four bytes), such a run counts as agreement (`ff` in the table,
with a note "agrees; both fault, frame-relative registers differ by the frame
delta") only when all of these hold:

- both runs fault with the same fault;
- the call log, the written memory, the saved registers and the x87 top are
  equal;
- ESP differs by exactly the locals delta (candidate minus retail);
- EAX and EDX are equal or differ by that same delta.

Anything else stays a mismatch: a run that returns, another fault or side
effect, or a register difference that is not the frame delta. Track::PlaceNear
is the example ([MATCHING.md](#far-near-miss-triage)): on the links input
`[[1],[2,2],[]]` with `fail_at=8` both bodies fault after the same calls and
writes, and ESP and EAX differ by 4, the candidate's 0x24 bytes of locals
against retail's 0x20. Only the entry body's prologue is read: when the frames
also differ elsewhere (a callee row's body, a register save), the ESP
difference is not the locals delta and the run stays a mismatch.

**Runs past the instruction limit.** When an input keeps both bodies running
past the case's instruction limit (`MAX_INSNS`, 20M by default), each stops at
another point of its loop, because the two compilations take different numbers
of instructions per iteration. Such a run counts as agreement (`lp`, with a
note) when both runs stop at the limit and the shorter call log, which must be
nonempty, is a prefix of the longer one: the same calls with the same arguments
and pointees, up to the cut-off. Registers and written memory at the cut-off
are not compared, so a difference that never reaches a call goes unseen on
that input. A body that returns where the other runs on, or calls that diverge
before the cut-off, stay a mismatch. SimulateLookAhead is the example: one
input at 0x27f (kb_look_ahead case 482) keeps both bodies looping. At 20M
instructions retail has made 48713 calls and the candidate 48753; at 200M,
488027 and 488389. Each time retail's log is a prefix of the candidate's.
DrawText4444 and DrawText1555 have two inputs (cases 112 and 512 of
overlay_draw_text_4444/_1555) that stop at the cases' 60M limit with
identical call logs. Given 600M instructions they return, with outcomes
identical to retail's (4444 case 512 and 1555 case 112, checked at 0x27f). A
larger `MAX_INSNS` in those cases would compare them in full.

`tools/emu_diff.py` itself still reports both kinds of run as differences.

### WriteListing and ReadAnimations

`eco_write_listing` covers EcoSystem::WriteListing 0x00458da0. fopen,
FilePrintf and fclose are stubs: FilePrintf notes its raw argument words and
formats `%i` and `%f` into a sink (a model after the MSVC CRT source), and
fclose notes the sink, so the listing is compared byte for byte. strncpy,
strrchr and the definitions' RadiusForParameter and HeightForParameter run
natively. The inputs have short names and names the body cuts at 0x103
characters (the last dot inside or past the cut), failed opens, 0, negative
or up to 12 objects with 16-bit coordinate extremes and parameter bytes
either side of 0x80, and g_EcoSystem's unitsPerCoordinate from the same
object or another. The row is a proof: none of the 800 cases differs at
either control word, the 5 probes are reached and the first mutant (an
inverted branch) is caught.

`scene_read_animations` covers Scene::ReadAnimations 0x004edfe0 in replay
mode. The scene's ParameterBlock is a model of the section-table lookups over
the case's sections (a failed SelectSection keeps the lines it had). sprintf,
new, LogParameter and LogMessage are modelled and noted; strtok, atoi, atof,
_stricmp and _strnicmp are modelled; strcspn, strncpy, strrchr and strstr run
natively, and ReadVector and ReadSoundSettings run as part of the body. The
constructors, Load, CarProcedural::Create, CreateFollowing, OpenArchiveFile,
ResolveSltPath and the model-node calls are replayed with the models the case
describes. 45% of the cases plant one failure. The 52 probes, all reached,
mark the failure exits, the procedural and key-framed paths, motions and
sequences, sounds and random sets. The case lists the inputs it leaves out and
the branches no single instruction marks.

ReadAnimations differs from retail. For a procedural entry whose SLT value
keeps L >= 0x100 characters (GetString keeps at most 0x104),
`sprintf(sltPath, "%s\\%s", "Res", file)` (retail 0x004ee4b3) writes
4 + L + 1 bytes into the 0x104-byte sltPath. Retail's frame holds vuePath
next (esp+0xaf4 and esp+0xbf8 after `sub esp, 0xcfc`), so CarProcedural's
Create (vtable slot 27, called at 0x004ee7f9) is handed characters 0x100 to
L - 1 of the name as the VUE file, "" for L = 0x100. The candidate's frame
holds list there (sltPath esp+0xa70, list esp+0xb74, vuePath esp+0xbf8);
list is written before it is read, and the candidate's Create is handed the
opened VUE name. With seed 1, 75 of the 800 cases differ at each control
word, each first at that Create; the probes are reached and the first mutant
is caught, so the row fails only on the difference. With the case attribute
`LONG_SLT = False` (no SLT name near 0x100 characters), which
`config/nonexact_proof.json` sets with that reason, the row passes every
check: none of the 800 cases differs at either control word. The difference
is the frame-slot order of a near miss (diagnosis R), seen only through
retail's own overflow. `tests/test_emu_diff.py` runs the case that way and
checks that the long names still differ, so it fails once the frames agree.

### Planted mutation

The mutation shows that the case can see a wrong answer from this body: its
inputs reach the mutated code, and the comparison sees the effect. It is
generic and deterministic, needs no source edit and tests the linked object's
code itself.

**Operators.** A mutant changes one instruction of the candidate's placed copy
of the body (never a relocated field), in place and at the same length:

| class | change | encoding |
|---|---|---|
| `branch2`, `branch1` | a conditional jump inverted (`je` to `jne`, `jl` to `jge`, ...) | opcode bit 0 (short `7x`, near `0F 8x`) |
| `x87` | `fadd` to `fmul`, `fsub` to `fsubr`, `fdiv` to `fdivr` (and back) | ModRM bit 3 of `D8`/`DC`/`DE` and memory `DA` with reg 0, 1, 4-7 |
| `int` | integer `add` to `sub` (and back) | `00`-`05` to `28`-`2D`; `80`/`81`/`83` reg 0 to 5 |
| `cmp` | a compare immediate's low bit flipped (`cmp eax, 5` to `cmp eax, 4`) | last immediate byte |
| `store` | a store immediate's low bit flipped (`mov [esi+4], 1` to `0`) | last immediate byte |
| `disp` | a memory operand moved one dword field (`[esi+0x20]` to `[esi+0x24]`) | 8-bit displacement, bit 2 |

Instructions that use esp (stack adjustment) and, in an ebp-framed body, ebp
are left alone, as are stores to the frame and stack-slot operands. `disp`
comes last; it is there for bodies that only move data and call helpers
(RotatePose 0x004a7dc0 has no site of the other classes).

**Sites.** The unmutated candidate runs the first `--trace-cases` (32) cases at
the case's first control word with a block hook over the body and a code hook
on each conditional jump, which records the direction from EFLAGS. Only
executed sites are eligible; a site that never runs cannot be caught and would
only measure dead code. A branch seen both taken and not taken is `branch2`
(an input-dependent decision), one seen one way is `branch1`. The plan takes
the middle site (by address) of each class in the order `branch2`, `x87`,
`int`, `cmp`, `branch1`, `store`, `disp`, then further sites round robin, up
to `--mutants` (3) attempts.

**Catching.** A mutant replays the proof's inputs in the proof's order and
stops at the first input whose outcome differs from retail under the case's
own rules (status, EAX/ST0, ESP, saved registers, call log, written memory,
`FLOAT_ULPS`). Inputs where the unmutated candidate already differs are
skipped. Retail outcomes are kept as digests from the proof runs and rerun
only to describe or tolerance-check a difference. A mutant that loops runs
into the case's instruction limit, which is a difference too.

**Limits.**

- Equivalent mutants exist. ShadowFillTriangle's span fill tests the pointer's
  alignment (`test dl, 2; je`) to write the first pixel alone; inverted, the
  pixel goes out inside a dword and the buffer is the same. The ladder then
  tries the next class (there, `add eax, edi` to `sub`, caught on the 7th
  input). A row fails the check only when every attempt is equivalent or
  invisible to the case.
- A caught mutant shows that the inputs reach one site and that its effect is
  compared. It does not measure how much of the input space the case covers;
  the probes and the 800 cases at both control words do that part.
- Sites come from the traced cases only, so code that only later inputs reach
  is not mutated.
- The x87 operators can be equivalent on special values (`2 + 2` and `2 * 2`);
  the inputs decide.

### Report

`work/nonexact-proof/report.json` holds, per nonexact row: VA, symbol, object,
retail size, strict score, and per covering case: how it covers the row, runs
and mismatches per control word, retail faults, probes declared/reached and
the unreached ones, the retail entry hits, x87 counts, the trace (runs,
executed instructions, branches seen both ways), the mutation attempts (site,
operator, caught at which input, runs) and the verdict with its reasons and
notes. A row is **proof** when one covering case passes every check and no
covering case sees a difference, **fails** otherwise, and **no case** when
nothing covers it. `work/nonexact-proof/report.md` is the same as a table with
the failures, notes and uncovered rows listed after it.

## Physics reconstruction and verification

The physics sources include verified implementations and unfinished candidates.
The same readable C++ is retained while those two claims stay separate.

### Reviewed wave-4 slice

Authentic VC6 SP3, profile `vc6_o2_ml`, reproduces all bytes for 48 cases
(47 distinct retail address/extent pairs) in:

- `src/krusty2/VisibilityQuadTree.cpp`: 16 cases.
- `src/krusty2/NormalDistribution.cpp`: 6 cases.
- `src/krusty2/Nulls.cpp`: 6 cases.
- `src/krusty2/Particles.cpp`: 6 cases.
- `src/krusty2/Spheres.cpp`: 14 cases.

Every relocation is resolved by the adjacent binding files; none is masked.
NullManager and SphereManager both reproduce the shared 19-byte slot-8 body,
so their two cases count as one retail function. This does not establish their
original source spelling or exclusive ownership of a shared address.

The review corrected the persistent collision-tree pointer versus the active
traversal pointer, NormalDistribution's malloc-style debug allocation call,
and the two missing slot-8 overrides. Particle update flags now have provisional
names describing the decoded operations. Readability changes preserve codegen.
[The binding evidence](#wave-4-binding-evidence) follows the reproduction
command; the units' attribution is in
[UNITS.md](UNITS.md#physics-unit-evidence).

Reproduce only the reviewed slice after private-input setup:

```bash
python tools/run_physics_samples.py --strict \
  --source src/krusty2/VisibilityQuadTree.cpp \
  --source src/krusty2/NormalDistribution.cpp \
  --source src/krusty2/Nulls.cpp \
  --source src/krusty2/Particles.cpp \
  --source src/krusty2/Spheres.cpp \
  --vc6-root "$VC6_ROOT" --exe "$MCM2_EXE"
```

#### Wave-4 binding evidence

The bindings record observed destinations; the semantic names stay
provisional. Calls to GameObject's constructor, destructor and slot 8, to the
allocator and to QuadTree's Reset, Init, EndQuery and node lifetime functions
agree with those functions' own reconstructions.

- NormalDistribution: the initializer and the shutdown wrapper use the same
  object at `0x006886e8`. The initializer passes resolution 100 to the
  constructor `0x004affc0`, and atexit registers `0x004affb0`, which jumps to
  the destructor `0x004b0050`. The constructor's call at `0x004affda` goes to
  DebugMalloc `0x004a2e20`, not to the placement `operator new` entry
  `0x004a3010`. The polynomial constants and the source-path literal were
  checked against their data bytes; `atexit` and `__ftol` are CRT routines.
- NullManager: the initializer allocates `0x418` bytes, calls the
  constructor and writes the result at `0x006886f0`. RTTI identifies the table
  `0x0055549c` and its non-inherited slot 8 `0x00462e30`, a 19-byte body that
  calls GameObject slot 8 `0x004692f0` and returns the saved `this` (the
  linker keeps one copy for ArrowManager, FogOff, NullManager and
  SphereManager). The
  initializer's EH stub `0x0054c674` loads FuncInfo `0x00562350` (magic
  `0x19930520`).
- ParticleManager: RTTI table `0x00555d10`; the destructor's EH stub
  `0x0054c9a8` loads FuncInfo `0x00562628`. The update reads the context
  pointer `0x0056e26c` and tests its `+0x1c4` flag before it scales the time
  step by the `1000.0f` literal at `0x00550f44`. Create fills the quad indices
  as `indices[i * 6 + k] = i * 4 + c`; a loop over the index position, or a
  named `v = i * 4`, changes VC6's strength reduction.
- SphereManager: RTTI identifies the table `0x005581d8` and the same shared
  slot 8 `0x00462e30`. The initializer allocates `0x418` bytes, passes 1 to
  the constructor and writes the result at `0x00689f1c`; its EH stub
  `0x0054e524` loads FuncInfo `0x00563b88` (magic `0x19930520`). The four
  initializer thunks select the bodies `0x00504a30`, `0x00504a80`,
  `0x00504ad0` and `0x00504b20`, which write zero, X, Y and Z to `0x00689f30`,
  `0x00689f40`, `0x00689f50` and `0x00689f20`; those writes tell the unit's
  constants from same-named constants in other units.
- VisibilityQuadTree: RTTI/COL records give QuadTree's table `0x0055763c`,
  VisibilityQuadTree's `0x00558dfc` at offset zero, its GameObject table
  `0x00558d8c` at `0x874` and the node table `0x00558e08`; the constructor's
  stores at `0x0052d35f`, `0x0052d37d` and `0x0052d383` keep the subobjects
  apart, and the secondary deleting thunk adjusts `this` by `0x874`. The
  constructor stores `this` to `g_collisionQuadTree` `0x0068aba4` at
  `0x0052d389` and the destructor clears it at `0x0052d425`; Query installs
  its traversal in the separate `g_pQuadTree` `0x00689b78` at `0x0052d579`.
  The constructor initializes sixteen `0x20`-byte records from `0x0068a774`
  (the +8 cursor runs `0x0068a77c..0x0068a97c`). Slot 23 toggles the flags at
  `0x0068ab9c` and `0x0068aba0` and copies `0x220` bytes to the frozen camera
  `0x0068a968`; slot 12 reads that copy, stores the elapsed ticks at
  `0x0068ab88` and updates the timing record `0x0068ab90`. Literals checked:
  `0x00575a3c` (the source path), `0x0056a544` (`QuadTree`), `0x0056a5ac`
  (`Memory %d`) and `0x0056a594` (`PrepareGeometry %d %d`). The EH stubs
  `0x0054f108`, `0x0054f128` and `0x0054f154` load FuncInfo `0x005645d0`,
  `0x005645f8` and `0x00564620` for the constructor, the destructor and the
  node factory, then jump to `0x0053471a`. The clock helper `0x004bfa80` calls
  the imported timer; the statistic helpers `0x004cb6b0`/`0x004cb690` update
  and read the timing record; the line writers `0x00447fa0`/`0x00447f40` use
  the log's line indices, and `0x004a2d20` looks up a category string.
  DebugDraw reads the inverse scale `0x00689b74` and the clipper pointer
  `0x00575a98` and calls the box test `0x0052f570`; DrawBox uses the vertex
  pointer `0x0068a768`.
- VisibilityQuadTree's file statics, in `.CRT$XCU` order (entries 340-347):
  an empty static (`0x0052d2c0`/`0x0052d2d0`); the frozen camera, built by the
  PCCamera constructor `0x004bed80` with argument 1 and destroyed at exit by
  `0x004624d0` (`0x0052d2e0..0x0052d310`); the query timer `0x0068ab90`, a
  PeakHold of 5000 (`0x0052d320`/`0x0052d330`); the four vectors of
  `src/krusty2/Math3D.h` (`0x0052fdc0..0x0052fefb`); and a second empty static
  (`0x0052f080`/`0x0052f090`). All 18 initializer functions are exact.

#### VisibilityQuadTree matching notes

- Traverse `0x0052d610` (3027 bytes) is exact only inside its unit. Compiled
  alone, with only `src/krusty2/VisibilityQuadTree.h` or with the
  unit's includes, it is
  3022 bytes (2265 strict): VC6 cross-jumps the recursive-call tails of the
  near and far child, where retail keeps them apart. What in the rest of the
  unit prevents that is not bisected. The `VisitChild` helper loads the child
  into a local before the recursive call, so the object load comes before the
  argument pushes as in retail. `python tools/emu_diff.py visibility_traverse
  --compile -n 300` runs it against retail on random trees and cameras (600
  runs, 0 mismatches).
- CullQuad `0x0052f4d0` needs the per-component copy of its points; it
  forwards the unchanged receiver to CullPolygon
  ([VISIBILITYQUADTREE.md](VISIBILITYQUADTREE.md#visibility-call-connections)). ProjectPoint
  `0x0052f340` takes the camera first (viewport size at `+0x1a8`/`+0x1ac`) and
  the matrix second, and needs the 0x20-byte clip-point local
  (`VisibilityClipPoint`) for retail's frame size; ProjectVertices `0x0052f190`
  uses the same local.

### Reviewed wave-5 slice

A further 41 cases pass strict VC6 SP3 comparison under the same profile:

- `src/krusty2/D3DIMSoultreeShadow.cpp`: 16 cases, including the
  generated destructor core selected by its deleting wrapper.
- 25 cases of `src/krusty2/Terrain.cpp` covering global camera/timer
  initialization, owned-texture acquisition, and the height-range getter.

These two slices have adjacent reviewed bindings. The Terrain cases were the
`TerrainSupport.cpp` slice until it was merged into its unit, Terrain.cpp, on
2026-12-14 ([TERRAIN.md](TERRAIN.md#data)). Its timers reuse the canonical
PeakHold type, and the texture constructor arguments use TextureMapManager
pointers. The run below also compares the rest of Terrain.cpp: 69/72 strict
exact and no required failure, with Load, PrepareGeometry and QueryGround
partial ([NONEXACT.md](NONEXACT.md#terraincpp)).

```bash
python tools/run_physics_samples.py --strict \
  --source src/krusty2/D3DIMSoultreeShadow.cpp \
  --source src/krusty2/Terrain.cpp \
  --vc6-root "$VC6_ROOT" --exe "$MCM2_EXE"
```

Across the two reviewed slices there are 89 cases, or 88 unique retail
address/extent pairs. Full-corpus totals also include older targets and are
not additive to the calibration progress snapshot.

#### D3DIMSoultreeShadow binding evidence

RTTI identifies the primary tables `0x0055156c` (D3DIMSoultreeShadow) and
`0x005515ec` (ShadowReceiver), both at object offset zero. The constructor
calls the reconstructed GameObject constructor, installs its table, zeroes
seven fields and fills 3,000 shorts at `0x005995b8`
(`mov [eax],cx; add eax,2; inc ecx; cmp eax,0x0059ad28`). Attach calls
GameObject slot 8 and ProjectedShadow::AddReceiver `0x004daba0`, which grows
and appends to its receiver list at `+0x128`/`+0x12c` with its own
ProjectedShadow.cpp allocation. Slot 28 reads the texture size and stores the
reciprocal texel size at `0x0057efa4`; its `0.5f` and `1.0f` constants were
checked at `0x005507f4` and `0x00550748`. The deleting wrapper `0x00446890`
calls the 11-byte destructor `0x00508b70`, which writes the ShadowReceiver
table and tail-calls GameObject's destructor, like the inline `~ShadowReceiver`
at `0x004477c0`; the RTTI-backed wrapper and the decoded vptr writes and calls
support that binding, not the shared address. The four initializer thunks
select the bodies `0x004477e0`, `0x00447830`, `0x00447880` and `0x004478d0`,
whose writes put zero, X, Y and Z at `0x0057efa8`, `0x0057efb8`, `0x0057efc8`
and `0x0057ef98`.

### Wave-6 promoted slice

Four retail TUs moved from `samples/physics/` into `src/krusty2/`. The ownership
evidence is in [UNITS.md](UNITS.md#physics-unit-evidence) and the
binding evidence below the list. 169 cases pass strict VC6 SP3
comparison:

- `src/krusty2/CollisionObject.cpp`: 44 of 61 targets.
- `src/krusty2/Vehicle.cpp`: 57 of 77 targets at promotion; see the
  Vehicle/Bike round-out below for the current state (the shock pass `0x00529450` and
  the loader `0x00525e20` were added later).
- `src/krusty2/Bike.cpp`: 31 of 45 targets at promotion (`0x0040a520` added
  later as a partial).
- `src/krusty2/SoulTreePhysics.cpp`: 37 of 43 targets at promotion; see the
  SoulTreePhysics round-out below for the current state.

Three targets are `expect: "masked"` because one called constructor or helper has no
independent identity yet. The rest are documented `partial` code-generation
mismatches. `tools/propose_bindings.py` drafted the bindings from masked-exact
targets. A proposal was accepted only on independent evidence: a reviewed binding
elsewhere, the symbol's own matched target, RTTI tables and vptr writes, decoded
`__real` and string bytes, `__FILE__` text, relocation-free data bytes, matched `$E`
initializers, EH FuncInfo magic, imports, or a retail call target named by address
in the source. A symbol that is itself a target elsewhere is a conflict, never
fitted. That refusal found a case-order error that the masked check had accepted:
TestHullAgainst and TestModelAgainst had their capsule (3) and sphere (4) cases in
the opposite order to retail's jump table.

```bash
python tools/run_physics_samples.py --strict \
  --source src/krusty2/CollisionObject.cpp \
  --source src/krusty2/Vehicle.cpp \
  --source src/krusty2/Bike.cpp \
  --source src/krusty2/SoulTreePhysics.cpp \
  --vc6-root "$VC6_ROOT" --exe "$MCM2_EXE"
```

This run reports `169/226 strict exact` and exits nonzero. `--strict` counts the three
`masked` targets as required failures because they lack bindings. Those failures mark
incomplete evidence, not byte mismatches.

### Wave-7 D3DIMSoultree slice

Two more sources pass strict comparison:

- `src/krusty2/D3DIMSoultreeShadow.cpp` now passes 17 cases. Slot 14,
  `0x447540`, was added.
- `src/krusty2/D3DIMSoultreeMotnctrl.cpp` passes all 26 targets:
  the D3DIMSoultreeCharacter methods and the four vector `$E` pairs, with
  `D3DIMSoultreeMotnctrl.bindings.json`.
  - Slot 2 `0x445fc0` reads the node table through a reference to the member.
  - Slot 4 `0x446210` is exact once the field_0x3c enable is read inside
    each branch rather than into a local before the branch.
  - Slot 11 `0x445680` uses the `sltFile` member, not a local, for the .slt reader.
    Through a local, VC6 keeps the second argument in esi, spills the resource
    entry and grows the frame from 0x308 to 0x30c.

Of its bindings, the seven that `tools/propose_bindings.py` could not prove
were checked by hand. One of them is `_strupr` at `0x535d3d`; that CRT
identity is provisional.

```bash
python tools/run_physics_samples.py --strict \
  --source src/krusty2/D3DIMSoultreeShadow.cpp \
  --source src/krusty2/D3DIMSoultreeMotnctrl.cpp \
  --vc6-root "$VC6_ROOT" --exe "$MCM2_EXE"
```

### CollisionCharacter and ConstraintMethodCollisionModel

- `src/krusty2/CollisionCharacter.cpp` passes all 11 targets of its extent
  `0x4318d0..0x431da0`.
- `src/krusty2/ConstraintMethodCollisionModel.cpp` passes 21 targets: the
  unit's methods, callback and `$E` set, the shared bare `ret` `0x44d710`, and
  the divide `0x43c890` and rotation `0x43ca20` it defines last. Slot 11
  `0x43ba70` is exact with the refresh and the push-out as two `if`
  statements, the probe-loop locals declared in the ground-query block and
  parenthesised offset products.
- ApplyContactImpulse `0x43bdb0` stays a near miss (2515/2619), in its retail
  position in the unit (a `partial` target). It is
  fully decoded; the frame and slot order match.

```bash
python tools/run_physics_samples.py --strict \
  --source src/krusty2/CollisionCharacter.cpp \
  --source src/krusty2/ConstraintMethodCollisionModel.cpp \
  --vc6-root "$VC6_ROOT" --exe "$MCM2_EXE"
```

This run reports `32/33 strict exact` with no required failures.

#### ApplyContactImpulse `0x0043bdb0`: forms tried

[CONSTRAINTMETHODCOLLISIONMODEL.md](CONSTRAINTMETHODCOLLISIONMODEL.md#applycontactimpulse)
says what still differs (2515/2619).

- The latest pass, none above 2515: ConCrossParen for rB x normal, axisB x rB or
  wB x rB (2511, flips the dt * damping operand order); a named cross local
  (2515); wB read before vbLin (745); GetPositionIn before the velocity reads
  (2417); invMassB computed after termB (1024); plain ConDot for termB (1614);
  invMassB/termB initialised before invMassA (1068), between invMassA and
  axisA (1149), swapped (325), chained (337) or in an `if (!other)` else arm
  (1297); the transform through a `const Matrix4&` local (2515); rotate plus
  added translation row (1440). Zero to 60 prepended typedefs: 2515 at every
  count.
- An earlier pass: num and termA's dots with every grouping (inert once termB is
  grouped); every parenthesisation of the six products in vA's cross (64
  forms; the kept one is best, A=0 has fewer runs (10) but 2495); every
  parenthesisation of termB's two crosses, wB x rB and axisA x rl (64 forms
  each, all 2499 or lower).
- Earlier, without reaching those (about 35 forms): the dot product as a
  by-reference or by-value helper with every grouping of the three terms
  ((x+y)+z, flat, z+(x+y), (y+x)+z, x+(y+z), (x+z)+y, y+(x+z)), both argument
  orders, or written out with a named cross local; termB through a helper
  function (over the inline budget: the transform is then called out of
  line); the declaration and initialisation order of invMassB/termB and the
  denominator grouping; axisB as a declared-then-assigned local or folded into
  one expression; rA as a separate cA local (wrong frame); vB declared
  elsewhere; parenthesised products in the cross product (Math3D's form is
  also over the inline budget: J's scale is then called out of line).
- Earlier still: the cross product's term and operand order and the dot
  product's grouping and argument order (32 combinations through separate
  helpers) all compile to the same bytes. VC6 canonicalises them here, so the
  termB difference is not an operand-order choice. Also identical: termB's
  transform or either cross computed into float locals before the result is
  filled (the store-schedule lever of [OPERAND_ORDER.md](compiler/OPERAND_ORDER.md)
  section 1.3); with both
  crosses and the transform in that form the inline budget runs out (ConScale
  is called).

### CollisionPoint and ProjectedShadow

Both units moved from `samples/physics/` to `src/krusty2/`; every function of their
extents is exact, a near miss or excluded:

- `src/krusty2/CollisionPoint.cpp` ([COLLISIONPOINT.md](COLLISIONPOINT.md); with `CollisionPointCtor.h`, extent
  `0x43a1e0..0x43b320`) passes 17 targets. New: UpdateRelativeMotion `0x43a640`
  (header-shaped inline helpers whose constructor calls go out of line under the
  inline budget), CollisionRejectFrom `0x43b190` (moved from the former
  vector helpers unit) and slot 1 `0x43b240`. The
  sphere tests `0x43a1e0`/`0x43a270` stay exact in `src/krusty2/CollisionOverlap.cpp`
  (unit open). The contact merge `0x43aa30` is exact here too (its loop adds y through a
  pointer to the sum, so only y takes the load form in the mean, rule 6 of
  `docs/compiler/PATTERN_CORPUS.md`). The refresh `0x43ad80` (formerly `CollisionContactUpdate.cpp`)
  is exact here too (the single contact's sum goes through InlineSum's constructor return).
- `src/krusty2/ProjectedShadow.cpp` (extent `0x4da570..0x4dc610`) passes 21
  targets. New: SetLight `0x4dae50`, whose mode is the third argument (the callers push
  it first). Init, ComputeBounds and Present are near misses in
  `src/krusty2/ProjectedShadow.cpp`; RenderShadow `0x4db8c0` and
  TintCasterVertices `0x4dc2b0` round with retail's inline-asm `fistp` helper
  `FloatToIntFistp` ([INLINE_ASM](compiler/INLINE_ASM.md#inline-asm-float-to-int-helper)) and stay partial; the runner and the game
  build compile them the same way, with no extra flag. Slot 23 is the folded stub `0x4dc4c0`, registered with Terrain.cpp.

```bash
python tools/run_physics_samples.py --strict \
  --source src/krusty2/CollisionPoint.cpp \
  --source src/krusty2/ProjectedShadow.cpp \
  --vc6-root "$VC6_ROOT" --exe "$MCM2_EXE"
```

This run reports `37/44 strict exact` with no required failures.

Present `0x004dbd30` stays at 282/1432 strict, 203/474 instructions aligned.
Retail forms the format-9 nibble masks with byte operations on shadowPixel's
low byte. Forms tried 2026-12-07 for those constants: the colorKeyLow and
shadowPixel copies as `unsigned short` (the fields' type) with a
`sumKey = key * 4` local, with `int`, `unsigned int`, `unsigned short` or
`short` results, a named low byte, or the shades without the outer byte cast:
245-246/190; without `sumKey` 236/187; `unsigned int` copies with `sumKey`
279/190. None is closer.

#### CollisionPoint and ProjectedShadow source shapes

These shapes reproduce retail; the original text is unknown (tier 3).

- UpdateRelativeMotion `0x0043a640` uses header-shaped inline helpers: a dot
  product grouped `z + (x + (y))` at both expanded sites, the cross product
  with parenthesised products, and operators that return through the
  three-float constructor. The function exhausts VC6's inline budget, so
  retail calls the out-of-line constructor `0x00404e60` inside the expanded
  operators, and the out-of-line dot `0x0040ae30`, length `0x00435ec0` and
  division `0x0043c890` at its later sites
  ([INLINE_BUDGET.md](compiler/INLINE_BUDGET.md)).
- CollisionPoint slot 1 `0x0043b240` returns its product through an inline
  three-float constructor (`CollisionPointVec3`); with the member-store
  `operator*` of `src/krusty2/CollisionTypes.h`, VC6 issues the y
  copy store before the z `fstp`.
- CollisionRejectFrom `0x0043b190` sums its dot product as
  `a.x*b.x + (a.y*b.y) + a.z*b.z`: retail emits y, x, z with `b.y` loaded
  first.
- The contact refresh `0x0043ad80` transforms through the canonical
  `SoultreeObject::LocalToWorldPoint`, its result bound to a const reference.
- The ProjectedShadow constructor `0x004da570` writes the previous-bounds
  fields per axis (min x, max x, min y, max y) after `receiverCapacity`;
  written as the max pair then the min pair, VC6 hoists the `0x7fffffff`
  stores.
- SetLight `0x004dae50` takes (position, direction, mode); KrustyUI
  `0x004998c0` and QuarryStuntEvent `0x004e00e2` push the mode first. The
  direction goes through an inline Vec3Normalize-shaped helper, and one
  `mode = newMode` store after the if/else chain keeps `newMode` in ebx as
  retail does.
- `0x004dc2b0` walks the casters (`+0x2c`/`+0x30`), not the receivers, hence
  the name TintCasterVertices. Its `fistp dword ptr [eax]` sites are
  `0x004dc351` and `0x004dc36c`; RenderShadow's are `0x004dbb5c` and
  `0x004dbb8b`.

### Wave-8 promoted slice

`src/krusty2/SoultreeQuadTreeRenderer.cpp` (8 cases, moved from
`samples/physics/soultree_base/`) and `src/krusty2/SelectiveGravityModel.cpp`
(15 cases) pass strict comparison.
- SelectiveGravityModel's slot 11 needs `Vec3(0,-1,0) * (b->mass * gravity)`.
- Its SetGravity is an inline virtual, which places it after the `$E` code
  as retail does.
- The QuadTreeRenderer node views use the RTTI names, so their type
  descriptors bind exactly.

```bash
python tools/run_physics_samples.py --strict \
  --source src/krusty2/SelectiveGravityModel.cpp \
  --source src/krusty2/SoultreeQuadTreeRenderer.cpp \
  --vc6-root "$VC6_ROOT" --exe "$MCM2_EXE"
```

This run reports `23/23 strict exact`.

### Wave-9 BikeAI slice

`src/krusty2/BikeAI.cpp` passes 24 strict cases:
- the filter-static and five empty `$E` pairs;
- the Math3D kVec3 `$E` set;
- the Vec3 normalize `0x40d120`;
- the jump prediction along the path `0x40d200` (4464 bytes), with the
  segment-length, dot and normalize helpers the sample's near misses share;
- the landing prediction `0x40e370`;
- the length helper `0x413190`.

Extent: `0x40d070..0x416e1f` (strong inference). Bike.cpp ends at
`0x40d063`, and the BikeAI `__FILE__` xrefs lie inside `0x414370` and
`0x415640`. A second Math3D set at `0x417350` means BikeCamera code
(`0x416e20..0x417aff`) is a separate, unattested unit.

The unit holds every function in retail order (docs/BIKEAI.md):
- the steering direction `0x40e510` is strict exact (one reused segment vector);
- the Vec3 `operator-=` COMDAT `0x413160` is strict exact; VC6 emits it after
  `0x40eca0`, whose epilogue calls it;
- the obstacle query `0x415640` (6063 of 6112) differs in the order of its
  one-use temporaries in the frame;
- the two-wheel look-ahead simulation `0x40eca0` (1763 of 17585, extent
  `0x40eca0..0x413150`; `0x412700` is a mid-function address) is fully
  reconstructed with retail's 24-bit dot-product grouping; frame 0x948 vs 0x93c;
- the KrustyBike AI physics step `0x413200` (4073 of 4112): calls, branches,
  the 0x74 frame and every slot match; the ground lean clamp keeps the value on the
  x87 stack and two products load their operands in another order;
- the KrustyBike racing-line builder `0x414370` (782 of 4802): calls, stores
  and constants match; retail reloads `statusNode->nextGate` where VC6 keeps it in
  edi, and the vector copies are scheduled in another order.

`0x40eca0` exhausts VC6's per-function inline budget. Its first part expands every
Vec3 operator; from `0x410d00` the operators are expanded but call the
out-of-line constructor `0x404e60`; the epilogue calls whole operators
(`0x428090`, `0x421cb0`, `0x421d00`, `0x5015b0`, `0x413160`). Natural Math3D
operators reproduce this pattern call for call (one site differs). The budget is
consumed per inline expansion, so source forms before a switch-over point move
it. `0x413200` and `0x414370` are KrustyBike members placed in BikeAI.cpp's code
(the first reads and writes the file-static filter `0x577ac0`, the second holds the
unit's `__FILE__` xrefs); they use the promoted `src/krusty2/KrustyBike.h`.

```bash
python tools/run_physics_samples.py --strict   --source src/krusty2/BikeAI.cpp   --vc6-root "$VC6_ROOT" --exe "$MCM2_EXE"
```

The run reports `26/30 strict exact`; the four near misses are registered as partial.

### Wave-10 soultree and box-tree query slice

Two units are promoted and pass strict comparison.

**`src/krusty2/soultree.cpp`** (SoultreeObject,
`0x004fb2b0..0x004fefd8`) passes 60 cases, including the former 78.7%
partial `UpdateWorldMatrix`, LocalToWorldPoint `0x004fd660` (moved from the helpers
samples), WorldToLocalPoint `0x004fd7f0` (its rigid inverse reads the translation
into scalars z, y, x first) and GetMatrixIn `0x004fca80` (the translation delta is
rotated into itself through a by-value inline helper, so VC6 copies it as retail does).
- `SoultreeObject.h` gives the real QuadTreeObject + GameObject bases
  only when `SOULTREE_OBJECT_WITH_BASES` is defined. Other physics code
  keeps the flat view.
- `SetAxes`'s seventh argument is an int.
- WorldToLocalDirection, SetMatrixIn and SetAxesIn are in soultree.cpp too
  ([SOULTREE.md](SOULTREE.md)). RotateAboutPoint `0x004fd1f0` is exact in soultree.cpp
  with one expression per row. SetAxesPtr `0x004fbd70` is exact in
  soultree.cpp once its cross products parenthesise the first product
  (compiler/OPERAND_ORDER.md section 3).

**`src/krusty2/BoundingBoxTree.cpp`** (an unattested unit,
`0x00424690..0x0042ad2f`) passes 43 of 48 cases:
- its 18 `$E` (the kVec3 set and five empty statics);
- the segment and sphere box tests;
- GrowBoxByTransformedBox `0x004290d0`, whose loop writes its own local (VC6 homes it in
  the dead `center` argument slot, so the transformed x is never stored);
- SphereTreeQuery `0x00429570` and CapsuleTreeQuery `0x004298c0`, whose misses share one
  `return 0` tail and whose second recursive call stays out of tail position (VC6
  otherwise turns it into a loop);
- the tree-tree and tree-box queries and the three entry points;
- the matrix and point helpers.

Dot products need `z*z + (x*x + y*y)`. The five near misses sit in the unit in retail
order ([BOUNDINGBOXTREE.md](BOUNDINGBOXTREE.md#boundingboxtreecpp)).

```bash
python tools/run_physics_samples.py --strict \
  --source src/krusty2/SoulTreePhysics.cpp \
  --source src/krusty2/SoultreeQuadTreeRenderer.cpp \
  --source src/krusty2/soultree.cpp \
  --vc6-root "$VC6_ROOT" --exe "$MCM2_EXE"
python tools/run_physics_samples.py --strict \
  --source src/krusty2/BoundingBoxTree.cpp \
  --vc6-root "$VC6_ROOT" --exe "$MCM2_EXE"
```

The second run reports `43/48 strict exact`. The soultree root reports one
required failure, SoulTreePhysics'
`0x5036f0`, which predates this slice.

### Vehicle and Bike round-out

Strict exact under `vc6_o2_ml` with `Vehicle.bindings.json` / `Bike.bindings.json`:

- Vehicle.cpp, new: `~Vehicle` `0x00526380` (body entered through the vbase-adjusted
  deleting destructor; frees the smoothers, the engine/steer states through their
  out-of-line destructors `0x00464e90`/`0x00504c50`, the three arrays, then detaches
  the input map's value source via its slots 15/16), the GameObject slot 10 override
  `0x0052a830` (vtordisp thunk `0x0052b690`; calls `GameObject::Tick`
  directly, not SoultreePhysicsCharacter's) and the wheel placement pass
  `PlaceWheels` `0x00528eb0` (shock retract 0.25/0.75 of the last step via
  `0x004fa310`/`0x004fab60`, probe `0x00514550`, `ClearForces` `0x004f9c70` called
  non-virtually; the flag `unflagged = 1` must be set after the `wheelCount == 0` return).
- Vehicle.cpp, former partials: slot 58 `0x005289c0` (`top = wheelList[i]; second = top;`
  instead of `second = top = w`), `GetAverageGroundNormal` `0x00528400`, slot 54 `0x00528530`,
  slot 75 `0x0052b790` and `AccumulateWheelContacts` `0x00529c20` (plain `*up += ...;
  scratchVector2 = slot76(...); scratchVector = WorldToLocalDirection(...)`).
- Bike.cpp: slot 76 `0x00406840`; slots 1, 5, 39, 41, 56, 57, 59, 73 and 75 were already
  exact with the promoted source and only carried stale `partial` notes.
- Bike.cpp slots 54 `0x0040c8b0` and 55 `0x0040ce60`: `BikeNormalized` receives an operator
  temporary (`(front + rear) * 0.5f`, `front - rear`); a local Vec3 built component by
  component left `x` scalar-first.
- Bike.cpp slot 46 `0x0040b600`: the both-wheels path assigns `scratchVector` in its own
  statement before `WorldToLocalDirection`, and the one-wheel path nests the by-value
  out-of-line operators `0x00421cb0`/`0x00421d00` around the constructor chain, so the
  transform result reuses retail's temporary slots.
- Vehicle.cpp impact handlers, slots 18 `0x00529dc0`, 19 `0x00529fe0` and 20 `0x0052a290`:
  each scan posts and returns from inside its loop; slots 18/19 scan with guarded do-while
  loops (unrotated back edge), slot 20 with `for` loops. Slot 19/20's sign factor is
  `turnAngle >= 0 ? -1 : 1` and the scrape clamps go through a by-value min helper.
- Vehicle.cpp slot 95 `0x0052a6a0`: the rotation angle is |angularVelocity| * stepTime (the
  1e-4 threshold and RotateAboutPoint take the angle, not the squared length); both squared
  lengths load y, x, z into locals and sum `z*z + (x*x + y*y)`, and the in-place scale
  writes the members (`scratchVector.y *= s` addresses `this`, not the copy pointer).
- Bike.cpp slot 92 `0x0040ba30`: the lean error is computed into a float local and then
  stored (retail stores `leanError` before reserving `_finite`'s double argument);
  RotateAboutPoint takes the pivot first; the lean-axis scales go through a by-value helper;
  the cancel deltas are read by reference and the negative-side clamp is `0.0f > n`.
- Vehicle.cpp slot 38 `0x005268d0` (collision response dispatch, 1578 bytes): the static
  arm scales a local copy of `worldAngularVelocity` in place before the cross, as its
  SoultreePhysicsBaseObject twin `0x00501600` does; the 0x69/0x2711 blocks store `l10 = 0`
  first; and the other body's angular-velocity pointer is its own local (`otherAngVel`),
  not the reused `c` argument. Matching it also fixed the slot 4 argument order, took
  `otherVel` from the other body and made the other-body branch update that body's speed and
  angular velocity.
- Vehicle.cpp `DeflectVelocity` (slot 74) `0x005281b0`: the product is stored straight into
  `scaledTurnRadius` (+0x4e8) and the abs test reads the member (`k` is copied from it
  inside the branch), so VC6 stores the member before the `fcom` as retail does. A local
  `k` stored to the member, or copied from it before the test, leaves the compare ahead of
  the store (528/539). The other forms it needs are in its `targets.json` note.
- Vehicle.cpp `ApplyBodyContactImpulse` `0x005265d0`: the solver call is written once per
  `crashState` arm, as in the sibling ApplyStaticContactImpulse. A `c ? &a : &b` argument
  is evaluated whole ahead of the pushes (405/555); retail tests first and picks the
  address with `lea/jne/lea` in place.

x87 operand order facts measured on these targets (they add to the list below):

- A scalar multiplied into a vector is loaded first (`fld st(0); fmul [v.x]`) when it
  is a local of the inlined helper that computes it (`VehMean`: `k = 1.0f / n` inside
  the helper) or when the vector is the helper's by-value parameter (`VehNormalizedV(Vec3
  v)`); a caller-side `k = 1.0f / n; sum * k` or a `const Vec3&` parameter loads the
  vector component first.  Squared lengths need `(x*x + y*y) + z*z`, or
  `z*z + (x*x + y*y)` through a reference helper (`VehLenSqZ`, slot 75).
- Bike slot 76 scales v.x by the freshly computed factor and v.y/v.z by its stored
  copy, then pops it: only `v.x *= (s = expr); v.y *= s; v.z *= s;` reproduces that
  (a named `s` first, `v *= s`, `Vec3::operator*=` or a scaling helper give 389/395).
- VC6 always forms the destination address of a `Vec3` struct assignment or `memcpy`
  in a register (`lea`/`add`); retail `ApplyWheelDriveAndFriction` `0x00527a20` stores through
  `[wheel+disp]` directly.  Memberwise float helpers reproduce that for member copies
  but fold the `(0,0,0)` temporary into immediates; a dword-wise copy (`VehCopyBits`)
  keeps retail's stack temporary with direct moves (840/870, one store scheduled
  differently).  Vehicle slot 55 `0x0052b6d0` reloads `out` between its two
  copies (VC6 keeps it in a register: 28/59).  Bike slot 72 `0x00405db0` is exact once
  the in-place normalisation of `*out` goes through an inline helper, which resets the
  operand tracking for the following cross product.

Large functions of the two units (all registered in `src/krusty2/targets.json`):

- `Vehicle::ApplyShockForces` `0x00529450` (1415 bytes) is strict exact: the per-wheel shock
  pass projects the shock's spring force (+0x58) on the ground normal and a pending
  displacement impulse (+0x94 * +0x74) on the Y axis, scales both by `leanCos`, and folds
  them into the wheel's applied share, `*up` and (as a body-space x moment) `*zero`.  Its
  inline budget is reproduced with per-site call views (`Vec3Call` for the constructor
  `0x00404e60`, the bound `Vec3::operator+=` `0x00428060`, `Vec3DotCall`, `Vec3ScaleCall`,
  `CrossProductCall`, and the equality `0x005299e0` called at three of its four sites while
  `VehVec3EqualInline` expands the first).  The secondary-shock `*up += scratchVector2`
  loads `scratchVector2.x` first only through a reference (`Vec3& impulse = scratchVector2`).
- `Vehicle::LoadVehicle` `0x00525e20` (1373 bytes, `ret 0x94`; `allfn` lists 895 because a
  jump target splits it) is not a vtable entry: Bike's loader `0x004079c0` calls it directly
  after the three by-value vectors, and the Vehicle vtable's slot 40 is the inherited
  `0x00503de0`.  It allocates the wheel and ticker arrays (`new(__FILE__, 0x151/0x15c/0x167)`),
  the two 0x14-byte smoothers (inline constructor: 0, time constant, FLT_MAX, -FLT_MAX, 1),
  the 0x1e4-byte gearbox `0x004d2940` with the caller's tables or zeros (EH states 0/1),
  runs `SoultreePhysicsCharacter` slot 40 with `(0.02f, 100, 0.001f, 0.1f, 3)` and the track
  byte, builds the spark emitter `0x004b9830` (state 2, child via its slot 27 and
  `GameObject::AppendChild`) and the steering control `0x00504b60` (state 3, axis
  `a8 * -1.0f`), then installs `VehicleHit`/`VehicleHitBy`.  Exact: the gearbox's name
  argument is the second parameter (`[esp+0x48]` at `0x005260d3` is the a2 argument slot
  after seven pushes, not the `new` temporary); read as an uninitialised local instead, VC6
  homed it in the dead `gearArg` slot (`[esp+0xc0]`), which cost 3 bytes.
  `maxLeanAngle`/`maxLeanRate` are
  `40.0f * 0.01745329f` / `120.0f * 0.01745329f` (the `(float)(deg * pi / 180)` forms are
  one ulp off).
- `Bike::IntegrateSteerTorque` `0x0040a520` (2272 bytes) is a partial (2265 bytes, same calls
  and flow): a steering torque from a quarter of `weightForce`, the front wheel's contact
  offset x `normalLoadVector` (+0x120), the active `+0x5f8`/`+0x5fc` contacts (offset x axis scaled by the
  negative projection) or `wheelRadius * wheelForwardAxis` (Tire +0x274, +0x20c) while airborne, normalised and projected on
  the wheel frame's axis into the integrator `steerTorque` (+0x61c); the integrator's length, signed
  by that axis, is the steer angle unless 0.785 rad is reached.  The out-of-line call views
  (`Vec3SubtractCall`, `Vec3ScaleCall`, `Vec3DotCall`, Math3D.h) give retail's temp-then-copy shape; what
  remains is the local slot layout (retail: result 0xc, len 0x10, cross temp 0x14, offset
  0x20, torque 0x2c, base 0x38, temps 0x44, unmoved by declaration order), `frontWheel` in
  eax and the constant 2 of the state stores kept in edi.
- `ApplyWheelDriveAndFriction` `0x00527a20`: references to the wheel or to the destination vector
  do not change the struct-assignment addressing; the dword-wise copy does (840/870).
- `Bike::LoadBike` `0x004079c0` (6745 bytes, `ret 0xa0` = 40 argument dwords, 8 EH states,
  0x2cc-byte frame) is written out as a partial (strict 6428/6745, instruction ratio 0.88,
  every call, EH state and x87 sequence in retail order).  It runs `LoadVehicle` with
  `(a1, engineName, a3, desc, info, position, forward, up, a9, map, a10, a11 (230 when <= 0),
  0.9f, 0.698f, device, 2, 3, 3, 1, 1, defaultEngine, tables, 0.18f, axes, track, a21)`
  (the gear argument is a float), copies the 16-byte name, sets `loadWeight = 165`,
  `leanSpeedThreshold = 32` (+0x724, provisional name), `sideLieThreshold = cos(5 * 0.01745329)`, the pose bounds 0.85/0.55/
  0.8/1.8 and `field_0x28 = 32.2 / loadWeight`, builds the rider (`new(__FILE__, 0x583)
  D3DIMSoultreeCharacter(GameObject::isEnabled)`, loaded through its slot 11 and dropped when
  `GameObject::AppendChild` answers 0, which is why that method now returns int), the
  handlebar part `MovingPart("Handlebars", modelNode, steerState)` (line 0x660) and the two
  wheels: per wheel a local name table (`"Inline"`/`"InlineRear"`), a `{name[20], kind}`
  table of four kinds matched case-insensitively with the CRT `_stricmp` (`0x00536070`), a
  rotating shock (`0x004fa700`, line 0x683, `AddLateTicker`) for the rear wheel or an inline
  shock (`0x004f9ee0`, line 0x696, `AddEarlyTicker`) for the front, the tire (`0x00512f10`,
  line 0x6b8, registered through its GameObject subobject at +0xc and `AddWheel`), the wheel
  position in model space, and the shock arm length (`BikeDistance`, x and y squares in
  named temporaries).  The front/rear wheels are the largest/smallest model z; the
  `"NullFrame"` node becomes `centerNode`; the dust/dirt/steam emitters (lines 0x70f..0x711)
  are attached through slot 37 (types 1, 2 and 4 at (0, 2.5, -2.75)); three contact points
  (`AddCollisionPoint` 0x0043a330 at (+-1.305, 0.225, -0.228) on the handlebar node and
  (0, 3.345, -3.206) on the model) feed `leftBarContact`, `rightBarContact` and
  `tailContact` (+0x600); the wheel base and the rear/front load shares, the box inertia of the bike (length from the model, width and
  height from the rider), of the rider and of the steering integrator gains, the start
  orientation, 29 pose-handle lookups, the collision callbacks and the four smoothers end
  it.  What still differs: the register spill homes (retail keeps the wheel-position array,
  the loop index and the front z at `0x10/0x14/0x28`), the matched wheel kind (esi in
  retail, spilled here), and the store scheduling of the local string tables and the
  Vec3 constants.
- `0x00526e80` is slot 38's jump table, `0x0040ca40`/`0x0052b690` are vtordisp thunks
  (`0x0040ca40`, `??_EBike@@$4PPPPPPPM@A@AEPAXI@Z`, is strict exact in Bike.cpp's targets);
  `0x0040ae00` is Bike.cpp's COMDAT copy of `Vec3::operator*=` (the `BikeVec3ScaleAssign`
  view calls it).

```bash
python tools/run_physics_samples.py --strict \
  --source src/krusty2/Vehicle.cpp \
  --source src/krusty2/Bike.cpp \
  --source src/krusty2/KrustyBike.cpp \
  --source src/krusty2/BikeAI.cpp \
  --vc6-root "$VC6_ROOT" --exe "$MCM2_EXE"
```

This run reports `139/164 strict exact` with no required failures (`0x409420` is
strict exact with its canonical Wrecker constructor call bound to `0x0052ff90`;
see [Bike/Wrecker connections](WRECKER.md#bike-and-wrecker-connections)).

### SoulTreePhysics round-out

Strict exact under `vc6_o2_ml` with `SoulTreePhysics.bindings.json`:

- The GameObject slot 10 override `0x005036f0` was `masked` only because the contact
  refresh it calls had no binding; `SoultreeRefreshContacts` is `0x0043ad80`
  (exact in CollisionPoint.cpp) and the target is strict exact.
- SoultreePhysicsObject (`SoultreePhysicsObject.h`, formerly a collision sample
  header): ctor `0x005037c0` (`GameObject(1)`, `SoultreePhysicsBaseObject(flags)`,
  `D3DIMSoultreeObject(flags)`, then `sceneNode = this` converted to the D3DIM subobject),
  dtor core `0x005038d0` (empty body), GameObject slot 10 `0x00503c50`
  (`SoultreePhysicsBaseObject::Tick(dt)` then
  `D3DIMSoultreeObject::Tick(dt)`, 0x00443490), and the compiler-emitted
  deleting destructor `0x00503890` and vbase-vtable thunks `0x00504260`/`0x00504270`.
  The class has two GameObject bases (the virtual one and D3DIMSoultreeObject's plain one at
  +0x228); VC6 compiles the destructor and the slot 10 override against the plain one, which
  is why those bodies take `this` at +0x228 and the vbase thunks subtract
  `0x2d0 = 0x4f8 - 0x228`.  Declaring D3DIMSoultreeObject with QuadTreeObject and GameObject
  as direct bases (its own dtor 0x0043f2b0 writes the primary vptr through `edi-0xc`)
  reproduces all of it.
- The slot 40 loaders `0x00503970` (SoultreePhysicsObject, `ret 0x70`) and `0x00503de0`
  (SoultreePhysicsCharacter, `ret 0x6c`).  Both allocate the 0x134-byte
  `.col` file object with `new(SP_FILE, 0x84e/0x8cd)`, and retail pushes this TU's
  `__FILE__` string `0x00574320` at `0x00503b13`/`0x00503f87`, so they belong here and
  bind strictly through `__FILE__:soultreephysics.cpp`.
- The rest of SoultreePhysicsCharacter lives here too: the constructor `0x00503c70`,
  destructor `0x00503d40`, `Tick` `0x00504210` with its vtordisp thunk and the
  `??_G`/`??_E`/`W7` thunks VC6 emits beside the constructor, and slots 1, 8, 33, 41
  and 42.
- The sub-step loop `RunSteps` `0x00502f60` (1921 bytes) is exact.  Levers:
  `prevSpeed = linearSpeed;` followed by a test of `prevSpeed` (not `linearSpeed`) gives
  retail's single `fld`/`fst`/`fcom`; the loop is `if (steps <= 0) return; do { ... } while
  (steps > 0);` (the rematerialised `xor ebx,ebx` sits on the back edge); the leftover
  remainder block reads `stepRemainder` once into a local (`stepTime = t; invStepTime =
  1.0f / t;`); the speed clamp and angular damping are `Vec3 *= float`.  The frame needs the
  merge output `mergedNormal` at loop scope: VC6 then pairs the respawn block's
  `placedForward`/`placedUp` with the touching block's `mergedArm`/`mergedVelocity` and
  leaves `placedPosition` free for the integration temporary, as retail does (with all
  three outputs in the touching block it pairs placedPosition/mergedArm,
  placedForward/mergedVelocity, placedUp/mergedNormal and the respawn block needs 9 bytes
  of disp32 displacements).
- Slot 38 `0x00501600` (contact response) is exact. The static arm scales a local copy
  of `worldAngularVelocity` in place (`t.x *= s.x; ...`) before `CrossProduct(t, r)`;
  a by-value scaling helper consumes the scaled components in place (919 bytes, not 925).

Still partial in SoulTreePhysics.cpp: the three functions
[SOULTREEPHYSICS.md](SOULTREEPHYSICS.md#status) counts. Slot 4 `0x005013d0` is exact
with the bracketed cross product
([OPERAND_ORDER.md](compiler/OPERAND_ORDER.md#31-the-cross-product-copy)).

- SteeringControl::SetAxisFromPoints `0x00504d30` is now strict exact in
  src/krusty2/SteeringControl.cpp: a per-component difference with y and z read
  through copies taken after the inverse length keeps `d.x` on the x87 stack across the
  scale (`fld st(0); fmul st(3)`) like retail; see
  [the behavior review](STEERINGCONTROL.md).

```bash
python tools/run_physics_samples.py --strict --source src/krusty2/SoulTreePhysics.cpp \
  --vc6-root "$VC6_ROOT" --exe "$MCM2_EXE"
```

### Code-generation limits behind the remaining partials

These were measured with VC6 SP3 `/O2` on the real targets and on small synthetic
sources. They describe compiler behaviour, not original source.

**x87 operand load order.** Cases include the inlined cross products in
PoseRotation 0x4a7fd0, WorldToLocalDirection 0x4fd710 and Bike slot 76 0x406840.
The Vehicle slot 34/35 cross product is exact: slot 34 (0x40c4c0) gets retail's
`b.x`-first order once the function has one more live symbol (a named `side`
result local; slot 35 has its parameters). A `Vec3* corner = &corners[i]` local
did the same for GraphicsTest::DrawBox 0x47c270's centre sum, and a reciprocal
`v * (1.0f / s)` moved into an inline helper fixed SoultreePhysics 0x502330 and
Wrecker 0x531da0 (`fld st(0); fmul [x]`).

- These partials differ only in which memory operand of a product is loaded with
  `fld` first.
- The written factor order has no effect: `a*b` and `b*a` emit identical code in
  every test.
- The order does move with statement order, parameter order, named temporaries,
  and whether the result goes to an out-pointer or a return value.
- About 400 such variants of the cross product were tried; none reproduces
  retail's order (best 90.35%).
- No flag fixes it. `/G3`, `/G5`, `/Ob1`, `/Ob2`, `/Oa`, `/Ow`, `/Ot`, `/Ox`, `/Oi-`,
  `/Gf` and `/Gy` change nothing. `/G6`, `/Op`, `/Og-`, `/Ob0`, `/Oy-`, `/Os`, `/O1`
  and `/Od` make it worse.
- Treat operand-order-only partials as low priority. The only remaining approach
  is a whole-function brute force over statement order, temporaries and
  destination form.
- The `fld st0; fxch st(2); fxch st(1); fxch st(2); fpatan; fxch st(1); fstp st(0)`
  sequence of 0x48e280 (a dead duplicate of the x argument) comes from
  `(float)(atan2(d.x, d.z)) - savedYaw` with the call parenthesised inside the
  cast: VC6 then pops the duplicate before the yaw `fsub`, as retail does, and
  0x48e280 is exact. `(float)(atan2(...) - yaw)` pops it after the `fsub`;
  `(float)atan2(...)` gives a plain `fpatan`.

**Inline budget.** Motnctrl expands some helpers inline at some sites and calls their
out-of-line copies at others. Synthetic tests show (measured in detail in
[INLINE_BUDGET](compiler/INLINE_BUDGET.md)):

- VC6 gives each caller its own size budget for inline expansion, shared by
  nested expansions.
- Expansion degrades in source order. Late sites first lose the nested inline
  (for example the Vec3 constructor is called), then the outer one.
- For a helper of about three statements, the limit is about 17–18 expansions
  per caller. Larger helper bodies lower it. Callers with more than about 15
  other statements raise it to roughly their own statement count.
- Earlier uses in the TU, taking the helper's address, `__inline`, `/Ob1` vs
  `/Ob2` and the `/G`, `/O` variants make no difference.
- `#pragma inline_depth(1)` only stops nested expansion.

PoseRotation's retail pattern fits this model if DotProduct is a non-inline
function. All seven of its DotProduct sites are calls. Declaring it out of line
reproduces the first five operator* sites but still inlines the sixth. It also
inlines ClampFloat 0x4a8440 at both sites, which removes that matched
out-of-line copy. So the original source is unresolved.

One change was kept: UnitVector names the inverse length before scaling,
matching retail's stack temp. PoseRotation went from 26.9% to 55.7% and
InterpolatePose from 10.7% to 19.4%, with no other motion target changing.

### Preserved candidates

The near misses of the tree builder, Motnctrl (the .VUE loader and pose
helpers) and the visibility traversal remain under
`samples/physics/` until their remaining byte/relocation evidence is
complete. Shared layout headers remain under `src/krusty2/` for both verified
source and samples; a header alone does not claim a reconstructed
implementation. Retail-file attribution is retained
where supported, without promoting that evidence into exact-code status.

`expect: "masked"` requests a diagnostic regression check only. It does not
count as strict validation. `expect: "partial"` retains known code-generation
mismatches. Full-root status of the `--strict` audit:

- `--root src/krusty2`: 793/843 strict exact, 0 required failures.
- `--root samples/physics`: 236/306 strict exact, 0 required failures.

Every other required target's relocations are bound in a `*.bindings.json` next to its
source. The bindings came from `tools/propose_bindings.py` on masked-exact targets; the
few it could not prove were checked by hand against retail (a call target that is a strict
calibration target or a decoded function start, or a data address documented in the
headers and consistent at every relocation site).

```bash
python tools/run_physics_samples.py --strict --root src/krusty2 --vc6-root "$VC6_ROOT" --exe "$MCM2_EXE"
python tools/run_physics_samples.py --strict --root samples/physics --vc6-root "$VC6_ROOT" --exe "$MCM2_EXE"
```

The default (diagnostic) run and a full JSON report:

```bash
python tools/run_physics_samples.py --vc6-root "$VC6_ROOT" --exe "$MCM2_EXE"
python tools/run_physics_samples.py --strict --vc6-root "$VC6_ROOT" \
  --exe "$MCM2_EXE" --json-out work/physics-strict.json
```

Missing bindings, compilation errors, and completed byte mismatches are distinct
statuses in the report. Never infer incorrect C++ merely from an unresolved
symbol, or claim a strict match from a masked result. No target length trimming
or relocation-byte fitting is used to make a candidate pass.

`make progress` regenerates the public source inventory and the separately
reviewed calibration snapshot. It does not compile or count this physics suite.
This suite does not run the linked game.

### Per-unit vector initializers and collision callbacks

Strict exact with the units' existing sources (registration pending):
- Bike.cpp: its Math3D.h set `0x00407880..0x004079bb` (vectors `0x005778a8`, `0x005778b8`,
  `0x005778c8`, `0x00577898`, bound in `Bike.bindings.json`) and the two collision
  callbacks `0x00405cd0`/`0x00405d70` that `0x004079c0` stores at the collision object's
  +0x88/+0x8c (`0x004092c0`, `0x004092d0`).
- CollisionObject.cpp: its Math3D.h set `0x004356f0..0x0043582b` (vectors `0x005797a0..`)
  and the sphere query `0x004394f0` (ObjectPicker.cpp's caller `0x004b0a46`). The capsule
  query `0x00439600` (532 bytes) is strict exact in `CollisionObject.cpp`.
  Also exact: the .col readers `0x00439ed0` (hull) and `0x0043a050` (model), the
  polyline-tree debug draws `0x004341b0` / `0x00434340` (segment leaves), the broad-phase
  query `0x00438e70` (quadtree, vegetation and game-object-tree paths; the three hit
  blocks are one inline `ReportHit`), and `0x00432800` once the FileStream
  constructor/destructor are bound. Slot 14 `0x00434540` (1068 bytes) is exact too: the
  capsule's end points go through two transforms (registration notes in
  `src/krusty2/targets.json`).
- BoundingBoxTree.cpp: SegmentTreeQuery `0x00429e90`, LeafNodeQuery `0x004269e0` and
  LeafPairQuery `0x004275f0` (see [BOUNDINGBOXTREE.md](BOUNDINGBOXTREE.md#functions-1)).
- VisibilityQuadTree.cpp: the unit's 18 initializer functions (see the
  [wave-4 binding evidence](#wave-4-binding-evidence)) and the
  five VisibilityClipper helpers 0x0052f0a0, 0x0052f140, 0x0052f340, 0x0052f4d0,
  0x0052fac0, which are thiscall methods of the object at 0x00575a98.
- SoultreeQuadTreeRenderer.cpp: slot 23 `0x005048d0` (debug key 0x2d toggles the nodes).
- SteeringControl.cpp: promoted from samples (see [UNITS.md](UNITS.md#physics-unit-evidence)).

### KrustyBike and Tire with bindings

KrustyBike.cpp is promoted: its 78 exact targets and its 6 near misses are in
`src/krusty2/KrustyBike.cpp` in retail order, each near miss tagged
`//! nonmatching` with its entry in [KRUSTYBIKE.md](KRUSTYBIKE.md) (bindings
`KrustyBike.bindings.json`, entries in `src/krusty2/targets.json`). PickTrick `0x0048d780` (now exact) and slot 89
`0x0048e3e0` (a near miss) moved in from their samples and
round with the inline-asm fistp helper, so the unit needs no `/QIfist`. `src/krusty2/Tire.bindings.json` resolves every relocation of the
Tire unit's exact targets:

- KrustyBike.cpp: the 56 exact targets of the first slice, plus the `.CRT$XCU` 155-158
  set (`0x00491190..0x004912cb`, vectors `0x0067c348`, `0x0067c358`,
  `0x0067c368`, `0x0067c338`; the constructor and `0x00492670` read the zero
  vector), the two vtordisp thunks `0x00497c30`/`0x00497ca0` and the network
  message 13 decoder `0x004933e0`. The scene-object swaps `0x00496d20` (slot
  101's body behind its 16-byte jmp stub) and `0x00496da0` are exact with the mode
  test as a nested if that tests +0x2d84 positively; VC6 then cross-jumps the outer
  else into the slot-5 tail as retail does. Slot 14 `0x004965e0` (impulse with x/z
  cleared) is exact as `acceleration = invMass * *a`: VC6 forwards the two zero
  stores and folds `k * 0` into one pooled 0.0f kept on the FPU stack, as retail
  does (an explicit `Vec3(0.0f, k * a->y, 0.0f)` stores immediates). The trick end `0x00495ff0` is strict exact
  in the canonical file: its stack slots match once the float bonus is left as the
  CSE temporary of `(float)points` instead of a named local, and the redundant
  parentheses in `x -= ((float)fmod(x, 100.0))` issue the +0x153f flag load
  before the fsubr as retail does (docs/compiler/OPERAND_ORDER.md section 3).
  Slot 97's six clip names come from a
  `{id, name[32]}` table at `0x0056cb88` (the two "BackOver" entries are
  separate records). The constructor `0x0048fa60` (`GameObject(1), Bike(flags)`,
  ret 8) is exact: VC6 hoists two stores into the load delay of the +0x1540
  vector copy and picks them at a fixed distance from the end of the block,
  counted in statements, so retail's pair (+0x11b8/+0x604) is written at that
  position (after nextLapGate) rather than next to the copy (472/532 next to it).
  Re-measured 2026-11-14: with the pair at ten other places in the block VC6 always
  hoists the two statements that have 31 and 30 statements after them, whatever they
  are; removing one statement after that position (an int, byte or float store, or a
  whole Vec3 copy, each counts one) moves the pick one statement down, and removing one
  between the copy and the pair does not. Vehicle's constructor `0x005257a0` (734/745)
  does not follow that rule: its pair lands in the copy from 66 positions
  ([VEHICLE.md](VEHICLE.md#constructor)). Measure before relying on the count: move the pair, or drop a
  late statement, and see which two stores sit inside the copy. `0x0048d780` rounds
  with the inline-asm `fistp` helper `FloatToIntFistp` ([INLINE_ASM](compiler/INLINE_ASM.md#inline-asm-float-to-int-helper)) and is compiled from its sample.
  Exact as well: GameObject slot 10 `0x004977a0`
  (the per-frame update reached through the virtual base: update path by
  network state and mode, the mode 4 player re-target, the end of start-up
  ghosting, and the "KrustyBike" debug overlay page with the static
  "TimeTo60" stopwatch `0x0056d0a0`/`0x0067c3b0`/`0x0067c3b4`; the overlay
  line index needs the `int line = lineCount++` form) and the message 1
  builder `0x00492670` (0x58-byte `KbBikeMessage` with pose nibbles and flag
  bitfields, sent through Net or the recorder, copied into a 0x6c-byte
  `KbBikeState`; the stores of +0x11c0, +0x74c, +0x750, +0x770 need that
  order). The two `KbBikeState`s are KrustyBike+0x1390 (recorded) and
  +0x1560 (network); their +0x68 is the float timer the constructor sets to
  `0x7effffff`. The message 13 encoder `0x00492ad0` is a near miss: byte
  deltas with carried errors (`diff = a - b; d = diff + error` gives retail's
  x87 order, `coarse:1, count:7` its time byte) match, but VC6 packs `diff`
  over the int temporary (frame 0x30, retail 0x34) and keeps the full
  message 1 call after the record-interval test in place instead of
  cross-jumping it to the last call site. `0x0048e3e0` rounds with the same
  helper and is compiled from its sample (it needs no extra flag, so it could move into the unit). Slot 102 `0x0048eea0` (2920 bytes, the head-turn
  update) is a partial: calls, frame and constants match; branch cross-jumping,
  the trick-chain switch tails and one else block's placement differ. The loader `0x0048fc80` (5.4 KB, 31 argument
  dwords) is exact and the network update `0x00493660` (8.5 KB) is a partial.
- TerrainShadow.cpp (`src/krusty2/TerrainShadow.cpp`, every function in
  retail order; its physics rows are in `src/krusty2/targets.json`): slot 14
  `0x0050a1a0` is exact (D3DIMSoultreeShadow slot 14's draw of the +0x34 vertices
  without the world matrix); it, the constructor, Attach, slot 28, slot 29 and the
  ~ShadowReceiver COMDAT are calibration cases. Slot 30 `0x00509aa0` rounds with inline-asm `fistp`; slot 27
  `0x00508bc0` (3087 bytes) calls the Vector3 helpers out of line (inline
  budget, see compiler/INLINE_BUDGET.md) and is not reconstructed.
- Tire.cpp: the 5 existing exact targets, plus the `.CRT$XCU` 319-322 set
  (`0x00515740..0x0051587b`; the former `g_TireZeroVec3`/`g_TireVec3_68a3c0`/
  `g_TireVec3_68a3f0` are its zero, z and y vectors), CollisionPoint's inline
  destructor `0x00515b40`, the roll helpers `0x00513560`/`0x005135b0`, the
  attachment pose `0x00515660`, the roll update `0x005143d0` and the normalised
  cross product `0x00515c90` and the drive share `0x00513f90`. The drive
  `0x00514170` is exact too ([TIRE.md](TIRE.md#applydrive)).

Check:

```bash
python tools/run_physics_samples.py --strict \
  --source src/krusty2/KrustyBike.cpp \
  --source src/krusty2/Tire.cpp \
  --vc6-root "$VC6_ROOT" --exe "$MCM2_EXE"
```

KrustyBike.cpp gives 80 of 86 strict exact (2026-12-07); the 6 partials are
the unit's rows in [NONEXACT.md](NONEXACT.md#krustybikecpp).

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

[Far near-miss triage](#far-near-miss-triage), "Not worth another attempt", lists seven rows whose
exhaustive sweeps found no plausible form; the registry diagnoses all seven
S: constant register 0x457480 and 0x5059d0, zero register 0x4049d0, dead
code 0x407440 and 0x47caa0, frame 0x44b200 and 0x46a920.
