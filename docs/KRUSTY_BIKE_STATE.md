# KrustyBike scalar state

`src/krusty2/KrustyBike.cpp` defines fourteen writable scalars that only it
uses: the network settings and the stall hold InterpolateNetworkState reads,
and the force-feedback pad's airborne flag. The declarations in
`KrustyBikeTypes.h` are unchanged.

## Owner

`KrustyBikeState.cpp` defined them alone until W4 U5 (2026-12-08) merged it
into KrustyBike.cpp, which defines them at the head of its file data, in
`.data` order, with the two zero-filled words after them.

- The two zero-filled words (`g_kbUseLatencyThreshold` `0x67c3a0`,
  `g_kbPadActive` `0x67c3ac`) lie inside KrustyBike.obj's `.bss`, between its
  own vector constants (`0x67c338..0x67c373`) and the TimeTo60 stopwatch
  (`0x67c3b0`, `0x67c3b4`). One object's `.bss` is contiguous, so they are
  the unit's (strong inference).
- The twelve file-backed words (`0x56cb3c..0x56cb6b`) lie inside the unit's
  `.data`. In retail it opens at `0x56cab0`, the first 8-byte boundary after
  Krusty3DObjects.obj's strings, with the unit's copies of the grid row
  tables `g_gridRow16` and `g_gridRow17`: file statics of a shared header
  that about fifty retail units carry, among them Krusty3DObjects.cpp and
  KrustyBikeCamera.cpp on either side. This is the only copy between
  Krusty3DObjects.obj's strings and the unit's own `s_KrustyTricks`
  (`0x56cb88`), and one object's `.data` is contiguous, so everything between
  is the unit's (strong inference): the twelve words, the engine-size table
  `g_BikeClassEngineSizes` (`0x56cb6c`) and an unbound 8-byte record at
  `0x56cb80` (a pointer to `0x67c374` in the unit's `.bss`, then a zero; no
  code reads it). Only KrustyBike.cpp reads the twelve. The source does not
  define the row tables or the record.

VC6 places the twelve at `.data` offsets 0..44, ahead of `s_KrustyTricks`,
and the two words in alignment padding of the unit's `.bss`; no code section
changed, and the data comparer places all fourteen equal from KrustyBike.obj.

The engine-size table stays in `BikeClassData.cpp` until KrustyBike.cpp
defines the record after it. Moved without it (tried 2026-12-08), the table
lands at offset 48 and VC6 pads it to `s_KrustyTricks`' 8-byte boundary at
72; the data comparer, which measures a symbol up to the next one, then
reads 24 bytes, the last four of them retail's pointer, and calls it
different.

## Storage and runtime writes

Values below are confirmed from the executable pinned by SHA-256
`31fde4cc686a5ee89ef9095b90235325b195596867ecacefe511263e1509b874`.
All reside in retail `.data` with characteristics `0xc0000040` (read/write).
Addresses through `0x56cb68` have file-backed four-byte values. The two addresses
at `0x67c3a0` and `0x67c3ac` are beyond the section's raw bytes, within its virtual
size, and therefore loader-zeroed. Names remain inferred from decoded usage and
configuration literals; scalar widths and write destinations are confirmed.

| Symbol suffix (`g_kb`) | VA | Initial value | Decoded runtime write |
| --- | --- | --- | --- |
| LatencyHiding | `0x56cb3c` | int 1 | `0x490a55` |
| RateLimiting | `0x56cb40` | int 1 | `0x490a6b` |
| AllowWarping | `0x56cb44` | int 1 | `0x490a81` |
| UseExtrapLimit | `0x56cb48` | int 1 | `0x490aad` |
| ExtrapLimit | `0x56cb4c` | float 0.5 | `0x490adb` |
| LatencyThreshold | `0x56cb50` | float 0.5 | `0x490b04` |
| WarpThreshold | `0x56cb54` | float 0.2 (`cd cc 4c 3e`) | `0x490b29` |
| UseTimeReceived | `0x56cb58` | int 1 | `0x490b3a` |
| AllowNegative | `0x56cb5c` | int 1 | `0x490b50` |
| Interpolate | `0x56cb60` | int 1 | `0x490b60` |
| UseLatencyThreshold | `0x67c3a0` | int 0, zero-fill | `0x490a97` |
| PadActive | `0x67c3ac` | int 0, zero-fill | `0x4964a0`, `0x4964cc` |

The first eleven receive configuration values in the existing complete
`KrustyBike::Load` at `0x48fc80` (5,384-byte extent including its jump table).
Its three float writes use `fstp dword ptr`, following the configuration result
conversion to seconds. The file's ExtrapLimit is **0.5f**, whereas the loader's
100 ms fallback becomes **0.1f** at that later phase. The other defaults are
500 ms and 200 ms. The definitions keep the initial bytes; the loader's
configuration reads replace them at run time. Slot 94 at `0x4963f0`
(236 bytes) sets the pad-active latch to one and clears it to zero.

The former `g_kbZeroVec` (0x0067c348) is KrustyBike.cpp's own `kVec3Zero`.
`g_kbStallThreshold` 0x0056cb64 (1.0) and `g_kbStallHoldSec` 0x0056cb68 (3.0)
follow the network controls in `.data`; InterpolateNetworkState only reads
them.

## Verification

```powershell
$env:VC6_ROOT = (Resolve-Path work/vc6sp3-disc).Path
$env:MCM2_EXE = (Resolve-Path work/game/mcm2.exe).Path
python -m unittest discover -s tests -p test_krusty_bike_state.py -v
```

The test compiles KrustyBike.cpp and checks each scalar's definition in its
object: initialized `.data` words with their file values, zero-filled `.bss`
words, four bytes each. It checks that the unit's code names every one, the
retail bytes and zero-fill provenance and each independently decoded write
destination, and retains all **76 complete strict KrustyBike comparisons**.
These include the loader and pad-latch methods.
