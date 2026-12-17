# KrustyBike.cpp

`src/krusty2/KrustyBike.cpp` with `KrustyBikeCore.h` (the class) and
`KrustyBikeTypes.h` (the records and views it uses): the racing motorbike, a
[Bike](BIKE.md) with the race around it. It runs the rider's tricks and their
score, turns his head toward the nearest rival, keeps the lap, gate and finish
records, sends the bike's state to the other players and to the replay and
rebuilds a remote, replayed or ghost bike from those states, and handles spawn
protection and force feedback. The unit's `__FILE__` evidence and bracket are
in [ORIGINAL_UNITS.md](ORIGINAL_UNITS.md#physics-unit-evidence), its xrefs and
extent in [UNATTRIBUTED.md](UNATTRIBUTED.md) and its Math3D vector set (XCU
155-158) in [INITIALIZERS.md](INITIALIZERS.md); the definitions follow retail
order ([ORIGINAL_UNITS.md](ORIGINAL_UNITS.md#definition-order)). Two
KrustyBike members, the AI bike's physics step and its racing line, are
emitted in BikeAI.cpp ([BIKEAI.md](BIKEAI.md)).
[PHYSICS_VALIDATION.md](PHYSICS_VALIDATION.md#krustybike-and-tire-with-bindings)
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
  [GAME_BUILD.md](GAME_BUILD.md#chained-trick-frame-overread) has the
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
[INLINE_ASM_FLOATTOINT.md](INLINE_ASM_FLOATTOINT.md)) also gives the function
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
[VC6_OPERAND_ORDER.md](VC6_OPERAND_ORDER.md#source-shapes-measured-on-the-physics-class-c-near-misses).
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
([GAME_BUILD.md](GAME_BUILD.md#rider-pose-selection-rounding)). The steer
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

### UpdateRiderPose

`0x0048eea0`, slot 102, overriding Bike's `0x00407440`. Not exact: 609/2952
(2964 bytes against retail's 2920, `0x0048eea0..0x0048fa08` with the 8-entry
switch table at `0x0048f9e8`), 740 of 753 instructions aligned;
[FAR_MISS_TRIAGE.md](FAR_MISS_TRIAGE.md) row 23 has the triage. Calls, the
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

Left:

1. VC6 cross-jumps the head-turn arms differently. Retail keeps the + side's
   hold block (the - side jumps into it after `fld head`) and the - side's
   `1558 = angle; 1550 = target` tail (rivalBearing, rivalBearingScaled). The
   store order of the hold block moves the merge: headTurnAngle,
   headTurningToRival, rivalBearing (`1554/154d/1558`) gives retail's per-arm
   schedule without the merge; `1554/1558/154d` merges into the - copy. Tried:
   one `head` shared by both sides merges the hold blocks into the - copy
   (retail keeps the + copy); head, angle and target shared merges every arm
   (752 against retail's 753 instructions, 52 differing).
2. The trick-chain switch ends each case with `jne call; jmp skip` where
   retail has `je skip; jmp call`. An inline predicate, a blocked predicate,
   per-case if/return and a goto-skip switch compile identically.
3. The pending-trick else block (`+0x153c = 0`, trickPoseHeld) sits before
   the shared advance instead of after it. Inverted, nested and goto forms, and
   the advance copied into both arms, do not move it; neither do per-case
   StartAltTrick calls in the body, which VC6 cross-jumps case into case, or
   an `ok` local.

The head turn's members: headTurnAngle (`+0x1554`) is the current head angle
and rivalBearingScaled (`+0x1550`) its target, rivalBearing (`+0x1558`) scaled
into the pose range; headTurningToRival (`+0x154d`) is the turn and
headTurningBack (`+0x154e`) the return to straight ahead. The function reads
the trick tables `s_kbTrickLength` and `s_kbTrickFrame` ([Data](#data)) and
blends four poses through `0x004a9050`
([GAME_BUILD.md](GAME_BUILD.md#four-pose-motion-blend)). Emu case
`kb_update_rider_pose`.

### Constructor

`0x0048fa60` (532 bytes, `ret 8`: flags and the hidden most-derived flag).
The GameObject virtual base is built only for the most-derived object
(`GameObject(1)`), then `Bike(flags)`; SEH handler `0x0054bc9d`. The rest is
member initialisation. Exact.

VC6 fills the load delay of the `+0x1540` kVec3Zero copy with two stores a
fixed distance from the end of the block, so hasFullState and wrecker are
written after nextLapGate, where retail has them; written right after the
copy, VC6 hoists forceGatePass and nextLapGate instead (472/532).
[PHYSICS_VALIDATION.md](PHYSICS_VALIDATION.md#krustybike-and-tire-with-bindings)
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
frame 0x20 and lim in ebp match. [FAR_MISS_TRIAGE.md](FAR_MISS_TRIAGE.md)
row 70 has the triage. The event decides the placement (TrackGame's
eventType, `+0x2d74`, 0..5), and the query is the base class's with per-event
ranges.

- Retail's two copy paths fall off the end without setting a result. The
  returns give the value retail leaves in eax: the last word of the copy,
  the bits of `outPosition->z` (zero when the stored position has z == +0.0),
  and `outForward` (nonzero) on the default path. A fall-off-the-end spelling
  loses bytes and keeps other bits in eax
  ([GAME_BUILD.md](GAME_BUILD.md#second-sweep-non-exact-linked-bodies)). The
  callers ignore the value; emu case `kb_find_placement`.
- flag and lim are assigned in both arms: an initialiser plus a conditional
  store keeps 0 in edi and spills lim.
- Every game read goes through the shared global, with no `TrackGame* g`
  copy: retail keeps it in ebx but reloads it after case 4's
  `*outForward = bodyForward`, a store that may alias the global (aligned
  275 -> 309, 526 strict, 1288 bytes).
- The tag ball's position is its soultree physics base's (`+0x0c`).

Left: the mode 2/3 normalise joins after its invsqrt arm (retail: after the
zero arm, the invsqrt arm jumps back) and its query call is not cross-jumped
into the shared call; the case 0/4 call is homed in case 0 where retail homes
it in case 4 (case 0 jumps to it).

Tried:

- On an earlier body (523/1296, 1300 bytes), whose mode 2/3 copy path ended
  with `break` (retail returns there; it does not fall into case 0) and
  copied position from `*outPosition`: `d != 0` first, a Vec3 ternary,
  `*outForward * inv` and an inv local do not help (494-523).
- A return per arm of the 2/3 normalise gives retail's arm layout (the zero
  arm falls into the call, the invsqrt arm jumps back to it), but the call's
  register choice then differs from case 4's tail, so it is not cross-jumped
  (1392 bytes; 271 aligned instructions against 275, 341 strict against 523).

### SendStateDelta

`0x00492ad0`, message 13; the full message 1 is SendFullState `0x00492670`.
Not exact: 192/2315 (2312 bytes, frame 0x34 exact), 631 of 641 instructions
aligned; [FAR_MISS_TRIAGE.md](FAR_MISS_TRIAGE.md) item 2 has the triage and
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

Shapes that matter:

- KbSub through an out-pointer keeps `diff` a 12-byte slot; the operator form
  is scalar-replaced and repacks the frame.
- One `ping` next to `message` overlays the dead `d` slots.
- The angular-velocity and angle limits are 2 pi, not 30. KB_DELTA_FITS
  stands for the range test, which retail writes out at every use.
- `scratchVector[1] += turnRate` and KbCopy before
  `state->angularVelocity.y += turnRate` make VC6 load turnRate first; a
  plain aggregate copy before `.y +=` gives the read-modify-write order.

### InterpolateNetworkState

`0x00493660`: the update of a bike driven by received states (a remote
player's, a replay's or a ghost's). Not exact: 2351/8558 (8551 bytes against
retail's 8545); the frame (0x58) and stack slots match retail
(`tools/frame_layout.py`), and 70 of 2203 aligned instructions differ.
[FAR_MISS_TRIAGE.md](FAR_MISS_TRIAGE.md) item 1 has the triage and the latest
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

### AwardTrickScore

`0x00495ff0`. Exact. The redundant parentheses around the `(float)fmod`
term are significant: VC6 keeps them as an IL node, which schedules retail's
`mov al, [+0x153f]` (trickChained) before the `fsubr`; without them the load
follows it
([VC6_OPERAND_ORDER.md](VC6_OPERAND_ORDER.md#3-redundant-parentheses-around-a-product)).
The stack slots match with the float bonus left as the CSE temporary of
`(float)points`
([PHYSICS_VALIDATION.md](PHYSICS_VALIDATION.md#krustybike-and-tire-with-bindings)).

### IntegrateMotion

`0x004965e0`, slot 14. Exact as `acceleration = invMass * *force`: VC6
forwards the two zero stores into the scaled vector and folds k * 0 into one
pooled 0.0f on the FPU stack (one `fld`/`fst` for x and z), as retail does;
an explicit `Vec3(0.0f, invMass * force->y, 0.0f)` stores immediates
([PHYSICS_VALIDATION.md](PHYSICS_VALIDATION.md#krustybike-and-tire-with-bindings)).

### UseBikeCollision

`0x00496d20`, the body of slot 101: SwitchToBikeCollision (`0x00496d10`)
compiles to a tail `jmp` to it, followed by the usual nop padding. Exact with
the player-count test nesting the rider-collision test, written positively:
VC6 then computes the GraphicsTest base (`+0xc`) in the second test block,
calls through ecx and cross-jumps the outer else into the inner slot-5 tail as
retail does. The flat `playerCount > 1 && !riderCollision` form and the nested
`!riderCollision` form do not
([PHYSICS_VALIDATION.md](PHYSICS_VALIDATION.md#krustybike-and-tire-with-bindings)).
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
