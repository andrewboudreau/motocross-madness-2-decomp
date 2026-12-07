# Vehicle default and pure virtual entries

The primary tables give two Vehicle definitions and one pure virtual:

| Entry | Vehicle `0x00558a84` | Bike `0x00550900` | KrustyBike `0x00554548` |
|---|---|---|---|
| Slot 87 | `0x00464e90`, `RET` | Inherits Vehicle | Inherits Vehicle |
| Slot 94 | `0x00464e90`, `RET` | Inherits Vehicle | Override `0x004963f0` |
| Slot 101 | Not present | CRT `_purecall`, `0x00534cfe` | Override `0x00496d10` |

`VehicleDefaults.cpp` defines the two one-byte methods, ApplyCrashedControl
and UpdateForceFeedback. Their names are provisional and distinct: a shared
folded address does not make them the same method. Neither default touches
the receiver. The file's name does not claim an original unit.

Bike's slot 101 is pure virtual. Its retail entry is the CRT error path, not
an empty game method, and `= 0` makes VC6 emit the `__purecall` relocation,
which the CRT library resolves. KrustyBike overrides it.

`tests/test_vehicle_default_slots.py` reads each retail table's
complete-object locator and type descriptor before checking the entries. It
compiles the Vehicle, Bike and KrustyBike units, checks the emitted target
names, and requires the same three object offsets in retail and in the
compiler output:

| Class | Primary | Secondary Character | Virtual GameObject |
|---|---:|---:|---:|
| Vehicle | 0 | 540 | 1472 |
| Bike | 0 | 540 | 1848 |
| KrustyBike | 0 | 540 | 5644 |

Both default bodies match retail strictly. A native VC6 fixture links the
provider object and checks 512 qualified calls across 256 whole storage
patterns, with every byte and the surrounding guards kept, and asserts the
complete class sizes. It does not run the aborting purecall entry; the
emitted vtable shows that entry is selected.

With native `VC6_ROOT` and the private `MCM2_EXE` configured:

```powershell
$env:PYTHONPATH = '.'
python -m unittest discover -s tests -p test_vehicle_default_slots.py -v
```
