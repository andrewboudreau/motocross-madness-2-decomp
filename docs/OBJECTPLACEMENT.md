# ObjectPlacement.cpp

`src/krusty2/ObjectPlacement.cpp` and `ObjectPlacement.h`: FindObjectPlacement,
the search for a clear place to set a physics body down when it is reset, and
the Math3D.h vector constants that close the unit. Every function matches
retail.

## Unit

The `__FILE__` literal `D:\aardvark\VC\krusty2\ObjectPlacement.cpp` is loaded
at `0x004b0fca`, inside FindObjectPlacement (`0x004b0df0`). The unit runs to
`0x004b1ebb`: the query, then the vector constants from Math3D.h (through
ObjectPlacement.h), whose initializers are .CRT$XCU 208-211
(`0x004b1d80..0x004b1ebb`, globals `0x00688738..0x00688770`). The query is
their only reader, which closes the unit (tier 2;
[UNITS.md](UNITS.md#dynamic-initializers-e-and-unit-attribution)). The three placement area queries before it
are in [PLACEMENTQUERIES.md](PLACEMENTQUERIES.md). The query's semantics and
parameter roles are tier 3 ([NAMING.md](NAMING.md#name-evidence-from-source-comments));
every call, branch and offset is decoded from the target bytes (tier 1).

## Functions

### PlacementCross

FindObjectPlacement's basis takes the cross product of the y and z axis
globals. Math3D.h's CrossProduct, which reads member names, compiles to the
same instructions, but VC6 then loads Z.z and Z.y before Y.x in the y and z
components; read through `operator[]`, as d3dvec.inl spells it, Y.x is loaded
first, as retail does at `0x004b10dd` and `0x004b1110`
([OPERAND_ORDER.md](compiler/OPERAND_ORDER.md#levers-from-session-14)). Giving
Math3D.h this spelling loses five exact physics functions (`0x004cc230`,
`0x004cc3f0`, `0x00424ab0`, `0x004278d0`, `0x00405db0`), so the spelling stays
local.

### FindObjectPlacement

`0x004b0df0`, exact. Retail's quirks, kept:

- When the temporary collision object finds a contact, retail jumps to the
  epilogue with the eax of the object's release (its slot 2 call), so the
  release's result is the return value.
- After ClampToPlacementSquare, which returns nothing, retail falls off the
  end with eax unset ([PLACEMENTQUERIES.md](PLACEMENTQUERIES.md)); the
  referenceDir-without-outForward and no-targetPoint paths return no value
  either. VC6 warns C4715.
- The first `up` of the basis is never read, but retail stores it
  (`0x004b10fa..0x004b112f`).
- Retail's all-clear branch of the probe selection leaves the four pointers
  uninitialised. It cannot run: the loop exits only when a flag is 0.

`w`, which only the referenceDir/outForward branch uses, is declared with the
function's first locals; there VC6 schedules its fchs as retail does.
