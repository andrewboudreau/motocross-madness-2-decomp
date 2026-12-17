# SteeringControl.cpp: the steering axis from scene points

`SteeringControl::SetAxisFromPoints` is a `Bike::LoadBike` dependency. It is
strict exact (234/234) in the canonical `src/krusty2/SteeringControl.cpp`,
between SetAxisFromDirection and SetAngle. It obtains both nodes' world positions,
normalizes their difference and, for a nonnull frame, transforms and stores the
axis. A null frame returns zero **after** both position/cache operations and the
normalization arithmetic.

## Retail identity and complete extent

The complete body is `0x00504d30..0x00504e19`, 234 bytes. Both returns pop twelve
bytes (`0x504e0e` and `0x504e17`); six padding NOPs follow before the next body at
`0x504e20`. All branches stay within the decoded extent. Its only calls are
`GetPositionIn` at `0x504d41` and `0x504d51`, targeting `0x4fc9a0`, and
`WorldToLocalDirection` at `0x504ded`, targeting `0x4fd710`. It uses inline x87
`FSQRT`, with no `_finite` guard, CRT square-root call, virtual call or EH handler.

The full 6,745-byte `Bike::LoadBike` caller contains the call at `0x408b6b`.
The receiver comes from `Bike+0x47c`; its three arguments come from the front-wheel
scene node (`Bike+0x5f0`, then `+0x1bc`), handlebars node (`Bike+0x60c`, then
`+0x40`) and frame (`Bike+0x42c`). The following angle operation consumes the axis.
The regression preserves the caller's complete existing partial body and all
219 relocation destinations; it does not relabel that caller exact.

`SteeringControl` has no RTTI/vptr. Its existing layout is 24 bytes: node at zero,
angle at four, maximum angle at eight and the three-float axis at twelve. The
strict constructor's literal `D:\aardvark\VC\krusty2\SteeringControl.cpp` at
`0x5745ac` supports source ownership of the canonical unit. Names retain
their reconstruction status. Raw primary `SoultreeObject` COL/type evidence and
layout are checked separately; no adjustment to its secondary GameObject view
is introduced.

## Source, helper and object evidence

Authentic VC6 SP3 `vc6_o2_mt`, without additional flags, emits all 234 bytes
exactly. The source builds the difference per component and reads y and z through
copies taken after the inverse length; retail keeps d.x on the x87 stack across
the scale (`fld st(0); fmul st(3)`) and reloads y and z from their frame slots.
The former sample form (`Vec3 d = fromPos - toPos` read directly) gave 145/234
with a 230-byte body; copies before the length give 137, only y 145, only z 226,
all three components 145, `d = fromPos - toPos` with the copies 145, and a
direct-initialised `dir` 109. It is not a declaration-count effect
([VC6_OPERAND_ORDER.md](VC6_OPERAND_ORDER.md#2-scheduling-tie-break-and-the-declaration-count)):
the copies left unread, or one to six dead `int` locals in their place or at the
top, give 137, as the member-wise `d` alone does, and an extra dead local
after the copies keeps the exact match. SteeringControl.cpp tags the
function `//! codegen`.

The source and reference each execute their own real scene/cache math:

| Helper | Retail extent | Evidence |
| --- | ---: | --- |
| `GetPositionIn` at `0x4fc9a0` | 134 | Complete strict canonical and extracted validation bodies |
| `UpdateWorldMatrix` at `0x4fb4f0` | 858 | Complete strict canonical and extracted validation bodies |
| `WorldToLocalPoint` at `0x4fd7f0` | 285 | Complete strict canonical and extracted validation bodies |
| `WorldToLocalDirection` at `0x4fd710` | 209 | Complete strict canonical and extracted validation bodies |

The four definitions and their original inline math helpers are copied
verbatim into a temporary validation-only TU and independently compared against
both the complete canonical object and retail before linking. There are **no reference call patches, mocked math, CRT substitutions or
scripted callbacks** in this fixture. The reference runs its complete retail
helpers. Production never maps or dispatches to retail code.

The regression pins the complete canonical object (32 nondebug sections, 90
relocations), normalizing only the known canonical `__FILE__` checkout prefix for
portability, and requires the actual `tools.build_game.compile_source` command to
produce the same object. Against the former sample aggregate (canonical unit plus
the included candidate) the promotion changes only the SetAxisFromPoints section
(230 -> 234 bytes, its WorldToLocalDirection relocation 186 -> 190); every other
section, relocation and payload is unchanged. The fixture links the canonical body
extracted into a validation-only TU, whose bytes and relocations equal the
canonical object's and whose only external dependencies are the two scene methods
and VC6's `__fltused`. The checks cover all 22 strict steering functions and
initializers plus the four dual-checked scene helpers.

## Native validation

`tests/test_steering_axis_from_points.py` and
`tests/fixtures/steering_axis_from_points_compare.cpp` pass **30 strict checks and
100,852 native scenarios**. The private reference is pinned to SHA-256
`31fde4cc686a5ee89ef9095b90235325b195596867ecacefe511263e1509b874`.
The separately compiled source body executes at ordinary source addresses;
only the validation executable reserves space for the reference image.

The matrix contains:

- 98,304 combinations: 16 deterministic seeds, eight translation/matrix
  families, four acyclic parent arrangements, four frame selections, four cache
  masks, four rounding modes and three precision modes.
- 1,152 prepared receiver/output aliases into local matrix, cached world matrix
  or frame cache fields; 640 null/invalid/equal-node combinations.
- 172 progressive guard-page cases for source node, frame and axis output.
- 576 cases unmasking each of six FP exception classes individually, across eight
  families and all twelve rounding/precision combinations.
- Eight independent result/cache/fault oracles: positive X, negative Z, rotated
  positive Y, null-frame unchanged axis, null receiver with unused output, and
  output faults after zero, one or two successfully stored floats.

Finite inputs include ordinary signed values, exact and near-unit differences,
equal positions, subnormals, large values causing intermediate overflow and
varied raw finite float bit patterns. Zero normalization and finite overflow may
produce nonfinite intermediate/results; their actual bits are compared. Frames
include identity, rotation and nonorthogonal matrices. Parents are shallow and
acyclic; both stale and already-valid world caches execute real helper behavior.

Each run compares every byte of all four prepared nodes, steering storage and
surrounding guards, the full readable guard page, return result, exception code,
access kind/address, x87 control/status and the low six fault status flags plus
fault control word. Success oracles independently require no exception. Partial
output oracles require the expected write AV/address and exact written prefix.
No floating tolerance is used.

This is bounded prepared-storage evidence. It does not establish arbitrary C++
object lifetime/alias validity, cyclic hierarchy behavior, all NaN payloads or
all FP exception-mask combinations. Exception context comparison excludes x87
TOP/condition bits, register-stack payloads, fault instruction address and
resumption equivalence. Each exception is caught and the FP environment reset;
no in-place continuation is attempted. There is no real game startup, racing or
input-device integration claim.

## Functional build review

The canonical SteeringControl unit, already part of the game build, now provides
the operation; the reviewed nonexact sample candidate and its game-build entry are
gone. A successful native slice does not establish a playable game.

Reproduce on Windows with authentic VC6 SP3 and the private retail executable:

```powershell
$env:VC6_ROOT=(Resolve-Path work/vc6sp3-disc).Path
$env:MCM2_EXE=(Resolve-Path work/game/mcm2.exe).Path
python -m unittest discover -s tests -p test_steering_axis_from_points.py -v
```

## The rest of SteeringControl.cpp

The unit ends with two sets of the four vector initializers
([ORIGINAL_UNITS.md](ORIGINAL_UNITS.md#physics-unit-evidence)). Math3D.h gives
the first. The second, which nothing in the unit reads, is taken to come from
another header with the same four constants (tier 3); the file declares them
itself as `kSecondVec3Zero` .. `kSecondVec3ZAxis`.
[INITIALIZERS.md](INITIALIZERS.md#audit-table) leaves open that the second set
opens SurfaceMap.cpp instead.

### Abs

SetAngle and AddAngle take their absolute values with a compare against zero
and an `fchs`, which `v < 0 ? -v : v` gives; `fabs` would emit `fabs`.
SteeringControl.cpp tags it `//! codegen`.
