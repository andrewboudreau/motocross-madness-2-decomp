# CollisionPoint.cpp

`src/krusty2/CollisionPoint.cpp`: CollisionPoint, a contact point of a
physics body, and the functions that keep a body's points: adding and
removing them, placing them on the ground under their owners, merging the
touching ones into one push, and each point's friction.
`src/krusty2/CollisionPointCtor.h` holds the inline constructor that
AddCollisionPoint and Tire expand. The `//!` tags in the source point at the
entries under [Data](#data) and [Functions](#functions).

## Unit evidence

[ORIGINAL_UNITS.md](ORIGINAL_UNITS.md) has the confirmed `__FILE__` string,
the RTTI and the extent, `0x0043a1e0..0x0043b320`: CollisionObject.cpp
precedes it and the pixel blend helpers at `0x0043b320` follow. The two
sphere tests that open the extent are exact in
`src/krusty2/CollisionOverlap.cpp`; whether they belong to this unit is open.
The `.CRT$XCU` entries 62-65 are the file's vector constants
([INITIALIZERS.md](INITIALIZERS.md)).

## Status

Every function of the file is exact under `vc6_o2_ml`
([PHYSICS_VALIDATION.md](PHYSICS_VALIDATION.md#collisionpoint-and-projectedshadow),
which also gives the command). Each target's note in
`src/krusty2/targets.json` lists the source shapes it needs and the scores of
the forms that missed.

## Class

- RTTI `CollisionPoint`, no bases. Its vtable `0x005511d8` has two slots:
  the deleting destructor `0x0043b300`, with the empty destructor inline,
  and ComputeFrictionForce `0x0043b240`. Slot 1 has a name of its own, not
  QuadTreeObject's ComputeQuadTreeCode, so that Tire, which derives from
  both, can override this one alone.
- Size 0xc4, from AddCollisionPoint's `new(0xc4, __FILE__, 27)`.
- The member names are tier 3;
  [NAMING.md](NAMING.md#name-evidence-from-source-comments) has the evidence.
  frictionCoefficient and normalForce hold each other's roles (see there).
- CollisionContactOwner, the type of `ownerNode`, stands for the scene node:
  the points use one method of it, `0x004fd660` (thiscall, `ret 8`), which
  SoultreeObject has as LocalToWorldPoint, and Bike passes its model nodes to
  AddCollisionPoint. The functions here call SoultreeObject's
  LocalToWorldPoint through a cast. Name tier 3.

## Data

### The vector constants

The zero vector and the three unit axes, `.CRT$XCU` entries 62-65: each
thunk (`0x0043b050`, `0x0043b0a0`, `0x0043b0f0`, `0x0043b140`) jumps to a
60-byte body that builds the value in a stack temporary and copies it out,
which copy-initialization from a constructor call gives (as for
ConstraintMethodCollisionModel.cpp's `0x00579830`). CollisionVec3's
three-float constructor is the out-of-line `0x00404e60`, so the constants
are CollisionPointConstVec3s, whose constructor is inline; the type stands
for the vector of a header that is not recovered. The zero vector
(`0x005797f0`) and the y axis (`0x00579810`) have external linkage, so the
constructor in `CollisionPointCtor.h` reads this storage from other files
(CollisionTypes.h declares them); the x and z axes are file-local and unread.

The file declares Math3D.h's Vec3DotCall itself: including Math3D.h would add
that header's vector constants to the file's initializers.

## Functions

### UpdateRelativeMotion

The five helpers above it have the shapes of the header inlines the original
used (Math3D.h has the same operators): results returned through the
three-float constructor, the cross product with bracketed products, and a dot
product grouped `z + (x + (y))`, the term and operand order retail emits at
both expanded dot sites. The function exhausts VC6's inline budget
([VC6_INLINE_BUDGET.md](VC6_INLINE_BUDGET.md)), so retail calls the
out-of-line constructor `0x00404e60` inside the expanded operators
(CollisionVec3's declared-only constructor stands for it), and the
out-of-line dot `0x0040ae30`, length `0x00435ec0` and division `0x0043c890`
at the later sites: Vec3DotCall, CollisionLength and CollisionDivide. The
semantics are tier 3.

### Helpers

- CollisionPointVec3 derives from CollisionVec3 to give the rest of the file
  an inline three-float constructor. The original vector type's constructor
  and operators are inline in a header, and retail calls their out-of-line
  copies only where a function exhausts the inline budget; CollisionTypes.h
  declares CollisionVec3's constructor out of line for those sites.
- ScaleVec3 returns `v * s` through that constructor, as Math3D.h's
  `operator*`: retail builds the three products in a stack temporary, then
  copies it out (ComputeFrictionForce).
- ClampNonNegative, InlineSum and InlineDifference, SoultreeMergeContacts'
  helpers, have the same header-inline shapes. ComponentProduct takes `a` by
  value: retail copies `*scaleB` to a stack temporary before the product (the
  output may alias it). GroupedCross is CollisionCross with each product
  bracketed, retail's operand order for the merge's angular term; the shared
  helper's bare form schedules the products differently. Their names are
  tier 3.

### SoultreeMergeContacts

The signature is provisional and the semantics tier 3. The deepest
penetration is kept in the dead `points` argument slot and the normal's
squared length in the `normal` slot, as in retail. The first-contact clamp is
by value (the value stays on the x87 stack across the compare), the loop
loads the penetration once, the normal's squared length is accumulated y,
then x, then z (retail squares y in place), and the angular term crosses
through GroupedCross.

The loop adds the contact's y into the sum through a pointer to it. sum.y is
then never stored directly, so in `sum * (1/merged)` VC6 multiplies it
component-first (`fld sum.y; fmul st(1)`) while x and z, stored directly, are
scalar-first, as in retail ([VC6_PATTERN_CORPUS.md](VC6_PATTERN_CORPUS.md),
section 6). Accumulating all three through the pointer gives the
component-first form for all three; direct accumulation, every scale helper
shape and CollisionObject's mean idiom give it for none.

### SoultreeRefreshContacts

The signature is provisional. CollisionRefreshContact is the code retail
repeats in both paths, the grip store and return included. The two paths are
an if/else with one trailing `return 1`: with a return inside the
single-contact path VC6 pushes ebx/ebp/esi/edi at entry; with a single exit
after the return for a null `enabled` it delays them past that return, as
retail does. The loop walks a pointer local `pp` copied from points after an
`if (count > 0)` guard: then VC6 loads points before terrain and keeps the
loop counter in points' dead argument slot, as retail does. The single
contact's position is summed through InlineSum (the sum returned through the
three-float constructor): with the member-store `operator+` VC6 stores its y
before the `fstp` of z, retail after. The owner's transform is
SoultreeObject's LocalToWorldPoint with its returned temporary bound to a
const reference, so both copies read the result through the returned
pointer, as in retail.

### CollisionRejectFrom

Retail emits the dot product's y term first, with b's component loaded
first; the bracketed middle product gives that order
([VC6_OPERAND_ORDER.md](VC6_OPERAND_ORDER.md#3-redundant-parentheses-around-a-product)).
