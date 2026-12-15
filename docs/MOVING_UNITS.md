# Moving units

Two tools carry the W4 unit work ([ROADMAP.md](ROADMAP.md)):
`tools/move_unit.py` moves or renames a unit and rewrites every reference to
it, and `tools/unit_manifest.py` keeps `config/units.json`, the list of every
unit with its retail name, evidence, plan and order baselines.
[ORIGINAL_UNITS.md](ORIGINAL_UNITS.md) defines the evidence tiers.

## Moving or renaming a unit

```bash
# Dry run (the default): every edit grouped by kind, then what it cannot classify.
PYTHONPATH=. python tools/move_unit.py src/krusty2/Old.cpp src/krusty2/New.cpp
PYTHONPATH=. python tools/move_unit.py SRC DST --list          # every edit, not the first 40 per kind
PYTHONPATH=. python tools/move_unit.py SRC DST --json          # the plan as JSON
PYTHONPATH=. python tools/move_unit.py --batch moves.json      # [[old, new], ...] planned together
# Perform it: git mv plus byte-exact rewrites (each file keeps its line endings).
PYTHONPATH=. python tools/move_unit.py SRC DST --apply
# A unit whose code has joined an existing sibling (below).
PYTHONPATH=. python tools/move_unit.py SRC DST --merge [--apply]
```

A unit takes `X.bindings.json` and `X.targets.json` along under the new stem.
Its header `X.h` follows a folder change and keeps its name (`--header
rename` renames it too, `--header keep` leaves it); `--also OLD NEW` moves any
other file, such as the unit's doc. Only tracked files are moved, scanned or
rewritten.

Rewritten references, by kind:

| Kind | What |
|---|---|
| `manifest` | `source`/`bindings` values in `*targets.json`, relative to the manifest |
| `include` | `#include` lines in src/, samples/ and tests/ C++ files and in Python strings that resolve to a moved file, or that a moved file needs respelled; resolution follows CL.EXE (includer's folder, then the `/I` folders of config/game_build.json). Also Python literals such as `'sub/Old.h'` relative to an `/I` folder |
| `doc-link` | Markdown link targets |
| `repo-path` | repository paths anywhere: calibration cases, emulator cases (`SOURCE`), tests, fixture keys, config, docs, comments |
| `repo-stem` | the same path without `.cpp`, closed by a quote (tests that append the suffix) |
| `dir-prefix` | a folder named on its own, only when every file in it moves to one new folder |
| `file-key` | `__FILE__:<name>` binding keys: the tools key the literal by the lower-cased basename |
| `basename` | the file name in prose, comments and strings |
| `stem` | a Python literal equal to the old stem (paths built from names), when the folder stays and no C++ identifier has that name |
| `path-suffix` | a tail such as `/Old.cpp` or `reconstructed/Old.cpp` that ends exactly one tracked path, a moved one; respelled from the same folder (from `src/krusty2/`, `sub/Old.cpp` names the `Old.cpp` of its `sub` folder, and so does its new spelling) |

Reported, never rewritten (`--apply` refuses while any remain, unless
`--allow-unclassified`):

| Finding | Usual answer |
|---|---|
| `stem` that is also a class name (`'FollowCamera'`) | rewrite where the literal builds a path or names an object; keep class names (`classes['BikeRace']`, `fake_vtable('PCTextureMap', ...)`); `--stem-literals all` rewrites them all. The report names the lines that build a unit path from a name (`f'src/krusty2/{owner}.cpp'`): where one literal is both the class and the path, map the class to its unit there (`UNIT = {'PCKeyboardDevice': 'PCInputDeviceType'}`) |
| `stem`/`basename` literal whose folder changes | fix the code that builds the path (`'src/krusty2/sub/' + name + '.cpp'`) |
| `basename` on a line about renaming | history: keep it |
| `basename` that several files share | decide which file the text means |
| `path-tail` | a tail that no tracked path ends with (`A.h/A.cpp`), that ends several, or whose folder the new path leaves |
| `loose-case` | a different-case spelling: a path Windows resolves, or the lower-cased `__FILE__` text a test checks |
| `path-literal` | a `??_C@` binding key for a string holding a build path of this repo; rekey it |
| `include` | an include that resolves only through an includer's folder, or would change target |
| `merge` | `--merge` only: the rewrite would list the merged unit twice or inside itself; drop the entry (and fix positional uses), reword the prose, or merge the two pin entries |

Refusals: a missing or untracked source, a destination that exists (a
case-only rename of the same file is fine), two moves to one destination, a
suffix change, and a unit whose new basename collides case-insensitively with
another unit (link order and `__FILE__` keys go by basename).

After `--apply`:

1. Resolve or accept each reported line; rerun the dry run of the next move.
2. `PYTHONPATH=. python tools/tests_for.py <new paths> --why` and run those
   tests. Object-hash pins the plan lists hash a portable view that names the
   source path: rerun them, and repin only a change of the `__FILE__` name
   (`??_C@` symbol). Never repin the SceneManager pin from a worktree
   ([HANDOFF.md](HANDOFF.md)).
3. `PYTHONPATH=. python tools/unit_manifest.py --ratchet`: the move rewrote
   the unit's `path`; this re-derives its `plan` (the check and
   `tests/test_unit_manifest.py` fail while a plan is out of date) and lowers
   any count that fell. A unit that changes link position needs a source build,
   `linked_accuracy` and `accuracy_diff` with 0 regressions
   ([ORIGINAL_UNITS.md](ORIGINAL_UNITS.md)).

## Merging a unit into a sibling

```bash
# First move the definitions to their retail places in the target and leave the old file without code.
PYTHONPATH=. python tools/move_unit.py src/krusty2/Old.cpp src/krusty2/Target.cpp --merge --list
PYTHONPATH=. python tools/move_unit.py --batch merges.json --merge      # several units into one
PYTHONPATH=. python tools/move_unit.py src/krusty2/Old.cpp src/krusty2/Target.cpp --merge --apply
```

`--merge` plans the references of a rename from the old unit (and its
`X.bindings.json`) to the existing target, and reports a rewrite as `merge`
where it would list the merged unit twice or make it name itself: the line
names the target already, the Python tuple, list, set or dict holding the
literal does, another merged file becomes the target on that line or in that
collection, the reference is inside the target, or a JSON key would exist
twice (a pin's key). Positional uses of a source list (`SOURCES[3]`) shift
when one entry goes; the report says to check them. `config/units.json` and
`config/style_baseline.json` are left to `unit_manifest.py --write` and
`style_lint.py --update` (a note says so). The old header stays.

`--apply` refuses while the old unit holds code (anything but comments and
preprocessor lines), then rewrites, appends the old bindings that the
target lacks after the target's own lines (a key bound to two addresses is
refused, so rekey renumbered `_$E` initializers first; the old `__FILE__`
key goes when the target has one) and removes the old files with `git rm`.
Then run the proofs of the merge recipe (U3 below).

A body kept out of line keeps its calls when it joins its callers' unit:
/O2 implies /Ob1, which expands only functions declared inline or defined in
their class. So a caller is no reason to keep a fold or a helper in a file of
its own (U5, 2026-12-07).

## The unit manifest

```bash
PYTHONPATH=. python tools/unit_manifest.py                 # counts against the baselines; exit 1 on a rise
PYTHONPATH=. python tools/unit_manifest.py --unit Camera   # one entry and its definition order
PYTHONPATH=. python tools/unit_manifest.py --write         # regenerate from analysis/ (make analyze) and a game build
PYTHONPATH=. python tools/unit_manifest.py --ratchet       # after a move: refresh plans, lower baselines
```

`--write` keeps every baseline at the lower of the old and new count and
exits 1 when one rose; `--write --accept-rises` records a rise on purpose
(a merge that brings code out of retail order, say).

`config/units.json` holds the retail unit table (each `.cpp` `__FILE__`
string exactly as retail spells it, its address, first load and link
index) and one line per unit of the game build: retail name and tier, the
counts behind it (`anchor` loads inside its registered functions, functions
`between` two loads, `class`/`run` neighbours, `file_key`), other
units its code reaches (`also`), the retail span of its registered functions,
its position in retail layout (`retail_order`), the planned path (one flat
`src/krusty2`, retail spelling, `.cpp`) and the plan: `keep`, `move`,
`rename`, `merge` (with `merge_into`), `check` or `unnamed`.

An identical-code fold is no evidence of any kind. A body that
`analysis/vtables.json` holds at more than one slot index, or that more than
one class holds as its own (`analysis/vtable_overrides.json`: an override, an
introduced or a root slot), is the code of several functions; LINK kept one
copy where one object put it, so its address places no owner. The manifest
treats such a body like an address several units register: it counts for no
unit's evidence, span or function count. A derived class's table that
inherits its base's body does not make the body a fold. The rule finds 43
bodies: 15 by slot index, 28 more by owner, such as the handlers that
SPBikeRiderDlg, MPBikeRiderDlg and PCCentralBikeRiderDlg each override at one
slot. Counting every class whose table holds a body would also take 362
base methods that derived tables inherit, 20 of them functions that load
their unit's `__FILE__` (two of SoulTreePhysics.cpp's three).

Nor is a pick-any copy. A body that the object of another unit than the
registering one emits in a COMDAT of selection "any" (the out-of-line copy of
a header inline, a template or a compiler-generated function) is a copy that
LINK took from whichever object it saw first, so its address names no owner
either; the manifest treats it like a fold. `--write` finds those COMDATs in
the objects of a game build (the newest under `work/game-build`, or
`--build`), through each unit's bindings. The rule takes 25 registered bodies,
such as Vec3ScaleCall `0x005015b0`, which BikeAI.obj and four other objects
emit as Vec3Ops.h's inline `operator*`. A unit's own pick-any copy, which no
other object emits, still counts.

On 2026-12-08: 202 units, 108 named (105 confirmed, 3 strong), 94 unnamed
(25 without registered code of their own). All 107 retail names have a unit;
plans are 107 keep, 1 merge, 94 unnamed. Retail's names sorted
case-insensitively are in string and first-load order (0 deviations). Link
order: 5 units cannot sit where their name sorts today (PlacementQueries,
SoultreeDrag, SoultreePhysicsMethods, TerrainSupport, VehicleReset), 4 with
the planned names. Line order: 3 definitions out of retail order in three
units, each a documented declare-before-use exception.
`tests/test_unit_manifest.py` fails on a rise of any count, a unit missing
from or extra in the manifest, or a name that is not a retail spelling.

## The batches

- **U1, 13 renames in place**: the `rename` lines of the manifest except
  the PCJoystickDevice unit (a U3 merge). Ten change case only (`BikeRace`,
  `Cube`, `CubeDraw`, `DlgProcs`, `GameUi`, `KrustyUI`, `Overlay`,
  `Recorder`, `UiInfo`, `VfwDeco`); `FollowCamera` becomes `FollowCam`,
  `PCTextureMap` `PCTexMap` and `ManagedTextureGroup` `TextureCache`. As one
  `--batch` the dry run moves 27 files and plans 2114 edits in 221 files
  (repo-path 1704, basename 351, stem 34, path-suffix 14, doc-link 8,
  manifest 2, file-key 1) and reports 74 lines: 68 stems that are also class
  names, 3 history lines and 2 prose path tails in NAMING.md, and the
  lower-cased `__FILE__` check of the FollowCamera tick test. Only the
  TextureCache unit changes link position, into retail order (today's link
  count falls from 35 to 34); 19 pins to rerun; `--ratchet` then turns 13
  plans from rename to move. Headers keep their names until U6.
- **U2, flatten into `src/krusty2`** (done 2026-12-07). A folder's own name
  is rewritten (`dir-prefix`) only when every file in it moves, so the 17
  folders and src/reconstructed moved in one batch: 683 files, 14566 edits,
  4 lines reported (class names and a synthetic include). Two moves to one
  destination are refused, so the folder manifests were merged into
  `src/krusty2/targets.json` first. One reference went unseen: a test held
  `#include "../math/FloatToIntFistp.h"` as a Python string, relative to the
  unit it reads, which resolves through no folder the tool knows. Only the
  whole suite with the private inputs found it.
- **U3, merges**: per merge, in one commit, move each definition to its
  retail position in the target (`tools/unit_source.py` finds definitions)
  and leave the old file without code; `move_unit.py OLD TARGET --merge
  --apply` then points the cases, targets, tests and docs of the old file at
  the target, appends its bindings and removes its files (above); then
  `accuracy_diff` with 0 regressions and `unit_manifest.py --write`. The
  merges up to VehicleMethods into Bike ran before `--merge` existed, by
  hand. Their hand edits are the two gaps it closes: sibling units merged
  (references to a deleted file, which rewritten can leave a source tuple
  naming the target twice or a pin key twice), and tests that build
  `src/krusty2/{owner}.cpp` from a class name, whose literals the report
  now ties to the line that builds the path.
  - PCInputDeviceType (done 2026-12-07): `PCJoystickDevice.cpp` renamed with
    `move_unit.py` (its 29 cases and 2 score pins followed), then
    `PCKeyboardDevice.cpp` and `PCMouseDevice.cpp` appended after
    `PauseForceFeedback` in retail order, with their 16 cases and bindings
    (60 keys to 78). The three old objects' 99 sections are all in the merged
    one, 98 identical; only the `__FILE__` literal changed (three became one,
    one byte longer). The census is unchanged and `accuracy_diff` lists 41
    functions that changed object (47 with the small ones), 0 regressions.
    Two kinds of reference needed hand edits: test code that builds
    `src/krusty2/{owner}.cpp` from a class name (the joystick tests' owner
    stems, the provider table of `test_device_button_query_behavior.py`),
    and the keyboard and mouse cases, which the rename of the joystick file
    does not reach. `PCInputDevice.cpp` (`0x004c25f0..0x004c276a`, no
    `__FILE__` load) sits just before the unit and may belong to it
    ([UNATTRIBUTED.md](UNATTRIBUTED.md)); the manifest lists it as unnamed.
  - VehicleMethods into KrustyBike (part, done 2026-12-07): only Vehicle
    slots 78 and 79 moved, to their retail place between FindPlacement and
    IsThrottleRequested ([VEHICLE_METHODS.md](VEHICLE_METHODS.md)). The
    plan's whole-file merge rested on those two of the file's twelve
    counted functions. Ten lie among Bike.cpp's functions after its last
    `__FILE__` load (`0x0040c4c0..0x0040cb9b`) and wait for Bike.cpp; slot
    92 is an identical-code fold in Motnctrl.cpp's range. KrustyBike.cpp
    gains `DIKeyCodes.h` (macros only) and VehicleMethods.cpp loses it and
    `InputModifier.h`; the two objects' sections are unchanged. Six whole-object
    pins of KrustyBike.cpp and two of VehicleMethods.cpp were repinned (two
    sections more or fewer, relocations unchanged). VehicleMethods.cpp is now
    unnamed, and its code sorting as `V` in Bike.cpp's range raises the
    planned link-order count from 30 to 31 (`--write --accept-rises`).
  - RenderTarget into Griddraw: not done. The plan's only evidence
    (`between` 1) is slot 18 SetAlphaTest `0x004806f0`, a `ret 4` that
    DrawableGridNode slots 3, 4, 5 and 7 share: an identical-code fold,
    which places no owner (slot 19 DisableAlphaTest `0x0044d710` is another,
    in six tables). RenderTarget's other code, `0x004e8c50..0x004e8d20`,
    lies after Rectangle2D between recorder.cpp and ResourceManager.cpp,
    where its name sorts ([RENDER_TARGET.md](RENDER_TARGET.md)), so it
    stays its own unit; its 8 cases are strict exact. The manifest counted
    a function at a fold address that only one unit registers as `between`
    evidence; since 2026-12-07 folds count for nothing (above), so
    the merge plan is gone: the unit is unnamed at `0x004e8c50`, today's
    link-order count fell from 34 to 33, and no other plan changed (the
    evidence counts of nine other units fell, and Game.cpp's and
    ShadowCamera.cpp's spans no longer end or start at a fold).
  - TerrainSupport into Terrain (done 2026-12-14): TerrainSupport.cpp was a
    slice of retail Terrain.cpp: AcquireOwnedObject `0x00505600` loads the
    unit's `__FILE__`. The file statics (a PCCamera and ten PeakHolds,
    initializers `0x00505480..0x005055ff`) and AcquireOwnedObject open
    Terrain.cpp, before RetireOwnedObject; GetHeightRange `0x00508970`
    follows OnControlPress ([TERRAIN.md](TERRAIN.md#data)). The ten `extern`
    peak holds before Render3D went. The bindings hold the old unit's keys
    (`__FILE__:terrainsupport.cpp` dropped: the unit's own key binds the same
    literal). The 26 targets point at Terrain.cpp; the vector set's eight
    initializer targets and bindings are renamed, since the statics now take
    `_$E1`..`_$E34` (`_$E1` became `_$E36` and so on). Three tests listed the
    old file by position in a source tuple. Every named section of the two
    objects is unchanged in the merged one and the initializers are
    identical by content. `.CRT$XCU` order differs from retail's
    ([TERRAIN.md](TERRAIN.md#data)). AcquireOwnedObject's three
    `reinterpret_cast` lines (the TerrainSurfaceBase and surface registry
    views, which Load writes too) raise Terrain.cpp's count in the style
    baseline from 38 to 41; the total does not change.
  - VectorCalls into SoulTreePhysics: not done. The plan's only evidence
    (`between` 1) is Vec3ScaleCall `0x005015b0`, the out-of-line
    `Vec3 * float`. 128 retail call sites in 18 units reach it, the first
    in Bike.cpp (`0x0040a7d2`); SoulTreePhysics.cpp has one
    (`0x00501f69`). Our build emits it as Vec3Ops.h's inline
    `operator*`, a pick-any COMDAT that LINK keeps from BikeAI.obj. A
    header inline's out-of-line copy survives in whichever object LINK
    keeps ([VC6_INLINE_BUDGET.md](VC6_INLINE_BUDGET.md)), so its place
    names no owner. The file's other three bodies are copies of the same
    kind in bikerace.cpp's range (`0x00421cb0`, `0x00421d00`, 66 and 54
    call sites) and Bike.cpp's (`0x0040ae30`, 144)
    ([UNIT_LAYOUT.md](UNIT_LAYOUT.md)). VectorCalls.cpp stays. Since U4 the
    manifest counts another object's pick-any copy for nothing (above), so
    the file is unnamed and the merge plan is gone.
  - VehicleMethods into Bike (the rest, done 2026-12-07): the ten bodies
    among Bike.cpp's methods moved to their retail places after
    ClassifyGroundContact, ApplyLaunchImpulse and SimulateFrame
    ([BIKE.md](BIKE.md#vehicles-methods)). None has a direct caller, and
    copies of inline methods would follow Bike's constructor (measured), so
    they are Bike.cpp's definitions. Bike.cpp needs no new include; its
    object gains the ten sections unchanged and the old ones are unchanged.
    VehicleMethods.cpp keeps slot 92's fold alone, now with VehicleCore.h
    only, which drops its private copies of the Math3D vector set.
  - TerrainDrawState into Terrain (done 2026-12-07, the first with
    `--merge`): its twelve counters lie in Terrain.cpp's data, the debug
    page before `g_terrainToggle718` in `.data`, the other eleven inside
    the unit's `.bss` span among its statics ([TERRAIN.md](TERRAIN.md#data)).
    The debug page opens the file data and the eleven are defined where the
    file declared them `extern`. Every named section of the two objects is
    unchanged; the bindings already held all twelve keys. The tool rewrote
    the test and doc references; the test and the prose were then rewritten
    by hand (a `(name, path)` pair inside a tuple of pairs is one level
    deeper than the duplicate check looks).
  - TerrainQualityState into Terrain: not done. The quality tables follow
    Terrain.cpp's literals and a second copy of the grid header's row
    tables, which opens another object; that object has no code, so the
    tables are a data-only unit's, linked between Terrain.cpp and the
    TerrainShadow unit, where `TerrainQualityState.cpp` already links
    ([TERRAIN_QUALITY_STORAGE.md](TERRAIN_QUALITY_STORAGE.md#placement)).
  - CollisionVectorHelpers into ConstraintMethodCollisionModel (done
    2026-12-07): the divide and the rotation lie after the unit's last
    method, on either side of its vector initialisers, and the earlier
    units that call the divide did not supply the copy LINK kept
    ([CONSTRAINTMETHODCOLLISIONMODEL.md](CONSTRAINTMETHODCOLLISIONMODEL.md#out-of-line-operators)).
    Both are defined last, under their names; every named section is
    unchanged, and the old unit's private copy of the Math3D vector set
    goes. The consumer test, which links the divide into a test program,
    now extracts it from the unit as it does CollisionLength. The tool
    rewrote a "moved from" line in PHYSICS_VALIDATION.md, history it cannot
    tell from a reference (fixed by hand).
  - UIDialogTick into gameui (done 2026-12-07): a body kept in a file of
    its own that gameui.cpp included at the retail place, between
    EndControlDraw and UpdatePointerHover. gameui.cpp now holds the text and
    its object is unchanged; the native test takes the tick from it.
    `--merge` rewrites an included file's `included_sources` entry into one
    that names the owner twice, and history in NAMING.md (both restored by
    hand).
  - InlineShockAxis into Shock (done 2026-12-14): Shock.cpp included the
    file where UpdateAxis `0x004f9f90` lies, between the InlineShock
    destructor and ClampAndStep ([INLINE_SHOCK_AXIS.md](INLINE_SHOCK_AXIS.md)).
    Shock.cpp now holds the text, with the three scene headers it needs at
    the top, and its object is IDENTICAL. Shock.bindings.json already held
    the old file's two keys; `included_sources` is empty. The two
    `reinterpret_cast` lines (the ShockNode and ShockVec3 views) raise
    Shock.cpp's count in the style baseline from 0 to 2.
