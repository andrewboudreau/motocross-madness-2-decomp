# MorphBastardModifier.cpp

`src/krusty2/MorphBastardModifier.h` / `MorphBastardModifier.cpp`.
Names are provisional.

## Unit

Evidence:
- **`__FILE__`:** the literal at `0x0056df3c`, xrefs
  `0x004a3215..0x004a5447`.
- **RTTI:** `MorphBastardModifier : D3DIMSoultreeModifier : GraphicsTest :
  GameObject`, vtable `0x00555230`. It overrides slot 0, slot 14
  ([Render3D](#render3d)) and the pure slot 27.
- **Caller:** KrustyBike.cpp `0x004910de` allocates 0x58 bytes, constructs
  it, and loads "RiderMorph.mbf" through `0x004a33b0`.

Extent: `0x004a3150..0x004a562b`.
- `0x004a3120` before it is a memcpy helper used only by DebugRealloc, so
  it belongs to the allocator's unit.
- The unit ends with its four kVec3 `$E` pairs, `0x004a54f0..0x004a562b`,
  which build `0x006850f0`, `0x00685100`, `0x00685110` and `0x006850e0`.
- Motnctrl.cpp starts at `0x004a5630`.

Exact: 16 calibration cases. These are the constructor, the destructor and
its deleting wrapper, the qsort comparator `0x004a3bb0`, the vector angle
`0x004a3be0`, the per-object channel update `0x004a4bb0`, slot 27
`ModifyMesh` `0x004a4c60`, the mesh copy `0x004a5290` and the eight `$E`.
Source forms needed:
- The dot product in `0x004a3be0` is written `a.z*b.z + a.x*b.x + a.y*b.y`.
- MorphBastardObject has an empty constructor, which gives retail's
  inlined `new[]` countdown (`0x004a34d5`, in LoadParameterFile).
- The mesh's +0x20/+0x24 pair is one 8-byte struct.

The two near misses, LoadParameterFile and ControllerAngles, sit in the unit
in retail order, tagged `//! nonmatching`. They moved in from a sample and
two bring-up copies; KrustyBike.cpp calls the loader directly.

## Header

`MorphBastardNode` is an alias of the existing `SoultreeObject` declaration.
The matrix calls in `UpdateChannels` use the complete node pointer at offset
zero: `GetLocalMatrix` (`0x004fca60`) and `GetMatrixIn` (`0x004fca80`) now
resolve to their existing `soultree.cpp` implementations. This is tier 2
call-site evidence; it does not reconcile every separate Soultree declaration
or establish the original header structure. The 166-byte caller remains strict
exact. The parameter loader uses the same alias.

D3DIMSoultreeModifier.h gives slot 27 its signature `(object, mesh, out)`,
taken from the call site `0x00440ded`.

## Functions

### Render3D

An override that only calls GameObject's version. Retail's slot 14 holds
`0x004de400`, a 5-byte `jmp` to GameObject's `0x00469360`, which the base
classes D3DIMSoultreeModifier and GraphicsTest keep in that slot. That the
source had the override is strong inference from that vtable word. The
identical overrides of BaseQuarryEvent, Wrecker, ProjectedShadow and
TextureMapManager share the address. Identical-code folding kept one copy,
in QuarryStuntEvent.cpp's code, so the override's place in this file is not
known. The source defines it after the destructor.

### LoadParameterFile

`0x004a33b0`, 2046 bytes: 1950 of 2046 in place, 629 of 637 instructions
aligned (re-measured 2026-12-07). An existing channel records the target
index `j`; the stack homes of the loop scalars and the operand order of the
channel inverse's products differ.

The channel's inverse is a second copy of the rigid inverse,
`MorphBastardInvertRigidInPlace`: retail's two expansions in the loader
order their products differently, which suggests two source forms, and this
one gives retail's term order for the channel. Its y term is
(m31*m11 + m32*m21) + m30*m01, as at `0x004a3846..0x004a3859`; summing the
x product into the first pair instead rounds differently at 24-bit
precision (emu case `morph_load_parameter_file`).

Forms tried. The notes the near-miss sample carried before the body moved
into the unit (scores are per the sample at the time):

```text
MorphBastardModifier::LoadParameterFile (0x004a33b0, 2046 bytes): the
parameter-file loader, 1950 of 2046 positions. Calls, strings, lines,
field offsets and the frame size (0x350) match retail; the object's rigid
inverse is MorphBastardInvertRigid (an inline building a Vector3; the
plain-locals form leaves the frame 0x18 bytes short). An existing channel
records the target index j (retail reads it from j's slot), and its test
is `channel->controller == controller && channelAxis == channel->axis`
(retail's strength-reduced channel offset in ebx and its `cmp eax, ecx`).
The new channel's inverse goes through MorphBastardInvertRigidInPlace,
which gives retail's term order; the products' operand order inside
t.x/t.y/t.z still differs (six term orders per sum, all 216 combinations,
tried).
Remaining: the stack homes of the spilled scalars (retail, offsets from
esp after the prologue: controller +0, j +4 (shared with the second k),
targetValue +8, axis +0xc, isNew +0x10, k +0x14, i +0x18, targetCount
+0x20 (shared with `this` and the two `new` results before the loop),
channelAxis +0x24, found +0x30, probe +0x34; the two inverse temporaries
+0x38/+0x44 in the other order). The candidate gives the second k and
targetCount slots of their own (+0x18, +0x34). `probe` declared in the axis loop beside
`found` gives 1942 (function scope 1938). Declaration scopes of targetCount, found and i,
constant channel axes, the isNew/controller test order and the
targetValue initialisation do not move them; tools/frame_layout.py finds
no use-count adjustment for the swapped pairs (j/controller, k/isNew,
i/k). In the channel inverse retail loads the rotation element first in
8 of 9 products (m[3][0] * m[0][2] is the exception); the translation
read into locals before or after the swaps, a Vector3* translation
pointer and a Vector3 position copy are worse (1068-1343).
Later (strict 1938 unchanged): function-scope j, controller, isNew, t, r
and target are inert, a function-scope channel or targetValue gives
1346-1362 and one function-scope k for both channel loops 1341;
frame_layout puts all three swapped pairs (j/controller, k/isNew,
i/second k) at adjacent ranks with no count adjustment. The channel
translation summed before the swaps from the untransposed elements, or
through a `const Vector3&` to row 3, is worse (masked 935-1148 of 1738,
base 1634); writing every product's operands the other way round
changes nothing.
2026-11: `targetValue` is a function-scope local assigned 0 before the
target loop (1942 -> 1950; the same at object-loop scope). As a local of
the channel loop with an initialiser it was 1942, declared in the target
loop 1351, ahead of the channel pointer 1273. (The function-scope figure
above was measured on an older base.) The scopes of the other two
address-taken scalars: targetCount at function or object-loop scope is
the same code, probe/found/channelAxis in the axis or target loop the
same, at object-loop or function scope 4 worse. On the new base the
scopes of k (shared by both channel loops: 1342), j, isNew, i and
controller (108 combinations) change nothing. Left: the remaining home
offsets, the store scheduling at the end of the object's inverse
(retail stores m[3][1] before the last faddp and takes &targetCount
after the m[3][2] store), and the m[3][0] products of the channel
inverse.

Leaf-age copies in the channel inverse: m[0][0] and/or m[0][1]
copied into float locals before the Vector3 (retail loads them before
m[3][0] in the x and y sums) cost a 5-byte spill each and move the frame
(masked 1146-1175 of 1743, base 1638 of 1738); m[3][0] in a local 910-930.

Seventh pass (retail shares targetCount's 0x30 slot with the `new`
temporaries): targetCount declared in the object loop, at its top or
just before GetInt all stay 1950; all 48 orders and directions of the three
channel-inverse swaps are 1950 or lower (next best 1946).
```

Compiled behind 0..63 prepended typedefs, the loader has the same code at
every count, so its differences do not depend on the number of file-scope
declarations before it ([OPERAND_ORDER.md](compiler/OPERAND_ORDER.md)
section 2). That scan covers prepended typedefs only. Local declarations
are another lever: two extra ones move four of
[ControllerAngles](#controllerangles)' product sums.

2026-12-20: shift-normalised 0.844 against the census 0.893 (32 of 38
jumps on target). The m[3][0] operand order is the indirect-word order VC6
fixes; no new form. Stays.

### ControllerAngles

`0x004a3c80..0x004a4ba5`, 3878 bytes (not 2340), `ret 0x44`: 3137 of 3878
in place, 879 of 896 instructions aligned (re-measured 2026-12-07), with
retail's size, frame (0x1fc) and call sequence. Scheduling and sum-order
differences remain (the 2026-12 pass and the 2026-12-07 round below).

The helpers are split as retail splits them. The x block writes its rows,
cross products and axis-angle matrix out inline (MbRow, MbCross, and the
axis-angle body written in the function); the y and z blocks call the
out-of-line row getter `0x004a2350`, cross product `0x00515600`, dot product
`0x0040ae30`, axis-angle matrix `0x0042de90` and matrix product
`0x00436500`, through declarations with retail's pointer signatures that
`config/game_build.json`'s link aliases bind. The z block's (0, 0, 1)
fallback calls the out-of-line Vector3 constructor `0x00404e60`, through the
declared-only `Vector3Call` (Vector3Call.h). The controller product is MbMultiply,
MatrixMultiply `0x0042a1a0`'s text with both operands by value: inlined,
VC6 copies only the operand that aliases the output (retail's `rep movsd`
at `0x004a3d1a`), and the sums keep its row-by-row term order.

In the x block the products share t*y and t*z, computed once
(`0x004a4395`, `0x004a43c0`), where AxisAngleMatrix multiplies `t * x * y`.
The sign test sums the cross product's dot with the controller's x row as
(cy*ty + cx*tx) + cz*tz (`0x004a4573..0x004a4596`); the flat sum compiled
to (cz*tz + cx*tx) + cy*ty, so the sign could differ at 24-bit precision.
The z block's dot product of the two x rows is in retail too; its result is
unused.

Forms tried. The notes the near-miss sample carried before the body moved
into the unit (scores are per the sample at the time; the unit's copy adds
the bring-up's two rounding fixes to the sample's per-block sets, 570/3878):

```text
MorphBastardModifier::ControllerAngles (0x004a3c80..0x004a4ba5,
3878 bytes, ret 0x44): the controller angles. Controller matrix times
the rest inverse (inline, through a copy), then per axis: rotate the
identity's axis onto the controller's (cross product, 0x004a3be0 angle,
normalise or fall back to the unit axis, axis-angle matrix, 0x00436500)
and measure the angle between the next rows in degrees (57.2957764),
signed by the cross product. Stores -x, -z, -y at +0x60/+0x64/+0x68.
The first axis inlines identity, rows, cross product and the axis-angle
matrix; the later ones call 0x004a2350, 0x00515600, 0x0042de90,
0x0040ae30 and the Vector3 constructor 0x00404e60 (likely VC6's inline
budget). Normalised ratio 0.93 over the first half; 872 of 896
instructions, retail frame 0x1fc (ours 0x1b4); the source here uses the
inline Vector3 constructor where retail calls 0x00404e60, and VC6's
term order differs in the products. Retail's only 0x00404e60 call is
the (0, 0, 1) fallback of the z axis block (push 1.0, 0, 0 and call at
0x004a49a8). It stays inline here: VC6 expands Vector3's constructor at
that site, 0x00404e60 is the out-of-line copy of Math3D.h's Vec3
constructor, and Math3D.h cannot be included next to MatrixUtil.h (both
define Matrix4), so the call would need a declared-only stand-in type.
Retail's in/out-of-line split is a budget split of one helper set: the
three axis blocks are the same code (row getter 0x004a2350, cross
product 0x00515600, the normalisation calling the dot product 0x0040ae30,
axis-angle 0x0042de90, the Vector3 constructor), expanded in the first
block and called from the second on. Rewritten that way, with the
helpers as header-style inlines bound to those copies and the product as
MatrixMultiply's text with both operands by value (inlined, VC6 copies
only the operand aliasing the output, retail's rep movsd), VC6 expands
less than retail when the product is a helper (the first axis-angle
matrix, cross product and rows are called; masked ratio 0.67-0.69) and
everything when the product is written in the body (0.63). Retail's
caller lies between the two, so the hand split below (0.885) is kept.
The linked bring-up (src/bringup/Group3_MorphBastard.cpp) keeps the hand
split but declares the called helpers out of line (no inline bodies) and
binds them with link_aliases, the z fallback through a declared-only
Vector3Call stand-in for 0x00404e60: retail's exact callee multiset,
linked masked 0.932 -> 0.942 (strict 0.333 -> 0.357). Tried there and
no better: the x block's rotation stores in AxisAngleMatrix's order
(0.942), an inline axis-angle helper for the x block (0.936, either
sqrt sum order), `t*y*x` product spellings (0.942). Left: channel in
ebx, frame 0x1b4 vs 0x1fc, retail's t*y/t*z CSE in the x block.
Big-gap pass (strict 230 -> 564 of 3878, frame 0x1b4 ->
0x1f0 of retail's 0x1fc, `channel` now in ebx like retail). First
divergence was the frame size at offset 2 and the register holding
`channel` at offset 7, one cause: retail has one from/to/cross/axis set
per axis block (tools/frame_layout.py voted two or three retail homes
for each of them; offsets below esp+0x1fc: x block from 0x3c, to 0xe0,
axis 0x14; y block from 0x10c, to 0xf4, cross 0x124, axis 0x30; z
block from 0x118, to 0x100, cross 0x130, axis 0x24; two scalars at
0xec/0xf0). One set reused by all three blocks packs the frame and
takes ebx for something else. Partial splits: y and z sharing a set
521, x and y sharing 275, from/to only 440, from/to/axis 548, cross
only 240, axis only 354, no axis 483.
Left: 0xc of frame. Retail keeps the x block's `to` (controller row 0)
as a copy at 0xe0, loaded with from through ecx/edx/eax, and pushes
AngleBetween's operands from the copies; VC6 propagates our read-only
copy away and pushes from the controller row. Tried on the split base
and flat (564-573, frame 0x1f0): AngleBetween through a reference or
pointer inline, pointer-taking inline dot/cross helpers, a `toPtr`
local, `to = to`, memcpy rows, an inline row getter returning the
cast row, the cross product written on the matrix elements. An inline
row getter building Vector3(m[r][0], m[r][1], m[r][2]) aligns more
instructions (806 of 896 against 770) but copies through x87 where
retail uses integer moves and drops strict to 497; the angle taken
before the cross product 338.
Pass 2026-12 (strict 570 -> 3137, frame 0x1fc, same 3878
bytes and callee sequence as retail):
- from/to built member-wise (600): the row copies stay materialised.
- The product as an inline MbMultiply(&controller, inverse, controller)
  with MatrixMultiply 0x0042a1a0's by-value text (624): VC6 copies only
  the aliasing operand (retail's rep movsd at 0x004a3d1a); rows 0-2 and
  (3,0)/(3,3) take retail's term order without hand grouping.
- Inline MbRow/MbCross helpers (member-wise row getter and the
  CrossProductCall compound form) for the x block's rows and crosses:
  the frame reaches 0x1fc. An inline axis-angle helper on top exhausts
  VC6's inline budget (MbRow goes out of line), so that body stays
  written in the function.
- The axis-angle body in AxisAngleMatrix's order (zeros first, `_44`
  last, 643), separate angle locals per block (1429), the identity
  diagonal set 3,2,1,0 (1433), and `x * (t * y)` / `z * (t * z)`
  products sharing t*y and t*z as retail computes them (3087; changes
  rounding toward retail's).
- Cross and angle of the y rows written on MbRow calls directly
  (3137), as the y and z blocks do with GetMatrixRow.
Left, all scheduling or tie-breaks: term order of the (1,0), (1,1),
(3,1), (3,2) product sums; the first cross copy into `axis`
(0x543-0x575) and the second cross's fmul/fsubp placement
(0x8a2-0x8da); retail stores t*y/t*z with fstp and reloads them
(`fld x; fmul ty`, 0x715/0x740) where VC6 keeps them with fst; `add
esp, 0x20` after the y block's fcomp. Not better (scores against a
3190 base): named ty/tz locals (frame change), a shared angle, aggregate
row copies, the flat or constructor cross forms (1873-1918), in-place
normalisation of axis (602), cos/sin before the length (572), the
product on m[][] (3145), swapped or D3D-order product text (same). Two extra declarations anywhere
before the product (a named radians-to-degrees constant plus a node
pointer, or two dummy ints) give 3173-3190: a declaration-count
tie-break, not adopted. Prepended typedefs (0..62) change nothing.
2026-12-07 (none kept; strict / instruction diffs, start 3137 /
17): named `ty = t * y` and `tz = t * z` for the x block's products (the
BikeRace::Create spill lever) at function scope or in a block around the
rotation elements give 555 / 30 (the frame changes), declared at their first
use 1535 / 18 with one byte more. Retail's fstp-and-reload is of VC6's own
CSE temporaries (t*y in the angle's slot 0x1c, as in the candidate, which
keeps it with fst). Uniform groupings of all sixteen MbMultiply sums lose
the twelve entries that match: `(a + b) + (c + d)` 2599 / 58, `a + (b + (c
+ d))` 2803 / 40, `a + (b + c + d)` 2963 / 38, `d + (c + (b + a))` 2543 / 40.
A per-entry grouping of only the four sums that differ was not tried as a
fix: the flat text compiles retail's order in the other twelve entries and
in MatrixMultiply `0x0042a1a0`, and two extra declarations move these four,
so their order is a tie-break, and four hand-grouped entries of one matrix
product are not a plausible source. The two cross-copy schedules and the
`add esp` placement are integer set-up interleaved into x87 runs.
```

Compiled behind 0..63 prepended typedefs, ControllerAngles has the same
code at every count ([OPERAND_ORDER.md](compiler/OPERAND_ORDER.md)
section 2). Two extra declarations in the function do move four of its
product sums (above); only prepended typedefs were scanned at file scope.

2026-12-20: shift-normalised 0.934 against the census 0.948 (21 of 21
jumps on target), so the gap is in-block x87 form (`fstp` and memory
operands against `fst` and stack copies). No new form; stays.

### ModifyMesh

Slot 27 `0x004a4c60` (1571 bytes, `ret 0xc`) is strict exact since
2026-12-07 (was 185 of 1571, every instruction aligned but 178 differing in
registers and slots). The earlier diagnosis (object and channel loop
registers) described the symptom; the cause was statement order in the two
delta loops, which retail's bytes fix (tier 1, decoded instruction order;
the source forms are inferred from it):
- Both delta loops load `vertexIndices[d]` before the `lastWeights[d]`
  store (`0x004a4f55` before `0x004a4f58`; `0x004a509c` before
  `0x004a50cd`). VC6 never hoists a load above an earlier store through a
  pointer, so the index is computed first in the source.
- The upper loop also forms the delta (`fmul` of `deltas[d]`) before that
  store, so its `lastWeights[d] = upper` follows the delta; the weight loop
  stores right after the index.
- Retail's `lo == -1` test (`0x004a4f07`) jumps to the join before the
  `upper != 0` test, not to the loop latch: the weight block is nested in
  `if (lo != -1) { if (hi == -1) upper = 0.0f; if (weight != 0.0f) ... }`
  and the upper block follows it. With `lo == -1` `upper` is still 0, so
  this is the same behaviour as a `continue`.
- One counter `j` serves the channel and vertex loops: retail keeps both in
  one slot (`[esp+0x14]`); separate counters give the channel counter its
  own slot (1536 of 1571 with everything else in place).
The statement order alone gives 1569 (one jump target left), and the shared
counter on its own changes nothing. Emu case `morph_modify_mesh`: 0 of 800
differ at fpcw 0x27f and 0x7f, every probe reached.

`group` is not initialised: when the mesh has no group for the object's node
it stays unset, and retail then reads whatever its stack slot holds.
`OnChannelsUpdated` is the shared empty `ret 4` stub `0x00464e80`, called
with the object index at `0x004a4ce9`; a link alias binds it to the defined
copy of that stub.

### CopyMesh

`0x004a5290`, exact. The texture coordinates are copied as vertexCount
floats (`0x004a53fb`), the first half of them.

## Reproduce

```bash
PYTHONPATH=. python tools/match_one.py src/krusty2/MorphBastardModifier.cpp 0x4a33b0 2046 LoadParameterFile -q
PYTHONPATH=. python tools/match_one.py src/krusty2/MorphBastardModifier.cpp 0x4a3c80 3878 ControllerAngles -q
```

## Function names

Names given from each function's behaviour (string literals, D3D/DirectDraw
method slots and arguments, callers); the address-derived names they
replace are in Git history. Tier 3 unless the entry says otherwise.

- `0x004a3bb0` `CompareTargets`
- `0x004a3be0` `AngleBetween`
- `0x004a4bb0` `UpdateChannels`
- `0x004a5290` `CopyMesh`
