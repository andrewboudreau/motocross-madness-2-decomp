# RaceStatus.cpp

`src/reconstructed/RaceStatus.h` / `RaceStatus.cpp`: cdecl helpers over the
per-racer status list a race view builds. Evidence: the `__FILE__` literal
`D:\aardvark\VC\krusty2\RaceStatus.cpp` (`0x00572990`) passed to
DebugCalloc (lines 214, 235, 257) and the matching delete (lines 193, 285)
from `0x004e5cd1`–`0x004e5f24`. Names are provisional.

The nodes are `RaceStatusNode` (RaceView.h, 0x54 bytes): the
1-based creation order (+0x00), the racer (+0x04), the float EventManager
sorts by (+0x0c), the racer's position when created (+0x28, copied from the
racer's +0x0c), the view's +0xc8 (+0x34) and the next node (+0x50). Each
racer points back at its node from +0x744. Freeing tests the racer's
GameObject +0x25 bit 0 through the virtual-base pointer.

Extent: `0x004e58a0..0x004e6f7f` (strong inference). It opens with one
empty `$E` pair (`0x004e58a0`), for the two debug line arrays
`g_GateDebugBoxLine`/`g_GateDebugDirectionLine` (`0x00689c30`/`0x00689c48`) that `0x004e59c0` writes. Its kVec3 `$E` set at
`0x004e6e40..0x004e6f7b` ends it. Those vectors share this unit's bss
block, and the `.CRT$XCU` order is racesnd.cpp's set, this unit's
vectors, then `0x004e58a0`. A unit's entries are contiguous; this follows
the cube.cpp pattern. recorder.cpp therefore starts at `0x004e6f80`, and
the eight `$E` cases moved here from recorder.cpp.

Exact: 22 calibration cases:
- The three list helpers `0x004e5c70`, `0x004e5ca0` and `0x004e5f10`.
- The builder `0x004e5d00`.
- The lap and gate counters `0x004e58c0` and `0x004e59c0`.
- The orderings by laps and by gates, `0x004e5f40` and `0x004e6120`.
- The time behind the leader `0x004e6210`.
- The score ranking `0x004e62d0`.
- The 1646-byte lap-race update `0x004e63e0` and the 1004-byte gate-race
  update `0x004e6a50`.
- The ten `$E`.

Source forms needed:
- Fieldwise TrackPos and Vector3 copies.
- An integer scale on the random unit, because a float scale lets VC6
  fold the constants.
- The racer index computed twice in `0x004e6210`.
- In `0x004e6a50`, `goto next` (not `continue`) for a racer already
  finished inside the estimated-times block. With `continue` there, VC6
  emits `remaining >= 1` with the lap-time product out of line and other
  registers; `remaining > 0` keeps the layout but gives `test; jle`, not
  retail's `cmp eax, 1; jl`. The estimated racer still leaves with
  `continue`.

`0x004e5ca0` re-reads `*list` for each access instead of keeping the node in
a local (GameObject.h grants it friend access to the +0x25 bits).

The builder `0x004e5d00` matches once the local racer's node stores the
literal 1 as its creation order and `index = 1` is written after that
node is linked (after `tail = &status->next`, or between `*list = status`
and it), just before the AI and slot loops. VC6 then keeps `index` in
ebx, reuses it for the constant 1 of the later calloc counts and the
race-mode test, and keeps `list` in ebp. Spelling the race-mode test as
`== 1` or `== index` makes no difference. The
other placements stay at 168 of 519 or fall to 55-79:
- `index = 1` at the top, before or after the null-list test;
- `index = 1` before the first calloc, or as its count (72 earlier combinations);
- `creationOrder = index = 1`;
- `index = 1` next to the creation-order store;
- `int index = 1` at the declaration.
The emulation case `build_status_list` agrees with retail (1000 runs, 0
mismatches).
