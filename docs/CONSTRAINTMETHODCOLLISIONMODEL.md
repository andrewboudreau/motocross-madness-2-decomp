# ConstraintMethodCollisionModel.cpp

`src/krusty2/ConstraintMethodCollisionModel.cpp` with
`ConstraintMethodCollisionModel.h`: the collision model that keeps a physics
body out of the terrain and out of other collision objects. The unit's
`__FILE__` evidence, extent, vtables and size are in
[ORIGINAL_UNITS.md](ORIGINAL_UNITS.md#physics-unit-evidence); the definitions
follow retail order. Its scene-node calls are in
[CONSTRAINT_SCENE_CONNECTIONS.md](CONSTRAINT_SCENE_CONNECTIONS.md).

The `//!` tags in the source point at the entries below. Reproduce:

```bash
python tools/run_physics_samples.py --strict \
  --source src/krusty2/ConstraintMethodCollisionModel.cpp \
  --vc6-root "$VC6_ROOT" --exe "$MCM2_EXE"
```

## The solver

The description at the top of the source, and the steps above
ApplyContactImpulse, are decoded from the instructions (tier 1); the names in
them are ours (tier 3). Three details of Step's probe loop:

- The point kept for the deepest hit is the surface point the terrain query
  returned, not the probe's position (`0x0043bc19`).
- A hit probe records the best normal found so far, not its own; a missed
  probe only clears its hit flag.
- The push out of the surface after the impulse (`0x0043bd23`) is 1.005 times
  the offset, like the push out of an overlap.

## Functions

All exact except ApplyContactImpulse.

### Out-of-line operators

ApplyContactImpulse expands its early vector operations and calls the late
ones out of line, as the inline budget allows
([VC6_INLINE_BUDGET.md](VC6_INLINE_BUDGET.md)). The unit does not include
Math3D.h, which defines the operators inline: it declares them, so the late
calls stay calls, and the bindings map them to retail's copies.

Two of those copies are the unit's own: `operator/` (`0x0043c890`) and the
rotation (`0x0043ca20`) lie after Render3D (`0x0043c880..0x0043c884`), on
either side of the unit's vector initialisers (`0x0043c8e0..0x0043ca1f`,
`.CRT$XCU` 66 to 69), and ControlInterface.cpp follows at `0x0043caa0`
([ORIGINAL_UNITS.md](ORIGINAL_UNITS.md#physics-unit-evidence)).
CollisionObject.cpp and CollisionPoint.cpp, linked earlier, call the divide
too (`0x00437581`, `0x004376b2`, `0x0043aa1e`). Had they emitted their own
copies of a header inline, LINK would have kept the first one in link order
([VC6_INLINE_BUDGET.md](VC6_INLINE_BUDGET.md)), so the code here is this
unit's, whether it was the header's inline or a plain definition (strong
inference). The file defines both last, as CollisionDivide and
CollisionRotateVector: the pointer forms the collision code calls, which the
game build's link aliases join to `operator/` and `RotateVector`
([GAME_BUILD.md](GAME_BUILD.md)). They came from `CollisionVectorHelpers.cpp`,
merged in on 2026-12-07 (U3); every named section of the two objects is
unchanged, and the merged file drops the other unit's copy of the Math3D
vector set (four initialisers retail does not have). Retail emits the vector
set's code between the two; the file defines the set at the top, before its
user, so its initialisers come first in the object.

### Vector constants

The zero vector and the three axes (`.CRT$XCU` entries 66 to 69,
[INITIALIZERS.md](INITIALIZERS.md)) are copy-initialised from a constructor
call. VC6 then builds each value in a stack temporary and copies it out, as
retail's 60-byte initialiser bodies do; direct initialisation stores the
floats straight into the global. Only the zero vector is read:
ApplyContactImpulse copies it as a whole Vec3 (three dword moves).

### Constructor

`0x0043b8d0`. The member stores are independent. Their order in the source
was found by a placement search against retail's store schedule and means
nothing else.

### Step

`0x0043ba70`. The shapes that give retail's code:

- The refresh and the push out of an overlap are two separate `if`
  statements; one block keeps the CollisionObject base pointer in `ebx`
  across both.
- surfacePoint, probeY and surfaceNormal are declared in the terrain block,
  not in the loop body. In the loop body they share frame slots with the
  push-out's locals, which gives a different frame.
- The offset products carry redundant parentheses
  ([VC6_OPERAND_ORDER.md](VC6_OPERAND_ORDER.md#3-redundant-parentheses-around-a-product));
  without them VC6 schedules the argument copies of the ApplyContactImpulse
  call differently.
- 1.005f is a literal: retail's constant-pool operand order (`fld v; fmul k`)
  only comes with a literal.

### ApplyContactImpulse helpers

Retail expands these at ApplyContactImpulse's early sites; the late sites call
the Vec3 constructor and the operators out of line
([Out-of-line operators](#out-of-line-operators)).

- ConSub builds a named result with no constructor call: retail keeps
  vel - prev on the x87 stack.
- ConAdd, ConDiff and ConScale return through ConstraintVec3Call, as retail
  calls the constructor there. ConstraintVec3Call is the call view of Vec3's
  out-of-line constructor `0x00404e60` (thiscall, `ret 0xc`): declared only,
  and bound to it.
- ConCross and ConRotate are CrossProduct and the rotation `0x0043ca20`
  written inline.
- ConDotGroupedY (the y product parenthesised) makes VC6 sum termB's dot in
  the register of the cross product's y, and ConCrossParen (every product
  parenthesised, d3dvec's CrossProduct spelling) at wA x rA moves the copy of
  rl ahead of the cross's subtractions
  ([VC6_OPERAND_ORDER.md](VC6_OPERAND_ORDER.md#levers-from-session-14)). That
  copy is the WorldToLocalDirection result, and it moves ahead of the vLin add
  as well, as retail schedules vA = vLin + wA x rA; the form with the z row's
  second product bare gives the same bytes.
- At rl x nl, ConCrossParen moves the `test edi, edi` of `if (other)` up into
  termA's rotation, three instructions from retail's position (2499 to 2515).
  There every form with four or six parenthesised products gives these bytes;
  none, one, two, three or five give 2495 to 2511.

### ApplyContactImpulse

`0x0043bdb0` (`ret 0x2c`). Not exact: 2515 of 2619 bytes in place, size exact,
11 differing runs. The frame (0xb8) and its slot order match, as do the call
sequence and every operand. What still differs:

- the copy of the LocalToWorldPoint result is interleaved differently with
  the point + offset adds (`0x0043beb4..0x0043bf02`);
- the last two dwords of the rl copy and one `fsubp` of the wA x rA cross
  (`0x0043bff5`);
- one dword move against an `fld` in the `other` path (`0x0043c1ce`);
- the `test edi, edi` of `if (other)`: retail issues it inside termA's
  rotation, three instructions before the candidate (eight before rl x nl
  went through ConCrossParen);
- two products of termB's cross. Retail forms the second in the dup form,
  `fld st(1); fmul [esp + 0x20]` (+0x63e, `0x0043c3ee`), where VC6 here
  loads, `fld [esp + 0x20]; fmul st(2)`. The product before it takes its
  two frame operands the other way round (+0x636, `0x0043c3e6`).

Kept because the bytes need them: point = point + offset (offset's
components load first), vn = normal . vRel, and the zero vector copied as a
whole struct (component copies put vB in the wrong frame slot).

The forms tried are in
[PHYSICS_VALIDATION.md](PHYSICS_VALIDATION.md#applycontactimpulse-0x0043bdb0-forms-tried).

### CollisionRotateVector

`0x0043ca20`. It returns `out`: both calls (`0x0043c524`, `0x0043c75b`) are
followed by a read of `eax` (`mov ecx, [eax]`, `push eax`). The form without
a return value is 113 bytes, without the copy of the result pointer
(`mov ecx, eax`), and matches 61 of the 115.
