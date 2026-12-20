# SelectGamePicProcs.cpp

`src/krusty2/SelectGamePicProcs.h` / `SelectGamePicProcs.cpp`. These
are the multiplayer lobby dialogs, written in the dialog-procedure style
of [DIALOGPROCS](DIALOGPROCS.md). Helper names follow their bodies (see
DIALOGPROCS "Names"); the rest are provisional. The source's `//!` tags link
the entries under [Functions](#functions).

## Unit

Extent: `0x004f1740..0x004f975b`. Evidence:
- **`__FILE__`:** the literal at `0x00573c6c`; its first xref is at
  `0x004f19f3` (line 0xb4, in the picture-list scan `0x004f17a0`), the last
  allocation at `0x004f8047`. SceneManager.cpp's last xref is at
  `0x004f0ee5`.
- **RTTI:** the vtables of MPEventDlg (`0x00557a88`), MPBikeRiderDlg
  (`0x00557a04`), MPOptionsDlg (`0x005578fc`) and MultiPlayerDlg
  (`0x00554b14`, slots 24 and 29) point into the range. Their type
  descriptors (`0x00573e58`...) sit in the unit's `.data` after the
  `__FILE__` literal, and the unit's unwind funclets are
  `0x0054dfd6..0x0054e156`. MPRaceInfoDlg (`0x00557980`) is declared here,
  but its procedure `0x004513a0` is in dlgprocs.cpp's code.
- **End:** the unit ends with its four kVec3 `$E` pairs
  (`0x004f9620..0x004f975b`), whose vectors only this unit reads
  (`0x004f7c1f`, `0x004f8940`, `0x004f8a90`). SelectiveGravityModel.cpp
  starts at `0x004f9760`.

- **Start:** the player-record array `g_LobbyRemotePlayers` (`0x00689d08`) and its initializers
  `0x004f1740..0x004f1793` open the unit. `.CRT$XCU` lists `0x004f1740`
  right after this unit's vector initializers, and not next to
  SceneManager.cpp's. The array lies inside this unit's vector `.bss`
  block, and only this code reads it (see [UNITS](UNITS.md#dynamic-initializers-e-and-unit-attribution)).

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
- Type 0xf, 0xb4 bytes: the bit-packed settings `0x004f2b90` sends.

Also exact: MPBikeRiderDlg slot 29 `0x004f78a0` (see
[VectorLength](#vectorlength)) and the picture-list scan `0x004f17a0`:
- The scan's fallback picture lookup (`ui\\unart.tga` or `unarts.tga`) is
  written in both arms of the `if`. The duplicated call gives the fallback
  buffer one more reference than the selected-name buffer, which puts it
  nearer esp as in retail; VC6 merges the two calls into one.
- `0x004f17a0` is sensitive to the declaration count before it
  (docs/compiler/OPERAND_ORDER.md, section 2): two parameter loads swap when
  18..31 typedefs are prepended to the file (exact at 0..17 and 32..63).
  Without the lobby message structs (player left, start, grid entry)
  above it, the file's own count falls into that window.

Every other start in the extent is a jump table or a branch target inside
one of these functions.

## Header

KrustyUI::OpenMenu (`0x00499b20`) constructs MultiPlayerDlg in place
(`0x0049a0b0`): it allocates its 0x8110 bytes at `0x0049a08b` and calls
LobbySlotTable's out-of-line constructor `0x004f2f00` (at `0x0049a0c9` and
`0x0049a21e`). SelectGamePicProcs.cpp includes DlgProcs.h for MainDlg, which
MultiPlayerDlg's OnNetworkMessage constructs inline (`0x004f43c1`).

Four MPBikeRiderDlg bodies are the other bike pages' copies, folded by the
linker: slot 13 RenderPre3D is PCCentralBikeRiderDlg's `0x004d77d0`, slot 22
OnControlRelease is SPBikeRiderDlg's `0x0044fab0`, slot 26
MarkPendingRelease is PCCentralBikeRiderDlg's `0x004d72a0` (ProCircuitProcs.cpp's
code), and ApplyChosenRider is SPBikeRiderDlg's `0x004500d0` (dlgprocs.cpp's
code). Identical-code folding leaves the owning unit unknown; the source
defines the four at the end of this unit, with the same code as the other
pages. MPOptionsDlg's SyncValues is the shared empty `ret 4` body
`0x00464e80` (it does not call syncProc).

## Functions

The two `//! nonmatching` functions moved in from a sample and two bring-up
copies, with Tick (now exact); all three agree with retail under
`tools/emu_diff.py`, 400 runs each where a case exists.

### VectorLength

The bike view's length helper, which MPBikeRiderDlg's slot 29 `0x004f78a0`
uses. That function squares x, y and z in that order: a single
`x*x + y*y + z*z` expression squares z first, so the helper accumulates the
squares one statement at a time (x first).

### MultiPlayerDlg::SendStartMessage

Tagged `//! nonmatching`. The lobby start message `0x004f2340` (942/2120,
2148 compiled): the same flow, calls and frame size. Registers differ:
retail keeps the racer total in memory and the bike, rider and name arrays
in registers. VC6 here keeps the total in a register instead. Reading
`mode.racerCount` in the last loop, a second total there, or `total`
declared inside `if (start)` all shrink the frame to 0x994 and lose
(2026-11-29). The random grid draw takes its key first: retail loads the
racer id after the rand() call, so the source draws the key before it reads
the id (934 -> 942, 2026-12-02). A copy of the total for the start block,
block-scoped or NULL-initialised arrays and `if (message.start)` all
compile to the same code.
The RandomUnit inline written out in place (`(float)(rand() * (1.0f /
32768))`) at the plate number, the draw key or both is the same code
(941 of 2138 compiled, 2026-12-19).

Retail frees only `names`; `bikes` and `riders` are never freed, and the
source keeps that.

2026-12-20: a declaration-count scan (k = 0..63, scored with
`sweep_variants.score_target`) gives 761 matching positions at 62 of the 64 k,
397 at k = 26 and 762 at k = 46 (513 aligned against 512), so the declaration
count moves it by one byte at most; `tools/shift_score.py` 0.805. Stays.

### MultiPlayerDlg::AddChatLine

Exact: `0x004f3720` (380 bytes; 92/380 before). Retail quirk: a system
message (player -1) falls into the colour pass too; the name buffer is then
unset, but only used if a lobby record has id -1.

The name lookup is its own early return ahead of the system/player split,
which gives VC6 retail's flow graph before jump threading. With the lookup
inside the player branch VC6 lays the system branch out before the colour
pass and keeps the merged `sprintf` tail there
([MATCHING](MATCHING.md)).

### MultiPlayerDlg::OnNetworkMessage

Exact: slot 24 `0x004f3a70` (2729 bytes). Retail quirk: the player-state
loop walks eight records (end pointer `0x00689dd0`), one past the seven of
`g_LobbyRemotePlayers`. The arrival delay is one parenthesised expression:
without the outer parentheses VC6 loads TrackGame before the `fild`.

### MPBikeRiderDlg::FillBikeRiderLists

Tagged `//! nonmatching`. The bike and rider lists `0x004f8220` (110/840): registers
differ. Retail keeps the bike index and the zero in edi (`xor edi,edi`
again after the loop to push it), reloads KrustyUI into ebp each iteration
and spills `flags & 4` to `[esp+0x28]`; VC6 here keeps the index in ebp,
shared with `byModel`, and spills the index. Flat at 110 (2026-11-28): a
named `fixed = flags & 8`, `bikeIndex != i` or `i == bikeIndex`, `byModel`
declared before `allowed` or both at function scope, function-scope `i`
(with or without `j`, the rider loop reusing it), `bike != 0`,
`AddRow(text, i, 0)`, `SelectRow(bike)`/`SelectRow(rider)`; worse: no
`byModel` local (79), an inverted `if (!bike)`.

The order is web priority: retail ranks the index above `flags` (ebx) and
KrustyUI (ebp), VC6 here ranks KrustyUI (edi) and `flags` above the index.
Two diagnostics (not candidates, 2026-12-07) show that neither `byModel`
nor the zero web demotes the index: with a `volatile byModel` the index
stays in ebp (219/840, KrustyUI still edi), and with nonzero `bike`/`rider`
initialisers or the loop starting at 1 it stays in ebp too. The exact
siblings use the same loop: SPBikeRiderDlg `0x0044f750` keeps the index in
esi and `LpGame` in ebp, PCCentralBikeRiderDlg `0x004d6fc0` reads the
row in place. Also flat at 110 (2026-12-07): the row read in place
everywhere (no `entry` local; aligned 214 of 264), `this` for `self`, the
network manufacturer read in place, `kind` written out three times, the SP
sibling's `model` pointer for either `sprintf`, and `AddRow(text, i, 0)` in
the first arm with any of these. Worse: `flags` read in place (76), the
selection test written in each arm (103), the SP sibling's order
(hidden-bike test in place, `entry` after it: 71), `if (flags)` first (89),
and `if (flags && entry->engineSizeSelectable) continue;` ahead of the arms
(74).

2026-12-20: `tools/decl_shift_scan.py` 110 at every k = 0..63;
`tools/shift_score.py` 0.672 (35 of 48 jumps kept). VC6 still keeps the bike
index in ebp and `LpGame->ui` in edi, where retail has them the other way
round (the web priority above). Stays.

### MPBikeRiderDlg::Tick

Exact: slot 10 `0x004f8820` (1268/1268). It is written as SPBikeRiderDlg's
Tick (dlgprocs.cpp `0x0044fae0`) and, like it and PCCentralBikeRiderDlg's
(ProCircuitProcs `0x004d72c0`), has a `(float)` cast on each
D3DRMVectorRotate angle. The casts emit nothing; without them each by-value
LookAt copy's `mov edi, esp` is scheduled early (1214).

### MPBikeRiderDlg::ApplyChosenBike

Exact: `0x004f8d20` (1213 bytes), the MP twin of SPBikeRiderDlg's
`0x004500e0`. Retail reads TrackGame's KrustyUI again after each model is
hidden: the loop that hides the models assigns `ui = LpGame->ui`
after each Disable call.
