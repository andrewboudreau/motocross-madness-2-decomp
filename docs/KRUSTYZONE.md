# KrustyZone.cpp: zone reporting

Canonical reconstruction: `src/krusty2/KrustyZone.cpp`. The gap is
`0x0049c2f0..0x0049dd30`, between KrustyVCR and LightEmitter.cpp. No
`__FILE__` literal or RTTI reaches it, so the file name is ours (tier 3).
These are methods of the TrackGame+0x3410 network object
(`MSZoneInterface`, `TrackGame.h`). Its lobby COM calls live in
MSZoneInterface.cpp (`0x004aa350..`).

All five starts are strict exact. KrustyZone.cpp's `//!` tags point at the
entries below, which give each function's evidence and the source forms
that mattered.

## Functions

### MSZoneInterface::ReadLobbyPreset

`0x0049c2f0` (763 bytes, `ret 4`). Reads the lobby preset through
`0x004aa360`, parses it with the krusty2 Parser and stores the tags
`EventTypeIndex`, `EventTypeLocation`, `BikeManufacturer` and `BikeType`
(minus one, or -1 when missing) at `+0x24c/+0x250/+0x298/+0x29c`.
`*flags` gets bits 1/2/4/8. It then calls `0x0049ca60(1)` and copies the
result into the race settings (`TrackGameMode+0x27f8`) and the player's
bike choice. SelectGamePicProcs.cpp passes `TrackGameMode+0x1bd4`.

The failure path is an explicit `xor eax, eax`. Writing the body as
`if (ok) { ...; return 1; } return 0;` reproduces it. An early
`if (!ok) return 0;` reuses the tested zero instead.

### Parser destructor

`0x0049c5f0` (8 bytes) is the implicit `Parser` destructor
(`add ecx, 4; jmp ~ParserList`). It is emitted out of line for the unwind
funclets `0x0054c2d0`/`0x0054c2f0`, and the normal paths inline it.

### MSZoneInterface::WaitForLobbyRank

`0x0049c600` (355 bytes). Polls the lobby rank property (`0x004aa4e0`)
for up to 20 s with `Sleep(1000)`. It reads the value keyed by the
player's name as `"%d,%d,%d,%d"` and stores the first number at
`TrackGameMode+0x1bd0`. It returns 0 on failure or a final -1 or -2.

An `else return 0;` inside the loop keeps the single epilogue. An early
`if (!ok) return 0;` duplicates it.

### MSZoneInterface::ReportRaceToZone

`0x0049c770` (739 bytes). EventManager `0x0045e550` calls it. It fills
the 0x88-byte race status at `+0x2a4` and the player records at `+0x08`
from `EventManager+0x50` entries, then sends them with `0x004aa670`. The
record field names come from its debug labels (`FastestLap`,
`TotalrunningTime`, `LargestSingleStuntPoints`).

The induction register is the record base only when the loop indexes
`raceStatus.records[i]` (TrackGame +0x2a4, +0x08) directly. A record
pointer gives `record+8`.

### MSZoneInterface::ConvertLobbyNumbering

`0x0049ca60` (4810 bytes, `ret 4`) converts between the lobby's
numbering and the game's. `0x0049c2f0` calls it with 1 (bike
manufacturer/type to the bike index `+0x2a0`, event type/location to
track name `+0x258` and variant `+0x254`) and `0x0049c770` with 2 (the
reverse; `+0x2a5` gets the 1-based track entry, matched with
`_stricmp`). It uses the bike-type counts `0x0056db00` (in the unit's
.data) and six local track tables.

The tables are six arrays initialised in the order quarry, baja, national,
supercross, tag, stunt (the string pool `0x0056dc04..0x0056dda4` holds the
names in the reverse order); the frame rule then lays them out as retail
does. Direction 2 computes the 1-based type into its own local in each
branch (`index - 27 + 1`, `index - first + 1`) and stores it after the
join; retail's `add ebx, -0x1a` in the `>= 30` branch follows. Updating
`index` in the branches and adding 1 after the join increments after the
join; adding the 1 to `index` inside the else branch spills it (frame
0x5ac).

## Header changes

`ParserList` gains its constructor (the shared one-dword-zero body
`0x004aae20`). `MSZoneInterfaceBase` gains the preset fields and
`ZoneRaceStatus`. The three methods return `int`, so the SelectGamePicProcs
and EventManager bindings were renamed.

## Reproduce

```bash
python3 tools/compile.py --compiler vc6 --vc6-root "$VC6_ROOT" src/krusty2/KrustyZone.cpp -o work/KrustyZone.obj
python3 tools/match.py --exe "$MCM2_EXE" --target-va 0x0049c770 --target-size 739 --obj work/KrustyZone.obj --symbol '?ReportRaceToZone' --bindings src/krusty2/KrustyZone.bindings.json
python3 tools/run_calibration.py --exe "$MCM2_EXE" --compiler vc6 --vc6-root "$VC6_ROOT"
```
