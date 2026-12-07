# KrustyVCR

Canonical reconstruction: `src/krusty2/KrustyVCR.cpp` and
`KrustyVCR.bindings.json`. The class is declared in `KrustyVCR.h` and its
header block in `KrustyVCRHeader.h`.

## Evidence

- Confirmed: RTTI `KrustyVCR : VCRInterface`, vtable `0x00550e9c`; the
  class is 0xf8c bytes.
- Confirmed: the literals `"MCMVCR"` (`0x0056da6c`) and `"2.0\x1a"`
  (`0x0056da64`).
- The six methods `0x0049bf10..0x0049c2e9` sit after krustyui.cpp's last
  `__FILE__` xref (`0x0049bb93`). They have no `__FILE__` literal of their
  own, so the file name is ours (tier 3). bikerace.cpp calls all six on its
  replay and ghost recorders.
- The constructor is inline at bikerace.cpp's `new` sites (lines 0x2b9,
  0x10e7, 0x1103 and others), which also emit the implicit destructor
  `0x00419960` and the deleting wrapper `0x00419940`. BikeRace keeps the
  replay being recorded or played in `replayVcr` (+0x1a0) and the ghost in
  `ghostVcr` (+0x1a4).
- Member names are provisional.

## Layout

These offsets follow from the decoded stores (BikeRace.h):

| Offset | Contents |
|---|---|
| `+0x0d8` | Playback time (float) |
| `+0x0dc` | The 0xeb0-byte header block that `VCRInterface::Start` (`0x004e7a90`) and `CloseFile` (`0x004e86d0`) take: the signature and version (8 bytes each) |
| `+0x0ec` | A 0x20-byte description |
| `+0x10c` | Length (float) |
| `+0x110` | A 0x1ec-byte copy of TrackGame+0x2d70 |
| `+0x300` | Eleven 0x124-byte racer records (header +0x224) |

Each racer record holds:
- an id and an AI byte;
- five clamped names (0x10 and 4 × 0x40 bytes);
- three ints.

OpenRecording (`0x0049bf10`) stamps the signature, the version and the race
settings for a new recording (mode 0) and hands the block to Start;
SaveRecording (`0x0049c010`) hands it to CloseFile. SetRacer (`0x0049c070`)
writes a racer record and GetRacer (`0x0049c1e0`) reads it back. Outside the
class, the ghost and replay file dialogs and SPRaceInfoDlg (`0x004507a0`,
VCRtape.dat) read headers ([NAMING.md](NAMING.md) has the `push 0xeb0`
sites), and KrustyUI keeps the header of the ghost raced against at +0x4b4
(`ghostHeader`).

## Functions

All six are strict exact:

| VA | Function | Size (bytes) |
|---|---|---|
| `0x0049bf10` | OpenRecording | 215 |
| `0x0049bff0` | SetReplayLength | 13 |
| `0x0049c000` | RecordedLength | 7 |
| `0x0049c010` | SaveRecording | 96 |
| `0x0049c070` | SetRacer | 363 |
| `0x0049c1e0` | GetRacer | 265 |

### COPY_TRUNCATED

Retail copies each clamped string as `count = length > max ? max :
length; strncpy; dest[count] = 0`, and addresses the array afresh for the
terminator. An inline helper with a destination pointer shares that pointer
in a register, which retail does not do. The file therefore uses the
`COPY_TRUNCATED` macro, which KrustyVCR.cpp tags `//! codegen`.

### SetRacer and GetRacer

The racer records are indexed as `header.racers[slot].member` in every
statement. Taking a record pointer folds the records' offset (`+0x300`)
into the base, which retail does not do.
