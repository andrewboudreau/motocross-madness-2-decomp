# Mechanics.cpp: shared physics math providers

The four reconstruction units in this table supply seven complete function
bodies. The explicit-output vector provider is described separately below.
These paths are organizational names, not recovered retail filenames.
Types and semantic names remain inferred from arithmetic and decoded callers.
The target addresses, extents and relocation-resolved instruction bytes are
confirmed against the verified demo executable.

| Canonical source | Function | Retail VA | Bytes |
|---|---|---:|---:|
| `src/krusty2/OrientationAngles.cpp` | `OrientationAnglesFromVectors` | `0x004b5a60` | 657 |
| `src/krusty2/Physics.cpp` | `AddAccelerationWithoutReversal` | `0x004cb6e0` | 1058 |
| `src/krusty2/CrossProduct.cpp` | `CrossProductCall` | `0x00515600` | 91 |
| `src/krusty2/Mechanics.cpp` | `MatrixZero` | `0x004a13e0` | 41 |
| `src/krusty2/Mechanics.cpp` | `IntegrateAdamsBashforth2` | `0x004a1d10` | 71 |
| `src/krusty2/Mechanics.cpp` | `QuatDerivative` | `0x004a1f90` | 169 |
| `src/krusty2/Mechanics.cpp` | `Vec3Normalize` | `0x005087b0` | 150 |

Existing callers already use four of these exact C++ signatures. KrustyBike
imports the by-value vector angle extractor and the pointer-based axis update;
Vehicle imports the cross product and normalization functions with hidden
`Vec3` return storage. No caller aliases or function signatures were changed.
When this slice landed, the three other functions had no compiled caller using
these exact names, so it supplied four then-unresolved names rather than
claiming seven new connections. `Vec3Normalize` calls the existing
`FastInvSqrt` provider; the remaining external dependencies are VC6 runtime
`__CIacos` and `__fltused`, and `g_QuatIdentity` (Mechanics.cpp), which
Mechanics.cpp's QuatNormalize reads.

The source preserves the angle extractor's three null-pointer checks, its
degenerate-vector branches and near-vertical correction; the other four output
pointers are not checked. The axis helper preserves each axis's operand order,
mask handling and zero/sign cases. Normalization returns an exactly unit vector
unchanged and otherwise uses the original reciprocal-square-root routine.
These are complete bodies, not replacements with simplified edge behavior.

## Initializer and ownership boundary

Physics.cpp includes the existing `Math3D.h`, which emits four local `Vec3`
constants and four `.CRT$XCU` entries per unit. CrossProduct.cpp and
OrientationAngles.cpp include only `Vec3.h`: retail's table and `.bss` have no
set where their objects sort ([UNITS](UNITS.md#count-against-retail)). Mechanics.cpp, which
also holds the quaternion helpers, defines its own four `Vector3`s instead,
as retail's object has one set ([QUATUTIL.md](QUATUTIL.md)). The constants and
initializer functions have COFF static storage class, so different units do
not define competing external symbols.

Physics.cpp's eight initializer thunks/bodies also match retail exactly at
`0x004cbb10..0x004cbc10`, with bindings for vector storage at
`0x00689970..0x006899a0`. Their grouping with the axis function is a strong
inference from the adjacent initializer set and surrounding units; no literal
source name or RTTI confirms original ownership. Mechanics.cpp's set is
retail's `0x004a2210..0x004a234f`.
Mechanics.cpp also holds MatrixZero and Vec3Normalize, identical-code folds
whose retail copies lie in other ranges. Seven exact function bodies and
the eight exact Physics.cpp initializer functions do not establish whole-unit
retail identity or original initializer ordering in a linked executable.

The existing physics manifests now route all fifteen checks to canonical
source. `tests/test_physics_math_providers.py` compiles the real providers and
two actual caller units with VC6 SP3, verifies the fifteen independent function
extents with every relocation resolved, checks the four supplied caller names,
checks the reciprocal-square-root dependency, and verifies local initializer
scope. No executable code is imported from retail into the production build.

```powershell
$env:VC6_ROOT = (Resolve-Path work/vc6sp3-disc).Path
$env:MCM2_EXE = (Resolve-Path work/game/mcm2.exe).Path
python -m unittest discover -s tests -p test_physics_math_providers.py -v
```

The complete physics matrix and real source compile/link remain separate
integration gates. Other unresolved vector and quaternion aliases are outside
this promotion.

## Explicit-output vector calls

`src/krusty2/VectorCalls.cpp` additionally supplies the existing
`Vec3AddCall`, `Vec3SubtractCall`, `Vec3ScaleCall` and `Vec3DotCall` signatures.
Their complete 69/69/69/29-byte bodies match retail without caller changes.
This unit includes only `Vec3.h`, so it introduces no per-unit vector constants
or dynamic initializers. [Vector call evidence](VECTORCALLS.md) records the
explicit-output ABI, overlap behavior, dot-product grouping, source-ownership
limits and the 31,873-case native comparison.

## Math3D.h

The header the physics and the scene share. Its name, the type names and its
original ownership are ours (tier 3). Mechanics.cpp
([QUATUTIL.md](QUATUTIL.md)), MatrixUtil.cpp ([MATRIX_UTIL.md](MATRIX_UTIL.md)),
BoundingBoxTree.cpp (MatrixMultiply), VectorCalls.cpp, CrossProduct.cpp,
OrientationAngles.cpp and Physics.cpp define what it declares.

### Types

- `Vec3` is three consecutive floats, 12 bytes (tier 1): every helper reads
  and writes x, y and z at +0, +4 and +8, and a 12-byte result always comes
  back through a hidden result pointer (VC6 returns only 1-, 2-, 4- and
  8-byte structs in registers).
- `Matrix4` is a 4x4 float matrix, row-major. Its size and element offsets
  are tier 1: copies are a `rep movsd` of 16 dwords, and SoultreeObject's
  constructor sets elements 0, 5, 10 and 15 to 1.0f and the rest to 0. The
  row-vector convention (v' = v * M, the translation in elements 12 to 14)
  is tier 2: UpdateWorldMatrix (`0x004fb4f0`) computes world = local *
  parent, and SetPosition writes elements 12 to 14 of the local matrix.
- The layouts are D3DVECTOR's and D3DMATRIX's, and the inline operators
  mirror d3dvec.inl (D3D_OVERLOADS). Whether the game used the SDK types is
  tier 3; these helpers compile the same either way. Matrix4's empty
  constructor matters to the code ([MATRIX_UTIL.md](MATRIX_UTIL.md#types)).

### CrossProduct

The components are d3dvec.inl's CrossProduct, and PhysicsRigidBody slot 36
(`0x004cc230`) computes the same r.y*F.z - r.z*F.y, r.z*F.x - r.x*F.z and
r.x*F.y - r.y*F.x (tier 2). Both products are bracketed, and Math3D.h tags
the helper `//! codegen`. Around the first product the parentheses make VC6
issue each `fsubp` between the load and the store of the previous
component's copy, as retail does at every such copy (82 sites); without them
it issues the store first. Around the second they place an integer
instruction of PhysicsRigidBody slot 11 (`0x004cc630`, the `lea` of an
argument address) before the torque term's `fsubr`, as retail does
([OPERAND_ORDER.md](compiler/OPERAND_ORDER.md#3-redundant-parentheses-around-a-product)).

### RotateVector

v * M with the upper 3x3 only, inlined in the PhysicsRigidBody step for I*w
and invInertia*tau. `v` is taken by value because retail copies the source
vector to a stack local before the multiply (tier 2 shape; the name is tier
3), and Math3D.h tags it `//! codegen`.

### The vector constants

`kVec3Zero`, `kVec3XAxis`, `kVec3YAxis` and `kVec3ZAxis`. 73 retail units
(`0x00403c20` to `0x00533000`) have the same four VC6 dynamic initializers,
which build (0,0,0), (1,0,0), (0,1,0) and (0,0,1) in a stack temporary and
copy each into a 12-byte `.bss` global of the unit (tier 2). That is a
namespace-scope `static const Vec3 name = Vec3(a, b, c);` in a widely
included header: the user-declared constructor forces dynamic
initialization, and copy-initialization gives the stack-temporary copy,
where direct initialization (`name(a, b, c)`) stores the floats straight
into the global. This was checked against ProjectedShadow.cpp's exact `$E`
targets ([PROJECTEDSHADOW.md](PROJECTEDSHADOW.md#the-vector-constants)) and
the constraint unit's `0x0043c8f0`. PhysicsBody reads its unit's zero
(`0x006899c0`) and PhysicsRigidBody its own (`0x00689a00`). The names are
tier 3. Math3D.h tags the four `//! codegen`;
[UNITS.md](UNITS.md#dynamic-initializers-e-and-unit-attribution) places each unit's set.

### The call views

`Vec3DotCall`, `Vec3ScaleCall`, `Vec3AddCall`, `Vec3SubtractCall` and
`CrossProductCall`. At some call sites retail calls the out-of-line COMDAT
copy of an inline Vec3 helper instead of expanding it, where the caller ran
out of inline budget ([INLINE_BUDGET.md](compiler/INLINE_BUDGET.md)). Those
sites call these plain declarations, which VC6 cannot inline: one
declaration per retail address, in the pointer or reference form its
callers use (the ABI is the same). VectorCalls.cpp
([VECTORCALLS.md](VECTORCALLS.md)) and CrossProduct.cpp define them; the
names and their header and unit ownership are ours. The Vec3 constructor's
out-of-line copy is `0x00404e60` ([BOUNDINGBOXTREE.md](BOUNDINGBOXTREE.md#out-of-line-vector-constructors)).

## Functions

The tagged functions of the units above, in retail order.

### IntegrateAdamsBashforth2

`0x004a1d10`. The derivative array holds this step's values and, in its
second half (`prev`), the last step's. Retail forms `deriv + n` before the
`n > 0` test (`lea edx, [eax+esi*4]`), which the named `prev` pointer
reproduces; indexing `deriv[n + i]` directly does not. Mechanics.cpp tags it
`//! codegen`.

### OrientationAxesFromAngles

`0x004b5d00`, 274 bytes, exact: the inverse of OrientationAnglesFromVectors,
in the same gap between OptionProcs.cpp and overlay.cpp
([OVERLAY.md](OVERLAY.md)). OrientationAxes.cpp tags it `//! codegen` for two
shapes:

- The pitch step's `t = s * z; t += c * y;` is two statements; one expression
  multiplies by `c` first.
- The last yaw step brackets three products, which puts the closing
  `mov eax, 1` before the last `faddp`, as in retail; without the brackets it
  is 265/274 ([OPERAND_ORDER.md](compiler/OPERAND_ORDER.md#levers-from-session-14)).
  `(s * forward->x)` and `(c * forward->x)` together are enough; either one
  alone, or `(s * forward->z)` alone, is not. Forms that do not move the
  `mov`: an early or nested null test, an `int result` local, other return
  expressions, a block-scoped or split last temporary, swapped sum operands,
  and the /G6 and /ML profiles.

### AddAccelerationWithoutReversal

`0x004cb6e0`, 1058 bytes. It sits alone between PeakHold.cpp (from
`0x004cb668`) and PhysicsBody (from `0x004cbc50`), with its own vector set
behind it ([above](#initializer-and-ownership-boundary)); in the alphabetical
link order its unit's name falls between those two (Pe..Ph). Retail writes
the sum as `accel + added` on the x axis and `added + accel` on y and z, so the
three axes are written out rather than generated from one helper. SignOf and
Magnitude compare with 0.0f and negate with `fchs`, where `fabs` gives other
code. Physics.cpp tags the function and the pair `//! codegen`.
[NAMING.md](NAMING.md#encoded-strings-radar-statics-and-the-axis-helper-2026-11-29)
has the evidence for the names.

### Vec3Normalize

`0x005087b0`. Retail loads y, x and z into the FPU and sums
`(x*x + y*y) + z*z`. Only the explicit grouping (or an equivalent running sum)
keeps VC6 from reassociating it to `(z*z + x*x) + y*y`
([OPERAND_ORDER.md](compiler/OPERAND_ORDER.md#11-written-order-and-reassociation)),
and declaring the locals in the order y, x, z gives the load order. Mechanics.cpp
tags it `//! codegen`.

### CrossProductCall

`0x00515600`, the out-of-line copy of the cross product
([the call views](#the-call-views)). Each component is computed in two
statements (`r.x = a.y * b.z; r.x -= a.z * b.y;`), which gives retail's
operand order; the single expression of Math3D.h's CrossProduct swaps the
second product's operands. CrossProduct.cpp tags it `//! codegen`.
