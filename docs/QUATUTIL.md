# Quaternion helpers (MatrixUtil..PhysicsRigidBody gap)

Canonical reconstruction: `src/krusty2/Mechanics.cpp`. The range is
`0x004a1d10..0x004a2350`. No `__FILE__` literal or RTTI reaches it, so the
file name is ours (tier 3). IntegrateAdamsBashforth2 `0x004a1d10` and
QuatDerivative `0x004a1f90`, first matched in Math3D.cpp, lie among the
functions below and before the one vector set: one object (strong
inference). U4 moved them here in retail order, with Math3D.cpp's MatrixZero
and Vec3Normalize, identical-code folds whose retail copies lie in other
ranges ([PHYSICS_MATH.md](PHYSICS_MATH.md)).

## Matched (11 of 11 unregistered, strict exact)

- `0x004a1d60` QuatNormalize (173 bytes). Returns `q / |q|`, or the
  shared fallback at `0x006850b0` when `|q|^2 == 0`. These sixteen bytes
  begin as loader-zero storage; the old identity-value inference was unsupported.
  See [the storage and consumer proof](#shared-quaternion-fallback-storage).
- `0x004a1e10` QuatToMatrix (381 bytes). The row-vector rotation matrix of
  `q`, scaled by `2 / |q|^2` so that `q` need not be normalized.
- `0x004a2040` QuatFromMatrix (462 bytes). Picks the largest of `w^2`,
  `x^2`, `y^2`, `z^2` from the trace terms, takes its root and scales the
  other three by `0.25 / root`.
- `0x004a2210..0x004a2350`: the unit's own copy of the four `Vector3`
  constants (XCU entries 179-182, globals `0x00685070..0x006850ac`). Each
  has a 5-byte `jmp` thunk (`$E2`, `$E5`, `$E8`, `$E11`) and a 60-byte body
  (`$E1`, `$E4`, `$E7`, `$E10`). Nothing reads these copies.

PhysicsRigidBody (`0x004cc6c4`, `0x004cc960`, `0x004cc98f`) calls the
three quaternion functions. The names and the `Quat` layout (scalar first)
are inferred from the arithmetic, not from symbols.

Source forms that mattered, besides the type ([Types](#types)):

- QuatNormalize uses one `result` local assigned by fields. Separate
  `return` statements split the epilogue.
- In QuatToMatrix the products are declared in the order `w*`, then the
  cross terms (`xy`, `xz`, `yz`), then the squares. Declaring the squares
  before the cross terms gives the same instructions with different stack
  slots.

## Types

`Quat` is `{w, x, y, z}`, the scalar part first (tier 2): QuatDerivative
(`0x004a1f90`) computes `result[+0] = -0.5 * (q[+4]*w.x + q[+8]*w.y +
q[+12]*w.z)`, which is the scalar part of `0.5 * q (x) (0, w)` only when +0 is
the scalar and +4..+12 the vector, and QuatToMatrix (`0x004a1e10`) needs the
same order to produce a rotation. It is a POD with no constructors: with
constructors, QuatNormalize's result components land in other registers.
Quat.h tags it `//! codegen`.

## Reproduce

```bash
python3 tools/compile.py --compiler vc6 --vc6-root "$VC6_ROOT" src/krusty2/Mechanics.cpp -o work/Mechanics.obj
python3 tools/match.py --exe "$MCM2_EXE" --target-va 0x004a1e10 --target-size 381 --obj work/Mechanics.obj --symbol '?QuatToMatrix@@YA?AUMatrix4@@ABUQuat@@@Z' --bindings src/krusty2/Mechanics.bindings.json
python3 tools/run_calibration.py --exe "$MCM2_EXE" --compiler vc6 --vc6-root "$VC6_ROOT"
```

## Shared quaternion fallback storage

`src/krusty2/Mechanics.cpp` defines `g_QuatIdentity` as sixteen
zero-initialized writable bytes. The symbol name is provisional and retained
for source compatibility. It does **not** establish a mathematical identity
quaternion. The earlier `{1,0,0,0}` and runtime-initializer comments were
unsupported and are corrected without changing consumer code.

### Owner

`QuatState.cpp` defined it alone until W4 U5 (2026-12-08) merged it into
Mechanics.cpp (provisional: adjacency and the user). The storage directly
follows Mechanics.obj's `.bss` block (its four vector constants,
`0x00685070..0x006850ab`) and precedes MemTag.obj's (`0x006850c0`). Of the
units linked between those two, Mechanism.cpp has no data and MediaControl.cpp
no `.bss`, and only Mechanics.cpp reads it (QuatNormalize); the other reader,
PhysicsRigidBody::ResetState, links elsewhere. The position alone would also
fit a data-only object of its own, so the owner is not proven. VC6 puts the
definition at offset 32 of the unit's `.bss` (76 bytes, from 60); no code
section changed, and the data comparer places it equal from Mechanics.obj.

### Retail storage evidence

The range `0x006850b0..0x006850bf` lies wholly beyond the file-backed portion of
the writable `.data` section and inside its virtual extent. Consequently the
loader initially supplies sixteen zero bytes. This is distinct from the
question of later writes.

The pinned retail image has stripped relocations and an empty base-relocation
directory. No claim of a relocation-table proof is made. A byte-by-byte search
of every file-backed section for every address inside this sixteen-byte range
finds the eight actual component operands below and one overlapping instruction
byte sequence. The latter, at `0x0044015e`, happens to encode `0x006850b2` while
crossing a LEA and two PUSH instructions in the complete 1,964-byte ReadLods
body; it is not an address operand or a stored pointer.

| Consumer | Complete retail extent | Component-read instructions |
| --- | --- | --- |
| QuatNormalize | `0x004a1d60`, 173 bytes | `0x004a1da0`, `0x004a1da6`, `0x004a1dac`, `0x004a1db2` |
| PhysicsRigidBody::ResetState | `0x004cc500`, 256 bytes | `0x004cc5b8`, `0x004cc5c5`, `0x004cc5ce`, `0x004cc5d7` |

Each instruction is a read of one DWORD at offsets 0, 4, 8 or 12. No direct
write or address-taking operand for this storage was found in this audit.
The nearby address-producing immediates target the separate MemTagStack at
`0x006850c0`. The four preceding CRT initializer entries, indices 179 through
182 at `0x004a2210`, `0x004a2260`, `0x004a22b0`, and `0x004a2300`, initialize
only the existing vector objects at `0x00685070`, `0x00685080`, `0x00685090`,
and `0x006850a0`. Their complete strict bodies write twelve bytes each, ending
at `0x006850ab`. Entry 183 initializes MemTagStack at `0x006850c0`.

This supports a loader-zero provider with **no discovered initializer in the
bounded audit**. It does not prove immutability, exhaustive absence of indirect
writes, or the meaning of every operation that could form an address at runtime.
The provider therefore remains writable. Derivative-history reset is also
consistent with zero values, but that semantic inference is not used to replace
the concrete PE evidence.

### Readable definition and unchanged consumers

The definition uses the same ordinary four-float POD shape already declared
independently by Mechanics.cpp and Math3D.h, with no constructor or initializer
expression. It introduces no new type hierarchy or complete-class identity
claim. The existing scalar-first interpretation is inferred from the arithmetic;
the retained layout probe separately checks the four offsets and size 16.

Authentic VC6 places `?g_QuatIdentity@@3UQuat@@A` in Mechanics.obj's
zero-filled `.bss`. Its only nondebug relocations are QuatNormalize's four
component loads; no CRT startup entry writes it. Debug-symbol relocations are
not runtime dependencies.

Only comments change in the existing Mechanics.cpp and Math3D.h. The old complete
QuatUtil, PhysicsRigidBody sample and canonical Math3D objects retain all
**87 nondebug sections and 213 relocations**, including flags, storage,
initializers, code and relocation destinations, with no symbol mappings or
path/section exclusions. Original strict and partial bodies are preserved.

### Actual-consumer native validation

The test compiles the complete actual Mechanics.cpp, which defines the storage,
and checks the definition in its object. It extracts the actual ResetState source body with its
genuine PhysicsBody header and compares the complete emitted body and named
relocations to the original complete sample. The source is not replaced by
an implementation of expected behavior. ResetState remains a sample consumer;
this storage change does not admit its whole translation unit.

Fourteen strict checks cover all eleven QuatUtil functions and initializer
bodies, the complete 256-byte ResetState, and the extracted consumer's complete
zero-vector initializer wrapper and body. That local vector's source initializer
runs through the normal CRT startup table. The private retail reference receives
its separately verified zero-vector value at `0x00689a00`. No game-helper code,
CRT entry point or consumer instruction is patched.

The reference runs complete pinned retail consumer bodies. The candidate runs
the actual emitted source functions. Both use their own initially zero shared
quaternion cells. Two initial scenarios exercise normalization and reset before
any deliberate fixture write to either quaternion. The subsequent cases write
the same four raw patterns into the actual source global and the reference
cell, then check the resulting values. This proves that the consumers observe
the shared linked storage, rather than independent constants or folded zeros.
The test mutations do not assert that retail normally performs those writes.

The final matrix contains **11,134 scenarios**:

| Matrix | Cases | Independent expected behavior |
| --- | ---: | --- |
| Initial normalization and derivative reset | 2 | Loader-zero fallback and derivative values before fixture mutation |
| Signed-zero fallback, four global patterns and thirteen overlapping output positions | 9,984 | Exact raw global copy, hidden-output return pointer and unchanged surrounding bytes |
| Nonzero single-component powers of two | 864 | Exact signed unit component and zero remaining components |
| Whole rigid-body reset over four global patterns and 32 byte patterns | 128 | Accumulator/history clearing, initial-velocity copies, two shared quaternion copies and every other byte unchanged |
| Guarded reset with four patterns and aligned writable sizes `0x210..0x2a8` in steps of four | 156 | Complete page, exact written prefix, first fault address/access kind and completion classification |

The normalization matrix spans all twelve combinations of masked exceptions,
24/53/64-bit x87 precision and nearest/down/up/chop rounding. Powers range from
`2^-60` to `2^60` in steps of fifteen exponents. This is not a proof over arbitrary
nonzero floating-point quaternions, unmasked exceptions or full x87 fault
context. Raw NaN/infinity patterns appear only in the copied fallback storage;
they are not used as normalization arithmetic inputs.

The guarded reset cases include **148 independently modeled access violations**.
The minimum available prefix contains all initial-velocity input fields.
The expected store sequence is written separately from the source body and
compared against the complete 4 KiB page. Receivers are prepared storage, not
constructed live game objects. Neither constructor/destructor lifecycle nor a
whole rigid-body simulation is claimed.

The fixture checks the explicit 32-bit hidden-output convention for the
normalizer and a four-byte member-entry representation for the single-inheritance
reset consumer. A negative control builds a copy of Mechanics.cpp with the
conventional `{1,0,0,0}` value; the same executable rejects it at the initial
loader-zero assertion with exit 2.

### Reproduction

With authentic `VC6_ROOT` and pinned `MCM2_EXE` configured:

```powershell
$env:PYTHONPATH='.;tests'
python tests/test_quaternion_storage.py
```

The retail SHA-256 is
`31fde4cc686a5ee89ef9095b90235325b195596867ecacefe511263e1509b874`.

#### Functional build review

Actual build `work/game-build/build-gpaauzfi` compiles 273/273 sources and removes
exactly the missing quaternion global: **184 -> 183** unresolved names, none
added. All 272 previous objects preserve their complete 10,864 nondebug sections
and 46,268 relocations without symbol mappings or filename exclusions. The new
object has two nondebug sections, including compiler directives, and no
relocations. Its only storage is the sixteen-byte writable BSS payload.

The current-source retained test passes. Global calibration and physics checks
preserve every previous extent, score and strict result. No build configuration,
compiler flag or existing calibration row changes. Evidence is in
`work/game-build/round63-quaternion-link-proof.json` and
`connections-round63-quaternion-preservation.json`.

These checks do not establish startup, menus or racing.
The existing symbol spelling and the absence of a discovered initializer must
not be restated as a conventional identity value or global immutability.
