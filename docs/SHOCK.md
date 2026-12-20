# Shock.cpp: InlineShock axis setup

`src/krusty2/Shock.cpp` holds the complete 250-byte
`InlineShock::UpdateAxis` body at `0x004f9f90`, between the InlineShock
destructor `0x004f9f80` and ClampAndStep `0x004fa090`. It was a file of its
own, `InlineShockAxis.cpp`, that Shock.cpp included at this place; since
2026-12-14 Shock.cpp holds the text (its three scene headers moved to the
top), and the object is unchanged. Authentic VC6 SP3 with
`vc6_o2_mt` reproduces every byte with resolved relocations, including both
`ret 8` exits and all conditional branches. The following six bytes are padding;
`ClampAndStep` starts at `0x004fa090`.

Bike loading now calls this actual declaration through the primary receiver.
The isolated source build compiled 246 translation units and reduced unresolved
names from 271 to 270, removing only
`?UpdateAxis@VehicleInlineShock@@QAEXPAVSoultreeObject@@0@Z`.
This supplies one loading dependency; it does not establish a runnable game or
promote the rest of the suspension implementation.

## Receiver and argument evidence

The complete 6,745-byte `Bike::LoadBike` body allocates `0xd8` bytes at `0x408258`,
passes that allocation unchanged in ECX to the constructor at `0x4082b3`, and
retains the returned primary pointer. It registers the object as an early ticker
(AddEarlyTicker, 0x525cb0) at `0x4082ce`, passes it to `AddWheel` at `0x408652`, and uses that same pointer
as the receiver at `0x4086a8`. The two arguments come from the wheel's scene-node
field at `+0x1bc` and the handlebar's node field at `+0x40`; neither argument is
adjusted by the connection.

The complete 153-byte constructor at `0x004f9ee0` writes primary vtable
`0x00557b90`, initializes `minLength` at `+0xcc`, the anchor pointer at `+0xd0`,
and `axisLength` at `+0xd4`, and addresses the three axis floats at `+0xc0`.
That vtable's raw COL is `0x0055ef30`, has object offset zero, and names
`.?AVInlineShock@@`. The parsed hierarchy independently places InlineShock and
Shock at zero and the non-polymorphic MovingPart base at `+4`. The Bike cast
retains the primary pointer; it is not a cast to MovingPart.

The declarations in `Suspension.h` moved unchanged from the sample directory to
`src/krusty2/`; the old path is an include shim. The reconstructed header
keeps the existing class, base, field and method declarations. Semantic field
names and original header/TU ownership remain provisional. Vehicle.h's older
`VehicleInlineShock` view was retired on 2026-11-30; Bike and Vehicle now use
`InlineShock` directly.

The two helper calls at `0x004f9fa1` and `0x004f9fb1` are actual
`SoultreeObject::GetPositionIn` at `0x004fc9a0`. Only these calls cast the old
ShockNode/three-float output views to the canonical scene/Vec3 boundary. Native
layout assertions retain 12-byte `x/y/z` records and the verified `0xd8` shock
layout. Raw scene RTTI confirms the primary SoultreeObject offset is zero.

## Source and preservation

### InlineShock::UpdateAxis

The store to `axisLength` sits inside the divisor,
`axis * (1.0f / (axisLength = len))`: retail's `fld st(0); fdivr [1.0]` (the
only one in `.text`) needs it. A separate `axisLength = len;` statement gives
`fld [1.0]; fdiv st(1)`, as do named inverse locals, `1.0f / axisLength` and
parenthesised forms.

The operation reads both world positions, stores their difference, calculates
its magnitude, stores that magnitude while forming the reciprocal, normalizes
the axis, and lowers `minLength` only when the measured magnitude is smaller.
The existing expression `axis * (1.0f / (axisLength = len))` retains the observed
store and rounding order; as a separate statement VC6 emits `fld [1.0]; fdiv st(1)`
where retail has `fld st(0); fdivr [1.0]`. It uses the inline `sqrt` instruction;
there is no new math wrapper, forced link alias, or copied implementation bytes.

`src/krusty2/Shock.cpp` holds the canonical source, and the game build
compiles the body only there. All 27 registered suspension targets remain
strict, including its constructors, other methods and private vector
initializers. Same-path before/after proofs
preserve every nondebug section byte, flag, relocation kind, addend and resolved
local destination:

| Existing object | Sections | Relocations | Intended changed external references |
| --- | ---: | ---: | --- |
| Bike | 242 | 1,089 | One UpdateAxis call |
| Shock sample aggregate | 56 | 219 | Two GetPositionIn calls inside UpdateAxis |

There are no function-byte, extent, partial-score, storage or initializer
exceptions. The retained whole-object fingerprints normalize only the known
checkout prefix in source filenames and the two reviewed symbol spellings.
Other sample methods keep their old GetPositionIn call view and binding.

The native test's provider is UpdateAxis taken from Shock.cpp with the five
headers its body needs. It has exactly three nondebug sections: compiler
directives, 256 bytes of text storage containing the complete 250-byte
method, and a four-byte read-only `1.0f` constant. The test compares that
constant's bytes to retail and checks the section flags. There is no BSS, CRT
initializer table, or additional function in this provider. Moving the
declaration does not move the sample's four vectors or their startup
functions into the game.

## The rest of Shock.cpp

The unit's attribution is in
[UNITS.md](UNITS.md#physics-unit-evidence). Bike, Vehicle and
Tire use the Shock, InlineShock and RotatingShock declarations in
`src/krusty2/Suspension.h`; [BUILDING.md](BUILDING.md#building-the-game-from-c) lists the
ShockNode and `Shock*Call` link aliases.

- InlineShock::SolveContact `0x004fa400` is exact with the projection written
  through the inline out-pointer helper `ProjectInto` inside its own block, which
  lets VC6 reuse the dead slot, and with the final dot as a named local (`load`);
  written inline in the subtraction, VC6 swaps the x term's operands.
- RotatingShock::SolveContact `0x004fac60` needs the parenthesised first product
  of ShockCross: the `fsubp` falls between the load and the store of the copied
  component. Its 4-entry jump table at `0x004fafc0` follows the code, so its
  extent is 880 bytes including the table.

## Native validation

`tests/test_inline_shock_axis.py` checks **87 complete strict comparisons**:
52 Bike targets, 27 suspension targets, both copies of the promoted method, and
canonical/extracted copies of three scene helpers. The helper extraction keeps
actual source text and is separately byte/relocation-identical to the full
canonical object: GetPositionIn (134 bytes), UpdateWorldMatrix (858 bytes), and
WorldToLocalPoint (285 bytes).

The fixture links that provider and those actual helpers.
The hash-pinned retail comparison executes the original complete method and
its own helpers without patches or scripted math. **149,508 cases** compare
all prepared shock/node/guard bytes, FP status/control, and access-fault kind,
address and state at the fault:

- 147,456 combinations of 16 seeds, eight input families, four acyclic parent
  arrangements, four cache-validity patterns, six prior minimum lengths, four
  rounding modes and three precision modes;
- 1,728 aliases placing the axis over local/world matrix storage, 128 null or
  identical-input cases, and 188 page-boundary cases covering both node reads
  and progressive shock writes;
- eight independent outcome checks for minimum-length reduction, the exact
  unit-length branch, unchanged object guards, and a partial axis-write fault.

Inputs include zero, subnormal, near-unit, very large and deterministic finite
raw-bit values; arithmetic may produce infinities and NaNs. Floating-point
exceptions are masked. This finite comparison does not establish arbitrary
unmasked exception behavior, the complete saved x87 register stack, cyclic
scene graphs, constructors/destructors, or full Bike loading. The method passes
a null reference frame, so the native run does not claim coverage of the
non-null-frame branch inside GetPositionIn merely because WorldToLocalPoint is
linked and independently strict.

```powershell
$env:PYTHONPATH='.;tests'
$env:VC6_ROOT=(Resolve-Path work/vc6sp3-disc).Path
$env:MCM2_EXE=(Resolve-Path work/game/mcm2.exe).Path
python -m unittest test_inline_shock_axis -v
```
