# Bike modifier connections

KrustyBike's ghost and rider-modifier paths call six providers in other
units:

| Provider | Retail entry / complete bytes | KrustyBike.cpp use |
| --- | --- | --- |
| `GhostMod1` constructor | `0x47bb20` / 33 | the ghost modifier |
| `MorphBastardModifier` constructor | `0x4a3150` / 48 | the rider morph |
| `GhostMod1::StartFade` | `0x47bbf0` / 46 | the ghost's fade |
| `D3DIMSoultreeObject::AddModifier` | `0x444d80` / 84 | the ghost on the bike and rider models |
| `D3DIMSoultreeObject::RemoveModifier` | `0x444de0` / 145 | the ghost taken off both models |
| `D3DIMSoultreeObject::AddSecondModifier` | `0x444eb0` / 84 | the morph on the rider model |

## Receiver and lifetime evidence

The complete retail KrustyBike loader at `0x48fc80` allocates `0x48` bytes before
calling the GhostMod1 constructor and `0x58` before calling the morph constructor.
Those constructors install the corresponding retail vtables. RTTI from the
GhostMod1 table `0x553d70` and MorphBastardModifier table `0x555230` places their
GraphicsTest, D3DIMSoultreeModifier and GameObject bases at offset zero. The
fields and child-list calls therefore keep the original primary pointer when
the allocation uses the canonical class.

KrustyBike slot 50 attaches the same ghost modifier to the bike model and rider
model, then starts its fade. Tick removes it from both models. The loader attaches
the morph through the second list after loading its parameters and appending it
as a GameObject child. These eleven direct call sites keep every retail
instruction and stack argument with the six providers.

The model receiver is the primary D3DIMSoultreeObject pointer. Its RTTI table
`0x5513ec` identifies a distinct GameObject subobject at `+0xc`. The explicit model
cast preserves the primary address; the modifier argument is a GameObject pointer
at offset zero.

GhostMod1, MorphBastardModifier and D3DIMSoultreeModifier are declared in
narrow `*Core.h` headers (GhostModCore.h, MorphBastardModifierCore.h,
D3DIMSoultreeModifierCore.h), which GhostMod.h, MorphBastardModifier.h and
D3DIMSoultreeModifier.h include. KrustyBike.cpp includes the first two, so it
does not import the complete rendering SoultreeObject declaration.

KrustyBike.cpp calls `MorphBastardModifier::LoadParameterFile` (`0x4a33b0`)
directly; that loader is tagged `//! nonmatching` in MorphBastardModifier.cpp.
The checks below do not establish complete rider deformation, ghost rendering
or racing.

## Validation

`tests/test_bike_modifier_connections.py` verifies the retail RTTI and the
loader's constructor calls and allocation sizes, the offset-zero modifier
conversions and the model's `+0xc` GameObject conversion. KrustyBike.obj must
import each provider once and none of the KrustyBike-local spellings
(`KbGhostMod`, `KbMorphMod`, `KbObj128::StartFade`, `KbXform`'s modifier
methods). Compiled with authentic VC6 SP3, every calibration and target case of
KrustyBike.cpp, GhostMod.cpp, MorphBastardModifier.cpp, D3DIMSoultreeModifier.cpp
and D3DIMSoulTree.cpp must be strict exact, except six KrustyBike near misses
whose resolved fingerprints are pinned in `tests/pins.json`.

The native fixture executes seven production methods extracted into
temporary units. Each extracted body and its body in its own unit must
independently match the entire retail extent with relocations resolved (**14
checks**). The fixture covers **3,712 attachment, removal and fade cases**:
first/second lists, multiple models and modifiers, removal from either end,
reverse model order, bidirectional owner pointers/counts, list cleanup and
unchanged surrounding object storage. Fade cases include signed zero, positive
and negative values, infinities and a subnormal. Only the debug allocator boundary
is supplied by the fixture. Allocation failures, malformed or duplicate lists,
rendering and parameter loading are outside this native check.

```powershell
$env:PYTHONPATH='.'
$env:VC6_ROOT=(Resolve-Path work/vc6sp3-disc).Path
$env:MCM2_EXE=(Resolve-Path work/game/mcm2.exe).Path
python tests/test_bike_modifier_connections.py
```
