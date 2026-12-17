# BikeRaceDebugState.cpp: the race debug state

`src/krusty2/BikeRaceDebugState.cpp` supplies the six debug lines that the
AI's obstacle and path tests write and `BikeRace` draws. It uses the existing
`Vector3` declaration from `MatrixUtil.h`. Until W4 U5 it also supplied the
five hit flags, now defined in `BikeAI.cpp`, and the LOD debug page's selected
row, now in `bikerace.cpp` ([Owners](#owners)).

| Existing object | Retail VA | Size | Initial state | Defined in |
| --- | --- | --- | --- | --- |
| `g_ObstacleDebugLeftLine` | `0x5779d8` | 24 | zero, file-backed | BikeRaceDebugState.cpp |
| `g_ObstacleDebugUpperHit` | `0x577a00` | 4 | zero, file-backed | BikeAI.cpp |
| `g_ObstacleDebugRightLine` | `0x577a18` | 24 | zero, file-backed | BikeRaceDebugState.cpp |
| `g_ObstacleDebugLine` | `0x577a30` | 24 | zero, file-backed | BikeRaceDebugState.cpp |
| `g_ObstacleDebugLowerLine` | `0x577a48` | 24 | zero, file-backed | BikeRaceDebugState.cpp |
| `g_ObstacleDebugHit` | `0x578da8` | 4 | loader zero-fill | BikeAI.cpp |
| `g_ObstacleDebugLowerHit` | `0x578dac` | 4 | loader zero-fill | BikeAI.cpp |
| `g_PathTargetDebugLine` | `0x578dc0` | 24 | loader zero-fill | BikeRaceDebugState.cpp |
| `g_ObstacleDebugRightHit` | `0x578dd8` | 4 | loader zero-fill | BikeAI.cpp |
| `g_ObstacleDebugUpperLine` | `0x578de0` | 24 | loader zero-fill | BikeRaceDebugState.cpp |
| `g_ObstacleDebugLeftHit` | `0x578df8` | 4 | loader zero-fill | BikeAI.cpp |
| `g_LodDebugSelectedRow` | `0x567a88` | 4 | integer `2`, file-backed | bikerace.cpp |

All retail locations are in writable `.data`; its raw-backed range ends at
`0x578000`, while the virtual range extends through `0x68c4a0`. The regression
checks actual image bytes where present and PE loader zero-fill where absent.
The six line objects are **arrays of two vectors**, each containing six float
words. Their existing declarations in `BikeRace.h` already say `Vector3[2]`.
VC6's external array spelling includes `PAUVector3`; a linker diagnostic may
render that as a pointer. A four-byte pointer definition would not supply the
required storage.

Retail producers at `0x415640/6112` and `0x40d200/4464` write components at
byte offsets `0,4,8,12,16,20` of each line. The first producer clears all five
flags after `xor eax,eax` at `0x415c09`. BikeRace's debug drawing method at
`0x423410/885` reads the flags and passes each line's base and base-plus-12
addresses to the drawing operation. `Tick` at `0x41d2b0/5980` and
`OnControlPress` at `0x41f5e0/2644` read and update the selected row.
These instructions establish the storage boundary independently of the
AI near misses in `src/krusty2/BikeAI.cpp`. Those declare the five
segments as `Vec3[2]` views, which `config/game_build.json` links to these
`Vector3` arrays. The
exact path prediction `0x40d200`, now in `src/krusty2/BikeAI.cpp`,
declares `g_PathTargetDebugLine` with this `Vector3` type and writes it
through a `Vec3*` view.
The already supplied gate debug arrays in `RaceStatus.cpp` are separate.

The real `Vector3` type has an empty default constructor. Native VC6 emits six
`.CRT$XCU` entries for these definitions, each pointing to a five-byte jump to
an empty one-byte initializer. The test checks these complete routes and
links the unchanged provider into a normal CRT executable, which observes
zero arrays/flags and selected row `2` at entry to `main`. Compiler-local
initializer names and the emitted unused array-constructor iterator are not
assigned original retail identities. Scalar objects may be followed by
alignment padding outside their four-byte extents; no original inter-object
layout is claimed for the new object file.

## Owners

- **The lines and flags are BikeAI.obj's** (strong inference). VC6 orders an
  object's `.bss` by an identifier hash, and retail interleaves all eleven
  with BikeAI.obj's own statics: its `kVec3ZAxis` (`0x005779f0`) and
  `kVec3Zero` (`0x00577a08`) lie among the first five, its `kVec3YAxis`
  (`0x00578db0`) among the last six. The obstacle query `0x00415640`, inside
  BikeAI.obj's code, clears and sets the five flags and writes five lines.
  - The five flags moved into `BikeAI.cpp`, which already declared them as
    `int`.
  - The six lines stay in the bucket. `BikeAI.cpp` declares five of them as
    `Vec3[2]` views, so defining the `Vector3` arrays there would clash with
    those declarations; the move waits for the two vector types to meet
    ([BIKEAI.md](BIKEAI.md)).
- **The selected row is bikerace.obj's** (strong inference). VC6 emits an
  object's plain `.data` ahead of its COMDATs. The word follows the object's
  copies of the grid row tables (`0x005679fc` and `0x00567a44`, which this
  source does not define; [GRIDDRAW.md](GRIDDRAW.md#data)). They open the
  object after BikeNumberPainter.obj, whose `PROCEDURAL` string ends at
  `0x005679fa`. The word comes right before
  GraphicsTest's type descriptor (`0x00567a90`), which bikerace.obj emits for
  BikeRace's base class. Only Tick and OnControlPress use it.

## Verification

`tests/test_bike_race_debug_state.py` checks each of the twelve objects in
its unit: the bucket's six arrays (its exact exports), BikeAI's flags and
bikerace's row against each unit's bindings, writable storage, six exact
24-byte array allocations, disjoint native and retail ranges, direct consumer
relocation addends `0/12`, and decoded retail producer/consumer accesses. The
native executable links the bucket's object, a copy of the six scalar
definitions sliced from `BikeAI.cpp` and `bikerace.cpp`
(`tools/unit_source.py`), and the fixture. The fixture includes the actual
`BikeRace.h` declarations, checks `Vector3` size/component offsets and both
element addresses, then changes each of 42 words through eight bit patterns
while checking every other word: **336 mutations**, including signed-zero and
NaN payloads without floating-point conversion. This tests actual initialized
storage and independent writes, not AI simulation or rendering.

The focused run also checks the **43 strict `bikerace.cpp` caller cases**.

Reproduce in PowerShell with the private compiler and image available:

```powershell
$env:PYTHONPATH='.;tests'
$env:VC6_ROOT=(Resolve-Path work/vc6sp3-disc).Path
$env:MCM2_EXE=(Resolve-Path work/game/mcm2.exe).Path
python -m unittest test_bike_race_debug_state -v
```
