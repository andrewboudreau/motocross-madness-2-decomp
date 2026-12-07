# D3DIMSoultreeMotnctrl.cpp

`src/krusty2/D3DIMSoultreeMotnctrl.cpp`: D3DIMSoultreeCharacter, the character
whose model is a D3DIM scene model. It loads the character from its .slt
resource, builds the model and the node table, and sets the nodes from the
poses that Character's motion playback computes ([MOTNCTRL.md](MOTNCTRL.md)).
The class is declared in `D3DIMSoultreeCharacter.h`. The unit's `__FILE__`
evidence, bracket and vtables are in
[ORIGINAL_UNITS.md](ORIGINAL_UNITS.md#physics-unit-evidence): the string is
pushed by LoadCharacter `0x00445680`, the destructor core `0x004459a0`,
BuildModel `0x00445a70` and CopyModelFrom `0x00445ec0`. The definitions follow
retail order and the includes stay ahead of them
([ORIGINAL_UNITS.md](ORIGINAL_UNITS.md#definition-order)).

Every function is exact: the 26 targets of the file in
`src/krusty2/targets.json`, with `D3DIMSoultreeMotnctrl.bindings.json`. The
`//! codegen` and `//! retail-quirk` tags in the source point at the entries
below. Reproduce:

```bash
python tools/run_physics_samples.py --strict --source src/krusty2/D3DIMSoultreeMotnctrl.cpp \
  --vc6-root "$VC6_ROOT" --exe "$MCM2_EXE"
```

## Class layout

- RTTI, vtables and thunks: `python3 tools/find_class.py D3DIMSoultreeCharacter`.
- D3DIMSoultreeCharacter overrides three GameObject functions, the destructor,
  Disable and Enable, and its GameObject table reaches them through vtordisp
  thunks (`0x00446670` to the deleting destructor `0x00446680`, `0x004466c0`
  to Disable `0x00446640`, `0x004466d0` to Enable `0x00446620`). So the class
  carries a vtordisp at 0x210: its own data ends at 0x210 and the GameObject
  virtual base sits at 0x214 (the deleting destructor starts with
  `lea esi,[ecx-0x214]`). The destructor core receives the GameObject pointer.
- The constructor `0x004455b0` takes one argument and the hidden most-derived
  flag: its callers push `a, 1` or `a, 0` (for example at `0x00418b52` and
  `0x00503cec`). The argument's role is provisional.
- Parameter counts come from each body's `ret N`. The `int other` of
  CopyStateFrom and CopyModelFrom is another D3DIMSoultreeCharacter (tier 3).
  LoadCharacter's parameter types follow SoultreePhysicsCharacter's loader
  (slot 40), which passes its name string and light manager (tier 2); what the
  body does with them is tier 1.
- `modelNode` is the pointer SoultreePhysicsCharacter code reads at 0x3bc
  (its D3DIMSoultreeCharacter base at 0x21c, plus 0x1a0). Its type is shared
  with SoultreePhysicsBaseObject's sceneNode (tier 3).
- Member names are provisional (tier 3) unless [NAMING.md](NAMING.md) gives
  another tier; the evidence that sat in the source is in
  [NAMING.md](NAMING.md#name-evidence-from-source-comments).

## ModelObject

`ModelObject` is the file's local view of D3DIMSoultreeObject, the scene model
([D3DIMSOULTREE.md](D3DIMSOULTREE.md)): the same layout (QuadTreeObject at 0,
GameObject at 0xc, 0x2d8 bytes) and vtable shape (`0x005513ec`), with the
members BuildModel and CopyModelFrom use. Slot 7 (`0x00444560`, `ret 4`) copies
the node tree of the object its argument names; the view was made when the
shared declaration of the class gave that slot no argument. D3DIMSoulTree.h now
declares it as CloneFrom with its argument; replacing the view with the class
is not recorded as tried. Load (`0x0043f4b0`, `ret 0x14`) is D3DIMSoulTree.h's
LoadModel. The members take D3DIMSoulTree.h's names, except `items` and
`itemCount`, its materialTable and materialCount. BuildModel passes
`textureManager`, `textureFormat` and `textureOptions` to each material's
SoultreeMaterial::Attach.

## Header shapes

- `d3d_field_0x1f4` is one array of four ints, which the constructor and
  Disable clear and nothing reads. Four separate ints fit the code as well, but
  change SceneManager's ReadLight through VC6's declaration-count tie-break
  ([SCENEMANAGER.md](SCENEMANAGER.md#views-declared-in-scenemanagerh)).

## Functions

In source order.

### FillNodeNames

`0x00445460`. Retail writes the first row of a sibling run with the two flag
clears before the name and the sibling rows with the clears after it; the
source writes each in that order.

### CaptureRestPose

`0x00445fc0`. The node is read through a reference to the table member,
`NodeNameEntry*& names = nodeNames;`. With `nodeNames[i + 1]` VC6 forms the row
address as offset + table, retail as table + offset. The other spellings tried
are in the target's notes in `src/krusty2/targets.json`;
[VC6_OPERAND_ORDER.md](VC6_OPERAND_ORDER.md) lists the SIB byte among the
shapes its operand-order levers do not move.

### DumpNodeTransforms

`0x00446520`. Formats a "Position/Orientation Data" line per node (format
string `0x00568bbc`) into a local buffer that nothing reads: the call that
printed it is not in retail.

### Enable

`0x00446620`, reached through the vtordisp thunk `0x004466d0`. It only calls
GameObject's Enable, but retail has it as a function of its own.
