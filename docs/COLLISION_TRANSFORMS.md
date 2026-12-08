# Collision transform providers

Two complete readable C++ bodies: `InvertRigidTransform` in
`src/krusty2/BoxTransform.cpp`, whose filename does not claim
original translation-unit identity (U4 renamed `CollisionTransforms.cpp` to
sort between BoundingBoxTreeBuild.cpp and Camera.cpp, whose code brackets
the inverse), and `MoveBox`, which U4 moved into
`src/krusty2/BoundingBoxTreeQuery.cpp`: retail places it between that
unit's TreeBoxOverlap `0x00428c20` and GrowBoxByTransformedBox `0x004290d0`,
inside the object whose two initializer sets (`0x00424690..` and
`0x00429400..`) share one `.CRT$XCU` run, entries 36 to 44 (strong
inference; [ORIGINAL_UNITS.md](ORIGINAL_UNITS.md#status)).

| Provider | Retail extent | Direct retail callers |
|---|---|---|
| `MoveBox` | `0x00428db0`, 789 bytes | `0x00426b92`, `0x004335cb`, `0x00435b9c`, `0x00435d68` |
| `InvertRigidTransform` | `0x0042e2b0`, 144 bytes | `0x004399be`, `0x00439a47` |

Both match the full compiler-reported extent under authentic VC6 SP3
`/O2 /GR /GX /MT /Z7`. MoveBox has thirteen resolved literal relocations
(zero at `0x00550484`, half at `0x005507f4`); the inverse has none.
CollisionObject imports MoveBox, and the query unit, which defines it, calls
it from LeafNodeQuery. CollisionObject's
former `CollisionInvertRigidCall` now imports `InvertRigidTransform(Matrix4*)`.
The calling convention, pointer layout and caller instructions are preserved.
These supply two previously missing linker names, with no new game dependency:
BoxTransform.cpp's object's only undefined symbol is the CRT
`__fltused` marker.

MoveBox expands a center/half-extents box to contain both its original and
transformed bounds. All matrix reads and bound calculations precede the final
output writes. It first adds the computed midpoint to the center, then writes
the grown half-extents. Thus identical center/half pointers retain the final
half-extents store; that existing behavior is preserved, not generalized into
an arbitrary overlap guarantee.

The inverse transposes the upper-left 3-by-3 block in place, computes all three
negative rotated translation components before storing any, and leaves the
fourth column untouched. It assumes a rigid transform; it is not a general
matrix inverse. The builder retains its original TreeMatrix4 inline helper.
The promoted entry uses the already-shared Matrix4 layout through the identical
query-header inline; changing the pointer type introduces no body difference.

The inverse sits between ReadPointNode and Camera.cpp, without its own literal
source reference. Similarity to the builder inline is supporting context, not
proof of original TU ownership. MoveBox's name remains inferred; its
query-unit attribution rests on the code and initializer order above. Neither
promotion relies on a shared tiny-address alias.

The Math3D header naturally emits four private vector constants and four
initializer entries in BoxTransform.cpp's object. Their storage remains
local to the object; retail has no initializer set between BoundingBoxTreeBuild's
(`.CRT$XCU` 45 to 48) and Camera's (49 to 52), so this set is ours, and no
original TU identity is claimed.
The test verifies local storage and closure as well as function bytes.

`tests/test_collision_transform_providers.py` verifies the pinned private image,
all six direct calls, both provider extents, the affected strict caller targets,
and actual COFF imports. On native Windows it also links the inverse's object
and MoveBox, compiled from BoundingBoxTreeQuery.cpp's own text and checked
byte for byte against that unit's MoveBox, into a source-only executable and
checks 229 finite geometry/alias cases:
affine box unions against an independent eight-corner oracle, identical output
pointers, matrix translation overlapping the output center, rigid inverse
composition/double inversion, and preservation of the fourth column on a
non-rigid diagnostic input. No retail code is loaded by that executable.

```powershell
$env:VC6_ROOT = (Resolve-Path work/vc6sp3-disc).Path
$env:MCM2_EXE = (Resolve-Path work/game/mcm2.exe).Path
python -m unittest discover -s tests -p test_collision_transform_providers.py -v
python tools/run_physics_samples.py --compiler vc6 --vc6-root work/vc6sp3-disc --profile vc6_o2_mt --source src/krusty2/BoxTransform.cpp --source src/krusty2/CollisionObject.cpp --source src/krusty2/BoundingBoxTreeQuery.cpp --strict
```

These proofs supply collision helpers; they do not establish a linked game or
working racing behavior. Remaining near-miss query bodies stay in samples.

## Functions

### MoveBox

TransformPointPtrInline, MoveBox's point transform, sums the x and z rows
z, y, x, which also gives retail's frame slots for `d` and `half`; the x row's
first two products are grouped. With the point passed through a local pointer,
that makes both rows load the point's component before the matrix element.
`grown` is assigned after the last rotation: VC6 hoists the x and y copies but
keeps the z copy after the last read of `hz.z`, whose slot it shares.
BoundingBoxTreeQuery.cpp tags MoveBox and the helper `//! codegen`.
