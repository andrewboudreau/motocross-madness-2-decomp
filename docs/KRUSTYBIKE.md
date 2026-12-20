# KrustyBike.cpp

`src/krusty2/KrustyBike.cpp` with `KrustyBikeCore.h` (the class) and
`KrustyBikeTypes.h` (the records and views it uses): the racing motorbike, a
[Bike](BIKE.md) with the race around it. It runs the rider's tricks and their
score, turns his head toward the nearest rival, keeps the lap, gate and finish
records, sends the bike's state to the other players and to the replay and
rebuilds a remote, replayed or ghost bike from those states, and handles spawn
protection and force feedback. The unit's `__FILE__` evidence and bracket are
in [UNITS.md](UNITS.md#physics-unit-evidence), its xrefs and
extent in [UNITS.md](UNITS.md#unattributed-text-gap-map-and-attribution) and its Math3D vector set (XCU
155-158) in [UNITS.md](UNITS.md#dynamic-initializers-e-and-unit-attribution); the definitions follow retail
order ([UNITS.md](UNITS.md#definition-order)). Two
KrustyBike members, the AI bike's physics step and its racing line, are
emitted in BikeAI.cpp ([BIKEAI.md](BIKEAI.md)).
[MATCHING.md](MATCHING.md#krustybike-and-tire-with-bindings)
has the unit's promotion and the shapes measured on it.

The `//!` tags in the source point at the entries below, which hold the
evidence, the status and the forms tried. Scores are strict, relocations
resolved, as the command below measures them;
[NONEXACT.md](NONEXACT.md#krustybikecpp) has the linked census's diagnosis of
each function not yet exact. Reproduce:

```bash
python tools/run_physics_samples.py --strict --source src/krusty2/KrustyBike.cpp \
  --vc6-root "$VC6_ROOT" --exe "$MCM2_EXE"
```

## Class layout

- RTTI, vtables and vptr writes: `python3 tools/find_class.py KrustyBike`. The
  tables sit at +0 (`0x00554548`, 103 slots), +540 (`0x00554514`, the
  D3DIMSoultreeCharacter base) and +5644 (`0x005544a4`, the GameObject
  virtual base).
- `sizeof(KrustyBike)` is 0x1638; the header asserts it as `0x160c + 0x2c`.
  KrustyBike's own members run from 0x734 to 0x1608, where the compiler places
  the vtordisp, and the virtual base follows at 0x160c.
- The destructor body `0x00491540` is entered through the scalar deleting
  destructor `0x00497c40`, which adjusts from the virtual base. It frees the
  lap and gate time tables (`__FILE__` lines 0x8bb and 0x8be); Bike's
  destructor body runs after it.
- KrustyBikeTypes.h's `Kb` structs are views of objects the bike reaches
  through inherited members whose types are generic; KrustyBike.cpp casts to
  them where it uses them. The decoded overrides confirm their offsets; their
  names are inferred (tier 3).
- `KbRecorder` stays a view of the KrustyVCR that `netRecorder` holds.
  Typing `netRecorder` as KrustyVCR moves BikeRace::CreateRacers 6 bytes
  unless KrustyBikeCore.h keeps a declaration in the view's place *and*
  Create keeps its cast of `ghostVcr` with nothing left to convert: two
  no-op forms, which the bytes alone do not justify (W6 T4).
- Member, method and helper names are provisional (tier 3) unless NAMING.md
  gives another tier, and the source's descriptions of the functions are
  readings of the decoded bodies (tier 3). The name evidence that sat in the
  headers is in
  [NAMING.md](NAMING.md#name-evidence-from-source-comments).

## Fields

Three member types follow from how other units read the members; each has a
`//! codegen` tag pointing here.

- `isRemote` is `unsigned char`: RaceStatus `0x004e63e0` zero-extends it
  where it passes it on.
- `lapCount` is `unsigned short`: RaceStatus, racesnd and NationalRace
  zero-extend it.
- `loaderKind` is a plain, signed `char`: EventManager `0x0045e9d0`
  sign-extends it.

## Data

The file data is in retail `.data` order. In retail the unit's `.data` opens
at `0x0056cab0` with its copies of the grid row tables, which this source
does not define. The network and stall controls (`0x0056cb3c..0x0056cb68`)
follow, then the bike classes' engine sizes `g_BikeClassEngineSizes`
(`0x0056cb6c`, still defined in BikeClassData.cpp) and an unbound 8-byte
record at `0x0056cb80` ([KRUSTYBIKE.md](#owner)).
The rest runs `0x0056cb88..0x0056d0a4`.

- `s_KrustyTricks` (`0x0056cb88`): six `{id, name[32]}` records. CreateWrecker
  (slot 97) registers the wrecker's indexed clips by these names. Retail keeps
  the two "BackOver" entries as separate records.
- `s_kbTrickLength` (`0x0056cc60`) and PickTrick's twelve 0x50-byte rows
  `s_kbAiTrickRows` (`0x0056cca0..0x0056d05f`): both tables equal retail's
  bytes `0x0056cc60..0x0056d060`.
- `s_kbTrickFrame` has 32 entries where retail's table has 16: UpdateRiderPose
  also indexes it with a chained trick (motionIndex 16 + trick, 16..31) and has
  no bound there, so retail reads the 16 words that follow it (tier 1 bytes,
  tier 2 owners). Entries 16..31 copy those words: `s_kbTimeTo60Armed`
  (`0x0056d0a0`, initially 1), a zero pad word, KrustyBike's TypeDescriptor
  (`0x0056d0a8`: the type_info vftable `0x00558f4c`, a spare 0,
  ".?AVKrustyBike@@" and its NUL) and the "RiderMorph.mbf" (`0x0056d0c4`) and
  "Interpolate" literals. So chained tricks hold as in retail: the window
  opens for chained tricks 0 (frames 2-3), 1, 3 and 8 (frames 1-2) and never
  for the others. Only the debug overlay's stopwatch rewrites
  `s_kbTimeTo60Armed` (0 would move chained trick 0's window to frames 1-2);
  the copy keeps the 1.
  [BUILDING.md](BUILDING.md#chained-trick-frame-overread) has the
  decoding, the writers of motionIndex and the emulator check.

## Functions

In source order. Exact unless the entry says otherwise.

### Helpers

- KbRandUnit: `rand()` scaled to [0, 1) by 1/32768 and returned through a
  float local. A plain return lets VC6 fold the caller's later scale factor
  into the constant; the local keeps the two multiplies
  (ResolveSubstepCollisions' damage, the loader's line offset). EvaluateCrash
  writes its random kick with plain `rand() * (1/32768)` locals instead: there
  the inline moves the temporary's slot (its `targets.json` note).
- KbLength: |v| with an exact-one shortcut. IntegrateMotion's tail (slot 14)
  returns the pooled 1.0f through the FPU, which a plain member store of 1.0f
  does not reproduce. The squares are added one statement at a time: a
  one-line sum loads them in a different order.

### PickTrick

`0x0048d780` (291 bytes, `ret 0xc`): the AI trick pick that the racing line
(`0x00414370`, [BIKEAI.md](BIKEAI.md#updateairacingline)) calls. Exact
(291/291).

Checked against the retail disassembly: the row search (`fcomp; test ah,
0x41`, so t > minTime) and the `row < 0` exit, the group switch (0, 1, 2,
else fail), the second-group fallback, the index
`rand() * (1/32768) * count - 0.5` rounded by retail's inline fistp helper at
`0x0048d834` (floor of the product, ties to even), the aiKind byte (`+0x734`),
the slack test (`test ah, 1`: slack < 0.1 fails) and the hold-time product
order. The helper (FloatToIntFistp.h,
[INLINE_ASM.md](compiler/INLINE_ASM.md#inline-asm-float-to-int-helper)) also gives the function
its ebp frame. Emu case `krusty_trick_pick`.

Shapes:

- The parenthesised `rand() * (1/32768)` and the named `hold` local keep
  retail's product order (rand times 1/32768 first). Written without them, VC6
  multiplies by count first and folds 1/32768 * 0.8 into one constant, and the
  hold time then rounds differently in its last bit.
- Retail has one failure epilogue, placed after the row search, that the
  row < 0, bad-group and short-slack exits all jump to. Inferred from the
  bytes: the body is nested in `if (row >= 0) { ... return 1; } return 0;`.
  With `if (row < 0) return 0;` up front and `return 1;` last, VC6 gives the
  bad-group and slack returns their own epilogue copies (320 bytes, strict
  61); a `goto fail` still copies it for the slack exit (306). With the
  function ending in `return 0;`, all three share it (291/291).

### LookBackAtNearestRival

`0x0048e280`. The bearing is `(float)(atan2(d.x, d.z)) - savedYaw`: the
parenthesised operand of the cast keeps the dead duplicate of the x argument
around `fpatan` and pops it before the yaw `fsub`, as retail does; the other
spellings are in
[OPERAND_ORDER.md](compiler/OPERAND_ORDER.md#source-shapes-measured-on-the-physics-class-c-near-misses).
`(x * 0.36963f) * 0.7f` keeps the two multiplies. The head turn it starts
(motionIndex -1) is played by UpdateRiderPose (slot 102).

### SelectRiderPose

`0x0048e3e0`, slot 89, overriding Bike's `0x00406ae0`. Not exact: 2729/2744
(2707 bytes plus the 4- and 5-entry jump tables to `0x0048ee98`, `ret 4`; the
extent matches), 717 of 718 instructions aligned.

Decoded from retail (tier 2 shape; names tier 3), it is Bike's with four
differences:

- With `pad_0x5B8` set (Vehicle.cpp clears it; UpdateRiderPose tests it with
  crashState): a fixed steer pose (poseIndex 3, poseState 4, poseBlend 1,
  poseLeanBlend 0) and the state-1 mapping of controlInput.x to poseParam,
  without touching steerPoseState.
- A local (not AI, remote or ghost) rider, airborne and uncrashed with both
  wheels more than 2.5 clear of the ground, starts the head turn `0x0048e280`
  (control 9 while the crossover pose runs) or a trick `0x0048d910` picked by
  controls 6/7 and the stick sector (slot 88), and returns.
- No lean pose (leanPoseMin/leanPoseMax): backingUp selects pose 16 (BackUp)
  instead.
- The crossover smoother chases crossupScale * controlInput.x clamped to
  [-1, 1] (`0x0048e828..0x0048e85f`: `fld [esi+0x63c] ; fmul [esi+0x504]`,
  then the -1/1 clamp).

The rest (crossover pose, slip and steer pose, both steerPoseState machines)
is Bike's. Both jump tables (`0x0048ee74`: cases 1..4, `0x0048ee84`: cases
1..5) were checked case by case against the source, as were every threshold,
comparison sense and stored field.

Rounding: retail converts the pose position with its inline-asm fistp helper
at `0x0048e61f`, `0x0048e6f0` and `0x0048e7c5`
([BUILDING.md](BUILDING.md#rider-pose-selection-rounding)). The steer
axis smoothedValue is not bounded anywhere this file can show (the AI writes
(lean + 1) * 0.25, the player's axis is smoothed toward its target). The
helper also gives the function retail's ebp frame, so the unit needs neither
`/QIfist` nor a frame pragma.

The shape is the one [BIKE.md](BIKE.md#selectriderpose) lists for Bike's copy:
KbAtLeast as `x > lo ? x : lo` (retail branches to the shared lower-bound
exit, `fcomp lo; test ah,0x41; jne LO`; KbAtMost's spelling is inert),
`(t * -0.25f) + 1.0f`, crossover case 1 storing poseParam before the state,
the smoother step through KbAtMost, steer case 1 with the state store inside
each arm, each clamp taking its expression straight (one shared
`x = EXPR; KbRange(x, ...)` let VC6 merge every arm, 173/2744), one
function-scope `idx` (retail's `[ebp-4]`), the steer lead named before the
pose stores, and `(lead * 3.99f) - idx` at sites 1 and 3 (unparenthesised,
VC6 puts the crossoverPose test and the poseState store between the `fmul`
and the `fisub`, 2715; the same form lifts Bike's copy from 2367 to
2381/2396).

What remains is one instruction, the same as in Bike: in the smoother reset
retail loads `esi+0x644` and 1.0f between `fld smoothTime` and
`fcom FLT_MAX`; VC6 issues the `fcom` first. The reset is BikeA644::Reset
(Bike.h), the expansion that Bike::ResetDynamicState (exact) and Bike's
override share; the member call gives the same bytes as the open-coded
stores. BIKE.md lists the reset forms tried there.

- Tried without effect: swapping the smoother and initialTime declarations,
  `!crossoverPose`, a smoother-reset helper, `idx` before `x`.
- Worse: the lead named before `idx = poseIndex` (2687).
- Ruled out earlier: a `const float&` conversion helper (it drops the
  binary32 store, a behaviour change at 53-bit precision); `1.0f - t * 0.25f`,
  `1.0f + t * -0.25f` and `-(t * 0.25f) + 1.0f` (all fold); both clamp helpers
  flipped (the same as KbAtLeast alone); `smoothTime > t ? t : smoothTime`.

Emu case `kb_select_rider_pose`.

2026-12-20 (R): `tools/register_web.py` finds every register on its own
partner (589 of 718 aligned); shift-normalised 0.998, all 91 jumps on
target. The 2 differing instructions are one block's order. Confirmed.

### UpdateRiderPose

`0x0048eea0`, slot 102, overriding Bike's `0x00407440`. Not exact: 1396/2920
(2960 bytes against retail's 2920, `0x0048eea0..0x0048fa08` with the 8-entry
switch table at `0x0048f9e8`), 749 of 753 instructions aligned (2026-12-19;
was 609 and 740);
[MATCHING.md](MATCHING.md#far-near-miss-triage) row 23 has the triage. Calls, the
0x50 frame, every branch, constant and store match.

Measured:

- `int remote = a || b;` (not an if and an assignment) gives retail's
  `cmp [g+0x3428], ebp`.
- The rider's pose-16 test reads the member poseIndex (the bike-side test
  reloads it), which stops VC6 threading the idx == 16 path past the 11..13
  test.
- The head-turn look value is computed after each join (a per-arm
  `headTurnAngle * 0.71f` folds 0.24 * 0.71), and the turning value is a local
  (retail's dt-slot temporary). `(x * 0.36963f) * 0.7f` keeps the two
  multiplies.
- The crash clamp is Bike::UpdateRiderPose's min(max(t, 0.25), 0.75) through
  KbMinF and KbMaxF: retail spills t to the dead dt slot and loads it twice,
  once as max's result and once for min's compare. The former
  `t > 0.25f ? KbMinF(t, 0.75f) : 0.25f` kept t on the x87 stack.
- The trick chain (2026-12-19, by the
  [cross-jump rule](compiler/CROSS_JUMP.md#the-rule); 609 -> 1396, aligned
  740 -> 749): a switch on `motionIndex % 8` whose cases each test the three
  blocked directions and call StartAltTrick themselves, and the two
  advance calls written at the end of both arms of the pending-trick test
  (inferred from the bytes). VC6 cross-jumps the eight calls into the last
  case's, so each case ends `je skip; jmp call` as in retail, and the
  pending-trick else block (`+0x153c = 0`) goes after the advance and jumps
  back into it. Either change alone gives 635 (the predicate as an inline
  `return a && b && c` and its spellings, `!(a || b || c)`, if/return, a
  blocked predicate, nested ifs at the call site: all 609, the same code).
  The inverted test with the copies is the same code as the plain one.

Left: VC6 cross-jumps the head-turn arms differently. Retail keeps the + side's
hold block (the - side jumps into it after `fld head`) and the - side's
`1558 = angle; 1550 = target` tail (rivalBearing, rivalBearingScaled). The
store order of the hold block moves the merge: headTurnAngle,
headTurningToRival, rivalBearing (`1554/154d/1558`) gives retail's per-arm
schedule without the merge; `1554/1558/154d` merges into the - copy. Tried:
one `head` shared by both sides merges the hold blocks into the - copy
(retail keeps the + copy); head, angle and target shared merges every arm
(752 against retail's 753 instructions, 52 differing).
On the 2026-12-19 form: in retail the + side's final-else retarget
(`fstp [+0x1558]; mov eax, target`) jumps into the - side's copy (the one
written last), and the - side's hold block into the + side's after `fld
head`; VC6 merges the - side's retarget into the + side's and keeps both
hold blocks. Every order of the two retarget stores in the four retarget
arms (16) and of the three hold stores on each side (36): 1396 at best.
The - side written first moves the layout (aligned 646); `head` or `target`
declared once for both sides 911-971 (2848-2904 bytes); `angle` or
`toRival` declared once: unchanged.

The head turn's members: headTurnAngle (`+0x1554`) is the current head angle
and rivalBearingScaled (`+0x1550`) its target, rivalBearing (`+0x1558`) scaled
into the pose range; headTurningToRival (`+0x154d`) is the turn and
headTurningBack (`+0x154e`) the return to straight ahead. The function reads
the trick tables `s_kbTrickLength` and `s_kbTrickFrame` ([Data](#data)) and
blends four poses through `0x004a9050`
([BUILDING.md](BUILDING.md#four-pose-motion-blend)). Emu case
`kb_update_rider_pose`.

2026-12-20: shift-normalised 0.982 against the census 0.991 (137 of 144
jumps on target). The trick-chain form of 2026-12-19 is in; the head-turn
arms' retarget and hold blocks still merge the other way, as recorded
above. No new form; stays.

### Constructor

`0x0048fa60` (532 bytes, `ret 8`: flags and the hidden most-derived flag).
The GameObject virtual base is built only for the most-derived object
(`GameObject(1)`), then `Bike(flags)`; SEH handler `0x0054bc9d`. The rest is
member initialisation. Exact.

VC6 fills the load delay of the `+0x1540` kVec3Zero copy with two stores a
fixed distance from the end of the block, so hasFullState and wrecker are
written after nextLapGate, where retail has them; written right after the
copy, VC6 hoists forceGatePass and nextLapGate instead (472/532).
[MATCHING.md](MATCHING.md#krustybike-and-tire-with-bindings)
has the rule and its 2026-11-14 re-measurement, and
[VEHICLE.md](VEHICLE.md#constructor) the constructor that does not follow it.
The statement order is the evidence; the original grouping of these stores
is not otherwise known.

### Load

`0x0048fc80`: 5384 bytes (5366 of code, 2 of padding and the 4-entry jump
table at `0x00491178`), `ret 0x7c`. Exact. It is not a vtable entry
(KrustyBike's and Bike's slot 40 both hold `0x00503de0`); Bike's own loader
`0x004079c0` (`ret 0xa0`) is called directly with `this`, like
Vehicle::LoadVehicle. Five `new(__FILE__, line)` sites give it an SEH frame
(states 0..4, handler `0x0054bd32`). Literal names: the sixteen trick
motions with and without the `b` prefix, their `Alt` variants,
BikeAndRider.col, Bike.col, RiderMorph.mbf, the eleven network setting names
and the Collision memory tag.

Retail quirk: a dead `cmp eventType, 0` survives as an if/else whose arms
store the same 100.0f into aiCrashImpactLimit, tail-merged by VC6 (the
original values were presumably tuned equal). Written so, it also restores
the register rotation of the whole tail.

Shapes the match depends on:

- The `setup ? setup->x : 0` call arguments are jump-threaded in groups by
  type: the six float fields zero their temporaries with immediate stores and
  form their own chain (ending in a `jmp +0`), the int ones share the zero
  register. So KbBikeSetup's fields from `+0xc` to `+0x20` are floats.
- `Vec3 points[2]` lives at function scope next to `localFlag` (frame slot
  0x40, frame 0xbc) and is cleared with two memsets: block scope moved it to
  0x14, and named locals or brace initialisation produced immediates or
  temporary copies.
- A local `VehicleSmoother* axis` keeps the steer axis in one register for
  its three stores, and 0.42210004f is needed for retail's `0x3ed81d7f`
  (0.4221f rounds to `0x3ed81d7e`).
- 0.001f is kbSecondsPerMillisecond, a constant of the unit's own: it sits in
  KrustyBike.cpp's `.rdata` (`0x005541e8`) between 1/3600 and the first
  vtable pointers, not in the shared `__real@4@` pool at `0x005507d4` that the
  remote update uses for its own 0.001f. Only the loader's three millisecond
  settings read it.

### IsSpeedGainBelowLimit

`0x004919a0`. Not exact: 151/230 (230 bytes against retail's 229).
Registers and scheduling differ (linked census of 2026-12-07: 6 of 52
instructions differ with registers masked, each block holding retail's
instructions in another order). In the true arm retail loads the `+0x60c`
index into edx and subtracts before the `xor eax, eax` (+0x68, +0x6e), where
ours subtracts after it (+0x6a) and loads the index into esi after the `cmp`
(+0x73). In the else arm retail keeps the game in eax and the index in edx
(+0xa4, +0xaf), ours the other way round. The two tables are function-local
arrays.

- The base bytes (151): level and row int locals, a flat
  `(&b[0][0])[row * 3 + level - 1]` index, swapped products, an else arm;
  index spellings (level-first sums, pointer rows, inline accessors,
  top-level locals); inline accessors for the difficulty, eventType, the
  supercross test or the level (each alone or together), a row local before
  the speed gain, a separate level local, a six-float flat table, and
  returning the comparison directly.
- The base bytes or fewer: type and level int locals in either order, flat
  sums, `== 3 ? 0 : 1`, `!(== 3)`, `3 !=`, `else` arms and a scale local.
- The else arm gets retail's registers (the game in eax, the index in edx)
  when the true arm binds `TrackGame&` (100/229), uses
  `i += eventType != 3 ? 3 : 0`, or comes second (`if (!aiKind)`, the wrong
  layout); the true arm then still loads `+0x60c` after the `cmp` into the
  eventType register, where retail loads it into the game's register before
  the `xor`/`cmp`. A true-arm `TrackGame*` local gives the else arm retail's
  registers but holds the game in eax with `setne dl` (100/230).
- Worse: a TrackGame* local for both arms (22), a `>` compare, a shared
  speedGain or limit local and a conditional row pointer (123, 59, 26, 22), a
  named factor (93), `!= 3 ? 3 : 0` added to the flat index (95), a bool row
  (115).
- The same code (2026-12-07): mode/settings reference or pointer locals, a
  block around the test and a row pointer; TrackGame locals give 100. The
  block-scoped array lever does not apply (both tables are filled before the
  branch).

The 168- and 84-variant sweeps are in its `targets.json` note.

2026-12-20 (R): `tools/register_web.py` finds point swaps only (eax/edx
at +0x7f and +0xb0, esi at +0x7f; 47 of 52 aligned); shift-normalised
0.847. The sweeps above cover the expression spellings. Confirmed.

### UpdateWheelDriveForces

`0x00491b70`. KbFloat passes linearSpeed and driveForceScale to the engine's
DriveForce: passed straight, a member makes VC6 push the raw dword, where
retail loads the value on the FPU (`fld` / `fstp [esp]`), which is what a
float-returning accessor produces. So KbFloat stands in for the original
inline float getters (tier 3). The ramp's scale `360.0f / 0.3562f` folds to
1010.66815f, the float retail holds, so the ramp is 360 at a back-up phase of
0.12. The race flag it tests is BikeRace's isRacing (`+0x18a`).

### FindPlacement

`0x00491d10`, slot 11. Not exact: 548/1296 (the same length); the prologue,
frame 0x20 and lim in ebp match. [MATCHING.md](MATCHING.md#far-near-miss-triage)
row 70 has the triage. The event decides the placement (TrackGame's
eventType, `+0x2d74`, 0..5), and the query is the base class's with per-event
ranges.

- Retail's two copy paths fall off the end without setting a result. The
  returns give the value retail leaves in eax: the last word of the copy,
  the bits of `outPosition->z` (zero when the stored position has z == +0.0),
  and `outForward` (nonzero) on the default path. A fall-off-the-end spelling
  loses bytes and keeps other bits in eax
  ([BUILDING.md](BUILDING.md#second-sweep-non-exact-linked-bodies)). The
  callers ignore the value; emu case `kb_find_placement`.
- flag and lim are assigned in both arms: an initialiser plus a conditional
  store keeps 0 in edi and spills lim.
- Every game read goes through the shared global, with no `TrackGame* g`
  copy: retail keeps it in ebx but reloads it after case 4's
  `*outForward = bodyForward`, a store that may alias the global (aligned
  275 -> 309, 526 strict, 1288 bytes).
- The tag ball's position is its soultree physics base's (`+0x0c`).

Left: the mode 2/3 normalise joins after its invsqrt arm (retail: after the
zero arm, the invsqrt arm jumps back) and its query call is cross-jumped
into the case 1/5 call's tail where retail's goes into case 4's (the shared
case 0/4 call is homed in case 4 in both).

Tried:

- On an earlier body (523/1296, 1300 bytes), whose mode 2/3 copy path ended
  with `break` (retail returns there; it does not fall into case 0) and
  copied position from `*outPosition`: `d != 0` first, a Vec3 ternary,
  `*outForward * inv` and an inv local do not help (494-523).
- A return per arm of the 2/3 normalise gives retail's arm layout (the zero
  arm falls into the call, the invsqrt arm jumps back to it), but the call's
  register choice then differs from case 4's tail, so it is not cross-jumped
  (1392 bytes; 271 aligned instructions against 275, 341 strict against 523).
- 2026-12-19, by the [cross-jump rule](compiler/CROSS_JUMP.md#the-rule)
  (548/1296, aligned 353 of 408): the shared query-call tail is homed in
  the tag case in both builds now; what differs is the nationals call,
  which retail cuts at the tag tail's `mov ecx, [esi + 0x1f4]` (its
  `&position` push comes after the two member loads) and ours at the
  baja tail's (the push scheduled first). The normalise as `!= 0.0f`
  first 526; a return per arm 342 (VC6 then interleaves the invsqrt arm's
  call with its multiplies, where retail's arm ends `add esp, 4` before
  the jump back), the same with `!=` 341; the tag case after the baja
  case 518/1324, with `!=` 475/1320.

2026-12-20: shift-normalised 0.836 against the census 0.867 (16 of 24
jumps on target). The 2026-12-19 cross-jump record stands: both builds
home the query-call tail in the tag case, and the nationals call joins
another copy because of its push schedule. Stays.

### SendStateDelta

`0x00492ad0`, message 13; the full message 1 is SendFullState `0x00492670`.
Not exact: 192/2315 (2312 bytes, frame 0x34 exact), 631 of 641 instructions
aligned; [MATCHING.md](MATCHING.md#far-near-miss-triage) item 2 has the triage and
the later forms.

All that differs is the record-interval branch and what it drags along.
Retail keeps the full-message block at the end, entered by
`jne deltas; jmp sendFull` from the record branch and by
`push 0; jmp sendFull+1` (record known to be zero) from the network branch,
and the register choice in the network branch follows. With the shared
`sendFull` label VC6 places the block at the end too, but inverts the record
test (`je sendFull; jmp deltas`) and makes the network branch jump there
conditionally instead of duplicating the push.

- Tried: inline calls, a literal 0, a boolean flag, explicit gotos to
  `deltas`, swapped branches, an inverted test with an empty then-block and
  an explicit final return.
- Retail has three physical full-send copies (two early ones with their own
  epilogues, and the end block the `je` early returns use). A physical
  `{ SendFullState(..); return; }` in both branches gives, through VC6's
  cross-jumping, retail's local shape (`jne deltas` and `push 0; jmp home+1`),
  but keeps the first copy (record branch, inline) as the home and drops the
  end block (2295 bytes, 78 differing instructions). `goto deltas` with
  inline calls moves the block inline after the record branch and the network
  copy to the end (2337-2348 bytes).
- With the network copy passing 0, a record copy passing a constant (`1`)
  leaves one differing instruction (`push 1; jmp end+1` for retail's
  `jmp end`, 2317 bytes); with `record` the record copy and the end block are
  identical and VC6 keeps the record copy as the home, early returns included
  (2295 bytes). Equal-value spellings (`record + 0`, casts, a copied local,
  `record != 0 ? record : 1`), per-copy inline helpers, `if (0) goto`, dead
  statements, an explicit end return, `if (!record)` order and `goto deltas`
  forms leave the home there. So retail's end block was the home at the
  merge; the cause is open.
- One end call taking an `int arg` that each path sets (record, or 0 on the
  network path) is worse: 30-127 differing instructions against 11.
- A `full` flag set from either interval test and an
  `if (full) SendFullState(..); else` around the delta code (2339-2347 bytes,
  109-128 strict), or tested before the deltas (2358 bytes, 360 strict but
  617 aligned), keeps VC6's layout too.
- 2026-12-19, by the [cross-jump rule](compiler/CROSS_JUMP.md#the-rule):
  retail's end block (`push ebx` at `0x004933c1`) falls into the epilogue
  every early `return` jumps to, and the network copy's `push 0; jmp`
  enters it after its first push, which is why retail pushes `record`
  before the frame-time load: the cut splits the block before scheduling.
  The record and network tests meet at the delta code, a block with code,
  and for that shape the rule keeps the first copy, which is what VC6 does
  with per-arm copies (152/2295, aligned 629). The rows that keep the last
  copy need a jump block or a folded test after the arms; the chain as the
  then-arm of `if (LpNetworkInterface || (record && netRecorder))` with
  `else return;` is the same code (152/2295), and the network copy passing
  0 explicitly too.

Shapes that matter:

- KbSub through an out-pointer keeps `diff` a 12-byte slot; the operator form
  is scalar-replaced and repacks the frame.
- One `ping` next to `message` overlays the dead `d` slots.
- The angular-velocity and angle limits are 2 pi, not 30. KB_DELTA_FITS
  stands for the range test, which retail writes out at every use.
- `scratchVector[1] += turnRate` and KbCopy before
  `state->angularVelocity.y += turnRate` make VC6 load turnRate first; a
  plain aggregate copy before `.y +=` gives the read-modify-write order.

2026-12-20: shift-normalised 0.974 against the census 0.986 (48 of 52
jumps on target). The 2026-12-19 cross-jump record stands: the record and
network tests meet at a block with code, so the rule keeps the first copy,
and retail keeps the end block. Stays.

### InterpolateNetworkState

`0x00493660`: the update of a bike driven by received states (a remote
player's, a replay's or a ghost's). Not exact: 2351/8558 (8551 bytes against
retail's 8545); the frame (0x58) and stack slots match retail
(`tools/frame_layout.py`), and 70 of 2203 aligned instructions differ.
[MATCHING.md](MATCHING.md#far-near-miss-triage) item 1 has the triage and the latest
rounds. The unit binds its float constants in
`src/krusty2/KrustyBike.bindings.json`: 100.0f is `0x005505ec` (three `fmul`
here), and the pose bytes of `0x00492670` and `0x00492ad0` scale by 255.0f at
`0x00551420`.

What fixed the shape so far:

- 4-byte locals are declared at function scope in retail slot order (ratio,
  dist2, len, reset), ahead of the 12-byte vectors (step, delta, savedPos,
  localFwd, localUp).
- An `int k` state index (not a `cur` pointer) gives retail's registers
  through the live-game interval code.
- The race clock is read in each replay-mode arm. VC6 hoists the common load
  above the mode test either way; a `float clock` local costs the entry
  registers (g and race in edx/ecx for retail's ecx/edx, 2342 -> 2349).
- KbWithinWarpBandOf divides by limitSq inside the helper (rather than taking
  the quotient), which stores limitSq before the AllowWarping test as retail
  does.
- Both orientation calls are written in each branch (VC6 cross-jumps the
  second, retail's single deferred `add esp, 0x28`), with the angles passed
  yaw, pitch, roll (`+0x1c` pushed first).
- `float ff = f * f` keeps VC6 from refactoring `f*f*50 + len*f`; the named
  `scale` stays FPU resident across the three `delta * scale` products.
- The pose clamps follow both modes. KB_ABS on a variable gives retail's
  copying conditional negate (`mov edx, eax; jns; neg edx`), where the `abs`
  intrinsic gives `cdq; xor; sub`.
- `states[0]->` is re-read after every call and store (no alias); the lap and
  pose flags are 1/0 if-else stores; the crash-flip test reads bodyUp.y;
  `char m` keeps the motion compare byte sized.
- The pose-param and lean lerps subtract the member read
  (`c - interpSource->poseParam`): VC6 then negates the tested `d` in place
  and recomputes `c - b` (`sub ecx, edi`) as retail does, and the function's
  constant registers follow retail (1 in ebp from the second SetAxesPtr call,
  0 in edi up to the pose section, `test`/`push 0` in the tail; aligned
  2052 -> 2183). With `c - b` in the lerps VC6 kept the first difference in a
  stack slot and allocated 0 in ebp and 1 in ebx. The poseBlend lerp keeps
  `c - b` (its member-read form recomputes but scores 2182).
- The poseBlend smoothing goes through a local `VehicleSmoother* axis` (as
  Load does) with the frame time read before the time constant: retail keeps
  the smoother in ecx across the `fst [ecx+8]` store and loads the frame time
  first (2305 -> 2342).
- The wheel roll's speed goes through KbMagnitude, which sums the squares
  z*z + (x*x + y*y) as Vec3Normalize does (item 1's round 7).

Still different:

- `c` is widened through its stack home (`mov [esp+0x20], bl`) where retail
  widens bl in registers: the 12 bytes of the size gap. Dropping the `c` local
  gives retail's widening but returns the old constant allocation (aligned
  2090), as do a `const unsigned char&` c and reading interpTarget in the
  lerp too.
- The Vec3 copy registers from the interpolated velocity on: retail takes edx
  for the destination before the expression, the candidate ecx after it,
  which rotates eax, ecx and edx through the position block. KbCopy, a Vec3
  reference, pointer or named temporary and either operand order do not move
  it.
- The velocity's AllowWarping load (`cmp mem` for retail's `mov eax`): a
  local, `!= 0` and an inline test do not change it; an inline
  `KbShouldWarp(dist2, frame, warp)` helper unfolds the load but evaluates the
  frame time before the test (2419 strict, but not retail's order).
- Retail recomputes `c - b` for the pose lerps where the candidate reuses
  `d`.

Tried on 2026-12-07 (none kept), the poseBlend lerp (base: census score
0.972, strict 2351, 2203 of 2260 aligned). Retail keeps `to` in ecx past the
test (`mov eax, ecx; sub eax, edi; jns; neg eax`) and recomputes `to - from`
in the arm (`sub ecx, edi` at `+0x17d7`, then the `[esp+0x20]` conversion
slot). Ours computes the difference once, keeps it in `[esp+0x18]` and
converts it from there (`fild [esp+0x18]` at `+0x17e3`). Every form with
`to - from` in both places keeps the CSE: the difference made absolute in
place (`delta = KB_ABS(delta)` or `if (delta < 0) delta = -delta`), `delta`
declared first, the float locals first, `from +` first, a named difference
in the arm, the member read in `delta`, and `interpTarget->poseBlend` in the
arm all give the base bytes. Forms that recompute move registers:
- `to - interpSource->poseBlend` in the arm (the other lerps' spelling):
  retail's recompute, but the member read stays in edx beside `from` in edi
  (`sub ecx, edx`); 0.968, 2292, 2194. The same with `delta` declared first,
  the float locals first, `+ interpSource->poseBlend` as well (0.970, 2316,
  2199), `to` declared first (0.969), the absolute value in place (0.968),
  both members in the arm (0.968) or in `delta` (0.969);
- no `delta` (`KB_ABS(to - from)`): retail's `mov eax, ecx; sub eax, edi`,
  but the macro's negative arm becomes `mov eax, edi; sub eax, ecx` and the
  difference still goes to `[esp+0x18]`; 0.973, strict 2261, aligned 2206.
  The census and alignment gains come from the two instructions it shares
  with retail, not from retail's form; not adopted. With the member read
  in the arm: 0.971;
- `unsigned char to`, as the other lerps: 0.969 (0.968 with the member
  read); `unsigned char from`: 0.971; `to` declared first: 0.969.

Without effect: writing the rider placement in both orientation-save
branches, extra `= 1` stores before PlaceWheels, moving `movingForward = 1`
or an int `nowAirborne`. A probe third SetAxesPtr call removes the middle zero
register, and the tail then matches (233). Named locals for the 1
(SetAxesPtr arguments, movingForward, the latch stores), for the 0 arguments
or for g_kbAllowWarping read before the dist2 sum are propagated away and
change nothing. The choice is function wide: a diagnostic `return` before the
closing prevVelocity, position and lastStepTime stores moves even the entry
zero register to ebx.

Retail quirks the body keeps: the lean blend's latch stores into
latchedPoseParam (`+0x1408`) but reads latchedPoseLeanBlend (`+0x140c`), and
the pose, lap and crash flag block has a copy per mode that differ only in
throttleOn (`+0x478`), which the interpolating copy clears while a replay is
paused. The pose values travel as bytes 0..255 (KB_BYTE_SCALE is the 1/255
at `0x005511e4`; tier 3).

2026-12-20: shift-normalised 0.972, equal to the census (245 of 252
jumps on target). The poseBlend recompute and the `c` widening are the
items above; no new form. Stays.

### AwardTrickScore

`0x00495ff0`. Exact. The redundant parentheses around the `(float)fmod`
term are significant: VC6 keeps them as an IL node, which schedules retail's
`mov al, [+0x153f]` (trickChained) before the `fsubr`; without them the load
follows it
([OPERAND_ORDER.md](compiler/OPERAND_ORDER.md#3-redundant-parentheses-around-a-product)).
The stack slots match with the float bonus left as the CSE temporary of
`(float)points`
([MATCHING.md](MATCHING.md#krustybike-and-tire-with-bindings)).

### IntegrateMotion

`0x004965e0`, slot 14. Exact as `acceleration = invMass * *force`: VC6
forwards the two zero stores into the scaled vector and folds k * 0 into one
pooled 0.0f on the FPU stack (one `fld`/`fst` for x and z), as retail does;
an explicit `Vec3(0.0f, invMass * force->y, 0.0f)` stores immediates
([MATCHING.md](MATCHING.md#krustybike-and-tire-with-bindings)).

### UseBikeCollision

`0x00496d20`, the body of slot 101: SwitchToBikeCollision (`0x00496d10`)
compiles to a tail `jmp` to it, followed by the usual nop padding. Exact with
the player-count test nesting the rider-collision test, written positively:
VC6 then computes the GraphicsTest base (`+0xc`) in the second test block,
calls through ecx and cross-jumps the outer else into the inner slot-5 tail as
retail does. The flat `playerCount > 1 && !riderCollision` form and the nested
`!riderCollision` form do not
([MATCHING.md](MATCHING.md#krustybike-and-tire-with-bindings)).
UseBikeAndRiderCollision (`0x00496da0`) is the same with the two collision
objects exchanged.

## KrustyBike scalar state

`src/krusty2/KrustyBike.cpp` defines fourteen writable scalars that only it
uses: the network settings and the stall hold InterpolateNetworkState reads,
and the force-feedback pad's airborne flag. The declarations in
`KrustyBikeTypes.h` are unchanged.

### Owner

`KrustyBikeState.cpp` defined them alone until W4 U5 (2026-12-08) merged it
into KrustyBike.cpp, which defines them at the head of its file data, in
`.data` order, with the two zero-filled words after them.

- The two zero-filled words (`g_kbUseLatencyThreshold` `0x67c3a0`,
  `g_kbPadActive` `0x67c3ac`) lie inside KrustyBike.obj's `.bss`, between its
  own vector constants (`0x67c338..0x67c373`) and the TimeTo60 stopwatch
  (`0x67c3b0`, `0x67c3b4`). One object's `.bss` is contiguous, so they are
  the unit's (strong inference).
- The twelve file-backed words (`0x56cb3c..0x56cb6b`) lie inside the unit's
  `.data`. In retail it opens at `0x56cab0`, the first 8-byte boundary after
  Krusty3DObjects.obj's strings, with the unit's copies of the grid row
  tables `g_gridRow16` and `g_gridRow17`: file statics of a shared header
  that about fifty retail units carry, among them Krusty3DObjects.cpp and
  KrustyBikeCamera.cpp on either side. This is the only copy between
  Krusty3DObjects.obj's strings and the unit's own `s_KrustyTricks`
  (`0x56cb88`), and one object's `.data` is contiguous, so everything between
  is the unit's (strong inference): the twelve words, the engine-size table
  `g_BikeClassEngineSizes` (`0x56cb6c`) and an unbound 8-byte record at
  `0x56cb80` (a pointer to `0x67c374` in the unit's `.bss`, then a zero; no
  code reads it). Only KrustyBike.cpp reads the twelve. The source does not
  define the row tables or the record.

VC6 places the twelve at `.data` offsets 0..44, ahead of `s_KrustyTricks`,
and the two words in alignment padding of the unit's `.bss`; no code section
changed, and the data comparer places all fourteen equal from KrustyBike.obj.

The engine-size table stays in `BikeClassData.cpp` until KrustyBike.cpp
defines the record after it. Moved without it (tried 2026-12-08), the table
lands at offset 48 and VC6 pads it to `s_KrustyTricks`' 8-byte boundary at
72; the data comparer, which measures a symbol up to the next one, then
reads 24 bytes, the last four of them retail's pointer, and calls it
different.

### Storage and runtime writes

Values below are confirmed from the executable pinned by SHA-256
`31fde4cc686a5ee89ef9095b90235325b195596867ecacefe511263e1509b874`.
All reside in retail `.data` with characteristics `0xc0000040` (read/write).
Addresses through `0x56cb68` have file-backed four-byte values. The two addresses
at `0x67c3a0` and `0x67c3ac` are beyond the section's raw bytes, within its virtual
size, and therefore loader-zeroed. Names remain inferred from decoded usage and
configuration literals; scalar widths and write destinations are confirmed.

| Symbol suffix (`g_kb`) | VA | Initial value | Decoded runtime write |
| --- | --- | --- | --- |
| LatencyHiding | `0x56cb3c` | int 1 | `0x490a55` |
| RateLimiting | `0x56cb40` | int 1 | `0x490a6b` |
| AllowWarping | `0x56cb44` | int 1 | `0x490a81` |
| UseExtrapLimit | `0x56cb48` | int 1 | `0x490aad` |
| ExtrapLimit | `0x56cb4c` | float 0.5 | `0x490adb` |
| LatencyThreshold | `0x56cb50` | float 0.5 | `0x490b04` |
| WarpThreshold | `0x56cb54` | float 0.2 (`cd cc 4c 3e`) | `0x490b29` |
| UseTimeReceived | `0x56cb58` | int 1 | `0x490b3a` |
| AllowNegative | `0x56cb5c` | int 1 | `0x490b50` |
| Interpolate | `0x56cb60` | int 1 | `0x490b60` |
| UseLatencyThreshold | `0x67c3a0` | int 0, zero-fill | `0x490a97` |
| PadActive | `0x67c3ac` | int 0, zero-fill | `0x4964a0`, `0x4964cc` |

The first eleven receive configuration values in the existing complete
`KrustyBike::Load` at `0x48fc80` (5,384-byte extent including its jump table).
Its three float writes use `fstp dword ptr`, following the configuration result
conversion to seconds. The file's ExtrapLimit is **0.5f**, whereas the loader's
100 ms fallback becomes **0.1f** at that later phase. The other defaults are
500 ms and 200 ms. The definitions keep the initial bytes; the loader's
configuration reads replace them at run time. Slot 94 at `0x4963f0`
(236 bytes) sets the pad-active latch to one and clears it to zero.

The former `g_kbZeroVec` (0x0067c348) is KrustyBike.cpp's own `kVec3Zero`.
`g_kbStallThreshold` 0x0056cb64 (1.0) and `g_kbStallHoldSec` 0x0056cb68 (3.0)
follow the network controls in `.data`; InterpolateNetworkState only reads
them.

### Verification

```powershell
$env:VC6_ROOT = (Resolve-Path work/vc6sp3-disc).Path
$env:MCM2_EXE = (Resolve-Path work/game/mcm2.exe).Path
python -m unittest discover -s tests -p test_krusty_bike_state.py -v
```

The test compiles KrustyBike.cpp and checks each scalar's definition in its
object: initialized `.data` words with their file values, zero-filled `.bss`
words, four bytes each. It checks that the unit's code names every one, the
retail bytes and zero-fill provenance and each independently decoded write
destination, and retains all **76 complete strict KrustyBike comparisons**.
These include the loader and pad-latch methods.

## Bike modifier connections

KrustyBike's ghost and rider-modifier paths call six providers in other
units:

| Provider | Retail entry / complete bytes | KrustyBike.cpp use |
| --- | --- | --- |
| `GhostMod1` constructor | `0x47bb20` / 33 | the ghost modifier |
| `MorphBastardModifier` constructor | `0x4a3150` / 48 | the rider morph |
| `GhostMod1::StartFade` | `0x47bbf0` / 46 | the ghost's fade |
| `D3DIMSoultreeObject::AddModifier` | `0x444d80` / 84 | the ghost on the bike and rider models |
| `D3DIMSoultreeObject::RemoveModifier` | `0x444de0` / 145 | the ghost taken off both models |
| `D3DIMSoultreeObject::AddSecondModifier` | `0x444eb0` / 84 | the morph on the rider model |

### Receiver and lifetime evidence

The complete retail KrustyBike loader at `0x48fc80` allocates `0x48` bytes before
calling the GhostMod1 constructor and `0x58` before calling the morph constructor.
Those constructors install the corresponding retail vtables. RTTI from the
GhostMod1 table `0x553d70` and MorphBastardModifier table `0x555230` places their
GraphicsTest, D3DIMSoultreeModifier and GameObject bases at offset zero. The
fields and child-list calls therefore keep the original primary pointer when
the allocation uses the canonical class.

KrustyBike slot 50 attaches the same ghost modifier to the bike model and rider
model, then starts its fade. Tick removes it from both models. The loader attaches
the morph through the second list after loading its parameters and appending it
as a GameObject child. These eleven direct call sites keep every retail
instruction and stack argument with the six providers.

The model receiver is the primary D3DIMSoultreeObject pointer. Its RTTI table
`0x5513ec` identifies a distinct GameObject subobject at `+0xc`. The explicit model
cast preserves the primary address; the modifier argument is a GameObject pointer
at offset zero.

GhostMod1, MorphBastardModifier and D3DIMSoultreeModifier are declared in
GhostMod.h, MorphBastardModifier.h and D3DIMSoultreeModifier.h, and
KrustyBike.cpp includes the first two. Until W4 U6 (2026-12-14) each class sat
in a narrow `*Core.h` header that the full one included.

KrustyBike.cpp calls `MorphBastardModifier::LoadParameterFile` (`0x4a33b0`)
directly; that loader is tagged `//! nonmatching` in MorphBastardModifier.cpp.
The checks below do not establish complete rider deformation, ghost rendering
or racing.

### Validation

`tests/test_bike_connections.py` verifies the retail RTTI and the
loader's constructor calls and allocation sizes, the offset-zero modifier
conversions and the model's `+0xc` GameObject conversion. KrustyBike.obj must
import each provider once and none of the KrustyBike-local spellings
(`KbGhostMod`, `KbMorphMod`, `KbObj128::StartFade`, `KbXform`'s modifier
methods). Compiled with authentic VC6 SP3, every calibration and target case of
KrustyBike.cpp, GhostMod.cpp, MorphBastardModifier.cpp, D3DIMSoultreeModifier.cpp
and D3DIMSoulTree.cpp must be strict exact, except six KrustyBike near misses
whose resolved fingerprints are pinned in `tests/pins.json`.

The native fixture executes seven production methods extracted into
temporary units. Each extracted body and its body in its own unit must
independently match the entire retail extent with relocations resolved (**14
checks**). The fixture covers **3,712 attachment, removal and fade cases**:
first/second lists, multiple models and modifiers, removal from either end,
reverse model order, bidirectional owner pointers/counts, list cleanup and
unchanged surrounding object storage. Fade cases include signed zero, positive
and negative values, infinities and a subnormal. Only the debug allocator boundary
is supplied by the fixture. Allocation failures, malformed or duplicate lists,
rendering and parameter loading are outside this native check.

```powershell
$env:PYTHONPATH='.'
$env:VC6_ROOT=(Resolve-Path work/vc6sp3-disc).Path
$env:MCM2_EXE=(Resolve-Path work/game/mcm2.exe).Path
python tests/test_bike_connections.py
```

## Bike network and recorder connections

KrustyBike now calls the existing NetworkInterface, VCRInterface and
EventManager implementations at eight production sites. The included
KrustyBike near-miss aggregate has four additional Send/QueueRecord sites.
These are direct, typed call-boundary conversions; no forwarding implementation,
linker alias, alternate object or replacement storage was added.

| Retired call view | Existing provider | Retail VA / complete extent |
|---|---|---|
| `KbGameCfg::Send` | `NetworkInterface::Send` | `0x004ac830` / 145 bytes |
| `KbRecorder::QueueRecord` | `VCRInterface::QueueRecord` | `0x004e8720` / 240 bytes |
| `KbSession::FindRaceMode` | `EventManager::FindRaceMode` | `0x0045d2b0` / 53 bytes |

All three providers are complete strict VC6 SP3 matches. Before the game
linked, the isolated source link compiled 219 translation units and removed
these three missing names, changing 370 unresolved names to 367 without new
unresolved names. This does not establish network play or replay playback.

### Pointer provenance and argument meaning

`Game::CreateNetworkInterface` (`0x00468ae0`) constructs NetworkInterface and
stores its pointer at Game `+8`. The bike's `KbGame::network` view reads that
same pointer. Its `field_0x10` overlaps NetworkInterface's `isHost` field.
NetworkInterface's primary RTTI record has offset zero. Send's five arguments
retain their types, values and order, with `RET 20`; the final arguments are
the sender and destination identities, not generic flags.

BikeRace constructs KrustyVCR replay/ghost recorders and passes them to racers.
The complete setter at `0x00496e20` stores its pointer argument unchanged at
KrustyBike `+0x13fc`. Retail RTTI places VCRInterface and GameObject at offset
zero in KrustyVCR. QueueRecord's final argument is an unsigned byte count;
changing the declaration from signed int and mutable data to unsigned int and
const data retains the existing 32-bit argument representation and `RET 16`.
In particular, `SendFollowedRacer` continues to send a twelve-byte packet and queue
only **one byte** when its recorder branch executes. This observed behavior is
preserved, not reinterpreted as a flag or repaired speculatively.

TrackGame constructs EventManager and stores its primary pointer at `+0x570`.
FindRaceMode reads the existing event-owner pointers in the order supercross,
quarry, baja/enduro, national, then tag, and returns the selected raw pointer.
The bike uses only the established owner fields at `+0xa8` and `+0xdc`.
The returned pointer is the TrackGameViewOwner itself (`followedRacer` +0xa8,
`ball` +0xdc); the KbPlayer field view it was once converted to is retired.

### Preservation and native checks

Before/after authentic VC6 objects for KrustyBike, its sample aggregate, Net,
Recorder and EventManager preserve all **829 nondebug sections and 3,594
relocations** under the three explicit external-name substitutions. Raw section
bytes, flags and relocation kinds/addends are unchanged. Defined local targets
are compared by section identity and offset, rather than compiler-generated
label spelling. The normal `WIN32_LEAN_AND_MEAN` include boundary brings in
Recorder's Win32 synchronization types without unrelated OLE default libraries;
the original `.drectve` bytes are preserved too.

The regression checks 311 strict bodies, ten complete partial fingerprints,
all eight production and twelve aggregate direct-call destinations, primary
RTTI offsets, caller/provider field layouts, stack cleanup, and the recorder
setter and one-byte argument instructions. Five older gearbox fingerprints
were refreshed because the newly visible declarations renumbered local labels
and the external names changed. Their function extents, comparison scores,
complete raw section bytes and all relocation section/offset destinations were
proved unchanged; no partial implementation was promoted.

The native fixture extracts the exact three current function texts into
temporary translation units. Both these emitted bodies and the complete
production-TU bodies must independently match the full retail extents before
execution. The fixture also links the actual complete VCR ring source object,
whose registered bodies are checked strictly. Its **4,896 cases** cover:

- 1,728 Send cases: guaranteed/raw selection, sender defaulting, host/client
  relay, target payload, failure/success return values and unchanged storage.
- 3,072 QueueRecord cases: null/stopped/full rings, cursor wrap, zero/one-byte
  and larger payloads, exact capacity, growth and allocation failure, complete
  ring and backing-byte results, event signaling and released locks.
- 96 race-owner cases: every combination of five owner pointers, selection
  priority, returned pointer identity and unchanged owner/game storage.

Transport calls and debug allocation are scripted test dependencies. Locks and
events use real Win32 APIs. No worker runs during these cases, so concurrent
producer/consumer scheduling, real network delivery and full recorder lifecycle
behavior are outside this proof.

```powershell
$env:PYTHONPATH = '.;tests'
$env:VC6_ROOT = (Resolve-Path work/vc6sp3-disc).Path
$env:MCM2_EXE = (Resolve-Path work/game/mcm2.exe).Path
python -m unittest test_bike_connections test_vehicle_connections -v
```

## BikeRace received-state and recorder connections

Eight production calls now use three existing KrustyBike implementations. The
BikeRace view declarations now carry the provider names (docs/NAMING.md, wave 2);
no new implementation, thunk or alias is introduced.

| BikeRace view method | Existing provider | Retail extent | Sites |
|---|---|---|---:|
| `ReceivedPositionChanged()` | `KrustyBike::ReceivedPositionChanged()` | `0x00495c00`, 151 bytes | 1 |
| `ApplyStateDelta(message, state)` | `KrustyBike::ApplyStateDelta(const KbNetDelta*, KbNetState*)` | `0x004933e0`, 634 bytes | 3 |
| `SetNetRecorder(recorder)` | `KrustyBike::SetNetRecorder(KbRecorder*)` | `0x00496e20`, 13 bytes | 4 |

The calls serve AnyRacerRemote, incoming network messages, race/replay restart
and recorded frames. Create's ghost-VCR call went through the bring-up
`BikeRaceKrustyBikeView::SetNetRecorder` forwarder until bikerace.cpp moved to
direct canonical calls; it now calls KrustyBike's method like the other three. Each provider is present in the actual production COFF
object and matches its complete retail extent with resolved relocations.
Before the game linked, the isolated source build removed precisely these
three missing names (314 to 311 after the separate Bike placement connection).

### Receiver and argument boundaries

CreateRacers has nine constructor routes through `0x0048fa60`, each using a
`0x1638`-byte allocation. Retail passes the allocator result unchanged as ECX;
the constructor preserves that value in ESI and returns it in EAX. Each branch
stores that primary pointer directly, or through unchanged EDI, into the local
racer pointer or the racer/AI arrays. The regression decodes these allocation,
constructor and store instructions and the seven consumer destinations.

KrustyBike's three COLs identify offsets zero, `0x21c` and `0x160c`. The latter
two are the Character and virtual GameObject subobjects; these calls use the
primary pointer at zero. Native layout checks also retain the receiver fields
at `0x735`, `0x11c8`, `0x1358` and `0x1388`. This proves these specific pointer
routes, not complete equivalence of the provisional racer declaration.

The message decoder consumes a packed `0x16`-byte prefix of the caller's
`0x17`-byte packet. Its signed byte deltas start at offsets 1, 5, 8 and 11;
the unsigned step byte is at 4 and the two unaligned dwords are at `0x0e` and
`0x12`. The caller's racer index at `0x16` is outside that prefix.
The decoder writes selected fields through `0x50` in the output's `0x54`-byte
prefix. The actual received record is `0x60` bytes: its state occupies `0x58`,
followed by flags and freshness at `0x58` and `0x5c`. These records and the
callers' rotation/freshness logic retain their existing types and behavior.

The recorder method only stores the raw pointer at receiver offset `0x13fc`.
The cast does not assert recorder class equivalence, ownership transfer, or
network/replay functionality beyond that store.

### Shared declarations and preservation

Five Core headers contain the unchanged actual class declarations for
SoultreePhysicsBaseObject, SoultreePhysicsCharacter, Vehicle, Bike and
KrustyBike. Vehicle/Bike collaborator views stay in their existing headers.
The embedded loader record and bike value records have shared headers.
Existing implementation headers retain their dependency ordering, while
BikeRace can include the class declarations without the conflicting rendering
Soultree declaration or extra Math3D per-unit constants. These are shared
canonical declarations, not alternative class layouts.

The private canonical caller/provider comparison preserved all 379 nondebug
sections and 2,030 relocations under the three external-name substitutions.
The composed build comparison independently preserved all 231 pre-existing
objects, 10,548 sections and 45,478 relocations under these three names plus
the separate Bike placement name. No new initializer or storage sections were
introduced. Full calibration and physics matrices retained every strict case.

CreateRacers (then in the BikeRaceNearMisses aggregate sample, now in
`bikerace.cpp`) has one explicit exception. In its complete 13,428-byte CreateRacers body, offsets `[538,545)` exchange independent
`XOR EDI,EDI` and `MOV EBX,1`. Both orders leave EDI zero, EBX one and the XOR
flags, without memory access. Independent full decoding found no interior
branch entry, label or relocation. All other body bytes and all 1,929 aggregate
relocation destinations are preserved; 205 of 206 nondebug sections are
unchanged. Its strict matching-position count changes from 13,396 to 13,390;
it remains a nonexact, unadmitted candidate.
The schedule depends on the number of declarations before CreateRacers, modulo 64
typedef units (compiler/OPERAND_ORDER.md section 2; measured weights in NAMING.md
Wave 18). Replacing the sample's own `UnknownBikeRaceDemoDlg` stand-in with the
canonical `DemoDlg` (`DemoDlg.h`) gave the 13,390 order, and an extra class with
an inline constructor restores 13,396, but so do other counts; the
CursorUIAnimView-to-UIAnim merge alone also restored 13,396 at that point (the merge has since landed
without moving the window). CreateRacers never uses that class, so the unit
keeps the canonical class rather than a matching-only declaration.
The count of initialised locals inside CreateRacers moves the same six bytes (13,396 at 1..4, 6, 7
and 10..14 extra locals, 13,390 otherwise). The sample now names the "Res" directory it spells nine
times (`resources`), which is one such local and gives the 13,396 order; the bytes support the
count, not that constant, and a later change of the unit's declaration count can move the window again.

A later source change raised the sample's count to 13,400 (the fingerprints below predate it): the
replay player block and the replay AI block read the tape into one function-scope
`recordedBike`/`recordedRider` pair, and each network player loop declares its own `for (int k`.
Retail keeps both replay blocks' buffers in the same two frame slots; block-scope pairs came out
crossed. The six count-dependent bytes above are unchanged by it, and the count scans were not
repeated with the new form.

Removing the no-op `*(float*)&screenX`/`screenY` casts from the VisualCue accessors in
Krusty3DObjects.h (included by the sample) moved the window again: the sample is now 13,394
(XOR EDI/MOV EBX at +538 swapped). Forms that only shift this count are not applied.

Dropping the `QueryGround` forwarder from Krusty3DObjects.h's `RunwayTerrainView` (VisualCue::Tick
and the runway lights call Terrain::QueryGround directly, which test_terrain_connections
requires) moved it back: the sample is 13,400 again with retail's XOR EDI/MOV EBX order. That change
was made for the call graph, not for this count, and the window can move with the next header edit.

Retiring the last bring-up forwarder (`BikeRaceKrustyBikeView::Load`) moved it once more. CreateRacers
now calls `KrustyBike::Load` directly, and KrustyBikeCore.h forward-declares the eight game types that
Load's parameters now use. That gives 13,394 (XOR EDI/MOV EBX at +538 swapped). The proof over the 26
affected units found only those six bytes changed, with all 406 CreateRacers relocations unchanged.

Retiring the podium views moved it back to 13,400 with retail's order. EventManager.h dropped its two
podium view structs, and `EventAiRacerRecord` moved from BikeRace.h into EventManager.h as the typed
tail `aiRacers[11]` (+0x444; eleven 0xcc-byte records reach 0xd08). Dropping the structs alone also
swapped one load pair in SelectGamePicProcs.cpp's exact FillFileList (0x004f17a0), which the record
declaration restores. The record was moved because EventManager owns that storage, not for this
count. The proof over the 33 affected units found only CreateRacers' six bytes changed.

Retiring `SoultreeLoadDesc` (the loaders' light-manager view, now `LightManager`) swapped them
again: 13,394, XOR EDI/MOV EBX at +538 in the opposite order from retail. Keeping the unused struct
restores retail's order, so the declaration count alone moves them. The view was retired for its
types, not for this count. The proof over the 102 affected units found only those six bytes changed
(plus one load pair in the character-motion test harness).

Retiring SceneManager's model node view swapped it again (13,394). SceneManager.h now types the
character and car model nodes as `D3DIMSoultreeObject*` (a forward declaration) in place of the
two-method `SceneSoultreeObjectView`. The proof over the 32 affected units found only CreateRacers'
six bytes changed; the pins carry the 13,394 fingerprints again.

Replacing the remaining Scene views with the real classes moved it back to 13,400 with retail's
order. SceneManager.h's entries now point at `CollisionCharacter` and `CarProcedural`, and the
scene loader constructs `SoultreePhysicsObject`. The proof found CreateRacers' six bytes as the only
bikerace.cpp change, and the resolved digests are again the earlier 13,400 ones.

Retiring BikeRace.h's scene views swapped it again (13,394). The start gate, 30-second man and
camera targets are now `CollisionCharacter*` and `CarProcedural*`, and their colliders
`CollisionObject*`. The proof over the 23 units including BikeRace.h found the two instructions
at +538 as the only change; the pins carry the 13,394 fingerprints of the Scene-view step again.

Typing Scene::Load's particle and texture managers moved it back (13,400) with retail's order.
SceneManager.h and BaseQuarryEvent.h forward-declare `ParticleManager` and `TextureMapManager` for
the retyped parameters and member. The proof over the 44 affected units found the two
instructions at +538 as the only change in bikerace.cpp.

Typing BikeRace's particle manager swapped it again (13,394). BikeRaceCore.h and KrustyBikeCore.h
forward-declare `ParticleManager` for BikeRace::Create, the +0x54 member and KrustyBike::Load.
The proof over the 35 affected units found the two instructions at +538 as the only change
in bikerace.cpp.

| Complete CreateRacers fingerprint | Before | After |
|---|---|---|
| Raw body SHA-256 | `1a2b16687fa89e9a0ed33dba31a1e46452caaaefa3ad73ce630b317a32bf07c4` | `9c7483a4d5ff8514f8a350f528dbe11d8d82d4d694439f87d069fd6fbf9e748b` |
| Resolved body SHA-256 | `a6159f61caafc2347d11f9ef24dfc6956a1da5b180cd6749c63609a4716f8482` | `dfc0ee81775e2529319f4644466baacd436755506630b8d402b6621e29cea48c` |

Only this explained instruction schedule updates the previous resolved-body
pins. The race-event OnNetworkMessage pin also changes its named-relocation
fingerprint for the verified decoder-name substitution; its complete bytes and
resolved target are unchanged. Five previously missing ChatOverlay keys in the
aggregate bindings now match the existing production bindings, allowing the
expanded included-body checks. The aggregate retains its old recorder binding
for its own unadmitted call.

### Native verification

`test_race_connections.py` performs 160 strict body checks and five complete
partial fingerprints, plus both production and extracted execution objects for
all three providers. The native extraction uses unchanged source bodies and
normal VC6 `/O2`; its only undefined dependencies are the real CRT `_ftol` and
floating-point marker. No dependency is scripted.

The fixture runs 50,496 guarded cases: 768 null/non-null recorder stores, 576
remote/cell comparison cases, and 49,152 decoded packet cases. Packet cases
cover signed byte extrema, every unsigned step value, unaligned input,
independent output and both embedded received-record locations. Whole receiver,
packet and output storage is compared, including untouched bytes. Cell cases
cover zero, signed zero, fractional truncation, negative values and equal or
unequal integer coordinates. The arithmetic oracle alone uses `/Op` so its
explicit intermediate float rounding is honored; all three executed provider
bodies remain independently strict under the usual profile.

The fixture prepares raw data storage; it does not construct racers or test
their lifetimes, network transport, replay scheduling, arbitrary overlapping
buffers, or all floating-point exceptional modes. Finite bounded arithmetic
checks supplement complete provider byte proof; they are not a claim that
racing works.

```powershell
$env:PYTHONPATH = '.;tests'
$env:VC6_ROOT = (Resolve-Path work/vc6sp3-disc).Path
$env:MCM2_EXE = (Resolve-Path work/game/mcm2.exe).Path
python -m unittest test_race_connections test_scene_connections test_garage_connections test_scene_connections test_race_connections -v
```

## Bike text-message implementation connections

The bike's lap, finish and stunt notices now call existing message, overlay,
event-manager and resource-string implementations. Four obsolete external
names are removed at 18 production call sites. The isolated authentic VC6
source link compiles 220 translation units and changes **366 to 362 unresolved
names**, with no added unresolved names. This connects existing source; it
does not establish a working game or visible race notices.

| Old view | Existing definition | Retail VA / complete bytes |
|---|---|---|
| `KbMessage` constructor | `TextQueueMessage(const char*, float)` | `0x0051b200` / 68 |
| `KbMsgSink::ReplaceHeadMessage` | `TextQueueOverlay::ReplaceHeadMessage(TextQueueMessage*)` | `0x0051b540` / 146 |
| `KbSession::FindTextQueue` | `EventManager::FindTextQueue()` | `0x0045d340` / 78 |
| `KbGame::GetStringText` | `TrackGame::LoadResourceString(int, char*, int)` | `0x00521970` / 189 |

These complete provider bodies match strictly, with relocations resolved.
The complete production callers are KrustyBike slot 49 at `0x00496790`
(1,400 bytes, 12 sites) and `AwardTrickScore` (895 bytes, six sites). The included
near-miss aggregate uses the same connections; its existing partial status
and full fingerprints are retained. No method implementation, thunk, wrapper
or alternate storage was added.

### Receiver and lifetime evidence

The shared `LpGame` is already a TrackGame pointer. Its resource loader
reads the existing resource-instance member and calls LoadStringA. The former
view declared a void return; the canonical method returns int. These callers
ignore the result, retain the three argument values and order, and preserve
the full emitted caller bytes. EventManager is the object already constructed
and stored at TrackGame `+0x570`.

FindTextQueue selects the first present event owner in the existing priority
order and returns its `+0x6c` pointer, even when that pointer is null. The overlay
creation path calls TextQueueOverlay's constructor at `0x004e0af8`, stores the
primary result at owner `+0x6c`, calls Setup at `0x004e0b28`, and stores Setup's
returned pointer there again. TextQueueOverlay's RTTI places GameObject at
offset zero. The connection does not establish complete identity of all
provisional owner or sink declarations.

Each temporary message is independently heap allocated with the same `0x8c`
size and original source/line arguments. TextQueueMessage has a 128-byte text
array, duration at `+0x80`, elapsed duration at `+0x84`, and next pointer at
`+0x88`; it has no virtual destructor. The old KbMessage declaration was opaque
byte storage. No equivalence of embedded-object alignment is asserted: these
particular allocations already supply suitably aligned storage.

ReplaceHeadMessage copies the supplied message and retains the old queue tail
before releasing the previous head. The caller then deletes its temporary.
The canonical copy constructor at `0x0051b250` (74 bytes, also strict) copies
the text and duration, resets elapsed time, and initially clears next. No
ownership transfer of the supplied temporary is introduced. Existing
allocation-failure behavior is preserved: an empty queue can remain null;
replacement of a nonempty queue faults when the failed allocation is written
at address `0x88`, leaving its old head unreleased.

### Complete preservation and bounded native execution

Private before/after authentic VC6 objects cover KrustyBike, its near-miss
aggregate and all three provider translation units: **878 nondebug sections
and 4,165 relocations**. Every raw section byte, flag and relocation
kind/addend/destination is unchanged under exactly the four external-name
substitutions. This includes the allocation and EH paths and source-file
diagnostic storage. No header extraction or provider change was required.

The focused regression checks 301 strict bodies, ten complete partial
fingerprints, all 18 production and 18 aggregate call destinations, primary
RTTI relationships, field layouts and the overlay creation/storage path.
Four older gearbox metadata digests were refreshed after comparing their old
values against the private baseline and proving all new relocation targets.
Only external spellings and compiler-local label names changed; extents,
comparison scores and complete section bytes did not change. The prior bike
network and gearbox native regressions also pass on the composed headers.

The native test extracts the exact current function text for the four providers
and the message copy constructor. Temporary-source location directives retain
the actual production `__FILE__` allocator argument. Each extracted body and
the corresponding full production-TU body must independently match the complete
retail extent before the test executes it. The test scripts only allocation
and the named LoadStringA import cell; no candidate instructions are patched.

Its **4,704 native cases** comprise:

- 1,024 message constructions with guarded full storage, text lengths through
  127 bytes, and duration bit patterns including negative zero and a quiet NaN.
- 2,048 queue replacements, including supplied-message aliasing with the head
  or tail, preserved tail links, full guarded storage, allocation failure and
  the observed access-violation kind/address.
- 96 event-owner selections, including an earlier owner with a null queue
  ahead of a later owner with a nonnull queue.
- 1,536 resource loads, including missing instance, failed lookup, truncation,
  capacity zero/one and unchanged surrounding storage and receiver state.

This is bounded single-threaded behavior evidence. It does not test real
resource bundles, rendering or oversized input to the existing unbounded
`strcpy` calls. Allocation failure is observed rather than repaired.

```powershell
$env:PYTHONPATH = '.;tests'
$env:VC6_ROOT = (Resolve-Path work/vc6sp3-disc).Path
$env:MCM2_EXE = (Resolve-Path work/game/mcm2.exe).Path
python -m unittest test_bike_connections test_bike_connections test_vehicle_connections -v
```

## Followed-racer collision notifications

`TrackGameViewOwner::AnnounceFollowedRacer` now calls the existing
`KrustyBike::IgnoreCollisionsWith(KrustyBike*)` provider through explicit primary-pointer
casts. Three sites retire one provisional method spelling. There is no new
provider, storage, header declaration, wrapper, or type-wide alias.

### Receiver and call evidence

The complete 113-byte retail caller at `0x004a9f90` obtains each `other` pointer
from `BikeRace::NextBike` and makes the three notification calls at `0x4a9fc5`,
`0x4a9fd5`, and `0x4a9fe1`. ECX is the receiver, one unchanged pointer is on the
stack, and the existing notification provider ends with `ret 4`.

The retained raw checks cover all nine `KrustyBike` allocation/constructor paths
in `CreateRacers`: allocation size `0x1638`, constructor `0x48fa60`, unchanged
primary ECX returned in EAX, and direct stores into the local racer or racer/AI
arrays. Primary, character, and virtual GameObject COL offsets are respectively
0, `0x21c`, and `0x160c`; the conversion never selects either secondary address.

The switch at `0x4a9e80` passes its original two racer parameters unchanged to
Announce. Its two direct retail callers are a primary KrustyBike slot-28 method
and the GameObject-facing Tick implementation. The latter explicitly subtracts
`0x160c` before passing the previous racer. The picker independently stores the
same iterator/local/array primary pointers in the followed-racer field. These
are call-boundary claims; `TrackGameViewOwner` remains a provisional view rather
than a recovered complete class identity (the racers themselves are `KrustyBike`).

The provider uses the two primary CollisionObjects stored at KrustyBike
`+0x1414/+0x1418`, the primary Tire pointers in the front/rear wheel fields,
and Wrecker's primary ConstraintMethodCollisionModel pointer at `+0x38`.
Retained constructor/store and raw RTTI checks distinguish Tire's
CollisionObject at zero from its CollisionPoint at `+0xb8`, and the constraint
model's CollisionObject at zero from its GameObject at `+0xc`.

### Complete source preservation

The canonical FollowRacer object, sample aggregate, and standalone Picker
preserve all **22 nondebug sections and 59 relocation records** under exactly
one external method-name substitution. Section characteristics, payload/addend
bytes, local destinations, and all other symbols remain unchanged. Fresh live
and private-root compiles agree without filename normalization or exclusions.
The new include is the genuine existing `KrustyBikeCore.h` declaration.

The retained regression checks **20 complete strict comparisons**, three
whole-object pins, both unchanged sample partials, and the three actual
relocation destinations. Picker remains **342 candidate bytes / 67 matching
positions** against its complete 340-byte retail extent. SetFollowedRacer
remains **272 bytes / 259 positions**. Their previously pinned complete
resolved hashes are independently retained; this connection does not promote
or improve either partial implementation.

### Native evidence and limits

The fixture executes actual source bodies against independent state and fault
oracles. It does **not** map or execute a retail closure. Retail equivalence is
established separately by complete strict comparisons of both the full source
object and each unchanged function extracted for execution:

| Body | Retail address | Complete bytes |
| --- | --- | --- |
| AnnounceFollowedRacer | `0x4a9f90` | 113 |
| BikeRace::NextBike | `0x4204e0` | 162 |
| KrustyBike::IgnoreCollisionsWith | `0x496f90` | 981 |
| CollisionObject::AddIgnoredOwner | `0x439410` | 118 |
| DebugRealloc | `0x4a2ec0` | 256 |
| DebugMemcpy | `0x4a3120` | 35 |

No game method is scripted or patched. The fixture supplies prepared raw object
storage and isolated tracker/global pointers, then links actual allocator
helpers to native CRT allocation/copy functions. It does not claim byte
identity for the CRT or run game constructors, event/network delivery, or
concurrent gameplay.

**20,432 cases** comprise 14,400 notification cases, 6,000 complete Announce /
NextBike cases, and 32 actual heap-growth/duplicate-owner cases. The independent
oracle models the 50 ordered ignore-list operations, including repeated owner
suppression and first-hole reuse. Self notification, shared colliders, shared
lists, preexisting entries, null receivers, null wreckers, null destination
colliders, and null list reads are covered. Every case compares complete
prepared world storage and guards; all **10,960 AVs** have independently
predicted read/write kind, address, and prior partial stores. Successful cases
must complete without an exception. The ordinary list matrix has enough
prepared holes, so it does not allocate.

The separate allocation matrix calls the real AddIgnoredOwner / DebugRealloc /
DebugMemcpy chain with CRT-owned buffers. It checks count, preserved entries,
appended owner, accounting, and complete receiver/guard bytes. Allocation
failure, arbitrary heap corruption, tag-stack lifetime, general pointer aliasing
into receiver fields, read-only/split-page faults, and allocator exception paths
are outside this finite matrix. Null-pointer behavior is an observed VC6/native
boundary, not a portable C++ guarantee. There is no floating-point arithmetic
in the tested notification chain.

Reproduce with authentic VC6 and the private image configured:

```
python -m unittest test_followed_racer_collisions -v
```

The actual build `work/game-build/build-wuy_ooiv` compiles 271/271 sources
and removes exactly the predicted name: **193 -> 192** unresolved symbols,
none added. All 271 previous objects preserve 10,833 nondebug sections and
46,129 relocations under the one name substitution, with no exclusions.
All previous calibration and physics results retain their full extents,
matching-position counts and strict status. The three affected tests pass.
Source-built startup, integrated menus and racing remain unverified.

## KrustyBike collision and debug-overlay connections

KrustyBike's frame and collision consumers now call three existing canonical
providers. This supplies no replacement algorithms, storage or wrappers.
Before the game linked, the isolated integration build's link removed the three
obsolete names (267 to 264 unresolved).

| Retired call view | Existing provider | Retail extent | Actual sites |
| --- | --- | --- | --- |
| `KbBody::TestMeshBounds(KbBody*)` | `CollisionObject::TestMeshBounds(CollisionObject*)` | `0x4392c0`, 311 bytes | `0x48dab6`, `0x48daf3`, `0x497a0f` |
| `KbOverlay::Title(int,const char*,...)` | `DebugOverlay::Title(int,const char*,...)` | `0x447fa0`, 94 bytes | `0x497ada` |
| `KbOverlay::Print(int,const char*,...)` | `DebugOverlay::Print(int,const char*,...)` | `0x447f40`, 94 bytes | `0x497af5`, `0x497b47`, `0x497be3`, `0x497c0b` |

The collision operands already have `CollisionObject*` type. Removing the
provisional casts preserves ECX, the single stack argument, signed EAX result
and `RET 4`. The overlay calls cast only the loaded receiver at the call
boundary. These variadic members use cdecl with **this on the stack**; their
original arguments, eight-byte floating-point promotions and evaluation order
remain unchanged. The other provisional game/overlay declarations remain;
this does not establish whole-view class equivalence.

### Receiver and storage evidence

The complete strict KrustyBike loader at `0x48fc80` (5,384 bytes) calls the
CollisionObject constructor at `0x490717` and `0x4907de`. Returned primary
pointers are stored at `+0x1414` and `+0x1418`; the former is loaded at
`0x49087b` and stored to the inherited collision pointer at `+0x128`.
The two strict consumers, slot 28 (`0x48da50`, 416 bytes) and Tick
(`0x4977a0`, 1,153 bytes), load those pointers without a secondary adjustment.
Raw CollisionObject COL `0x55aff0` identifies its primary table `0x5511b8`;
RTTI places its GameObject base separately at `+12`.

Game::CreateObjects (`0x467b70`, 775 bytes) calls the DebugOverlay constructor
at `0x467dbc`, calls Setup at `0x467ddd`, and stores its return at Game `+0x38`
at `0x467de4`. Tick loads this field and pushes it at `0x497ad9` before Title.
Raw DebugOverlay table `0x55166c`/COL `0x55b460` and TrackGame table
`0x558938`/COL `0x55f8e0` confirm primary offsets and the Game base at offset zero.
The regression retains raw type-name/COL/PMD and decoded producer instructions,
not just matching field sizes. The 346-byte collision constructor, 77-byte
overlay constructor, 174-byte Setup and complete Game producer compare strict.

### Complete-object preservation

The canonical KrustyBike object retains all **243 nondebug sections and 1,054
relocations**; its aggregate sample retains **271 sections and 1,443
relocations**. Same-path old/current compilation preserves every payload byte,
section flag, addend and defined section/offset destination under exactly the
three external-name substitutions. Initializers, data, exception metadata and
all partial functions are included. The retained portable pins normalize only
recognized complete source filenames; no function or scheduling window is
excluded. No prior partial score is relaxed.

`tests/test_krustybike_collision_overlay.py` checks both whole-object pins, the
eight actual call relocations, all registered strict KrustyBike bodies, producer
bodies, and the actual provider/helper functions: **96 strict comparisons**.
The unchanged source text for seven native functions is extracted into temporary
translation units. Every complete extracted body is strict and byte/relocation
equal to its full canonical object. BoxOverlap's local switch labels are compared
by the same function and exact destination offset, rather than compiler-generated
label spelling. The emitted CrossProduct helper is also strict and identical.

### Native behavioral evidence and limits

The native VC6 fixture executes actual TestMeshBounds, TreeBoxOverlap,
BoxOverlap, MatrixMultiply and their emitted math helpers. It also executes
actual DebugOverlay Print, Title and SetRowText with the authentic compiler CRT.
No source body is rewritten and no game dependency is replaced by a scripted
algorithm. Prepared raw storage avoids unrelated object construction.

The pinned private retail image is mapped for the reference. Collision reference
code is unchanged. Exactly three verified `E8` reference call operands redirect
CRT calls to the native linked CRT:

* `0x447f0e`: retail `strncpy` at `0x534b10` to linked `strncpy`;
* `0x447f79` and `0x447fd9`: retail `vsprintf` at `0x535e71` to linked `vsprintf`.

Each patch asserts the original opcode and decoded destination. Thus the overlay
comparison shares CRT behavior; it is not a proof of retail/native CRT byte
identity. The candidate calls remain untouched. PE header/section bounds and the
retail hash are checked before mapping.

The **22,225 cases** comprise 10,368 collision shape/matrix/FP combinations,
288 receiver/payload aliases, 45 null-pointer boundary cases, two collision
outcome assertions, 11,520 overlay combinations and two overlay outcome
assertions. The three supported shape kinds use real hull/model/mesh layouts.
Matrix families include identity, rotation, reflection, shear, singular and
separated translations. Comparisons retain complete guarded objects/payloads,
query frame and axis scratch storage, return value, access-fault kind/address,
and FP status/control. Every ordinary case must finish without an exception;
only deliberately installed invalid pointers may produce an access violation.
Unexpected exception kinds are not swallowed. Overlay cases vary enabled/page selection, row counts
and limits, both methods and all five production formats plus unchanged text.
Independent assertions check separation, self overlap, highlighted/new text,
and preservation of color/highlight when text does not change.

The collision matrix uses bounded finite binary fractions, four rounding modes
and three precision modes, with FP exceptions masked. The existing Math3D
`DotProduct` COMDAT is **not strict**: it sums z+y+x, while retail sums y+x+z.
The fixture intentionally links that unchanged actual helper and checks its full
body against the canonical object. Passing these finite cases does not establish
general floating-point equivalence or repair that separate helper. CrossProduct
and all seven extracted main/helper bodies are strict. No malformed shape tags,
unbounded formatting, font rendering, constructors/lifetimes, full Tick execution,
unmasked traps or complete x87 register-stack equivalence are claimed.

Reproduce with authentic private inputs:

```powershell
$env:PYTHONPATH='.;tests'
$env:VC6_ROOT=(Resolve-Path work/vc6sp3-disc).Path
$env:MCM2_EXE=(Resolve-Path work/game/mcm2.exe).Path
python -m unittest test_krustybike_collision_overlay -v
```
