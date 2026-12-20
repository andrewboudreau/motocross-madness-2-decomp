# Motnctrl.cpp

`src/krusty2/Motnctrl.cpp`: the motion manager and its .VUE and .MOT loaders,
and Character's motion playback, blending and phase sampling. Character is
declared in `D3DIMSoultreeCharacter.h`. The unit's `__FILE__` evidence and
bracket are in [UNITS.md](UNITS.md#physics-unit-evidence):
the functions that use `__FILE__` push the unit's string, and the others lie
between them. Its extent is in [UNITS.md](UNITS.md#unattributed-text-gap-map-and-attribution) and its
initializers in [UNITS.md](UNITS.md#dynamic-initializers-e-and-unit-attribution): the motion manager's
first, then mid-file the vector set of Math3D.h, which `MotionPose.h` brings
in. The definitions follow retail order.

Native evidence: [MOTNCTRL.md](#character-playback-and-vue-loading) (playback, the pose
helpers and the .VUE loader),
[MOTNCTRL.md](#character-motion-start-and-its-inline-asm-conversion),
[MOTNCTRL.md](#character-two-motion-pose-blending) and
[BUILDING.md](BUILDING.md#four-pose-motion-blend).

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
  [MOTNCTRL.md](#individual-identity-and-call-boundaries));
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
[MATCHING.md](MATCHING.md#far-near-miss-triage) has the instruction comparison.
A batch mutation search (2026-12-19) found nothing better in strict bytes:
its best census score, `transforms` initialised before `poses` (0.900),
is 500 of 1090 strict against the kept 505.

2026-12-20 (R): `tools/register_web.py` finds web swaps of ebp, ebx, edi
and esi (272 of 301 aligned), a callee-saved permutation; shift-normalised
0.890. The mutation search of 2026-12-19 covers the declaration orders.
Confirmed.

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
([MOTNCTRL.md](#functional-build-review-2)).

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
([MOTNCTRL.md](#functional-build-review-2), which also
has the native comparison). Row 22 of [MATCHING.md](MATCHING.md#far-near-miss-triage)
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

2026-12-20: shift-normalised 0.436 against the census 0.593 (14 of 45
jumps on target). The operator* call against the expanded Vec3 product is
the inline boundary measured above; no new form. Stays.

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

2026-12-20 (R): `tools/register_web.py` finds point swaps of eax and ecx
and a web swap of edx (133 of 137 aligned); shift-normalised 0.964. The
179 statement-move variants above cover the order. Confirmed.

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
[MOTNCTRL.md](#characterpose-constructor-and-the-shared-inline)
measures the unification. The two unused pose locals reproduce the inline
budget of this body (retail emits no CharacterPose constructor calls here);
their original declaration is unproven. InterpolatedLengthSquared and
InterpolatedUnitVector call the dot product `0x0040ae30` through Vec3DotCall
as [UnitVector](#unitvector) does, one inline level less deep
([MOTNCTRL.md](#actual-helper-closure-and-separate-dot-repair)).

### ApplyMotionAtPhase

`0x004a8bf0`. The frame position is the conversion helper's argument and
`frame` only its destination, which gives retail's `&frame` first; the other
spellings and the native evidence are in
[MOTNCTRL.md](#the-conversion).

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
([MOTNCTRL.md](#character-two-motion-pose-blending)).

### ApplyMotionBlendAtPhase

`0x004a8c50`. Not exact: 112/1011; 988 bytes compiled. Left: retail's two
CharacterPose constructor calls in the first interpolation, which come from
InterpolatePose's inline expansion. The diagnosis, the forms tried and the
native evidence are in [MOTNCTRL.md](#character-two-motion-pose-blending);
the scratch copy that gave retail's frame is in
[INLINE_ASM.md](compiler/INLINE_ASM.md#second-round-the-other-18-functions).

Tried on 2026-12-07 (none kept; census score 0.772, 296 of 341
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

2026-12-20: shift-normalised 0.673 against the census 0.772 (6 of 10
jumps on target). Retail's two out-of-line CharacterPose constructions come
from InterpolatePose's inline expansion (above); no new form. Stays.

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
([MOTNCTRL.md](#characterpose-constructor-and-the-shared-inline)).
Left: the constructor calls of [BlendFirst4](#blendfirst4) and the frame they
make; a scratch copy with an out-of-line constructor overshoots by one pose
([INLINE_ASM.md](compiler/INLINE_ASM.md#second-round-the-other-18-functions)).
Behaviour, flags and emulation:
[BUILDING.md](BUILDING.md#four-pose-motion-blend); the forms ruled out are
in the target's notes in `src/krusty2/targets.json`.

On 2026-12-07 the nine sum temporaries above were kept;
`tools/emu_cases/four_pose.py` gives 0 of 2400 runs different at 0x27f and
0x7f. Measured on the same base and not kept: the sums dropped (no
`linear`) give the same bytes; the nine temporaries with no pose locals
score as the base did (census 0.412, strict 98); natural operators under
`__forceinline` expand (census 0.281, 2771 bytes); plain `inline` calls
BlendFirst4 out of line at the second site.

2026-12-20: shift-normalised 0.359 against the census 0.439 (9 of 14
jumps on target). The seven constructed poses and the stored weighted
sums are the frame difference measured above; no new form. Stays.

## Character two-motion pose blending

`Character::ApplyMotionBlendAtPhase(int, int, float, float)` is a reviewed-nonexact source implementation. The complete retail body is 1,011 bytes, ending with RET 16 at 0x004a9040..0x004a9042. The following 13 NOPs precede the next function at 0x004a9050. Every decoded branch stays inside that extent. Method naming and original translation-unit ownership remain provisional.

Authentic VC6 emits a 988-byte method (strict 112/1011, aligned 296/341) with no extra compiler flag (the private first-interpolation helper `BlendFirst` is `inline` and expands in place, as retail's does). Both frame indices are rounded with retail's inline-asm helper `FloatToIntFistp` ([INLINE_ASM](compiler/INLINE_ASM.md#inline-asm-float-to-int-helper)), which also gives the method retail's EBP frame; it replaced a 368-byte out-of-line conversion helper compiled with `/QIfist`. The missing CharacterPose constructor calls (retail calls 0x004a8930 twice) still change code layout and stack allocation. Before `BlendFirst` was inlined, the method was 441 bytes plus a 652-byte out-of-line helper; inlining raised match_one's aligned instructions from 34 to 128 of 341 without changing any harness result. No production source contains copied retail instructions or retail dispatch.

Retail's two 0x004a8930 calls sit right after the hasPose store at the top of the pose loop, the same shape as Motnctrl.cpp's BlendPose7 unused locals. Tried and rejected (linked masked score 0.793 unchanged unless noted): one to four unused CharacterPose locals in the call-form `BlendFirst` (VC6 still emits no constructor call) and `BlendFirst` rewritten in BlendPose7's operator form (0.575, 390 instructions).

`BlendFirst`'s three unused weighted sums give each operator result its own temporary (nine Vec3 locals), because retail's scale/add calls at 0x004a8f31..0x004a8fc2 pass nine distinct stack addresses; reusing three temporaries scored strict 102. The same change in 0x004a9050's `BlendFirst4` (whose retail expansions also use nine distinct slots each) scored strict 109 against 146 (aligned 504 against 472 of 677), so it was not kept there.

### CharacterPose constructor and the shared inline

0x004a8930 (`mov eax, ecx; ret`, exact in config/vc6_calibration.json) is CharacterPose's implicit constructor, non-trivial only because `Vec3() {}` is user-declared. All 15 retail calls are in Motnctrl.cpp's extent: slot 7 0x004a70c0 (0x004a71ef, 0x004a71fb, 0x004a77f1, 0x004a77fd, 0x004a7809, 0x004a7815), this method (0x004a8dc7, 0x004a8dd2) and 0x004a9050 (0x004a92b0, 0x004a92bb, 0x004a92c6, 0x004a9546, 0x004a9551, 0x004a955c, 0x004a9567). The only other aligned `8b c1 c3` body, 0x0051eae0 (ChatInput::GetLine), is a separate copy, so the body is not folded across units. Confirmed by compilation: a declared, out-of-line `CharacterPose()` defined in Motnctrl.cpp is wrong. AdvanceMotion 0x004a6bb0 and InterpolatePose 0x004a8470 construct their pose locals without a call, and that variant drops AdvanceMotion from exact 1293/1293 to 164/1295. An explicitly `inline` constructor defined later in the unit is byte-identical to the implicit one. So retail's calls are the inline constructor emitted out of line once the caller's inline budget ([INLINE_BUDGET](compiler/INLINE_BUDGET.md)) runs out.

Strong inference: retail's first interpolation here, 0x004a9050's two, and slot 7's BlendPose7/BlendPose7B are in-place expansions of one inline function, InterpolatePose. The evidence is that each caller expands its first site or sites and calls the out-of-line copy 0x004a8470 for the rest. This method expands 1 of 3 sites, 0x004a9050 2 of 7, slot 7 2 of 5 and AdvanceMotion 1 of 1. The expansions call 0x005087b0 for normalisation (InterpolatedUnitVector out of line). The expansions' pose locals are where the constructor calls come from:

- This method: two calls.
- 0x004a9050: three calls in the first expansion and four in the second.
- The second four-pose expansion stores the weighted sums into its first pose, at ebp-0x13c, +8/+0x14/+0x20.

One caveat: the harness's first negative control (below) shows that the current InterpolatePose body, substituted here, differs from retail at PC24.

Making InterpolatePose `inline` and using it for every site was measured (2026-11-29, strict/aligned):

- With two pose locals: this method 103/1011, aligned 333/341 (8 differences, 1 constructor call, frame 0x1f8).
- With three pose locals: 123/1011, aligned 337/341 (5 differences, retail's 2 calls and frame 0x224). But 0x004a8470 itself drops from exact to 138/1205.
- Any pose-local count other than two (1 to 4, leading or trailing) breaks exact 0x004a8470.
- With two, also unifying 0x004a9050 and slot 7 gives 147/2138 and 164/3934, against 307/3333 for slot 7 today.
- A separate inline copy of InterpolatePose's body as `BlendFirst` scores 31-52 strict.

So the unification that would explain all three callers cannot land without losing InterpolatePose and slot 7. The near miss is the budget split between the expansion's pose locals and the failed InterpolatePose sites.

### Receiver and call boundary

The genuine Character declaration retains its virtual GameObject base. Raw D3DIMSoultreeCharacter primary COL/type descriptors place Character at nonvirtual offset zero; GameObject is a separate virtual-base view. Bike's rider producer calls the actual D3DIM constructor at 0x00407c6c and stores its returned pointer at Bike +0x5c4 at 0x00407c84. Calls at 0x004075b7 and 0x004075da pass that retained rider pointer and the embedded Character/D3DIM view at Bike +0x21c, respectively.

The narrow rider call cast is applied in Bike and its existing KrustyBike sample caller. This does not establish complete equivalence of BikeA5C4 and Character. The complete Bike caller remains nonexact.

VC6 probes pin Character size 0x1cc, Motion size 0xcc, frame-record size 12 and pose size 44, with pose fields at offsets 0/4/8/20/32. Character's member-pointer representation is 12 bytes. The fixture uses a separate four-byte zero-adjustment thiscall entry for the retail address, rather than copying a raw address into a genuine Character member pointer. The candidate itself uses the genuine class declaration.

### Operation and conversion

The method selects frame pairs using `(frameCount-1)*phase`, a binary32 spill, subtraction of 0.5, another binary32 spill and current-rounding signed FISTP32. It stores the first motion/current-frame fields, caches both frame pairs, interpolates each pose and blends their results with `1-weight`. The loop reloads currentFrame/count after every primary slot-4 callback. Cached frame pointers and subsequently reloaded pose pointers remain distinct. There are no argument clamps or handle checks before frame selection; the individual pose interpolation weights are clamped.

Both conversions reuse one integer destination. The second does not initialize its old destination from the second frame count. Each conversion is retail's `fld; mov eax; fistp dword ptr [eax]`, so rounding, FP exceptions and the unmasked-invalid no-store come from the instruction itself. A plain `(int)` cast instead truncates through `__ftol`; the retained control shows the resulting frame-selection mismatch.

The start candidate's complete object (13 sections, 22 relocations) is pinned as well; its 320,999-case regression still passes. FP exception status excludes x87 TOP bits. Full saved register-stack contents, instruction pointer identity and exception resumption are not claimed equivalent.

### Actual helper closure and separate dot repair

Retail's first interpolation expands through out-of-line vector operations. Replacing it with a third InterpolatePose call produces an observable PC24 mismatch. `BlendFirst` therefore retains the actual subtract, scale, add, normalize and cross providers. Its 22 direct calls (now emitted in the method, like retail's 22 calls to 0x00421d00/0x005015b0/0x00421cb0/0x005087b0/0x00515600) are three subtractions, nine scales, six additions, two normalizations and two cross products. The final three add results are unused, but their six scales and three additions remain emitted; possible FP/read side effects are not deleted.

The second interpolation and final blend call the existing full 1,205-byte InterpolatePose. Its old header-inline DotProduct emitted 29 bytes with a different addition association. The retained PC24 control demonstrates the resulting mismatch despite the strict calling body. Interpolation-specific inline length/unit helpers now call the actual strict Vec3DotCall. Exactly two relocation destinations change in InterpolatePose; all instruction bytes and its full extent remain identical. Every other Motion aggregate section is unchanged, including the old inline DotProduct used elsewhere. This is not a general repair/acceptance claim for those other methods.

| Actual provider | Retail VA | Full bytes |
|---|---:|---:|
| Vec3 constructor | 0x00404e60 | 25 |
| Add / Subtract / Scale | 0x00421cb0 / 0x00421d00 / 0x005015b0 | 69 each |
| Dot call view | 0x0040ae30 | 29 |
| Cross call/value views | 0x00515600 | 91 |
| Vec3Normalize | 0x005087b0 | 150 |
| FastInvSqrt | 0x00460c00 | 107 |
| InitFastInvSqrtTable | 0x00460bb0 | 74 |
| InterpolatePose | 0x004a8470 | 1,205 |

Fourteen strict comparisons cover ten distinct target addresses, including repeated call/value and extracted/full-aggregate checks. The extracted pose object's four non-initializer COMDAT helpers are Vec3 construction, add, scale and cross; each complete body is checked. Vec3Normalize calls actual FastInvSqrt. No nonexact length/dot helper is substituted in the tested blend graph.

The fixture separately executes actual source and untouched retail table initializers and requires equality of all 128 table bytes. Both blend/helper graphs then execute without reference branch/call/table patches. Only the primary virtual application boundary is scripted.

Math3D header inclusion adds ordinary reconstructed-TU startup overhead: 60 bytes of aligned private vector BSS, 16 bytes of CRT entries and eight initializer bodies (5/60 bytes per pair). Their full bodies/relocations are compared with canonical Math3D's emission. This is not evidence of original TU ownership. The new candidate has 17 nondebug sections and 54 relocations. Every game import already has an actual source provider; the conversion also uses the existing native CRT control-word routine.

### Native evidence and limits

The retained native fixture compares 576,692 scenarios:

- 570,240 pose cases: eight prepared pose sets, both frame counts 1..6, 33 finite phases, five weights and twelve masked PC/RC combinations.
- 48 callback/alias cases: four alias arrangements and twelve modes covering current-frame/count changes, cached versus reloaded frame/pose pointers, current-motion replacement, deliberate throws and invalid pointer mutations. Completion/count or specific exception/access oracles accompany differential comparison.
- 180 progressive pose-boundary cases, four nonpositive pose-count cases, 72 finite weight-clamp cases and four progressive Character-output cases.
- 6,144 exception cases: all combinations of six exception masks, twelve PC/RC combinations and eight specified phase bit patterns. This does not cover arbitrary phases, NaN payloads, frame counts or FP inputs.

Independent oracles check 51,240 frame-boundary AVs, 176 progressive pose-read AVs and three Character write AVs, plus selected-frame state, no-extra-write behavior, callback counts and partial Character state for unmasked inexact/invalid conversions. Callback mutations and the exception matrix contain additional exceptions. Progressive read oracles use the decoded first failing load, including DWORD accesses starting beyond the first guard-page byte.

The full prepared World, both frame pages, callback records and Character guard page are compared. Captured temporary CharacterPose padding bytes +1..3 are normalized because neither body defines them; semantic fields remain compared. Independent pose values use seed-zero identity axes and binary-fraction positions. Varied finite sets receive differential checks, not a claimed independent normalization oracle. `/Od /Op` applies only to the fixture's independent float-store oracle; game sources/helpers retain their ordinary profiles.

Prepared storage is not a constructed object lifetime. The callback models application, not scene-tree updates or rider rendering. Aliases cover shared motion arguments, frame arrays and pose arrays, not arbitrary overlapping Character/Motion objects. Bounded callback counts exclude unbounded corrupted loops. Full exception register context, asynchronous mutation, allocation/cleanup and whole-game startup/racing are outside this experiment.

Three current-harness negative controls must fail at known comparisons: replace the first path with InterpolatePose; restore inline DotProduct; replace both `FloatToIntFistp` calls with `(int)` casts. The first two fail specific PC24 pose comparisons, and the third fails a frame-selection comparison (seed 0, phase 5), where truncation picks another frame.

### Whole objects and portable pins

Bike's full 242-section/1,089-relocation object and the KrustyBike sample's 271/1,443 object are preserved under the rider-call name alone. The Motion sample's 37/249 object changes only two InterpolatePose callee relocations. InterpolatePose has since moved to the canonical `src/krusty2/Motnctrl.cpp`; the sample object is now 36/218, the same sections less InterpolatePose, with slot 7's three calls to it external. The start object's 14/24 contents remain identical. Data, CRT, EH and other methods remain intact; no extent is shortened.

Filename normalization enumerates only Bike.cpp, the actually emitted KrustyBike.cpp spelling and the Motion sample. Fresh actual-checkout baseline objects equal their private baseline views under those strings. All four changed objects plus the new candidate also compare completely across two independently compiled private roots. No arbitrary path collapsing, header wildcard, payload exclusion or discarded relocation is used.

Seven existing pin files receive narrow transitions after reproducing every old affected value from the accepted emitter composition, including its repaired Rider pin. Five whole-object fixtures, the gearbox named partials and the Rider test change only for the proven blend-call name. Resolved model fingerprints and 35 additional resolved Bike partial pins remain unchanged. The private composed run passes ten focused tests; it is not a whole-game validation run.

### Functional build review

The actual build compiles 271/271 translation units and removes exactly the
Character method and provisional rider name (195 to 193), with none added.
All 270 old objects preserve their complete sections and relocations under the
rider name except the two independently verified InterpolatePose dot-call
destinations. The new 17-section/54-relocation object equals the reviewed
private candidate. All source/header hashes, configuration and compiler flags
are checked in `work/game-build/round60-blend-link-proof.json`.

At this slice, calibration remained 3,023/3,034 strict and physics 1,086/1,162
strict, with all prior scores and full extents unchanged. Existing Vehicle
records in the two shared fixture files are preserved; only reviewed Bike
records are combined. Three additional pins in the newer Vehicle/Soultree tests
were reproduced from actual link and test objects before their sole name
transition. Six combined affected tests pass at the actual checkout path. This
is separate from the private ten-suite proof above. Bounded native proof does
not establish complete startup, integrated animation or racing.

```powershell
$env:VC6_ROOT=(Resolve-Path work/vc6sp3-disc).Path
$env:MCM2_EXE=(Resolve-Path work/game/mcm2.exe).Path
$env:PYTHONPATH='.;tests'
python -m unittest test_character_motion_blend -v
```

## Character motion start and its inline-asm conversion

`src/krusty2/Motnctrl.cpp` reconstructs the complete
`Character::ApplyMotionAtPhase(int, float)` body at `0x004a8bf0`. The retail
extent is **81 bytes**, ending with `ret 8` at `0x4a8c3e`; fifteen NOPs separate
it from the next method at `0x4a8c50`. The method name remains provisional.
The source is **strict exact**: authentic VC6 SP3 emits all 81 bytes and
relocations of retail. It needs no extra compiler flag. Its conversion is retail's inline-asm `fistp`
helper `FloatToIntFistp` ([INLINE_ASM](compiler/INLINE_ASM.md#inline-asm-float-to-int-helper)).

### Behavior and receiver

The method treats the integer handle as a Motion pointer. It reads
`frameCount` at `+0xa8`, subtracts one, multiplies by the phase argument,
subtracts `0.5f`, and stores/reloads the intermediate as binary32. Retail then
converts that value with signed-32 `FISTP` under the current rounding mode.
There is no clamping or null validation.

It stores the Motion pointer to `Character::currentMotion` (`+0x18`) before
reading the Motion frame-array pointer (`+0xa4`). The selected frame is a
12-byte MotionPoseList. It stores that pointer in `currentFrame` (`+0x1c`)
and invokes the existing `ApplyPoseList` at `0x4a8a80` with mask zero.
The complete 59-byte helper walks the list and calls virtual slot 4 for each
pose. Callback changes to the list can affect subsequent iterations.

The retained test reads the primary D3DIMSoultreeCharacter COL/type descriptor
and its Character base PMD directly from the pinned retail image. Character is
at offset zero; the virtual GameObject base is distinct. The native fixture
uses the actual source declarations on prepared raw storage. It does not run
constructors or establish complete object lifetime. The separate BikeA5C4 and
KbA5C4 call views retain their declarations. Their five motion-start calls now
use explicit primary Character conversions, with independent receiver-production
and complete-caller evidence in [BIKE.md](BIKE.md#rider-motion-start-connections).

### The conversion

Retail's `fld dword ptr [ebp+0xc]; mov eax, dword ptr [ebp-4]; fistp dword
ptr [eax]` is the expansion of the developers' inline-asm helper, written here
as `FloatToIntFistp((motion->frameCount - 1) * phase - 0.5f, &frame)`. The helper
is shared with 24 other retail functions; its evidence and the measurements are in
[INLINE_ASM](compiler/INLINE_ASM.md#inline-asm-float-to-int-helper).

The position is the helper's argument expression and `frame` is only its
destination, so VC6 takes `&frame` (retail's `lea eax, [ebp + 8]`) before it
loads the count. That this was the original spelling is inferred from the
bytes. A named `frame = count - 1` rounded in place (the blend sibling's form)
and a `phase = ...` assignment both stay at 65 of 81; a float position local
gives 59 and storing `currentMotion` first 45.

The candidate's conversion is retail's instruction, so its behavior follows
from the x87 semantics directly. It rounds a binary32 value under the current
control word. A signed-32 overflow or NaN raises invalid. Masked, it stores
the integer indefinite `0x80000000`; unmasked, **it does not store its
destination**. Retail's `frameCount-1` temporary shares that destination's
slot, so the old value survives an unmasked invalid conversion, and the
pending exception can let later integer stores and helper calls run before it
is delivered. The native comparison below covers all of these.

An ordinary cast would not do: VC6 sends it through `__ftol`, which truncates
and switches the control word temporarily. `/QIfist` would emit a 64-bit
integer store instead. The earlier candidate used a 368-byte local
conversion helper compiled with `/QIfist` to reproduce the 32-bit behavior; it
was replaced by `FloatToIntFistp`.

### Native and object evidence

`tests/test_character_motion_start.py` executes the actual standalone candidate
object. It extracts the unchanged ApplyPoseList source solely to link a
small native executable, then requires both that extracted body and the full
canonical Motnctrl TU's body to match all 59 retail bytes and relocations.
The only scripted game dependency is virtual slot 4; no source math or frame
selection helper is mocked.

The fixture maps the hash-pinned private retail image only for comparison and
redirects its sole verified direct call to that same strict pose-list helper.
No copied code or retail dispatch is used in production. A second compilation
through the actual game builder's source-compilation path, include inventory
and configured command must preserve **every nondebug section byte and relocation
identity** of the tested object, including the ordinary header-emitted vector
initializers. Those private initializers do not establish retail TU ownership.
The candidate imports only the existing pose-list helper and the ordinary CRT
floating-point marker, and its one `fistp` is retail's `dword ptr [eax]`.

**320,999 native scenarios** compare the guarded Character storage, Motion,
frame lists and their complete committed page, pose storage, ordered callback
payloads and callback-visible state, final floating-point status/control,
exception code, and access-violation kind/address:

- 34,560 combinations cover 18 frame counts, 20 phase bit patterns, all four
  rounding modes and three precision modes, and eight callback behaviors.
- 276,480 cases cover every combination of the six floating-point exception
  masks, the same rounding/precision modes, counts and phase patterns.
- 1,440 cases add negative counts, INT_MIN, INT_MAX and binary32 integer-precision
  boundaries. The emitted subtraction wraps as retail's DEC does.
- 8,192 deterministic finite raw phase cases broaden exponent/significand input.
- 320 cases exercise null and invalid Motion, frame-array and receiver pointers.
- Seven independent outcomes check nearest-even versus upward selection,
  actual pose order, callback list mutation and thrown exceptions, unmasked
  invalid destination retention, and before/after-write null faults.

The frame array resides in a committed page within a 64MB reserved guard
region. An arbitrary invalid index can nevertheless land on unrelated readable
memory elsewhere in the process. If the actual pose walker reaches the callback
with such a frame, the callback records only its arguments, receiver and frame
pointer, then raises a labeled scripted exception **before** dereferencing or
mutating that foreign frame. A separate callback cap raises after eight events.
These are bounded callback comparisons, not claims about real invalid-memory
gameplay behavior. The range check uses unsigned subtraction, with direct tests
for null, a wrapping high pointer, and both valid page boundaries.

The fixture resets the x87 state between scenarios because an unmasked fault
may leave stack entries unpopped. At a floating-point fault it compares the
control word and all status bits **except TOP**, the transient x87 register-stack
index. Floating-register contents, tags, instruction/data pointers, arbitrary
incoming x87 stacks and exception-resume behavior are not compared. Faults are
caught and execution is not resumed inside either body. These finite checks do
not establish universal exception-context or whole-game equivalence.

### Functional build review

The complete method is strict exact; the limits above still apply to the
native checks. Existing source
bodies, headers and matching targets are unchanged by its extraction. The later
rider connections preserve complete caller bytes under the two documented
symbol substitutions. The blend
method at `0x4a8c50` ([the blend](#character-two-motion-pose-blending)) and
the four-pose method at `0x4a9050`
([BUILDING](BUILDING.md#four-pose-motion-blend)) are separate candidates.
Startup, full animation and racing remain separate validation gates.

```powershell
$env:PYTHONPATH='.;tests'
$env:VC6_ROOT=(Resolve-Path work/vc6sp3-disc).Path
$env:MCM2_EXE=(Resolve-Path work/game/mcm2.exe).Path
python -m unittest discover -s tests -p test_character_motion_start.py -v
```

## Character playback and VUE loading

### Functional build review

`Character::AdvanceMotionInterpolated` and `MotionManager::LoadVue` are
complete, reviewed nonexact bodies in the canonical unit
`src/krusty2/Motnctrl.cpp` (moved in from their sample in retail order,
with the slot 7 helpers `RotatePose` and `PoseRotation`). The native tests
link them through a validation unit extracted from the canonical file
(`playback_source` in `tests/test_character_motion_blend.py`).
The retail source path and loader diagnostic references support Motnctrl.cpp
ownership; the neighboring pose helpers have bracket evidence only. Semantic
names and reconstructed types remain provisional.

| Body | Retail VA | Retail bytes | Candidate bytes | Status |
| --- | --- | ---: | ---: | --- |
| LoadVue | `0x004a5e40` | 1090 | 1088 | Nonexact |
| Character slot 7 | `0x004a70c0` | 3327 | 3333 | Nonexact |
| RotatePose | `0x004a7dc0` | 523 | 523 | Nonexact |
| PoseRotation | `0x004a7fd0` | 1121 | 1121 | Strict exact (sample; local identities provisional) |
| ClampFloat | `0x004a8440` | 44 | 44 | Strict exact |
| InterpolatePose | `0x004a8470` | 1205 | 1205 | Strict exact (canonical `src/krusty2/Motnctrl.cpp`) |
| CharacterPose constructor | `0x004a8930` | 3 | 3 | Strict exact |

Slot 7 advances the current motion, interpolates or extrapolates its poses,
applies them through virtual slot 4 or 5, and handles blend completion,
loop restart and stopped motion. The blend path preserves retail's repeated
interpolation call and the node translation override. Two native comparisons
exposed precision differences in the earlier candidate:

- The blend extrapolation must round the subtraction, both scales and addition
  separately. Existing `Vec3SubtractCall`, `Vec3ScaleCall` and `Vec3AddCall`
  declarations preserve the decoded call boundaries. Inlining the arithmetic
  produced a one-bit position difference even at 15 fps.
- Playback rotation retains the integer frame rate in x87 while translation
  receives its rounded float copy. An explicit double conversion preserves the
  integer above `2^24`; the earlier float conversion changed the rotation.
  The blend rotation also preserves its different `(angle * time) * fps` order.

`AxisAngleMatrix` takes the shared `Matrix4`, so the call passes the local
rotation matrix directly.
The three explicit vector call views also occur in canonical motion,
Soultree, Vehicle and BVH source. Their complete strict implementations now
live in `src/krusty2/VectorCalls.cpp`; both native playback and pose
tests link that actual production object. See [the provider proof](VECTORCALLS.md).

### Native comparison

`tests/test_character_motion_behavior.py` compiles the actual standalone
candidate with VC6 SP3 `/O2 /GR /GX /MT /Z7` and checks its complete COFF extent
and three strict helper matches. It executes both the candidate and the
hash-pinned retail bodies in 835,584 scenarios, comparing complete Character,
motion, frame, input-pose and node-table state, the return value, and ordered
applied poses with Character state at each callback. Only the pose's three
uninitialized padding bytes are normalized.

Coverage includes zero through three poses in four-frame motions, stopped and
looping states, both application slots, translation flags, blend weights below,
inside and above the transition, interpolation and extrapolation, fractional
time steps, fps 1 through 120 at selected rates and 16777215/16777217/16777219.
Another 16,384 of those scenarios vary finite axes, positions and times with a
deterministic generator. Candidate pose helpers execute unchanged. External
math other than the explicit vector calls, frame advancement and restart use retail dependencies; application
slots are observers. Four decoded CRT call sites use native VC6 CRT functions.

`tests/test_character_pose_helpers.py` separately exercises 159,744 complete
state comparisons: 43,008 RotatePose, 9,216 PoseRotation and 107,520
InterpolatePose cases. It checks separate buffers, in-place rotation,
interpolation into either input, identical inputs, and axis/angle output
aliases into input storage. Finite random axes span zero through 1024 scale;
parameters include signed zero, negative angles and values on both sides of
the interpolation clamp boundaries. Input/output storage and guard bytes are
compared without normalization. Other external math dependencies still use retail.

`tests/test_motion_vue_behavior.py` checks the standalone 1088-byte loader and
its one-state C++ unwind metadata, then compares 33,280 scenarios. It observes
complete Motion, Character and manager storage, heap bytes and liveness, and
ordered stream/allocation/node-lookup calls. Cases include mixed-case text,
signed fractional and exponent values, y/z conversion, frame/transform counts,
known-node subsets, truncation, open failure, seek return failure, allocation
throw/null paths, read and node-lookup exceptions, and constructor unwind.
The native CRT parses both sides; streams, allocation and node lookup are
scripted. The test preserves the retail early-open-failure leak and checks
constructor placement-delete behavior. Unrelated dependencies fail immediately
if accidentally reached.

These are bounded differential tests of real compiled bodies, not proof for
every float bit pattern, malformed asset or hierarchy. They do not establish
working source-built animation, asset loading or racing. Private retail mapping
exists only in tests; production contains ordinary C++ and no retail dispatch.

```powershell
$env:PYTHONPATH = '.'
$env:VC6_ROOT = (Resolve-Path work/vc6sp3-disc).Path
$env:MCM2_EXE = (Resolve-Path work/game/mcm2.exe).Path
python -m unittest discover -s tests -p test_character_motion_behavior.py -v
python -m unittest discover -s tests -p test_character_pose_helpers.py -v
python -m unittest discover -s tests -p test_motion_vue_behavior.py -v
python tools/build_game.py -j6
```

Before the game linked, the motion unit removed two missing names and introduced
none. Its admission and the later vector-provider integration preserved all
prior strict matches; both near-miss comparisons reported zero drops. The
current composition is in [BUILDING.md](BUILDING.md#current-state).

The status, the source shapes and the forms tried of each function, among them
SmoothStep's float copy and RotatePose's forms, are in the sections above.

## Character primary virtual defaults

`src/krusty2/Motnctrl.cpp` defines five individually identified default
methods as ordinary empty C++ definitions, after Character's destructor. They
reproduce complete retail bodies under authentic VC6 SP3, with no imports, data,
initializers, assembly or retail dispatch. The unused argument types remain
unproven. Shared return instructions alone do not establish method identity.

The unit is provisional (the class's unit). All five bodies are identical-code
folds at `0x00464e80`/`0x00464e90`, inside FollowCam.cpp's span, so their
addresses carry no ownership and their place in the file is unknown (each
group keeps an `//! order` tag). Motnctrl.cpp holds every other out-of-line
Character method, the constructor `0x004a6780` that stores the primary table,
and the primary table itself (`??_7Character@@6B0@@`). Until W4 U5 the five
were defined in a file of their own, `CharacterDefaults.cpp`.

| Primary slot | Existing source method | Retail VA | Complete bytes |
| --- | --- | --- | --- |
| 0 | `BuildModel()` | 0x00464e90 | 1, `ret` |
| 2 | `CaptureRestPose()` | 0x00464e90 | 1, `ret` |
| 3 | `CaptureFramePoses(MotionPoseList*)` | 0x00464e80 | 3, `ret 4` |
| 9 | `CopyModelFrom(int)` | 0x00464e80 | 3, `ret 4` |
| 10 | `DumpNodeTransforms()` | 0x00464e90 | 1, `ret` |

The one-word cleanup is decoded evidence; `int` remains the existing provisional
argument type. No argument or receiver memory is accessed. Existing slots 4, 5
and 6 already have separate source definitions and are unchanged.

### Individual identity and call boundaries

The raw retail primary table at 0x00555318 has COL 0x0055d7d8, literal RTTI name
`.?AVCharacter@@`, and object offset zero. Its five entries identify these
defaults separately. The actual Motnctrl object emits those same five decorated
method references in `??_7Character@@6B0@@`. Character's GameObject virtual-base
table is distinct, at 0x005552a8 with object offset 416. Raw base descriptors
record Character's PMD as `(0,-1,0)` and GameObject's as `(0,4,4)`.

The complete strict 335-byte Character constructor at 0x004a6780 writes the
primary table through `[ebx]` at 0x004a67af. Its `ret 8` includes the existing
hidden most-derived flag; that constructor interface is not the callbacks'
interface. The complete strict 145-byte slot 1 at 0x004a6930 calls primary slots
0 and 2 during motion setup, through `[edx]` and `[eax+8]` respectively.

D3DIMSoultreeCharacter's primary table at 0x00551530 has its own literal RTTI
and zero-offset COL. It overrides all five entries with 0x00445a70, 0x00445fc0,
0x00446110, 0x00445ec0 and 0x00446520. Its GameObject virtual-base table is at
0x005514c0, object offset 532. The retained test checks these raw identities and
the distinct emitted derived primary references. No inheritance, vtable or class
declaration changes are needed for the new definitions.

### Validation and source linking

`tests/test_character_defaults.py` passes **76 strict checks**: the five
complete bodies and every registered strict body in Motnctrl and
D3DIMSoultreeMotnctrl. COFF auxiliary extents independently report 1 or 3 bytes;
the bodies have no relocations, so none reads a vptr, a virtual-base table, an
argument or storage. The test also checks the retail padding after each full
return body, four raw tables, the two actual primary tables and the
constructor/motion-setup instructions above. It does not construct a
Character, execute its full lifecycle or test racing. (While the five had a
file of their own, a native fixture linked that object and called each one
4,902 times on prepared storage; Motnctrl.obj does not link on its own, and
the bytes settle the same question.)

```powershell
$env:PYTHONPATH='.'
$env:VC6_ROOT=(Resolve-Path work/vc6sp3-disc).Path
$env:MCM2_EXE=(Resolve-Path work/game/mcm2.exe).Path
python -m unittest discover -s tests -p test_character_defaults.py -v
```

## Bike rider-motion and local zero-vector connections

KrustyBike now calls the existing Character motion methods through the rider's
primary Character pointer. Three obsolete external names are removed across
41 production sites. The isolated source build compiles 222 translation units
and changes **358 to 355 unresolved names** without new unresolved names.

| Retired view | Existing provider | Retail VA / complete bytes |
|---|---|---|
| `KbA5C4::FindMotion` | `Character::FindMotion(const char*, int)` | `0x004a6b30` / 24 |
| `KbA5C4::SetMotion(int)` | `Character::SetMotion(Motion*)` | `0x004a8b40` / 27 |
| `KbA5C4::ApplyRestPose` | `Character::ApplyRestPose()` | `0x004a8b00` / 15 |

All three supplied bodies match strictly with relocations resolved. The
converted production sites are 37 FindMotion calls, three SetMotion calls and
one ApplyRestPose call. Their complete callers also match strictly:

| Caller | Retail VA / bytes | Converted sites |
|---|---|---:|
| Slot 97 | `0x004912d0` / 624 | 15 |
| Load | `0x0048fc80` / 5,384 | 23 |
| Slot 49 | `0x00496790` / 1,400 | 1 |
| StartTrick | `0x0048d910` / 123 | 1 |
| StartAltTrick | `0x0048d990` / 98 | 1 |

There were already 24 calls to these canonical methods in the same object;
the current total is 65. The included sample aggregate has one additional
SetMotion call in its partial slot 102, for a total of 66. No partial method
was promoted. The genuinely missing `KbA5C4::ApplyMotionAtPhase` and the provisional
field view remain unchanged.

### Receiver and handle boundaries

Bike::Load constructs D3DIMSoultreeCharacter and stores its primary pointer
at Bike `+0x5c4`. Existing Bike methods already pass this pointer to Character
methods. Retail RTTI places Character at nonvirtual offset zero within
D3DIMSoultreeCharacter; its virtual GameObject base is a separate subobject.
These calls use the primary pointer, with no GameObject conversion.

FindMotion returns a Motion pointer through the existing global manager. The
callers retain that pointer's 32 bits in their current integer handle arrays.
SetMotion now explicitly converts the handle back to Motion*. Its complete
body clears stopped, stores the pointer, loads the first frame through
Motion `+0xa4`, and clears blending. Missing motions retain the observed fault
after the first two stores; no speculative null guard was added.

ApplyRestPose passes the receiver's pose list at `+0x190` and mask zero to the
existing 59-byte ApplyFullPoseList method. That method visits the 0x2c-byte
records and invokes primary virtual slot 6. It does not call through the
virtual GameObject base or substitute a guessed pose operation.

The three-provider trial preserves all **611 nondebug sections and 2,815
relocations** across KrustyBike, its sample aggregate and Motnctrl under only
the three verified external-name substitutions. Raw section bytes, flags,
relocation kinds/addends and defined section/offset targets remain unchanged.

### Reusing the existing local zero vector

Six production reads formerly imported `g_kbZeroVec`. They now use this
translation unit's already emitted `kVec3Zero`, declared by Math3D.h. No new
storage or initializer was introduced. The original local COFF symbol is
`_kVec3Zero`, storage class 3, in writable `.bss`. Its complete 60-byte
initializer at `0x004911a0` writes zero to `0x0067c348`, `0x0067c34c` and
`0x0067c350`. The five-byte thunk at `0x00491190` is the corresponding
`.CRT$XCU` entry. Both bodies match strictly; the exact relocation chain is
retained in the test.

This data connection preserves all **514 nondebug sections and 2,497
relocations** in the two caller objects. The one changed identity is the
former external reference becoming a reference to the existing local
section/offset. Initializer, CRT-registration and storage bytes are unchanged.
The isolated link after the separately reviewed UI-default additions changes
**348 to 347 unresolved names**, compiling 223 translation units.

Slot 11 (FindPlacement), formerly a sample that read the provisional
`g_kbZeroVec`, now sits in KrustyBike.cpp and reads `kVec3Zero` too; the old
binding was retired with the sample.
No whole-class or translation-unit ownership claim follows from this local
data connection.

### Retained regression

`tests/test_bike_connections.py` checks 189 strict bodies and ten complete
partial fingerprints, all 65 current production and 66 aggregate motion calls,
the primary Character relationship, and the zero-vector initializer/storage
chain. Four historical aggregate fingerprints were refreshed only after their
old digests were checked against the private baseline and complete byte/target
preservation was proved. Function extents and scores did not change.

The native fixture extracts unchanged current source and independently requires
strict matches for both the full production-TU and extracted bodies. It executes
the actual MotionManager::Find, FindMotion, SetMotionByName, SetMotion,
ApplyRestPose and ApplyFullPoseList bodies. Only virtual pose application is
observed through a synthetic primary vtable; no direct motion helper is mocked.

The **4,928 native cases** comprise 3,840 lookup/state/missing-name cases,
576 rest-pose iterations and ordered callback checks, 256 direct pointer-handle
round trips, and 256 zero-vector branch cases. The last group executes the
complete strict 103-byte KrustyBike slot 76 body against its own normally
initialized TU-local constant, checking input/receiver/return guards. Its
opposite Bike branch is a fail-fast dependency outside that bounded test.
The test-only address accessor exposes the actual local constant, not another
zero-vector object.

The earlier character, text, network and gearbox regressions also pass on the
composed headers. These results do not establish a full animation lifecycle,
working rendering or a linked game.

```powershell
$env:PYTHONPATH = '.;tests'
$env:VC6_ROOT = (Resolve-Path work/vc6sp3-disc).Path
$env:MCM2_EXE = (Resolve-Path work/game/mcm2.exe).Path
python -m unittest test_bike_connections test_scene_connections test_bike_connections test_bike_connections test_vehicle_connections -v
```

## Character motion caller connections

Bike's rider-motion lookup and BikeRace/KrustyUI's named-motion selection now
call the existing Character implementations. Explicit casts occur at those
boundaries; the provisional caller views, fields and virtual declarations
remain unchanged. No new provider, wrapper, linker alias or shared class
declaration is introduced.

| Retired call view | Existing provider | Complete strict extent |
|---|---|---:|
| `BikeA5C4::FindMotion` | `Character::FindMotion`, `0x004a6b30` | 24 bytes |
| `BikeRaceD3DIMSoultreeCharacterView::SetMotionByName` | `Character::SetMotionByName`, `0x004a8b10` | 33 bytes |
| `KrustyUID3DIMSoultreeCharacterView::SetMotionByName` | Same Character provider | 33 bytes |

The Bike calls retain their motion names and lookup arguments. The canonical
lookup returns `Motion*`; an explicit pointer-to-int cast preserves the pointer
bits in Bike's existing 32-bit pose-handle fields. This is not a numeric motion
index or an ownership transfer. The flag character retains its `Stand`,
`FlagStart` and `FlagLoop` selections, and the garage previews retain `Spin`,
`WaitR` and `WaitB`. The BikeRace sample's setup call uses the same boundary.

The BikeRace, KrustyUI and selection-dialog character views have since been
retired: the flag girl, garage character, rider preview and per-manufacturer
bike models are typed `D3DIMSoultreeCharacter*` (each is constructed as one),
so these calls no longer need a cast.

### Receiver and provider evidence

The retail D3DIMSoultreeCharacter primary vtable is `0x00551530`. Its RTTI
hierarchy identifies Character as a nonvirtual base at offset zero; GameObject
is a distinct virtual base. The canonical C++ conversion from
D3DIMSoultreeCharacter to Character emits an unchanged-pointer return. None of
these calls passes the virtual GameObject pointer.

Bike's loader constructs D3DIMSoultreeCharacter at `0x004455b0` and retains the
primary result in its rider field at `+0x5c4`. The garage builder contains three
calls to that same constructor, for its garage, rider and bike previews. Race
setup constructs the flag character there too. The preserved complete callers
establish the actual receiver addresses and argument sequences; the provisional
view names alone are not evidence of complete class equivalence. Constructor
calls and the primary hierarchy are independently decoded from the pinned
retail image in the regression.

All providers are in `src/krusty2/Motnctrl.cpp`:

- FindMotion forwards the name and integer argument to the global MotionManager.
- MotionManager::Find (`0x004a6290`, 63 strict bytes) searches its stored entries
  case-insensitively and returns the first match or null. Its second argument
  is unused.
- SetMotionByName looks up the name with argument one, then calls SetMotion.
- SetMotion (`0x004a8b40`, 27 strict bytes) clears `motionStopped`, stores the
  motion pointer, takes its first frame and clears `blendActive`.

The last two methods do not guard missing names. A null result is stored before
the frame-pointer read faults. The connection preserves that behavior; it does
not silently supply a fallback animation or reset unrelated timing fields.

### Preservation and native checks

`tests/test_scene_connections.py` passes **181 strict comparisons**
and preserves **12 complete resolved partial-function fingerprints**: seven
Bike methods and five BikeRace sample methods. These fingerprints include full
candidate lengths, matching-position counts and resolved byte hashes. They
guard unchanged partial reconstructions, not retail fidelity.

Terrain's canonical input-header dependency changes VC6 scheduling in the nonexact
`CreateRacers` sample: its 13,428-byte body now has 13,390 matching positions,
previously 13,396. At offset 538, `xor edi, edi` and `mov ebx, 1` exchange order;
all other bytes and all relocation destinations remain unchanged. Both orders
leave the same registers and flags, access no memory, and change no unwind
state. No decoded direct branch, symbol or relocated pointer enters the changed
window. The two caller regressions retain the complete updated fingerprint;
this sample remains nonexact, and no production body was changed to influence
its scheduling.

The regression compiles actual caller and provider translation units with VC6
SP3, checks canonical imports and complete provider extents, and rejects the
three retired imports. The native fixture executes **3,840 cases** covering
case-insensitive lookup, missing names, varying cache counts and unused lookup
arguments, null and non-null first-frame pointers, and all Character storage.
It verifies that unrelated bytes remain unchanged and that missing-name faults
leave exactly the writes that precede the failing frame read.

For this bounded execution test, the four unchanged function definitions are
extracted from the actual Motnctrl source into a temporary unit. Both the
production object and extracted execution object must independently match each
complete retail body and relocation. The native test uses the real extracted
MotionManager lookup and CRT string comparison, with a privately populated
cache; there are no scripted lookup/playback replacements. It does not exercise
resource loading, scene construction, frame advancement or rendered animation.

Private before/after object comparison in
`work/game-build/character-round19/object-preservation.json` preserves all
**674 non-debug sections and 3,787 relocations** across the three canonical
callers. KrustyUI's added Character header changes RTTI record order, so that
comparison associates sections and local targets by defined symbol identity;
their contents and referenced identities are unchanged. BikeRace also contains
the separately validated Terrain query rename in this composed comparison.
No instruction changes are hidden by those external-name substitutions.

Before the game linked, the isolated real build `build-pclfp8jr` compiled
**204/204 translation units** and removed exactly these three unresolved names:
**487 to 484**, with none added. Character's other pose methods, the remaining
rider render-view connections and actual animated gameplay are outside this
slice.

```powershell
$env:PYTHONPATH = '.'
$env:VC6_ROOT = (Resolve-Path work/vc6sp3-disc).Path
$env:MCM2_EXE = (Resolve-Path work/game/mcm2.exe).Path
python tests/test_scene_connections.py -v
```

## Scene motion connections

`Scene::RestartEntry` now calls the existing `Character::SetMotion(Motion*)`
and `Character::AdvanceMotion(float,int,const int*)` implementations through explicit
primary-receiver casts. The provisional Scene entry and object declarations
retain their layouts. No provider body, virtual slot or object allocation changes.

| Boundary | Retail address | Complete extent |
|---|---:|---:|
| Scene::RestartEntry | `0x004eb040` | 280 bytes |
| Character::SetMotion | `0x004a8b40` | 27 bytes |
| Character::AdvanceMotion | `0x004a6bb0` | 1,293 bytes |
| AdvanceLooping | `0x004a56d0` | 121 bytes |

All four complete source bodies match retail strictly. RestartEntry calls the
providers in `src/krusty2/Motnctrl.cpp` directly on the entry's
`CollisionCharacter`; no aliases or additional provider definitions are
introduced.

### Receiver and argument evidence

The retail animation reader at `0x004edfe0` constructs a CollisionCharacter
at call `0x004ee6de` and stores the constructor's primary result in entry `+4`
at `0x004ee704`. Entries have a `0x44` stride. Later, `FindMotion` at
`0x004eeaee` receives that primary pointer and its returned Motion pointer is
stored in the entry's motion array at `0x004eeb00`. This is decoded producer
evidence; the full 5,335-byte source animation reader remains nonexact.

CollisionCharacter's primary table `0x0055110c` has COL `0x0055af38`, offset
zero and raw type name `.?AVCollisionCharacter@@`. CollisionCharacter,
D3DIMSoultreeCharacter and Character have PMD `(0,-1,0)` in this hierarchy.
GameObject and BaseObject are virtual, PMD `(0,4,4)`; the separate GameObject
table `0x0055109c` has COL `0x0055aeb0`, offset `0x268`. The entry holds the
primary Character pointer, rather than this secondary view.

RestartEntry loads entry `+4` into EDI at `0x004eb08e`. The call at
`0x004eb0f1` passes the selected pointer from the motion array and restores
ECX from EDI. The call at `0x004eb108` uses the same receiver with binary32
time and two integer zeros. Its integer result is stored in entry `+0x18`.
SetMotion clears the stopped flag and blend flag, installs the Motion pointer
and reads its frame-list pointer at `+0xa4`. This establishes the particular
pointer and argument boundaries without equating all provisional class fields.

### Complete-object preservation

The Scene object preserves all **335 nondebug sections and 1,757
relocations** under exactly the two external-name substitutions (pinned again when
ReadStaticModels and ReadAnimations moved in from their sample).

Same-path before/after proof retains all bytes, relocation locations, kinds,
addends and resolved section/offset destinations, including all partial bodies.
The retained full-object pins normalize only complete recognized `__FILE__`
checkout prefixes and their compiler-generated string names for portability.
Local relocation labels retain the destination section and exact offset.
Private before/after evidence is `work/connections42/trial/proof.json`.

The focused regression checks **68 strict comparisons**: all 60 registered
SceneManager.cpp cases, plus independent full-TU and extracted-body checks for each of
the four bodies above. Each extracted function has identical complete bytes and
relocation records to its canonical definition before native execution. The
test also retains both direct call sites, constructor/store evidence and raw
RTTI. No partial comparison score or extent changes.

### Native validation

The native fixture runs the unchanged extracted RestartEntry, SetMotion,
AdvanceMotion and AdvanceLooping source bodies under authentic VC6. It links
the actual vector, cross-product and FastMath source dependencies. The retail
reference executes its own unchanged four bodies; its single looping-helper
CRT call is redirected, after checking the original target, to native VC6
`_ftol`. Candidate instructions and imports are not patched.

The test passes **62,215 cases**: 62,208 matrix cases and seven independently
asserted outcomes. The matrix varies eight seeded states, three entry indices,
three sequence lengths, six receiver/motion scenarios, two force values, four
requested sequence positions, six finite times and three callback modes.
Frame counts are 1, 3 and 5; pose counts are 0 through 3. It covers looping and
nonlooping motion, time clamping, stopped/forced restart, procedural entries,
missing animation tables, null primary receivers and null motion pointers.
Selected x87 rounding/precision combinations run with FP exceptions masked.

Only virtual pose application and procedural Tick are scripted. At every
callback the fixture observes the full prepared Scene, primary receiver,
procedural object, entries, Motion records, frame lists, poses and guard bytes.
Callbacks either observe, mutate a bounded field or raise a labeled exception.
Final state, return, callback order/payload, access-fault kind/address and FP
status/control are compared. Independent outcomes check motion installation,
frame result, stopped-state behavior, the procedural path and null-motion
partial writes before the actual fault.

These are prepared raw objects, not constructed Scene assets or a running
animation session. SetMotion clears blending, so this fixture does not exercise
the blend branch or prove its vector calculations. It does not establish
unmasked FP traps, transient x87 register-stack context, arbitrary invalid
indices or all malformed asset behavior. It does not execute the complete
animation reader or replace the remaining scene/runtime dependencies.

Before the game linked, the isolated real build `work/game-build/build-eoo9_oaw`
compiled all 240 translation units and removed exactly the two obsolete names,
**280 to 278**, with no added unresolved symbols.

```powershell
$env:PYTHONPATH='.;tests'
$env:VC6_ROOT=(Resolve-Path work/vc6sp3-disc).Path
$env:MCM2_EXE=(Resolve-Path work/game/mcm2.exe).Path
python -m unittest test_scene_connections -v
```
