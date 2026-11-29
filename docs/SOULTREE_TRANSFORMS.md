# Soultree transform candidates

SetMatrixIn and SetAxesIn remain in `samples/physics/helpers/` and are
explicitly included in the functional build through `config/game_build.json`.
SetMatrixIn is a reviewed nonexact candidate; SetAxesIn is strict exact in the sample.
WorldToLocalDirection is strict exact in `src/krusty2/soultree/soultree.cpp`.

| Method | Retail VA | Retail / VC6 bytes | Remaining difference |
| --- | --- | ---: | --- |
| WorldToLocalDirection | `0x004fd710` | 209 / 209 | Strict exact in `soultree.cpp` |
| SetMatrixIn | `0x004fb8c0` | 1096 / 1096 | 1075/1096: one lea/push of the first transpose argument scheduled two x87 instructions early |
| SetAxesIn | `0x004fc050` | 1171 / 1171 | Strict exact in the sample (one `x` local for both cross products) |
| TransposeRotation3x3 | `0x004fefb0` | 41 / 41 | Strict exact helper, unchanged |
| GetWorldBounds | `0x004fe8a0` | 618 / 618 | Strict exact in `soultree.cpp` (per-row sum shapes, below) |

The class is confirmed by SoultreeObject RTTI, its two vtable writes and the
`+0/+0xc` base offsets. Attribution of these nonvirtual methods follows the
decoded field offsets and calls to UpdateWorldMatrix within the unit bracket
documented in `src/krusty2/soultree/soultree.cpp`. Method names remain inferred.
The existing physics view receives the complete node pointer without a base
adjustment. Local and world matrices are at `+0xb8/+0xf8`, world validity at
`+0x138` and the parent pointer at `+0x13c`.

WorldToLocalDirection updates the world matrix, copies it, inverts the copy
with the same InvertRigid as WorldToLocalPoint and returns the rotated direction
through the x86 hidden result buffer. VC6 removes the inverse's translation row,
which nothing reads, so the code is a transpose of the rotation. The removed
products still decide retail's x87 load order: the `m._11` leaf is created before
`v` is copied, so the x row loads `v.x` first. The y row groups its x and y
products (`v.z * m._32 + (v.x * m._12 + v.y * m._22)`, the best of the twelve
order-and-grouping shapes of a three-term sum).

GetWorldBounds writes the centre's x row flat (`c.x * _11 + c.y * _21 + c.z *
_31 + _41`) while the y and z rows group their last two products; that moves
`pop esi` before the a[2][2] store as in retail. Grouping all three rows alike
does not; a per-row sweep of the twelve sum shapes found the mixed form. The
other source shapes it needs are in its status comment in `soultree.cpp`.

SetMatrixIn delegates to SetLocalMatrix when the frame is the node itself.
Otherwise it converts the caller's matrix in place through a nonnull frame,
then expresses that matrix relative to the parent and invalidates the node's
world matrix. Both the caller's input matrix and the node's local matrix may
change. The collision-area matrix product now uses its existing canonical
`CollisionMatrixMultiply` spelling and definition at `0x00436500`; no adapter
or additional matrix implementation is supplied.

SetMatrixIn builds the parent-relative translation with the Vec3 constructor
(`Vec3 delta(transposed._41 - parentWorld._41, ...)`). With three component
stores instead, VC6 expands the first transpose inline and gives the two
matrices the opposite stack slots (262/1096, 1134 bytes); the constructor form
calls `0x004fefb0` twice like retail and reaches 1075/1096 at retail size. The
one remaining difference is the scheduling of the first transpose's
`lea ecx,[esp+0x50]; push ecx` (two x87 instructions early). Assigning
`Vec3(...)` (255, frame 0x9c), `TranslationOf(transposed) - TranslationOf(parentWorld)`
(870, three extra calls) and passing `&localMatrix` without the `local` pointer (122:
the tail is duplicated) are worse. `emu_diff.py soultree_set_matrix_in` runs 800
cases with 0 mismatches.

SetAxesIn constructs the rotation from the supplied axes, optionally rebuilds
one axis through cross products and normalizes both. The initial cross product
is axisY cross axisZ. For `frame == this`, it multiplies by the previous local
matrix and returns after invalidation. Other frame/parent paths restore the
saved local translation before invalidating. This distinction and the mutation
order are retained from the full decoded retail body.
One `Vec3 x` at the block's scope holds the orthogonalising cross product and
later row 0, where an earlier candidate had a separate `normal` in the
orthogonalize block (1137/1171 with the same instructions). Retail keeps the
two in one 12-byte slot and every call result in another; blocks, inline
helpers and scope changes did not make VC6 colour two locals that way, the
reused variable does. BikeAI `0x0040e510` needed the same lever
([BIKEAI](BIKEAI.md)).

## Functional build review

`tests/test_soultree_transform_behavior.py` links the actual standalone VC6
candidate objects and executes all three complete methods against the
hash-pinned retail image. It checks their COFF function extents independently,
the strict 41-byte transpose, the strict WorldToLocalDirection (cut out of
`soultree.cpp` with its inline helpers), all external direct-call destinations and the
nine node-cache call sites instrumented by the private fixture. No production
instructions or production linker behavior are changed for the test.

The 86,016 scenarios compare every byte of four node objects, external matrix
and vector storage, result storage, and ordered cache-call events. They vary
null/self/other frames, null/self/other parents, cache-valid flags, rigid and
general matrices, finite fractional values with varied exponents, zero and
parallel axes, and all orthogonalization flag combinations. The hidden return
buffer must also be returned in EAX. Vector results include exact input/output
aliasing and four/eight-byte overlap in both directions; axis inputs include
identical, overlapping and independently selected buffers. Matrix inputs can
overlap local/world storage in each participating node.

UpdateWorldMatrix, InvalidateWorldMatrix and SetLocalMatrix are scripted in
this differential test. The arithmetic dependencies execute the same retail
bodies in both runs; their actual canonical source providers remain covered
by the separate strict physics checks and the real game link. This establishes
the candidate callers' behavior under the tested cache actions and finite
inputs. It does not prove recursive scene-cache integration, universal NaN
payload behavior, or running gameplay. The reference mapping and dependency
substitution exist only in the private test fixture.

```powershell
$env:PYTHONPATH = '.'
$env:VC6_ROOT = (Resolve-Path work/vc6sp3-disc).Path
$env:MCM2_EXE = (Resolve-Path work/game/mcm2.exe).Path
python -m unittest discover -s tests -p test_soultree_transform_behavior.py -v
python tools/run_physics_samples.py --compiler vc6 --vc6-root $env:VC6_ROOT --profile vc6_o2_mt --strict --source samples/physics/helpers/SoultreeMatrix.cpp --root src/krusty2/soultree
python tools/build_game.py -j6
```
