# CollisionCharacter.cpp

`src/krusty2/CollisionCharacter.cpp` and `CollisionCharacter.h`: a character
whose model carries a collision object. Every frame it turns the movement of
the model's scene node into a velocity and pushes the collision shape back out
of what it touches. The unit's `__FILE__` string, extent and RTTI are in
[ORIGINAL_UNITS.md](ORIGINAL_UNITS.md#physics-unit-evidence); all 11 functions
of the extent are exact
([PHYSICS_VALIDATION.md](PHYSICS_VALIDATION.md#collisioncharacter-and-constraintmethodcollisionmodel)).

## Class

RTTI, vtables and thunks: `python3 tools/find_class.py CollisionCharacter`.

- The constructor (`0x004318d0`, `ret 8`: the flags and the hidden
  most-derived flag) writes the vbptr at +4, the primary table at +0, the
  GameObject table through the vbptr's offset, and the vtordisp at 0x264
  (-0x264 relative to the virtual base). So D3DIMSoultreeCharacter's
  non-virtual part ends at 0x210 and the class's own members take
  0x210..0x264, ahead of the virtual base; the header's size check and the
  .cpp's offset check hold the build to that.
- The primary table's 12 slots are all D3DIMSoultreeCharacter's. The virtual
  base's slots 0, 10 and 14 are `sub ecx,[ecx-4]` thunks to the deleting
  destructor, Tick and Render3D, so the class overrides those three GameObject
  slots; Render3D only tail-calls GameObject's (`0x00469360`).
- Tick and Render3D are compiled with `this` at the GameObject (Tick reaches
  `collisionObject` at 0x210 as `[ebx-0x58]`), which is how VC6 compiles an
  override of a virtual base's function; the source declares them as ordinary
  members.
- Load (`0x004319c0`, `ret 0x1c`) is not virtual: no vtable holds it, and its
  call to D3DIMSoultreeCharacter's loader (`0x00445680`) is direct.

The member names are ours, from what the code does with them
([NAMING.md](NAMING.md#name-evidence-from-source-comments)).
