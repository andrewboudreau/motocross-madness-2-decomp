# Soultree instance counter storage

`src/krusty2/SoulTreePhysics.cpp` defines `g_SoultreeInstanceCounter` as one
writable, zero-initialized `int`, just before InitializePhysics, its only user.
Retail address `0x00689f14` lies wholly in the zero-filled virtual tail of the
writable `.data` section. It has no file-backed initial bytes. The decoded
instructions establish a four-byte cell; the name is provisional.

The unit is provisional too. The cell directly follows SoulTreePhysics.obj's
`.bss` block (its Math3D.h vectors, `0x00689ed8`..`0x00689f13`) and precedes
the unbound pointer `g_ActiveLodSettings` (`0x00689f18`) and Spheres.obj's
block (`0x00689f1c`..). SoultreeQuadTreeRenderer.cpp, the only unit linked
between SoulTreePhysics.cpp and Spheres.cpp, has no `.bss`. Until W4 U5 the
cell was defined in a file of its own, `SoultreeState.cpp`.

An exhaustive scan for the encoded address finds four occurrences, all in the
complete **1,500-byte** initializer at `0x00500c50`:

| Instruction | Effect |
| --- | --- |
| `0x500de0` | Read the cell, then store its value at receiver `+0x204` |
| `0x500dec` | Clear receiver `+0x208` with the zeroed EBX register |
| `0x500df2` | Read the cell again and increment it |
| `0x500dfb` | Store the incremented value |
| `0x500e00` | Signed comparison against five selects whether to reset |
| `0x500e02` | Reset the cell with the zeroed EBX register |

With its initial zero and sequential calls, these instructions assign phases
zero through five. This is decoded behavior, not proof of arbitrary indirect
uses, threading guarantees or every instance's runtime lifecycle.

The retained regression in `tests/test_soultree_physics_methods.py` verifies
the retail section flags, zero-filled extent, all four address references and
the actual read/write sequence. It compiles the real consumer and preserves
its complete strict match, including all four DIR32 relocation destinations.
No initializer body, caller declaration, header or compiler option changes.

In the unit's VC6 object the cell is a public definition in its `.bss`
section; no code section changed when it moved in.

The regression does not execute the complete physics initializer or
establish startup, racing or shadow behavior.

```powershell
$env:PYTHONPATH='.;tests'
$env:VC6_ROOT=(Resolve-Path work/vc6sp3-disc).Path
$env:MCM2_EXE=(Resolve-Path work/game/mcm2.exe).Path
python -m unittest test_soultree_physics_methods -v
```
