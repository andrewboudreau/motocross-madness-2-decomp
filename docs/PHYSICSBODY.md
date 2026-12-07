# PhysicsBody and PhysicsRigidBody

`src/krusty2/PhysicsBody.h` declares both classes. `PhysicsBody.cpp` holds
PhysicsBody's constructor, destructor and most of its methods;
`PhysicsRigidBody.cpp` holds PhysicsBody's last setters (slots 27 and 31 to
35) and all of PhysicsRigidBody. Both unit names are ours; the extents and the
vector sets that close them are in
[ORIGINAL_UNITS.md](ORIGINAL_UNITS.md#physics-unit-evidence). The nearest
`__FILE__` strings are PCVideoCard.cpp's before the two units and
Pixtrans.cpp's after them, which fits the alphabetical link order of the
names.

The `//!` tags in the source point at the entries below. Reproduce:

```bash
python tools/run_physics_samples.py --strict --source src/krusty2/PhysicsRigidBody.cpp \
  --vc6-root "$VC6_ROOT" --exe "$MCM2_EXE"
```

## Class layout

- RTTI, vtables and vptr writes: `python3 tools/find_class.py PhysicsRigidBody`.
  The chain PhysicsRigidBody : PhysicsBody : GraphicsTest : GameObject is single
  inheritance at offset 0 (tier 1: the RTTI, and the destructors:
  PhysicsRigidBody's `0x004cc1e0` stores its vtable and jumps to PhysicsBody's
  `0x004cbde0`, which stores its own and jumps to GraphicsTest's `0x0047bd00`).
- PhysicsBody is abstract: its slots 36 to 41, the force and torque inputs, are
  `_purecall` (`0x00534cfe`).
- The constructor argument is GameObject's flags (tier 1): GraphicsTest's
  constructor `0x0047bc70` passes it on to GameObject's `0x00468ca0`. It is not
  the scene node.
- Member offsets are tier 1, from the loads and stores of the methods and of the
  constructors `0x004cbc50` and `0x004cc120`. Member names are tier 3; the
  comment of each member gives the arithmetic that names it.
- Wrecker owns one PhysicsRigidBody ([WRECKER.md](WRECKER.md)).

## Functions

All exact.

### UnknownVirtualSlot32

Takes `v` as a Vec3 by value (the callee pops 12 bytes), which gives retail's
straight copy into `field_0x184`. Three float parameters would build a stack
temporary first.

### ResetState

The derivative history is cleared with memset. VC6's intrinsic gives retail's
`xor esi, esi` and three dword stores per vector; `Vec3(0, 0, 0)` would build
hoisted stack temporaries instead.

### Step

1102 bytes, frame 0xbc. The shapes that give retail's code:

- The current derivatives are stored component by component. Retail's stores
  go straight to the members with no `lea` of the element, which a whole-Vec3
  assignment does not give. This hints that the original derivative storage
  may have been plain float arrays (tier 3).
- The zero branch is three separate 0.0f stores (`xor eax, eax` and three
  direct stores); memset would take the element address first.
- `float m = mass;` gives retail's `fld mass; fdivr 1.0f` operand order.
- `mass > 0.0` compares with a double: retail loads a double zero. SetMass's
  test in PhysicsBody.cpp does too, from `0x005507e8`.
- The normalised quaternion is written back into `orientation`; a separate
  named Quat adds 16 bytes of frame (0xcc instead of 0xbc).
- Math3D.h's CrossProduct needs both products parenthesised
  ([VC6_OPERAND_ORDER.md](VC6_OPERAND_ORDER.md#32-effects-on-operand-order-and-other-instructions)).
