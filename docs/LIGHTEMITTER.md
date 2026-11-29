# LightEmitter.cpp, Quantize.cpp, MSZoneInterface.cpp

Names are provisional.

- `LightEmitter.cpp` (`src/reconstructed/LightEmitter.cpp`; RTTI
  LightEmitter vtable `0x005550cc`, LightManager `0x00555144`; xrefs
  `0x0049e276..0x0049e4fc`): the per-file vector initializers, the emitter
  constructor/destructors, colour/range/position/direction setters, the
  initialiser `0x0049e230` ("sphere.slt", jump table in the extent), the
  manager constructor/destructors, add, change counter, find-by-type
  `0x004a0190` and the cdecl vector negation `0x0049f180`. 26 cases.
  The lighting routine `0x0049e4a0` (`LightManager::LightVertices`) and its three workers (`0x0049e6b0`
  to `0x0049f1be`, `0x0049f1c0` to `0x0049f8b5`, `0x0049f8d0` to
  `0x004a0150`) are out of scope: each has an ebp frame and rounds nine
  times with an inlined `__asm` helper (`fstp [tmp]; mov [p], eax; fld
  [tmp]; mov eax, [p]; fistp [eax]`, the value and the destination pointer
  homed in stack slots), which VC6 emits only for inline assembly. They are
  written in this unit (`src/reconstructed/LightEmitter.cpp`, moved in from
  `samples/render/LightManagerLighting.cpp`) with the reconstructed
  helper `FloatToIntFistp` ([INLINE_ASM_FLOATTOINT.md](INLINE_ASM_FLOATTOINT.md));
  LightVertices is strict exact (513/513, calibration case), and the workers are near misses. The shared bodies at slot 12
  (`0x00467ae0`) and slot 8 (`0x004452e0`) compile exact but are not
  counted, since the address alone does not prove ownership.
- `Quantize.cpp` (RTTI `ColorMapper : BaseObject`, vtable `0x00557658`;
  xrefs `0x004dde47..0x004de12e`): the table loader (raw or LZW), the
  555/565 table builder, constructor, destructors and three accessors.
  8 cases.
- `MSZoneInterface.cpp` (xrefs `0x004aa36c..0x004aa64d`, code
  `0x004aa010..0x004aa7e9`): the MSN Gaming Zone queries and score report
  of TrackGame+0x3410, the per-file vectors and the construction/atexit of
  the global TrackGame at `0x006851a0`. The definition of
  `g_TrackGame` is placed here because `0x0056e26c` follows this
  file's strings in .data (strong inference). `SendDebugMessage` is
  now declared variadic (retail calls `_vsnprintf`). 16 cases, including
  the lobby queries `0x004aa360` and `0x004aa4e0`: their response checks
  are separate `if (...) goto failed;` tests with the shared free/return 0
  block under the last test, which gives retail's failure-block placement
  (one `||` condition moves the block). The soultree
  physics inlines inside this TU (`0x004aa150..0x004aa340`) stay in
  `samples/physics`.

## Function names

Names given from each function's behaviour (string literals, D3D/DirectDraw
method slots and arguments, callers); the address-derived names they
replace are in Git history. Tier 3 unless the entry says otherwise.

- `0x0049e0f0` `SetRange`
- `0x0049e150` `SetPosition`
- `0x0049e1e0` `SetDirection`
