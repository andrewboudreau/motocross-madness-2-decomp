# Vehicle default and pure virtual entries

The primary tables give two Vehicle definitions and one pure virtual:

| Entry | Vehicle `0x00558a84` | Bike `0x00550900` | KrustyBike `0x00554548` |
|---|---|---|---|
| Slot 87 | `0x00464e90`, `RET` | Inherits Vehicle | Inherits Vehicle |
| Slot 94 | `0x00464e90`, `RET` | Inherits Vehicle | Override `0x004963f0` |
| Slot 101 | Not present | CRT `_purecall`, `0x00534cfe` | Override `0x00496d10` |

`Vehicle.cpp` defines the two one-byte methods, ApplyCrashedControl and
UpdateForceFeedback, after the folded ApplyLaunchImpulse and ApplyAirControl
(`VehicleDefaults.cpp` until W4 U5). Their names are provisional and
distinct: a shared folded address does not make them the same method. Neither
default touches the receiver. The unit is provisional, the class's unit:
`0x00464e90` is an identical-code fold inside FollowCam.cpp's span, so it
places no owner and their place in the file is unknown (an `//! order` tag).
Vehicle.cpp holds Vehicle's other methods and emits its tables.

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

Both default bodies match retail strictly, in Vehicle.obj and in a copy
compiled from Vehicle.cpp's text. A native VC6 fixture links that copy (the
unit does not link on its own) and checks 512 qualified calls across 256 whole storage
patterns, with every byte and the surrounding guards kept, and asserts the
complete class sizes. It does not run the aborting purecall entry; the
emitted vtable shows that entry is selected.

With native `VC6_ROOT` and the private `MCM2_EXE` configured:

```powershell
$env:PYTHONPATH = '.'
python -m unittest discover -s tests -p test_vehicle_default_slots.py -v
```
