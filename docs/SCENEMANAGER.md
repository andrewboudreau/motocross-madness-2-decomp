# SceneManager.cpp: the track scene loader

`src/krusty2/SceneManager.cpp` reconstructs part of
`D:\aardvark\VC\krusty2\SceneManager.cpp`. 52 functions match strictly
under the default VC6 profile. The only RTTI name is `Scene` (`Scene : GameObject : BaseObject`). All other
type, member and function names are provisional.

## Evidence

- `D:\aardvark\VC\krusty2\SceneManager.cpp` (`0x00572ccc`) is the
  `__FILE__` of allocations from `0x004e9a2a` to `0x004f0ee5`. Examples:
  - line 1392 in `0x004ebdb0` (the fog);
  - line 2136 in `0x004edf20` (the shadows);
  - line 3727 in `0x004f0ec0`.

  It is also the `__FILE__` of the unwind funclets at `0x0054db53`..`0x0054df86`.
- Extent:
  - The file starts with the keyword lookup `0x004e9980`, which only
    `0x004eb602` calls. `0x004e9700`..`0x004e9960` are left to
    ResourceManager.cpp.
  - It ends at or before `0x004f173f`. The player-record initializers
    `0x004f1740`..`0x004f1793` open SelectGamePicProcs.cpp (see
    [UNITS](UNITS.md#dynamic-initializers-e-and-unit-attribution)).
- Vtable:
  - `Scene`'s vtable is `0x0055786c`; the object is 0x8cc bytes, from
    `operator new(0x8cc)` at `0x004e9a30`/`0x004e9aea`.
  - Overridden slots: 0 (deleting destructor `0x004ea7c0`), 5, 7, 10, 14, 22
    and 23. Slot 10 (`0x004eab00`, Tick) is exact.
- Function starts in the extent (call targets, data references and
  post-padding starts, minus jump-table targets): 54. Matched: 53; one
  near miss (`0x004edfe0`).
- `SceneArchiveFinder` (TrackGame+0x574) has its constructor and
  scene-file helpers here: `0x004e99d0`..`0x004ea390`.
- `0x004de580` (`ret 0xc`) and `0x00464e80` (`ret 4`) are shared empty
  bodies. The readers call them directly with what they read, so they are
  declared as provisional `Scene` members.
- The vector constants `0x00689c98`..`0x00689cc8` are built by the
  `_$E1`..`_$E11` pairs at `0x004ecb70`..`0x004ecd20`.
- `0x004f0d20` keeps an unused 0x18-byte resource manager on its stack,
  with constructor `0x004e8e80` and destructor `0x004e8ea0`. It is declared
  under the alias `UnknownSceneResourceManager` of the canonical resource manager.

## Matched functions

- Scene: constructor, deleting destructor, destructor, slots 5/7/14/22/23,
  and `0x004ea7e0`, `0x004eaec0`, `0x004eafd0`, `0x004eb000`.
- Readers:
  - `0x004eb160` (vector), `0x004eb300` (RGB), `0x004eb480` (flag list);
  - `0x004ebdb0` (Fog), `0x004eca20` (ResourceFiles), `0x004ecc10` (Stadium);
  - `0x004ef9c0` (sound settings), `0x004f0d20` (scene file), `0x004f0ec0`
    (SLT path).
- `0x004edf20` (shadow receivers), `0x004f00e0` (texture-width histogram, 549
  bytes including its jump and byte tables) and `0x004f0310`.
- SceneArchiveFinder: `0x004e99d0`, `0x004e9a10`, `0x004e9ac0`,
  `0x004e9b80`, `0x004e9ba0`, `0x004e9cd0`, `0x004e9e30`, `0x004e9f70`,
  `0x004ea010` and `0x004ea390`.
- The large readers and loaders:
  - `0x004e9cd0` (345 bytes): opens a file through an archive stream;
  - `0x004eb040` (280): restarts a scene entry's motion or object;
  - `0x004eb570` (2102): reads "Light<n>" (`SceneLight`, 0x8c bytes);
  - `0x004ebfc0` (2650): reads "Environment", the terrain and reverb zones
    (`SceneEnvironment`, 0x420 bytes, line 1456);
  - `0x004ef4c0` (1274): reads "Sounds" (emitters and plain sounds);
  - `0x004efb20` (1040): the scene loader that calls the readers and
    creates a `LightEmitter` per emitting light (lines 2784/2798);
  - `0x004eff30` (271): applies a detail level (points `g_ActiveLodSettings` `0x00689f18` at `g_BladeLodSettings` or `g_NonBladeLodSettings`);
  - `0x004f0390` (2442, cdecl): counts a model's textures from its `.slb`
    or `.slt` file (SoultreeObject line 3447, SoultreeMaterial 3472);
  - `0x004f1130` (1541): the texture count pass over models and animations
    (`SceneArchiveFinder` `0x004e9ac0` calls it).
- Static initializers: `_$E1`/`_$E2`, `_$E4`/`_$E5`, `_$E7`/`_$E8` and
  `_$E10`/`_$E11`.

## Views declared in SceneManager.h

- `SceneLight`, `SceneEnvironment`: the light and environment
  records; offsets from the readers, names from the section keys.
- The entries hold the real classes: the key-framed entry's
  `CollisionCharacter` (src/krusty2) and the procedural entry's
  `CarProcedural` (CarProcedural.h). Scene reads the character's
  `sltFileName` (+0x1a4) and model node (+0x1a0), and the car's model (+0x34),
  collision objects and slot 27 `Tick`.
- The car's model is a `D3DIMSoultreeObject*`; the character's node is declared
  `SoultreeObject*` and is cast to `D3DIMSoultreeObject*` at the use site.
  The scene calls `0x004444c0` and `0x004451e0` on them, and the SoultreeObject
  methods `0x004fbd70` and `0x004fc660` with the `Vector3` arguments cast to `Vec3`.
- `ReadStaticModels` constructs the real DustParticleEmitter, DirtChunkParticleEmitter,
  DirtSprayParticleEmitter (ParticleEmitters.h), CollisionObject
  (src/krusty2) and SoultreePhysicsObject (src/krusty2).
- `D3DIMSoultreeCharacter` keeps the four zeroed dwords at +0x1f4 as one array:
  four separate ints change VC6's code for `0x004eb570` (ReadLight) through the
  declaration-count tie-break.

  Together they are what the entry functions touch of the Soultree classes.
- `SceneAnimation` types +0x08 (the procedural object), +0x0c (a
  `Vector3`) and +0x2c (the file name) and adds bit 5.
  `SceneRandomSet` types its index arrays as `signed char*`.
- `LogDefaultParameter`: a second declaration bound to the empty body
  `0x004de580`. In `0x004ebfc0` VC6 cross-jumps the "found" and "default"
  report calls when both call the same function; retail keeps them apart,
  as calls to two folded functions would.
- `Scene::CountTextures` (0x004f1130) now takes (counts, width, hasCube,
  ecosystem); `0x004e9ac0` casts the arguments TrackGame.h declares.

## Shared changes

- `TrackGame.h`: `SceneArchiveFinder` gets its constructor layout
  and the methods above. `0x004ea010` takes `int*` outputs (TrackRecord
  bindings renamed).
- `ResourceEntry.h` includes the canonical ResourceManager declaration.
  Scene's `UnknownSceneResourceManager` is a type alias, preserving its
  `0x18`-byte stack objects while connecting the existing constructor and
  destructor. FindItem returns ResourceItem; the other resource method
  signatures also agree with their providers (see [resource evidence](RESOURCEMANAGER.md#existing-provider-connections)).
  The complete shared declaration preserves all affected strict bodies,
  including TrackGame `0x00520ab0`; no separate lifecycle view remains.
- `TextureMap.h`: declares `0x00461cb0`.
- `mcm2tool/resolved_match.py`:
  - The `$ehhandler` binding also accepts prologues where VC6 schedules
    `mov r, [esp+disp8]` argument loads between `push -1` and the handler
    push (`0x004ea7e0`).
  - Covered by `tests/test_eh_frame_relocations.py`.

## Source shapes that mattered

- VC6 does not tail-merge identical success blocks when they use different
  registers. `0x004eb160` and `0x004eb300` repeat the parse block in each
  branch; a shared found-flag gives the right size but the wrong registers.
- `0x004eb480` puts the success branch first.
- SoultreeMaterial.h is included after the scene and light parsers, just
  before the model readers: declaration order affects VC6's code for
  ReadLight (`0x004eb570`).
- A single-bit bitfield store from a condition gives retail's xor/and/xor
  (Stadium flag at +0x6a0).
- Dead parameter slots hold locals:
  - `looping` in `0x004ef9c0`;
  - the width in `0x004f00e0`;
  - the new shadow in `0x004edf20`.

- `0x004eb570`:
  - a `Length(const Vector3&)` helper that copies y, x, z into locals and
    sums `z * z + (x * x + y * y)` keeps them on the x87 stack as retail
    does;
  - `operator-` returns a named temporary (`Vector3 r(...); return r;`),
    which makes `Normalize` multiply x first;
  - the "T"/"F" flags go through an inline `TF(char)`; written inline, VC6
    keeps the other literal in a register;
  - the message buffer is 0x204 bytes, as in the other readers.
- `0x004ebfc0`: the zone flags use block-scoped `dust`/`dirt` locals, so
  TerrainZone1 and the zone loop get them in swapped frame slots.
- `0x004efb20` indexes `sceneLights[i]` (+0xac) each time; a light pointer local
  changes the register assignment.
- `0x004ef4c0` nests the zone checks under `if (auralScape)` (+0xc0); the no
  AuralScape message is the `else`.
- `0x004f1130` sets the key-framed flag in each branch (`1`, `0`, `1`) and
  tests it afterwards; VC6 threads the jumps into retail's layout.

## Field names

`Scene::defaultStartPosition`/`defaultStartDirection` ("SceneInfo" keys),
the two `fileName` buffers (animation entry +0x2c, static model +0x10) and
the section pointers `+0xa4..+0xbc` are named after their keys and sections.
QuarryStuntEvent.cpp and bikerace.cpp read the section pointers and the
table, caster, light and entry fields through SceneManager.h's declarations.

## The model and animation readers

Both sit in retail order between `0x004ecc10` (Stadium) and `0x004edf20`
(shadow receivers), with the views they use declared just above them.

- `0x004ecd60` `ReadStaticModels` (4543 bytes with its padding and jump
  table) is strict exact (4536 of 4536 compared positions; a calibration
  case). It reads "StaticModels" and builds each model's physics object
  (constructor `0x005037c0`, slots 37/40), collision points (`0x0043a330`),
  particle emitters (`0x004b8a00`, `0x004b8df0`, `0x004b9310`, slot 27),
  collision object (`0x00431e70`) and sound emitter. Shapes that mattered:
  nested `if`s for the missing-count and no-models messages, `model[0x44]`
  and `slt[0x108]` (retail's frame), the emitter loop inside
  `if (points > 0)` and `if (a2)`, inline keyword lookups over local
  `{name, value}` tables, 0.033333f, and the name length's clamp `count`
  declared at function scope and cleared with the other counters at the
  top (`count = 0;`), which gives the name terminator's address retail's
  operand order.
- `0x004edfe0` `ReadAnimations` (5343 bytes) is a near miss, 5289 of 5335
  bytes. It reads "Animations". Each "Animation<n>" entry
  (`SceneAnimation`, 0x44 bytes) is either key-framed (bit 3; a
  `CollisionCharacter`, 0x294 bytes, constructor `0x004318d0`, loaded by
  `0x004319c0`, motions from `0x004a6b30`) or procedural (a `CarProcedural`,
  0x22c bytes, constructor `0x0042f390`, slot 27). The "RandomSet<n>"
  sections fill `SceneRandomSet`.

The game links both bodies; `config/game_build.json` `link_aliases` joins
the views' constructors and methods to their providers.

### Forms tried

Scene::ReadStaticModels (0x004ecd60, 4536 code bytes): the "StaticModels"
reader, strict exact. The last difference was the model name's terminator
`staticModels->casters[i].fileName[count] = 0`: retail adds the element
offset to the array pointer first (`add edx,ebx; mov [edx+esi+0x10],0`),
the candidate added the count first. `count` is a function-scope local
that is zeroed with `models` at the top: its leaf is then older than the
`i * sizeof` temporary created at the first `casters[i]`, and VC6 adds the
older leaf last (docs/compiler/OPERAND_ORDER.md 1.2). The clear is inferred
from that order (its value is never read; 4534/4536 without it). A dead
initialisation of `length` instead, or `count` declared at function scope without the early
store, leaves the candidate order. Forms that never moved it while `count`
was first assigned at the strcspn clamp: pointer and index spellings, the
clamp forms, inline helpers, an element pointer local, declaration order,
`count`/`length`/`i` types, `'\0'`, `*(p + count)`, extra uses of `count`,
`(p + i)->`, a count-plus-pointer form, char* arithmetic, `i++` with
`i + 1`, a `follow` local for the sound emitter's model (worse), 0..63
prepended typedefs, 0-33 dead locals and the /G3-/G6, /GB, /Gy, /Gf, /Zp,
/Op, /Ox, /vm* flags.
k-scan: compiled behind 0..63 prepended typedefs, 0x004ecd60,
0x004edfe0 have the same code at every count, so their differences are not
a declaration-count effect (docs/compiler/OPERAND_ORDER.md section 2).

Scene::ReadAnimations (0x004edfe0, 5335 bytes): the "Animations"
reader. Instruction count (1479), calls, EH states and every error tail
match. The random-set loop counts with `i++` and prints `i + 1` (no
`next` temporary), and the strcspn result is its own block-local `dot`:
that loop then keeps retail's strength-reduced entries offset in ebx,
stores/reloads `dot` around strlen and stores an immediate 0 at
token[dot], and the "Cannot find" errors keep retail's two sprintf tails
(4393 -> 5113 of 5335). The frame: the five sound-settings scalars
(flags, oneShotDistance, randomTriggerPercent, oneShot, force2D) are
locals of the `if (strcmp(sound, "") && ...)` block and `automatic` is a
local of the keyFramed block (it serves both GetInt calls there). Both
are needed together; either one alone leaves the frame at 0xd00 (5113).
With them the frame is retail's 0xcfc, slot 0 holds retail's {sequence j,
axes, random-set j, temporaries} and every slot from useLighting (0x24)
up is retail's (5288). heading and pitch as loop-body locals give one
more byte (5289); any other single scalar moved to the loop body gives
the same byte, more of them nothing further.
Left (46 bytes): (1) the low scalar slots. Retail: {dot, automatic} 4,
{fps, the random-set entries-offset spill} 8, animations 0xc, i 0x10,
frontWheelsTurn 0x14, lagDistance 0x18, next 0x1c, tires 0x20. Here:
{spill, i} 4, {automatic, dot} 8, animations 0xc, frontWheelsTurn 0x10,
next 0x14, lagDistance 0x18, fps 0x1c, tires 0x20. So retail lets the
spill reuse fps's home and keeps i's home to itself. (2) The
motions allocation tests and reloads motionCount as [ebx + ecx + 0x1c]
(i offset first) where this gives [ecx + ebx + 0x1c].
Without effect on (1), on top of the form above: fps (alone or with
lagDistance, frontWheelsTurn, tires) in the loop body, in a block around
the loop or in a bare block inside the loop body; any order of the
loop-body declarations; a separate random-set index (`for (int k` or a
function local). Before the form above, 72 scope combinations of
automatic, fps, dot, i and axes were flat too; `automatic` as two
separate bare-block locals around the two GetInt calls gives slot 0
retail's contents and moves the spill into the first one's home (5129,
frame still 0xd00). Reusing `automatic` for dot loses the store/reload
shape (4349).
Tried for (2): no `table` local or a named count (5268), `table` taken
before the test (3076) or used for the store too (2688), an entries or
entry pointer local (2736, 2869), `i = 0;` or `next = 0;` at the top
of the function (5289, no change).

## Functions

SceneManager.cpp's tagged definitions, in retail order.

### Scene::Tick

- At its retail position, between slot 7 `0x004eaab0` and `0x004eaec0`;
  exact (958 bytes, a calibration case). It was 904/958 with esi/edi
  swapped in the random-set loop and the loop's locals in other frame slots. Two source shapes close it, and each
  alone is not enough: one function-scope `i` serves both loops, which puts
  the random-set counter in the first loop's frame slot (a separate `j`:
  934), and the swapped-in entry is kept in its own variable `picked`,
  joined back into `entry` (reassigning `entry` in place swaps esi/edi:
  928; the register priority split of
  [OPERAND_ORDER](compiler/OPERAND_ORDER.md)). `entry = picked` is exact
  anywhere after the `currentMotion` store. Typing `object` as
  `Character*`, dropping the `character` copy, or declaring `object` first
  change nothing.
- Its random-set pick rounds with the inline-asm `FloatToIntFistp` helper
  (`0x004eadf1`, [INLINE_ASM](compiler/INLINE_ASM.md#inline-asm-float-to-int-helper)), which
  also gives the body its ebp frame, so the unit needs no flag or pragma.
  Emu case `scene_tick`: 0 of 4000 runs differ.
- It reads the playing motion's frame count, fps, transition time and
  looping flag, so the unit includes `src/krusty2/Motion.h`, the
  `Motion` record split from `Motnctrl.h` for wrecker.cpp. `Motnctrl.h`
  itself would bring `Math3D.h`, whose four `static const Vec3`
  constants put `_$E` initializers at the top of the object (the sample's
  object had them). Retail SceneManager.cpp has exactly four vector
  initializer pairs, at `0x004ecb70`..`0x004ecd5c` after `OpenResourceFiles`,
  and they are already `s_UnknownVector689c98`..`689cc8` there.
  No `Motnctrl.h` `__FILE__` string exists in retail (only `Motnctrl.cpp`
  and `D3DIMSoultreeMotnctrl.cpp`), so the original header split is
  unknown; `Motion.h` stays a reconstructed header.
- It was written from the retail disassembly and audited against it: the
  flag bits, the fild/fidiv remaining-time test, the sequence wrap,
  RestartEntry's arguments, the random-set swap condition and the pick
  agree. Retail re-reads the entry as `animationTable->entries + i * 0x44`
  after every store (no cached entry pointer) and keeps `sequenceLength` in a
  stack byte. The character advance (AdvanceMotionInterpolated, Character
  slot 7 `0x004a70c0`, for "UseBlendedKeys" entries, AdvanceMotion
  `0x004a6bb0` for the others) is written out at both sites, as retail
  expands it. The pick lies in [-0.5, count - 0.5), inside int.
- Retail's quirks, kept: the random-set loop tests the key-framed bit of
  `entries[i]`, with the set's index into the entry table, not of the set's
  entry; a one-motion sequence that restarts passes the motion index,
  converted to float, as RestartEntry's time; and the frame-time argument is
  not used, the game's frame time scaled by the replay speed drives the
  entries and GameObject::Tick. SceneManager.cpp tags it `//! retail-quirk`.

### Scene::ReadFog

`0x004ebdb0`, exact. It reproduces a retail bug: the haziness range check
tests the visibility again.

### Scene::ReadEnvironment

`0x004ebfc0`, exact. Its log reports the terrain file as the ecosystem file
and the particle texture as the detail texture, as retail's does.

### The vector constants

The zero vector and the three unit axes
([MECHANICS.md](MECHANICS.md#the-vector-constants)); nothing in the
file reads them. Retail's initializers (`0x004ecb70..0x004ecd5c`) follow
OpenResourceFiles: the zero and x ones come before ReadStadium (`0x004ecc10`),
the y and z ones after it. A dynamic initializer is emitted where its object
is defined ([UNITS.md](UNITS.md#rules)), so the four stand after
OpenResourceFiles.

### Scene::ReadAnimations

`0x004edfe0`, a near miss: 5289 of 5335 bytes. Instructions, calls, EH states
and the 0xcfc frame match; retail lets the random-set entries offset share
fps's home and keeps i's to itself, and reloads motionCount as
`[ebx + ecx + 0x1c]`. [Forms tried](#forms-tried) and
[the forms of 2026-11-28](#readanimations-0x004edfe0-forms-tried-2026-11-28)
hold the diagnosis and what was tried.

2026-12-20: a declaration-count scan (k = 0..63, scored with
`sweep_variants.score_target`) gives 4301/1361 at every k;
`tools/frame_search.py` is again a model gap; `tools/register_web.py` point
swaps at +0xa50 and +0xa66 (the motionCount reload). Stays R.

## Not reconstructed

- `0x004f17a0` lies after the player-record initializers that open
  SelectGamePicProcs.cpp.

## Reproduce

```bash
make vc6-gate VC6_ROOT="$VC6_ROOT"
PYTHONPATH=. python tools/run_calibration.py --compiler vc6 \
    --vc6-root "$VC6_ROOT" --profile vc6_o2_mt
```

## Function names

Names given from each function's behaviour (string literals, D3D/DirectDraw
method slots and arguments, callers); the address-derived names they
replace are in Git history. Tier 3 unless the entry says otherwise.

- `0x004e9980` `FindKeyword`
- `0x004eb040` `RestartEntry`
- `0x004eb160` `ReadVector`
- `0x004eb300` `ReadColor`
- `0x004eb480` `ReadFlags`
- `0x004eb570` `ReadLight`
- `0x004ebdb0` `ReadFog`
- `0x004ebfc0` `ReadEnvironment`
- `0x004eca20` `OpenResourceFiles`
- `0x004ecc10` `ReadStadium`
- `0x004ecd60` `ReadStaticModels`
- `0x004edfe0` `ReadAnimations`
- `0x004ef4c0` `ReadSounds`
- `0x004ef9c0` `ReadSoundSettings`
- `0x004f00e0` `CountTexture`
- `0x004f0310` `AddResource`
- `0x004f0390` `CountModelTextures`
- `0x004f0d20` `CountObjects`
- `0x004f0ec0` `ResolveSltPath`
- `0x004f1130` `CountTextures`
- `0x004eaec0` `FindEntryByFileName`
- `0x0043a330` `AddCollisionPoint` (the view in this file; the name
  krusty2's CollisionPoint.cpp gives the same address)

## ReadAnimations 0x004edfe0: forms tried (2026-11-28)

Still 5289/5335. A /Z7 frame-layout report shows that, besides the low
scalar slots, retail swaps two buffers: retail orders the frame attach,
list[0x84], sltPath[0x104], vuePath, while the candidate gives attach,
sltPath, list, vuePath. The documented density rule ranks sltPath (528)
above list (520), so either a reference to `list` is missing from the
candidate or the rule's tie handling is incomplete here. Forms that left
the score at 5289: `list` declared inside the random-set loop's block,
`sltPath` inside the animation loop body, both, `list` declared first,
`sizeof(list) - 4` in the GetString call, `strtok(&list[0], ...)`, and a
separate `char* token;` declaration. Array-size sweeps (diagnostic only)
give 5263-5285 and fix neither the swap nor the low slots.
2026-11-29, after Scene::Tick closed with a shared loop counter: the
random-set loop counting with its own `set` (block-local, function-scope,
declared first or last), `j` or `token` at function scope all stay at 5289,
so the low slots are not that lever.

## Scene reader callbacks

`src/krusty2/SceneManager.cpp` defines the six logging calls the Scene readers
make. Every definition is an ordinary empty C++ body compiled with authentic
VC6 SP3 and the normal `vc6_o2_mt` profile. Each emitted function matches its
complete three-byte retail body, including stack cleanup. The bodies have no
imports, runtime data, initializers, or code/data relocations.

| Existing declaration | Retail entry | Complete behavior | Direct calls |
| --- | --- | --- | ---: |
| `LogParameter(const char*, const char*, const char*)` | `0x004de580` | `ret 12` | 25 |
| `LogParameter(const char*, const char*, float)` | `0x004de580` | `ret 12` | 12 |
| `LogParameter(const char*, const char*, int)` | `0x004de580` | `ret 12` | 9 |
| `LogParameter(const char*, const char*, const Vector3*)` | `0x004de580` | `ret 12` | 1 |
| `LogDefaultParameter(const char*, const char*, const char*)` | `0x004de580` | `ret 12` | 2 |
| `LogMessage(const char*)` | `0x00464e80` | `ret 4` | 29 |

Each return is followed by thirteen NOPs before the next entry. There are no
receiver or argument reads, logging calls, output writes, or returned-value
assignments. The reconstructed definitions therefore add no such effects.
They remain separate functions: the shared retail return address does not prove
that the original methods were identical. Names (tier 3), overload grouping
and the `LogDefaultParameter` distinction remain provisional.

### Owner

`SceneCallbacks.cpp` defined the six alone until W4 U5 (2026-12-08) merged it
into SceneManager.cpp, which defines them ahead of Scene's constructor with
`//! order` tags. Both retail bodies are identical-code folds that place no
owner: `0x004de580` sits in QuarryStuntEvent.cpp's code and `0x00464e80`
inside FollowCam.cpp's span, and many classes' empty methods share them.
The evidence is the class's unit (provisional): SceneManager.cpp defines
Scene's constructor and its other methods, the eleven readers that make
these calls among them. Scene's vtable does not hold the six (they are not
virtual). The objects' code is unchanged: SceneManager.obj gains the six
COMDATs and nothing else.

### LogDefaultParameter

ReadEnvironment (`0x004ebfc0`) reports a texture name it read with
LogParameter and one it fell back on with LogDefaultParameter. Both bind to
the empty body `0x004de580`. Were both calls to one function, VC6 would
cross-jump them; retail keeps them apart, as calls to two functions the
linker folded would be ([SCENEMANAGER.md](#views-declared-in-scenemanagerh)).
SceneManager.cpp tags the definition `//! codegen`.

### Receiver and call evidence

Scene's primary vtable is `0x0055786c`, with COL `0x0055ecc8`, object offset zero,
and literal RTTI name `.?AVScene@@`. Parsed Scene, GameObject, and BaseObject
relations all have PMD `(0, -1, 0)`. The complete 338-byte Scene constructor at
`0x004ea660` preserves its incoming ECX in ESI, calls GameObject on that same
pointer, writes the Scene vtable to `[esi]` at `0x004ea6f7`, and returns ESI.
The native fixture also checks Scene's `0x8cc` size and zero-offset GameObject
conversion.

The regression checks all 78 actual COFF call relocations against decoded retail
destinations in eleven complete readers: ReadVector, ReadColor, ReadLight, ReadFog,
ReadEnvironment, OpenResourceFiles, ReadStaticModels, ReadSounds, Load, CountObjects,
and CountTextures. Each saves the incoming primary Scene pointer and restores it to
ECX at these direct call boundaries. All 52 registered SceneManager bodies,
including its constructor and these eleven readers, remain full strict matches.

Six representative instruction sequences independently check the argument
shapes. The callers push section/key/value or one formatted-message pointer;
the float occupies one four-byte stack slot, the integer example is a masked
flag, and the vector example passes the pointer loaded from the scene-light
record. No float-to-double promotion or secondary-object adjustment is added.
For example, ReadLight calls the string form at `0x004eb623`, vector form at
`0x004eb6c7`, integer form at `0x004eb70d`, float form at `0x004eb961`, and
message form at `0x004ebb76`; ReadEnvironment calls the separately declared
folded form at `0x004ec3c3`.

### Native validation

`tests/test_scene_callbacks.py` compiles SceneManager.cpp, and a copy of the
six definitions taken from its text after the class header, which it links
with `tests/fixtures/scene_callbacks.cpp`. It verifies the six strict bodies
in the unit and in the copy, the unit's 54 other cases, the 78 call
boundaries, and **36,864 native calls**: 256 storage patterns, eight argument
patterns, three receiver arrangements, and six methods. Every call checks the
complete prepared Scene-sized storage and adjacent guards. Receiver arrangements
are prepared raw storage, a no-access page, and null; arguments include null,
prepared storage, and unreadable pointers. Unexpected memory access is a test
failure. The eight float arguments are finite bit patterns; this is not a
floating-point exception-context test.

These are deliberately bounded tests of the emitted no-access bodies, not
constructed C++ Scene lifetimes, an executed scene loader, or a working game.
The full retail matches establish each return instruction's behavior; native
execution checks the actual source-defined calling boundaries. Other unresolved
scene/game dependencies remain outside this slice.

Before the game linked, the isolated real build `build-l12kgew3` compiled 240
translation units and removed exactly these six unresolved names, **290 to
284**, with none added.

```powershell
$env:PYTHONPATH = '.;tests'
$env:VC6_ROOT = (Resolve-Path work/vc6sp3-disc).Path
$env:MCM2_EXE = (Resolve-Path work/game/mcm2.exe).Path
python -m unittest test_scene_callbacks -v
```
