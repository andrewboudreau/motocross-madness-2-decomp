# SelectGamePicProcs.cpp

`src/reconstructed/SelectGamePicProcs.h` / `SelectGamePicProcs.cpp`. These
are the multiplayer lobby dialogs, written in the dialog-procedure style
of [DIALOGPROCS](DIALOGPROCS.md). Helper names follow their bodies (see
DIALOGPROCS "Names"); the rest are provisional.

Extent: `0x004f1740..0x004f975b`. Evidence:
- **`__FILE__`:** the literal at `0x00573c6c`; its first xref is at
  `0x004f19f3`. SceneManager.cpp's last xref is at `0x004f0ee5`.
- **RTTI:** the vtables of MPEventDlg (`0x00557a88`), MPBikeRiderDlg
  (`0x00557a04`), MPOptionsDlg (`0x005578fc`) and MultiPlayerDlg (slots 24
  and 29) point into the range.
- **End:** the unit ends with its four kVec3 `$E` pairs, whose vectors only
  this unit reads. SelectiveGravityModel.cpp starts at `0x004f9760`.

- **Start:** the player-record array `g_LobbyRemotePlayers` (`0x00689d08`) and its initializers
  `0x004f1740..0x004f1793` open the unit. `.CRT$XCU` lists `0x004f1740`
  right after this unit's vector initializers, and not next to
  SceneManager.cpp's. The array lies inside this unit's vector `.bss`
  block, and only this code reads it (see [INITIALIZERS](INITIALIZERS.md)).

Exact: 51 calibration cases:
- MultiPlayerDlg: 12 functions, including the dialog procedure (slot 29,
  `0x004f4520`, 4764 bytes with its jump table).
- The two grid qsort comparators `0x004f2080` (by the byte at +4) and
  `0x004f20a0` (by the float at +4), both largest first.
- The lobby slot table at MultiPlayerDlg+0x7f68: the constructor, its
  methods and the qsort comparator.
- The picture list by game type, `0x004f3080`.
- MPEventDlg: 8 functions.
- MPBikeRiderDlg: 6 functions.
- MPOptionsDlg: 4 functions.
- The eight vector `$E` and the four player-record `$E`.

Source forms needed:
- A call on `find(...)->field_0x1fc` takes a temporary, because retail
  pushes the arguments after the find.
- The race settings at TrackGame+0x2d70 are read through a view-struct
  pointer.
- The slot table is copied into the settings message with `memcpy`.
- PlayerInfoType slot 1 (`0x004add00`) is declared in Net.h and defined in
  Net.cpp: slot 29 calls it out of line on each `0x00689d08` record.
- Slot 29's two 0x80-byte message buffers are block-scoped (case 5 and the
  "ButRdyUser" branch each declare their own); with function-scoped
  buffers VC6 swaps their frame slots.
- The race settings (+0x14c) hold eight 8-byte grid entries (id, points,
  racer index) and, at +0x18c, a copy of the 0x60-byte lobby slot table.
  TrackGame.h does not name the entry's racer index byte (+5): adding it
  together with this unit's other TrackGame.h additions breaks TrackGame
  slot 1 (`0x00520ab0`). The near-miss sample reads +5 through a local
  view struct.

Messages (layouts from the senders and the receiver, slot 24):
- Type 2, 0xd4 bytes: the player's state (ready flag at +1, bike model,
  bike and rider names at +0x42, +0x02 and +0x82, the send time at +0xc4).
  Slot 29 sends it; slot 24 stores it in the sender's racer slot and keeps
  the smallest arrival delay at racer slot +0xd0.
- Type 0x83, 0x8d8 bytes: the start message (`0x004f2340`): a start flag
  at +4, the race settings at +8, and per racer +0xc0, name and the three
  model names.
- Type 0xf: the bit-packed settings `0x004f2b90` sends.

Also exact: MultiPlayerDlg::AddChatLine `0x004f3720` (380 bytes; 92/380
before): the name lookup is its own early return ahead of the system/player
split, which gives VC6 retail's flow graph before jump threading.

Also exact: MPBikeRiderDlg `0x004f8d20`, MPBikeRiderDlg slot 29
`0x004f78a0` and the picture-list scan `0x004f17a0`:
- Slot 29's bike-view distance squares x, y and z in that order. A single
  `x*x + y*y + z*z` expression squares z first; the length helper
  accumulates the squares one statement at a time.
- The scan's fallback picture lookup (`ui\\unart.tga` or `unarts.tga`) is
  written in both arms of the `if`. The duplicated call gives the fallback
  buffer one more reference than the selected-name buffer, which puts it
  nearer esp as in retail; VC6 merges the two calls into one.
- `0x004f17a0` is sensitive to the declaration count before it
  (docs/VC6_OPERAND_ORDER.md, section 2): two parameter loads swap when
  18..31 typedefs are prepended to the file (exact at 0..17 and 32..63).
  Without the lobby message structs (player left, start, grid entry)
  above it, the file's own count falls into that window.

Near misses, in the unit in retail order with a `// Not exact` status comment
(they moved in from a sample and two bring-up copies; all three agree with
retail under `tools/emu_diff.py`, 400 runs each where a case exists):
- The bike and rider lists `0x004f8220` (110/840): registers differ. Retail
  keeps the bike index and the zero in edi (`xor edi,edi` again after the
  loop to push it), reloads KrustyUI into ebp each iteration and spills
  `flags & 4` to `[esp+0x28]`; VC6 here keeps the index in ebp, shared with
  `byModel`, and spills the index. Flat at 110 (2026-11-28): a named
  `fixed = flags & 8`, `bikeIndex != i` or `i == bikeIndex`, `byModel`
  declared before `allowed` or both at function scope, function-scope `i`
  (with or without `j`, the rider loop reusing it), `bike != 0`,
  `AddRow(text, i, 0)`, `SelectRow(bike)`/`SelectRow(rider)`; worse: no
  `byModel` local (79), an inverted `if (!bike)`.
  The order is web priority: retail ranks the index above `flags` (ebx)
  and KrustyUI (ebp), VC6 here ranks KrustyUI (edi) and `flags` above the
  index. Two diagnostics (not candidates, 2026-12-07) show that neither
  `byModel` nor the zero web demotes the index: with a `volatile byModel`
  the index stays in ebp (219/840, KrustyUI still edi), and with nonzero
  `bike`/`rider` initialisers or the loop starting at 1 it stays in ebp too.
  The exact siblings use the same loop: SPBikeRiderDlg `0x0044f750` keeps the
  index in esi and `g_TrackGame` in ebp, PCCentralBikeRiderDlg `0x004d6fc0`
  reads the row in place. Also flat at 110 (2026-12-07): the row read in
  place everywhere (no `entry` local; aligned 214 of 264), `this` for
  `self`, the network manufacturer read in place, `kind` written out three
  times, the SP sibling's `model` pointer for either `sprintf`, and
  `AddRow(text, i, 0)` in the first arm with any of these. Worse: `flags`
  read in place (76), the selection test written in each arm (103), the SP
  sibling's order (hidden-bike test in place, `entry` after it: 71), `if
  (flags)` first (89), and `if (flags && entry->engineSizeSelectable)
  continue;` ahead of the arms (74).
- MPBikeRiderDlg slot 10 `0x004f8820` is exact (1268/1268) with a `(float)` cast on each
  D3DRMVectorRotate angle, as DlgProcs `0x0044fae0` and ProCircuitProcs `0x004d72c0`;
  without them the by-value LookAt copies are scheduled early (1214).
- The lobby start message `0x004f2340` (942/2120, 2148 compiled): the same flow,
  calls and frame size. Registers differ: retail keeps the racer total in
  memory and the bike, rider and name arrays in registers. VC6 here keeps
  the total in a register instead. Reading `mode.racerCount` in the last
  loop, a second total there, or `total` declared inside `if (start)` all
  shrink the frame to 0x994 and lose (2026-11-29). The random grid draw takes
  its key first: retail loads the racer id after the rand() call (934 -> 942,
  2026-12-02). A copy of the total for the start block, block-scoped or
  NULL-initialised arrays and `if (message.start)` all compile to the same code.

MultiPlayerDlg slot 24 `0x004f3a70` (2729 bytes) is exact. MPBikeRiderDlg's
`ApplyChosenRider` is folded with `SPBikeRiderDlg::ApplyChosenRider`
(`0x004500d0`, dlgprocs.cpp) and sits with the unit's other folded bodies.

Every other start in the extent is a jump table or a branch target inside
one of these functions.
