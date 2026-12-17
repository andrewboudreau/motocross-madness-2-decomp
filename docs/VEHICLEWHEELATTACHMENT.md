# VehicleWheelAttachment.cpp: the wheel attachment update

`src/krusty2/VehicleWheelAttachment.cpp` defines
`VehicleWheel::UpdateAttachment()`, which Bike's per-wheel update calls. VC6 SP3
`vc6_o2_mt` emits all **195 strict bytes** at `0x00515660`, with its four call
relocations resolved.

`Tire::UpdateAttachment()` in `src/krusty2/Tire.cpp` is another source of the
same retail body. Both read the attachments as the `InlineShock` and
`RotatingShock` classes (`src/krusty2/Suspension.h`). The field and method
names are provisional, and the file names do not claim original units.

## Identity, receiver and complete behavior

The full retail extent is `0x00515660..0x00515722`, including both returns at
`0x5156bd` and `0x515722`. Thirteen padding NOPs follow. Every instruction and
internal branch is checked. There is no virtual call, jump table or EH handler.

The primary Tire table is `0x558578`, with raw COL `0x55f5e0`, object offset zero
and type `.?AVTire@@`. RTTI distinguishes the primary CollisionObject/QuadTree
base from GraphicsTest/GameObject/BaseObject at `+12`, MovingPart at `+380` and
CollisionPoint at `+184`. The full 1,168-byte constructor decode writes the
primary table at `0x513120`, GameObject table at `0x51312a` and CollisionPoint
table at `0x513135`.

Bike::LoadBike calls that constructor at `0x4084d7`, saves its primary EAX result
in ESI, and passes ESI to Vehicle::AddWheel at `0x408548`. AddWheel stores the
primary pointer into `wheelList` at `0x525d78` **before** adding `0xb8` solely for
the separate collision-contact registration. It stores attachments at `+0x2b0`
and `+0x2ac` and increments the wheel count. Bike slot41 reloads the primary
array entry directly into ECX at `0x40cd9e` and calls this body at `0x40cda1`.
The complete 160-byte AddWheel and 486-byte slot41 are independently strict;
this operation never consumes the secondary contact pointer.

The body prioritizes `inlineShock` (`+0x2b0`), an InlineShock. With it, it computes
`-length * axis`, then passes the resulting vector by value to the shock's scene
node. Only when that pointer is null does it inspect `rotatingShock` (`+0x2ac`), a
RotatingShock, compute `length / armLength`, and test whether the quotient is
finite. A finite quotient restores the node's matrix from the shock's
MovingPart matrix and then rotates it about `rotationAxis`. Both-null does
nothing. Its reads and writes come in retail's order, faults included, with
no added checks.

The fields read are members of the shock classes:

| Class | Relevant offsets |
| --- | --- |
| InlineShock | `MovingPart::node` `0x44`, `Shock::length` `0x98`, `axis` `0xc0` |
| RotatingShock | `MovingPart::matrix` `0x04`, `MovingPart::node` `0x44`, `Shock::length` `0x98`, `armLength` `0xc8`, `rotationAxis` `0xd4` |

The wheel's attachment fields are typed `InlineShock*` and `RotatingShock*`; the body casts the
three-float `ShockVec3` axis to `Vec3` at the scene-method boundary. Compiler
checks protect these offsets, the wheel's `0x2c0` extent and both
attachment-pointer offsets.

## Callees

The four direct retail calls are:

| Call site | Target | Provider |
| --- | --- | --- |
| `0x5156b4` | `0x4fc630` | The by-value SoultreeObject position setter, 38 strict bytes |
| `0x5156de` | `0x534d07` | VC6's `_finite`, 20 bytes identical to retail |
| `0x5156f1` | `0x4fca30` | SetLocalMatrix, 33 strict bytes |
| `0x515719` | `0x4fceb0` | Rotate, 465 strict bytes |

Rotate also runs the 684-byte MatrixMultiply and the cache methods
InvalidateWorldMatrix (45 bytes), InvalidateSiblingChain (50) and
MarkSubtreeDirty (38), all strict. The native fixture compiles the scene
definitions, the inline AxisAngleMatrix, MatrixMultiply and the by-value
position setter (soultree.cpp's; `SoultreePositionValue.cpp` until W4 U5)
into units of its own, checks each against the full-source object and against
retail's bytes and relocations before running, and links them.

The reference runs retail's own helpers; the source side runs the source math
and the linked CRT, whose `_finite` the test checks against retail's 20 bytes.
No call is patched, scripted or mocked, and no constant is replaced.

## Whole objects and header initialization

The `wheel_attachment` group of `tests/pins.json` pins the Tire object (82
nondebug sections, 441 relocations) and the Bike object (242 sections, 1,089
relocations): every function, partial body, static initializer, storage
payload, section flag, relocation location and addend, and destination. Bike's
`__FILE__` checkout prefix is normalized so that the hashes do not depend on
the checkout.

VehicleWheelAttachment.cpp's Vehicle and Math3D includes give it four private
vector constants in 60 bytes of writable zero-filled BSS, alignment included:
zero at offset 0, Z at 16, X at 32 and Y at 48. Its 16-byte `.CRT$XCU` table
points to their four initialization thunks. The eight thunk and body functions
equal the header's emissions in the canonical units, which are strict exact
against their retail targets. Tests protect the local symbols and offsets, the writable flags, the
CRT bytes, the relocation entries and the initializer destinations. These
constants are the reconstructed unit's own: they are not evidence of an
original unit, nor aliases of the game's global vectors. The object has twelve
nondebug sections; its external dependencies are the three scene methods,
`_finite` and `__fltused`.

## Native validation

`tests/test_wheel_attachment.py` and
`tests/fixtures/wheel_attachment_compare.cpp` pass **49 strict comparisons**,
two complete-object pins, and **47,006 native scenarios**. The separately
compiled provider object also equals the output of the game build's compiler
command. The retail image is pinned to SHA-256
`31fde4cc686a5ee89ef9095b90235325b195596867ecacefe511263e1509b874`.

The scenario count comprises:

- 36,864 combinations of 24 seeds, four attachment modes, four value/matrix
  families, eight cache masks, four rounding modes and three precision modes.
- 9,216 prepared attachment/node aliases, including direction overlapping local
  matrix data and a rest matrix overlapping the destination node's local matrix.
- 320 null/invalid wheel, attachment and node combinations.
- 600 progressive guard-page cases across 25 cut points in attachment or node
  storage, both attachment paths and all four rounding modes.
- Six independent outcome checks: slider result/cache changes and primary
  precedence, both-null unchanged state, nonfinite quotient with an unused null
  node, zero-angle rest-matrix restoration, a later axis read fault after real
  matrix/cache changes, and a second-component write fault retaining the first
  translation component.

Values include signed zero, subnormal, finite extreme, infinity and NaN bit
patterns, deterministic raw finite values, ordinary rational values and
nonorthogonal rest matrices. Every scenario compares complete wheel,
attachments, all three prepared nodes, guards and readable fault-page bytes,
exception code/kind/address, x87 status/control and the low six fault-status
flags. No numerical tolerance is used. Success oracles independently require
no exception; partial-fault oracles check the expected access kind/address and
surviving writes/cache effects.

This is bounded prepared-storage evidence. No constructors, object lifetime,
wheel solver, running game scene or arbitrary malformed hierarchy are exercised.
All floating-point exceptions are masked. Transient FP TOP/condition bits,
register-stack payloads, unmasked traps, resumption and arbitrary alias/NaN
behavior remain outside the finite claim. The fixture invokes the complete
attachment method and real helpers; the complete Bike caller is protected by
strict/whole-object evidence rather than executed as part of a running bike.

## Reproduce

```powershell
$env:VC6_ROOT=(Resolve-Path work/vc6sp3-disc).Path
$env:MCM2_EXE=(Resolve-Path work/game/mcm2.exe).Path
python -m unittest discover -s tests -p test_wheel_attachment.py -v
```
