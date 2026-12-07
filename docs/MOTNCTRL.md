# Motnctrl.cpp

`src/krusty2/Motnctrl.cpp`: the motion manager and its .VUE and .MOT loaders,
and Character's motion playback, blending and phase sampling. Character is
declared in `D3DIMSoultreeCharacter.h`. The unit's `__FILE__` evidence and
bracket are in [ORIGINAL_UNITS.md](ORIGINAL_UNITS.md#physics-unit-evidence):
the functions that use `__FILE__` push the unit's string, and the others lie
between them. Its extent is in [UNATTRIBUTED.md](UNATTRIBUTED.md) and its
initializers in [INITIALIZERS.md](INITIALIZERS.md): the motion manager's
first, then mid-file the vector set of Math3D.h, which `MotionPose.h` brings
in. The definitions follow retail order.

Native evidence: [MOTION_PLAYBACK.md](MOTION_PLAYBACK.md) (playback, the pose
helpers and the .VUE loader),
[CHARACTER_MOTION_START.md](CHARACTER_MOTION_START.md),
[CHARACTER_MOTION_BLEND.md](CHARACTER_MOTION_BLEND.md) and
[GAME_BUILD.md](GAME_BUILD.md#four-pose-motion-blend).

The `//!` tags in the source point at the entries below, which hold the
evidence, the status and the forms tried. Scores are strict, relocations
resolved. Reproduce:

```bash
python tools/run_physics_samples.py --strict --source src/krusty2/Motnctrl.cpp \
  --vc6-root "$VC6_ROOT" --exe "$MCM2_EXE"
```

## Class layout

Character is declared in `D3DIMSoultreeCharacter.h` with D3DIMSoultreeCharacter
([D3DIMSOULTREEMOTNCTRL.md](D3DIMSOULTREEMOTNCTRL.md#class-layout)).

- RTTI, vtables and thunks: `python3 tools/find_class.py Character`.
- Character derives virtually from GameObject and has no vtordisp: its
  deleting destructor `0x004a68d0`, which the GameObject table calls without a
  thunk, starts with `lea esi,[ecx-0x1a0]`. Its own data therefore ends at
  0x1a0, where GameObject sits, and the destructor is the only GameObject
  function it overrides.
- The constructor `0x004a6780` takes one argument and the hidden most-derived
  flag (D3DIMSoultreeCharacter's constructor pushes both;
  [CHARACTER_DEFAULTS.md](CHARACTER_DEFAULTS.md#individual-identity-and-call-boundaries));
  the argument's role is provisional.
- Parameter counts come from each body's `ret N`; the `int` parameter types are
  provisional. The slot names are unique in the tree: SoultreePhysicsCharacter
  derives from SoultreePhysicsBaseObject and from D3DIMSoultreeCharacter, so a
  name both bases declared with the same parameters would override in both,
  and an unqualified call would be ambiguous. The members that keep offset
  names carry a `chr_` or `d3d_` prefix for the same reason.
- The non-virtual helpers are Character's by address (they lie among its code)
  and by their callers, which pass the D3DIMSoultreeCharacter subobject, the
  Character start (tier 3).
- Member offsets are tier 1 (the constructor's stores, CopyStateFrom's copies
  and this file's users). The names are tier 3 unless [NAMING.md](NAMING.md)
  gives another tier; the evidence that sat in the header is in
  [NAMING.md](NAMING.md#name-evidence-from-source-comments).

### Motion and pose records

`Motion.h` and `MotionPose.h` hold the two records the motion code shares.

- Motion is 0xcc bytes; MotionManager::Load allocates it (line 0x159). Its
  offsets are tier 1 (Load, LoadMot, LoadVue, FreeMotion and the playback
  code), its names tier 3. Motion.h is split from Motnctrl.h so that readers
  of a character's current motion (wrecker.cpp) need not include Math3D.h,
  whose per-file vector constants would add dynamic initializers to their
  unit; Motion.h tags the struct `//! codegen`.
- CharacterPose is the 0x2c-byte pose record (names tier 3). Its
  `nodeIndex` is a row of the name table (`<< 6` in the address
  arithmetic); D3DIMSoultreeCharacter's slot 3 sets `hasPose` after
  capturing and its slot 6 tests it.

## Functions

In source order. Exact unless the entry says otherwise.

### LoadVue

`0x004a5e40`. Not exact: 505/1090. The structure and the calls are retail's,
but the registers are permuted: retail keeps the file in ebx and `poses`, which
shares the zero constant, in ebp; the build swaps ebx/ebp and esi/edi, which
changes most ModRM bytes. Initialising `poses` first and storing the frame
index before the count took it from 498 to 505. Declaration and assignment
orders do not move the permutation; they and the other forms tried are in the
target's notes in `src/krusty2/targets.json`. Row 41 of
[FAR_MISS_TRIAGE.md](FAR_MISS_TRIAGE.md) has the instruction comparison.

### SmoothStep

Retail (`0x004a6cd3` in AdvanceMotion, `0x004a7711` in
AdvanceMotionInterpolated) clamps the memory-homed weight, then loads it once
and keeps a copy on the FPU stack: `fld st0; fadd st0,st0; fsubr 3.0f; fmul
st1; fmul st1; fstp w; fstp st0`. Every plain float spelling of the ease
reloads the weight for each multiply. Every double-typed use keeps it on the
stack through the clamp as well, where retail reloads it: a double parameter,
`double d = x`, a `(double)` cast, a `const float&` read into a double, a
pointer or reference helper, and long double. Only a float copy through a
double expression that VC6 folds away gives retail's code:
`float t = (float)(x * 1.0);`, or `(float)(x + 0.0)`. VC6 drops the `* 1.0`
but keeps the conversion nodes, so the copy is a register temporary distinct
from the weight in memory.

### BlendPose

AdvanceMotion's expansion of the pose blend that InterpolatePose
`0x004a8470` holds out of line. Retail inlines the operators of the first
term, calling the Vec3 constructor `0x00404e60` for their results, and calls
the out-of-line copies for the rest (subtract `0x00421d00`, scale
`0x005015b0`, add `0x00421cb0`, cross product `0x00515600`): the inline
budget. Math3D.h's call views (`Vec3SubtractCall`, `Vec3ScaleCall`,
`Vec3AddCall`, `CrossProductCall`) give those calls. Retail computes the three
weighted sums at the end and never uses them.

### UnitVector

PoseRotation `0x004a7fd0` expands UnitVector six times; retail calls the
out-of-line copies of DotProduct (`0x0040ae30`), `operator*` (`0x005015b0`)
and the Vec3 constructor (`0x00404e60`) at some of the sites. Retail stores the
inverse length to a stack temporary before scaling; the named `inverseLength`
gives that. The squared length through its own inline (PoseLengthSquared, so
the dot product sits one level deeper) and the scaling in an else block set the
inline budget as retail's in PoseRotation: in the axisY path the dot product is
called and `operator*` expanded (calling the constructor) for the first two
unit vectors, and the outer dot product and ClampFloat are expanded; in the
axisZ path all of them are called. PoseDot calls retail's dot product
`0x0040ae30`, which sums (y + x) + z, through Vec3DotCall: DotProduct's own
out-of-line COMDAT sums (z + y) + x, which rounds differently at 24-bit
precision.

### BlendPose7

AdvanceMotionInterpolated's two expansions of the pose blend: BlendPose7 in the
playback loop, BlendPose7B in the blend loop. AdvanceMotion expands the same
blend as [BlendPose](#blendpose), with the first term's operators inlined. Here
retail calls the out-of-line copies of every operator (`0x00421d00`,
`0x005015b0`, `0x00421cb0`, `0x00515600`), which the plain operators give once
the inline budget runs out. It also calls CharacterPose's constructor
`0x004a8930` (`mov eax, ecx`) for pose temporaries: twice in the first
expansion (+0x12f, +0x13b) and four times in the second (+0x731..+0x755).

The weighted sums at the end go into a pose (strong inference, 2026-12-07):
where the constructor of the first pose an expansion constructs is called, its
address escapes and VC6 keeps the stores, and retail keeps exactly those. The
blend loop stores the three sums into the first pose it constructs (esp+0xf0,
the copies after each `operator+`), as the second expansion of
ApplyFourMotionBlendAtPhase does (`ebp - 0x13c`, +8/+0x14/+0x20); the
playback blend, which expands its first pose's constructor, stores nothing.
So BlendPose7 declares four poses with `linear` first: VC6 expands two
constructors and calls the other two, retail's count. One inline expanded in
both loops always gives counts n and n - 1, so the blend loop keeps its own
copy with five poses, whose first constructor VC6 expands (the fifth is
inferred from the budget, not observable), and `linear` second, the first
constructed by call. With that the call sequence is retail's except the
playback extrapolation's `delta * ffps` ([AdvanceMotionInterpolated](#advancemotioninterpolated)).
The count and placement sweep is in that entry.

### BlendPose7B

The blend loop's copy of [BlendPose7](#blendpose7), with five poses and
`linear` second.

### ExtrapolatePose7

The playback loop's extrapolation. As an inline helper there it makes VC6 call
PoseRotation, RotatePose and the Vec3 constructor for the delta as retail
does. VC6 then expands the first `operator*` (`delta * ffps`) through a
second Vec3 constructor call (ours +0x517..+0x554), where retail calls the
`operator*` COMDAT `0x005015b0` (+0x54c). The second `operator*` and the
`operator+` follow in retail's order. One more unused pose in it
also matches their placement (aligned 705), but that local would be padding.
The blend loop writes the same steps out: retail expands them there with
`operator-` called too, and the helper would be called out of line once the
budget is spent. The rotation takes `(double)fps`: retail keeps FILD's integer
value on the x87 stack for the rotation, while the translation operators
receive the separately rounded float fps
([MOTION_PLAYBACK.md](MOTION_PLAYBACK.md#functional-build-review)).

### AdvanceMotionInterpolated

`0x004a70c0`, a Character virtual that D3DIMSoultreeCharacter inherits. Not
exact (2026-12-07): strict 160/3432, aligned 765 of 958 instructions, census
score 0.593; 3432 bytes compiled against retail's 3327, frame 0x2d0 against
0x2dc. With the two blend inlines ([BlendPose7](#blendpose7)) the constructor
calls are retail's six (2 and 4) and the blend loop keeps the weighted sums, and
the playback loop's extrapolation through [ExtrapolatePose7](#extrapolatepose7)
calls the Vec3 constructor and the operator COMDATs in retail's order. Every
call is retail's but one: the extrapolation expands `delta * ffps` (a Vec3
constructor call) where retail calls `operator*` `0x005015b0` (+0x54c).

Left: that `operator*`; `this` in edi (retail esi) in the prologue, with
`&currentFrame` in esi (retail edi), and motionStopped compared in memory
(retail loads it into eax first; `!= 0`, `== 1`, a named copy and the time-add
spellings change neither); the extrapolation's angle (retail `fild; fst ffps;
fmul angle; fmul t`, ours `fild; fstp ffps; fld angle; fimul fps`); the frame.
The blend loop's extrapolation calls the vector operators through the explicit
call views, so that each step rounds to float as retail's does
([MOTION_PLAYBACK.md](MOTION_PLAYBACK.md#functional-build-review), which also
has the native comparison). Row 22 of [FAR_MISS_TRIAGE.md](FAR_MISS_TRIAGE.md)
has the frame and the call counts.

Pose counts and placement (2026-12-07; BlendPose7/BlendPose7B, `L` marks the
pose that receives the sums; strict, aligned, census):

| Form | Strict | Aligned | Census |
|---|---|---|---|
| 3 / 5 unused, sums into a Vec3 (before) | 307/3333 | 682 | 0.532 |
| 4 / 5 unused | 168 | 683 | 0.532 |
| 4 (L first) / 5 unused | 149 | 688 | |
| 4 (L first) / 5 (L first): VC6 expands L's constructor, stores dropped | 149 | 688 | |
| 4 (L first) / 4 (L first): the blend loop expands one constructor | 192 | 684 | |
| 3 (L first) / 5 (L second): one constructor call in the playback blend | 320 | 759 | 0.591 |
| **4 (L first) / 5 (L second)** | 160 | 765 | 0.593 |
| 4 (L first) / 6 (L second) | 151 | 762 | 0.593 |

The playback extrapolation's step as `delta * ffps * t`, through a named
velocity, without the delta local, or as `b->position + delta * ffps * t` in
one statement: identical or worse (748); `delta * ffps` stays expanded in each.
The blend loop's extrapolation with the operators instead of the call views
expands them (3511 bytes). InterpolatePose made inline is expanded here too
(3929 bytes, aligned 642), although its definition follows this function. The
emu case (`character_slot7`) passes 1000 cases at 0x27f and 0x7f.

### RotatePose

`0x004a7dc0` (cdecl; AdvanceMotionInterpolated calls it when the angle is
nonzero). Not exact: 476/523. Retail puts all three return temporaries (the
two Vec3Normalize results and the cross product) in a dedicated slot at frame
0x64; here the two Vec3Normalize temporaries share axisX's slot at 0, and
hoisting the pose locals does not separate them. The one remaining code
difference is the fld of `src->position.x`, scheduled right after the cross
product call (retail: four moves later). More forms, from later sessions, are
in the target's notes in `src/krusty2/targets.json`.

Forms tried (476 unless noted):

- 0..15 dead initialised int locals at the top of the function: no change.
- Every declaration order of pose, rotation, position, axisX and axisZ, hoisted
  or not (`tools/sweep_variants.py`): 456 masked. Normalising axisZ first: 448.
  Initialising from `Vec3Normalize(src->...)`, via copies, named or scoped
  temporaries, and `Vec3 position = src->position`: worse (55..193).
- The position block as chained assignments or interleaved per component: 205.
  Storing `pose._44` before the position copies, an assigned or
  direct-initialised axisX, a `const Vec3&` of `src->position` and a float copy
  of its x: 476 (the fld of position.x still schedules above the axisX copies).
- Every order of the three axis rows and the position block, and the position
  copied first or as chained assignments: 452..476.
- Block scopes around the normalisations, around normalisation plus cross
  product, around all three axes or around each normalisation alone; rotation
  declared first in an axes block; position or axisX at function top or in a
  block (position in a block: 378); one local reused for axisX and position
  (457); every move of one to three lines among the body statements (179
  variants, 468..476).
- A pointer API `Vec3* Vec3Normalize(Vec3*, const Vec3*)` (bound to
  `0x005087b0` for the trial): 448 with one named out local, 111 with two, 476
  with two bare blocks, 448 with the local at the top. Not kept.

### PoseRotation

`0x004a7fd0` (cdecl; AdvanceMotionInterpolated calls it twice). The axisZ path
calls ClampFloat's out-of-line copy `0x004a8440`. Two things decide the axisZ
cross product, whose operand loads were the only difference (b's component
first in each product, retail a's):

- `from`/`to` references to the two axisZ vectors, declared in the axisZ block
  and used by the cross product and both unit vectors, fix the y and z rows;
- the number of initialised locals defined at function level before those
  references fixes the x row: VC6 needs five (mod 8). They count whether used
  or dead and whether int, float, pointer or const; uninitialised, static and
  typedef declarations, empty blocks, locals of the helpers or of other
  functions and file-scope declarations do not (a file-scope typedef scan,
  k = 0..17, is flat). Five locals inside the axisY block, between the two
  tests or at the head of the axisZ block count the same; after the references
  they do not (1105). The count runs 1089, 1089, 1087, 1097, 1113, 1121, 1113,
  1097 for 0..7 extra locals.

Confirmed: the count. Provisional: which locals retail had. The named clamp
bounds and identity-axis components are every literal of the function and all
are used; the two bounds with a named zero and one (`Vec3(zero, zero, high)`)
plus any other two locals, or pose pointer copies with the bounds and one more,
match equally. The axisY path must keep the member spellings: references there
cost 1095 at best for any count.

Ruled out before the count was found: a local cross product helper with or
without parentheses or with swapped operands, a named cross product local,
swapped comparison operands, swapped DotProduct arguments (1099, esi/edi
exchanged), a Vec3 copy (188..198), an inline PoseAxisDiffers test (23..130),
reordered or swapped axisZ comparisons (1004..1006), a PoseAxisRotation inline
(326..334 differing lines), a cross product wrapper (173), `else if` chaining
and `*&` operands (inert), top-declared references or pointers for both axes
(108..139, size 1128), a bool for the axisY test (61) and `-one` as the lower
bound (1113 at best).

### InterpolatePose

`0x004a8470` (cdecl; AdvanceMotionInterpolated and the phase blends call it).
Retail computes the three weighted sums at the end into a temporary, calling
`operator*` and `operator+` for them, and never uses them. InterpolatePose is
the out-of-line copy of the blend that AdvanceMotion expands as
[BlendPose](#blendpose); the two spellings are separate reconstructions of one
retail operation (tier 3), not one inline, and
[CHARACTER_MOTION_BLEND.md](CHARACTER_MOTION_BLEND.md#characterpose-constructor-and-the-shared-inline)
measures the unification. The two unused pose locals reproduce the inline
budget of this body (retail emits no CharacterPose constructor calls here);
their original declaration is unproven. InterpolatedLengthSquared and
InterpolatedUnitVector call the dot product `0x0040ae30` through Vec3DotCall
as [UnitVector](#unitvector) does, one inline level less deep
([CHARACTER_MOTION_BLEND.md](CHARACTER_MOTION_BLEND.md#actual-helper-closure-and-separate-dot-repair)).

### ApplyMotionAtPhase

`0x004a8bf0`. The frame position is the conversion helper's argument and
`frame` only its destination, which gives retail's `&frame` first; the other
spellings and the native evidence are in
[CHARACTER_MOTION_START.md](CHARACTER_MOTION_START.md#the-conversion).

### BlendFirst

ApplyMotionBlendAtPhase's first interpolation: a clamped normalised lerp of the
axes, re-orthogonalised, and a lerped position. Retail has no out-of-line copy
of it; `inline` gives the same 22 calls in place.
ApplyFourMotionBlendAtPhase expands the same retail inline twice; its copy
[BlendFirst4](#blendfirst4) differs only in the pose locals and kept sums that
reproduce retail's constructor calls there, so the two cannot be one definition
without changing one caller's bytes. An audit (2026-11-11) found no
behavioural difference between them. Each unused weighted sum has its own
three temporaries
([CHARACTER_MOTION_BLEND.md](CHARACTER_MOTION_BLEND.md#character-two-motion-pose-blending)).

### ApplyMotionBlendAtPhase

`0x004a8c50`. Not exact: 112/1011; 988 bytes compiled. Left: retail's two
CharacterPose constructor calls in the first interpolation, which come from
InterpolatePose's inline expansion. The diagnosis, the forms tried and the
native evidence are in [CHARACTER_MOTION_BLEND.md](CHARACTER_MOTION_BLEND.md);
the scratch copy that gave retail's frame is in
[INLINE_ASM_FLOATTOINT.md](INLINE_ASM_FLOATTOINT.md#second-round-the-other-18-functions).

W7 round 8 (2026-12-07, none kept; census score 0.772, 296 of 341
aligned). Retail constructs the two poses by call (`+0x177`, `+0x182`, at
ebp-0x1f8 and ebp-0x224) and calls every vector helper of the first blend
out of line; its weighted sums are not stored. In BlendFirst two pose
locals inline their constructors: the same bytes, or strict 102 with the
sums stored into the first. Natural operators in BlendFirst stay inside the
budget and expand (two poses 0.356..0.369, four 0.456, none 0.325;
ClampFloat for the clamp 0.369). InterpolatePose's own body as BlendFirst
calls InterpolatedUnitVector's out-of-line copy, which is not retail's
`0x005087b0`; InterpolatePose made inline for the whole unit gives 333 of
341 aligned here but costs slot 7 (aligned 642) and the four-pose blend
(3369 bytes).

### BlendFirst4

ApplyFourMotionBlendAtPhase's copy of [BlendFirst](#blendfirst), with the
explicit out-of-line vector views retail calls (`0x00421d00`, `0x005015b0`,
`0x00421cb0`, `0x005087b0`, `0x00515600`). Retail expands it at both call
sites; plain `inline` gets only the first expansion within VC6's inline
budget, so it is `__forceinline`. Retail calls CharacterPose's constructor for
the inline's pose locals three times in the first expansion and four in the
second (strong inference: four declared poses; retail's second expansion
stores the sums into the one at ebp-0x13c, +8/+0x14/+0x20); here every
constructor inlines. Retail's two expansions give each operator result of the
unused sums its own slot (`0x004a9437..0x004a94ce` and
`0x004a96d8..0x004a97a3`, nine distinct addresses each), so the sums use nine
temporaries, as BlendFirst's do (2026-12-07: census score 0.412 -> 0.439,
aligned 472 -> 504 of 677; strict 146 -> 109 bytes in place, with the body
12 bytes shorter). The sums still go into `linear`, as
retail's second expansion stores them; with the constructors inline those
stores are dead here, and three poses give the same bytes as four.

### ApplyFourMotionBlendAtPhase

`0x004a9050`. Not exact: 109/2138, 504 of 677 instructions aligned, census
score 0.439; 1968 bytes compiled; frame 0x3a4 against retail's 0x4d8 (0x314
before the nine sum temporaries added twelve Vec3 slots, 0x90; the other
0x134 is the seven poses retail constructs by call). KrustyBike's
UpdateRiderPose `0x0048eea0` calls it on the rider and on the bike. Retail's
two expansions are of InterpolatePose itself, whose last five sites call
`0x004a8470`
([CHARACTER_MOTION_BLEND.md](CHARACTER_MOTION_BLEND.md#characterpose-constructor-and-the-shared-inline)).
Left: the constructor calls of [BlendFirst4](#blendfirst4) and the frame they
make; a scratch copy with an out-of-line constructor overshoots by one pose
([INLINE_ASM_FLOATTOINT.md](INLINE_ASM_FLOATTOINT.md#second-round-the-other-18-functions)).
Behaviour, flags and emulation:
[GAME_BUILD.md](GAME_BUILD.md#four-pose-motion-blend); the forms ruled out are
in the target's notes in `src/krusty2/targets.json`.

W7 round 8 (2026-12-07): the nine sum temporaries above are kept;
`tools/emu_cases/four_pose.py` gives 0 of 2400 runs different at 0x27f and
0x7f. Measured on the same base and not kept: the sums dropped (no
`linear`) give the same bytes; the nine temporaries with no pose locals
score as the base did (census 0.412, strict 98); natural operators under
`__forceinline` expand (census 0.281, 2771 bytes); plain `inline` calls
BlendFirst4 out of line at the second site.
